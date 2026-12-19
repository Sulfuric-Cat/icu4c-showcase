#include "demos/collation/collator.hpp"

#include <algorithm>
#include <cstdio>
#include <memory>

#include <unicode/alphaindex.h>
#include <unicode/coleitr.h>
#include <unicode/coll.h>
#include <unicode/locid.h>
#include <unicode/stsearch.h>
#include <unicode/tblcoll.h>
#include <unicode/unistr.h>

#include "common/icu_text.hpp"

namespace demo {

static icu::Collator::ECollationStrength strength_of(int level) {
    switch (level) {
        case 1: return icu::Collator::PRIMARY;      // base letters only
        case 2: return icu::Collator::SECONDARY;    // + accents
        case 3: return icu::Collator::TERTIARY;     // + case and variants (default)
        case 4: return icu::Collator::QUATERNARY;   // + punctuation when "shifted"
        default: return icu::Collator::IDENTICAL;   // + code point tie-break
    }
}

static std::unique_ptr<icu::Collator> make_collator(const CollationOptions& options, UErrorCode& status) {
    std::unique_ptr<icu::Collator> collator;
    if (!options.rules.empty()) {
        // Tailoring rules are applied on top of the root collation, e.g.
        // "&a < b < c" or "&Z < æ <<< Æ".
        collator = std::make_unique<icu::RuleBasedCollator>(showcase::from_utf8(options.rules), status);
    } else {
        collator.reset(icu::Collator::createInstance(icu::Locale::forLanguageTag(options.locale, status), status));
    }
    if (U_FAILURE(status) || collator == nullptr) {
        return nullptr;
    }
    collator->setStrength(strength_of(options.strength));
    collator->setAttribute(UCOL_NUMERIC_COLLATION, options.numeric ? UCOL_ON : UCOL_OFF, status);
    collator->setAttribute(UCOL_CASE_LEVEL, options.case_level ? UCOL_ON : UCOL_OFF, status);
    collator->setAttribute(UCOL_CASE_FIRST,
                           options.case_first == 1 ? UCOL_UPPER_FIRST
                                                   : options.case_first == 2 ? UCOL_LOWER_FIRST : UCOL_OFF,
                           status);
    collator->setAttribute(UCOL_ALTERNATE_HANDLING, options.shifted ? UCOL_SHIFTED : UCOL_NON_IGNORABLE, status);
    collator->setAttribute(UCOL_FRENCH_COLLATION, options.backwards_secondary ? UCOL_ON : UCOL_OFF, status);
    return collator;
}

std::vector<std::string> sort_strings(std::vector<std::string> items, const CollationOptions& options,
                                      std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::Collator> collator = make_collator(options, status);
    if (U_FAILURE(status) || collator == nullptr) {
        error = showcase::error_name(status);
        return items;
    }
    // compareUTF8 works on UTF-8 directly. For large lists, compute sort
    // keys once and sort those instead.
    std::stable_sort(items.begin(), items.end(), [&](const std::string& a, const std::string& b) {
        UErrorCode compare_status = U_ZERO_ERROR;
        return collator->compareUTF8(a, b, compare_status) == UCOL_LESS;
    });
    return items;
}

int compare_strings(std::string_view a, std::string_view b, const CollationOptions& options, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::Collator> collator = make_collator(options, status);
    if (U_FAILURE(status) || collator == nullptr) {
        error = showcase::error_name(status);
        return 0;
    }
    const UCollationResult order = collator->compare(showcase::from_utf8(a), showcase::from_utf8(b), status);
    return order == UCOL_LESS ? -1 : order == UCOL_GREATER ? 1 : 0;
}

std::string sort_key_hex(std::string_view text, const CollationOptions& options, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::Collator> collator = make_collator(options, status);
    if (U_FAILURE(status) || collator == nullptr) {
        error = showcase::error_name(status);
        return {};
    }
    const icu::UnicodeString source = showcase::from_utf8(text);
    // First call with no buffer returns the needed size (including the
    // terminating 00).
    const int32_t size = collator->getSortKey(source, nullptr, 0);
    std::vector<uint8_t> key(static_cast<size_t>(size));
    collator->getSortKey(source, key.data(), size);
    std::string hex;
    char buffer[8];
    for (const uint8_t byte : key) {
        std::snprintf(buffer, sizeof(buffer), "%02X ", byte);
        hex += buffer;
    }
    if (!hex.empty()) hex.pop_back();
    return hex;
}

std::vector<std::string> collation_elements(std::string_view text, const CollationOptions& options,
                                            std::string& error) {
    error.clear();
    std::vector<std::string> elements;
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::Collator> collator = make_collator(options, status);
    // Collation elements are a feature of the rule-based implementation,
    // which is what createInstance returns in practice.
    const icu::RuleBasedCollator* rule_based = dynamic_cast<const icu::RuleBasedCollator*>(collator.get());
    if (U_FAILURE(status) || rule_based == nullptr) {
        error = U_FAILURE(status) ? showcase::error_name(status) : "not a RuleBasedCollator";
        return elements;
    }
    const icu::UnicodeString source = showcase::from_utf8(text);
    const std::unique_ptr<icu::CollationElementIterator> iterator(rule_based->createCollationElementIterator(source));
    for (int32_t element = iterator->next(status);
         U_SUCCESS(status) && element != icu::CollationElementIterator::NULLORDER; element = iterator->next(status)) {
        char buffer[48];
        std::snprintf(buffer, sizeof(buffer), "%04X.%02X.%02X",
                      static_cast<unsigned>(icu::CollationElementIterator::primaryOrder(element)),
                      static_cast<unsigned>(icu::CollationElementIterator::secondaryOrder(element)),
                      static_cast<unsigned>(icu::CollationElementIterator::tertiaryOrder(element)));
        elements.emplace_back(buffer);
    }
    return elements;
}

std::vector<IndexBucket> build_index(const std::vector<std::string>& items, const std::string& locale,
                                     std::string& error) {
    error.clear();
    std::vector<IndexBucket> buckets;
    UErrorCode status = U_ZERO_ERROR;
    icu::AlphabeticIndex index(icu::Locale::forLanguageTag(locale, status), status);
    // Labels for one more language, so that for example a Korean index also
    // has Latin A-Z buckets.
    index.addLabels(icu::Locale::getEnglish(), status);
    for (const std::string& item : items) {
        index.addRecord(showcase::from_utf8(item), nullptr, status);
    }
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return buckets;
    }
    index.resetBucketIterator(status);
    while (index.nextBucket(status) && U_SUCCESS(status)) {
        if (index.getBucketRecordCount() == 0) {
            continue;   // skip empty buckets for a compact display
        }
        IndexBucket bucket;
        bucket.label = showcase::to_utf8(index.getBucketLabel());
        while (index.nextRecord(status) && U_SUCCESS(status)) {
            bucket.items.push_back(showcase::to_utf8(index.getRecordName()));
        }
        buckets.push_back(bucket);
    }
    return buckets;
}

std::vector<SearchMatch> search(std::string_view pattern, std::string_view text, const std::string& locale,
                                int strength, std::string& error) {
    error.clear();
    std::vector<SearchMatch> matches;
    if (pattern.empty()) {
        return matches;
    }
    UErrorCode status = U_ZERO_ERROR;
    const icu::UnicodeString upattern = showcase::from_utf8(pattern);
    const icu::UnicodeString utext = showcase::from_utf8(text);
    icu::StringSearch searcher(upattern, utext, icu::Locale::forLanguageTag(locale, status), nullptr, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return matches;
    }
    // The search uses its own collator; after changing it, reset() is needed.
    searcher.getCollator()->setStrength(strength_of(strength));
    searcher.reset();
    for (int32_t position = searcher.first(status); U_SUCCESS(status) && position != USEARCH_DONE;
         position = searcher.next(status)) {
        SearchMatch match;
        match.start = position;
        match.length = searcher.getMatchedLength();
        match.text = showcase::to_utf8(utext.tempSubString(position, match.length));
        matches.push_back(match);
    }
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
    }
    return matches;
}

}  // namespace demo
