#include "GridIcons.h"

#include <cmath>
#include <cstring>
#include <filesystem>
#include <functional>
#include <fstream>
#include <thread>
#include <unordered_map>
#include <unordered_set>

#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_WRITE_NO_STDIO
#include <stb_image_write.h>

namespace ECM::GridIcons
{
	namespace
	{
		// Grid Inventory's record magics: 'FIC8' and 'FIC9' are written now (straight alpha); 'FIC5/6/7' are older,
		// chroma-keyed captures it still reads. FIC6/7/9 carry a 36-byte rotation block before the length
		constexpr std::uint32_t MAGIC_FIC5 = 0x35434946;
		constexpr std::uint32_t MAGIC_FIC6 = 0x36434946;
		constexpr std::uint32_t MAGIC_FIC7 = 0x37434946;
		constexpr std::uint32_t MAGIC_FIC8 = 0x38434946;
		constexpr std::uint32_t MAGIC_FIC9 = 0x39434946;

		constexpr std::uint32_t DXGI_R8G8B8A8_UNORM      = 28;
		constexpr std::uint32_t DXGI_R10G10B10A2_TYPELESS = 23;
		constexpr std::uint32_t DXGI_R10G10B10A2_UNORM   = 24;
		constexpr std::uint32_t DXGI_R10G10B10A2_UINT    = 25;
		constexpr std::uint32_t DXGI_B8G8R8A8_UNORM      = 87;
		constexpr std::uint32_t DXGI_B8G8R8X8_UNORM      = 88;

		bool KnownMagic(std::uint32_t a_m)
		{
			return a_m == MAGIC_FIC5 || a_m == MAGIC_FIC6 || a_m == MAGIC_FIC7 || a_m == MAGIC_FIC8 || a_m == MAGIC_FIC9;
		}
		bool HasRotationBlock(std::uint32_t a_m)
		{
			return a_m == MAGIC_FIC6 || a_m == MAGIC_FIC7 || a_m == MAGIC_FIC9;
		}
		bool TenBit(std::uint32_t a_fmt)
		{
			return a_fmt == DXGI_R10G10B10A2_TYPELESS || a_fmt == DXGI_R10G10B10A2_UNORM || a_fmt == DXGI_R10G10B10A2_UINT;
		}

		struct Record
		{
			std::uint64_t pixels = 0;  // file offset of the pixel bytes
			std::uint32_t w = 0, h = 0, fmt = 0, len = 0;
		};

		std::mutex                                g_lock;
		std::unordered_map<std::uint32_t, Record> g_index;  // by slot, the last record in the file wins
		std::unordered_set<std::uint32_t>         g_pack;   // slots in the icon pack
		Info                                      g_info;

		std::mutex       g_exportLock;
		ExportStatus     g_export;
		std::atomic_bool g_exporting{ false };

		// ---- ported from Grid Inventory's IconCache.cpp (GPL-3.0, skypia0147): IsSpellCapture, CaptureSourceOf,
		// ModelSlot32. Kept as close to the original as possible, so the slots agree. One difference: Grid Inventory
		// also checks a spell's display mesh exists on disk before using it; we assume it does.

		bool IsSpellCapture(const RE::TESForm* a_form)
		{
			return a_form && a_form->As<RE::SpellItem>() != nullptr && !a_form->Is(RE::FormType::Scroll);
		}

		// a spell has no model; Grid Inventory pictures its menu display object, or its first effect's
		RE::TESBoundObject* CaptureSourceOf(RE::TESBoundObject* a_obj)
		{
			if (!IsSpellCapture(a_obj)) {
				return a_obj;
			}
			auto* spell = a_obj->As<RE::SpellItem>();
			if (!spell) {
				return a_obj;
			}
			const auto renderable = [](RE::TESBoundObject* a_o) -> RE::TESBoundObject* {
				if (!a_o) {
					return nullptr;
				}
				const auto* model = a_o->As<RE::TESModel>();
				const char* path  = model ? model->GetModel() : nullptr;
				return path && path[0] ? a_o : nullptr;
			};
			if (auto* own = renderable(spell->GetMenuDisplayObject())) {
				return own;
			}
			for (const auto* effect : spell->effects) {
				if (!effect || !effect->baseEffect) {
					break;
				}
				if (auto* fx = renderable(effect->baseEffect->GetMenuDisplayObject())) {
					return fx;
				}
				break;
			}
			return a_obj;
		}

