// Internationalized domain names, StringPrep and spoof detection.
//
// Headers:   <unicode/idna.h>, <unicode/uidna.h>, <unicode/usprep.h>,
//            <unicode/uspoof.h>
// Library:   ICU::uc (IDNA, usprep), ICU::i18n (uspoof)
// Shows:     IDNA per UTS #46: nameToASCII (Punycode "xn--" labels) and
//            nameToUnicode with the processing options and the detailed
//            error flags; StringPrep profiles (RFC 3491 Nameprep, RFC 4013
//            SASLprep, ...); SpoofChecker (UTS #39): restriction level,
//            mixed-script and invisible-character checks, confusable
//            detection between two strings, and the "skeleton" used for it.
// Guide:     https://unicode-org.github.io/icu/userguide/strings/stringprep.html
//            https://unicode-org.github.io/icu/userguide/transforms/security.html
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace demo {

struct IdnaOptions {
    bool nontransitional = true;    // UTS #46 nontransitional processing (keeps ß, ς, ZWJ/ZWNJ)
    bool use_std3_rules = true;     // only letters, digits, hyphen in ASCII labels
    bool check_bidi = true;         // RFC 5893 bidi rule
    bool check_contextj = true;     // RFC 5892 rules for ZWJ / ZWNJ
};

struct IdnaResult {
    std::string output;
    std::vector<std::string> errors;        // empty = valid
    bool transitional_different = false;    // result depends on transitional vs nontransitional
    std::string error;                      // API failure (not a domain name problem)
};

IdnaResult idna_to_ascii(std::string_view name, const IdnaOptions& options);
IdnaResult idna_to_unicode(std::string_view name, const IdnaOptions& options);

// profile: "nameprep" (RFC 3491), "saslprep" (RFC 4013), "nodeprep" (RFC 3920),
// "resourceprep" (RFC 3920), "ldap" (RFC 4518).
std::string stringprep(std::string_view text, const std::string& profile, std::string& error);

struct SpoofResult {
    std::vector<std::string> failed_checks;     // empty = nothing suspicious
    std::string restriction_level;              // "ASCII", "Single Script", ..., "Unrestricted"
    std::string skeleton;                       // confusable-equivalence class representative
    std::string error;
};

// Is this identifier suspicious on its own?
SpoofResult spoof_check(std::string_view identifier);

// Could the two strings be mistaken for each other? Returns the kinds of
// confusability found ("single-script", "mixed-script", "whole-script");
// empty if they are not confusable.
std::vector<std::string> confusable(std::string_view a, std::string_view b, std::string& error);

}  // namespace demo
