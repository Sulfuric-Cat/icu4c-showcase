// ImGui panel for the "Date & time" tab. Drawing only.
#include <cstdio>
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "demos/datetime/calendars.hpp"
#include "demos/datetime/date_format.hpp"

namespace demo {

static std::string or_error(const std::string& text, const std::string& error) {
    return error.empty() ? text : "error: " + error;
}

static std::string hours(double value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%+.2f h", value);
    return buffer;
}

void draw_datetime_panel() {
    static int year = 2026, month = 12, day = 20, hour = 15, minute = 30;
    static std::string zone = "Asia/Seoul";
    static std::string locale = "en";
    static bool use_now = false;

    ImGui::SetNextItemWidth(260.0f);
    int ymd[3] = {year, month, day};
    if (ImGui::InputInt3("year / month / day", ymd)) { year = ymd[0]; month = ymd[1]; day = ymd[2]; }
    ImGui::SameLine();
    ImGui::SetNextItemWidth(160.0f);
    int hm[2] = {hour, minute};
    if (ImGui::InputInt2("hour : minute", hm)) { hour = hm[0]; minute = hm[1]; }
    ImGui::SameLine();
    ImGui::Checkbox("use the current time", &use_now);
    ui::input("time zone##dt", zone);
    ui::samples(zone, {{"Asia/Seoul", "Asia/Seoul"}, {"America/New_York", "America/New_York"},
                       {"Europe/Berlin", "Europe/Berlin"}, {"Asia/Kolkata", "Asia/Kolkata"},
                       {"Australia/Lord_Howe", "Australia/Lord_Howe"}, {"UTC", "UTC"}});
    ui::locale_input("locale##dt", locale);
    const double when = use_now ? now_millis() : make_date(year, month, day, hour, minute, zone);
    std::string error;

    if (ui::section("Calendar systems")) {
        std::vector<std::vector<std::string>> rows;
        for (const std::string& type : calendar_types()) {
            const CalendarDate date = date_in_calendar(when, type, locale, zone);
            rows.push_back({type, date.formatted, std::to_string(date.era), std::to_string(date.year),
                            std::to_string(date.month) + (date.leap_month ? " (leap)" : ""), std::to_string(date.day),
                            std::to_string(date.days_in_month)});
        }
        ui::table("calendars", {"calendar", "full date", "era", "year", "month", "day", "days in month"}, rows, 380.0f);
        const WeekInfo week = week_info(locale);
        ui::value("week data", "first day " + week.first_day + ", minimal days in first week " +
                                   std::to_string(week.minimal_days_in_first_week) + ", weekend " + week.weekend);
        const double islamic_next = add_months(when, "islamic-umalqura", 1, zone);
        ui::value("+1 month in the Gregorian vs Umm al-Qura calendar",
                  format_date_pattern(add_months(when, "gregorian", 1, zone), "yyyy-MM-dd", "en", zone, error) + "  vs  " +
                      format_date_pattern(islamic_next, "yyyy-MM-dd", "en", zone, error));
    }

    if (ui::section("DateFormat styles, patterns, skeletons")) {
        std::vector<std::vector<std::string>> rows;
        const char* styles[] = {"full", "long", "medium", "short"};
        for (int style = 0; style < 4; ++style) {
            rows.push_back({styles[style], or_error(format_date_style(when, locale, style, style, zone, error), error)});
        }
        ui::table("styles", {"style", "date + time"}, rows);

        static std::string pattern = "EEEE, d MMMM y 'at' HH:mm:ss zzzz";
        ui::input("pattern", pattern);
        ui::samples(pattern, {{"ISO 8601", "yyyy-MM-dd'T'HH:mm:ssXXX"}, {"verbose", "EEEE, d MMMM y 'at' HH:mm:ss zzzz"},
                              {"era + quarter", "G y QQQQ"}, {"day period", "h:mm B"}, {"week of year", "'week' w 'of' Y"}});
        ui::value("SimpleDateFormat", or_error(format_date_pattern(when, pattern, locale, zone, error), error));

        static std::string skeleton = "yMMMEdjm";
        ui::input("skeleton", skeleton);
        ui::samples(skeleton, {{"yMMMEdjm", "yMMMEdjm"}, {"MMMMd", "MMMMd"}, {"yQQQ", "yQQQ"}, {"jms", "jms"},
                               {"GyMMMd", "GyMMMd"}});
        ui::value("best pattern for the locale", or_error(best_pattern(skeleton, locale, error), error));
        ui::value("formatted", or_error(format_date_skeleton(when, skeleton, locale, zone, error), error));

        static std::string to_parse = "2026-12-20 15:30";
        static std::string parse_pattern = "yyyy-MM-dd HH:mm";
        ui::input("text to parse", to_parse);
        ui::input("with pattern", parse_pattern);
        const ParsedDate parsed = parse_date(to_parse, parse_pattern, locale, zone);
        ui::value("parsed", parsed.ok ? format_date_style(parsed.millis, locale, 0, 1, zone, error) : parsed.error);
    }

    if (ui::section("Intervals and relative times")) {
        static int days = 10;
        static std::string interval_skeleton = "yMMMd";
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputInt("interval length in days", &days);
        ui::input("interval skeleton", interval_skeleton);
        ui::value("DateIntervalFormat",
                  or_error(format_interval(when, when + days * 86400000.0, interval_skeleton, locale, zone, error), error));

        std::vector<std::vector<std::string>> rows;
        const struct { double offset; const char* unit; } samples[] = {
            {-1, "day"}, {0, "day"}, {1, "day"}, {-3, "hour"}, {2, "week"}, {-1, "month"}, {1, "year"}, {-45, "second"}};
        for (const auto& sample : samples) {
            rows.push_back({std::to_string(static_cast<int>(sample.offset)) + " " + sample.unit,
                            or_error(format_relative(sample.offset, sample.unit, locale, 0, false, error), error),
                            or_error(format_relative(sample.offset, sample.unit, locale, 0, true, error), error),
                            or_error(format_relative(sample.offset, sample.unit, locale, 2, true, error), error)});
        }
        ui::table("relative", {"offset", "format() (words allowed)", "formatNumeric()", "narrow"}, rows);
    }

    if (ui::section("Time zone")) {
        const ZoneInfo info = describe_zone(zone, when, locale);
        ui::error(info.error);
        ui::table("zone",
                  {"property", "value"},
                  {{"canonical id", info.canonical_id + (info.is_known ? "" : "   (unknown id)")},
                   {"region", info.region},
                   {"Windows zone id", info.windows_id},
                   {"standard offset / DST now", hours(info.raw_offset_hours) + " / " + hours(info.dst_offset_hours)},
                   {"observes DST", info.uses_daylight_time ? "yes" : "no"},
                   {"names (long / short / generic)", info.long_name + " / " + info.short_name + " / " + info.generic_name},
                   {"exemplar city", info.exemplar_city},
                   {"ISO 8601 / localized GMT", info.iso8601 + " / " + info.localized_gmt}});
        std::vector<std::vector<std::string>> rows;
        for (const ZoneTransition& transition : next_transitions(zone, when, 4)) {
            rows.push_back({transition.when, hours(transition.offset_before_hours), hours(transition.offset_after_hours)});
        }
        ui::table("transitions", {"next transitions", "offset before", "offset after"}, rows);
        if (!info.region.empty()) {
            std::string ids;
            for (const std::string& id : zones_in_region(info.region)) ids += id + "  ";
            ui::value(("zones in " + info.region).c_str(), ids);
        }
        if (ImGui::TreeNode("VTIMEZONE (RFC 5545) export")) {
            ui::output("##vtz", or_error(vtimezone(zone, error), error), 10);
            ImGui::TreePop();
        }
    }

    if (ui::section("Universal Time Scale", false)) {
        static int from = 0, to = 4;
        static long long scale_value = 1798000000;
        const std::vector<TimeScale> scales = time_scales();
        std::vector<std::string> names;
        for (const TimeScale& scale : scales) names.push_back(scale.name);
        ImGui::SetNextItemWidth(260.0f);
        ImGui::InputScalar("value", ImGuiDataType_S64, &scale_value);
        ui::combo("from scale", from, names);
        ui::combo("to scale", to, names);
        const int64_t converted = convert_time_scale(scale_value, scales[static_cast<size_t>(from)].id,
                                                     scales[static_cast<size_t>(to)].id, error);
        ui::value("converted", or_error(std::to_string(converted), error));
    }
}

}  // namespace demo
