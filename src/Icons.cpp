#include "Icons.h"

#include "CharacterScreen.h"
#include "Equipment.h"
#include "Grid.h"
#include "Settings.h"

#include "API/FUCK_ModelRender.h"

#include <cctype>
#include <cmath>
#include <cstring>
#include <deque>
#include <filesystem>
#include <unordered_map>

namespace ECM::Icons
{
	namespace
	{
		// bump to make every picture again after a change to how they're made
		constexpr int VERSION = 2;

		constexpr std::uint32_t PIXELS          = 256;
		constexpr float         MARGIN          = 1.04f;
		constexpr int           SETTLE_FRAMES   = 12;  // frames between loading a mesh and photographing it, for its textures
		constexpr int           LOADS_PER_FRAME = 2;
		constexpr std::size_t   MAX_IN_FLIGHT   = 8;
		constexpr std::size_t   MAX_POINTS      = 60000;  // vertices read per mesh for its axes, at most

		using Kind = Settings::PoseKind;

		enum class State
		{
			kQueued,
			kLoaded,
			kRendering,
			kReady,
			kFailed
		};

		struct Entry
		{
			State       state = State::kQueued;
			std::string png;
		};

		std::mutex                             g_lock;
		std::unordered_map<std::string, Entry> g_entries;  // by key
		std::string                            g_lastError;
		std::atomic_int                        g_clear{ -2 };  // -2 nothing, -1 everything, else one kind
		std::atomic<std::uint32_t>             g_generation{ 0 };

		// main thread only
		struct Pending
		{
			std::string               key;
			RE::NiPointer<RE::NiNode> root;
			int                       frames = SETTLE_FRAMES;
		};
		std::deque<std::string> g_queue;
		std::vector<Pending>    g_pending;

		std::filesystem::path Folder()
		{
			return std::filesystem::current_path() / "Data" / "SKSE" / "Plugins" / "EnhancedCharacterMenu" / "Icons";
		}

		std::string FolderName(std::size_t a_kind)
		{
			std::string name = Settings::POSE_NAMES[a_kind];
			std::erase(name, ' ');
			return name;
		}

		std::uint64_t Fnv1a(std::string_view a_text)
		{
			std::uint64_t hash = 14695981039346656037ull;
			for (const char c : a_text) {
				hash ^= static_cast<std::uint8_t>(std::tolower(static_cast<unsigned char>(c)));
				hash *= 1099511628211ull;
			}
			return hash;
		}

		// "<kind>|<mesh>"
		bool SplitKey(const std::string& a_key, std::size_t& a_kind, std::string& a_model)
		{
			const auto bar = a_key.find('|');
			if (bar == std::string::npos) {
				return false;
			}
			a_kind  = static_cast<std::size_t>(std::strtoul(a_key.c_str(), nullptr, 10));
			a_model = a_key.substr(bar + 1);
			return a_kind < Settings::POSE_KINDS && !a_model.empty();
		}

		// one file per mesh, kind and angle, so changing the angle renders afresh
		std::string PngPath(const std::string& a_key, std::size_t a_kind)
		{
			const auto& pose = Settings::poses[a_kind];
			const auto  id   = fmt::format("{}|{:.1f}|{:.1f}|{:.1f}|{}|{}", a_key, pose.tilt, pose.turn, pose.roll, PIXELS, VERSION);
			return (Folder() / FolderName(a_kind) / fmt::format("{:016X}.png", Fnv1a(id))).string();
		}

		void SetError(std::string a_error)
		{
			logger::warn("[Icons] {}", a_error);
			std::scoped_lock lock{ g_lock };
			g_lastError = std::move(a_error);
		}

		void SetState(const std::string& a_key, State a_state)
		{
			std::scoped_lock lock{ g_lock };
			g_entries[a_key].state = a_state;
		}

		// asks for a picture: ready at once if it's on disk, otherwise queued to be photographed
		void Want(const std::string& a_key)
		{
			if (a_key.empty()) {
				return;
			}
			{
				std::scoped_lock lock{ g_lock };
				if (g_entries.contains(a_key)) {
					return;
				}
			}
			std::size_t kind = 0;
			std::string model;
			Entry       entry;
			if (!SplitKey(a_key, kind, model)) {
				entry.state = State::kFailed;
			} else {
				entry.png = PngPath(a_key, kind);
				std::error_code ec;
				entry.state = std::filesystem::exists(entry.png, ec) ? State::kReady : State::kQueued;
				if (entry.state == State::kQueued) {
					g_queue.push_back(a_key);
				}
			}
			std::scoped_lock lock{ g_lock };
			g_entries.emplace(a_key, std::move(entry));
		}