		std::uint32_t ModelSlot32(RE::TESBoundObject* a_in)
		{
			RE::TESBoundObject* obj      = CaptureSourceOf(a_in);
			const char*         p        = nullptr;
			const char*         p2       = nullptr;  // armour: the other sex's ground model
			std::uint32_t       altCount = 0;
			if (auto* armo = obj->As<RE::TESObjectARMO>()) {
				const auto& wm = armo->worldModels[RE::TESBipedModelForm::Sexes::kMale];
				const auto& wf = armo->worldModels[RE::TESBipedModelForm::Sexes::kFemale];
				p              = wm.GetModel();
				p2             = wf.GetModel();
				altCount       = wm.numAlternateTextures + wf.numAlternateTextures;
			} else if (const auto* mdl = skyrim_cast<RE::TESModel*>(obj)) {
				p = mdl->GetModel();
				if (const auto* swap = skyrim_cast<RE::TESModelTextureSwap*>(obj)) {
					altCount = swap->numAlternateTextures;
				}
			}
			if (!p || !*p) {
				return obj->GetFormID();
			}
			if (altCount > 0) {
				return obj->GetFormID();  // same nif, other pixels
			}
			std::uint32_t h    = 2166136261u;
			const auto    fold = [&h](const char* a_path) {
				const char* s = a_path;
				if (_strnicmp(s, "meshes", 6) == 0 && (s[6] == '\\' || s[6] == '/')) {
					s += 7;
				}
				for (; *s; ++s) {
					char c = *s;
					if (c >= 'A' && c <= 'Z') {
						c += 32;
					}
					if (c == '/') {
						c = '\\';
					}
					h = (h ^ static_cast<std::uint8_t>(c)) * 16777619u;
				}
			};
			fold(p);
			if (p2 && *p2) {
				h = (h ^ 0x1Fu) * 16777619u;
				fold(p2);
				if (_stricmp(p, p2) != 0) {
					auto*      pc     = RE::PlayerCharacter::GetSingleton();
					auto*      base   = pc ? pc->GetActorBase() : nullptr;
					const bool female = base && base->GetSex() == RE::SEX::kFemale;
					h                 = (h ^ (female ? 0xF1u : 0x4Du)) * 16777619u;
				}
			}
			return h;
		}
		// ---- end of the ported code

		std::unordered_set<std::uint32_t> ListPack()
		{
			std::unordered_set<std::uint32_t> pack;
			std::error_code                   ec;
			for (const auto& entry : std::filesystem::directory_iterator(PACK_DIR, ec)) {
				const auto& path = entry.path();
				const auto  stem = path.stem().string();
				if (path.extension() != ".png" || stem.size() != 8) {
					continue;
				}
				char*      end  = nullptr;
				const auto slot = std::strtoul(stem.c_str(), &end, 16);
				if (end && *end == '\0' && slot != 0) {
					pack.insert(static_cast<std::uint32_t>(slot));
				}
			}
			return pack;
		}

		void Scan()
		{
			std::unordered_map<std::uint32_t, Record> index;
			Info                                      info;
			info.scanned = true;

			std::ifstream in(PAK_PATH, std::ios::binary);
			if (in) {
				info.found = true;
				in.seekg(0, std::ios::end);
				const auto size = static_cast<std::uint64_t>(in.tellg());
				in.seekg(0);
				while (true) {
					const auto    off   = static_cast<std::uint64_t>(in.tellg());
					std::uint32_t magic = 0, w = 0, h = 0, fmt = 0, len = 0;
					std::uint64_t key   = 0;
					if (!in.read(reinterpret_cast<char*>(&magic), 4) || !KnownMagic(magic) || !in.read(reinterpret_cast<char*>(&key), 8) ||
						!in.read(reinterpret_cast<char*>(&w), 4) || !in.read(reinterpret_cast<char*>(&h), 4) ||
						!in.read(reinterpret_cast<char*>(&fmt), 4)) {
						break;  // the end, or a torn tail
					}
					std::uint64_t header = 4 + 8 + 4 * 3;
					if (HasRotationBlock(magic)) {
						in.seekg(36, std::ios::cur);
						header += 36;
					}
					if (!in.read(reinterpret_cast<char*>(&len), 4)) {
						break;
					}
					header += 4;
					if (w == 0 || h == 0 || w > 2048 || h > 2048 || len != w * h * 4 || off + header + len > size) {
						break;  // corrupt: stop, as Grid Inventory does
					}
					++info.records;
					if (TenBit(fmt)) {
						++info.skipped;
					} else {
						index[static_cast<std::uint32_t>(key >> 32)] = Record{ off + header, w, h, fmt, len };
					}
					in.seekg(static_cast<std::streamoff>(off + header + len));
				}
			}
			info.slots = index.size();
			logger::info("[GridIcons] {}: {} pictures, {} items{}", PAK_PATH, info.records, info.slots,
				info.found ? (info.skipped ? fmt::format(", {} 10-bit captures skipped", info.skipped) : std::string{}) : " (not found)");

			auto pack = ListPack();
			info.pack = pack.size();
			logger::info("[GridIcons] icon pack {}: {} pictures", PACK_DIR, info.pack);

			std::scoped_lock lock{ g_lock };
			g_index = std::move(index);
			g_pack  = std::move(pack);
			g_info  = info;
		}

