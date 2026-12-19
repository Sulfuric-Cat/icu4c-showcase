// Collation: language-sensitive comparison and sorting.
//
// Headers:   <unicode/coll.h>, <unicode/tblcoll.h>, <unicode/coleitr.h>,
//            <unicode/alphaindex.h>, <unicode/stsearch.h>
// Library:   ICU::i18n
// Shows:     Collator for a locale (incl. -u-co- variants such as phonebook
//            or pinyin), strength levels, attributes (numeric ordering, case
//            level, case first, shifted punctuation, backwards accents),
//            custom tailoring rules (RuleBasedCollator), sort keys,
//            collation elements (the weights behind a comparison),
//            AlphabeticIndex (A-Z style index buckets for any language) and
//            StringSearch (collation-aware find).
// Guide:     https://unicode-org.github.io/icu/userguide/collation/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace demo {

struct CollationOptions {
    std::string locale = "en";      // "de-u-co-phonebk", "zh-u-co-stroke", "sv" ...
    int strength = 3;               // 1 primary .. 4 quaternary, 5 identical
    bool numeric = false;           // "item 10" after "item 9"
    bool case_level = false;
    int case_first = 0;             // 0 off, 1 upper first, 2 lower first
    bool shifted = false;           // ignore spaces and punctuation below quaternary level
    bool backwards_secondary = false;   // accents compared from the end (Canadian French)
    std::string rules;              // non-empty: build a RuleBasedCollator from these rules instead
};

// Sorts a copy of `items`.
std::vector<std::string> sort_strings(std::vector<std::string> items, const CollationOptions& options,
                                      std::string& error);

// -1, 0, +1.
int compare_strings(std::string_view a, std::string_view b, const CollationOptions& options, std::string& error);

// The sort key as hex bytes. Comparing sort keys with memcmp gives the same
// order as compare(); useful as a database index.
std::string sort_key_hex(std::string_view text, const CollationOptions& options, std::string& error);

// Collation elements "primary.secondary.tertiary" for each step through the
// string.
std::vector<std::string> collation_elements(std::string_view text, const CollationOptions& options,
                                            std::string& error);

// --- AlphabeticIndex -----------------------------------------------------------

struct IndexBucket {
    std::string label;                  // "A", "ㄱ", "…" for under/overflow
    std::vector<std::string> items;
};

std::vector<IndexBucket> build_index(const std::vector<std::string>& items, const std::string& locale,
                                     std::string& error);

// --- StringSearch ----------------------------------------------------------------

struct SearchMatch {
    int32_t start = 0;      // UTF-16 index
    int32_t length = 0;
    std::string text;
};

// strength 1 finds "resume" in "Résumé"; strength 3 does not.
std::vector<SearchMatch> search(std::string_view pattern, std::string_view text, const std::string& locale,
                                int strength, std::string& error);

}  // namespace demo
