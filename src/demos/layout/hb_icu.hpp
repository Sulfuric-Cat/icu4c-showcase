// hb-icu: HarfBuzz using ICU for Unicode character data.
//
// Headers:   <hb.h>, <hb-icu.h>, <unicode/uscript.h>
// Libraries: harfbuzz::icu (links harfbuzz::harfbuzz and ICU::uc)
// Shows:     hb_icu_get_unicode_funcs() (HarfBuzz asking ICU for general
//            category, combining class, script, mirroring, composition)
//            versus HarfBuzz's built-in tables: property by property over a
//            code point range, and in actual shaping results;
//            hb_icu_script_to_script() / hb_icu_script_from_script().
// Docs:      https://harfbuzz.github.io/integration-icu.html
//            https://harfbuzz.github.io/harfbuzz-hb-icu.html
//
// Why it exists: HarfBuzz ships its own compact Unicode tables, generated
// from one Unicode version. An application that already links ICU can make
// HarfBuzz use ICU instead, so that both agree on every character (and the
// tables are not duplicated in a size-constrained build).
#pragma once

#include <string>
#include <string_view>
#include <vector>

#include <unicode/umachine.h>

#include "textrender/font.hpp"

namespace demo {

struct UnicodeVersions {
    std::string harfbuzz;           // hb_version_string()
    std::string harfbuzz_unicode;   // version of HarfBuzz's built-in tables (from its sources at build time)
    std::string icu;                // u_getVersion
    std::string icu_unicode;        // u_getUnicodeVersion
};

UnicodeVersions unicode_versions();

struct PropertyDifference {
    UChar32 code_point = 0;
    std::string property;           // "general category", "combining class", "script", "mirroring"
    std::string builtin, icu;
};

// Asks both sets of Unicode functions about every code point in the range.
std::vector<PropertyDifference> compare_unicode_funcs(UChar32 first, UChar32 last, int max_results, int& compared);

struct ShapingComparison {
    int builtin_glyphs = 0, icu_glyphs = 0;
    int differing_runs = 0;
    bool identical = false;
};

// Shapes the text twice: with HarfBuzz's default Unicode functions and with
// hb_icu_get_unicode_funcs().
ShapingComparison compare_shaping(std::string_view utf8, const textrender::FontCollection& fonts,
                                  const std::string& locale);

struct ScriptMapping {
    std::string icu_script;         // "Arabic (Arab)"
    std::string harfbuzz_tag;       // "Arab": hb_script_t is the ISO 15924 tag
    bool round_trips = false;       // hb_icu_script_from_script gives the UScriptCode back
};

// One entry per script that occurs in the text.
std::vector<ScriptMapping> script_mappings(std::string_view utf8);

}  // namespace demo
