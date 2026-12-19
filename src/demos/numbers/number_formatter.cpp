#include "demos/numbers/number_formatter.hpp"

#include <unicode/formattedvalue.h>
#include <unicode/locid.h>
#include <unicode/measunit.h>
#include <unicode/numberformatter.h>
#include <unicode/numberrangeformatter.h>
#include <unicode/parseerr.h>
#include <unicode/simplenumberformatter.h>
#include <unicode/unum.h>

#include "common/icu_text.hpp"

namespace demo {

using icu::number::LocalizedNumberFormatter;
using icu::number::Notation;
using icu::number::NumberFormatter;
using icu::number::Precision;

static icu::Locale locale_of(const std::string& tag) {
    UErrorCode status = U_ZERO_ERROR;
    return icu::Locale::forLanguageTag(tag, status);
}

static const char* field_name(int32_t field) {
    switch (field) {
        case UNUM_INTEGER_FIELD: return "integer";
        case UNUM_FRACTION_FIELD: return "fraction";
        case UNUM_DECIMAL_SEPARATOR_FIELD: return "decimal separator";
        case UNUM_GROUPING_SEPARATOR_FIELD: return "grouping separator";
        case UNUM_EXPONENT_SYMBOL_FIELD: return "exponent symbol";
        case UNUM_EXPONENT_SIGN_FIELD: return "exponent sign";
        case UNUM_EXPONENT_FIELD: return "exponent";
        case UNUM_CURRENCY_FIELD: return "currency";
        case UNUM_PERCENT_FIELD: return "percent";
        case UNUM_PERMILL_FIELD: return "permille";
        case UNUM_SIGN_FIELD: return "sign";
        case UNUM_MEASURE_UNIT_FIELD: return "unit";
        case UNUM_COMPACT_FIELD: return "compact";
        case UNUM_APPROXIMATELY_SIGN_FIELD: return "approximately sign";
        default: return "other";
    }
}

FormattedNumberResult format_with_skeleton(double value, const std::string& skeleton, const std::string& locale) {
    FormattedNumberResult result;
    UErrorCode status = U_ZERO_ERROR;
    UParseError parse_error;
    const LocalizedNumberFormatter formatter =
        NumberFormatter::forSkeleton(showcase::from_utf8(skeleton), parse_error, status).locale(locale_of(locale));
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status) + " at offset " + std::to_string(parse_error.offset);
        return result;
    }
    // FormattedNumber is the string plus the knowledge of what each part is.
    const icu::number::FormattedNumber formatted = formatter.formatDouble(value, status);
    const icu::UnicodeString text = formatted.toString(status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    result.text = showcase::to_utf8(text);

    icu::ConstrainedFieldPosition position;
    position.constrainCategory(UFIELD_CATEGORY_NUMBER);
    while (formatted.nextPosition(position, status) && U_SUCCESS(status)) {
        NumberField field;
        field.name = field_name(position.getField());
        field.start = position.getStart();
        field.limit = position.getLimit();
        field.text = showcase::to_utf8(text.tempSubStringBetween(field.start, field.limit));
        result.fields.push_back(field);
    }
    return result;
}

