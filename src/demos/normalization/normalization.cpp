#include "demos/normalization/normalization.hpp"

#include <unicode/caniter.h>
#include <unicode/normalizer2.h>
#include <unicode/uniset.h>
#include <unicode/unistr.h>
#include <unicode/unorm2.h>
#include <unicode/utf16.h>

#include "common/icu_text.hpp"

namespace demo {

const char* form_name(NormalizationForm form) {
    switch (form) {
        case NormalizationForm::NFC: return "NFC";
        case NormalizationForm::NFD: return "NFD";
        case NormalizationForm::NFKC: return "NFKC";
        case NormalizationForm::NFKD: return "NFKD";
        case NormalizationForm::NFKC_Casefold: return "NFKC_Casefold";
    }
    return "";
}

// The instances are singletons owned by ICU: never delete them.
static const icu::Normalizer2* instance(NormalizationForm form, UErrorCode& status) {
    switch (form) {
        case NormalizationForm::NFC: return icu::Normalizer2::getNFCInstance(status);
        case NormalizationForm::NFD: return icu::Normalizer2::getNFDInstance(status);
        case NormalizationForm::NFKC: return icu::Normalizer2::getNFKCInstance(status);
        case NormalizationForm::NFKD: return icu::Normalizer2::getNFKDInstance(status);
        case NormalizationForm::NFKC_Casefold: return icu::Normalizer2::getNFKCCasefoldInstance(status);
    }
    status = U_ILLEGAL_ARGUMENT_ERROR;
    return nullptr;
}

static NormalizationResult run(const icu::Normalizer2& normalizer, std::string_view text) {
    NormalizationResult result;
    UErrorCode status = U_ZERO_ERROR;
    const icu::UnicodeString source = showcase::from_utf8(text);

    result.text = showcase::to_utf8(normalizer.normalize(source, status));

    // quickCheck is a fast test that may answer MAYBE; isNormalized always
    // gives a definite answer.
    switch (normalizer.quickCheck(source, status)) {
        case UNORM_YES: result.quick_check = "YES"; break;
        case UNORM_NO: result.quick_check = "NO"; break;
        default: result.quick_check = "MAYBE"; break;
    }
    result.is_normalized = normalizer.isNormalized(source, status);
    result.span_quick_check_yes = normalizer.spanQuickCheckYes(source, status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
    }
    return result;
}

NormalizationResult normalize(std::string_view text, NormalizationForm form) {
    UErrorCode status = U_ZERO_ERROR;
    const icu::Normalizer2* normalizer = instance(form, status);
    if (U_FAILURE(status)) {
        NormalizationResult result;
        result.error = showcase::error_name(status);
        return result;
    }
    return run(*normalizer, text);
}

NormalizationResult normalize_filtered(std::string_view text, NormalizationForm form,
                                       std::string_view set_pattern) {
    NormalizationResult failure;
    UErrorCode status = U_ZERO_ERROR;
    const icu::Normalizer2* normalizer = instance(form, status);
    icu::UnicodeSet filter(showcase::from_utf8(set_pattern), status);
    if (U_FAILURE(status)) {
        failure.error = showcase::error_name(status);
        return failure;
    }
    filter.freeze();
    // FilteredNormalizer2 keeps references to both arguments.
    const icu::FilteredNormalizer2 filtered(*normalizer, filter);
    return run(filtered, text);
}

std::string decomposition(UChar32 code_point, NormalizationForm form) {
    UErrorCode status = U_ZERO_ERROR;
    const icu::Normalizer2* normalizer = instance(form, status);
    if (U_FAILURE(status)) {
        return {};
    }
    icu::UnicodeString mapping;
    if (!normalizer->getDecomposition(code_point, mapping)) {
        return {};
    }
    std::string out;
    for (int32_t i = 0; i < mapping.length();) {
        const UChar32 c = mapping.char32At(i);
        i += U16_LENGTH(c);
        if (!out.empty()) out += ' ';
        out += showcase::code_point_label(c);
    }
    return out;
}

bool canonically_equivalent(std::string_view a, std::string_view b, bool ignore_case) {
    const icu::UnicodeString ua = showcase::from_utf8(a);
    const icu::UnicodeString ub = showcase::from_utf8(b);
    UErrorCode status = U_ZERO_ERROR;
    const uint32_t options = ignore_case ? U_COMPARE_IGNORE_CASE : 0;
    const int32_t order = unorm_compare(ua.getBuffer(), ua.length(), ub.getBuffer(), ub.length(), options, &status);
    return U_SUCCESS(status) && order == 0;
}

std::vector<std::string> canonical_equivalents(std::string_view text, int32_t max_results) {
    std::vector<std::string> results;
    UErrorCode status = U_ZERO_ERROR;
    icu::CanonicalIterator iterator(showcase::from_utf8(text), status);
    if (U_FAILURE(status)) {
        return results;
    }
    // next() returns a "bogus" string when the iteration is finished.
    for (icu::UnicodeString s = iterator.next();
         !s.isBogus() && static_cast<int32_t>(results.size()) < max_results; s = iterator.next()) {
        results.push_back(showcase::to_utf8(s));
    }
    return results;
}

}  // namespace demo
