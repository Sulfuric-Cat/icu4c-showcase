// Unicode normalization.
//
// Headers:   <unicode/normalizer2.h>, <unicode/unorm2.h>, <unicode/caniter.h>
// Library:   ICU::uc
// Shows:     Normalizer2 instances for NFC / NFD / NFKC / NFKD /
//            NFKC_Casefold, normalize(), quickCheck(), isNormalized(),
//            spanQuickCheckYes(), per-character decomposition,
//            FilteredNormalizer2 (normalize only a subset of characters),
//            unorm_compare (canonical equivalence without normalizing),
//            CanonicalIterator (all canonically equivalent strings).
// Guide:     https://unicode-org.github.io/icu/userguide/transforms/normalization/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <unicode/umachine.h>

namespace demo {

enum class NormalizationForm { NFC, NFD, NFKC, NFKD, NFKC_Casefold };

const char* form_name(NormalizationForm form);

struct NormalizationResult {
    std::string text;
    std::string quick_check;        // "YES", "NO" or "MAYBE"
    bool is_normalized = false;     // exact answer (may normalize internally)
    int32_t span_quick_check_yes = 0;   // UTF-16 length of the prefix known to be normalized
    std::string error;
};

NormalizationResult normalize(std::string_view text, NormalizationForm form);

// Normalize only the characters in `set_pattern` (a UnicodeSet); everything
// else passes through untouched.
NormalizationResult normalize_filtered(std::string_view text, NormalizationForm form,
                                       std::string_view set_pattern);

// Decomposition mapping of one code point under the form's data, e.g.
// U+00E9 -> "U+0065 U+0301". Empty if the character does not decompose.
std::string decomposition(UChar32 code_point, NormalizationForm form);

// Canonically equivalent? (unorm_compare, no intermediate strings)
bool canonically_equivalent(std::string_view a, std::string_view b, bool ignore_case);

// Every string canonically equivalent to the input (up to max_results).
std::vector<std::string> canonical_equivalents(std::string_view text, int32_t max_results);

}  // namespace demo
