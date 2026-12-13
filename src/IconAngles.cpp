#include "IconAngles.h"

#include <fstream>
#include <unordered_map>

namespace ECM::IconAngles
{
	namespace
	{
		struct Line
		{
			std::optional<float> rx, ry, rz, scale;
		};

		std::unordered_map<std::string, Line> g_items;       // by lower-case "plugin|0xlocal[|f|m]"
		std::unordered_map<std::string, Line> g_categories;  // by category name

		std::string Lower(std::string a_text)
		{
			for (auto& c : a_text) {
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return a_text;
		}

		std::string Trim(std::string_view a_text)
		{
			const auto first = a_text.find_first_not_of(" \t\r\n");
			if (first == std::string_view::npos) {
				return {};
			}
			const auto last = a_text.find_last_not_of(" \t\r\n");
			return std::string{ a_text.substr(first, last - first + 1) };
		}

		// "w:1, h:2, rx:-90, ry:0, rz:-90, scale:1.00" -> the fields we use
		Line Parse(std::string_view a_fields)
		{
			Line line;
			std::size_t pos = 0;
			while (pos < a_fields.size()) {
				auto end = a_fields.find(',', pos);
				if (end == std::string_view::npos) {
					end = a_fields.size();
				}
				const auto field = Trim(a_fields.substr(pos, end - pos));
				pos              = end + 1;
				const auto colon = field.find(':');
				if (colon == std::string::npos) {
					continue;
				}
				const auto name  = Lower(Trim(std::string_view{ field }.substr(0, colon)));
				const auto text  = Trim(std::string_view{ field }.substr(colon + 1));
				char*      stop  = nullptr;
				const float value = std::strtof(text.c_str(), &stop);
				if (stop == text.c_str()) {
					continue;
				}
				if (name == "rx") {
					line.rx = value;
				} else if (name == "ry") {
					line.ry = value;
				} else if (name == "rz") {
					line.rz = value;
				} else if (name == "scale") {
					line.scale = value;
				}
			}
			return line;
		}

		// later files win, field by field
		void Merge(Line& a_into, const Line& a_from)
		{
			if (a_from.rx) {
				a_into.rx = a_from.rx;
			}
			if (a_from.ry) {
				a_into.ry = a_from.ry;
			}
			if (a_from.rz) {
				a_into.rz = a_from.rz;
			}
			if (a_from.scale) {
				a_into.scale = a_from.scale;
			}
		}

		std::size_t Read(const char* a_path, std::unordered_map<std::string, Line>& a_into, bool a_lowerKeys)
		{
			std::ifstream in(a_path, std::ios::binary);
			if (!in) {
				return 0;
			}
			std::size_t count = 0;
			std::string text;
			bool        first = true;
			while (std::getline(in, text)) {
				if (first && text.size() >= 3 && static_cast<unsigned char>(text[0]) == 0xEF) {
					text.erase(0, 3);  // UTF-8 byte order mark
				}
				first           = false;
				const auto line = Trim(text);
				if (line.empty() || line[0] == ';' || line[0] == '#' || line[0] == '[') {
					continue;
				}
				const auto equals = line.find('=');
				if (equals == std::string::npos) {
					continue;
				}
				auto key = Trim(std::string_view{ line }.substr(0, equals));
				if (a_lowerKeys) {
					key = Lower(key);
				}
				Merge(a_into[key], Parse(std::string_view{ line }.substr(equals + 1)));
				++count;
			}
			logger::info("[Angles] {}: {} lines", a_path, count);
			return count;
		}

		// "Skyrim.esm|0x012EB7", as Grid Inventory writes it
		std::string FormKey(RE::TESForm* a_form)
		{
			const auto* file = a_form->GetFile(0);
			if (!file) {
				return fmt::format("|0x{:06X}", a_form->GetFormID());
			}
			return fmt::format("{}|0x{:06X}", file->GetFilename(), a_form->GetLocalFormID());
		}

		// "|f" or "|m" for armour whose two ground models differ, else nothing
		const char* SexSuffix(RE::TESForm* a_form)
		{
			auto* armor = a_form->As<RE::TESObjectARMO>();
			if (!armor) {
				return nullptr;
			}
			const char* male   = armor->worldModels[RE::TESBipedModelForm::Sexes::kMale].GetModel();
			const char* female = armor->worldModels[RE::TESBipedModelForm::Sexes::kFemale].GetModel();
			if (!male || !*male || !female || !*female || _stricmp(male, female) == 0) {
				return nullptr;
			}
			auto* player = RE::PlayerCharacter::GetSingleton();
			auto* base   = player ? player->GetActorBase() : nullptr;
			return base && base->GetSex() == RE::SEX::kFemale ? "|f" : "|m";
		}

		void Apply(Angles& a_angles, const Line& a_line)
		{
			if (a_line.rx) {
				a_angles.rx = *a_line.rx;
			}
			if (a_line.ry) {
				a_angles.ry = *a_line.ry;
			}
			if (a_line.rz) {
				a_angles.rz = *a_line.rz;
			}
			if (a_line.scale && *a_line.scale > 0.05f) {
				a_angles.scale = *a_line.scale;
			}
		}
	}

