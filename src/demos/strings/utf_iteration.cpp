#include "demos/strings/utf_iteration.hpp"

#include <cstdio>

#include <unicode/unistr.h>
#include <unicode/utext.h>
#include <unicode/utf16.h>
#include <unicode/utf8.h>
#include <unicode/utfiterator.h>

#include "common/icu_text.hpp"

namespace demo {

std::vector<CodePointEntry> iterate_utf8_macros(std::string_view bytes) {
    std::vector<CodePointEntry> entries;
    const uint8_t* s = reinterpret_cast<const uint8_t*>(bytes.data());
    const int32_t length = static_cast<int32_t>(bytes.size());
    for (int32_t i = 0; i < length;) {
        CodePointEntry entry;
        entry.offset = i;
        UChar32 c;
        U8_NEXT(s, i, length, c);       // advances i; c < 0 for an ill-formed sequence
        entry.length = i - entry.offset;
        entry.well_formed = c >= 0;
        entry.code_point = c >= 0 ? c : 0xFFFD;
        entries.push_back(entry);
    }
    return entries;
}

std::vector<CodePointEntry> iterate_utf16_macros(std::u16string_view units) {
    std::vector<CodePointEntry> entries;
    const char16_t* s = units.data();
    const int32_t length = static_cast<int32_t>(units.size());
    for (int32_t i = 0; i < length;) {
        CodePointEntry entry;
        entry.offset = i;
        UChar32 c;
        U16_NEXT(s, i, length, c);      // an unpaired surrogate is returned as itself
        entry.length = i - entry.offset;
        entry.well_formed = !U_IS_SURROGATE(c);
        entry.code_point = entry.well_formed ? c : 0xFFFD;
        entries.push_back(entry);
    }
    return entries;
}

// The header-only iterators work on any string view type and need no ICU
// library. Each element is a "CodeUnits" object: the code point plus the
// code units it was decoded from.
template <typename StringView>
static std::vector<CodePointEntry> iterate_cpp(StringView text) {
    using icu::header::utfStringCodePoints;
    std::vector<CodePointEntry> entries;
    int32_t offset = 0;
    for (auto units : utfStringCodePoints<UChar32, UTF_BEHAVIOR_FFFD>(text)) {
        CodePointEntry entry;
        entry.code_point = units.codePoint();
        entry.offset = offset;
        entry.length = static_cast<int32_t>(units.stringView().size());
        entry.well_formed = units.wellFormed();
        offset += entry.length;
        entries.push_back(entry);
    }
    return entries;
}

std::vector<CodePointEntry> iterate_utf8_cpp(std::string_view bytes) {
    return iterate_cpp(bytes);
}

std::vector<CodePointEntry> iterate_utf16_cpp(std::u16string_view units) {
    return iterate_cpp(units);
}

std::vector<CodePointEntry> iterate_utext(std::string_view bytes) {
    std::vector<CodePointEntry> entries;
    UErrorCode status = U_ZERO_ERROR;
    // UText is ICU's abstraction over text storage. This one reads UTF-8
    // directly; no conversion to UTF-16 takes place.
    UText* text = utext_openUTF8(nullptr, bytes.data(), static_cast<int64_t>(bytes.size()), &status);
    if (U_FAILURE(status)) {
        return entries;
    }
    for (;;) {
        CodePointEntry entry;
        entry.offset = static_cast<int32_t>(UTEXT_GETNATIVEINDEX(text));
        const UChar32 c = UTEXT_NEXT32(text);
        if (c == U_SENTINEL) {
            break;
        }
        entry.length = static_cast<int32_t>(UTEXT_GETNATIVEINDEX(text)) - entry.offset;
        entry.code_point = c;       // ill-formed bytes are delivered as U+FFFD
        entry.well_formed = !(c == 0xFFFD && entry.length < 3);
        entries.push_back(entry);
    }
    utext_close(text);
    return entries;
}

std::vector<UChar32> iterate_utext_backwards(std::string_view bytes) {
    std::vector<UChar32> code_points;
    UErrorCode status = U_ZERO_ERROR;
    UText* text = utext_openUTF8(nullptr, bytes.data(), static_cast<int64_t>(bytes.size()), &status);
    if (U_FAILURE(status)) {
        return code_points;
    }
    UTEXT_SETNATIVEINDEX(text, utext_nativeLength(text));
    for (UChar32 c = UTEXT_PREVIOUS32(text); c != U_SENTINEL; c = UTEXT_PREVIOUS32(text)) {
        code_points.push_back(c);
    }
    utext_close(text);
    return code_points;
}

std::u16string to_utf16(std::string_view utf8) {
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    return std::u16string(text.getBuffer(), static_cast<size_t>(text.length()));
}

std::u32string to_utf32(std::string_view utf8) {
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    std::u32string utf32(static_cast<size_t>(text.countChar32()), U'\0');
    UErrorCode status = U_ZERO_ERROR;
    text.toUTF32(reinterpret_cast<UChar32*>(utf32.data()), static_cast<int32_t>(utf32.size()), status);
    if (U_FAILURE(status)) {
        utf32.clear();
    }
    return utf32;
}

std::string hex_units(std::string_view bytes) {
    std::string out;
    char buffer[8];
    for (const char byte : bytes) {
        std::snprintf(buffer, sizeof(buffer), "%02X ", static_cast<unsigned>(static_cast<unsigned char>(byte)));
        out += buffer;
    }
    if (!out.empty()) out.pop_back();
    return out;
}

std::string hex_units(std::u16string_view units) {
    std::string out;
    char buffer[8];
    for (const char16_t unit : units) {
        std::snprintf(buffer, sizeof(buffer), "%04X ", static_cast<unsigned>(unit));
        out += buffer;
    }
    if (!out.empty()) out.pop_back();
    return out;
}

}  // namespace demo
