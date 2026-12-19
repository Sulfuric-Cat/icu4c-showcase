// ImGui panel for the "Numbers" tab. Drawing only.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "demos/numbers/legacy_number_formats.hpp"
#include "demos/numbers/number_formatter.hpp"

namespace demo {

static std::string or_error(const std::string& text, const std::string& error) {
    return error.empty() ? text : "error: " + error;
}

void draw_numbers_panel() {
    static double value = 1234567.891;
    static std::string locale = "en";
    ImGui::SetNextItemWidth(220.0f);
    ImGui::InputDouble("number", &value, 0.0, 0.0, "%.6f");
    ui::locale_input("locale##num", locale);
    ui::samples(locale, {{"de-CH", "de-CH"}, {"en-IN", "en-IN"}, {"ar-EG", "ar-EG"}, {"hi-u-nu-deva", "hi-u-nu-deva"},
                         {"th-u-nu-thai", "th-u-nu-thai"}, {"fa", "fa"}});
    std::string error;

    if (ui::section("NumberFormatter with a skeleton")) {
        static std::string skeleton = "currency/EUR";
        ui::input("skeleton", skeleton);
        ui::samples(skeleton, {{"currency", "currency/EUR"}, {"compact", "compact-short"},
                               {"compact long", "compact-long"}, {"percent", "percent .00"},
                               {"scientific", "scientific"}, {"engineering", "engineering"},
                               {"unit", "measure-unit/length-kilometer unit-width-full-name"},
                               {"per unit", "measure-unit/length-meter per-measure-unit/duration-second"},
                               {"2 significant", "@@"}, {"sign always", "sign-always"},
                               {"no grouping", "group-off"}, {"currency name", "currency/JPY unit-width-full-name"}});
        const FormattedNumberResult result = format_with_skeleton(value, skeleton, locale);
        if (!result.error.empty()) {
            ui::error(result.error);
        } else {
            ui::value("formatted", result.text);
            std::vector<std::vector<std::string>> rows;
            for (const NumberField& field : result.fields) {
                rows.push_back({field.name, std::to_string(field.start), std::to_string(field.limit), field.text});
            }
            ui::table("fields", {"field", "start", "limit", "text"}, rows, 200.0f);
            ui::note("FormattedNumber + ConstrainedFieldPosition: which part of the string is the integer, the "
                     "currency symbol and so on (for styling, or for accessibility).");
        }
    }

    if (ui::section("Fluent API")) {
        static std::string currency = "KRW", unit = "kilometer-per-hour", usage = "road", usage_unit = "meter";
        ui::table("fluent",
                  {"what", "result"},
                  {{"compact short", or_error(format_compact(value, locale, false, error), error)},
                   {"compact long", or_error(format_compact(value, locale, true, error), error)},
                   {"scientific", or_error(format_scientific(value, locale, error), error)},
                   {"percent of 0.256", or_error(format_percent(0.256, locale, 1, error), error)},
                   {"SimpleNumberFormatter", or_error(format_simple(static_cast<int64_t>(value), locale, error), error)},
                   {"range value .. 2x", or_error(format_range(value, value * 2, "compact-short", locale, error), error)}});
        ImGui::SetNextItemWidth(120.0f);
        ui::input("currency code", currency);
        ui::value("currency", or_error(format_currency(value, currency, locale, error), error));
        ui::input("unit identifier", unit);
        ui::samples(unit, {{"km/h", "kilometer-per-hour"}, {"celsius", "celsius"}, {"megabyte", "megabyte"},
                           {"L/100km", "liter-per-100-kilometer"}, {"m/s²", "meter-per-square-second"}});
        for (int width = 0; width < 3; ++width) {
            const char* labels[] = {"narrow", "short", "full name"};
            ui::value(labels[width], or_error(format_unit(value, unit, locale, width, error), error));
        }
        ui::input("usage: from unit", usage_unit);
        ui::input("usage", usage);
        ui::samples(usage, {{"road", "road"}, {"person-height", "person-height"}, {"weather", "weather"},
                            {"food", "food"}, {"default", "default"}});
        ui::value("usage-based conversion", or_error(format_with_usage(value, usage_unit, usage, locale, error), error));
        ui::note("The same quantity, converted to the unit this locale uses for that purpose (try 1500 meter, "
                 "road, with en-US, en-GB and de).");
    }

    if (ui::section("Rounding modes")) {
        static double rounded = 2.5;
        static int digits = 0;
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputDouble("value to round", &rounded, 0.0, 0.0, "%.4f");
        ImGui::SetNextItemWidth(160.0f);
        ImGui::SliderInt("fraction digits", &digits, 0, 4);
        std::vector<std::vector<std::string>> rows;
        for (const char* mode : {"half-even", "half-up", "half-down", "ceiling", "floor", "up", "down"}) {
            rows.push_back({mode, or_error(format_rounded(rounded, digits, mode, locale, error), error),
                            or_error(format_rounded(-rounded, digits, mode, locale, error), error)});
        }
        ui::table("rounding", {"mode", "+value", "-value"}, rows);
    }

    if (ui::section("DecimalFormat, parsing, rule-based formats")) {
        static std::string pattern = "#,##0.00;(#,##0.00)";
        ui::input("DecimalFormat pattern", pattern);
        ui::samples(pattern, {{"accounting", "#,##0.00;(#,##0.00)"}, {"padding", "000000.0"},
                              {"Indian grouping", "#,##,##0.###"}, {"permille", "#,##0.#‰"}, {"exponent", "0.###E0"}});
        ui::value("format", or_error(format_decimal_pattern(value, pattern, locale, error), error));

        static std::string to_parse = "1.234,5 kg";
        ui::input("text to parse", to_parse);
        const ParsedNumber parsed = parse_number(to_parse, locale);
        ui::value("NumberFormat::parse",
                  parsed.ok ? std::to_string(parsed.value) + "  (consumed " + std::to_string(parsed.parsed_length) +
                                  " UTF-16 units)"
                            : parsed.error);

        static int kind = 0, rule_set = 0;
        ui::combo("rule-based format", kind, {"spell out", "ordinal", "duration"});
        const RuleBasedKind rule_kind = static_cast<RuleBasedKind>(kind);
        std::vector<std::string> sets = rule_set_names(rule_kind, locale);
        sets.insert(sets.begin(), "(default)");
        ui::combo("rule set", rule_set, sets);
        const std::string chosen = (rule_set > 0 && rule_set < static_cast<int>(sets.size())) ? sets[static_cast<size_t>(rule_set)] : "";
        ui::value("RuleBasedNumberFormat", or_error(format_rule_based(value, rule_kind, locale, chosen, error), error));

        static std::string words = "two hundred thirty-four";
        ui::input("spelled-out number", words);
        const ParsedNumber spelled = parse_spellout(words, locale);
        ui::value("parsed", spelled.ok ? std::to_string(spelled.value) : spelled.error);

        ui::value("ScientificNumberFormatter", or_error(format_scientific_superscript(value, locale, error), error));
        ui::value("MeasureFormat, 70 inches", or_error(format_feet_inches(70, locale, 2, error), error) + "   /   " +
                                                  or_error(format_feet_inches(70, locale, 0, error), error));
    }

    if (ui::section("PluralRules")) {
        static double count = 2;
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputDouble("count", &count, 1.0, 10.0, "%.2f");
        std::vector<std::vector<std::string>> rows;
        for (const char* tag : {"en", "fr", "ru", "pl", "ar", "ja", "ko", "cy", "ga"}) {
            const PluralInfo cardinal = plural_category(count, tag, false);
            const PluralInfo ordinal = plural_category(count, tag, true);
            std::string all;
            for (const std::string& category : cardinal.all_categories) all += category + " ";
            rows.push_back({tag, cardinal.category, ordinal.category, all});
        }
        ui::table("plurals", {"locale", "cardinal (n things)", "ordinal (n-th)", "cardinal categories"}, rows);
    }
}

}  // namespace demo
