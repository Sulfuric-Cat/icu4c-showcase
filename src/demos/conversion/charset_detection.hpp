// Charset detection with ucsdet.
//
// Headers:   <unicode/ucsdet.h>
// Library:   ICU::i18n
// Shows:     ucsdet_detectAll: guesses the charset (and for some charsets
//            the language) of a byte sequence, with a confidence 0..100.
//            Detection is statistical: short inputs give poor guesses.
// Guide:     https://unicode-org.github.io/icu/userguide/conversion/detection.html
#pragma once

#include <string>
#include <string_view>
#include <vector>

namespace demo {

struct CharsetMatch {
    std::string name;       // e.g. "windows-1252"
    std::string language;   // ISO 639 code, may be empty
    int confidence = 0;     // 0..100
};

std::vector<CharsetMatch> detect_charset(std::string_view bytes, std::string& error);

}  // namespace demo
