#include "ItemInfo.h"

#include "Icons.h"
#include "Skin.h"

#include <cctype>

namespace ECM::ItemInfo
{
	namespace
	{
		bool Contains(std::string_view a_text, std::string_view a_part)
		{
			if (a_part.size() > a_text.size()) {
				return false;
			}
			for (std::size_t i = 0; i + a_part.size() <= a_text.size(); ++i) {
				if (_strnicmp(a_text.data() + i, a_part.data(), a_part.size()) == 0) {
					return true;
				}
			}
			return false;
		}

		// true if any of the form's keywords' editor IDs contains any of a_parts
		bool HasKeywordLike(RE::TESForm* a_form, std::initializer_list<std::string_view> a_parts)
		{
			auto* keywords = a_form ? a_form->As<RE::BGSKeywordForm>() : nullptr;
			if (!keywords) {
				return false;
			}
			for (std::uint32_t i = 0; i < keywords->numKeywords; ++i) {
				const auto* keyword = keywords->keywords[i];
				const char* id      = keyword ? keyword->GetFormEditorID() : nullptr;
				if (!id || !*id) {
					continue;
				}
				for (const auto part : a_parts) {
					if (Contains(id, part)) {
						return true;
					}
				}
			}
			return false;
		}

		RE::EnchantmentItem* EnchantmentOf(RE::TESForm* a_form, RE::ExtraDataList* a_list)
		{
			if (a_list) {
				if (const auto* extra = a_list->GetByType<RE::ExtraEnchantment>(); extra && extra->enchantment) {
					return extra->enchantment;
				}
			}
			if (auto* enchantable = a_form ? a_form->As<RE::TESEnchantableForm>() : nullptr) {
				return enchantable->formEnchanting;
			}
			return nullptr;
		}

		Tier SpellTier(RE::SpellItem* a_spell)
		{
			using T = RE::MagicSystem::SpellType;
			switch (a_spell->GetSpellType()) {
			case T::kPower:
			case T::kLesserPower:
			case T::kVoicePower:
				return Tier::kLegendary;
			default:
				break;
			}
			std::int32_t level = 0;
			for (const auto* effect : a_spell->effects) {
				if (effect && effect->baseEffect) {
					level = std::max(level, effect->baseEffect->GetMinimumSkillLevel());
				}
			}
			if (level >= 100) {
				return Tier::kExotic;
			}
			if (level >= 75) {
				return Tier::kLegendary;
			}
			if (level >= 50) {
				return Tier::kRare;
			}
			if (level >= 25) {
				return Tier::kUncommon;
			}
			return Tier::kCommon;
		}

		std::string SkillName(RE::ActorValue a_skill)
		{
			switch (a_skill) {
			case RE::ActorValue::kAlteration:  return "Alteration";
			case RE::ActorValue::kConjuration: return "Conjuration";
			case RE::ActorValue::kDestruction: return "Destruction";
			case RE::ActorValue::kIllusion:    return "Illusion";
			case RE::ActorValue::kRestoration: return "Restoration";
			default:                           return {};
			}
		}

		std::string Number(float a_value)
		{
			return std::abs(a_value - std::round(a_value)) < 0.05f ? fmt::format("{:.0f}", a_value) : fmt::format("{:.1f}", a_value);
		}

		// the effect's own wording with its numbers in, as the game shows it: "<mag>" and "<dur>" filled, other tags cut
		std::string EffectText(const RE::Effect* a_effect)
		{
			const auto* base = a_effect->baseEffect;
			std::string text = base->magicItemDescription.c_str() ? base->magicItemDescription.c_str() : "";
			if (text.empty()) {
				const char* name = base->GetFullName();
				text             = name && *name ? name : "";
				if (!text.empty() && a_effect->effectItem.magnitude > 0.0f) {
					text += fmt::format(" {}", Number(a_effect->effectItem.magnitude));
				}
				return text;
			}
			std::string out;
			for (std::size_t i = 0; i < text.size();) {
				if (text[i] == '<') {
					const auto close = text.find('>', i);
					if (close == std::string::npos) {
						break;
					}
					const auto tag = text.substr(i + 1, close - i - 1);
					if (_stricmp(tag.c_str(), "mag") == 0) {
						out += Number(a_effect->effectItem.magnitude);
					} else if (_stricmp(tag.c_str(), "dur") == 0) {
						out += std::to_string(a_effect->effectItem.duration);
					}
					i = close + 1;
				} else {
					out += text[i++];
				}
			}
			return out;
		}