// Helper: run a configured formatter and report errors uniformly.
static std::string run(const LocalizedNumberFormatter& formatter, double value, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const icu::UnicodeString text = formatter.formatDouble(value, status).toString(status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

std::string format_compact(double value, const std::string& locale, bool long_form, std::string& error) {
    return run(NumberFormatter::withLocale(locale_of(locale))
                   .notation(long_form ? Notation::compactLong() : Notation::compactShort()),
               value, error);
}

std::string format_currency(double value, const std::string& iso_code, const std::string& locale,
                            std::string& error) {
    UErrorCode status = U_ZERO_ERROR;
    const icu::CurrencyUnit currency(icu::StringPiece(iso_code), status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    // The number of decimals comes from the currency (JPY 0, USD 2, KWD 3).
    return run(NumberFormatter::withLocale(locale_of(locale)).unit(currency), value, error);
}

std::string format_percent(double fraction, const std::string& locale, int max_fraction_digits, std::string& error) {
    // "percent" alone does not multiply; scale(100) turns 0.256 into 25.6 %.
    return run(NumberFormatter::withLocale(locale_of(locale))
                   .unit(icu::MeasureUnit::getPercent())
                   .scale(icu::number::Scale::powerOfTen(2))
                   .precision(Precision::maxFraction(max_fraction_digits)),
               fraction, error);
}

std::string format_scientific(double value, const std::string& locale, std::string& error) {
    return run(NumberFormatter::withLocale(locale_of(locale)).notation(Notation::scientific()), value, error);
}

std::string format_unit(double value, const std::string& unit, const std::string& locale, int width,
                        std::string& error) {
    UErrorCode status = U_ZERO_ERROR;
    const icu::MeasureUnit measure_unit = icu::MeasureUnit::forIdentifier(unit, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    const UNumberUnitWidth unit_width =
        width == 0 ? UNUM_UNIT_WIDTH_NARROW : width == 1 ? UNUM_UNIT_WIDTH_SHORT : UNUM_UNIT_WIDTH_FULL_NAME;
    return run(NumberFormatter::withLocale(locale_of(locale)).unit(measure_unit).unitWidth(unit_width), value, error);
}

std::string format_with_usage(double value, const std::string& unit, const std::string& usage,
                              const std::string& locale, std::string& error) {
    UErrorCode status = U_ZERO_ERROR;
    const icu::MeasureUnit measure_unit = icu::MeasureUnit::forIdentifier(unit, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    // usage() converts to the unit(s) the locale prefers for that purpose
    // and picks a suitable precision (CLDR unit preferences).
    return run(NumberFormatter::withLocale(locale_of(locale))
                   .unit(measure_unit)
                   .usage(usage)
                   .unitWidth(UNUM_UNIT_WIDTH_SHORT),
               value, error);
}

std::string format_rounded(double value, int fraction_digits, const std::string& mode, const std::string& locale,
                           std::string& error) {
    UNumberFormatRoundingMode rounding = UNUM_ROUND_HALFEVEN;
    if (mode == "ceiling") rounding = UNUM_ROUND_CEILING;
    else if (mode == "floor") rounding = UNUM_ROUND_FLOOR;
    else if (mode == "down") rounding = UNUM_ROUND_DOWN;
    else if (mode == "up") rounding = UNUM_ROUND_UP;
    else if (mode == "half-down") rounding = UNUM_ROUND_HALFDOWN;
    else if (mode == "half-up") rounding = UNUM_ROUND_HALFUP;
    return run(NumberFormatter::withLocale(locale_of(locale))
                   .precision(Precision::fixedFraction(fraction_digits))
                   .roundingMode(rounding),
               value, error);
}

std::string format_range(double first, double second, const std::string& skeleton, const std::string& locale,
                         std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    UParseError parse_error;
    const icu::number::LocalizedNumberRangeFormatter formatter =
        icu::number::NumberRangeFormatter::withLocale(locale_of(locale))
            .numberFormatterBoth(NumberFormatter::forSkeleton(showcase::from_utf8(skeleton), parse_error, status))
            // Equal after rounding: show "~5" instead of "5-5".
            .identityFallback(UNUM_IDENTITY_FALLBACK_APPROXIMATELY);
    const icu::UnicodeString text =
        formatter.formatFormattableRange(icu::Formattable(first), icu::Formattable(second), status).toString(status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

std::string format_simple(int64_t value, const std::string& locale, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const icu::number::SimpleNumberFormatter formatter =
        icu::number::SimpleNumberFormatter::forLocale(locale_of(locale), status);
    const icu::UnicodeString text = formatter.formatInt64(value, status).toString(status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

}  // namespace demo
