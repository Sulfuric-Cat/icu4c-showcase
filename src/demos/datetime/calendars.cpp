#include "demos/datetime/calendars.hpp"

#include <memory>

#include <unicode/basictz.h>
#include <unicode/calendar.h>
#include <unicode/datefmt.h>
#include <unicode/dtfmtsym.h>
#include <unicode/locid.h>
#include <unicode/smpdtfmt.h>
#include <unicode/strenum.h>
#include <unicode/timezone.h>
#include <unicode/tzfmt.h>
#include <unicode/tznames.h>
#include <unicode/tztrans.h>
#include <unicode/unistr.h>
#include <unicode/vtzone.h>

#include "common/icu_text.hpp"

namespace demo {

static const double kMillisPerHour = 3600000.0;

// A locale that selects a calendar: "en@calendar=japanese".
static icu::Locale calendar_locale(const std::string& base, const std::string& calendar_type) {
    icu::Locale locale(base.c_str());
    UErrorCode status = U_ZERO_ERROR;
    locale.setKeywordValue("calendar", calendar_type.c_str(), status);
    return locale;
}

std::vector<std::string> calendar_types() {
    std::vector<std::string> types;
    UErrorCode status = U_ZERO_ERROR;
    // commonlyUsed=false: all calendars ICU implements, not just the ones
    // preferred in that locale.
    const std::unique_ptr<icu::StringEnumeration> values(
        icu::Calendar::getKeywordValuesForLocale("calendar", icu::Locale::getRoot(), false, status));
    if (U_SUCCESS(status) && values != nullptr) {
        for (const char* value = values->next(nullptr, status); value != nullptr && U_SUCCESS(status);
             value = values->next(nullptr, status)) {
            types.emplace_back(value);
        }
    }
    return types;
}

CalendarDate date_in_calendar(double millis, const std::string& calendar_type, const std::string& display_locale,
                              const std::string& zone) {
    CalendarDate date;
    UErrorCode status = U_ZERO_ERROR;
    const icu::Locale locale = calendar_locale(display_locale, calendar_type);
    // createInstance adopts the TimeZone.
    const std::unique_ptr<icu::Calendar> calendar(
        icu::Calendar::createInstance(icu::TimeZone::createTimeZone(showcase::from_utf8(zone)), locale, status));
    if (U_FAILURE(status) || calendar == nullptr) {
        date.error = showcase::error_name(status);
        return date;
    }
    calendar->setTime(millis, status);
    date.type = calendar->getType();
    date.era = calendar->get(UCAL_ERA, status);
    date.year = calendar->get(UCAL_YEAR, status);
    date.extended_year = calendar->get(UCAL_EXTENDED_YEAR, status);
    // UCAL_MONTH is 0-based; in lunisolar calendars a leap month repeats the
    // number of the month before it and sets UCAL_IS_LEAP_MONTH.
    date.month = calendar->get(UCAL_MONTH, status) + 1;
    date.leap_month = calendar->get(UCAL_IS_LEAP_MONTH, status) != 0;
    date.day = calendar->get(UCAL_DATE, status);
    date.days_in_month = calendar->getActualMaximum(UCAL_DATE, status);

    // A DateFormat created for the same locale uses the same calendar type.
    const std::unique_ptr<icu::DateFormat> format(
        icu::DateFormat::createDateInstance(icu::DateFormat::kFull, locale));
    if (format != nullptr) {
        format->setTimeZone(calendar->getTimeZone());
        icu::UnicodeString text;
        format->format(millis, text);
        date.formatted = showcase::to_utf8(text);
    }
    if (U_FAILURE(status)) {
        date.error = showcase::error_name(status);
    }
    return date;
}

double add_months(double millis, const std::string& calendar_type, int months, const std::string& zone) {
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::Calendar> calendar(icu::Calendar::createInstance(
        icu::TimeZone::createTimeZone(showcase::from_utf8(zone)), calendar_locale("en", calendar_type), status));
    if (U_FAILURE(status) || calendar == nullptr) {
        return millis;
    }
    calendar->setTime(millis, status);
    calendar->add(UCAL_MONTH, months, status);
    const double result = calendar->getTime(status);
    return U_SUCCESS(status) ? result : millis;
}

WeekInfo week_info(const std::string& locale) {
    WeekInfo info;
    UErrorCode status = U_ZERO_ERROR;
    const icu::Locale loc = icu::Locale::forLanguageTag(locale, status);
    const std::unique_ptr<icu::Calendar> calendar(icu::Calendar::createInstance(loc, status));
    if (U_FAILURE(status) || calendar == nullptr) {
        return info;
    }
    const icu::DateFormatSymbols symbols(icu::Locale::getEnglish(), status);
    int32_t count = 0;
    const icu::UnicodeString* weekdays = symbols.getWeekdays(count);   // indexed by UCAL_SUNDAY..UCAL_SATURDAY
    info.first_day = showcase::to_utf8(weekdays[calendar->getFirstDayOfWeek(status)]);
    info.minimal_days_in_first_week = calendar->getMinimalDaysInFirstWeek();
    for (int32_t day = UCAL_SUNDAY; day <= UCAL_SATURDAY; ++day) {
        if (calendar->getDayOfWeekType(static_cast<UCalendarDaysOfWeek>(day), status) == UCAL_WEEKEND) {
            if (!info.weekend.empty()) info.weekend += ", ";
            info.weekend += showcase::to_utf8(weekdays[day]);
        }
    }
    return info;
}

double now_millis() {
    return icu::Calendar::getNow();
}

double make_date(int year, int month, int day, int hour, int minute, const std::string& zone) {
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::Calendar> calendar(icu::Calendar::createInstance(
        icu::TimeZone::createTimeZone(showcase::from_utf8(zone)), icu::Locale("en@calendar=gregorian"), status));
    if (U_FAILURE(status) || calendar == nullptr) {
        return 0.0;
    }
    calendar->clear();
    calendar->set(year, month - 1, day, hour, minute);
    return calendar->getTime(status);
}

ZoneInfo describe_zone(const std::string& id, double millis, const std::string& display_locale) {
    ZoneInfo info;
    UErrorCode status = U_ZERO_ERROR;
    const icu::UnicodeString uid = showcase::from_utf8(id);

    // createTimeZone never fails: an unknown id gives the "Etc/Unknown" zone.
    const std::unique_ptr<icu::TimeZone> zone(icu::TimeZone::createTimeZone(uid));
    info.is_known = *zone != icu::TimeZone::getUnknown();

    icu::UnicodeString canonical;
    UBool is_system_id = false;
    icu::TimeZone::getCanonicalID(uid, canonical, is_system_id, status);
    if (U_FAILURE(status)) {
        info.error = showcase::error_name(status);
        return info;
    }
    info.canonical_id = showcase::to_utf8(canonical);

    char region[8];
    const int32_t region_length = icu::TimeZone::getRegion(canonical, region, sizeof(region), status);
    if (U_SUCCESS(status)) info.region.assign(region, static_cast<size_t>(region_length));
    status = U_ZERO_ERROR;

    icu::UnicodeString windows_id;
    icu::TimeZone::getWindowsID(canonical, windows_id, status);
    info.windows_id = showcase::to_utf8(windows_id);
    status = U_ZERO_ERROR;

    int32_t raw = 0, dst = 0;
    zone->getOffset(millis, /*local=*/false, raw, dst, status);
    info.raw_offset_hours = raw / kMillisPerHour;
    info.dst_offset_hours = dst / kMillisPerHour;
    info.uses_daylight_time = zone->useDaylightTime();

    const icu::Locale locale = icu::Locale::forLanguageTag(display_locale, status);
    const bool in_dst = dst != 0;
    icu::UnicodeString name;
    info.long_name = showcase::to_utf8(zone->getDisplayName(in_dst, icu::TimeZone::LONG, locale, name));
    info.short_name = showcase::to_utf8(zone->getDisplayName(in_dst, icu::TimeZone::SHORT, locale, name));
    info.generic_name = showcase::to_utf8(zone->getDisplayName(in_dst, icu::TimeZone::LONG_GENERIC, locale, name));

    const std::unique_ptr<icu::TimeZoneNames> names(icu::TimeZoneNames::createInstance(locale, status));
    if (U_SUCCESS(status) && names != nullptr) {
        info.exemplar_city = showcase::to_utf8(names->getExemplarLocationName(canonical, name));
    }

    const std::unique_ptr<icu::TimeZoneFormat> format(icu::TimeZoneFormat::createInstance(locale, status));
    if (U_SUCCESS(status) && format != nullptr) {
        // TimeZoneFormat::format() only fills in an offset-style result when
        // the output string is empty on entry, so use a fresh string per call.
        icu::UnicodeString iso, gmt;
        info.iso8601 = showcase::to_utf8(format->format(UTZFMT_STYLE_ISO_EXTENDED_FULL, *zone, millis, iso));
        info.localized_gmt = showcase::to_utf8(format->format(UTZFMT_STYLE_LOCALIZED_GMT, *zone, millis, gmt));
    }
    return info;
}

std::vector<ZoneTransition> next_transitions(const std::string& id, double from_millis, int count) {
    std::vector<ZoneTransition> transitions;
    const std::unique_ptr<icu::TimeZone> zone(icu::TimeZone::createTimeZone(showcase::from_utf8(id)));
    // Every zone created from the tz database is a BasicTimeZone, which
    // exposes its rules and transitions.
    const icu::BasicTimeZone* basic = dynamic_cast<const icu::BasicTimeZone*>(zone.get());
    if (basic == nullptr) {
        return transitions;
    }
    UErrorCode status = U_ZERO_ERROR;
    icu::SimpleDateFormat format(icu::UnicodeString(u"yyyy-MM-dd HH:mm 'UTC'"), icu::Locale::getRoot(), status);
    format.setTimeZone(*icu::TimeZone::getGMT());

    double base = from_millis;
    icu::TimeZoneTransition transition;
    for (int i = 0; i < count && basic->getNextTransition(base, /*inclusive=*/false, transition); ++i) {
        ZoneTransition entry;
        entry.millis = transition.getTime();
        icu::UnicodeString text;
        format.format(entry.millis, text);
        entry.when = showcase::to_utf8(text);
        entry.offset_before_hours =
            (transition.getFrom()->getRawOffset() + transition.getFrom()->getDSTSavings()) / kMillisPerHour;
        entry.offset_after_hours =
            (transition.getTo()->getRawOffset() + transition.getTo()->getDSTSavings()) / kMillisPerHour;
        transitions.push_back(entry);
        base = entry.millis;
    }
    return transitions;
}

std::vector<std::string> zones_in_region(const std::string& region) {
    std::vector<std::string> ids;
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::StringEnumeration> zones(
        icu::TimeZone::createTimeZoneIDEnumeration(UCAL_ZONE_TYPE_CANONICAL, region.c_str(), nullptr, status));
    if (U_SUCCESS(status) && zones != nullptr) {
        for (const char* id = zones->next(nullptr, status); id != nullptr && U_SUCCESS(status);
             id = zones->next(nullptr, status)) {
            ids.emplace_back(id);
        }
    }
    return ids;
}

std::string vtimezone(const std::string& id, std::string& error) {
    error.clear();
    const std::unique_ptr<icu::VTimeZone> zone(icu::VTimeZone::createVTimeZoneByID(showcase::from_utf8(id)));
    if (zone == nullptr) {
        error = "unknown zone";
        return {};
    }
    UErrorCode status = U_ZERO_ERROR;
    icu::UnicodeString text;
    zone->write(text, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

std::string zone_for_windows_id(const std::string& windows_id, const std::string& region) {
    UErrorCode status = U_ZERO_ERROR;
    icu::UnicodeString id;
    icu::TimeZone::getIDForWindowsID(showcase::from_utf8(windows_id), region.empty() ? nullptr : region.c_str(), id,
                                     status);
    return U_SUCCESS(status) ? showcase::to_utf8(id) : std::string();
}

}  // namespace demo
