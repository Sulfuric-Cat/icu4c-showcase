#include "demos/locales/locale.hpp"

#include <memory>

#include <unicode/localebuilder.h>
#include <unicode/localematcher.h>
#include <unicode/locdspnm.h>
#include <unicode/locid.h>
#include <unicode/numsys.h>
#include <unicode/region.h>
#include <unicode/strenum.h>
#include <unicode/ucurr.h>
#include <unicode/udisplaycontext.h>
#include <unicode/ulocdata.h>
#include <unicode/uniset.h>
#include <unicode/unistr.h>

#include "common/icu_text.hpp"

namespace demo {

// Accepts both "en-US" and "en_US": a BCP 47 tag is tried first.
static icu::Locale parse_locale(std::string_view tag) {
    UErrorCode status = U_ZERO_ERROR;
    icu::Locale locale = icu::Locale::forLanguageTag(icu::StringPiece(tag.data(), static_cast<int32_t>(tag.size())), status);
    if (U_FAILURE(status) || locale.isBogus()) {
        locale = icu::Locale(std::string(tag).c_str());
    }
    return locale;
}

static std::string tag_of(const icu::Locale& locale) {
    UErrorCode status = U_ZERO_ERROR;
    const std::string tag = locale.toLanguageTag<std::string>(status);
    return U_SUCCESS(status) ? tag : std::string();
}

LocaleInfo describe_locale(std::string_view tag, const std::string& display_locale) {
    LocaleInfo info;
    UErrorCode status = U_ZERO_ERROR;
    const icu::Locale locale = parse_locale(tag);
    if (locale.isBogus()) {
        info.error = "not a valid locale identifier";
        return info;
    }
    info.icu_id = locale.getName();
    info.language_tag = tag_of(locale);
    info.language = locale.getLanguage();
    info.script = locale.getScript();
    info.region = locale.getCountry();
    info.variant = locale.getVariant();
    info.iso3_language = locale.getISO3Language();
    info.iso3_region = locale.getISO3Country();
    info.right_to_left = locale.isRightToLeft();

    // Unicode extension keywords (-u-ca-roc, -u-nu-arab, ...).
    const std::unique_ptr<icu::StringEnumeration> keys(locale.createUnicodeKeywords(status));
    if (U_SUCCESS(status) && keys != nullptr) {
        for (const char* key = keys->next(nullptr, status); key != nullptr && U_SUCCESS(status);
             key = keys->next(nullptr, status)) {
            const std::string value = locale.getUnicodeKeywordValue<std::string>(key, status);
            info.unicode_keywords.emplace_back(key, value);
        }
    }

    // Likely subtags: "zh-TW" -> "zh-Hant-TW" and back.
    status = U_ZERO_ERROR;
    icu::Locale maximized = locale;
    maximized.addLikelySubtags(status);
    info.maximized = tag_of(maximized);
    icu::Locale minimized = locale;
    minimized.minimizeSubtags(status);
    info.minimized = tag_of(minimized);

    // Canonicalization replaces deprecated codes ("iw" -> "he", "BU" -> "MM").
    icu::Locale canonical = locale;
    canonical.canonicalize(status);
    info.canonical = tag_of(canonical);

    icu::UnicodeString name;
    locale.getDisplayName(icu::Locale(display_locale.c_str()), name);
    info.display_name = showcase::to_utf8(name);

    if (U_FAILURE(status)) {
        info.error = showcase::error_name(status);
    }
    return info;
}

std::string build_locale(const std::string& language, const std::string& script, const std::string& region,
                         const std::string& unicode_key, const std::string& unicode_value, std::string& error) {
    error.clear();
    icu::LocaleBuilder builder;
    builder.setLanguage(language).setScript(script).setRegion(region);
    if (!unicode_key.empty()) {
        builder.setUnicodeLocaleKeyword(unicode_key, unicode_value);
    }
    // Errors from any setter are reported by build().
    UErrorCode status = U_ZERO_ERROR;
    const icu::Locale locale = builder.build(status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return tag_of(locale);
}

MatchResult match_locales(const std::string& supported, const std::string& desired, const std::string& default_locale) {
    MatchResult result;
    UErrorCode status = U_ZERO_ERROR;
    const icu::Locale fallback = parse_locale(default_locale);
    icu::LocaleMatcher::Builder builder;
    builder.setSupportedLocalesFromListString(supported);
    if (!default_locale.empty()) {
        builder.setDefaultLocale(&fallback);
    }
    const icu::LocaleMatcher matcher = builder.build(status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    // The matcher scores language, script and region distance (CLDR data),
    // so "en-AU" prefers "en-GB" over "en-US", and "zh-HK" finds "zh-Hant".
    // The desired locales in priority order. Locale::RangeIterator adapts any
    // pair of C++ iterators over Locale objects to what the matcher expects.
    std::vector<icu::Locale> wanted;
    size_t begin = 0;
    while (begin <= desired.size()) {
        size_t end = desired.find(',', begin);
        if (end == std::string::npos) end = desired.size();
        std::string tag = desired.substr(begin, end - begin);
        tag.erase(0, tag.find_first_not_of(' '));
        tag.erase(tag.find_last_not_of(' ') + 1);
        if (!tag.empty()) wanted.push_back(parse_locale(tag));
        begin = end + 1;
    }
    icu::Locale::RangeIterator<std::vector<icu::Locale>::const_iterator> range(wanted.begin(), wanted.end());
    const icu::LocaleMatcher::Result match = matcher.getBestMatchResult(range, status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    if (match.getDesiredLocale() != nullptr) {
        result.desired = tag_of(*match.getDesiredLocale());
    }
    if (match.getSupportedLocale() != nullptr) {
        result.supported = tag_of(*match.getSupportedLocale());
    }
    result.supported_index = match.getSupportedIndex();
    return result;
}

DisplayNames display_names(const std::string& locale, const std::string& display_locale, bool dialect_names,
                           bool capitalize) {
    DisplayNames names;
    UErrorCode status = U_ZERO_ERROR;
    UDisplayContext contexts[] = {
        dialect_names ? UDISPCTX_DIALECT_NAMES : UDISPCTX_STANDARD_NAMES,
        capitalize ? UDISPCTX_CAPITALIZATION_FOR_BEGINNING_OF_SENTENCE : UDISPCTX_CAPITALIZATION_FOR_MIDDLE_OF_SENTENCE,
    };
    const std::unique_ptr<icu::LocaleDisplayNames> display(
        icu::LocaleDisplayNames::createInstance(icu::Locale(display_locale.c_str()), contexts, 2));
    if (display == nullptr) {
        names.error = "LocaleDisplayNames::createInstance failed";
        return names;
    }
    const icu::Locale target = parse_locale(locale);
    icu::UnicodeString text;
    names.locale_name = showcase::to_utf8(display->localeDisplayName(target, text));
    names.language = showcase::to_utf8(display->languageDisplayName(target.getLanguage(), text));
    names.script = showcase::to_utf8(display->scriptDisplayName(target.getScript(), text));
    names.region = showcase::to_utf8(display->regionDisplayName(target.getCountry(), text));
    (void)status;
    return names;
}

RegionInfo describe_region(const std::string& code) {
    RegionInfo info;
    UErrorCode status = U_ZERO_ERROR;
    // Region objects are owned by ICU. Accepts "KR", "KOR", "410", "001".
    const icu::Region* region = icu::Region::getInstance(code.c_str(), status);
    if (U_FAILURE(status) || region == nullptr) {
        info.error = showcase::error_name(status);
        return info;
    }
    info.code = region->getRegionCode();
    info.numeric_code = region->getNumericCode();
    switch (region->getType()) {
        case URGN_TERRITORY: info.type = "territory"; break;
        case URGN_WORLD: info.type = "world"; break;
        case URGN_CONTINENT: info.type = "continent"; break;
        case URGN_SUBCONTINENT: info.type = "subcontinent"; break;
        case URGN_GROUPING: info.type = "grouping"; break;
        case URGN_DEPRECATED: info.type = "deprecated"; break;
        default: info.type = "unknown"; break;
    }
    if (region->getContainingRegion() != nullptr) {
        info.containing = region->getContainingRegion()->getRegionCode();
    }
    const std::unique_ptr<icu::StringEnumeration> contained(region->getContainedRegions(status));
    if (U_SUCCESS(status) && contained != nullptr) {
        for (const char* id = contained->next(nullptr, status); id != nullptr && U_SUCCESS(status);
             id = contained->next(nullptr, status)) {
            info.contained.emplace_back(id);
        }
    }
    return info;
}

LocaleData locale_data(const std::string& locale) {
    LocaleData data;
    UErrorCode status = U_ZERO_ERROR;

    ULocaleData* uld = ulocdata_open(locale.c_str(), &status);
    if (U_FAILURE(status)) {
        data.error = showcase::error_name(status);
        return data;
    }
    // Exemplar characters: the letters needed to write the language.
    USet* exemplars = ulocdata_getExemplarSet(uld, nullptr, 0, ULOCDATA_ES_STANDARD, &status);
    if (U_SUCCESS(status)) {
        icu::UnicodeString pattern;
        icu::UnicodeSet::fromUSet(exemplars)->toPattern(pattern, false);
        data.exemplar_characters = showcase::to_utf8(pattern);
        uset_close(exemplars);
    }
    char16_t buffer[16];
    int32_t length = ulocdata_getDelimiter(uld, ULOCDATA_QUOTATION_START, buffer, 16, &status);
    if (U_SUCCESS(status)) data.quotation_start = showcase::to_utf8(buffer, length);
    length = ulocdata_getDelimiter(uld, ULOCDATA_QUOTATION_END, buffer, 16, &status);
    if (U_SUCCESS(status)) data.quotation_end = showcase::to_utf8(buffer, length);
    ulocdata_close(uld);

    status = U_ZERO_ERROR;
    switch (ulocdata_getMeasurementSystem(locale.c_str(), &status)) {
        case UMS_SI: data.measurement_system = "SI (metric)"; break;
        case UMS_US: data.measurement_system = "US"; break;
        case UMS_UK: data.measurement_system = "UK"; break;
        default: data.measurement_system = "?"; break;
    }
    int32_t height = 0, width = 0;
    ulocdata_getPaperSize(locale.c_str(), &height, &width, &status);
    if (U_SUCCESS(status)) {
        data.paper_size = std::to_string(width) + " x " + std::to_string(height) + " mm";
    }

    // Currency of the locale's region (needs a region: "ko" alone has none,
    // so likely subtags are added first).
    status = U_ZERO_ERROR;
    icu::Locale with_region(locale.c_str());
    with_region.addLikelySubtags(status);
    char16_t currency[4] = {};
    ucurr_forLocale(with_region.getName(), currency, 4, &status);
    if (U_SUCCESS(status) && currency[0] != 0) {
        data.currency_code = showcase::to_utf8(currency, 3);
        int32_t name_length = 0;
        const char16_t* name =
            ucurr_getName(currency, locale.c_str(), UCURR_LONG_NAME, nullptr, &name_length, &status);
        if (U_SUCCESS(status)) data.currency_name = showcase::to_utf8(name, name_length);
        data.currency_digits = ucurr_getDefaultFractionDigits(currency, &status);
    }

    status = U_ZERO_ERROR;
    const std::unique_ptr<icu::NumberingSystem> numbering(
        icu::NumberingSystem::createInstance(icu::Locale(locale.c_str()), status));
    if (U_SUCCESS(status) && numbering != nullptr) {
        data.numbering_system = numbering->getName();
        if (!numbering->isAlgorithmic()) {
            data.numbering_digits = showcase::to_utf8(numbering->getDescription());
        }
    }
    return data;
}

std::vector<std::string> available_locales() {
    std::vector<std::string> names;
    int32_t count = 0;
    const icu::Locale* locales = icu::Locale::getAvailableLocales(count);
    for (int32_t i = 0; i < count; ++i) {
        names.emplace_back(locales[i].getName());
    }
    return names;
}

}  // namespace demo
