// Charset conversion with ucnv.
//
// Headers:   <unicode/ucnv.h>, <unicode/ucnv_err.h>, <unicode/ucnvsel.h>
// Library:   ICU::uc (converter tables are in ICU::data)
// Shows:     listing converters and their aliases, converting Unicode to and
//            from legacy codepages and the compression schemes SCSU and
//            BOCU-1, error callbacks (stop / skip / substitute / escape) for
//            unmappable or malformed input, fallback mappings, Unicode
//            signature (BOM) detection, and UConverterSelector (which of
//            these charsets can encode this text?).
// Guide:     https://unicode-org.github.io/icu/userguide/conversion/converters.html
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace demo {

struct ConverterInfo {
    std::string canonical_name;         // ICU's name, e.g. "ibm-943_P15A-2003"
    std::string mime_name;              // "Shift_JIS" (empty if none)
    std::vector<std::string> aliases;
    int min_bytes_per_char = 0;
    int max_bytes_per_char = 0;
    std::string error;
};

// All converter names ICU can open (ucnv_countAvailable / getAvailableName).
std::vector<std::string> available_converters();

ConverterInfo describe_converter(const std::string& name);

enum class ConversionErrorAction { Stop, Skip, Substitute, EscapeXml, EscapeC };

struct ConversionResult {
    std::string bytes;      // encode: the encoded bytes; decode: UTF-8 text
    std::string error;      // empty on success
};

// Unicode (given as UTF-8) -> bytes in `charset`.
// use_fallbacks: allow "best fit" mappings such as fullwidth A -> A.
ConversionResult encode(std::string_view utf8, const std::string& charset, ConversionErrorAction on_error,
                        bool use_fallbacks);

// Bytes in `charset` -> Unicode (returned as UTF-8).
ConversionResult decode(std::string_view bytes, const std::string& charset, ConversionErrorAction on_error);

// "EF BB BF" -> "UTF-8" etc. Empty if the bytes do not start with a signature.
std::string detect_unicode_signature(std::string_view bytes, int32_t& signature_length);

// Which of `candidates` can represent every character of the text?
std::vector<std::string> charsets_able_to_encode(std::string_view utf8, const std::vector<std::string>& candidates,
                                                 std::string& error);

// "48 65 6C" <-> bytes, for showing and entering binary data.
std::string to_hex(std::string_view bytes);
std::string from_hex(std::string_view hex);

}  // namespace demo
