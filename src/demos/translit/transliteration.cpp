#include "demos/translit/transliteration.hpp"

#include <memory>

#include <unicode/locid.h>
#include <unicode/parseerr.h>
#include <unicode/strenum.h>
#include <unicode/translit.h>
#include <unicode/unistr.h>

#include "common/icu_text.hpp"

namespace demo {

std::vector<std::string> transliterator_ids() {
    std::vector<std::string> ids;
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::StringEnumeration> available(icu::Transliterator::getAvailableIDs(status));
    if (U_SUCCESS(status) && available != nullptr) {
        for (const char* id = available->next(nullptr, status); id != nullptr && U_SUCCESS(status);
             id = available->next(nullptr, status)) {
            ids.emplace_back(id);
        }
    }
    return ids;
}

std::string transliterate(std::string_view text, const std::string& id, bool inverse, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    UParseError parse_error;
    // UTRANS_REVERSE asks for the inverse of the id ("Latin-Greek" for
    // "Greek-Latin"); not every transliterator has one.
    const std::unique_ptr<icu::Transliterator> transliterator(icu::Transliterator::createInstance(
        showcase::from_utf8(id), inverse ? UTRANS_REVERSE : UTRANS_FORWARD, parse_error, status));
    if (U_FAILURE(status) || transliterator == nullptr) {
        error = showcase::error_name(status);
        return {};
    }
    icu::UnicodeString result = showcase::from_utf8(text);
    transliterator->transliterate(result);  // in place
    return showcase::to_utf8(result);
}

std::string transliterate_with_rules(std::string_view text, std::string_view rules, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    UParseError parse_error;
    const std::unique_ptr<icu::Transliterator> transliterator(icu::Transliterator::createFromRules(
        icu::UnicodeString(u"Showcase-Custom"), showcase::from_utf8(rules), UTRANS_FORWARD, parse_error, status));
    if (U_FAILURE(status) || transliterator == nullptr) {
        error = showcase::error_name(status) + " at rule line " + std::to_string(parse_error.line) + ", offset " +
                std::to_string(parse_error.offset);
        return {};
    }
    icu::UnicodeString result = showcase::from_utf8(text);
    transliterator->transliterate(result);
    return showcase::to_utf8(result);
}

std::string transliterator_display_name(const std::string& id, const std::string& display_locale) {
    icu::UnicodeString name;
    icu::Transliterator::getDisplayName(showcase::from_utf8(id), icu::Locale(display_locale.c_str()), name);
    return showcase::to_utf8(name);
}

}  // namespace demo
