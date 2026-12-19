#include "demos/numbers/legacy_number_formats.hpp"

#include <cmath>
#include <memory>

#include <unicode/dcfmtsym.h>
#include <unicode/decimfmt.h>
#include <unicode/fieldpos.h>
#include <unicode/fmtable.h>
#include <unicode/locid.h>
#include <unicode/measfmt.h>
#include <unicode/measunit.h>
#include <unicode/measure.h>
#include <unicode/numfmt.h>
#include <unicode/parsepos.h>
#include <unicode/plurrule.h>
#include <unicode/rbnf.h>
#include <unicode/scientificnumberformatter.h>
#include <unicode/strenum.h>

#include "common/icu_text.hpp"

namespace demo {

static icu::Locale locale_of(const std::string& tag) {
    UErrorCode status = U_ZERO_ERROR;
    return icu::Locale::forLanguageTag(tag, status);
}

std::string format_decimal_pattern(double value, const std::string& pattern, const std::string& locale,
                                   std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    // The pattern gives the shape (#,##0.00); the symbols (which separator,
    // which digits) come from the locale. DecimalFormat adopts the symbols.
    auto* symbols = new icu::DecimalFormatSymbols(locale_of(locale), status);
    const icu::DecimalFormat format(showcase::from_utf8(pattern), symbols, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    icu::UnicodeString text;
    format.format(value, text);
    return showcase::to_utf8(text);
}

static ParsedNumber parse_with(const icu::NumberFormat& format, const std::string& text) {
    ParsedNumber result;
    const icu::UnicodeString source = showcase::from_utf8(text);
    icu::Formattable parsed;
    // ParsePosition reports how far parsing got instead of failing outright,
    // so "12 apples" parses 12 and stops at index 2.
    icu::ParsePosition position(0);
    format.parse(source, parsed, position);
    if (position.getIndex() == 0) {
        result.error = "no number at the start of the text (error index " +
                       std::to_string(position.getErrorIndex()) + ")";
        return result;
    }
    UErrorCode status = U_ZERO_ERROR;
    result.value = parsed.getDouble(status);
    result.parsed_length = position.getIndex();
    result.ok = U_SUCCESS(status);
    if (!result.ok) result.error = showcase::error_name(status);
    return result;
}

ParsedNumber parse_number(const std::string& text, const std::string& locale) {
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::NumberFormat> format(icu::NumberFormat::createInstance(locale_of(locale), status));
    if (U_FAILURE(status) || format == nullptr) {
        ParsedNumber result;
        result.error = showcase::error_name(status);
        return result;
    }
    return parse_with(*format, text);
}

static icu::URBNFRuleSetTag tag_of(RuleBasedKind kind) {
    switch (kind) {
        case RuleBasedKind::Spellout: return icu::URBNF_SPELLOUT;
        case RuleBasedKind::Ordinal: return icu::URBNF_ORDINAL;
        case RuleBasedKind::Duration: return icu::URBNF_DURATION;
    }
    return icu::URBNF_SPELLOUT;
}

std::vector<std::string> rule_set_names(RuleBasedKind kind, const std::string& locale) {
    std::vector<std::string> names;
    UErrorCode status = U_ZERO_ERROR;
    const icu::RuleBasedNumberFormat format(tag_of(kind), locale_of(locale), status);
    if (U_FAILURE(status)) {
        return names;
    }
    for (int32_t i = 0; i < format.getNumberOfRuleSetNames(); ++i) {
        names.push_back(showcase::to_utf8(format.getRuleSetName(i)));
    }
    return names;
}

std::string format_rule_based(double value, RuleBasedKind kind, const std::string& locale,
                              const std::string& rule_set, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const icu::RuleBasedNumberFormat format(tag_of(kind), locale_of(locale), status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    icu::UnicodeString text;
    icu::FieldPosition ignored;
    if (rule_set.empty()) {
        format.format(value, text, ignored, status);
    } else {
        format.format(value, showcase::from_utf8(rule_set), text, ignored, status);
    }
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

ParsedNumber parse_spellout(const std::string& text, const std::string& locale) {
    UErrorCode status = U_ZERO_ERROR;
    const icu::RuleBasedNumberFormat format(icu::URBNF_SPELLOUT, locale_of(locale), status);
    if (U_FAILURE(status)) {
        ParsedNumber result;
        result.error = showcase::error_name(status);
        return result;
    }
    return parse_with(format, text);
}

std::string format_scientific_superscript(double value, const std::string& locale, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::ScientificNumberFormatter> format(
        icu::ScientificNumberFormatter::createSuperscriptInstance(locale_of(locale), status));
    if (U_FAILURE(status) || format == nullptr) {
        error = showcase::error_name(status);
        return {};
    }
    icu::UnicodeString text;
    format->format(icu::Formattable(value), text, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

std::string format_feet_inches(double total_inches, const std::string& locale, int width, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const UMeasureFormatWidth format_width =
        width == 0 ? UMEASFMT_WIDTH_NARROW : width == 1 ? UMEASFMT_WIDTH_SHORT : UMEASFMT_WIDTH_WIDE;
    const icu::MeasureFormat format(locale_of(locale), format_width, status);
    const double feet = std::floor(total_inches / 12.0);
    const double inches = total_inches - feet * 12.0;
    // Measure adopts the MeasureUnit pointer it is given.
    const icu::Measure measures[] = {
        icu::Measure(icu::Formattable(feet), icu::MeasureUnit::createFoot(status), status),
        icu::Measure(icu::Formattable(inches), icu::MeasureUnit::createInch(status), status),
    };
    icu::UnicodeString text;
    icu::FieldPosition ignored;
    format.formatMeasures(measures, 2, text, ignored, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

PluralInfo plural_category(double value, const std::string& locale, bool ordinal) {
    PluralInfo info;
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::PluralRules> rules(icu::PluralRules::forLocale(
        locale_of(locale), ordinal ? UPLURAL_TYPE_ORDINAL : UPLURAL_TYPE_CARDINAL, status));
    if (U_FAILURE(status) || rules == nullptr) {
        info.error = showcase::error_name(status);
        return info;
    }
    info.category = showcase::to_utf8(rules->select(value));
    const std::unique_ptr<icu::StringEnumeration> keywords(rules->getKeywords(status));
    if (U_SUCCESS(status) && keywords != nullptr) {
        for (const icu::UnicodeString* keyword = keywords->snext(status); keyword != nullptr && U_SUCCESS(status);
             keyword = keywords->snext(status)) {
            info.all_categories.push_back(showcase::to_utf8(*keyword));
        }
    }
    return info;
}

}  // namespace demo
