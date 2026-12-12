#include "IconPack.h"

#include "ItemInfo.h"

#include <filesystem>
#include <fstream>
#include <unordered_map>

namespace ECM::IconPack
{
	namespace
	{
		constexpr std::array<std::string_view, 3> EXTENSIONS{ ".png", ".jpg", ".webp" };

		std::mutex                                   g_lock;
		std::unordered_map<std::string, std::string> g_files;  // lower-case path without extension -> path as on disk

		std::string Lower(std::string a_text)
		{
			for (auto& c : a_text) {
				c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
			}
			return a_text;
		}

		std::string Utf8(const std::filesystem::path& a_path)
		{
			const auto text = a_path.u8string();
			return std::string(reinterpret_cast<const char*>(text.data()), text.size());
		}

		// "icons/Skyrim.esm/012EB7", the picture's path without its extension
		std::string Stem(RE::TESForm* a_form)
		{
			const auto* file = a_form->GetFile(0);
			if (!file) {
				return {};  // made in game: no plugin to file it under
			}
			const bool light = a_form->GetFormID() >> 24 == 0xFE;
			return light ? fmt::format("icons/{}/{:03X}", file->GetFilename(), a_form->GetLocalFormID() & 0xFFF)
			             : fmt::format("icons/{}/{:06X}", file->GetFilename(), a_form->GetLocalFormID() & 0xFFFFFF);
		}

		std::string Find(const std::string& a_stem)
		{
			std::scoped_lock lock{ g_lock };
			const auto       it = g_files.find(Lower(a_stem));
			return it != g_files.end() ? it->second : std::string{};
		}

		std::string Csv(std::string_view a_text)
		{
			std::string out = "\"";
			for (const char c : a_text) {
				out += c == '"' ? std::string("\"\"") : std::string(1, c);
			}
			return out + "\"";
		}
	}

	void Rescan()
	{
		std::unordered_map<std::string, std::string> files;
		const std::filesystem::path                  root  = std::filesystem::path(ROOT);
		const std::filesystem::path                  icons = root / "icons";
		std::error_code                              ec;
		for (auto it = std::filesystem::recursive_directory_iterator(icons, ec); !ec && it != std::filesystem::recursive_directory_iterator();
			 it.increment(ec)) {
			if (!it->is_regular_file(ec)) {
				continue;
			}
			const auto ext = Lower(Utf8(it->path().extension()));
			if (std::ranges::find(EXTENSIONS, ext) == EXTENSIONS.end()) {
				continue;
			}
			auto relative = Utf8(std::filesystem::relative(it->path(), root, ec));
			std::ranges::replace(relative, '\\', '/');
			const auto stem = relative.substr(0, relative.size() - ext.size());
			files.try_emplace(Lower(stem), relative);
		}
		logger::info("[IconPack] {}: {} pictures", Utf8(icons), files.size());
		std::scoped_lock lock{ g_lock };
		g_files = std::move(files);
	}

	std::string OwnPath(RE::TESForm* a_form)
	{
		const auto stem = a_form ? Stem(a_form) : std::string{};
		return stem.empty() ? std::string{} : stem + ".png";
	}

	std::string PathFor(RE::TESForm* a_form)
	{
		if (!a_form) {
			return {};
		}
		if (const auto stem = Stem(a_form); !stem.empty()) {
			if (auto path = Find(stem); !path.empty()) {
				return path;
			}
		}
		return Find(fmt::format("icons/types/{}", ItemInfo::Category(a_form)));
	}

	int WriteList()
	{
		auto* dh = RE::TESDataHandler::GetSingleton();
		if (!dh) {
			return -1;
		}
		Rescan();
		const auto    path = std::filesystem::path(ROOT) / "icon-list.csv";
		std::error_code ec;
		std::filesystem::create_directories(path.parent_path(), ec);
		std::ofstream out(path, std::ios::binary | std::ios::trunc);
		if (!out) {
			logger::warn("[IconPack] couldn't write {}", Utf8(path));
			return -1;
		}
		out << "\xEF\xBB\xBF";  // UTF-8, for Excel
		out << "file,name,type,fallback,has picture,plugin,form id\n";

		int        lines = 0;
		const auto write = [&](RE::TESForm* a_form) {
			const char* name = a_form ? a_form->GetName() : nullptr;
			if (!name || !*name || !a_form->GetFile(0)) {
				return;
			}
			const auto own      = OwnPath(a_form);
			const auto has      = !Find(own.substr(0, own.size() - 4)).empty();
			const auto fallback = fmt::format("icons/types/{}.png", ItemInfo::Category(a_form));
			out << Csv(own) << ',' << Csv(name) << ',' << Csv(ItemInfo::TypeName(a_form)) << ',' << Csv(fallback) << ','
				<< (has ? "yes" : "no") << ',' << Csv(a_form->GetFile(0)->GetFilename()) << ',' << fmt::format("{:08X}", a_form->GetFormID())
				<< '\n';
			++lines;
		};
		for (auto* weapon : dh->GetFormArray<RE::TESObjectWEAP>()) {
			if (weapon && weapon->GetPlayable()) {
				write(weapon);
			}
		}
		for (auto* armor : dh->GetFormArray<RE::TESObjectARMO>()) {
			if (armor && armor->GetPlayable() && !armor->templateArmor) {
				write(armor);
			}
		}
		for (auto* light : dh->GetFormArray<RE::TESObjectLIGH>()) {
			if (light && light->CanBeCarried()) {
				write(light);
			}
		}
		for (auto* spell : dh->GetFormArray<RE::SpellItem>()) {
			using T = RE::MagicSystem::SpellType;
			if (!spell || spell->Is(RE::FormType::Scroll)) {
				continue;
			}
			const auto type = spell->GetSpellType();
			if (type == T::kSpell || type == T::kPower || type == T::kLesserPower || type == T::kVoicePower) {
				write(spell);
			}
		}
		for (auto* shout : dh->GetFormArray<RE::TESShout>()) {
			write(shout);
		}
		logger::info("[IconPack] wrote {} lines to {}", lines, Utf8(path));
		return lines;
	}

	std::size_t FileCount()
	{
		std::scoped_lock lock{ g_lock };
		return g_files.size();
	}
}
