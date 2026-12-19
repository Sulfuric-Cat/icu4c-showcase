#include "demos/layout/hb_icu.hpp"

#include <algorithm>

#include <hb-icu.h>
#include <hb.h>

#include <unicode/uchar.h>
#include <unicode/unistr.h>
#include <unicode/uscript.h>
#include <unicode/utf16.h>
#include <unicode/uversion.h>

#include "common/icu_text.hpp"
#include "textrender/text_layout.hpp"

#ifndef ICU_SHOWCASE_HARFBUZZ_UNICODE_VERSION
#define ICU_SHOWCASE_HARFBUZZ_UNICODE_VERSION "unknown"
#endif

namespace demo {

UnicodeVersions unicode_versions() {
    UnicodeVersions versions;
    versions.harfbuzz = hb_version_string();
    // HarfBuzz has no API for the Unicode version of its tables. The build
    // reads it from the header comment of src/hb-ucd-table.hh (see
    // cmake/FreeTypeHarfBuzz.cmake) and passes it in as a definition.
    versions.harfbuzz_unicode = ICU_SHOWCASE_HARFBUZZ_UNICODE_VERSION;
    UVersionInfo info;
    char buffer[U_MAX_VERSION_STRING_LENGTH];
    u_getVersion(info);
    u_versionToString(info, buffer);
    versions.icu = buffer;
    u_getUnicodeVersion(info);
    u_versionToString(info, buffer);
    versions.icu_unicode = buffer;
    return versions;
}

// hb_script_t values are ISO 15924 tags packed into 32 bits.
static std::string tag_text(hb_tag_t tag) {
    char buffer[5] = {};
    hb_tag_to_string(tag, buffer);
    return buffer;
}

std::vector<PropertyDifference> compare_unicode_funcs(UChar32 first, UChar32 last, int max_results, int& compared) {
    std::vector<PropertyDifference> differences;
    // The default functions are HarfBuzz's built-in tables ("hb-ucd"); the
    // ICU ones call u_charType, u_getCombiningClass, uscript_getScript ...
    hb_unicode_funcs_t* builtin = hb_unicode_funcs_get_default();
    hb_unicode_funcs_t* icu = hb_icu_get_unicode_funcs();
    compared = 0;
    auto add = [&](UChar32 c, const char* property, std::string a, std::string b) {
        if (a != b && static_cast<int>(differences.size()) < max_results) {
            differences.push_back({c, property, std::move(a), std::move(b)});
        }
    };
    for (UChar32 c = first; c <= last && c <= 0x10FFFF; ++c) {
        ++compared;
        const hb_codepoint_t cp = static_cast<hb_codepoint_t>(c);
        add(c, "general category", std::to_string(hb_unicode_general_category(builtin, cp)),
            std::to_string(hb_unicode_general_category(icu, cp)));
        add(c, "combining class", std::to_string(hb_unicode_combining_class(builtin, cp)),
            std::to_string(hb_unicode_combining_class(icu, cp)));
        add(c, "script", tag_text(hb_unicode_script(builtin, cp)), tag_text(hb_unicode_script(icu, cp)));
        add(c, "mirroring", showcase::code_point_label(static_cast<UChar32>(hb_unicode_mirroring(builtin, cp))),
            showcase::code_point_label(static_cast<UChar32>(hb_unicode_mirroring(icu, cp))));
    }
    return differences;
}

ShapingComparison compare_shaping(std::string_view utf8, const textrender::FontCollection& fonts,
                                  const std::string& locale) {
    ShapingComparison result;
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    int paragraph_level = 0;
    std::string error;
    for (const textrender::TextRun& run : textrender::itemize(text, fonts, -1, paragraph_level, error)) {
        const textrender::ShapedRun builtin = textrender::shape(text, run, fonts, locale, false);
        const textrender::ShapedRun icu = textrender::shape(text, run, fonts, locale, true);
        result.builtin_glyphs += static_cast<int>(builtin.glyphs.size());
        result.icu_glyphs += static_cast<int>(icu.glyphs.size());
        bool same = builtin.glyphs.size() == icu.glyphs.size();
        for (size_t i = 0; same && i < builtin.glyphs.size(); ++i) {
            same = builtin.glyphs[i].id == icu.glyphs[i].id && builtin.glyphs[i].cluster == icu.glyphs[i].cluster &&
                   builtin.glyphs[i].advance == icu.glyphs[i].advance;
        }
        if (!same) ++result.differing_runs;
    }
    result.identical = result.differing_runs == 0;
    return result;
}

std::vector<ScriptMapping> script_mappings(std::string_view utf8) {
    std::vector<ScriptMapping> mappings;
    std::vector<UScriptCode> seen;
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    UErrorCode status = U_ZERO_ERROR;
    for (int32_t i = 0; i < text.length();) {
        const UChar32 c = text.char32At(i);
        i += U16_LENGTH(c);
        const UScriptCode script = uscript_getScript(c, &status);
        if (std::find(seen.begin(), seen.end(), script) != seen.end()) continue;
        seen.push_back(script);
        const hb_script_t hb_script = hb_icu_script_to_script(script);
        ScriptMapping mapping;
        mapping.icu_script = std::string(uscript_getName(script)) + " (" + uscript_getShortName(script) + ")";
        mapping.harfbuzz_tag = tag_text(static_cast<hb_tag_t>(hb_script));
        mapping.round_trips = hb_icu_script_from_script(hb_script) == script;
        mappings.push_back(mapping);
    }
    return mappings;
}

}  // namespace demo
