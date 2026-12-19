// Transliteration.
//
// Headers:   <unicode/translit.h>
// Library:   ICU::i18n
// Shows:     listing the built-in transliterator ids, script conversion
//            ("Hangul-Latin", "Any-Latin; Latin-ASCII"), compound ids with
//            filters ("NFD; [:Nonspacing Mark:] Remove; NFC"), inverses,
//            custom rule-based transliterators, display names.
// Guide:     https://unicode-org.github.io/icu/userguide/transforms/general/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace demo {


std::vector<std::string> transliterator_ids();

// id: "Any-Latin", "Latin-Katakana", "Any-Hex/Unicode", "Any-Name",
// "NFD; [:Mn:] Remove; NFC", "[:Latin:] Upper" ...
std::string transliterate(std::string_view text, const std::string& id, bool inverse, std::string& error);

// rules: transliterator rule syntax, e.g.  "a > b; sch > ʃ; ([aeiou]) \\- > $1;"
std::string transliterate_with_rules(std::string_view text, std::string_view rules, std::string& error);

std::string transliterator_display_name(const std::string& id, const std::string& display_locale);

}  // namespace demo
