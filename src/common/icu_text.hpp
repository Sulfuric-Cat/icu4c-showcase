// Shared helper: UTF-8 <-> icu::UnicodeString, and readable error codes.
//
// Needs:  <unicode/unistr.h>, <unicode/utypes.h>   Library: ICU::uc
//
// The demos keep all text in std::string (UTF-8) at their boundaries, because
// that is what Dear ImGui and most C++ code use, and convert to ICU's UTF-16
// UnicodeString only where an ICU API wants it. These few functions are the
// only shared code the demo files depend on.
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <unicode/unistr.h>
#include <unicode/utypes.h>

namespace showcase {

// UTF-8 -> UTF-16. Ill-formed input bytes become U+FFFD, as ICU defines.
icu::UnicodeString from_utf8(std::string_view utf8);

// UTF-16 -> UTF-8. Unpaired surrogates become U+FFFD.
std::string to_utf8(const icu::UnicodeString& text);
std::string to_utf8(const char16_t* text, int32_t length);

// One code point as UTF-8, e.g. 0x1F600 -> "\xF0\x9F\x98\x80".
std::string to_utf8(UChar32 code_point);

// "U_ZERO_ERROR", "U_BUFFER_OVERFLOW_ERROR", ... (u_errorName).
std::string error_name(UErrorCode status);

// "U+0041", "U+1F600".
std::string code_point_label(UChar32 code_point);

// The code points of a UTF-8 string, and the same as "U+0065 U+0301" text
// (handy for showing invisible differences such as combining marks).
std::vector<UChar32> code_points(std::string_view utf8);
std::string code_point_list(std::string_view utf8);

}  // namespace showcase
