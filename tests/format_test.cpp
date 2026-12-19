// Tests for the formatting demos: collation, numbers, dates and messages.
#include "check.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "demos/collation/collator.hpp"
#include "demos/datetime/calendars.hpp"
#include "demos/datetime/date_format.hpp"
#include "demos/messages/message_format.hpp"
#include "demos/numbers/legacy_number_formats.hpp"
#include "demos/numbers/number_formatter.hpp"

using namespace demo;
using std::string;

static bool has(const string& text, const string& part) {
    return text.find(part) != string::npos;
}

template <typename T>
static bool contains(const std::vector<T>& items, const T& item) {
    return std::find(items.begin(), items.end(), item) != items.end();
}

static void test_collation() {
    string error;
    CollationOptions english;
    CHECK(sort_strings({"b", "a", "C"}, english, error) == (std::vector<string>{"a", "b", "C"}));
    CHECK(error.empty());

    // ö: after z in Swedish, with o in German.
    CollationOptions swedish, german;
    swedish.locale = "sv";
    german.locale = "de";
    CHECK(sort_strings({"z", "ö"}, swedish, error) == (std::vector<string>{"z", "ö"}));
    CHECK(sort_strings({"z", "ö"}, german, error) == (std::vector<string>{"ö", "z"}));

    CollationOptions numeric;
    numeric.numeric = true;
    CHECK(sort_strings({"item 10", "item 9"}, numeric, error) == (std::vector<string>{"item 9", "item 10"}));
    CHECK(sort_strings({"item 10", "item 9"}, english, error) == (std::vector<string>{"item 10", "item 9"}));

    CollationOptions primary;
    primary.strength = 1;
    CHECK_EQ(compare_strings("resume", "Résumé", primary, error), 0);
    CHECK(compare_strings("resume", "Résumé", english, error) != 0);

    CollationOptions tailored;
    tailored.rules = "&a < c < b";
    CHECK(sort_strings({"b", "c"}, tailored, error) == (std::vector<string>{"c", "b"}));
    tailored.rules = "&a <";
    sort_strings({"b"}, tailored, error);
    CHECK(!error.empty());

    // Sort keys order like compare().
    CHECK(sort_key_hex("a", english, error) < sort_key_hex("b", english, error));
    CHECK(!collation_elements("a", english, error).empty());

    const std::vector<IndexBucket> index = build_index({"Apple", "banana", "Äpfel", "Zebra"}, "en", error);
    CHECK(error.empty());
    CHECK_EQ(index.size(), size_t{3});
    if (index.size() == 3) {
        CHECK_EQ(index[0].label, string("A"));
        CHECK_EQ(index[0].items.size(), size_t{2});
        CHECK_EQ(index[2].label, string("Z"));
    }

    const std::vector<SearchMatch> loose = search("resume", "My Résumé here", "en", 1, error);
    CHECK_EQ(loose.size(), size_t{1});
    if (!loose.empty()) CHECK_EQ(loose[0].text, string("Résumé"));
    CHECK(search("resume", "My Résumé here", "en", 3, error).empty());
}

