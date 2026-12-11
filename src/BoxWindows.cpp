#include "BoxWindows.h"

#include "CharacterScreen.h"
#include "Equipment.h"
#include "Settings.h"

namespace ECM::BoxWindows
{
	namespace
	{
		std::array<std::atomic_bool, Settings::BOX_COUNT> g_hovered{};

		float StageScale()
		{
			const ImVec2 display = FUCK::GetDisplaySize();
			return display.y > 0.0f ? display.y / Settings::STAGE_HEIGHT : 1.0f;
		}

		ImU32 Colour(int a_r, int a_g, int a_b, float a_alpha)
		{
			return IM_COL32(a_r, a_g, a_b, static_cast<int>(std::clamp(a_alpha, 0.0f, 1.0f) * 255.0f));
		}

		// SetTooltip takes a format string, so a % in an item's name would be read as one
		std::string Escape(std::string_view a_text)
		{
			std::string out;
			out.reserve(a_text.size());
			for (const char c : a_text) {
				out += c;
				if (c == '%') {
					out += '%';
				}
			}
			return out;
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
				const auto   rect  = BoxRect(index);
				const ImVec2 mouse = FUCK::GetMousePos();
				const bool   over  = mouse.x >= rect.min.x && mouse.x <= rect.max.x && mouse.y >= rect.min.y && mouse.y <= rect.max.y;
				if (!over && !dragging) {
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
				const auto   rect = BoxRect(index);
				const ImVec2 size = rect.max - rect.min;
				const ImVec2 pad  = FUCK::GetStyleVarVec(ImGuiStyleVar_WindowPadding);
				const ImVec2 windowPos{ rect.min.x - pad.x, rect.min.y - pad.y };
				FUCK::SetWindowPos(windowPos, ImGuiCond_Always);
				FUCK::SetWindowSize(ImVec2{ size.x + pad.x * 2.0f, size.y + pad.y * 2.0f }, ImGuiCond_Always);

				// the whole box is one hit area
				FUCK::SetCursorScreenPos(rect.min);
				FUCK::InvisibleButton("##box", size);
				const bool hovered = FUCK::IsItemHovered();
				const bool active  = FUCK::IsItemActive();
				g_hovered[index]   = hovered || active;

				const bool editing = Settings::editLayout.load();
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
					logger::info("[Layout] box {} ({}) moved to offset ({:.0f}, {:.0f})", index, Equipment::SLOTS[index].label,
						Settings::boxOffsets[index].x, Settings::boxOffsets[index].y);
				}

				const auto& info  = Equipment::SLOTS[index];
				const auto  state = Equipment::Get()[index];
				const auto& v     = Settings::values;

				// the box: a dark translucent tile with a light frame, brighter while hovered, gold while editing
				const float fill = state.available ? v.boxOpacity : v.boxOpacity * 0.45f;
				FUCK::DrawScreenRectFilled(rect.min, rect.max, Colour(18, 20, 24, fill), 2.0f);
				ImU32 frame = Colour(210, 214, 220, hovered ? 0.95f : 0.45f);
				if (editing) {
					frame = Colour(232, 196, 104, hovered || active ? 1.0f : 0.8f);
				}
				if (!state.available) {
					frame = Colour(150, 150, 150, 0.25f);
				}
				FUCK::DrawScreenRect(rect.min, rect.max, frame, 2.0f, hovered ? 2.0f : 1.0f);

				// text: the slot's name on top, what's equipped under it. placeholders until the item pictures arrive
				const float inner = std::max(3.0f, size.x * 0.07f);
				FUCK::PushTextWrapPos(rect.max.x - inner - windowPos.x);
				FUCK::SetCursorScreenPos(ImVec2{ rect.min.x + inner, rect.min.y + inner });
				if (v.showLabels) {
					FUCK::PushFont(FUCK::GetFont(FUCK::Font::kLight));
					FUCK::TextDisabled("%s", info.label);
					FUCK::PopFont();
					FUCK::SetCursorScreenPos(ImVec2{ rect.min.x + inner, FUCK::GetCursorScreenPos().y });
				}
				if (!state.available) {
					FUCK::TextDisabled("%s", "-");
				} else if (state.name.empty()) {
					FUCK::TextDisabled("%s", "Empty");
				} else {
					FUCK::TextWrapped("%s", state.name.c_str());
				}
				FUCK::PopTextWrapPos();

				if (hovered && !active) {
					std::string tip = fmt::format("{}: {}", info.label, state.available ? (state.name.empty() ? "Empty" : state.name) : "Unavailable");
					if (!state.note.empty()) {
						tip += fmt::format("\n{}", state.note);
					}
					if (editing) {
						tip += "\nDrag to move";
					}
					FUCK::SetTooltip(Escape(tip).c_str());
				}
			}

		private:
			std::size_t       index;
			std::string       id;
			mutable bool      dragging = false;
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
		return std::ranges::any_of(g_hovered, [](const std::atomic_bool& a_hovered) { return a_hovered.load(); });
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
