// Calendar systems and time zones.
//
// Headers:   <unicode/calendar.h>, <unicode/timezone.h>, <unicode/basictz.h>,
//            <unicode/tztrans.h>, <unicode/tznames.h>, <unicode/tzfmt.h>,
//            <unicode/vtzone.h>
// Library:   ICU::i18n
// Shows:     the same instant in different calendar systems (Gregorian,
//            Japanese eras, Buddhist, Chinese with leap months, Hebrew,
//            Islamic variants, Persian, Indian, Coptic, Ethiopic, ROC ...),
//            calendar field arithmetic, week data, and for time zones:
//            canonical ids, offsets and DST at an instant, display names,
//            Windows zone id mapping, upcoming transitions (BasicTimeZone),
//            ISO 8601 / localized GMT formats (TimeZoneFormat) and the
//            iCalendar VTIMEZONE export (VTimeZone).
// Guide:     https://unicode-org.github.io/icu/userguide/datetime/calendar/
//            https://unicode-org.github.io/icu/userguide/datetime/timezone/
//
// UDate is milliseconds since 1970-01-01T00:00Z as a double.
#pragma once

#include <string>
#include <vector>

namespace demo {

// Calendar keyword values ICU supports: "gregorian", "japanese", ...
std::vector<std::string> calendar_types();

struct CalendarDate {
    std::string type;           // Calendar::getType()
    std::string formatted;      // full date in that calendar and the display locale
    int era = 0;
    int year = 0;               // year within the era
    int extended_year = 0;      // continuous year numbering
    int month = 0;              // 1-based ordinal month
    bool leap_month = false;    // Chinese / Dangi leap month
    int day = 0;
    int days_in_month = 0;
    std::string error;
};

// millis: UDate. zone: an Olson id such as "Asia/Seoul".
CalendarDate date_in_calendar(double millis, const std::string& calendar_type, const std::string& display_locale,
                              const std::string& zone);

// Adds `months` months in that calendar and returns the new UDate (shows
// that "one month" depends on the calendar).
double add_months(double millis, const std::string& calendar_type, int months, const std::string& zone);

struct WeekInfo {
    std::string first_day;      // "Monday"
    int minimal_days_in_first_week = 0;
    std::string weekend;        // "Saturday, Sunday"
};

WeekInfo week_info(const std::string& locale);

// Current time as UDate, and a UDate from civil fields in a zone.
double now_millis();
double make_date(int year, int month, int day, int hour, int minute, const std::string& zone);

// --- time zones -------------------------------------------------------------------

struct ZoneInfo {
    std::string canonical_id;
    bool is_known = false;
    std::string region;                 // "KR"
    std::string windows_id;             // "Korea Standard Time"
    double raw_offset_hours = 0.0;      // standard time offset
    double dst_offset_hours = 0.0;      // extra offset at this instant
    bool uses_daylight_time = false;
    std::string long_name, short_name, generic_name, exemplar_city;
    std::string iso8601, localized_gmt;
    std::string error;
};

ZoneInfo describe_zone(const std::string& id, double millis, const std::string& display_locale);

struct ZoneTransition {
    double millis = 0.0;
    std::string when;                   // formatted in UTC
    double offset_before_hours = 0.0;
    double offset_after_hours = 0.0;
};

std::vector<ZoneTransition> next_transitions(const std::string& id, double from_millis, int count);

// Olson ids for a region code ("US"), canonical ids only.
std::vector<std::string> zones_in_region(const std::string& region);

// The zone's rules as an RFC 5545 VTIMEZONE component.
std::string vtimezone(const std::string& id, std::string& error);

// "Korea Standard Time" + region -> "Asia/Seoul".
std::string zone_for_windows_id(const std::string& windows_id, const std::string& region);

}  // namespace demo
