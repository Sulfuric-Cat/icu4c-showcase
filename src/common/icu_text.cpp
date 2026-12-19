#include "common/icu_text.hpp"

#include <cstdio>

#include <unicode/stringpiece.h>
#include <unicode/utf8.h>

namespace showcase {

icu::UnicodeString from_utf8(std::string_view utf8) {
    return icu::UnicodeString::fromUTF8(
        icu::StringPiece(utf8.data(), static_cast<int32_t>(utf8.size())));
}

std::string to_utf8(const icu::UnicodeString& text) {
    std::string utf8;
    text.toUTF8String(utf8);
    return utf8;
}

std::string to_utf8(const char16_t* text, int32_t length) {
    // The (false, ...) constructor aliases the buffer instead of copying it.
    const icu::UnicodeString alias(false, text, length);
    return to_utf8(alias);
}

std::string to_utf8(UChar32 code_point) {
    char buffer[U8_MAX_LENGTH];
    int32_t length = 0;
    UBool is_error = false;
    U8_APPEND(buffer, length, U8_MAX_LENGTH, code_point, is_error);
    if (is_error) {
        return "\xEF\xBF\xBD";  // U+FFFD
    }
    return std::string(buffer, static_cast<size_t>(length));
}

std::string error_name(UErrorCode status) {
    return u_errorName(status);
}

std::string code_point_label(UChar32 code_point) {
    char buffer[16];
    std::snprintf(buffer, sizeof(buffer), "U+%04X", static_cast<unsigned>(code_point));
    return buffer;
}

}  // namespace showcase