	void Load()
	{
		g_items.clear();
		g_categories.clear();
		Read("Data/SKSE/Plugins/EnhancedCharacterMenu/Angles/categories.ini", g_categories, false);
		Read("Data/SKSE/Plugins/GridInventory_categories.ini", g_categories, false);
		Read("Data/SKSE/Plugins/EnhancedCharacterMenu/Angles/items.ini", g_items, true);
		Read("Data/SKSE/Plugins/GridInventory_items.ini", g_items, true);
		logger::info("[Angles] {} items, {} categories", g_items.size(), g_categories.size());
	}

	const char* CategoryOf(RE::TESForm* a_form)
	{
		if (!a_form) {
			return "misc";
		}
		// Grid Inventory's CategoryOf (main.cpp), for the kinds the boxes show
		if (auto* weapon = a_form->As<RE::TESObjectWEAP>()) {
			using W = RE::WEAPON_TYPE;
			switch (weapon->GetWeaponType()) {
			case W::kOneHandDagger: return "weap_dagger";
			case W::kOneHandSword:  return "weap_sword";
			case W::kOneHandAxe:    return "weap_waraxe";
			case W::kOneHandMace:   return "weap_mace";
			case W::kTwoHandSword:  return "weap_greatsword";
			case W::kStaff:         return "weap_staff";
			case W::kTwoHandAxe:    return weapon->HasKeywordString("WeapTypeWarhammer") ? "weap_warhammer" : "weap_battleaxe";
			case W::kBow:           return "weap_bow";
			case W::kCrossbow:      return "weap_crossbow";
			default:                return "weap_other";
			}
		}
		if (auto* armor = a_form->As<RE::TESObjectARMO>()) {
			using S = RE::BIPED_MODEL::BipedObjectSlot;
			if (armor->HasPartOf(S::kAmulet)) {
				return "armor_amulet";
			}
			if (armor->HasPartOf(S::kRing)) {
				return "armor_ring";
			}
			// a circlet is slot 42 without a head or hair slot: helmets add 42 only to hide circlets
			if (armor->HasPartOf(S::kCirclet) && !armor->HasPartOf(S::kHead) && !armor->HasPartOf(S::kHair)) {
				return "armor_circlet";
			}
			using A = RE::BGSBipedObjectForm::ArmorType;
			const bool cloth = armor->GetArmorType() == A::kClothing;
			if (armor->HasPartOf(S::kBody)) {
				return armor->GetArmorType() == A::kHeavyArmor ? "armor_body_heavy" : (cloth ? "armor_cloth" : "armor_body_light");
			}
			if (armor->HasPartOf(S::kShield)) {
				return "armor_shield";
			}
			if (armor->HasPartOf(S::kHands)) {
				return cloth ? "armor_gloves" : "armor_hands";
			}
			if (armor->HasPartOf(S::kFeet)) {
				return cloth ? "armor_shoes" : "armor_feet";
			}
			if (armor->HasPartOf(S::kHead) || armor->HasPartOf(S::kHair) || armor->HasPartOf(S::kCirclet)) {
				return cloth ? "armor_hood" : "armor_head";
			}
			return "armor_accessory";
		}
		if (a_form->Is(RE::FormType::Light)) {
			return "misc_tool";
		}
		return "misc";
	}

	Angles For(RE::TESForm* a_form)
	{
		Angles angles;
		if (!a_form) {
			return angles;
		}
		const auto key = Lower(FormKey(a_form));
		if (const char* suffix = SexSuffix(a_form)) {
			if (const auto it = g_items.find(key + suffix); it != g_items.end()) {
				Apply(angles, it->second);
				angles.from = key + suffix;
				return angles;
			}
		}
		if (const auto it = g_items.find(key); it != g_items.end()) {
			Apply(angles, it->second);
			angles.from = key;
			return angles;
		}
		const char* category = CategoryOf(a_form);
		if (const auto it = g_categories.find(category); it != g_categories.end()) {
			Apply(angles, it->second);
		}
		angles.from = category;
		return angles;
	}

	std::size_t ItemCount()
	{
		return g_items.size();
	}

	std::size_t CategoryCount()
	{
		return g_categories.size();
	}
}
