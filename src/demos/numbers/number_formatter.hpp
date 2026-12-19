// Number formatting with the modern NumberFormatter API.
//
// Headers:   <unicode/numberformatter.h>, <unicode/numberrangeformatter.h>,
//            <unicode/simplenumberformatter.h>, <unicode/formattedvalue.h>,
//            <unicode/measunit.h>
// Library:   ICU::i18n
// Shows:     number skeletons ("compact-short", "currency/EUR", "percent",
//            "measure-unit/length-kilometer unit-width-full-name",
//            "scientific", ".00", "rounding-mode-half-even" ...), the fluent
//            C++ API for the same settings, usage-based unit conversion
//            (give metres + usage "road", get the unit a locale expects),
//            NumberRangeFormatter, FormattedNumber field positions
//            (ConstrainedFieldPosition) and SimpleNumberFormatter.
// Guide:     https://unicode-org.github.io/icu/userguide/format_parse/numbers/
//            https://unicode-org.github.io/icu/userguide/format_parse/numbers/skeletons.html
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace demo {

struct NumberField {
    std::string name;       // "integer", "fraction", "group", "currency", ...
    int32_t start = 0;      // UTF-16 index into the formatted string
    int32_t limit = 0;
    std::string text;
};

struct FormattedNumberResult {
    std::string text;
    std::vector<NumberField> fields;
    std::string error;
};

// Format with a number skeleton string.
FormattedNumberResult format_with_skeleton(double value, const std::string& skeleton, const std::string& locale);

// The fluent API equivalents of common skeletons.
std::string format_compact(double value, const std::string& locale, bool long_form, std::string& error);
std::string format_currency(double value, const std::string& iso_code, const std::string& locale, std::string& error);
std::string format_percent(double fraction, const std::string& locale, int max_fraction_digits, std::string& error);
std::string format_scientific(double value, const std::string& locale, std::string& error);

// unit: a CLDR unit identifier, e.g. "kilometer-per-hour", "celsius", "megabyte".
// width: 0 narrow, 1 short, 2 full name.
std::string format_unit(double value, const std::string& unit, const std::string& locale, int width,
                        std::string& error);

// Usage-based conversion: format `value` of `unit` the way `locale` writes
// quantities of that usage ("road", "person-height", "weather", "food").
// 1500 meter + "road": "1.5 km" (de), "0.9 mi" (en-US).
std::string format_with_usage(double value, const std::string& unit, const std::string& usage,
                              const std::string& locale, std::string& error);

// mode: one of "ceiling", "floor", "down", "up", "half-even", "half-down", "half-up".
std::string format_rounded(double value, int fraction_digits, const std::string& mode, const std::string& locale,
                           std::string& error);

// "3-5 km", "~5 km": NumberRangeFormatter.
std::string format_range(double first, double second, const std::string& skeleton, const std::string& locale,
                         std::string& error);

// SimpleNumberFormatter: locale-aware grouping and digits, nothing else;
// much cheaper to create than a full formatter.
std::string format_simple(int64_t value, const std::string& locale, std::string& error);

}  // namespace demo
