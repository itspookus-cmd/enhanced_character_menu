#include "Grid.h"

#include "BoxWindows.h"
#include "CharacterScreen.h"
#include "DrawUtil.h"
#include "Equipment.h"
#include "Icons.h"
#include "ItemInfo.h"
#include "Skin.h"
#include "Settings.h"

namespace ECM::Grid
{
	using namespace DrawUtil;

	namespace
	{
		// how long the grid stays open after the cursor leaves both it and its box, in seconds
		constexpr double CLOSE_DELAY = 0.35;

		std::atomic_int  g_open{ -1 };
		std::atomic_bool g_hovered{ false };

		// render thread only
		double g_lastInside = 0.0;
		int    g_scrollRow  = 0;

		struct Layout
		{
			ImVec2 min;
			ImVec2 max;
			float  cell    = 0.0f;
			float  gap     = 0.0f;
			float  inner   = 0.0f;
			float  header  = 0.0f;
			float  footer  = 0.0f;
			float  spacing = 0.0f;  // between the box and the grid
			int    columns = 1;
			int    rows    = 1;
			int    visibleRows = 1;
		};

		Layout Compute(std::size_t a_box, std::size_t a_count)
		{
			const auto&  v       = Settings::values;
			const float  scale   = StageScale();
			const ImVec2 display = FUCK::GetDisplaySize();
			const auto   box     = BoxWindows::BoxRect(a_box);
			const float  boxPx   = box.max.x - box.min.x;

			Layout l;
			l.cell    = v.boxSize * v.gridCellScale * scale;
			l.gap     = std::max(2.0f, 6.0f * scale);
			l.inner   = std::max(4.0f, 8.0f * scale);
			l.header  = std::max(16.0f, 22.0f * scale);
			l.spacing = CountAreaWidth(boxPx) + std::max(4.0f, 8.0f * scale);

			const int n   = static_cast<int>(std::max<std::size_t>(a_count, 1));
			l.columns     = std::clamp(v.gridColumns, 1, n);
			l.rows        = (n + l.columns - 1) / l.columns;
			l.visibleRows = std::min(l.rows, v.gridRows);
			l.footer      = l.rows > l.visibleRows ? std::max(14.0f, 18.0f * scale) : 0.0f;

			float width        = l.inner * 2.0f + l.columns * l.cell + (l.columns - 1) * l.gap;
			const float height = l.inner * 2.0f + l.header + l.visibleRows * l.cell + (l.visibleRows - 1) * l.gap + l.footer;
			width              = std::max(width, 150.0f * scale);

			const bool left = Equipment::SLOTS[a_box].leftColumn;
			float      x    = left ? box.min.x - l.spacing - width : box.max.x + l.spacing;
			float      y    = box.min.y - l.header - l.inner;

			const float margin = 8.0f;
			x = std::clamp(x, margin, std::max(margin, display.x - width - margin));
			y = std::clamp(y, margin, std::max(margin, display.y - height - margin));

			l.min = ImVec2{ x, y };
			l.max = ImVec2{ x + width, y + height };
			return l;
		}

		bool HasGrid(std::size_t a_box)
		{
			return Equipment::SLOTS[a_box].slot != Equipment::Slot::kRing2;
		}

		void Close()
		{
			g_open    = -1;
			g_hovered = false;
		}

		const char* KindLabel(const Equipment::Candidate& a_c, Equipment::Slot a_slot)
		{
			switch (a_c.kind) {
			case Equipment::Kind::kShout: return "Shout";
			case Equipment::Kind::kSpell: return a_slot == Equipment::Slot::kPower ? "Power" : "Spell";
			default:                      return nullptr;
			}
		}

		bool CanUnequip(const Equipment::Candidate& a_c, Equipment::Slot a_slot)
		{
			// the game has no way to take a power or shout off, only to swap it
			return a_slot != Equipment::Slot::kPower && a_c.kind != Equipment::Kind::kShout;
		}

		class GridWindow final : public FUCK::IWindow
		{
		public:
			const char* Id() const override { return "ECM_Grid"; }
			const char* Title() const override { return "Equipment grid"; }

			// also where the grid decides to close: when the cursor's been off both the grid and its box for a moment
			bool IsOpen() const override
			{
				if (!CharacterScreen::GetSingleton()->BoxesVisible() || Settings::editLayout.load()) {
					Close();
					return false;
				}
				const int open = g_open.load();
				if (open < 0) {
					return false;
				}

				const auto   snapshot = Equipment::Get();
				const auto   layout   = Compute(static_cast<std::size_t>(open), (*snapshot)[open].candidates.size());
				const auto   box      = BoxWindows::BoxRect(static_cast<std::size_t>(open));
				const ImVec2 mouse    = FUCK::GetMousePos();
				const bool   inside   = InRect(mouse, box.min, box.max, 4.0f) || InRect(mouse, layout.min, layout.max, layout.spacing + 4.0f);

				const double now = FUCK::GetTime();
				if (inside) {
					g_lastInside = now;
				} else if (now - g_lastInside > CLOSE_DELAY) {
					Close();
					return false;
				}
				return true;
			}
			void SetOpen(bool a_open) override
			{
				if (!a_open) {
					Close();
				}
			}

