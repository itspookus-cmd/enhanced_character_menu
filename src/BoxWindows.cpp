#include "BoxWindows.h"

#include "CharacterScreen.h"
#include "DrawUtil.h"
#include "Equipment.h"
#include "Grid.h"
#include "Icons.h"
#include "ItemInfo.h"
#include "Settings.h"

namespace ECM::BoxWindows
{
	using namespace DrawUtil;

	namespace
	{
		std::array<std::atomic_bool, Settings::BOX_COUNT> g_hovered{};

		// Destiny's count squares: a 3x3 block beside each box, one lit square per other thing for that slot
		constexpr int COUNT_SQUARES = 9;

		// the area beside the box that the count squares use, on the column's outer side
		Rect CountRect(std::size_t a_index, const Rect& a_box)
		{
			const float boxPx = a_box.max.x - a_box.min.x;
			const float width = Grid::CountAreaWidth(boxPx);
			const bool  left  = Equipment::SLOTS[a_index].leftColumn;
			if (left) {
				return { ImVec2{ a_box.min.x - width, a_box.min.y }, ImVec2{ a_box.min.x, a_box.min.y + width } };
			}
			return { ImVec2{ a_box.max.x, a_box.min.y }, ImVec2{ a_box.max.x + width, a_box.min.y + width } };
		}

		void DrawCountSquares(std::size_t a_index, const Rect& a_box, std::size_t a_others)
		{
			const auto  area  = CountRect(a_index, a_box);
			const float width = area.max.x - area.min.x;
			if (width <= 0.0f) {
				return;
			}
			const float margin = width * 0.18f;
			const float cell   = (width - margin) / 3.0f;
			const float gap    = std::max(1.0f, cell * 0.18f);
			const bool  left   = Equipment::SLOTS[a_index].leftColumn;
			// on the left column the squares fill from the box's side outwards, mirrored on the right
			const float startX = left ? area.max.x - margin - cell * 3.0f : area.min.x + margin;

			const auto lit = std::min<std::size_t>(a_others, COUNT_SQUARES);
			for (int i = 0; i < COUNT_SQUARES; ++i) {
				const int    row = i / 3;
				int          col = i % 3;
				if (left) {
					col = 2 - col;
				}
				const ImVec2 min{ startX + col * cell + gap * 0.5f, area.min.y + row * cell + gap * 0.5f };
				const ImVec2 max{ min.x + cell - gap, min.y + cell - gap };
				const bool   on = static_cast<std::size_t>(i) < lit;
				FUCK::DrawScreenRectFilled(min, max, on ? Colour(220, 224, 230, 0.75f) : Colour(220, 224, 230, 0.12f), 0.0f);
			}
		}

		class BoxWindow final : public FUCK::IWindow
		{
		public:
			explicit BoxWindow(std::size_t a_index) :
				index(a_index), id(fmt::format("ECM_Box{}", a_index))
			{}

			const char* Id() const override { return id.c_str(); }
			const char* Title() const override { return Equipment::SLOTS[index].label; }

			bool IsOpen() const override
			{
				const bool open = CharacterScreen::GetSingleton()->BoxesVisible();
				if (!open) {
					g_hovered[index] = false;
					dragging         = false;
				}
				return open;
			}
			void SetOpen(bool) override {}

			// the game keeps the mouse unless the cursor's on this box or it's being dragged, as Menu Studio's strip does
			FUCK::WindowFlags GetFlags() const override
			{
				auto flags = FUCK::WindowFlags::kNoDecoration | FUCK::WindowFlags::kNoBackground | FUCK::WindowFlags::kNoResize |
				             FUCK::WindowFlags::kNoMove | FUCK::WindowFlags::kCustomPosition | FUCK::WindowFlags::kIgnoreUserScale |
				             FUCK::WindowFlags::kNoFocusOnAppearing;
				const auto rect = BoxRect(index);
				if (!InRect(FUCK::GetMousePos(), rect.min, rect.max) && !dragging) {
					flags = flags | FUCK::WindowFlags::kPassInputToGame;
				}
				return flags;
			}

			ImVec2 GetDefaultSize() const override
			{
				const auto rect = BoxRect(index);
				return rect.max - rect.min;
			}
			ImVec2 GetDefaultPos() const override { return BoxRect(index).min; }