		void AddEffects(Card& a_card, RE::MagicItem* a_item)
		{
			if (!a_item) {
				return;
			}
			for (const auto* effect : a_item->effects) {
				if (!effect || !effect->baseEffect) {
					continue;
				}
				if (effect->baseEffect->data.flags.any(RE::EffectSetting::EffectSettingData::Flag::kHideInUI)) {
					continue;
				}
				if (auto text = EffectText(effect); !text.empty()) {
					a_card.effects.push_back(std::move(text));
				}
			}
		}

		RE::ExtraDataList* ListAt(RE::TESForm* a_form, std::int32_t a_index)
		{
			auto* player  = RE::PlayerCharacter::GetSingleton();
			auto* changes = player ? player->GetInventoryChanges() : nullptr;
			if (!changes || !changes->entryList || a_index < 0) {
				return nullptr;
			}
			for (auto* entry : *changes->entryList) {
				if (!entry || entry->object != a_form || !entry->extraLists) {
					continue;
				}
				std::int32_t i = 0;
				for (auto* list : *entry->extraLists) {
					if (i++ == a_index) {
						return list;
					}
				}
			}
			return nullptr;
		}

		Card Build(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name, const std::string& a_icon)
		{
			Card card;
			card.formID    = a_formID;
			card.listIndex = a_listIndex;
			card.name      = a_name;
			card.icon      = a_icon;

			auto* form = RE::TESForm::LookupByID(a_formID);
			if (!form) {
				return card;
			}
			auto* list = ListAt(form, a_listIndex);
			card.tier  = TierOf(form, list);
			card.type  = TypeName(form);

			if (auto* weapon = form->As<RE::TESObjectWEAP>()) {
				if (const auto damage = weapon->GetAttackDamage(); damage > 0) {
					card.stats.emplace_back("Damage", std::to_string(damage));
				}
			} else if (auto* armor = form->As<RE::TESObjectARMO>()) {
				if (const float rating = armor->GetArmorRating(); rating > 0.0f) {
					card.stats.emplace_back("Armor", Number(rating));
				}
			}
			if (form->Is(RE::FormType::Weapon) || form->Is(RE::FormType::Armor) || form->Is(RE::FormType::Light)) {
				card.stats.emplace_back("Weight", Number(form->GetWeight()));
				card.stats.emplace_back("Value", std::to_string(form->GetGoldValue()));
			}

			if (auto* spell = form->As<RE::SpellItem>()) {
				AddEffects(card, spell);
			} else if (auto* shout = form->As<RE::TESShout>()) {
				for (const auto& word : shout->variations) {
					if (word.word) {
						const char* name = word.word->GetFullName();
						if (name && *name) {
							card.effects.emplace_back(name);
						}
					}
				}
			} else {
				AddEffects(card, EnchantmentOf(form, list));
			}

			if (auto* description = form->As<RE::TESDescription>()) {
				RE::BSString text;
				description->GetDescription(text, form);
				if (!text.empty()) {
					card.description = text.c_str();
				}
			}
			return card;
		}

		struct Wanted
		{
			RE::FormID   formID    = 0;
			std::int32_t listIndex = -1;
			std::string  name;
			std::string  icon;
		};

		std::mutex                  g_lock;
		Wanted                      g_wanted;
		bool                        g_changed = false;
		std::shared_ptr<const Card> g_card;

