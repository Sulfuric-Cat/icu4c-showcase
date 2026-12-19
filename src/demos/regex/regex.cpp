#include "demos/regex/regex.hpp"

#include <memory>

#include <unicode/parseerr.h>
#include <unicode/regex.h>
#include <unicode/unistr.h>

#include "common/icu_text.hpp"

namespace demo {

static uint32_t regex_flags(const RegexFlags& flags) {
    uint32_t value = 0;
    if (flags.case_insensitive) value |= UREGEX_CASE_INSENSITIVE;
    if (flags.comments) value |= UREGEX_COMMENTS;
    if (flags.dot_all) value |= UREGEX_DOTALL;
    if (flags.multiline) value |= UREGEX_MULTILINE;
    if (flags.unicode_words) value |= UREGEX_UWORD;
    return value;
}

std::vector<RegexMatch> regex_find_all(std::string_view pattern, std::string_view text, const RegexFlags& flags,
                                       std::string& error) {
    error.clear();
    std::vector<RegexMatch> matches;
    UErrorCode status = U_ZERO_ERROR;
    UParseError parse_error;
    // Compile once; a RegexPattern is immutable and can be shared.
    const std::unique_ptr<icu::RegexPattern> compiled(
        icu::RegexPattern::compile(showcase::from_utf8(pattern), regex_flags(flags), parse_error, status));
    if (U_FAILURE(status) || compiled == nullptr) {
        error = showcase::error_name(status) + " at offset " + std::to_string(parse_error.offset);
        return matches;
    }
    // The matcher refers to the input string: `input` must outlive it.
    const icu::UnicodeString input = showcase::from_utf8(text);
    const std::unique_ptr<icu::RegexMatcher> matcher(compiled->matcher(input, status));
    if (U_FAILURE(status) || matcher == nullptr) {
        error = showcase::error_name(status);
        return matches;
    }
    // Guard against catastrophic backtracking: give up after roughly a second.
    matcher->setTimeLimit(1000, status);
    while (matcher->find(status) && U_SUCCESS(status) && matches.size() < 200) {
        RegexMatch match;
        match.start = matcher->start(status);
        match.end = matcher->end(status);
        for (int32_t group = 0; group <= matcher->groupCount(); ++group) {
            match.groups.push_back(showcase::to_utf8(matcher->group(group, status)));
        }
        matches.push_back(match);
    }
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
    }
    return matches;
}

std::string regex_replace_all(std::string_view pattern, std::string_view text, std::string_view replacement,
                              const RegexFlags& flags, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const icu::UnicodeString input = showcase::from_utf8(text);
    icu::RegexMatcher matcher(showcase::from_utf8(pattern), input, regex_flags(flags), status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    // The replacement may refer to groups: $1, ${name}.
    const icu::UnicodeString result = matcher.replaceAll(showcase::from_utf8(replacement), status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(result);
}

std::vector<std::string> regex_split(std::string_view pattern, std::string_view text, std::string& error) {
    error.clear();
    std::vector<std::string> parts;
    UErrorCode status = U_ZERO_ERROR;
    const icu::UnicodeString input = showcase::from_utf8(text);
    icu::RegexMatcher matcher(showcase::from_utf8(pattern), 0, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return parts;
    }
    // split() fills a caller-provided array; if there are more fields than
    // slots, the last slot receives the unsplit remainder.
    const int32_t capacity = 64;
    std::vector<icu::UnicodeString> fields(static_cast<size_t>(capacity));
    const int32_t count = matcher.split(input, fields.data(), capacity, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return parts;
    }
    for (int32_t i = 0; i < count; ++i) {
        parts.push_back(showcase::to_utf8(fields[static_cast<size_t>(i)]));
    }
    return parts;
}

}  // namespace demo