		// ---- posing

		using Vec = RE::NiPoint3;

		Vec Cross(const Vec& a, const Vec& b) { return { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; }
		float Dot(const Vec& a, const Vec& b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
		Vec Normal(const Vec& a)
		{
			const float length = std::sqrt(Dot(a, a));
			return length > 1e-6f ? Vec{ a.x / length, a.y / length, a.z / length } : Vec{ 0.0f, 0.0f, 0.0f };
		}

		float HalfToFloat(std::uint16_t a_half)
		{
			const std::uint32_t sign     = (a_half >> 15) & 1;
			const std::uint32_t exponent = (a_half >> 10) & 0x1F;
			const std::uint32_t mantissa = a_half & 0x3FF;
			float               value;
			if (exponent == 0) {
				value = std::ldexp(static_cast<float>(mantissa), -24);
			} else if (exponent == 31) {
				value = mantissa ? std::numeric_limits<float>::quiet_NaN() : std::numeric_limits<float>::infinity();
			} else {
				value = std::ldexp(static_cast<float>(mantissa | 0x400), static_cast<int>(exponent) - 25);
			}
			return sign ? -value : value;
		}

		// every visible static shape's vertices, in the root's space. skinned and dynamic shapes are skipped
		std::vector<Vec> Points(RE::NiAVObject* a_root, int& a_shapes, int& a_skipped)
		{
			std::vector<Vec> points;
			RE::BSVisit::TraverseScenegraphGeometries(a_root, [&](RE::BSGeometry* a_geometry) {
				if (!a_geometry || a_geometry->GetFlags().any(RE::NiAVObject::Flag::kHidden)) {
					return RE::BSVisit::BSVisitControl::kContinue;
				}
				auto* triShape = a_geometry->AsTriShape();
				auto& data     = a_geometry->GetGeometryRuntimeData();
				auto  desc     = data.vertexDesc;
				if (!triShape || !data.rendererData ||
					!data.rendererData->rawVertexData || desc.HasFlag(RE::BSGraphics::Vertex::VF_SKINNED)) {
					++a_skipped;
					return RE::BSVisit::BSVisitControl::kContinue;
				}
				const std::uint32_t count  = triShape->GetTrishapeRuntimeData().vertexCount;
				const std::uint32_t stride = desc.GetSize();
				const std::uint32_t offset = desc.GetAttributeOffset(RE::BSGraphics::Vertex::VA_POSITION);
				const bool          full   = desc.HasFlag(RE::BSGraphics::Vertex::VF_FULLPREC);
				if (count == 0 || stride == 0) {
					++a_skipped;
					return RE::BSVisit::BSVisitControl::kContinue;
				}
				++a_shapes;
				const std::uint32_t step  = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(count / (MAX_POINTS / 4) + 1));
				const auto&         world = a_geometry->world;
				const std::uint8_t* raw   = data.rendererData->rawVertexData;
				for (std::uint32_t i = 0; i < count; i += step) {
					const std::uint8_t* v = raw + static_cast<std::size_t>(i) * stride + offset;
					Vec                 p;
					if (full) {
						float f[3];
						std::memcpy(f, v, sizeof(f));
						p = { f[0], f[1], f[2] };
					} else {
						std::uint16_t h[3];
						std::memcpy(h, v, sizeof(h));
						p = { HalfToFloat(h[0]), HalfToFloat(h[1]), HalfToFloat(h[2]) };
					}
					p = world.rotate * (p * world.scale) + world.translate;
					if (std::isfinite(p.x) && std::isfinite(p.y) && std::isfinite(p.z)) {
						points.push_back(p);
					}
				}
				return RE::BSVisit::BSVisitControl::kContinue;
			});
			return points;
		}

		// eigenvectors of a symmetric 3x3 matrix, by Jacobi rotations. columns of a_vectors, largest value first
		void Eigen(double a_m[3][3], double a_values[3], double a_vectors[3][3])
		{
			double v[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
			for (int sweep = 0; sweep < 50; ++sweep) {
				const double off = std::abs(a_m[0][1]) + std::abs(a_m[0][2]) + std::abs(a_m[1][2]);
				if (off < 1e-12) {
					break;
				}
				for (int p = 0; p < 2; ++p) {
					for (int q = p + 1; q < 3; ++q) {
						if (std::abs(a_m[p][q]) < 1e-15) {
							continue;
						}
						const double theta = (a_m[q][q] - a_m[p][p]) / (2.0 * a_m[p][q]);
						const double t     = (theta >= 0 ? 1.0 : -1.0) / (std::abs(theta) + std::sqrt(theta * theta + 1.0));
						const double c     = 1.0 / std::sqrt(t * t + 1.0);
						const double s     = t * c;
						for (int k = 0; k < 3; ++k) {
							const double mkp = a_m[k][p], mkq = a_m[k][q];
							a_m[k][p]        = c * mkp - s * mkq;
							a_m[k][q]        = s * mkp + c * mkq;
						}
						for (int k = 0; k < 3; ++k) {
							const double mpk = a_m[p][k], mqk = a_m[q][k];
							a_m[p][k]        = c * mpk - s * mqk;
							a_m[q][k]        = s * mpk + c * mqk;
						}
						for (int k = 0; k < 3; ++k) {
							const double vkp = v[k][p], vkq = v[k][q];
							v[k][p]          = c * vkp - s * vkq;
							v[k][q]          = s * vkp + c * vkq;
						}
					}
				}
			}
			int order[3] = { 0, 1, 2 };
			std::sort(order, order + 3, [&](int a, int b) { return a_m[a][a] > a_m[b][b]; });
			for (int i = 0; i < 3; ++i) {
				a_values[i] = a_m[order[i]][order[i]];
				for (int k = 0; k < 3; ++k) {
					a_vectors[k][i] = v[k][order[i]];
				}
			}
		}

		RE::NiMatrix3 FromColumns(const Vec& a, const Vec& b, const Vec& c)
		{
			RE::NiMatrix3 m;
			m.entry[0][0] = a.x; m.entry[0][1] = b.x; m.entry[0][2] = c.x;
			m.entry[1][0] = a.y; m.entry[1][1] = b.y; m.entry[1][2] = c.y;
			m.entry[2][0] = a.z; m.entry[2][1] = b.z; m.entry[2][2] = c.z;
			return m;
		}

		// rotation by a_degrees round the unit axis a_axis
		RE::NiMatrix3 AxisAngle(const Vec& a_axis, float a_degrees)
		{
			const float r = a_degrees * 3.14159265f / 180.0f;
			const float c = std::cos(r), s = std::sin(r), t = 1.0f - c;
			const float x = a_axis.x, y = a_axis.y, z = a_axis.z;
			RE::NiMatrix3 m;
			m.entry[0][0] = t * x * x + c;     m.entry[0][1] = t * x * y - s * z; m.entry[0][2] = t * x * z + s * y;
			m.entry[1][0] = t * x * y + s * z; m.entry[1][1] = t * y * y + c;     m.entry[1][2] = t * y * z - s * x;
			m.entry[2][0] = t * x * z - s * y; m.entry[2][1] = t * y * z + s * x; m.entry[2][2] = t * z * z + c;
			return m;
		}

		// FLICK's camera at yaw 0, pitch 0 looks at the model's front from +Y: screen right is -X, up is +Z, and +Y comes
		// towards the camera
		const Vec SCREEN_RIGHT{ -1.0f, 0.0f, 0.0f };
		const Vec SCREEN_UP{ 0.0f, 0.0f, 1.0f };
		const Vec TOWARDS{ 0.0f, 1.0f, 0.0f };

		bool Diagonal(std::size_t a_kind)
		{
			return a_kind == std::to_underlying(Kind::kWeapon) || a_kind == std::to_underlying(Kind::kBow) ||
			       a_kind == std::to_underlying(Kind::kTorch);
		}

		// the turn that poses the model, as it stands under its root
		RE::NiMatrix3 PoseFor(RE::NiAVObject* a_model, std::size_t a_kind, const std::string& a_name)
		{
			int  shapes = 0, skipped = 0;
			auto points = Points(a_model, shapes, skipped);

			RE::NiMatrix3 pose;  // identity
			if (points.size() >= 3) {
				Vec centre{};
				for (const auto& p : points) {
					centre += p;
				}
				centre = centre / static_cast<float>(points.size());
				double m[3][3]{};
				for (const auto& p : points) {
					const double d[3] = { p.x - centre.x, p.y - centre.y, p.z - centre.z };
					for (int i = 0; i < 3; ++i) {
						for (int j = 0; j < 3; ++j) {
							m[i][j] += d[i] * d[j];
						}
					}
				}
				double values[3], vectors[3][3];
				Eigen(m, values, vectors);
				Vec longAxis{ static_cast<float>(vectors[0][0]), static_cast<float>(vectors[1][0]), static_cast<float>(vectors[2][0]) };
				Vec thinAxis{ static_cast<float>(vectors[0][2]), static_cast<float>(vectors[1][2]), static_cast<float>(vectors[2][2]) };
				longAxis = Normal(longAxis);
				thinAxis = Normal(thinAxis);

				// the long axis runs from the grip to the tip: a weapon's origin is where it's held, so the tip is the end
				// away from it. for armour, the end that was up as it lay
				if (Diagonal(a_kind)) {
					if (Dot(centre, longAxis) < 0.0f) {
						longAxis = longAxis * -1.0f;
					}
				} else if (longAxis.z + longAxis.y < 0.0f) {
					longAxis = longAxis * -1.0f;
				}
				// the thin axis faces the camera, from the side that was up as it lay on the ground
				if (thinAxis.z < 0.0f) {
					thinAxis = thinAxis * -1.0f;
				}
				const Vec middle = Normal(Cross(thinAxis, longAxis));
				thinAxis         = Normal(Cross(longAxis, middle));

				// where they go on screen
				const Vec toLong   = Diagonal(a_kind) ? Normal(SCREEN_RIGHT + SCREEN_UP) : SCREEN_UP;
				const Vec toThin   = TOWARDS;
				const Vec toMiddle = Normal(Cross(toThin, toLong));

				// R = D * E^T: takes each axis to its place
				pose = FromColumns(toLong, toMiddle, toThin) * FromColumns(longAxis, middle, thinAxis).Transpose();
				logger::info("[Icons] posed meshes\\{}: {} shapes ({} skipped), {} points, axes {:.1f}/{:.1f}/{:.1f}", a_name, shapes, skipped,
					points.size(), std::sqrt(values[0] / points.size()), std::sqrt(std::max(0.0, values[1]) / points.size()),
					std::sqrt(std::max(0.0, values[2]) / points.size()));
			} else {
				logger::warn("[Icons] meshes\\{}: no readable vertices ({} shapes, {} skipped), shown as it lies", a_name, shapes, skipped);
			}

			// then the kind's own turn from the settings, round the screen's axes
			const auto& tweak = Settings::poses[a_kind];
			const auto  turn  = AxisAngle(TOWARDS, tweak.roll) * AxisAngle(SCREEN_UP, tweak.turn) * AxisAngle(SCREEN_RIGHT, tweak.tilt);
			return turn * pose;
		}

		// the mesh, cloned (the model cache hands back a template every placed copy shares), posed under a root of our own
		void Load(const std::string& a_key)
		{
			std::size_t kind = 0;
			std::string model;
			if (!SplitKey(a_key, kind, model)) {
				SetState(a_key, State::kFailed);
				return;
			}

			RE::NiPointer<RE::NiNode>              loaded;
			const RE::BSModelDB::DBTraits::ArgsType args{};
			const auto code = RE::BSModelDB::Demand(model.c_str(), loaded, args);
			if (code != RE::BSResource::ErrorCode::kNone || !loaded) {
				SetError(fmt::format("couldn't load meshes\\{} (error {})", model, std::to_underlying(code)));
				SetState(a_key, State::kFailed);
				return;
			}

			auto* clone = netimmerse_cast<RE::NiAVObject*>(loaded->Clone());
			if (!clone) {
				SetError(fmt::format("couldn't copy meshes\\{}", model));
				SetState(a_key, State::kFailed);
				return;
			}
			clone->local.rotate    = RE::NiMatrix3{};
			clone->local.translate = {};

			RE::NiPointer<RE::NiNode> root{ RE::NiNode::Create(1) };
			root->AttachChild(clone);
			RE::NiUpdateData update{};
			root->Update(update);

			clone->local.rotate = PoseFor(clone, kind, model);
			root->Update(update);

			logger::info("[Icons] loaded meshes\\{} as {}", model, Settings::POSE_NAMES[kind]);
			SetState(a_key, State::kLoaded);
			g_pending.push_back({ a_key, std::move(root), SETTLE_FRAMES });
		}

		struct RenderJob
		{
			std::string   key;
			std::uint32_t generation;
		};

		void OnRendered(const char* a_path, bool a_success, void* a_userdata)
		{
			std::unique_ptr<RenderJob> job{ static_cast<RenderJob*>(a_userdata) };
			if (!job || job->generation != g_generation.load()) {
				return;  // the cache was cleared meanwhile
			}
			if (a_success) {
				logger::info("[Icons] rendered {} -> {}", job->key, a_path ? a_path : "?");
			} else {
				SetError(fmt::format("FLICK couldn't render {}", job->key));
			}
			SetState(job->key, a_success ? State::kReady : State::kFailed);
		}

		void Render(Pending& a_pending)
		{
			std::string png;
			{
				std::scoped_lock lock{ g_lock };
				png = g_entries[a_pending.key].png;
			}
			std::error_code ec;
			std::filesystem::create_directories(std::filesystem::path(png).parent_path(), ec);

			auto* job = new RenderJob{ a_pending.key, g_generation.load() };

			FUCK::ModelRenderRequest request;
			request.model       = a_pending.root.get();
			request.path        = png.c_str();
			request.pixels      = PIXELS;
			request.yaw         = 0.0f;
			request.pitch       = 0.0f;
			request.margin      = MARGIN;
			request.transparent = true;
			request.userdata    = job;
			request.callback    = &OnRendered;

			logger::info("[Icons] rendering {} -> {}", a_pending.key, png);
			if (!FUCK::RenderModel(request)) {
				delete job;
				SetError(fmt::format("FLICK refused to render {}", a_pending.key));
				SetState(a_pending.key, State::kFailed);
				return;
			}
			SetState(a_pending.key, State::kRendering);
		}

		void Clear(int a_kind)
		{
			std::error_code ec;
			if (a_kind < 0) {
				std::filesystem::remove_all(Folder(), ec);
			} else {
				std::filesystem::remove_all(Folder() / FolderName(static_cast<std::size_t>(a_kind)), ec);
			}
			const auto prefix = fmt::format("{}|", a_kind);
			const auto mine   = [&](const std::string& a_key) { return a_kind < 0 || a_key.starts_with(prefix); };
			std::erase_if(g_queue, mine);
			std::erase_if(g_pending, [&](const Pending& a_p) { return mine(a_p.key); });
			++g_generation;
			std::scoped_lock lock{ g_lock };
			std::erase_if(g_entries, [&](const auto& a_entry) { return mine(a_entry.first); });
			g_lastError.clear();
			logger::info("[Icons] cleared the pictures of {}", a_kind < 0 ? "everything" : Settings::POSE_NAMES[a_kind]);
		}

		int KindOf(RE::TESForm* a_form)
		{
			if (auto* weapon = a_form->As<RE::TESObjectWEAP>()) {
				const auto type = weapon->GetWeaponType();
				return std::to_underlying(type == RE::WEAPON_TYPE::kBow || type == RE::WEAPON_TYPE::kCrossbow ? Kind::kBow : Kind::kWeapon);
			}
			if (a_form->Is(RE::FormType::Light)) {
				return std::to_underlying(Kind::kTorch);
			}
			if (auto* armor = a_form->As<RE::TESObjectARMO>()) {
				using S = RE::BIPED_MODEL::BipedObjectSlot;
				if (armor->IsShield()) {
					return std::to_underlying(Kind::kShield);
				}
				if (armor->HasPartOf(S::kBody)) {
					return std::to_underlying(Kind::kBody);
				}
				if (armor->HasPartOf(S::kHead) || armor->HasPartOf(S::kHair) || armor->HasPartOf(S::kCirclet)) {
					return std::to_underlying(Kind::kHead);
				}
				if (armor->HasPartOf(S::kHands)) {
					return std::to_underlying(Kind::kHands);
				}
				if (armor->HasPartOf(S::kFeet)) {
					return std::to_underlying(Kind::kFeet);
				}
				if (armor->HasPartOf(S::kAmulet)) {
					return std::to_underlying(Kind::kNeck);
				}
				if (armor->HasPartOf(S::kRing)) {
					return std::to_underlying(Kind::kRing);
				}
				return std::to_underlying(Kind::kBody);
			}
			return -1;
		}
	}

	void Tick()
	{
		if (const int clear = g_clear.exchange(-2); clear != -2) {
			Clear(clear);
		}

		auto* screen = CharacterScreen::GetSingleton();
		if (Settings::values.showIcons && screen->BoxesVisible()) {
			// what's on screen: each box's item, and everything in the open grid
			const auto snapshot = Equipment::Get();
			for (const auto& state : *snapshot) {
				Want(state.icon);
			}
			if (const int open = Grid::OpenBox(); open >= 0) {
				for (const auto& candidate : (*snapshot)[static_cast<std::size_t>(open)].candidates) {
					Want(candidate.icon);
				}
			}
		}

		for (int i = 0; i < LOADS_PER_FRAME && !g_queue.empty() && g_pending.size() < MAX_IN_FLIGHT; ++i) {
			const std::string key = std::move(g_queue.front());
			g_queue.pop_front();
			Load(key);
		}

		for (auto it = g_pending.begin(); it != g_pending.end();) {
			if (--it->frames <= 0) {
				Render(*it);
				it = g_pending.erase(it);
			} else {
				++it;
			}
		}
	}

	std::string ModelPath(RE::TESForm* a_form)
	{
		if (!a_form) {
			return {};
		}
		const char* model = nullptr;
		if (auto* armor = a_form->As<RE::TESObjectARMO>()) {
			// the ground model of the player's sex, or the other if that has none
			std::size_t sex = RE::SEXES::kMale;
			if (auto* base = RE::PlayerCharacter::GetSingleton()->GetActorBase(); base && base->GetSex() == RE::SEXES::kFemale) {
				sex = RE::SEXES::kFemale;
			}
			model = armor->worldModels[sex].GetModel();
			if (!model || !*model) {
				model = armor->worldModels[1 - sex].GetModel();
			}
		} else if (auto* weapon = a_form->As<RE::TESObjectWEAP>()) {
			model = static_cast<RE::TESModelTextureSwap*>(weapon)->GetModel();
		} else if (auto* light = a_form->As<RE::TESObjectLIGH>()) {
			model = static_cast<RE::TESModelTextureSwap*>(light)->GetModel();
		}
		return model && *model ? model : std::string{};
	}

	std::string KeyFor(RE::TESForm* a_form)
	{
		if (!a_form || !Settings::values.showIcons) {
			return {};
		}
		const int kind = KindOf(a_form);
		if (kind < 0) {
			return {};
		}
		const auto model = ModelPath(a_form);
		return model.empty() ? std::string{} : fmt::format("{}|{}", kind, model);
	}

	ImTextureID Get(const std::string& a_key)
	{
		if (a_key.empty() || !Settings::values.showIcons) {
			return ImTextureID{};
		}

		// render thread only. never freed, as FLICK may be gone by the time statics are destroyed at exit
		static auto*         images     = new std::unordered_map<std::string, FUCK::Image>();
		static std::uint32_t generation = 0;
		if (generation != g_generation.load()) {
			images->clear();
			generation = g_generation.load();
		}

		std::string png;
		{
			std::scoped_lock lock{ g_lock };
			const auto it = g_entries.find(a_key);
			if (it == g_entries.end() || it->second.state != State::kReady) {
				return ImTextureID{};
			}
			png = it->second.png;
		}

		auto& image = (*images)[a_key];
		if (!image.IsLoaded()) {
			FUCK::ImageRequest request;
			request.path       = png.c_str();
			request.background = true;
			image              = FUCK::Image::Request(request);
		}
		return image.IsReady() ? image.GetID() : ImTextureID{};
	}

	void ClearCache(int a_kind)
	{
		// a second request before the first is done widens to everything
		int expected = -2;
		if (!g_clear.compare_exchange_strong(expected, a_kind) && expected != a_kind) {
			g_clear = -1;
		}
	}

	Stats GetStats()
	{
		Stats stats;
		std::scoped_lock lock{ g_lock };
		for (const auto& [key, entry] : g_entries) {
			switch (entry.state) {
			case State::kReady:  ++stats.ready; break;
			case State::kFailed: ++stats.failed; break;
			default:             ++stats.working; break;
			}
		}
		stats.lastError = g_lastError;
		return stats;
	}
}
