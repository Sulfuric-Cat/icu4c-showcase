#include "demos/strings/char_properties.hpp"

#include <cstdio>

#include <unicode/uchar.h>
#include <unicode/uniset.h>
#include <unicode/unistr.h>
#include <unicode/uscript.h>
#include <unicode/utf16.h>

#include "common/icu_text.hpp"

namespace demo {

// Long name of an enumerated property value, e.g. (UCHAR_SCRIPT, 25) -> "Latin".
static std::string value_name(UProperty property, int32_t value) {
    const char* name = u_getPropertyValueName(property, value, U_LONG_PROPERTY_NAME);
    return name != nullptr ? name : "";
}

static std::string enum_property(UChar32 c, UProperty property) {
    return value_name(property, u_getIntPropertyValue(c, property));
}

CharInfo describe_code_point(UChar32 c) {
    CharInfo info;
    info.code_point = c;
    UErrorCode status = U_ZERO_ERROR;

    // u_charName returns the length it needs; 128 is enough for every name.
    char name[128];
    const int32_t name_length = u_charName(c, U_UNICODE_CHAR_NAME, name, sizeof(name), &status);
    if (U_SUCCESS(status) && name_length > 0) {
        info.name.assign(name, static_cast<size_t>(name_length));
    }

    info.general_category = enum_property(c, UCHAR_GENERAL_CATEGORY);
    info.script = enum_property(c, UCHAR_SCRIPT);
    info.block = enum_property(c, UCHAR_BLOCK);
    info.east_asian_width = enum_property(c, UCHAR_EAST_ASIAN_WIDTH);
    info.bidi_class = enum_property(c, UCHAR_BIDI_CLASS);
    info.line_break = enum_property(c, UCHAR_LINE_BREAK);
    info.combining_class = u_getCombiningClass(c);

    // Script extensions: scripts a character is used with beyond its own
    // Script value (for example U+0640 ARABIC TATWEEL).
    status = U_ZERO_ERROR;
    UScriptCode scripts[32];
    const int32_t script_count = uscript_getScriptExtensions(c, scripts, 32, &status);
    if (U_SUCCESS(status) && script_count > 1) {
        for (int32_t i = 0; i < script_count; ++i) {
            if (i > 0) info.script_extensions += ' ';
            info.script_extensions += uscript_getShortName(scripts[i]);
        }
    }

    UVersionInfo age;
    u_charAge(c, age);
    char age_text[U_MAX_VERSION_STRING_LENGTH];
    u_versionToString(age, age_text);
    info.age = age_text;

    const double numeric = u_getNumericValue(c);
    if (numeric != U_NO_NUMERIC_VALUE) {
        char buffer[32];
        std::snprintf(buffer, sizeof(buffer), "%g", numeric);
        info.numeric_value = buffer;
    }

    info.is_alphabetic = u_hasBinaryProperty(c, UCHAR_ALPHABETIC);
    info.is_white_space = u_hasBinaryProperty(c, UCHAR_WHITE_SPACE);
    info.is_emoji = u_hasBinaryProperty(c, UCHAR_EMOJI);
    info.is_emoji_presentation = u_hasBinaryProperty(c, UCHAR_EMOJI_PRESENTATION);
    info.is_extended_pictographic = u_hasBinaryProperty(c, UCHAR_EXTENDED_PICTOGRAPHIC);
    info.is_default_ignorable = u_hasBinaryProperty(c, UCHAR_DEFAULT_IGNORABLE_CODE_POINT);
    return info;
}

std::vector<CharInfo> describe_text(std::string_view utf8) {
    std::vector<CharInfo> result;
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    for (int32_t i = 0; i < text.length();) {
        const UChar32 c = text.char32At(i);
        i += U16_LENGTH(c);
        result.push_back(describe_code_point(c));
    }
    return result;
}

UChar32 code_point_from_name(std::string_view name) {
    UErrorCode status = U_ZERO_ERROR;
    const std::string terminated(name);
    const UChar32 c = u_charFromName(U_UNICODE_CHAR_NAME, terminated.c_str(), &status);
    return U_SUCCESS(status) ? c : -1;
}

bool is_rgi_emoji(std::string_view utf8) {
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    return u_stringHasBinaryProperty(text.getBuffer(), text.length(), UCHAR_RGI_EMOJI);
}

SetResult parse_unicode_set(std::string_view pattern, int32_t max_items) {
    SetResult result;
    UErrorCode status = U_ZERO_ERROR;
    const icu::UnicodeSet set(showcase::from_utf8(pattern), status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    result.ok = true;
    result.size = set.size();

    icu::UnicodeString canonical;
    set.toPattern(canonical, /*escapeUnprintable=*/true);
    result.canonical_pattern = showcase::to_utf8(canonical);

    // A set is a sorted list of code point ranges plus (rarely) strings.
    for (int32_t r = 0; r < set.getRangeCount() && static_cast<int32_t>(result.code_points.size()) < max_items; ++r) {
        for (UChar32 c = set.getRangeStart(r);
             c <= set.getRangeEnd(r) && static_cast<int32_t>(result.code_points.size()) < max_items; ++c) {
            result.code_points.push_back(c);
        }
    }
    if (set.hasStrings()) {
        for (const icu::UnicodeString& s : set.strings()) {
            result.strings.push_back(showcase::to_utf8(s));
        }
    }
    return result;
}

std::vector<std::pair<std::string, bool>> span_text(std::string_view utf8, std::string_view pattern,
                                                    std::string& error) {
    std::vector<std::pair<std::string, bool>> runs;
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    icu::UnicodeSet set(showcase::from_utf8(pattern), status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return runs;
    }
    set.freeze();   // frozen sets are immutable, thread-safe and faster to span
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    int32_t start = 0;
    bool inside = false;    // first look for the stretch that is NOT in the set
    while (start < text.length()) {
        const int32_t limit =
            set.span(text, start, inside ? USET_SPAN_CONTAINED : USET_SPAN_NOT_CONTAINED);
        if (limit > start) {
            runs.emplace_back(showcase::to_utf8(text.tempSubStringBetween(start, limit)), inside);
        }
        start = limit;
        inside = !inside;
    }
    return runs;
}

}  // namespace demo