		ImVec4 Vec(ImU32 a_colour)
		{
			return ImVec4{ ((a_colour >> IM_COL32_R_SHIFT) & 0xFF) / 255.0f, ((a_colour >> IM_COL32_G_SHIFT) & 0xFF) / 255.0f,
				((a_colour >> IM_COL32_B_SHIFT) & 0xFF) / 255.0f, ((a_colour >> IM_COL32_A_SHIFT) & 0xFF) / 255.0f };
		}
	}

	const char* TierName(Tier a_tier)
	{
		switch (a_tier) {
		case Tier::kExotic:    return "Exotic";
		case Tier::kLegendary: return "Legendary";
		case Tier::kRare:      return "Rare";
		case Tier::kUncommon:  return "Uncommon";
		default:               return "Common";
		}
	}

	ImU32 TierColour(Tier a_tier, float a_alpha)
	{
		const int a = static_cast<int>(std::clamp(a_alpha, 0.0f, 1.0f) * 255.0f);
		switch (a_tier) {
		case Tier::kExotic:    return IM_COL32(0xCE, 0xAE, 0x33, a);
		case Tier::kLegendary: return IM_COL32(0x52, 0x2F, 0x65, a);
		case Tier::kRare:      return IM_COL32(0x50, 0x76, 0xA3, a);
		case Tier::kUncommon:  return IM_COL32(0x36, 0x6F, 0x42, a);
		default:               return IM_COL32(0xC3, 0xBC, 0xB4, a);
		}
	}

	Tier TierOf(RE::TESForm* a_form, RE::ExtraDataList* a_list)
	{
		if (!a_form) {
			return Tier::kCommon;
		}
		if (a_form->Is(RE::FormType::Shout)) {
			return Tier::kExotic;
		}
		if (auto* spell = a_form->As<RE::SpellItem>()) {
			return SpellTier(spell);
		}
		if (HasKeywordLike(a_form, { "DaedricArtifact" })) {
			return Tier::kExotic;
		}

		Tier tier = Tier::kCommon;
		if (HasKeywordLike(a_form, { "MaterialDaedric", "MaterialDragon" })) {
			tier = Tier::kLegendary;
		} else if (HasKeywordLike(a_form, { "MaterialEbony", "MaterialGlass", "MaterialStalhrim", "MaterialNordic", "MaterialBlades" })) {
			tier = Tier::kRare;
		} else if (HasKeywordLike(a_form, { "MaterialOrcish", "MaterialDwarven", "MaterialElven", "MaterialScaled", "MaterialFalmer",
					   "MaterialSteelPlate", "MaterialBonemold", "MaterialChitin", "MaterialDawnguard", "MaterialSilver", "MaterialDraugr" })) {
			tier = Tier::kUncommon;
		}
		if (EnchantmentOf(a_form, a_list) && tier < Tier::kLegendary) {
			tier = static_cast<Tier>(std::to_underlying(tier) + 1);
		}
		return tier;
	}

