// icu::UnicodeString basics.
//
// Headers:   <unicode/unistr.h>, <unicode/ustring.h>
// Library:   ICU::uc
// Shows:     UnicodeString construction from UTF-8, length in UTF-16 units vs
//            code points, code point indexing (moveIndex32, char32At),
//            findAndReplace, reverse, unescape, code point order comparison,
//            and the C string API (u_strToUTF8, u_strCompare).
// Guide:     https://unicode-org.github.io/icu/userguide/strings/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>

namespace demo {

struct StringInfo {
    int32_t utf8_bytes = 0;
    int32_t utf16_units = 0;    // UnicodeString::length()
    int32_t code_points = 0;    // UnicodeString::countChar32()
    bool has_supplementary = false;
    std::string reversed;       // UnicodeString::reverse() keeps surrogate pairs intact
};

StringInfo describe_string(std::string_view utf8);

// Substring addressed in code points (not UTF-16 units).
std::string substring_by_code_points(std::string_view utf8, int32_t first, int32_t count);

std::string find_and_replace(std::string_view text, std::string_view what, std::string_view with);

// "\\u00E9 \\U0001F600 \\n" -> the characters (UnicodeString::unescape).
std::string unescape(std::string_view escaped);

// The reverse: everything outside printable ASCII as \uXXXX / \UXXXXXXXX.
std::string escape_non_ascii(std::string_view utf8);

// < 0, 0, > 0. UTF-16 code unit order and code point order differ for
// supplementary characters vs U+E000..U+FFFF.
int compare_code_unit_order(std::string_view a, std::string_view b);
int compare_code_point_order(std::string_view a, std::string_view b);

// C API round trip: UTF-8 -> UChar[] -> UTF-8 with u_strFromUTF8 / u_strToUTF8.
// Returns the error name ("U_ZERO_ERROR" on success) and fills `out`.
std::string c_api_round_trip(std::string_view utf8, std::string& out);

}  // namespace demo
