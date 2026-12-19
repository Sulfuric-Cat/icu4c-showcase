#include "demos/strings/unicode_string.hpp"

#include <cstdio>
#include <vector>

#include <unicode/unistr.h>
#include <unicode/ustring.h>
#include <unicode/utf16.h>

#include "common/icu_text.hpp"

namespace demo {

StringInfo describe_string(std::string_view utf8) {
    StringInfo info;
    icu::UnicodeString text = showcase::from_utf8(utf8);
    info.utf8_bytes = static_cast<int32_t>(utf8.size());
    info.utf16_units = text.length();
    info.code_points = text.countChar32();
    info.has_supplementary = info.code_points != info.utf16_units;
    text.reverse();
    info.reversed = showcase::to_utf8(text);
    return info;
}

std::string substring_by_code_points(std::string_view utf8, int32_t first, int32_t count) {
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    if (first < 0) first = 0;
    if (count < 0) count = 0;
    // moveIndex32 converts a code point delta into a UTF-16 index and never
    // lands in the middle of a surrogate pair.
    const int32_t start = text.moveIndex32(0, first);
    const int32_t limit = text.moveIndex32(start, count);
    return showcase::to_utf8(text.tempSubStringBetween(start, limit));
}

std::string find_and_replace(std::string_view text, std::string_view what, std::string_view with) {
    icu::UnicodeString result = showcase::from_utf8(text);
    if (!what.empty()) {
        result.findAndReplace(showcase::from_utf8(what), showcase::from_utf8(with));
    }
    return showcase::to_utf8(result);
}

std::string unescape(std::string_view escaped) {
    // Invariant-character conversion is enough: escapes are ASCII.
    const icu::UnicodeString source = showcase::from_utf8(escaped);
    return showcase::to_utf8(source.unescape());
}

std::string escape_non_ascii(std::string_view utf8) {
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    std::string out;
    for (int32_t i = 0; i < text.length();) {
        const UChar32 c = text.char32At(i);
        i += U16_LENGTH(c);
        char buffer[16];
        if (c >= 0x20 && c < 0x7F && c != '\\') {
            out.push_back(static_cast<char>(c));
        } else if (c <= 0xFFFF) {
            std::snprintf(buffer, sizeof(buffer), "\\u%04X", static_cast<unsigned>(c));
            out += buffer;
        } else {
            std::snprintf(buffer, sizeof(buffer), "\\U%08X", static_cast<unsigned>(c));
            out += buffer;
        }
    }
    return out;
}

int compare_code_unit_order(std::string_view a, std::string_view b) {
    return showcase::from_utf8(a).compare(showcase::from_utf8(b));
}

int compare_code_point_order(std::string_view a, std::string_view b) {
    return showcase::from_utf8(a).compareCodePointOrder(showcase::from_utf8(b));
}

std::string c_api_round_trip(std::string_view utf8, std::string& out) {
    out.clear();
    UErrorCode status = U_ZERO_ERROR;

    // Preflight: ask for the required length with a null buffer. ICU then
    // reports U_BUFFER_OVERFLOW_ERROR, which is expected and must be reset.
    int32_t utf16_length = 0;
    u_strFromUTF8(nullptr, 0, &utf16_length, utf8.data(), static_cast<int32_t>(utf8.size()), &status);
    if (status != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(status)) {
        return showcase::error_name(status);
    }
    status = U_ZERO_ERROR;
    std::vector<UChar> utf16(static_cast<size_t>(utf16_length) + 1);
    u_strFromUTF8(utf16.data(), static_cast<int32_t>(utf16.size()), &utf16_length, utf8.data(),
                  static_cast<int32_t>(utf8.size()), &status);
    if (U_FAILURE(status)) {
        return showcase::error_name(status);
    }

    int32_t utf8_length = 0;
    u_strToUTF8(nullptr, 0, &utf8_length, utf16.data(), utf16_length, &status);
    if (status != U_BUFFER_OVERFLOW_ERROR && U_FAILURE(status)) {
        return showcase::error_name(status);
    }
    status = U_ZERO_ERROR;
    out.resize(static_cast<size_t>(utf8_length));
    u_strToUTF8(out.data(), utf8_length, &utf8_length, utf16.data(), utf16_length, &status);
    // Exactly-fitting output is not NUL-terminated: a warning, not an error.
    return showcase::error_name(status);
}

}  // namespace demo
