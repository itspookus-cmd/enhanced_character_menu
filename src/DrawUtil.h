#pragma once

#include "Settings.h"

// small helpers shared by the boxes and the grid. render thread
namespace ECM::DrawUtil
{
	inline ImU32 Colour(int a_r, int a_g, int a_b, float a_alpha)
	{
		return IM_COL32(a_r, a_g, a_b, static_cast<int>(std::clamp(a_alpha, 0.0f, 1.0f) * 255.0f));
	}

	inline constexpr int GOLD_R = 232, GOLD_G = 196, GOLD_B = 104;

	// pixels per stage unit
	inline float StageScale()
	{
		const ImVec2 display = FUCK::GetDisplaySize();
		return display.y > 0.0f ? display.y / Settings::STAGE_HEIGHT : 1.0f;
	}

	inline bool InRect(const ImVec2& a_point, const ImVec2& a_min, const ImVec2& a_max, float a_grow = 0.0f)
	{
		return a_point.x >= a_min.x - a_grow && a_point.x <= a_max.x + a_grow && a_point.y >= a_min.y - a_grow && a_point.y <= a_max.y + a_grow;
	}

	// SetTooltip takes a format string, so a % in an item's name would be read as one
	inline std::string Escape(std::string_view a_text)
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

	// word-wraps a_text to a_width in the current font, at most a_maxLines lines, the last one cut with "..." if it
	// doesn't all fit. a word wider than a line is broken mid-word
	inline std::vector<std::string> FitText(std::string_view a_text, float a_width, int a_maxLines)
	{
		std::vector<std::string> lines;
		if (a_maxLines <= 0 || a_width <= 1.0f) {
			return lines;
		}
		auto width = [](const std::string& a_s) { return FUCK::CalcTextSize(a_s.c_str()).x; };

		std::string current;
		std::size_t pos       = 0;
		bool        truncated = false;
		while (pos < a_text.size()) {
			std::size_t end = a_text.find(' ', pos);
			if (end == std::string_view::npos) {
				end = a_text.size();
			}
			std::string word{ a_text.substr(pos, end - pos) };
			pos = end + 1;

			std::string candidate = current.empty() ? word : current + " " + word;
			if (width(candidate) <= a_width) {
				current = std::move(candidate);
				continue;
			}
			if (!current.empty()) {
				lines.push_back(std::move(current));
				current.clear();
				if (static_cast<int>(lines.size()) == a_maxLines) {
					truncated = true;
					break;
				}
			}
			// the word alone, broken if it's too wide for a line
			while (!word.empty() && width(word) > a_width) {
				std::size_t fit = word.size();
				while (fit > 1 && width(word.substr(0, fit)) > a_width) {
					--fit;
				}
				lines.push_back(word.substr(0, fit));
				word.erase(0, fit);
				if (static_cast<int>(lines.size()) == a_maxLines) {
					truncated = true;
					break;
				}
			}
			if (truncated) {
				break;
			}
			current = std::move(word);
		}
		if (!truncated && !current.empty()) {
			if (static_cast<int>(lines.size()) < a_maxLines) {
				lines.push_back(std::move(current));
			} else {
				truncated = true;
			}
		}

		if (truncated && !lines.empty()) {
			auto& last = lines.back();
			while (!last.empty() && width(last + "...") > a_width) {
				last.pop_back();
			}
			last += "...";
		}
		return lines;
	}

	// draws lines from a_pos down, one line height apart
	inline float DrawLines(const std::vector<std::string>& a_lines, ImVec2 a_pos, bool a_dim)
	{
		const float lineHeight = FUCK::CalcTextSize("Ag").y;
		for (const auto& line : a_lines) {
			FUCK::SetCursorScreenPos(a_pos);
			if (a_dim) {
				FUCK::TextDisabled("%s", line.c_str());
			} else {
				FUCK::TextUnformatted(line.c_str());
			}
			a_pos.y += lineHeight;
		}
		return a_pos.y;
	}
}
