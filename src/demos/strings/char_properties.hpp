// Unicode character properties and UnicodeSet.
//
// Headers:   <unicode/uchar.h>, <unicode/uscript.h>, <unicode/uniset.h>
// Library:   ICU::uc
// Shows:     u_charName / u_charFromName, general category, script and
//            script extensions, block, East Asian width, numeric value, bidi
//            class, combining class, age, binary properties (emoji ...),
//            emoji sequences (u_stringHasBinaryProperty), UnicodeSet patterns,
//            set contents and span().
// Guide:     https://unicode-org.github.io/icu/userguide/strings/properties.html
//            https://unicode-org.github.io/icu/userguide/strings/unicodeset.html
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <unicode/umachine.h>

namespace demo {

struct CharInfo {
    UChar32 code_point = 0;
    std::string name;               // "LATIN SMALL LETTER A"; empty if unnamed
    std::string general_category;   // "Lowercase_Letter"
    std::string script;             // "Latin"
    std::string script_extensions;  // "Arab Syrc Thaa" (empty if only the main script)
    std::string block;              // "Basic Latin"
    std::string east_asian_width;   // "Narrow", "Wide", ...
    std::string bidi_class;         // "Left_To_Right"
    std::string line_break;         // "Alphabetic"
    std::string age;                // Unicode version that added it, "1.1"
    std::string numeric_value;      // "0.5", or empty if none
    int combining_class = 0;
    bool is_alphabetic = false;
    bool is_white_space = false;
    bool is_emoji = false;
    bool is_emoji_presentation = false;
    bool is_extended_pictographic = false;
    bool is_default_ignorable = false;
};

CharInfo describe_code_point(UChar32 code_point);

// One CharInfo per code point of the text.
std::vector<CharInfo> describe_text(std::string_view utf8);

// u_charFromName: "GRINNING FACE" -> 0x1F600. Returns -1 if unknown.
UChar32 code_point_from_name(std::string_view name);

// Is the whole string one emoji (including ZWJ sequences, flags, keycaps)?
// Uses the string property RGI_Emoji (ICU 70+).
bool is_rgi_emoji(std::string_view utf8);

// --- UnicodeSet ---------------------------------------------------------------

struct SetResult {
    bool ok = false;
    std::string error;              // u_errorName on failure
    int32_t size = 0;               // code points + strings
    std::string canonical_pattern;  // toPattern(): ranges merged and sorted
    std::vector<UChar32> code_points;       // the first `max_items`
    std::vector<std::string> strings;       // multi-character strings, e.g. from [{ch}]
};

// Patterns: "[a-z]", "[:Greek:]", "[\\p{Lu}&[\\p{Script=Cyrillic}]]",
// "[[:Emoji:]-[0-9#*]]", "[a-z{ch}]".
SetResult parse_unicode_set(std::string_view pattern, int32_t max_items);

// Splits the text into alternating runs: {text, true} is inside the set,
// {text, false} outside (UnicodeSet::span / spanBack logic).
std::vector<std::pair<std::string, bool>> span_text(std::string_view utf8, std::string_view pattern,
                                                    std::string& error);

}  // namespace demo
