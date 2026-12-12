#include "GridIcons.h"

#include <cstring>
#include <filesystem>
#include <fstream>
#include <unordered_map>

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

		std::mutex                                  g_lock;
		std::unordered_map<std::uint32_t, Record>   g_index;  // by slot, the last record in the file wins
		Info                                        g_info;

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

			std::scoped_lock lock{ g_lock };
			g_index = std::move(index);
			g_info  = info;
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
		Record record;
		{
			std::scoped_lock lock{ g_lock };
			const auto it = g_index.find(a_slot);
			if (it == g_index.end()) {
				a_error = fmt::format("no picture for {:08X} in the pak", a_slot);
				return false;
			}
			record = it->second;
		}

		std::vector<std::uint8_t> pixels(record.len);
		{
			std::ifstream in(PAK_PATH, std::ios::binary);
			in.seekg(static_cast<std::streamoff>(record.pixels));
			if (!in || !in.read(reinterpret_cast<char*>(pixels.data()), record.len)) {
				a_error = fmt::format("couldn't read {:08X} from the pak (was it rewritten?)", a_slot);
				return false;
			}
		}

		// the PNG wants RGBA; Grid Inventory stores the capture's own channel order
		if (record.fmt == DXGI_B8G8R8A8_UNORM || record.fmt == DXGI_B8G8R8X8_UNORM) {
			for (std::size_t i = 0; i + 3 < pixels.size(); i += 4) {
				std::swap(pixels[i], pixels[i + 2]);
			}
		}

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
		const int ok = stbi_write_png_to_func(write, &out, static_cast<int>(record.w), static_cast<int>(record.h), 4, pixels.data(),
			static_cast<int>(record.w * 4));
		out.close();
		if (!ok || !out) {
			a_error = fmt::format("couldn't write {}", a_path);
			std::filesystem::remove(a_path, ec);
			return false;
		}
		return true;
	}

	Info GetInfo()
	{
		std::scoped_lock lock{ g_lock };
		return g_info;
	}
}
