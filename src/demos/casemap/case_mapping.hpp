// Case mapping and case folding.
//
// Headers:   <unicode/casemap.h>, <unicode/edits.h>, <unicode/ucasemap.h>,
//            <unicode/stringoptions.h>
// Library:   ICU::uc
// Shows:     icu::CaseMap (toUpper / toLower / toTitle / fold) with locale
//            tailoring (Turkish dotted I, Lithuanian dot retention, Greek
//            accent removal in uppercase, Dutch IJ titlecasing), titlecase
//            options, icu::Edits (which parts of the string changed),
//            ucasemap_utf8ToUpper (UTF-8 in, UTF-8 out, no UTF-16 buffer),
//            case-insensitive comparison.
// Guide:     https://unicode-org.github.io/icu/userguide/transforms/casemappings.html
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace demo {

enum class CaseOperation { Upper, Lower, Title, Fold };

struct TitleOptions {
    bool no_lowercase = false;          // U_TITLECASE_NO_LOWERCASE: leave the rest of each word alone
    bool no_break_adjustment = false;   // U_TITLECASE_NO_BREAK_ADJUSTMENT: titlecase exactly at the word start
    bool whole_string = false;          // U_TITLECASE_WHOLE_STRING: only the first letter of the string
    bool sentences = false;             // U_TITLECASE_SENTENCES: first letter of each sentence
};

// One step of the edit script: a span that was copied or replaced.
// Indexes are UTF-16 code units in the source / result.
struct CaseEdit {
    bool changed = false;
    int32_t source_index = 0, source_length = 0;
    int32_t result_index = 0, result_length = 0;
    std::string source_text, result_text;
};

struct CaseResult {
    std::string text;
    std::vector<CaseEdit> edits;    // only the changed spans
    std::string error;              // empty on success
};

// locale: BCP 47 or ICU id ("tr", "lt", "el", "nl", ""). Ignored for Fold,
// where `turkic` selects U_FOLD_CASE_EXCLUDE_SPECIAL_I.
CaseResult map_case(std::string_view text, CaseOperation operation, const std::string& locale,
                    const TitleOptions& title_options = {}, bool turkic = false);

// The same mapping on UTF-8 directly (ucasemap_utf8ToUpper).
std::string to_upper_utf8(std::string_view text, const std::string& locale, std::string& error);

// Equal after default case folding? ("Straße" vs "STRASSE" -> true)
bool equals_ignoring_case(std::string_view a, std::string_view b);

}  // namespace demo
