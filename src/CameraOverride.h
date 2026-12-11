#pragma once

namespace ECM
{
	// Frames the player's whole body dead centre while the character screen shows.
	//
	// Show Player In Inventory runs a resumable FLICK camera session in the inventory. A session begun over it with
	// kContinueView pauses it, carries on its exact view so the handover can't be seen, and when ours ends it eases back
	// to its own framing. So we never touch its code or its settings.
	//
	// Begin/End/Tick run on the main thread (the InventoryMenu AdvanceMovie hook). The callbacks run wherever FLICK
	// calls them, so they only touch atomics.
	class CameraOverride final : public FUCK::ICameraClient
	{
	public:
		enum class State : std::uint32_t
		{
			kOff,        // not asked for, or the inventory's closed
			kWaiting,    // asked for, waiting on Show Player In Inventory's camera to start
			kActive,     // our session is running
			kSkipped,    // asked for but not possible this time (seated, riding, no SPII camera...), see Reason()
			kTakenOver   // another plugin's camera took over from ours
		};

		static CameraOverride* GetSingleton()
		{
			static CameraOverride singleton;
			return &singleton;
		}

		// each frame while the inventory's open: starts or ends the session to match a_wanted, and drives it
		void Tick(bool a_wanted, float a_interval);

		// ends the session if it's running. safe to call any time on the main thread
		void End();

		// call when the inventory closes, so the next open starts afresh
		void Reset();

		// the framing changed in settings or by the wheel. applied on the next Tick
		void RequestFraming() { framingDirty = true; }

		[[nodiscard]] State GetState() const { return state.load(); }
		[[nodiscard]] const char* Reason() const { return reason.load(); }
		[[nodiscard]] static const char* StateName(State a_state);

		// ICameraClient
		void OnCameraUpdate(FUCK::CameraControlState& a_state, float) override;
		bool IsCameraScrollBlocked() override;
		void OnCameraTakenOver() override;
		void OnCameraPaused() override;
		void OnCameraResumed() override;

	private:
		CameraOverride() = default;

		bool TryBegin();
		void ApplyFraming();
		void SetState(State a_state, const char* a_reason = "");

		std::atomic<State>       state{ State::kOff };
		std::atomic<const char*> reason{ "" };
		std::atomic_bool         framingDirty{ false };
		std::atomic_bool         paused{ false };
		std::uint32_t            waitFrames = 0;
	};
}
