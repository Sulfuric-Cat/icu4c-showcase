// Text boundary analysis (UAX #29 segmentation, UAX #14 line breaking).
//
// Headers:   <unicode/brkiter.h>, <unicode/rbbi.h>, <unicode/filteredbrk.h>
// Library:   ICU::uc (the dictionaries and rules are in ICU::data)
// Shows:     character (grapheme cluster), word, line and sentence break
//            iterators; rule status tags (is this "word" letters, a number,
//            ideographs ...); dictionary-based word breaking for scripts
//            written without spaces (Thai, Khmer, Lao, Burmese, CJK);
//            line-break tailoring through locale keywords (lb=strict/loose,
//            lw=keepall/phrase); custom RuleBasedBreakIterator rules;
//            sentence breaking with abbreviation suppression
//            (FilteredBreakIteratorBuilder or the ss=standard keyword).
// Guide:     https://unicode-org.github.io/icu/userguide/boundaryanalysis/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace demo {

enum class BreakKind { Character, Word, Line, Sentence };

struct Segment {
    int32_t start = 0;      // UTF-16 index
    int32_t limit = 0;
    std::string text;
    int32_t rule_status = 0;
    std::string status;     // "letter", "number", "kana", "ideographic", "none", "soft", "hard", ...
};

// locale: ICU locale id, optionally with keywords, e.g. "ja@lb=strict",
// "ja@lw=phrase", "en@ss=standard".
std::vector<Segment> segments(std::string_view text, BreakKind kind, const std::string& locale, std::string& error);

// Segments produced by custom break rules (RBBI rule syntax).
std::vector<Segment> custom_rule_segments(std::string_view text, std::string_view rules, std::string& error);

// Sentences with extra abbreviations after which "." must not break.
std::vector<Segment> sentences_with_suppressions(std::string_view text, const std::string& locale,
                                                 const std::vector<std::string>& abbreviations, std::string& error);

}  // namespace demo
