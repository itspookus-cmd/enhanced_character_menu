#include "Equipment.h"

namespace ECM::Equipment
{
	namespace
	{
		using BipedSlot = RE::BGSBipedObjectForm::BipedObjectSlot;

		std::mutex g_lock;
		Snapshot   g_snapshot;

		void Fill(SlotState& a_state, RE::TESForm* a_form)
		{
			if (!a_form) {
				return;
			}
			a_state.formID   = a_form->GetFormID();
			const char* name = a_form->GetName();
			a_state.name     = name && *name ? name : fmt::format("[{:08X}]", a_state.formID);
		}

		bool IsTwoHanded(RE::TESForm* a_form)
		{
			const auto* weapon = a_form ? a_form->As<RE::TESObjectWEAP>() : nullptr;
			if (!weapon) {
				return false;
			}
			switch (weapon->GetWeaponType()) {
			case RE::WEAPON_TYPE::kTwoHandSword:
			case RE::WEAPON_TYPE::kTwoHandAxe:
			case RE::WEAPON_TYPE::kBow:
			case RE::WEAPON_TYPE::kCrossbow:
				return true;
			default:
				return false;
			}
		}
	}

	void Refresh()
	{
		auto* player = RE::PlayerCharacter::GetSingleton();
		if (!player) {
			return;
		}

		Snapshot next{};
		auto     at = [&](Slot a_slot) -> SlotState& { return next[static_cast<std::size_t>(a_slot)]; };

		Fill(at(Slot::kPower), player->GetActorRuntimeData().selectedPower);

		RE::TESForm* right = player->GetEquippedObject(false);
		RE::TESForm* left  = player->GetEquippedObject(true);
		Fill(at(Slot::kRightHand), right);

		if (!left) {
			left = player->GetWornArmor(BipedSlot::kShield);
		}
		if (left && left == right && IsTwoHanded(right)) {
			at(Slot::kLeftHand).note = "Held in both hands";
		}
		Fill(at(Slot::kLeftHand), left);

		Fill(at(Slot::kRing1), player->GetWornArmor(BipedSlot::kRing));

		auto& ring2     = at(Slot::kRing2);
		ring2.available = false;
		ring2.note      = "Skyrim lets you wear one ring";

		RE::TESForm* head = player->GetWornArmor(BipedSlot::kHead);
		if (!head) {
			head = player->GetWornArmor(BipedSlot::kHair);
		}
		if (!head) {
			head = player->GetWornArmor(BipedSlot::kCirclet);
		}
		Fill(at(Slot::kHead), head);

		Fill(at(Slot::kBody), player->GetWornArmor(BipedSlot::kBody));
		Fill(at(Slot::kHands), player->GetWornArmor(BipedSlot::kHands));
		Fill(at(Slot::kFeet), player->GetWornArmor(BipedSlot::kFeet));
		Fill(at(Slot::kNeck), player->GetWornArmor(BipedSlot::kAmulet));

		std::scoped_lock lock{ g_lock };
		g_snapshot = std::move(next);
	}

	Snapshot Get()
	{
		std::scoped_lock lock{ g_lock };
		return g_snapshot;
	}
}