		// a slot's pixels as straight RGBA
		bool ReadRgba(std::uint32_t a_slot, std::uint32_t& a_w, std::uint32_t& a_h, std::vector<std::uint8_t>& a_pixels, std::string& a_error)
		{
			Record record;
			{
				std::scoped_lock lock{ g_lock };
				const auto       it = g_index.find(a_slot);
				if (it == g_index.end()) {
					a_error = fmt::format("no picture for {:08X} in the pak", a_slot);
					return false;
				}
				record = it->second;
			}
			a_pixels.resize(record.len);
			std::ifstream in(PAK_PATH, std::ios::binary);
			in.seekg(static_cast<std::streamoff>(record.pixels));
			if (!in || !in.read(reinterpret_cast<char*>(a_pixels.data()), record.len)) {
				a_error = fmt::format("couldn't read {:08X} from the pak (was it rewritten?)", a_slot);
				return false;
			}
			// the PNG wants RGBA; Grid Inventory stores the capture's own channel order
			if (record.fmt == DXGI_B8G8R8A8_UNORM || record.fmt == DXGI_B8G8R8X8_UNORM) {
				for (std::size_t i = 0; i + 3 < a_pixels.size(); i += 4) {
					std::swap(a_pixels[i], a_pixels[i + 2]);
				}
			}
			a_w = record.w;
			a_h = record.h;
			return true;
		}

