// ICU's compact lookup structures, and version information.
//
// Headers:   <unicode/bytestrie.h>, <unicode/bytestriebuilder.h>,
//            <unicode/ucharstrie.h>, <unicode/ucharstriebuilder.h>,
//            <unicode/ucptrie.h>, <unicode/umutablecptrie.h>,
//            <unicode/uversion.h>, <unicode/ulocdata.h>, <unicode/timezone.h>
// Library:   ICU::uc (tries), ICU::i18n (CLDR / tzdata / UCA versions)
// Shows:     BytesTrie / UCharsTrie: string -> int maps that are walked one
//            unit at a time (prefix lookups, incremental matching), built
//            with their builder classes; UCPTrie: an immutable code point ->
//            value map built from a UMutableCPTrie, with range queries;
//            and where to read the ICU, Unicode, CLDR, tzdata and UCA
//            versions at run time.
// Guide:     https://unicode-org.github.io/icu/userguide/icu_data/
//            (design docs: https://icu.unicode.org/design/struct)
#pragma once

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include <unicode/umachine.h>

namespace demo {

struct TrieEntry {
    std::string key;
    int32_t value = 0;
};

struct TrieStep {
    std::string consumed;   // input consumed so far
    std::string result;     // "no match", "no value (prefix of a key)", "value N, more keys follow", "final value N"
};

struct TrieLookup {
    std::vector<TrieStep> steps;            // one per input unit
    std::vector<TrieEntry> prefix_matches;  // keys that are prefixes of the input
    std::vector<TrieEntry> all_entries;     // the trie's contents in trie order (iterator)
    int32_t serialized_size = 0;            // bytes (BytesTrie) or UChars (UCharsTrie)
    std::string error;
};

// BytesTrie over the UTF-8 bytes of the keys.
TrieLookup bytes_trie_lookup(const std::vector<TrieEntry>& entries, const std::string& input);

// UCharsTrie over the UTF-16 units of the keys.
TrieLookup uchars_trie_lookup(const std::vector<TrieEntry>& entries, const std::string& input);

struct CodePointRange {
    UChar32 start = 0, end = 0;
    uint32_t value = 0;
};

struct CodePointTrieResult {
    std::vector<CodePointRange> ranges;     // maximal ranges of equal value (ucptrie_getRange)
    uint32_t lookup_value = 0;              // value of `lookup`
    int32_t serialized_size = 0;            // bytes
    std::string error;
};

// Builds a trie with `initial_value` everywhere and the given ranges set,
// then reads it back.
CodePointTrieResult code_point_trie(const std::vector<CodePointRange>& ranges, uint32_t initial_value,
                                    UChar32 lookup);

// {"ICU", "79.1"}, {"Unicode", "18.0"}, {"CLDR", "49"}, {"tzdata", "2026e"}, ...
std::vector<std::pair<std::string, std::string>> version_info();

}  // namespace demo
