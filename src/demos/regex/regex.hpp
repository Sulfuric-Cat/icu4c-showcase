// Regular expressions.
//
// Headers:   <unicode/regex.h>
// Library:   ICU::i18n
// Shows:     RegexPattern / RegexMatcher with Unicode properties and set
//            expressions in patterns (\p{Script=Hangul}, [\p{L}--\p{Latin}]),
//            flags, capture groups (numbered and named), a time limit against
//            runaway backtracking, replaceAll with $1 / ${name} references,
//            split.
// Guide:     https://unicode-org.github.io/icu/userguide/strings/regexp.html
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace demo {

struct RegexFlags {
    bool case_insensitive = false;  // UREGEX_CASE_INSENSITIVE (full Unicode case folding)
    bool comments = false;          // UREGEX_COMMENTS: whitespace and #comments in the pattern
    bool dot_all = false;           // UREGEX_DOTALL: . matches line terminators
    bool multiline = false;         // UREGEX_MULTILINE: ^ $ match at every line
    bool unicode_words = false;     // UREGEX_UWORD: \b uses UAX #29 word boundaries
};

struct RegexMatch {
    int32_t start = 0, end = 0;         // UTF-16 indexes
    std::vector<std::string> groups;    // groups[0] is the whole match
};

std::vector<RegexMatch> regex_find_all(std::string_view pattern, std::string_view text, const RegexFlags& flags,
                                       std::string& error);

std::string regex_replace_all(std::string_view pattern, std::string_view text, std::string_view replacement,
                              const RegexFlags& flags, std::string& error);

std::vector<std::string> regex_split(std::string_view pattern, std::string_view text, std::string& error);

}  // namespace demo
