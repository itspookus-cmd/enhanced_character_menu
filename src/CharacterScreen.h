#pragma once

namespace ECM
{
	// The character screen's state while the inventory is open: whether it's showing (or the item list is), hiding the list,
	// keeping the item preview and card out of the way, and asking for the centred camera.
	//
	// Engine work happens in Tick(), called from the InventoryMenu's AdvanceMovie on the main thread. Toggle() and Zoom()
	// come from input, also on the main thread. The render thread only reads the atomics.
	class CharacterScreen final : public RE::BSTEventSink<RE::MenuOpenCloseEvent>
	{
	public:
		static CharacterScreen* GetSingleton()
		{
			static CharacterScreen singleton;
			return &singleton;
		}

		// the menu event sink and the AdvanceMovie hook. at kDataLoaded
		void Install();

		[[nodiscard]] bool InventoryOpen() const { return inventoryOpen.load(); }
		[[nodiscard]] bool Showing() const { return showing.load(); }
		[[nodiscard]] bool BoxesVisible() const;
		[[nodiscard]] const char* ListPath() const { return listPath.load(); }

		// main thread
		void Toggle();
		void Zoom(int a_direction);
		void Tick(RE::InventoryMenu* a_menu, float a_interval);

		// carries out equips queued from the grid, tells the hidden item list, and refreshes the boxes over the next few
		// frames as the equips land. run through SKSE's task queue, as the inventory's AdvanceMovie can stop while a FLICK
		// window holds the mouse (noted in Menu Studio's source). any thread may call ScheduleEquips()
		static void ScheduleEquips();

		// asks for one FrameTick() on the main thread. the render thread calls it once per drawn frame, from the first box.
		// SKSE runs its task queue until it's empty, so a task must never queue itself again: that loops forever within one
		// frame and freezes the game (found in testing). this is the only way per-frame main-thread work gets scheduled
		static void RequestFrameTick();

		RE::BSEventNotifyControl ProcessEvent(const RE::MenuOpenCloseEvent* a_event, RE::BSTEventSource<RE::MenuOpenCloseEvent>*) override;

	private:
		CharacterScreen() = default;

		void OnOpen();
		void OnClose();
		void SetListHidden(RE::InventoryMenu* a_menu, bool a_hidden);
		void SetItemDisplayHidden(bool a_hidden);
		void ApplyPendingEquips();
		void FrameTick();

		std::atomic_bool         inventoryOpen{ false };
		std::atomic_bool         showing{ false };
		std::atomic<const char*> listPath{ "not looked for yet" };
		std::atomic_bool         frameTickQueued{ false };
		std::atomic_int          rescanFrames{ 0 };

		// main thread only
		bool listHidden        = false;
		bool itemDisplayHidden = false;
		bool settingsDirty     = false;
		bool loggedListMissing = false;
	};
}