		// shrinks to fit a_max a side, averaging with alpha weights so transparent pixels don't darken the edges
		std::vector<std::uint8_t> Shrink(const std::vector<std::uint8_t>& a_src, std::uint32_t a_w, std::uint32_t a_h, std::uint32_t a_max,
			std::uint32_t& a_outW, std::uint32_t& a_outH)
		{
			if (std::max(a_w, a_h) <= a_max) {
				a_outW = a_w;
				a_outH = a_h;
				return a_src;
			}
			const double scale = static_cast<double>(a_max) / std::max(a_w, a_h);
			a_outW             = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::lround(a_w * scale)));
			a_outH             = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::lround(a_h * scale)));
			std::vector<std::uint8_t> out(static_cast<std::size_t>(a_outW) * a_outH * 4);
			for (std::uint32_t y = 0; y < a_outH; ++y) {
				const std::uint32_t y0 = y * a_h / a_outH;
				const std::uint32_t y1 = std::max(y0 + 1, (y + 1) * a_h / a_outH);
				for (std::uint32_t x = 0; x < a_outW; ++x) {
					const std::uint32_t x0 = x * a_w / a_outW;
					const std::uint32_t x1 = std::max(x0 + 1, (x + 1) * a_w / a_outW);
					double              r = 0, g = 0, b = 0, a = 0;
					std::uint32_t       n = 0;
					for (std::uint32_t sy = y0; sy < y1; ++sy) {
						for (std::uint32_t sx = x0; sx < x1; ++sx) {
							const auto*  p     = &a_src[(static_cast<std::size_t>(sy) * a_w + sx) * 4];
							const double alpha = p[3];
							r += p[0] * alpha;
							g += p[1] * alpha;
							b += p[2] * alpha;
							a += alpha;
							++n;
						}
					}
					auto* q = &out[(static_cast<std::size_t>(y) * a_outW + x) * 4];
					if (a > 0) {
						q[0] = static_cast<std::uint8_t>(std::clamp(r / a, 0.0, 255.0));
						q[1] = static_cast<std::uint8_t>(std::clamp(g / a, 0.0, 255.0));
						q[2] = static_cast<std::uint8_t>(std::clamp(b / a, 0.0, 255.0));
					}
					q[3] = static_cast<std::uint8_t>(std::lround(a / n));
				}
			}
			return out;
		}

		bool WritePng(const std::string& a_path, std::uint32_t a_w, std::uint32_t a_h, const std::vector<std::uint8_t>& a_pixels,
			std::string& a_error)
		{
			std::error_code ec;
			std::filesystem::create_directories(std::filesystem::path(a_path).parent_path(), ec);
			// written through our own stream: stb's file writer takes a narrow path, which breaks on non-ASCII folders
			std::ofstream out(std::filesystem::path(a_path), std::ios::binary | std::ios::trunc);
			if (!out) {
				a_error = fmt::format("couldn't create {}", a_path);
				return false;
			}
			const auto write = [](void* a_context, void* a_data, int a_size) {
				static_cast<std::ofstream*>(a_context)->write(static_cast<const char*>(a_data), a_size);
			};
			const int ok = stbi_write_png_to_func(write, &out, static_cast<int>(a_w), static_cast<int>(a_h), 4, a_pixels.data(),
				static_cast<int>(a_w * 4));
			out.close();
			if (!ok || !out) {
				a_error = fmt::format("couldn't write {}", a_path);
				std::filesystem::remove(a_path, ec);
				return false;
			}
			return true;
		}

		// what everybody has: the same rule as Grid Inventory's own shipping pak (its ShippableSource)
		bool Shippable(const RE::TESForm* a_form)
		{
			const auto* file = a_form ? a_form->GetFile(0) : nullptr;
			if (!file) {
				return false;
			}
			const std::string_view name = file->GetFilename();
			for (const std::string_view base : { "Skyrim.esm", "Update.esm", "Dawnguard.esm", "HearthFires.esm", "Dragonborn.esm" }) {
				if (name.size() == base.size() && _strnicmp(name.data(), base.data(), base.size()) == 0) {
					return true;
				}
			}
			return name.size() > 2 && _strnicmp(name.data(), "cc", 2) == 0;
		}

		// armour with different male and female ground models: its slot depends on who is wearing it, so a picture
		// made on one character would be wrong on another. Grid Inventory's shipping pak leaves these out too
		bool SexSpecific(RE::TESBoundObject* a_obj)
		{
			auto* armo = a_obj ? a_obj->As<RE::TESObjectARMO>() : nullptr;
			if (!armo) {
				return false;
			}
			const char* m = armo->worldModels[RE::TESBipedModelForm::Sexes::kMale].GetModel();
			const char* f = armo->worldModels[RE::TESBipedModelForm::Sexes::kFemale].GetModel();
			return m && *m && f && *f && _stricmp(m, f) != 0;
		}

		void SetExport(const std::function<void(ExportStatus&)>& a_change)
		{
			std::scoped_lock lock{ g_exportLock };
			a_change(g_export);
		}

		void ExportWorker(std::vector<std::uint32_t> a_slots)
		{
			std::error_code ec;
			std::filesystem::create_directories(PACK_DIR, ec);
			int           written = 0, missing = 0, failed = 0;
			std::uint64_t bytes   = 0;
			for (const auto slot : a_slots) {
				std::uint32_t             w = 0, h = 0, ow = 0, oh = 0;
				std::vector<std::uint8_t> pixels;
				std::string               error;
				if (!Has(slot)) {
					++missing;
				} else if (!ReadRgba(slot, w, h, pixels, error)) {
					++failed;
					logger::warn("[GridIcons] export: {}", error);
				} else {
					const auto shrunk = Shrink(pixels, w, h, PACK_PIXELS, ow, oh);
					const auto path  = PackPng(slot);
					if (WritePng(path, ow, oh, shrunk, error)) {
						++written;
						bytes += std::filesystem::file_size(path, ec);
					} else {
						++failed;
						logger::warn("[GridIcons] export: {}", error);
					}
				}
				SetExport([&](ExportStatus& s) {
					s.written = written;
					s.missing = missing;
					s.bytes   = bytes;
				});
			}
			const auto message = fmt::format("Wrote {} pictures ({:.1f} MB) to {}. {} items had no picture in Grid Inventory's file{}.", written,
				bytes / (1024.0 * 1024.0), PACK_DIR, missing, failed ? fmt::format(", {} failed (see the log)", failed) : std::string{});
			logger::info("[GridIcons] export: {}", message);
			SetExport([&](ExportStatus& s) {
				s.running = false;
				s.done    = true;
				s.message = message;
			});
			{
				auto pack = ListPack();
				std::scoped_lock lock{ g_lock };
				g_info.pack = pack.size();
				g_pack      = std::move(pack);
			}
			g_exporting = false;
		}

		// main thread: every slot the boxes could show for base game, DLC and Creation Club items
		void CollectAndExport()
		{
			EnsureScanned();
			auto* dh = RE::TESDataHandler::GetSingleton();
			if (!dh || !GetInfo().found) {
				SetExport([](ExportStatus& s) {
					s.running = false;
					s.done    = true;
					s.message = "Grid Inventory's icon file wasn't found, so there's nothing to make the pack from.";
				});
				g_exporting = false;
				return;
			}

			std::unordered_set<std::uint32_t> slots;
			int                               sexSpecific = 0;
			const auto consider = [&](RE::TESBoundObject* a_obj) {
				if (!a_obj || !Shippable(a_obj)) {
					return;
				}
				const char* name = a_obj->GetName();
				if (!name || !*name) {
					return;
				}
				if (SexSpecific(a_obj)) {
					++sexSpecific;
					return;
				}
				if (const auto slot = ModelSlot32(a_obj)) {
					slots.insert(slot);
				}
			};
			for (auto* armo : dh->GetFormArray<RE::TESObjectARMO>()) {
				if (armo && armo->GetPlayable()) {
					consider(armo);
				}
			}
			for (auto* weap : dh->GetFormArray<RE::TESObjectWEAP>()) {
				if (weap && weap->GetPlayable()) {
					consider(weap);
				}
			}
			for (auto* ligh : dh->GetFormArray<RE::TESObjectLIGH>()) {
				if (ligh && ligh->CanBeCarried()) {
					consider(ligh);
				}
			}
			for (auto* spell : dh->GetFormArray<RE::SpellItem>()) {
				if (!spell || spell->Is(RE::FormType::Scroll)) {
					continue;
				}
				using T = RE::MagicSystem::SpellType;
				const auto type = spell->GetSpellType();
				if (type == T::kSpell || type == T::kPower || type == T::kLesserPower || type == T::kVoicePower) {
					consider(spell);
				}
			}

			std::vector<std::uint32_t> list(slots.begin(), slots.end());
			logger::info("[GridIcons] export: {} pictures wanted, {} sex-specific armours left out", list.size(), sexSpecific);
			SetExport([&](ExportStatus& s) {
				s.total       = static_cast<int>(list.size());
				s.sexSpecific = sexSpecific;
			});
			std::thread(ExportWorker, std::move(list)).detach();
		}
	}

	std::uint32_t SlotFor(RE::TESForm* a_form)
	{
		auto* bound = a_form ? a_form->As<RE::TESBoundObject>() : nullptr;
		return bound ? ModelSlot32(bound) : 0;
	}

	void EnsureScanned()
	{
		bool scanned = false;
		{
			std::scoped_lock lock{ g_lock };
			scanned = g_info.scanned;
		}
		if (!scanned) {
			Scan();
		}
	}

	void Rescan()
	{
		Scan();
	}

	bool Has(std::uint32_t a_slot)
	{
		std::scoped_lock lock{ g_lock };
		return a_slot != 0 && g_index.contains(a_slot);
	}

	bool ExtractPng(std::uint32_t a_slot, const std::string& a_path, std::string& a_error)
	{
		std::uint32_t             w = 0, h = 0;
		std::vector<std::uint8_t> pixels;
		return ReadRgba(a_slot, w, h, pixels, a_error) && WritePng(a_path, w, h, pixels, a_error);
	}

	bool InPack(std::uint32_t a_slot)
	{
		std::scoped_lock lock{ g_lock };
		return a_slot != 0 && g_pack.contains(a_slot);
	}

	std::string PackPng(std::uint32_t a_slot)
	{
		return fmt::format("{}/{:08X}.png", PACK_DIR, a_slot);
	}

	void StartExport()
	{
		if (g_exporting.exchange(true)) {
			return;
		}
		SetExport([](ExportStatus& s) {
			s         = ExportStatus{};
			s.running = true;
		});
		// one-shot: it doesn't queue itself again
		SKSE::GetTaskInterface()->AddTask([] { CollectAndExport(); });
	}

	ExportStatus GetExportStatus()
	{
		std::scoped_lock lock{ g_exportLock };
		return g_export;
	}

	Info GetInfo()
	{
		std::scoped_lock lock{ g_lock };
		return g_info;
	}
}
