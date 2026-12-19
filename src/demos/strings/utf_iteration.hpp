// Iterating code points in UTF-8 / UTF-16 / UTF-32 text.
//
// Headers:   <unicode/utf8.h>, <unicode/utf16.h>   (C macros, no library)
//            <unicode/utfiterator.h>               (C++17 header-only iterators)
//            <unicode/utext.h>                     (UText, ICU::uc)
// Library:   the macros and utfiterator.h need no library at all; UText and
//            UnicodeString::toUTF32 need ICU::uc
// Shows:     U8_NEXT / U16_NEXT, icu::header::utfStringCodePoints (range-for
//            over code points with ill-formed input handling), UText over
//            UTF-8 with native (byte) indexes, UTF-32 conversion.
// Status:    utfiterator.h is @draft ICU 78 (API may still change).
// Guide:     https://unicode-org.github.io/icu/userguide/strings/utf-8.html
//            https://unicode-org.github.io/icu/userguide/strings/utext.html
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <unicode/umachine.h>   // UChar32

namespace demo {

struct CodePointEntry {
    UChar32 code_point = 0;     // U+FFFD for an ill-formed sequence
    int32_t offset = 0;         // index of the first code unit
    int32_t length = 0;         // number of code units
    bool well_formed = true;
};

// C macros.
std::vector<CodePointEntry> iterate_utf8_macros(std::string_view bytes);
std::vector<CodePointEntry> iterate_utf16_macros(std::u16string_view units);

// C++ header-only iterators (same results, range-for style).
std::vector<CodePointEntry> iterate_utf8_cpp(std::string_view bytes);
std::vector<CodePointEntry> iterate_utf16_cpp(std::u16string_view units);

// UText over UTF-8: offsets are native indexes, i.e. byte offsets.
std::vector<CodePointEntry> iterate_utext(std::string_view bytes);
// The same text walked backwards with UTEXT_PREVIOUS32.
std::vector<UChar32> iterate_utext_backwards(std::string_view bytes);

std::u16string to_utf16(std::string_view utf8);
std::u32string to_utf32(std::string_view utf8);

// "48 C3 A9" style dump of code units.
std::string hex_units(std::string_view bytes);
std::string hex_units(std::u16string_view units);

}  // namespace demo
