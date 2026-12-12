#include "Icons.h"

#include "CharacterScreen.h"
#include "Equipment.h"
#include "Grid.h"
#include "GridIcons.h"
#include "Settings.h"

#include "API/FUCK_ModelRender.h"

#include <cctype>
#include <deque>
#include <filesystem>
#include <unordered_map>

namespace ECM::Icons
{
	namespace
	{
		// bump to render every picture again after a change to how they're made
		constexpr int VERSION = 1;

		constexpr std::uint32_t PIXELS            = 256;
		constexpr float         MARGIN            = 1.08f;
		constexpr int           SETTLE_FRAMES     = 8;  // frames between loading a mesh and photographing it, for its textures
		constexpr int           LOADS_PER_FRAME   = 2;
		constexpr std::size_t   MAX_IN_FLIGHT     = 8;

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
		std::unordered_map<std::string, Entry> g_entries;  // by mesh path as stored on the form
		std::string                            g_lastError;
		std::atomic_bool                       g_clear{ false };
		std::atomic<std::uint32_t>             g_generation{ 0 };

		// main thread only
		struct Pending
		{
			std::string               model;
			RE::NiPointer<RE::NiNode> root;
			int                       frames = SETTLE_FRAMES;
		};
		std::deque<std::string> g_queue;     // meshes to render
		std::deque<std::string> g_extracts;  // Grid Inventory pictures to copy out of its pak
		std::vector<Pending>    g_pending;

		constexpr int              EXTRACTS_PER_FRAME = 6;
		constexpr std::string_view GI_PREFIX          = "gi:";  // from the player's Grid Inventory pak
		constexpr std::string_view PACK_PREFIX        = "pk:";  // from the icon pack that ships with the mod

		bool IsGridKey(std::string_view a_key) { return a_key.starts_with(GI_PREFIX); }
		bool IsPackKey(std::string_view a_key) { return a_key.starts_with(PACK_PREFIX); }

		std::uint32_t SlotOf(const std::string& a_key)
		{
			return static_cast<std::uint32_t>(std::strtoul(a_key.c_str() + 3, nullptr, 16));
		}

		std::filesystem::path Folder()
		{
			return std::filesystem::current_path() / "Data" / "SKSE" / "Plugins" / "EnhancedCharacterMenu" / "Icons";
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

		// one file per mesh and angle, so changing the angle renders afresh without touching the old ones
		std::string PngPath(const std::string& a_model)
		{
			const auto& v   = Settings::values;
			const auto  key = fmt::format("{}|{:.1f}|{:.1f}|{}|{}", a_model, v.iconYaw, v.iconPitch, PIXELS, VERSION);
			return (Folder() / fmt::format("{:016X}.png", Fnv1a(key))).string();
		}

		void SetError(std::string a_error)
		{
			logger::warn("[Icons] {}", a_error);
			std::scoped_lock lock{ g_lock };
			g_lastError = std::move(a_error);
		}

		void SetState(const std::string& a_model, State a_state)
		{
			std::scoped_lock lock{ g_lock };
			g_entries[a_model].state = a_state;
		}

		// asks for a picture: ready at once if it's on disk, otherwise queued to be copied out of the pak or rendered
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
			const bool grid = IsGridKey(a_key);
			const bool pack = IsPackKey(a_key);
			Entry      entry;
			if (pack) {
				entry.png = GridIcons::PackPng(SlotOf(a_key));
			} else if (grid) {
				entry.png = (Folder() / "GridInventory" / fmt::format("{}.png", a_key.substr(GI_PREFIX.size()))).string();
			} else {
				entry.png = PngPath(a_key);
			}
			std::error_code ec;
			const bool      exists = std::filesystem::exists(entry.png, ec);
			entry.state            = exists ? State::kReady : (pack ? State::kFailed : State::kQueued);
			if (entry.state == State::kQueued) {
				(grid ? g_extracts : g_queue).push_back(a_key);
			}
			std::scoped_lock lock{ g_lock };
			g_entries.emplace(a_key, std::move(entry));
		}

		void Extract(const std::string& a_key)
		{
			std::string png;
			{
				std::scoped_lock lock{ g_lock };
				png = g_entries[a_key].png;
			}
			const auto  slot = SlotOf(a_key);
			std::string error;
			if (GridIcons::ExtractPng(slot, png, error)) {
				logger::info("[Icons] copied Grid Inventory's picture {} -> {}", a_key, png);
				SetState(a_key, State::kReady);
			} else {
				SetError(error);
				SetState(a_key, State::kFailed);
			}
		}

