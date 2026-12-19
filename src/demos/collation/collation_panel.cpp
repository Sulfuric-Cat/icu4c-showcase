// ImGui panel for the "Collation" tab. Drawing only.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "demos/collation/collator.hpp"

namespace demo {

void draw_collation_panel() {
    static std::string items = "résumé\nResume\nresume\nRÉSUMÉ\nitem 10\nitem 9\nco-op\ncoop\nZebra\nÖl\nOfen\nÄpfel\nApfel";
    static CollationOptions options;
    static bool use_rules = false;
    static std::string rules = "&a < c < b";

    ui::input_multiline("strings (one per line)##coll", items, 6);
    ui::samples(items, {{"accents & case", "résumé\nResume\nresume\nRÉSUMÉ\nrésume"},
                        {"German", "Ölz\nOfen\nÄpfel\nApfel\nZebra\nMüller\nMueller\nMuller"},
                        {"numbers", "item 10\nitem 9\nitem 100\nitem 1"},
                        {"Korean + Latin", "하늘\n가방\nApple\n나무\nbanana\n다리"},
                        {"Chinese", "中\n文\n一\n二\n三\n人"},
                        {"punctuation", "co-op\ncoop\nco op\nde luxe\ndeluxe"}});
    ui::locale_input("locale##coll", options.locale);
    ui::samples(options.locale, {{"sv", "sv"}, {"de-u-co-phonebk", "de-u-co-phonebk"}, {"zh-u-co-pinyin", "zh-u-co-pinyin"},
                                 {"zh-u-co-stroke", "zh-u-co-stroke"}, {"es-u-co-trad", "es-u-co-trad"},
                                 {"en-u-kn-true", "en-u-kn-true"}});
    ImGui::SetNextItemWidth(220.0f);
    ImGui::SliderInt("strength (1 primary .. 5 identical)", &options.strength, 1, 5);
    ImGui::Checkbox("numeric", &options.numeric);
    ImGui::SameLine();
    ImGui::Checkbox("case level", &options.case_level);
    ImGui::SameLine();
    ImGui::Checkbox("shifted (ignore punctuation)", &options.shifted);
    ImGui::SameLine();
    ImGui::Checkbox("backwards accents", &options.backwards_secondary);
    ui::combo("case first", options.case_first, {"off", "upper first", "lower first"});
    ImGui::Checkbox("use tailoring rules instead of the locale", &use_rules);
    if (use_rules) {
        ui::input("rules", rules);
        ui::samples(rules, {{"c before b", "&a < c < b"}, {"ch as a letter", "&c < ch <<< Ch <<< CH"},
                            {"digits last", "&[last regular] < 0 < 1 < 2 < 3 < 4 < 5 < 6 < 7 < 8 < 9"}});
    }
    CollationOptions effective = options;
    effective.rules = use_rules ? rules : "";

    const std::vector<std::string> lines = ui::split_lines(items);
    std::string error;

    if (ui::section("Sorted")) {
        std::vector<std::vector<std::string>> rows;
        for (const std::string& item : sort_strings(lines, effective, error)) {
            std::string key_error;
            rows.push_back({item, sort_key_hex(item, effective, key_error)});
        }
        ui::error(error);
        ui::table("sorted", {"string", "sort key (memcmp order = collation order)"}, rows, 300.0f);
    }

    if (ui::section("Compare two strings, collation elements")) {
        static std::string a = "resume", b = "Résumé";
        ui::input("a##coll", a);
        ui::input("b##coll", b);
        const int order = compare_strings(a, b, effective, error);
        ui::error(error);
        ui::value("compare(a, b)", order < 0 ? "a < b" : order > 0 ? "a > b" : "equal at this strength");
        std::string elements;
        for (const std::string& element : collation_elements(a, effective, error)) elements += element + "  ";
        ui::value("collation elements of a (primary.secondary.tertiary)", elements);
    }

    if (ui::section("AlphabeticIndex")) {
        std::vector<std::vector<std::string>> rows;
        for (const IndexBucket& bucket : build_index(lines, effective.locale, error)) {
            std::string members;
            for (const std::string& item : bucket.items) members += item + ", ";
            rows.push_back({bucket.label, members});
        }
        ui::error(error);
        ui::table("index", {"bucket", "items"}, rows, 240.0f);
    }

    if (ui::section("StringSearch")) {
        static std::string pattern = "resume";
        static std::string haystack = "My Résumé, your RESUME and his resume.";
        static int strength = 1;
        ui::input("search for", pattern);
        ui::input("in", haystack);
        ImGui::SetNextItemWidth(220.0f);
        ImGui::SliderInt("search strength", &strength, 1, 3);
        std::vector<std::vector<std::string>> rows;
        for (const SearchMatch& match : search(pattern, haystack, effective.locale, strength, error)) {
            rows.push_back({std::to_string(match.start), std::to_string(match.length), match.text});
        }
        ui::error(error);
        ui::table("matches", {"start", "length", "matched text"}, rows, 160.0f);
        ui::note("Strength 1 ignores accents and case, 2 ignores case only, 3 matches exactly (up to canonical "
                 "equivalence).");
    }
}

}  // namespace demo
