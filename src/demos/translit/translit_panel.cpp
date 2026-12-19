// ImGui panels for the "Transliteration" and "Regular expressions" tabs.
// Drawing only.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "demos/regex/regex.hpp"
#include "demos/translit/transliteration.hpp"

namespace demo {

void draw_translit_panel() {
    static std::string text = "Ελληνικά, Русский, 한국어, 日本語 カタカナ, العربية, café";
    static std::string id = "Any-Latin; Latin-ASCII";
    static bool inverse = false;
    static const std::vector<std::string> ids = transliterator_ids();

    ui::input_multiline("text##tr", text, 2);
    ui::input("transliterator id", id);
    ui::samples(id, {{"Any-Latin", "Any-Latin"}, {"to ASCII", "Any-Latin; Latin-ASCII"},
                     {"remove accents", "NFD; [:Nonspacing Mark:] Remove; NFC"}, {"Hangul-Latin", "Hangul-Latin"},
                     {"Latin-Katakana", "Latin-Katakana"}, {"Latin-Cyrillic", "Latin-Cyrillic"},
                     {"names", "Any-Name"}, {"hex", "Any-Hex/Unicode"}, {"publishing", "Any-Publishing"},
                     {"fullwidth", "Halfwidth-Fullwidth"}, {"filtered upper", "[:Greek:] Upper"}});
    ImGui::Checkbox("inverse (UTRANS_REVERSE)", &inverse);

    if (ui::section("Transliterator")) {
        std::string error;
        const std::string result = transliterate(text, id, inverse, error);
        ui::value("result", result);
        ui::error(error);
        ui::value("display name", transliterator_display_name(id, "en"));
        ui::value("built-in ids", std::to_string(ids.size()));
        static std::string filter = "Latin";
        ui::input("find ids containing", filter);
        std::string matching;
        int shown = 0;
        for (const std::string& candidate : ids) {
            if (candidate.find(filter) != std::string::npos && shown < 60) {
                matching += candidate + "   ";
                ++shown;
            }
        }
        ui::value("ids", matching);
    }

    if (ui::section("Custom rules")) {
        static std::string rules = "# digraphs first, then single letters\nsch > ʃ;\nch > x;\n([aeiou]) h > $1 ː;\n:: Lower;";
        static std::string input = "Schach Bahn Kuh";
        ui::input_multiline("rules", rules, 5);
        ui::input("input##rules", input);
        std::string error;
        ui::value("result", transliterate_with_rules(input, rules, error));
        ui::error(error);
    }
}

void draw_regex_panel() {
    static std::string pattern = "(?<word>\\p{Script=Hangul}+)|(\\d{4})-(\\d{2})";
    static std::string text = "서울 2026-12 release, 부산 and 1999-01. Ünïcödé WORDS, wörter, 東京.";
    static RegexFlags flags;
    ui::input("pattern##re", pattern);
    ui::samples(pattern, {{"script property", "\\p{Script=Hangul}+"},
                          {"set difference", "[\\p{L}--\\p{Script=Latin}]+"},
                          {"named groups", "(?<year>\\d{4})-(?<month>\\d{2})"},
                          {"uppercase words", "\\b\\p{Lu}+\\b"},
                          {"grapheme clusters", "\\X"},
                          {"lookbehind", "(?<=\\d{4}-)\\d{2}"}});
    ui::input_multiline("text##re", text, 2);
    ImGui::Checkbox("case insensitive", &flags.case_insensitive);
    ImGui::SameLine();
    ImGui::Checkbox("comments", &flags.comments);
    ImGui::SameLine();
    ImGui::Checkbox("dot matches newline", &flags.dot_all);
    ImGui::SameLine();
    ImGui::Checkbox("multiline", &flags.multiline);
    ImGui::SameLine();
    ImGui::Checkbox("UAX #29 word boundaries", &flags.unicode_words);
    std::string error;

    if (ui::section("find()")) {
        const std::vector<RegexMatch> matches = regex_find_all(pattern, text, flags, error);
        ui::error(error);
        std::vector<std::vector<std::string>> rows;
        for (const RegexMatch& match : matches) {
            std::string groups;
            for (size_t i = 1; i < match.groups.size(); ++i) {
                groups += "[" + std::to_string(i) + "] \"" + match.groups[i] + "\"  ";
            }
            rows.push_back({std::to_string(match.start), std::to_string(match.end), match.groups[0], groups});
        }
        ui::value("matches", std::to_string(matches.size()));
        ui::table("matches", {"start", "end", "match", "groups"}, rows, 260.0f);
    }

    if (ui::section("replaceAll() and split()")) {
        static std::string replacement = "<$0>";
        ui::input("replacement ($1, ${name})", replacement);
        ui::value("replaceAll", regex_replace_all(pattern, text, replacement, flags, error));
        ui::error(error);

        static std::string split_pattern = "[,.]\\s*";
        ui::input("split pattern", split_pattern);
        std::string parts;
        for (const std::string& part : regex_split(split_pattern, text, error)) parts += "[" + part + "] ";
        ui::error(error);
        ui::value("split", parts);
    }
}

}  // namespace demo