			FUCK::WindowFlags GetFlags() const override
			{
				auto flags = FUCK::WindowFlags::kNoDecoration | FUCK::WindowFlags::kNoBackground | FUCK::WindowFlags::kNoResize |
				             FUCK::WindowFlags::kNoMove | FUCK::WindowFlags::kCustomPosition | FUCK::WindowFlags::kIgnoreUserScale |
				             FUCK::WindowFlags::kNoFocusOnAppearing;
				const int open = g_open.load();
				if (open < 0) {
					return flags | FUCK::WindowFlags::kPassInputToGame;
				}
				const auto snapshot = Equipment::Get();
				const auto layout   = Compute(static_cast<std::size_t>(open), (*snapshot)[open].candidates.size());
				if (!InRect(FUCK::GetMousePos(), layout.min, layout.max)) {
					flags = flags | FUCK::WindowFlags::kPassInputToGame;
				}
				return flags;
			}

			void Draw() override
			{
				const int open = g_open.load();
				if (open < 0) {
					return;
				}
				const auto  box      = static_cast<std::size_t>(open);
				const auto  snapshot = Equipment::Get();
				const auto& state    = (*snapshot)[box];
				const auto& items    = state.candidates;
				const auto& info     = Equipment::SLOTS[box];
				const auto  l        = Compute(box, items.size());

				const ImVec2 pad = FUCK::GetStyleVarVec(ImGuiStyleVar_WindowPadding);
				const ImVec2 windowPos{ l.min.x - pad.x, l.min.y - pad.y };
				FUCK::SetWindowPos(windowPos, ImGuiCond_Always);
				FUCK::SetWindowSize(ImVec2{ l.max.x - l.min.x + pad.x * 2.0f, l.max.y - l.min.y + pad.y * 2.0f }, ImGuiCond_Always);

				const ImVec2 mouse = FUCK::GetMousePos();
				g_hovered          = InRect(mouse, l.min, l.max);

				// the wheel scrolls a row at a time over the grid
				const int maxScroll = std::max(0, l.rows - l.visibleRows);
				if (g_hovered.load()) {
					const float wheel = FUCK::GetMouseWheel();
					if (wheel > 0.0f) {
						--g_scrollRow;
					} else if (wheel < 0.0f) {
						++g_scrollRow;
					}
				}
				g_scrollRow = std::clamp(g_scrollRow, 0, maxScroll);

				// the panel: a sheet of parchment under a dark brown frame, its text in ink
				Skin::DrawPaper(l.min, l.max, static_cast<std::uint32_t>(box) * 104729u + 3u);
				FUCK::DrawScreenRect(l.min, l.max, Colour(52, 38, 24, 0.9f), 0.0f, std::max(1.0f, 1.5f * StageScale()));
				Skin::PushText();
				struct PopInk
				{
					~PopInk() { Skin::PopText(); }
				} popInk;

				// the header: the slot's name and how many things can go in it
				FUCK::SetCursorScreenPos(ImVec2{ l.min.x + l.inner, l.min.y + l.inner });
				const std::string title = fmt::format("{}  ({})", info.label, items.size());
				FUCK::TextUnformatted(title.c_str());

				const ImVec2 origin{ l.min.x + l.inner, l.min.y + l.inner + l.header };

				if (items.empty()) {
					FUCK::SetCursorScreenPos(origin);
					FUCK::TextDisabled("%s", "Nothing for this slot");
					return;
				}

				FUCK::PushFont(FUCK::GetFont(FUCK::Font::kLight), std::max(11.0f, l.cell * 0.17f));
				const float lineHeight = FUCK::CalcTextSize("Ag").y;
				const float textPad    = std::max(3.0f, l.cell * 0.07f);
				const int   maxLines   = std::max(1, static_cast<int>((l.cell - textPad * 2.0f - lineHeight) / lineHeight));

				for (int row = 0; row < l.visibleRows; ++row) {
					for (int col = 0; col < l.columns; ++col) {
						const auto index = static_cast<std::size_t>((g_scrollRow + row) * l.columns + col);
						if (index >= items.size()) {
							break;
						}
						const auto&  item = items[index];
						const ImVec2 min{ origin.x + col * (l.cell + l.gap), origin.y + row * (l.cell + l.gap) };
						const ImVec2 max{ min.x + l.cell, min.y + l.cell };

						FUCK::PushID(static_cast<int>(index));
						FUCK::SetCursorScreenPos(min);
						FUCK::InvisibleButton("##cell", ImVec2{ l.cell, l.cell });
						const bool hovered = FUCK::IsItemHovered();

						if (FUCK::IsItemClicked(0) && !item.equipped) {
							Equipment::Queue({ box, item, false });
							CharacterScreen::ScheduleEquips();
						} else if (FUCK::IsItemClicked(1) && item.equipped && CanUnequip(item, info.slot)) {
							Equipment::Queue({ box, item, true });
							CharacterScreen::ScheduleEquips();
						}

						// the tile: a lighter patch of paper with a grey wash behind the item, a brown frame (gold when equipped),
						// and the tier's corner
						const std::uint32_t seed = static_cast<std::uint32_t>(item.formID) ^ (static_cast<std::uint32_t>(item.listIndex + 1) * 2654435761u);
						Skin::DrawPaper(min, max, seed);
						Skin::DrawWash(min, max, seed);
						if (item.equipped) {
							FUCK::DrawScreenRect(min, max, Colour(GOLD_R, GOLD_G, GOLD_B, 1.0f), 0.0f, std::max(1.5f, 2.5f * StageScale()));
						} else {
							Skin::DrawFrame(min, max, hovered, StageScale());
						}

						// its picture, or its name until there is one (and always for spells and shouts)
						if (const ImTextureID icon = Icons::Get(item.icon)) {
							const float inset = l.cell * 0.04f;
							FUCK::AddImage(icon, ImVec2{ min.x + inset, min.y + inset }, ImVec2{ max.x - inset, max.y - inset });
						} else {
							const auto lines = FitText(item.name, l.cell - textPad * 2.0f, maxLines);
							DrawLines(lines, ImVec2{ min.x + textPad, min.y + textPad }, false);
						}

						Skin::DrawTierCorner(min, max, item.tier);

						const ImVec2 bottom{ min.x + textPad, max.y - textPad - lineHeight };
						if (const char* kind = KindLabel(item, info.slot)) {
							FUCK::SetCursorScreenPos(bottom);
							FUCK::TextDisabled("%s", kind);
						}
						if (item.count > 1) {
							const std::string count = fmt::format("x{}", item.count);
							const float       w     = FUCK::CalcTextSize(count.c_str()).x;
							FUCK::SetCursorScreenPos(ImVec2{ max.x - textPad - w, bottom.y });
							FUCK::TextUnformatted(count.c_str());
						}

						if (hovered) {
							std::string hint = item.equipped ? (CanUnequip(item, info.slot) ? "Equipped. Right-click to take it off" : "Equipped")
							                                 : "Click to equip";
							if (item.count > 1) {
								hint = fmt::format("You have {}. {}", item.count, hint);
							}
							// the card, on the character's side of the grid
							const float gap = 10.0f * StageScale();
							ItemInfo::RequestCard(item.formID, item.listIndex, item.name, item.icon);
							ItemInfo::DrawCard(item.formID, item.listIndex, item.name, hint,
								ImVec2{ info.leftColumn ? l.max.x + gap : l.min.x - gap, (min.y + max.y) * 0.5f }, info.leftColumn ? 0.0f : 1.0f);
						}
						FUCK::PopID();
					}
				}

				if (l.footer > 0.0f) {
					FUCK::SetCursorScreenPos(ImVec2{ l.min.x + l.inner, l.max.y - l.inner - l.footer + 2.0f });
					const std::string more = fmt::format("Scroll for more  ({}/{})", g_scrollRow + l.visibleRows, l.rows);
					FUCK::TextDisabled("%s", more.c_str());
				}
				FUCK::PopFont();
			}
		};

		GridWindow g_window;
	}

	void Register()
	{
		FUCK::RegisterWindow(&g_window);
		logger::info("Registered the grid window");
	}

	void OnBoxHovered(std::size_t a_index)
	{
		if (Settings::editLayout.load() || !HasGrid(a_index)) {
			return;
		}
		const int index = static_cast<int>(a_index);
		if (g_open.exchange(index) != index) {
			g_scrollRow = 0;
		}
		g_lastInside = FUCK::GetTime();
	}

	int OpenBox()
	{
		return g_open.load();
	}

	bool Hovered()
	{
		return g_hovered.load();
	}

	float CountAreaWidth(float a_boxPixels)
	{
		return Settings::values.showCounts ? a_boxPixels * 0.3f : 0.0f;
	}
}