static void test_numbers() {
    string error;
    const FormattedNumberResult euro = format_with_skeleton(1234.5, "currency/EUR", "de");
    CHECK(euro.error.empty());
    CHECK(has(euro.text, "1.234,50") && has(euro.text, "€"));
    bool has_currency_field = false;
    for (const NumberField& field : euro.fields) {
        if (field.name == "currency") has_currency_field = field.text == "€";
    }
    CHECK(has_currency_field);
    CHECK(!format_with_skeleton(1.0, "no-such-token", "en").error.empty());

    CHECK_EQ(format_compact(1234567, "en", false, error), string("1.2M"));
    CHECK_EQ(format_compact(1234567, "en", true, error), string("1.2 million"));
    CHECK_EQ(format_percent(0.256, "en", 1, error), string("25.6%"));
    CHECK_EQ(format_scientific(123456, "en", error), string("1.23456E5"));
    CHECK_EQ(format_unit(5, "kilometer", "en", 2, error), string("5 kilometers"));
    CHECK_EQ(format_unit(5, "kilometer", "en", 1, error), string("5 km"));
    CHECK(has(format_currency(1234.6, "JPY", "en", error), "1,235"));   // yen has no decimals
    format_unit(1, "not-a-unit", "en", 1, error);
    CHECK(!error.empty());

    // Same distance, different preferred unit.
    CHECK(has(format_with_usage(1500, "meter", "road", "en-US", error), "mi"));
    CHECK(has(format_with_usage(1500, "meter", "road", "de", error), "km"));

    CHECK_EQ(format_rounded(2.5, 0, "half-even", "en", error), string("2"));
    CHECK_EQ(format_rounded(2.5, 0, "half-up", "en", error), string("3"));
    CHECK_EQ(format_rounded(2.1, 0, "ceiling", "en", error), string("3"));

    CHECK_EQ(format_range(3, 5, "measure-unit/length-kilometer", "en", error), string("3–5 km"));
    CHECK_EQ(format_simple(1234567, "en", error), string("1,234,567"));
    CHECK_EQ(format_simple(1234567, "de", error), string("1.234.567"));

    CHECK_EQ(format_decimal_pattern(1234.5, "#,##0.00", "de", error), string("1.234,50"));
    CHECK_EQ(format_decimal_pattern(-5, "0;(0)", "en", error), string("(5)"));
    const ParsedNumber parsed = parse_number("1.234,5 kg", "de");
    CHECK(parsed.ok);
    CHECK_EQ(parsed.value, 1234.5);
    CHECK_EQ(parsed.parsed_length, 7);
    CHECK(!parse_number("abc", "en").ok);

    CHECK_EQ(format_rule_based(42, RuleBasedKind::Spellout, "en", "", error), string("forty-two"));
    CHECK_EQ(format_rule_based(2, RuleBasedKind::Ordinal, "en", "", error), string("2nd"));
    CHECK(!rule_set_names(RuleBasedKind::Spellout, "en").empty());
    CHECK_EQ(parse_spellout("two hundred", "en").value, 200.0);
    CHECK_EQ(format_scientific_superscript(123456, "en", error), string("1.23456×10⁵"));
    CHECK_EQ(format_feet_inches(70, "en", 2, error), string("5 feet, 10 inches"));

    CHECK_EQ(plural_category(1, "en", false).category, string("one"));
    CHECK_EQ(plural_category(2, "en", true).category, string("two"));       // 2nd
    CHECK_EQ(plural_category(3, "ru", false).category, string("few"));
    CHECK_EQ(plural_category(1, "ja", false).category, string("other"));    // no plural forms
    CHECK(contains(plural_category(1, "ar", false).all_categories, string("many")));
}

static void test_dates() {
    string error;
    const string seoul = "Asia/Seoul";
    const double when = make_date(2026, 12, 20, 15, 30, seoul);

    CHECK_EQ(format_date_pattern(when, "yyyy-MM-dd HH:mm", "en", seoul, error), string("2026-12-20 15:30"));
    CHECK_EQ(format_date_pattern(when, "yyyy-MM-dd HH:mm", "en", "UTC", error), string("2026-12-20 06:30"));
    CHECK_EQ(best_pattern("yMMMd", "en", error), string("MMM d, y"));
    CHECK_EQ(format_date_skeleton(when, "yMMMd", "en", seoul, error), string("Dec 20, 2026"));
    CHECK(has(format_date_style(when, "ko", 0, -1, seoul, error), "2026년 12월 20일"));

    const ParsedDate parsed = parse_date("2026-12-20 15:30", "yyyy-MM-dd HH:mm", "en", seoul);
    CHECK(parsed.ok);
    CHECK_EQ(parsed.millis, when);
    CHECK(!parse_date("2026-02-31 00:00", "yyyy-MM-dd HH:mm", "en", seoul).ok);

    const string interval = format_interval(when, when + 10 * 86400000.0, "yMMMd", "en", seoul, error);
    CHECK(has(interval, "Dec 20") && has(interval, "30, 2026") && !has(interval, "Dec 30"));

    CHECK_EQ(format_relative(-1, "day", "en", 0, false, error), string("yesterday"));
    CHECK_EQ(format_relative(-1, "day", "en", 0, true, error), string("1 day ago"));
    CHECK_EQ(format_relative(3, "week", "en", 0, false, error), string("in 3 weeks"));

    // Calendars.
    CHECK(contains(calendar_types(), string("hebrew")));
    const CalendarDate japanese = date_in_calendar(when, "japanese", "en", seoul);
    CHECK(japanese.error.empty());
    CHECK_EQ(japanese.type, string("japanese"));
    CHECK_EQ(japanese.year, 8);                 // Reiwa 8
    CHECK_EQ(japanese.extended_year, 2026);
    CHECK_EQ(date_in_calendar(when, "buddhist", "en", seoul).year, 2569);
    CHECK_EQ(date_in_calendar(when, "gregorian", "en", seoul).days_in_month, 31);
    CHECK(add_months(when, "gregorian", 1, seoul) > when);
    CHECK_EQ(week_info("en-US").first_day, string("Sunday"));
    CHECK_EQ(week_info("de").first_day, string("Monday"));

    // Time zones.
    const ZoneInfo zone = describe_zone(seoul, when, "en");
    CHECK(zone.error.empty());
    CHECK(zone.is_known);
    CHECK_EQ(zone.raw_offset_hours, 9.0);
    CHECK_EQ(zone.region, string("KR"));
    CHECK_EQ(zone.windows_id, string("Korea Standard Time"));
    CHECK_EQ(zone.iso8601, string("+09:00"));
    CHECK_EQ(zone.long_name, string("Korean Standard Time"));
    CHECK(!describe_zone("Nowhere/Land", when, "en").is_known);
    CHECK_EQ(next_transitions("America/New_York", when, 2).size(), size_t{2});
    CHECK(next_transitions(seoul, when, 2).empty());     // no DST any more
    CHECK(contains(zones_in_region("KR"), seoul));
    CHECK_EQ(zone_for_windows_id("Korea Standard Time", ""), seoul);
    CHECK(has(vtimezone("Europe/Berlin", error), "BEGIN:VTIMEZONE"));

    // 1970-01-01 as a Windows FILETIME.
    CHECK_EQ(convert_time_scale(0, time_scales()[0].id, time_scales()[4].id, error), int64_t{116444736000000000});
    CHECK(error.empty());
}

