// Locale identifiers, matching, display names, regions and locale data.
//
// Headers:   <unicode/locid.h>, <unicode/localebuilder.h>,
//            <unicode/localematcher.h>, <unicode/locdspnm.h>,
//            <unicode/region.h>, <unicode/ulocdata.h>, <unicode/ucurr.h>,
//            <unicode/numsys.h>
// Library:   ICU::uc (Locale, LocaleBuilder, LocaleMatcher, LocaleDisplayNames),
//            ICU::i18n (Region, ulocdata, ucurr, NumberingSystem)
// Shows:     parsing BCP 47 tags, subtags and keywords, likely subtags
//            (add / minimize), canonicalization, LocaleBuilder,
//            LocaleMatcher (best supported locale for a user's preferences),
//            LocaleDisplayNames (dialect names, capitalization context),
//            Region (containment), and per-locale data: exemplar characters,
//            quotation marks, measurement system, currency, numbering system.
// Guide:     https://unicode-org.github.io/icu/userguide/locale/
#pragma once

#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace demo {

struct LocaleInfo {
    std::string icu_id;             // "zh_Hant_TW@calendar=roc"
    std::string language_tag;       // "zh-Hant-TW-u-ca-roc"
    std::string language, script, region, variant;
    std::vector<std::pair<std::string, std::string>> unicode_keywords;  // {"ca", "roc"}
    std::string maximized;          // addLikelySubtags: "zh-Hant-TW"
    std::string minimized;          // minimizeSubtags:  "zh-TW"
    std::string canonical;          // canonicalize(): deprecated codes replaced
    std::string iso3_language, iso3_region;
    bool right_to_left = false;
    std::string display_name;       // in the display locale
    std::string error;
};

// tag: BCP 47 ("sr-Latn-RS-u-nu-latn") or ICU id ("sr_Latn_RS").
LocaleInfo describe_locale(std::string_view tag, const std::string& display_locale);

// LocaleBuilder: validates each field as it is set.
std::string build_locale(const std::string& language, const std::string& script, const std::string& region,
                         const std::string& unicode_key, const std::string& unicode_value, std::string& error);

struct MatchResult {
    std::string desired;        // which of the desired locales matched
    std::string supported;      // the chosen supported locale
    int supported_index = -1;
    std::string error;
};

// supported / desired: comma-separated lists like an Accept-Language header.
MatchResult match_locales(const std::string& supported, const std::string& desired, const std::string& default_locale);

struct DisplayNames {
    std::string locale_name, language, script, region;
    std::string error;
};

// dialect_names: "British English" instead of "English (United Kingdom)".
// capitalize: capitalization for the start of a sentence / UI list item.
DisplayNames display_names(const std::string& locale, const std::string& display_locale, bool dialect_names,
                           bool capitalize);

struct RegionInfo {
    std::string code;           // "KR"
    int numeric_code = 0;       // 410
    std::string type;           // "territory", "continent", ...
    std::string containing;     // "030" (Eastern Asia)
    std::vector<std::string> contained;
    std::string error;
};

RegionInfo describe_region(const std::string& code);

struct LocaleData {
    std::string exemplar_characters;    // main letters used to write the language
    std::string quotation_start, quotation_end;
    std::string measurement_system;     // "SI (metric)", "US", "UK"
    std::string paper_size;             // "210 x 297 mm"
    std::string currency_code, currency_name;
    int currency_digits = 0;
    std::string numbering_system;       // "latn", "arab", ...
    std::string numbering_digits;       // "0123456789"
    std::string error;
};

LocaleData locale_data(const std::string& locale);

// Locales ICU has data for (Locale::getAvailableLocales).
std::vector<std::string> available_locales();

}  // namespace demo
