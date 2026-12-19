// The older number classes, rule-based formats and plural rules.
//
// Headers:   <unicode/decimfmt.h>, <unicode/numfmt.h>, <unicode/rbnf.h>,
//            <unicode/plurrule.h>, <unicode/scientificnumberformatter.h>,
//            <unicode/measfmt.h>
// Library:   ICU::i18n
// Shows:     DecimalFormat with an explicit pattern ("#,##0.00;(#)"),
//            parsing localized numbers (NumberFormat::parse - the modern
//            NumberFormatter API has no parser), RuleBasedNumberFormat
//            (spell-out, ordinals, durations, with selectable rule sets),
//            ScientificNumberFormatter (1.23 x 10^5 with real superscripts),
//            MeasureFormat for multi-unit quantities ("5 ft 10 in"), and
//            PluralRules (which plural form does this number take?).
// Guide:     https://unicode-org.github.io/icu/userguide/format_parse/numbers/legacy-numfmt.html
//            https://unicode-org.github.io/icu/userguide/format_parse/numbers/rbnf.html
#pragma once

#include <string>
#include <vector>

namespace demo {

std::string format_decimal_pattern(double value, const std::string& pattern, const std::string& locale,
                                   std::string& error);

struct ParsedNumber {
    bool ok = false;
    double value = 0.0;
    int parsed_length = 0;      // UTF-16 units consumed
    std::string error;
};

// "1.234,5" with locale "de" -> 1234.5
ParsedNumber parse_number(const std::string& text, const std::string& locale);

enum class RuleBasedKind { Spellout, Ordinal, Duration };

// Names of the rule sets a formatter offers ("%spellout-numbering",
// "%spellout-cardinal-feminine", "%digits-ordinal", ...).
std::vector<std::string> rule_set_names(RuleBasedKind kind, const std::string& locale);

// rule_set: one of rule_set_names(), or empty for the default.
std::string format_rule_based(double value, RuleBasedKind kind, const std::string& locale,
                              const std::string& rule_set, std::string& error);

// "two hundred" -> 200 (spell-out formats can parse too).
ParsedNumber parse_spellout(const std::string& text, const std::string& locale);

// 123456 -> "1.23456×10⁵"
std::string format_scientific_superscript(double value, const std::string& locale, std::string& error);

// 70 inches -> "5 feet, 10 inches" (wide) / "5′ 10″" (narrow).
std::string format_feet_inches(double total_inches, const std::string& locale, int width, std::string& error);

struct PluralInfo {
    std::string category;                   // "one", "few", "other", ...
    std::vector<std::string> all_categories;    // categories the locale has
    std::string error;
};

// ordinal: 1st/2nd/3rd rules instead of 1 thing / 2 things.
PluralInfo plural_category(double value, const std::string& locale, bool ordinal);

}  // namespace demo