			void Draw() override
			{
				// one main-thread tick per drawn frame, for pictures and post-equip refreshes. from the first box only, so once a frame
				if (index == 0) {
					CharacterScreen::RequestFrameTick();
				}

				const auto   rect  = BoxRect(index);
				const ImVec2 size  = rect.max - rect.min;
				const auto   count = CountRect(index, rect);

				// the window covers the box and its count squares, so nothing drawn is cut off
				const ImVec2 areaMin{ std::min(rect.min.x, count.min.x), rect.min.y };
				const ImVec2 areaMax{ std::max(rect.max.x, count.max.x), rect.max.y };
				const ImVec2 pad = FUCK::GetStyleVarVec(ImGuiStyleVar_WindowPadding);
				FUCK::SetWindowPos(ImVec2{ areaMin.x - pad.x, areaMin.y - pad.y }, ImGuiCond_Always);
				FUCK::SetWindowSize(ImVec2{ areaMax.x - areaMin.x + pad.x * 2.0f, areaMax.y - areaMin.y + pad.y * 2.0f }, ImGuiCond_Always);

				// the box is one hit area
				FUCK::SetCursorScreenPos(rect.min);
				FUCK::InvisibleButton("##box", size);
				const bool hovered = FUCK::IsItemHovered();
				const bool active  = FUCK::IsItemActive();
				g_hovered[index]   = hovered || active;

				const auto  snapshot = Equipment::Get();
				const auto& state    = (*snapshot)[index];
				const auto& info     = Equipment::SLOTS[index];
				const auto& v        = Settings::values;
				const bool  editing  = Settings::editLayout.load();

				if (editing && active) {
					const ImVec2 delta = FUCK::GetMouseDelta();
					const float  scale = StageScale();
					if (delta.x != 0.0f || delta.y != 0.0f) {
						Settings::boxOffsets[index].x += delta.x / scale;
						Settings::boxOffsets[index].y += delta.y / scale;
					}
					dragging = true;
				} else if (dragging) {
					dragging = false;
					Settings::Save();
					logger::info("[Layout] box {} ({}) moved to offset ({:.0f}, {:.0f})", index, info.label, Settings::boxOffsets[index].x,
						Settings::boxOffsets[index].y);
				}

				if (!editing && hovered && state.available) {
					Grid::OnBoxHovered(index);

					// right-click takes off what's in the slot, where the game allows it
					if (FUCK::IsItemClicked(1) && info.slot != Equipment::Slot::kPower) {
						const auto equipped = std::ranges::find_if(state.candidates, [](const Equipment::Candidate& a_c) { return a_c.equipped; });
						if (equipped != state.candidates.end()) {
							Equipment::Queue({ index, *equipped, true });
							CharacterScreen::ScheduleEquips();
						}
					}
				}
				const bool gridOpen = Grid::OpenBox() == static_cast<int>(index);

				// the box: Destiny's tile, filled with the equipped item's tier colour under a white frame; dark and
				// translucent when empty. the frame brightens while hovered or its grid's open, and turns gold while editing
				const bool  filled = state.available && !state.name.empty();
				const float fill   = state.available ? v.boxOpacity : v.boxOpacity * 0.45f;
				if (filled) {
					FUCK::DrawScreenRectFilled(rect.min, rect.max, ItemInfo::TierColour(static_cast<ItemInfo::Tier>(state.tier), 0.92f));
				} else {
					FUCK::DrawScreenRectFilled(rect.min, rect.max, Colour(18, 20, 24, fill), 2.0f);
				}
				ImU32 frame = Colour(255, 255, 255, hovered || gridOpen ? 1.0f : (filled ? 0.85f : 0.45f));
				if (editing) {
					frame = Colour(GOLD_R, GOLD_G, GOLD_B, hovered || active ? 1.0f : 0.8f);
				}
				if (!state.available) {
					frame = Colour(150, 150, 150, 0.25f);
				}
				FUCK::DrawScreenRect(rect.min, rect.max, frame, filled ? 0.0f : 2.0f, hovered || gridOpen ? 2.5f : 1.5f);

				if (v.showCounts && state.available) {
					DrawCountSquares(index, rect, state.Others());
				}

				// the item's picture, once it's been rendered
				const ImTextureID icon = state.available ? Icons::Get(state.icon) : ImTextureID{};
				if (icon) {
					const float inset = size.x * 0.03f;
					FUCK::AddImage(icon, ImVec2{ rect.min.x + inset, rect.min.y + inset }, ImVec2{ rect.max.x - inset, rect.max.y - inset });
				}

				// text, sized to the box: the slot's name, then what's equipped unless its picture shows
				const float inner = std::max(3.0f, size.x * 0.07f);
				const float width = size.x - inner * 2.0f;
				ImVec2      cursor{ rect.min.x + inner, rect.min.y + inner };

				if (v.showLabels && !icon) {
					FUCK::PushFont(FUCK::GetFont(FUCK::Font::kLight), std::max(10.0f, size.y * 0.15f));
					cursor.y = DrawLines(FitText(info.label, width, 1), cursor, true);
					FUCK::PopFont();
				}

				FUCK::PushFont(FUCK::GetFont(FUCK::Font::kRegular), std::max(11.0f, size.y * 0.18f));
				const float lineHeight = FUCK::CalcTextSize("Ag").y;
				const int   maxLines   = std::max(1, static_cast<int>((rect.max.y - inner - cursor.y) / lineHeight));
				if (!state.available) {
					DrawLines({ "-" }, cursor, true);
				} else if (state.name.empty()) {
					DrawLines({ "Empty" }, cursor, true);
				} else if (!icon) {
					DrawLines(FitText(state.name, width, maxLines), cursor, false);
				}
				FUCK::PopFont();

				if (hovered && !active && !editing && state.available && !state.name.empty()) {
					// the item's card, on the character's side of the box so it doesn't cover the grid
					const bool  left = info.leftColumn;
					const float gap  = 12.0f * StageScale();
					ItemInfo::RequestCard(state.formID, state.listIndex, state.name, state.icon);
					ItemInfo::DrawCard(state.formID, state.listIndex, state.name,
						info.slot != Equipment::Slot::kPower ? "Right-click to take it off" : "",
						ImVec2{ left ? rect.max.x + gap : rect.min.x - gap, (rect.min.y + rect.max.y) * 0.5f }, left ? 0.0f : 1.0f);
				} else if (hovered && !active) {
					std::string tip = fmt::format("{}: {}", info.label, state.available ? (state.name.empty() ? "Empty" : state.name) : "Unavailable");
					if (!state.note.empty()) {
						tip += fmt::format("\n{}", state.note);
					}
					if (editing) {
						tip += "\nDrag to move";
					} else if (state.available && !state.name.empty() && info.slot != Equipment::Slot::kPower) {
						tip += "\nRight-click to take it off";
					}
					FUCK::SetTooltip(Escape(tip).c_str());
				}
			}

