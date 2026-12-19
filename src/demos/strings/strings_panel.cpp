// ImGui panel for the "Strings & properties" tab. Drawing only: all ICU calls
// are in unicode_string.cpp, utf_iteration.cpp and char_properties.cpp.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/fonts.hpp"
#include "app/ui.hpp"
#include "common/icu_text.hpp"
#include "demos/strings/char_properties.hpp"
#include "demos/strings/unicode_string.hpp"
#include "demos/strings/utf_iteration.hpp"

namespace demo {

static std::vector<std::vector<std::string>> rows_of(const std::vector<CodePointEntry>& entries) {
    std::vector<std::vector<std::string>> rows;
    for (const CodePointEntry& entry : entries) {
        rows.push_back({std::to_string(entry.offset), std::to_string(entry.length),
                        showcase::code_point_label(entry.code_point), showcase::to_utf8(entry.code_point),
                        entry.well_formed ? "" : "ill-formed"});
    }
    return rows;
}

void draw_strings_panel() {
    static std::string text = "Héllo, 世界! 👋🏽 e\u0301 ﬁ";

    ui::input("text##strings", text);
    ui::samples(text, {{"mixed", "Héllo, 世界! 👋🏽 e\u0301 ﬁ"},
                       {"emoji ZWJ", "👩‍👩‍👧‍👦 🏳️‍🌈 🇰🇷 1️⃣"},
                       {"ill-formed UTF-8", "ok \xC3\x28 \xF0\x9F\x98 end"},
                       {"scripts", "Aa Ωω Жж אב عربي हिन्दी ไทย 한글 かな 漢字"}});

    if (ui::section("UnicodeString")) {
        const StringInfo info = describe_string(text);
        ui::value("UTF-8 bytes", std::to_string(info.utf8_bytes));
        ui::value("UTF-16 code units (length())", std::to_string(info.utf16_units));
        ui::value("code points (countChar32())", std::to_string(info.code_points));
        ui::value("reverse()", info.reversed);
        ui::value("escaped", escape_non_ascii(text));

        static int first = 7, count = 2;
        ImGui::SetNextItemWidth(120.0f);
        ImGui::InputInt("first code point", &first);
        ImGui::SameLine();
        ImGui::SetNextItemWidth(120.0f);
        ImGui::InputInt("count", &count);
        ui::value("substring by code points", substring_by_code_points(text, first, count));

        static std::string what = "l", with = "L";
        ui::input("find##strings", what);
        ui::input("replace with##strings", with);
        ui::value("findAndReplace()", find_and_replace(text, what, with));

        static std::string escaped = "caf\\u00E9 \\U0001F600 tab:\\t.";
        ui::input("escaped input", escaped);
        ui::value("unescape()", unescape(escaped));

        static std::string a = "\xEF\xBC\xA1", b = "\xF0\x9F\x98\x80";   // U+FF21, U+1F600
        ui::input("compare a", a);
        ui::input("compare b", b);
        ui::value("compare() (UTF-16 code unit order)", std::to_string(compare_code_unit_order(a, b)));
        ui::value("compareCodePointOrder()", std::to_string(compare_code_point_order(a, b)));
        ui::note("U+FF21 sorts after U+1F600 in code unit order (surrogates are D800..DFFF) but before it in "
                 "code point order.");
    }

    if (ui::section("UTF-8 / UTF-16 iteration")) {
        static int method = 0;
        ui::combo("method", method,
                  {"U8_NEXT macro (UTF-8)", "utfStringCodePoints (UTF-8, header-only C++)", "UText over UTF-8",
                   "U16_NEXT macro (UTF-16)", "utfStringCodePoints (UTF-16, header-only C++)"});
        const std::u16string utf16 = to_utf16(text);
        std::vector<CodePointEntry> entries;
        switch (method) {
            case 0: entries = iterate_utf8_macros(text); break;
            case 1: entries = iterate_utf8_cpp(text); break;
            case 2: entries = iterate_utext(text); break;
            case 3: entries = iterate_utf16_macros(utf16); break;
            default: entries = iterate_utf16_cpp(utf16); break;
        }
        ImGui::PushFont(app::fonts().mono, 0.0f);
        ui::value("UTF-8 ", hex_units(std::string_view(text)));
        ui::value("UTF-16", hex_units(std::u16string_view(utf16)));
        ImGui::PopFont();
        ui::value("UTF-32 code points", std::to_string(to_utf32(text).size()));
        ui::table("iteration", {"offset", "units", "code point", "char", ""}, rows_of(entries), 260.0f);
        ui::note("Offsets and lengths are in code units of the chosen encoding (bytes for UTF-8). "
                 "utfiterator.h is a draft API (ICU 78).");
    }

    if (ui::section("Character properties")) {
        std::vector<std::vector<std::string>> rows;
        for (const CharInfo& info : describe_text(text)) {
            std::string flags;
            if (info.is_alphabetic) flags += "Alpha ";
            if (info.is_white_space) flags += "WSpace ";
            if (info.is_emoji) flags += "Emoji ";
            if (info.is_emoji_presentation) flags += "EPres ";
            if (info.is_default_ignorable) flags += "DI ";
            rows.push_back({showcase::code_point_label(info.code_point), showcase::to_utf8(info.code_point), info.name,
                            info.general_category, info.script, info.script_extensions, info.east_asian_width,
                            info.bidi_class, info.numeric_value, std::to_string(info.combining_class), info.age,
                            flags});
        }
        ui::table("properties",
                  {"code point", "char", "name", "category", "script", "scx", "EA width", "bidi", "numeric", "ccc",
                   "age", "binary"},
                  rows, 300.0f);

        static std::string name = "GRINNING FACE";
        ui::input("u_charFromName", name);
        const UChar32 named = code_point_from_name(name);
        ui::value("result", named < 0 ? std::string("(no such character)")
                                      : showcase::code_point_label(named) + "  " + showcase::to_utf8(named));

        static std::string emoji = "👩‍👩‍👧‍👦";
        ui::input("RGI emoji?", emoji);
        ui::value("u_stringHasBinaryProperty(UCHAR_RGI_EMOJI)", is_rgi_emoji(emoji) ? "yes" : "no");
    }

    if (ui::section("UnicodeSet")) {
        static std::string pattern = "[[:Greek:]&[:Lu:]]";
        ui::input("pattern", pattern);
        ui::samples(pattern, {{"Greek capitals", "[[:Greek:]&[:Lu:]]"},
                              {"emoji minus ASCII", "[[:Emoji:]-[\\u0000-\\u007F]]"},
                              {"Hangul syllables", "[\\uAC00-\\uD7A3]"},
                              {"with strings", "[a-c{ch}{ll}]"},
                              {"digits of any script", "[:Nd:]"}});
        const SetResult set = parse_unicode_set(pattern, 120);
        if (!set.ok) {
            ui::error("invalid pattern: " + set.error);
        } else {
            ui::value("size()", std::to_string(set.size));
            ui::value("toPattern()", set.canonical_pattern);
            std::string contents;
            for (const UChar32 c : set.code_points) {
                contents += showcase::to_utf8(c);
                contents += ' ';
            }
            for (const std::string& s : set.strings) {
                contents += "{" + s + "} ";
            }
            ui::value("first items", contents);
        }

        std::string error;
        const auto runs = span_text(text, pattern, error);
        if (error.empty()) {
            std::string marked;
            for (const auto& run : runs) {
                marked += run.second ? "[" + run.first + "]" : run.first;
            }
            ui::value("span() over the text (matches in [ ])", marked);
        }
    }
}

}  // namespace demo