static void test_messages() {
    std::vector<MessageArgument> arguments(2);
    arguments[0].name = "name";
    arguments[0].text = "Ann";
    arguments[1].name = "count";
    arguments[1].kind = MessageArgument::Kind::Number;
    arguments[1].number = 3;

    const string pattern = "{name} has {count, plural, =0 {no items} one {# item} other {# items}}.";
    CHECK_EQ(format_message(pattern, "en", arguments).text, string("Ann has 3 items."));
    arguments[1].number = 1;
    CHECK_EQ(format_message(pattern, "en", arguments).text, string("Ann has 1 item."));
    arguments[1].number = 0;
    CHECK_EQ(format_message(pattern, "en", arguments).text, string("Ann has no items."));
    CHECK(!format_message("{count, plural, one {", "en", arguments).error.empty());

    std::vector<MessageArgument> gender(1);
    gender[0].name = "g";
    gender[0].text = "female";
    CHECK_EQ(format_message("{g, select, female {She} male {He} other {They}} left.", "en", gender).text,
             string("She left."));

    // MessageFormat 2.0 (technology preview).
    arguments[1].number = 3;
    const MessageResult mf2 = format_message2("Hello, {$name}!", "en", arguments);
    CHECK(mf2.error.empty());
    CHECK(has(mf2.text, "Hello, ") && has(mf2.text, "Ann"));
    const MessageResult matched = format_message2(
        ".input {$count :number}\n.match $count\none {{{$count} item}}\n* {{{$count} items}}", "en", arguments);
    CHECK(matched.error.empty());
    CHECK(has(matched.text, "3") && has(matched.text, "items"));
    CHECK(!format_message2("{{unclosed", "en", arguments).error.empty());

    const ListResult list = format_list({"apples", "pears", "plums"}, "en", 0, 0);
    CHECK(list.error.empty());
    CHECK_EQ(list.text, string("apples, pears, and plums"));
    int elements = 0;
    for (const ListSpan& span : list.spans) {
        if (span.is_element) ++elements;
    }
    CHECK_EQ(elements, 3);
    CHECK_EQ(format_list({"A", "B"}, "ko", 1, 0).text, string("A 또는 B"));

    string error;
    CHECK_EQ(format_simple_template("{0} of {1}", "1", "2", error), string("1 of 2"));
}

int main() {
    // The section name is printed first so that a hang or crash can be located.
    std::puts("collation"); std::fflush(stdout);
    test_collation();
    std::puts("numbers"); std::fflush(stdout);
    test_numbers();
    std::puts("dates"); std::fflush(stdout);
    test_dates();
    std::puts("messages"); std::fflush(stdout);
    test_messages();
    return check::result();
}