		private:
			std::size_t  index;
			std::string  id;
			mutable bool dragging = false;
		};

		std::array<std::unique_ptr<BoxWindow>, Settings::BOX_COUNT> g_windows;
	}

	void Register()
	{
		for (std::size_t i = 0; i < Settings::BOX_COUNT; ++i) {
			g_windows[i] = std::make_unique<BoxWindow>(i);
			FUCK::RegisterWindow(g_windows[i].get());
		}
		logger::info("Registered {} box windows", Settings::BOX_COUNT);
	}

	bool AnyHovered()
	{
		return Grid::Hovered() ||
		       std::ranges::any_of(g_hovered, [](const std::atomic_bool& a_hovered) { return a_hovered.load(); });
	}

	Rect BoxRect(std::size_t a_index)
	{
		const auto&  v       = Settings::values;
		const auto&  info    = Equipment::SLOTS[a_index];
		const auto&  offset  = Settings::boxOffsets[a_index];
		const ImVec2 display = FUCK::GetDisplaySize();
		const float  scale   = StageScale();

		const float column = info.leftColumn ? v.leftColumnX : v.rightColumnX;
		const float step   = v.boxSize + v.boxGap;
		const float middle = (Equipment::ROWS - 1) * 0.5f;

		const float cx   = display.x * 0.5f + (column + offset.x) * scale;
		const float cy   = display.y * 0.5f + (v.columnY + (static_cast<float>(info.row) - middle) * step + offset.y) * scale;
		const float half = v.boxSize * scale * 0.5f;

		return { ImVec2{ cx - half, cy - half }, ImVec2{ cx + half, cy + half } };
	}
}
