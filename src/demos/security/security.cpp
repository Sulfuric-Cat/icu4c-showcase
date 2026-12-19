#include "demos/security/security.hpp"

#include <memory>

#include <unicode/idna.h>
#include <unicode/parseerr.h>
#include <unicode/uidna.h>
#include <unicode/unistr.h>
#include <unicode/usprep.h>
#include <unicode/uspoof.h>

#include "common/icu_text.hpp"

namespace demo {

static uint32_t idna_flags(const IdnaOptions& options) {
    // Start from 0, not UIDNA_DEFAULT: since ICU 76 UIDNA_DEFAULT is 0x30,
    // i.e. it already contains both NONTRANSITIONAL flags (UTS #46 deprecated
    // transitional processing). Transitional processing now has to be asked
    // for by leaving those two bits out explicitly.
    uint32_t flags = 0;
    if (options.nontransitional) flags |= UIDNA_NONTRANSITIONAL_TO_ASCII | UIDNA_NONTRANSITIONAL_TO_UNICODE;
    if (options.use_std3_rules) flags |= UIDNA_USE_STD3_RULES;
    if (options.check_bidi) flags |= UIDNA_CHECK_BIDI;
    if (options.check_contextj) flags |= UIDNA_CHECK_CONTEXTJ;
    return flags;
}

// IDNA never fails with a UErrorCode for a bad domain name. It returns a
// best-effort result and sets bits in IDNAInfo instead.
static std::vector<std::string> idna_errors(uint32_t errors) {
    static const struct { uint32_t bit; const char* text; } table[] = {
        {UIDNA_ERROR_EMPTY_LABEL, "empty label"},
        {UIDNA_ERROR_LABEL_TOO_LONG, "label longer than 63 bytes"},
        {UIDNA_ERROR_DOMAIN_NAME_TOO_LONG, "domain name longer than 255 bytes"},
        {UIDNA_ERROR_LEADING_HYPHEN, "label starts with a hyphen"},
        {UIDNA_ERROR_TRAILING_HYPHEN, "label ends with a hyphen"},
        {UIDNA_ERROR_HYPHEN_3_4, "hyphens in positions 3 and 4"},
        {UIDNA_ERROR_LEADING_COMBINING_MARK, "label starts with a combining mark"},
        {UIDNA_ERROR_DISALLOWED, "disallowed character"},
        {UIDNA_ERROR_PUNYCODE, "invalid Punycode"},
        {UIDNA_ERROR_LABEL_HAS_DOT, "label contains a dot"},
        {UIDNA_ERROR_INVALID_ACE_LABEL, "xn-- label does not round-trip"},
        {UIDNA_ERROR_BIDI, "violates the bidi rule"},
        {UIDNA_ERROR_CONTEXTJ, "ZWJ / ZWNJ not allowed in this context"},
    };
    std::vector<std::string> result;
    for (const auto& entry : table) {
        if (errors & entry.bit) result.emplace_back(entry.text);
    }
    return result;
}

static IdnaResult run_idna(std::string_view name, const IdnaOptions& options, bool to_ascii) {
    IdnaResult result;
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::IDNA> idna(icu::IDNA::createUTS46Instance(idna_flags(options), status));
    if (U_FAILURE(status) || idna == nullptr) {
        result.error = showcase::error_name(status);
        return result;
    }
    icu::UnicodeString output;
    icu::IDNAInfo info;
    if (to_ascii) {
        idna->nameToASCII(showcase::from_utf8(name), output, info, status);
    } else {
        idna->nameToUnicode(showcase::from_utf8(name), output, info, status);
    }
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    result.output = showcase::to_utf8(output);
    result.errors = idna_errors(info.getErrors());
    result.transitional_different = info.isTransitionalDifferent();
    return result;
}

IdnaResult idna_to_ascii(std::string_view name, const IdnaOptions& options) {
    return run_idna(name, options, true);
}

IdnaResult idna_to_unicode(std::string_view name, const IdnaOptions& options) {
    return run_idna(name, options, false);
}

std::string stringprep(std::string_view text, const std::string& profile, std::string& error) {
    error.clear();
    UStringPrepProfileType type = USPREP_RFC3491_NAMEPREP;
    if (profile == "saslprep") type = USPREP_RFC4013_SASLPREP;
    else if (profile == "nodeprep") type = USPREP_RFC3920_NODEPREP;
    else if (profile == "resourceprep") type = USPREP_RFC3920_RESOURCEPREP;
    else if (profile == "ldap") type = USPREP_RFC4518_LDAP;

    UErrorCode status = U_ZERO_ERROR;
    UStringPrepProfile* prep = usprep_openByType(type, &status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    const icu::UnicodeString source = showcase::from_utf8(text);
    icu::UnicodeString result;
    const int32_t capacity = source.length() * 4 + 16;
    char16_t* buffer = result.getBuffer(capacity);
    UParseError parse_error;
    // Maps (case folding, removing soft hyphens ...), normalizes, then
    // rejects prohibited characters with U_STRINGPREP_PROHIBITED_ERROR.
    const int32_t length = usprep_prepare(prep, source.getBuffer(), source.length(), buffer, capacity,
                                          USPREP_DEFAULT, &parse_error, &status);
    result.releaseBuffer(U_SUCCESS(status) ? length : 0);
    usprep_close(prep);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(result);
}

static const char* restriction_level_name(URestrictionLevel level) {
    switch (level) {
        case USPOOF_ASCII: return "ASCII";
        case USPOOF_SINGLE_SCRIPT_RESTRICTIVE: return "Single Script";
        case USPOOF_HIGHLY_RESTRICTIVE: return "Highly Restrictive";
        case USPOOF_MODERATELY_RESTRICTIVE: return "Moderately Restrictive";
        case USPOOF_MINIMALLY_RESTRICTIVE: return "Minimally Restrictive";
        case USPOOF_UNRESTRICTIVE: return "Unrestricted";
        default: return "?";
    }
}

SpoofResult spoof_check(std::string_view identifier) {
    SpoofResult result;
    UErrorCode status = U_ZERO_ERROR;
    USpoofChecker* checker = uspoof_open(&status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    // USPOOF_AUX_INFO makes the result carry the restriction level; the
    // level set here is the strictest one that still passes.
    uspoof_setChecks(checker, USPOOF_ALL_CHECKS | USPOOF_AUX_INFO, &status);
    uspoof_setRestrictionLevel(checker, USPOOF_MODERATELY_RESTRICTIVE);

    USpoofCheckResult* check_result = uspoof_openCheckResult(&status);
    const int32_t failed = uspoof_check2UTF8(checker, identifier.data(), static_cast<int32_t>(identifier.size()),
                                             check_result, &status);
    if (U_SUCCESS(status)) {
        if (failed & USPOOF_RESTRICTION_LEVEL) result.failed_checks.emplace_back("exceeds the restriction level");
        if (failed & USPOOF_INVISIBLE) result.failed_checks.emplace_back("invisible characters");
        if (failed & USPOOF_MIXED_NUMBERS) result.failed_checks.emplace_back("digits from different numbering systems");
        if (failed & USPOOF_HIDDEN_OVERLAY) result.failed_checks.emplace_back("hidden overlay (e.g. i + combining dot)");
        if (failed & USPOOF_CHAR_LIMIT) result.failed_checks.emplace_back("characters outside the allowed set");
        result.restriction_level = restriction_level_name(uspoof_getCheckResultRestrictionLevel(check_result, &status));
    }
    uspoof_closeCheckResult(check_result);

    // Skeleton: two strings are confusable exactly when their skeletons are
    // equal (UTS #39). Useful as a lookup key for "is this name taken?".
    char skeleton[512];
    status = U_ZERO_ERROR;
    const int32_t length = uspoof_getSkeletonUTF8(checker, 0, identifier.data(), static_cast<int32_t>(identifier.size()),
                                                  skeleton, sizeof(skeleton), &status);
    if (U_SUCCESS(status)) {
        result.skeleton.assign(skeleton, static_cast<size_t>(length));
    }
    uspoof_close(checker);
    return result;
}

std::vector<std::string> confusable(std::string_view a, std::string_view b, std::string& error) {
    error.clear();
    std::vector<std::string> kinds;
    UErrorCode status = U_ZERO_ERROR;
    USpoofChecker* checker = uspoof_open(&status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return kinds;
    }
    const int32_t result = uspoof_areConfusableUTF8(checker, a.data(), static_cast<int32_t>(a.size()), b.data(),
                                                    static_cast<int32_t>(b.size()), &status);
    uspoof_close(checker);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return kinds;
    }
    if (result & USPOOF_SINGLE_SCRIPT_CONFUSABLE) kinds.emplace_back("single-script");
    if (result & USPOOF_MIXED_SCRIPT_CONFUSABLE) kinds.emplace_back("mixed-script");
    if (result & USPOOF_WHOLE_SCRIPT_CONFUSABLE) kinds.emplace_back("whole-script");
    return kinds;
}

}  // namespace demo
