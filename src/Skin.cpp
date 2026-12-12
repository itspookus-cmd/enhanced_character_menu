#include "Skin.h"

#include "ItemInfo.h"

#include <unordered_map>

namespace ECM::Skin
{
	namespace
	{
		constexpr std::array<const char*, std::to_underlying(Outline::kTotal)> OUTLINES{ "slot_acc", "slot_weapon", "slot_shield", "slot_ring",
			"slot_head", "slot_body", "slot_gaunt", "slot_boots", "slot_necklace" };
		constexpr int WASHES = 12;

		// the paper's size, for cutting square patches out of it
		constexpr float PAPER_W = 1376.0f;
		constexpr float PAPER_H = 768.0f;

		struct Loaded
		{
			FUCK::Image image;
			ImVec2      size{};
			bool        logged = false;
		};

		// never freed, as FLICK may be gone by the time statics are destroyed at exit
		std::unordered_map<std::string, Loaded>& Images()
		{
			static auto* images = new std::unordered_map<std::string, Loaded>();
			return *images;
		}

		Loaded* Get(const std::string& a_name)
		{
			auto& entry = Images()[a_name];
			if (!entry.image.IsLoaded()) {
				const auto         path = fmt::format("Data/SKSE/Plugins/EnhancedCharacterMenu/Skin/{}.png", a_name);
				FUCK::ImageRequest request;
				request.path       = path.c_str();
				request.background = true;
				entry.image        = FUCK::Image::Request(request);
			}
			if (!entry.image.IsReady()) {
				return nullptr;
			}
			if (entry.size.x <= 0.0f) {
				entry.size = entry.image.GetSize();
				if (!entry.logged) {
					entry.logged = true;
					logger::info("[Skin] loaded {} ({:.0f}x{:.0f})", a_name, entry.size.x, entry.size.y);
				}
			}
			return &entry;
		}

		std::uint32_t Mix(std::uint32_t a_seed)
		{
			a_seed ^= a_seed >> 16;
			a_seed *= 0x7FEB352Du;
			a_seed ^= a_seed >> 15;
			a_seed *= 0x846CA68Bu;
			a_seed ^= a_seed >> 16;
			return a_seed;
		}
	}

	void DrawPaper(ImVec2 a_min, ImVec2 a_max, std::uint32_t a_seed, float a_alpha)
	{
		auto* paper = Get("paper_parchment");
		if (!paper) {
			FUCK::DrawScreenRectFilled(a_min, a_max, IM_COL32(222, 206, 172, static_cast<int>(a_alpha * 255.0f)));
			return;
		}
		// a patch the tile's shape, about 220 paper pixels on its long side, somewhere on the sheet
		const float w      = a_max.x - a_min.x;
		const float h      = a_max.y - a_min.y;
		const float side   = 220.0f;
		const float patchW = w >= h ? side : side * w / std::max(1.0f, h);
		const float patchH = w >= h ? side * h / std::max(1.0f, w) : side;
		const auto  mixed  = Mix(a_seed);
		const float x      = static_cast<float>(mixed % 1000) / 1000.0f * (PAPER_W - patchW);
		const float y      = static_cast<float>((mixed / 1000) % 1000) / 1000.0f * (PAPER_H - patchH);
		FUCK::AddImage(paper->image.GetID(), a_min, a_max, ImVec2{ x / PAPER_W, y / PAPER_H },
			ImVec2{ (x + patchW) / PAPER_W, (y + patchH) / PAPER_H }, ImVec4{ 1.0f, 1.0f, 1.0f, a_alpha });
	}

	void DrawWash(ImVec2 a_min, ImVec2 a_max, std::uint32_t a_seed)
	{
		auto* wash = Get(fmt::format("wash_{}", Mix(a_seed + 7) % WASHES));
		if (!wash) {
			return;
		}
		const float w = a_max.x - a_min.x;
		const float h = a_max.y - a_min.y;
		const float inset = std::min(w, h) * 0.04f;
		FUCK::AddImage(wash->image.GetID(), ImVec2{ a_min.x + inset, a_min.y + inset }, ImVec2{ a_max.x - inset, a_max.y - inset },
			ImVec2{ 0.0f, 0.0f }, ImVec2{ 1.0f, 1.0f }, ImVec4{ 0.30f, 0.28f, 0.25f, 0.42f });
	}

	void DrawOutline(ImVec2 a_min, ImVec2 a_max, Outline a_outline, float a_alpha)
	{
		const auto index = std::to_underlying(a_outline);
		if (index >= OUTLINES.size()) {
			return;
		}
		auto* outline = Get(OUTLINES[index]);
		if (!outline || outline->size.x <= 0.0f || outline->size.y <= 0.0f) {
			return;
		}
		// fitted in 64% of the tile, keeping its shape
		const float w     = (a_max.x - a_min.x) * 0.64f;
		const float h     = (a_max.y - a_min.y) * 0.64f;
		const float scale = std::min(w / outline->size.x, h / outline->size.y);
		const ImVec2 size{ outline->size.x * scale, outline->size.y * scale };
		const ImVec2 centre{ (a_min.x + a_max.x) * 0.5f, (a_min.y + a_max.y) * 0.5f };
		FUCK::AddImage(outline->image.GetID(), ImVec2{ centre.x - size.x * 0.5f, centre.y - size.y * 0.5f },
			ImVec2{ centre.x + size.x * 0.5f, centre.y + size.y * 0.5f }, ImVec2{ 0.0f, 0.0f }, ImVec2{ 1.0f, 1.0f },
			ImVec4{ 0.34f, 0.30f, 0.25f, 0.55f * a_alpha });
	}

	void DrawFrame(ImVec2 a_min, ImVec2 a_max, bool a_strong, float a_scale)
	{
		const ImU32 colour = a_strong ? IM_COL32(52, 38, 24, 240) : IM_COL32(92, 74, 52, 170);
		FUCK::DrawScreenRect(a_min, a_max, colour, 0.0f, std::max(1.0f, (a_strong ? 2.0f : 1.2f) * a_scale));
	}

	void DrawTierCorner(ImVec2 a_min, ImVec2 a_max, std::uint8_t a_tier)
	{
		if (a_tier == std::to_underlying(ItemInfo::Tier::kCommon)) {
			return;
		}
		const float size   = std::min(a_max.x - a_min.x, a_max.y - a_min.y) * 0.17f;
		const ImU32 colour = ItemInfo::TierColour(static_cast<ItemInfo::Tier>(a_tier));
		const ImVec4 rgba{ ((colour >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f, ((colour >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f,
			((colour >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f, 1.0f };
		const float in = 2.0f;
		FUCK::DrawTriangleFilled(ImVec2{ a_max.x - size - in, a_min.y + in }, ImVec2{ a_max.x - in, a_min.y + in },
			ImVec2{ a_max.x - in, a_min.y + size + in }, rgba);
	}

	void PushText()
	{
		FUCK::PushStyleColor(ImGuiCol_Text, INK);
		FUCK::PushStyleColor(ImGuiCol_TextDisabled, INK_FAINT);
	}

	void PopText()
	{
		FUCK::PopStyleColor(2);
	}
}