		// the mesh, cloned (the model cache hands back a template every placed copy shares), turned as the game's preview
		// turns it, under a root of our own
		void Load(const std::string& a_model)
		{
			RE::NiPointer<RE::NiNode>              loaded;
			const RE::BSModelDB::DBTraits::ArgsType args{};
			const auto code = RE::BSModelDB::Demand(a_model.c_str(), loaded, args);
			if (code != RE::BSResource::ErrorCode::kNone || !loaded) {
				SetError(fmt::format("couldn't load meshes\\{} (error {})", a_model, std::to_underlying(code)));
				SetState(a_model, State::kFailed);
				return;
			}

			auto* clone = netimmerse_cast<RE::NiAVObject*>(loaded->Clone());
			if (!clone) {
				SetError(fmt::format("couldn't copy meshes\\{}", a_model));
				SetState(a_model, State::kFailed);
				return;
			}

			bool marked = false;
			if (const auto* marker = clone->GetExtraData<RE::BSInvMarker>("INV")) {
				const auto angles = marker->GetRotationEulerAnglesXYZ();
				clone->local.rotate.SetEulerAnglesXYZ(angles.x, angles.y, angles.z);
				marked = true;
			}
			clone->local.translate = {};

			RE::NiPointer<RE::NiNode> root{ RE::NiNode::Create(1) };
			root->AttachChild(clone);
			RE::NiUpdateData update{};
			root->Update(update);

			logger::info("[Icons] loaded meshes\\{}{}", a_model, marked ? "" : " (no inventory angle in the mesh, shown as it lies)");
			SetState(a_model, State::kLoaded);
			g_pending.push_back({ a_model, std::move(root), SETTLE_FRAMES });
		}

		struct RenderJob
		{
			std::string model;
			std::uint32_t generation;
		};

		void OnRendered(const char* a_path, bool a_success, void* a_userdata)
		{
			std::unique_ptr<RenderJob> job{ static_cast<RenderJob*>(a_userdata) };
			if (!job || job->generation != g_generation.load()) {
				return;  // the cache was cleared meanwhile
			}
			if (a_success) {
				logger::info("[Icons] rendered {} -> {}", job->model, a_path ? a_path : "?");
			} else {
				SetError(fmt::format("FLICK couldn't render meshes\\{}", job->model));
			}
			SetState(job->model, a_success ? State::kReady : State::kFailed);
		}

		void Render(Pending& a_pending)
		{
			std::string png;
			{
				std::scoped_lock lock{ g_lock };
				png = g_entries[a_pending.model].png;
			}
			std::error_code ec;
			std::filesystem::create_directories(Folder(), ec);

			auto* job = new RenderJob{ a_pending.model, g_generation.load() };

			FUCK::ModelRenderRequest request;
			request.model       = a_pending.root.get();
			request.path        = png.c_str();
			request.pixels      = PIXELS;
			request.yaw         = Settings::values.iconYaw;
			request.pitch       = Settings::values.iconPitch;
			request.margin      = MARGIN;
			request.transparent = true;
			request.userdata    = job;
			request.callback    = &OnRendered;

			logger::info("[Icons] rendering meshes\\{} -> {}", a_pending.model, png);
			if (!FUCK::RenderModel(request)) {
				delete job;
				SetError(fmt::format("FLICK refused to render meshes\\{}", a_pending.model));
				SetState(a_pending.model, State::kFailed);
				return;
			}
			SetState(a_pending.model, State::kRendering);
		}

		void Clear()
		{
			std::error_code ec;
			std::filesystem::remove_all(Folder(), ec);
			g_queue.clear();
			g_extracts.clear();
			g_pending.clear();
			GridIcons::Rescan();
			++g_generation;
			std::scoped_lock lock{ g_lock };
			g_entries.clear();
			g_lastError.clear();
			logger::info("[Icons] cleared the picture cache");
		}

	}

	void Tick()
	{
		if (g_clear.exchange(false)) {
			Clear();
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

		for (int i = 0; i < EXTRACTS_PER_FRAME && !g_extracts.empty(); ++i) {
			const std::string key = std::move(g_extracts.front());
			g_extracts.pop_front();
			Extract(key);
		}

		for (int i = 0; i < LOADS_PER_FRAME && !g_queue.empty() && g_pending.size() < MAX_IN_FLIGHT; ++i) {
			const std::string model = std::move(g_queue.front());
			g_queue.pop_front();
			Load(model);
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
		if (Settings::values.iconSource == 0) {
			GridIcons::EnsureScanned();
			const auto slot = GridIcons::SlotFor(a_form);
			if (GridIcons::Has(slot)) {
				return fmt::format("{}{:08X}", GI_PREFIX, slot);  // the player's own captures come first
			}
			if (GridIcons::InPack(slot)) {
				return fmt::format("{}{:08X}", PACK_PREFIX, slot);
			}
			return Settings::values.renderMissing ? ModelPath(a_form) : std::string{};
		}
		return ModelPath(a_form);
	}

	ImTextureID Get(const std::string& a_model)
	{
		if (a_model.empty() || !Settings::values.showIcons) {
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
			const auto it = g_entries.find(a_model);
			if (it == g_entries.end() || it->second.state != State::kReady) {
				return ImTextureID{};
			}
			png = it->second.png;
		}

		auto& image = (*images)[a_model];
		if (!image.IsLoaded()) {
			FUCK::ImageRequest request;
			request.path       = png.c_str();
			request.background = true;
			image              = FUCK::Image::Request(request);
		}
		return image.IsReady() ? image.GetID() : ImTextureID{};
	}

	void ClearCache()
	{
		g_clear = true;
	}

	Stats GetStats()
	{
		Stats stats;
		std::scoped_lock lock{ g_lock };
		for (const auto& [model, entry] : g_entries) {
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
