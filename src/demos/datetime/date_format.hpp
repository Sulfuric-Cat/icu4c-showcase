// Formatting and parsing dates, intervals and relative times; time scales.
//
// Headers:   <unicode/datefmt.h>, <unicode/smpdtfmt.h>, <unicode/dtptngen.h>,
//            <unicode/dtitvfmt.h>, <unicode/reldatefmt.h>, <unicode/utmscale.h>
// Library:   ICU::i18n
// Shows:     DateFormat styles (full / long / medium / short), explicit
//            SimpleDateFormat patterns, skeletons ("yMMMEd", "jm") turned
//            into the locale's own pattern by DateTimePatternGenerator,
//            parsing, DateIntervalFormat ("Jan 10 - 20, 2026"),
//            RelativeDateTimeFormatter ("in 3 days", "yesterday") and the
//            Universal Time Scale conversions between Unix, Windows FILETIME,
//            .NET ticks, Excel serial dates and others.
// Guide:     https://unicode-org.github.io/icu/userguide/format_parse/datetime/
//            https://unicode-org.github.io/icu/userguide/datetime/universaltimescale.html
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace demo {

// style: 0 full, 1 long, 2 medium, 3 short, -1 none.
std::string format_date_style(double millis, const std::string& locale, int date_style, int time_style,
                              const std::string& zone, std::string& error);

// pattern: "yyyy-MM-dd'T'HH:mm:ssXXX", "EEEE, d MMMM y G" ...
std::string format_date_pattern(double millis, const std::string& pattern, const std::string& locale,
                                const std::string& zone, std::string& error);

// skeleton: the fields wanted, in any order ("yMMMd", "MMMMEEEEd", "jms").
// Returns the best pattern for the locale and the formatted date.
std::string best_pattern(const std::string& skeleton, const std::string& locale, std::string& error);
std::string format_date_skeleton(double millis, const std::string& skeleton, const std::string& locale,
                                 const std::string& zone, std::string& error);

struct ParsedDate {
    bool ok = false;
    double millis = 0.0;
    std::string error;
};

ParsedDate parse_date(const std::string& text, const std::string& pattern, const std::string& locale,
                      const std::string& zone);

std::string format_interval(double from_millis, double to_millis, const std::string& skeleton,
                            const std::string& locale, const std::string& zone, std::string& error);

// unit: "second", "minute", "hour", "day", "week", "month", "quarter", "year".
// style: 0 long, 1 short, 2 narrow. numeric=false allows "yesterday", "next week".
std::string format_relative(double offset, const std::string& unit, const std::string& locale, int style,
                            bool numeric, std::string& error);

// --- Universal Time Scale ------------------------------------------------------

struct TimeScale {
    std::string name;           // "Unix time (seconds since 1970)"
    int id = 0;                 // UDateTimeScale
};

std::vector<TimeScale> time_scales();

// Converts a value from one scale to another through ICU's universal scale
// (100 ns ticks since 0001-01-01).
int64_t convert_time_scale(int64_t value, int from_scale, int to_scale, std::string& error);

}  // namespace demo
