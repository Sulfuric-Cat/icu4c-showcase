#include "demos/datetime/date_format.hpp"

#include <memory>

#include <unicode/datefmt.h>
#include <unicode/dtitvfmt.h>
#include <unicode/dtptngen.h>
#include <unicode/locid.h>
#include <unicode/reldatefmt.h>
#include <unicode/smpdtfmt.h>
#include <unicode/timezone.h>
#include <unicode/unistr.h>
#include <unicode/utmscale.h>

#include "common/icu_text.hpp"

namespace demo {

static icu::Locale locale_of(const std::string& tag) {
    UErrorCode status = U_ZERO_ERROR;
    return icu::Locale::forLanguageTag(tag, status);
}

static icu::DateFormat::EStyle style_of(int style) {
    switch (style) {
        case 0: return icu::DateFormat::kFull;
        case 1: return icu::DateFormat::kLong;
        case 2: return icu::DateFormat::kMedium;
        case 3: return icu::DateFormat::kShort;
        default: return icu::DateFormat::kNone;
    }
}

// Applies the zone and formats; shared by the functions below.
static std::string run(icu::DateFormat& format, double millis, const std::string& zone) {
    format.adoptTimeZone(icu::TimeZone::createTimeZone(showcase::from_utf8(zone)));
    icu::UnicodeString text;
    format.format(millis, text);
    return showcase::to_utf8(text);
}

std::string format_date_style(double millis, const std::string& locale, int date_style, int time_style,
                              const std::string& zone, std::string& error) {
    error.clear();
    // These factory functions have no UErrorCode: they return nullptr on failure.
    const std::unique_ptr<icu::DateFormat> format(
        icu::DateFormat::createDateTimeInstance(style_of(date_style), style_of(time_style), locale_of(locale)));
    if (format == nullptr) {
        error = "DateFormat::createDateTimeInstance failed";
        return {};
    }
    return run(*format, millis, zone);
}

std::string format_date_pattern(double millis, const std::string& pattern, const std::string& locale,
                                const std::string& zone, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    icu::SimpleDateFormat format(showcase::from_utf8(pattern), locale_of(locale), status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return run(format, millis, zone);
}

std::string best_pattern(const std::string& skeleton, const std::string& locale, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::DateTimePatternGenerator> generator(
        icu::DateTimePatternGenerator::createInstance(locale_of(locale), status));
    if (U_FAILURE(status) || generator == nullptr) {
        error = showcase::error_name(status);
        return {};
    }
    // The skeleton says WHICH fields; the generator decides order,
    // separators and (for "j") 12- or 24-hour time for the locale.
    const icu::UnicodeString pattern = generator->getBestPattern(showcase::from_utf8(skeleton), status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(pattern);
}

std::string format_date_skeleton(double millis, const std::string& skeleton, const std::string& locale,
                                 const std::string& zone, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::DateFormat> format(
        icu::DateFormat::createInstanceForSkeleton(showcase::from_utf8(skeleton), locale_of(locale), status));
    if (U_FAILURE(status) || format == nullptr) {
        error = showcase::error_name(status);
        return {};
    }
    return run(*format, millis, zone);
}

ParsedDate parse_date(const std::string& text, const std::string& pattern, const std::string& locale,
                      const std::string& zone) {
    ParsedDate result;
    UErrorCode status = U_ZERO_ERROR;
    icu::SimpleDateFormat format(showcase::from_utf8(pattern), locale_of(locale), status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    format.adoptTimeZone(icu::TimeZone::createTimeZone(showcase::from_utf8(zone)));
    format.setLenient(false);   // reject "Feb 31" instead of rolling over
    result.millis = format.parse(showcase::from_utf8(text), status);
    result.ok = U_SUCCESS(status);
    if (!result.ok) result.error = showcase::error_name(status);
    return result;
}

std::string format_interval(double from_millis, double to_millis, const std::string& skeleton,
                            const std::string& locale, const std::string& zone, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::DateIntervalFormat> format(
        icu::DateIntervalFormat::createInstance(showcase::from_utf8(skeleton), locale_of(locale), status));
    if (U_FAILURE(status) || format == nullptr) {
        error = showcase::error_name(status);
        return {};
    }
    format->adoptTimeZone(icu::TimeZone::createTimeZone(showcase::from_utf8(zone)));
    // Fields that are the same at both ends are written once:
    // "Jan 10 - 20, 2026", not "Jan 10, 2026 - Jan 20, 2026".
    const icu::DateInterval interval(from_millis, to_millis);
    icu::UnicodeString text;
    icu::FieldPosition ignored;
    format->format(&interval, text, ignored, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

std::string format_relative(double offset, const std::string& unit, const std::string& locale, int style,
                            bool numeric, std::string& error) {
    error.clear();
    URelativeDateTimeUnit relative_unit = UDAT_REL_UNIT_DAY;
    if (unit == "second") relative_unit = UDAT_REL_UNIT_SECOND;
    else if (unit == "minute") relative_unit = UDAT_REL_UNIT_MINUTE;
    else if (unit == "hour") relative_unit = UDAT_REL_UNIT_HOUR;
    else if (unit == "week") relative_unit = UDAT_REL_UNIT_WEEK;
    else if (unit == "month") relative_unit = UDAT_REL_UNIT_MONTH;
    else if (unit == "quarter") relative_unit = UDAT_REL_UNIT_QUARTER;
    else if (unit == "year") relative_unit = UDAT_REL_UNIT_YEAR;

    const UDateRelativeDateTimeFormatterStyle format_style =
        style == 0 ? UDAT_STYLE_LONG : style == 1 ? UDAT_STYLE_SHORT : UDAT_STYLE_NARROW;

    UErrorCode status = U_ZERO_ERROR;
    const icu::RelativeDateTimeFormatter format(locale_of(locale), nullptr, format_style,
                                                UDISPCTX_CAPITALIZATION_NONE, status);
    icu::UnicodeString text;
    if (numeric) {
        format.formatNumeric(offset, relative_unit, text, status);  // always "1 day ago"
    } else {
        format.format(offset, relative_unit, text, status);         // "yesterday" where the language has a word
    }
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

std::vector<TimeScale> time_scales() {
    return {
        {"Unix time (seconds since 1970-01-01)", UDTS_UNIX_TIME},
        {"Unix time in microseconds", UDTS_UNIX_MICROSECONDS_TIME},
        {"Java / JavaScript time (ms since 1970-01-01)", UDTS_JAVA_TIME},
        {"ICU4C UDate (ms since 1970-01-01)", UDTS_ICU4C_TIME},
        {"Windows FILETIME (100 ns since 1601-01-01)", UDTS_WINDOWS_FILE_TIME},
        {".NET DateTime ticks (100 ns since 0001-01-01)", UDTS_DOTNET_DATE_TIME},
        {"Excel serial date (days since 1899-12-31)", UDTS_EXCEL_TIME},
        {"Mac time (seconds since 2001-01-01)", UDTS_MAC_TIME},
        {"Classic Mac OS time (seconds since 1904-01-01)", UDTS_MAC_OLD_TIME},
        {"DB2 time (days since 1899-12-31)", UDTS_DB2_TIME},
    };
}

int64_t convert_time_scale(int64_t value, int from_scale, int to_scale, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    // Two steps through the universal scale. Values outside the range a
    // scale can represent give U_ILLEGAL_ARGUMENT_ERROR.
    const int64_t universal = utmscale_fromInt64(value, static_cast<UDateTimeScale>(from_scale), &status);
    const int64_t result = utmscale_toInt64(universal, static_cast<UDateTimeScale>(to_scale), &status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return 0;
    }
    return result;
}

}  // namespace demo