	std::string TypeName(RE::TESForm* a_form)
	{
		if (!a_form) {
			return {};
		}
		if (auto* weapon = a_form->As<RE::TESObjectWEAP>()) {
			using W = RE::WEAPON_TYPE;
			switch (weapon->GetWeaponType()) {
			case W::kOneHandSword:  return "Sword";
			case W::kOneHandDagger: return "Dagger";
			case W::kOneHandAxe:    return "War Axe";
			case W::kOneHandMace:   return "Mace";
			case W::kTwoHandSword:  return "Greatsword";
			case W::kTwoHandAxe:    return HasKeywordLike(weapon, { "WeapTypeWarhammer" }) ? "Warhammer" : "Battleaxe";
			case W::kBow:           return "Bow";
			case W::kCrossbow:      return "Crossbow";
			case W::kStaff:         return "Staff";
			default:                return "Weapon";
			}
		}
		if (auto* armor = a_form->As<RE::TESObjectARMO>()) {
			using S = RE::BIPED_MODEL::BipedObjectSlot;
			const char* weight = armor->IsHeavyArmor() ? "Heavy " : (armor->IsLightArmor() ? "Light " : "");
			const char* piece  = "Apparel";
			if (armor->IsShield()) {
				piece = "Shield";
			} else if (armor->HasPartOf(S::kBody)) {
				piece = *weight ? "Armor" : "Clothes";
			} else if (armor->HasPartOf(S::kCirclet)) {
				piece = "Circlet";
			} else if (armor->HasPartOf(S::kHead) || armor->HasPartOf(S::kHair)) {
				piece = *weight ? "Helmet" : "Hood";
			} else if (armor->HasPartOf(S::kHands)) {
				piece = *weight ? "Gauntlets" : "Gloves";
			} else if (armor->HasPartOf(S::kFeet)) {
				piece = *weight ? "Boots" : "Shoes";
			} else if (armor->HasPartOf(S::kAmulet)) {
				return "Necklace";
			} else if (armor->HasPartOf(S::kRing)) {
				return "Ring";
			}
			return fmt::format("{}{}", weight, piece);
		}
		if (a_form->Is(RE::FormType::Light)) {
			return "Torch";
		}
		if (a_form->Is(RE::FormType::Shout)) {
			return "Shout";
		}
		if (auto* spell = a_form->As<RE::SpellItem>()) {
			using T = RE::MagicSystem::SpellType;
			switch (spell->GetSpellType()) {
			case T::kPower:       return "Power";
			case T::kLesserPower: return "Lesser Power";
			case T::kVoicePower:  return "Shout";
			default:              break;
			}
			const auto* costliest = spell->GetCostliestEffectItem();
			const auto  school    = costliest && costliest->baseEffect ? SkillName(costliest->baseEffect->GetMagickSkill()) : std::string{};
			return school.empty() ? "Spell" : fmt::format("{} Spell", school);
		}
		return {};
	}

	void RequestCard(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name, const std::string& a_icon)
	{
		std::scoped_lock lock{ g_lock };
		if (g_wanted.formID == a_formID && g_wanted.listIndex == a_listIndex && g_wanted.name == a_name) {
			return;
		}
		g_wanted  = Wanted{ a_formID, a_listIndex, a_name, a_icon };
		g_changed = true;
	}

	void Tick()
	{
		Wanted wanted;
		{
			std::scoped_lock lock{ g_lock };
			if (!g_changed) {
				return;
			}
			g_changed = false;
			wanted    = g_wanted;
		}
		auto card = std::make_shared<const Card>(Build(wanted.formID, wanted.listIndex, wanted.name, wanted.icon));
		std::scoped_lock lock{ g_lock };
		g_card = std::move(card);
	}

	void DrawCard(RE::FormID a_formID, std::int32_t a_listIndex, const std::string& a_name, const std::string& a_hint, ImVec2 a_anchor,
		float a_pivotX)
	{
		std::shared_ptr<const Card> card;
		{
			std::scoped_lock lock{ g_lock };
			card = g_card;
		}
		const float scale = FUCK::GetDisplaySize().y / 1080.0f;
		const float width = 380.0f * scale;
		const float pad   = 14.0f * scale;

		// parchment, ink and a brown frame, as the tiles
		FUCK::PushStyleColor(ImGuiCol_PopupBg, ImVec4{ 0.90f, 0.85f, 0.74f, 0.98f });
		FUCK::PushStyleColor(ImGuiCol_Border, ImVec4{ 0.30f, 0.22f, 0.14f, 0.85f });
		FUCK::PushStyleColor(ImGuiCol_Separator, ImVec4{ 0.36f, 0.29f, 0.20f, 0.45f });
		FUCK::PushStyleColor(ImGuiCol_Text, Skin::INK);
		FUCK::PushStyleColor(ImGuiCol_TextDisabled, Skin::INK_FAINT);
		FUCK::PushStyleColor(ImGuiCol_ChildBg, ImVec4{ 0.0f, 0.0f, 0.0f, 0.0f });
		FUCK::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2{ pad, pad });
		FUCK::SetNextWindowSize(ImVec2{ width, 0.0f });
		// beside the box or grid, kept off the screen's top and bottom edges
		const ImVec2 display = FUCK::GetDisplaySize();
		a_anchor.y           = std::clamp(a_anchor.y, display.y * 0.28f, display.y * 0.72f);
		FUCK::SetNextWindowPos(a_anchor, 0, ImVec2{ a_pivotX, 0.5f });
		if (FUCK::BeginTooltip()) {
			if (!card || card->formID != a_formID || card->listIndex != a_listIndex) {
				FUCK::TextUnformatted(a_name.c_str());  // the card is a frame away
			} else {
				const ImVec4 tierColour = Vec(TierColour(card->tier));

				// header: the picture on its own tile, then the name and "Legendary War Axe"
				const float tile = 84.0f * scale;
				FUCK::BeginChild("##cardtile", ImVec2{ tile, tile });
				{
					const ImVec2 min = FUCK::GetCursorScreenPos();
					const ImVec2 max{ min.x + tile, min.y + tile };
					const auto   seed = static_cast<std::uint32_t>(card->formID);
					Skin::DrawPaper(min, max, seed);
					Skin::DrawWash(min, max, seed);
					if (const ImTextureID icon = Icons::Get(card->icon)) {
						const float inset = tile * 0.04f;
						FUCK::AddImage(icon, ImVec2{ min.x + inset, min.y + inset }, ImVec2{ max.x - inset, max.y - inset });
					}
					Skin::DrawFrame(min, max, false, scale);
					Skin::DrawTierCorner(min, max, std::to_underlying(card->tier));
				}
				FUCK::EndChild();
				FUCK::SameLine(0.0f, pad);

				FUCK::PushTextWrapPos(width - pad);
				const ImVec2 at = FUCK::GetCursorScreenPos();
				FUCK::PushFont(FUCK::GetFont(FUCK::Font::kBold), 26.0f * scale);
				FUCK::TextWrapped("%s", card->name.c_str());
				FUCK::PopFont();
				FUCK::SetCursorScreenPos(ImVec2{ at.x, FUCK::GetCursorScreenPos().y });
				FUCK::PushFont(FUCK::GetFont(FUCK::Font::kRegular), 18.0f * scale);
				const std::string type = card->type.empty() ? TierName(card->tier) : fmt::format("{} {}", TierName(card->tier), card->type);
				// the tier's colour, darkened to read on paper; Common in faint ink
				FUCK::TextColored(card->tier == Tier::kCommon ? Skin::INK_FAINT : ImVec4{ tierColour.x * 0.75f, tierColour.y * 0.75f,
					tierColour.z * 0.75f, 1.0f }, "%s", type.c_str());
				FUCK::PopFont();
				FUCK::PopTextWrapPos();

				// keep the header at least the tile's height
				const float below = at.y - pad + tile + pad * 0.5f;
				if (FUCK::GetCursorScreenPos().y < below) {
					FUCK::SetCursorScreenPos(ImVec2{ FUCK::GetCursorScreenPos().x, below });
				}

				FUCK::PushFont(FUCK::GetFont(FUCK::Font::kRegular), 18.0f * scale);
				FUCK::PushTextWrapPos(width - pad);
				if (!card->stats.empty()) {
					FUCK::Separator();
					std::string line;
					for (const auto& [label, value] : card->stats) {
						line += fmt::format("{}{} {}", line.empty() ? "" : "     ", label, value);
					}
					FUCK::TextUnformatted(line.c_str());
				}
				if (!card->effects.empty()) {
					FUCK::Separator();
					for (const auto& effect : card->effects) {
						FUCK::TextWrapped("%s", effect.c_str());
					}
				}
				if (!card->description.empty()) {
					FUCK::Separator();
					FUCK::TextColoredWrapped(Skin::INK_FAINT, "%s", card->description.c_str());
				}
				if (!a_hint.empty()) {
					FUCK::Separator();
					FUCK::TextColored(Skin::INK_FAINT, "%s", a_hint.c_str());
				}
				FUCK::PopTextWrapPos();
				FUCK::PopFont();
			}
			FUCK::EndTooltip();
		}
		FUCK::PopStyleVar();
		FUCK::PopStyleColor(6);
	}
}
