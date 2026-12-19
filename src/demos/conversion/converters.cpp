#include "demos/conversion/converters.hpp"

#include <cstdio>

#include <unicode/ucnv.h>
#include <unicode/ucnv_err.h>
#include <unicode/ucnvsel.h>
#include <unicode/uenum.h>
#include <unicode/unistr.h>

#include "common/icu_text.hpp"

namespace demo {

std::vector<std::string> available_converters() {
    std::vector<std::string> names;
    const int32_t count = ucnv_countAvailable();
    names.reserve(static_cast<size_t>(count));
    for (int32_t i = 0; i < count; ++i) {
        names.emplace_back(ucnv_getAvailableName(i));
    }
    return names;
}

ConverterInfo describe_converter(const std::string& name) {
    ConverterInfo info;
    UErrorCode status = U_ZERO_ERROR;
    UConverter* converter = ucnv_open(name.c_str(), &status);
    if (U_FAILURE(status)) {
        info.error = showcase::error_name(status);
        return info;
    }
    info.canonical_name = ucnv_getName(converter, &status);
    info.min_bytes_per_char = ucnv_getMinCharSize(converter);
    info.max_bytes_per_char = ucnv_getMaxCharSize(converter);
    ucnv_close(converter);

    // The name this charset has in a given standard ("MIME", "IANA", ...).
    const char* mime = ucnv_getStandardName(info.canonical_name.c_str(), "MIME", &status);
    if (mime != nullptr) {
        info.mime_name = mime;
    }
    const uint16_t alias_count = ucnv_countAliases(info.canonical_name.c_str(), &status);
    for (uint16_t i = 0; i < alias_count && U_SUCCESS(status); ++i) {
        info.aliases.emplace_back(ucnv_getAlias(info.canonical_name.c_str(), i, &status));
    }
    return info;
}

// What to do with a character the target charset cannot represent.
static void set_from_unicode_callback(UConverter* converter, ConversionErrorAction action, UErrorCode& status) {
    switch (action) {
        case ConversionErrorAction::Stop:
            ucnv_setFromUCallBack(converter, UCNV_FROM_U_CALLBACK_STOP, nullptr, nullptr, nullptr, &status);
            break;
        case ConversionErrorAction::Skip:
            ucnv_setFromUCallBack(converter, UCNV_FROM_U_CALLBACK_SKIP, nullptr, nullptr, nullptr, &status);
            break;
        case ConversionErrorAction::Substitute:     // the charset's substitution character, often '?'
            ucnv_setFromUCallBack(converter, UCNV_FROM_U_CALLBACK_SUBSTITUTE, nullptr, nullptr, nullptr, &status);
            break;
        case ConversionErrorAction::EscapeXml:      // &#x1F600;
            ucnv_setFromUCallBack(converter, UCNV_FROM_U_CALLBACK_ESCAPE, UCNV_ESCAPE_XML_HEX, nullptr, nullptr,
                                  &status);
            break;
        case ConversionErrorAction::EscapeC:        // \U0001F600
            ucnv_setFromUCallBack(converter, UCNV_FROM_U_CALLBACK_ESCAPE, UCNV_ESCAPE_C, nullptr, nullptr, &status);
            break;
    }
}

// What to do with bytes that are not valid in the source charset.
static void set_to_unicode_callback(UConverter* converter, ConversionErrorAction action, UErrorCode& status) {
    switch (action) {
        case ConversionErrorAction::Stop:
            ucnv_setToUCallBack(converter, UCNV_TO_U_CALLBACK_STOP, nullptr, nullptr, nullptr, &status);
            break;
        case ConversionErrorAction::Skip:
            ucnv_setToUCallBack(converter, UCNV_TO_U_CALLBACK_SKIP, nullptr, nullptr, nullptr, &status);
            break;
        case ConversionErrorAction::Substitute:     // U+FFFD
            ucnv_setToUCallBack(converter, UCNV_TO_U_CALLBACK_SUBSTITUTE, nullptr, nullptr, nullptr, &status);
            break;
        case ConversionErrorAction::EscapeXml:      // &#xNN; for the offending bytes
            ucnv_setToUCallBack(converter, UCNV_TO_U_CALLBACK_ESCAPE, UCNV_ESCAPE_XML_HEX, nullptr, nullptr, &status);
            break;
        case ConversionErrorAction::EscapeC:        // \xNN
            ucnv_setToUCallBack(converter, UCNV_TO_U_CALLBACK_ESCAPE, UCNV_ESCAPE_C, nullptr, nullptr, &status);
            break;
    }
}

ConversionResult encode(std::string_view utf8, const std::string& charset, ConversionErrorAction on_error,
                        bool use_fallbacks) {
    ConversionResult result;
    UErrorCode status = U_ZERO_ERROR;
    UConverter* converter = ucnv_open(charset.c_str(), &status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    set_from_unicode_callback(converter, on_error, status);
    ucnv_setFallback(converter, use_fallbacks);

    const icu::UnicodeString source = showcase::from_utf8(utf8);
    // UCNV_GET_MAX_BYTES_FOR_STRING is the documented worst case; escape
    // callbacks can exceed it, so the buffer gets extra room.
    const int32_t capacity = UCNV_GET_MAX_BYTES_FOR_STRING(source.length(), ucnv_getMaxCharSize(converter)) +
                             source.length() * 10 + 16;
    result.bytes.resize(static_cast<size_t>(capacity));
    const int32_t length =
        ucnv_fromUChars(converter, result.bytes.data(), capacity, source.getBuffer(), source.length(), &status);
    ucnv_close(converter);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        result.bytes.clear();
        return result;
    }
    result.bytes.resize(static_cast<size_t>(length));
    return result;
}

ConversionResult decode(std::string_view bytes, const std::string& charset, ConversionErrorAction on_error) {
    ConversionResult result;
    UErrorCode status = U_ZERO_ERROR;
    UConverter* converter = ucnv_open(charset.c_str(), &status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    set_to_unicode_callback(converter, on_error, status);

    icu::UnicodeString target;
    const int32_t capacity = static_cast<int32_t>(bytes.size()) * 10 + 16;
    char16_t* buffer = target.getBuffer(capacity);
    const int32_t length =
        ucnv_toUChars(converter, buffer, capacity, bytes.data(), static_cast<int32_t>(bytes.size()), &status);
    target.releaseBuffer(U_SUCCESS(status) ? length : 0);
    ucnv_close(converter);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    result.bytes = showcase::to_utf8(target);
    return result;
}

std::string detect_unicode_signature(std::string_view bytes, int32_t& signature_length) {
    UErrorCode status = U_ZERO_ERROR;
    signature_length = 0;
    const char* name =
        ucnv_detectUnicodeSignature(bytes.data(), static_cast<int32_t>(bytes.size()), &signature_length, &status);
    return (U_SUCCESS(status) && name != nullptr) ? name : "";
}

std::vector<std::string> charsets_able_to_encode(std::string_view utf8, const std::vector<std::string>& candidates,
                                                 std::string& error) {
    error.clear();
    std::vector<std::string> able;
    std::vector<const char*> names;
    for (const std::string& candidate : candidates) {
        names.push_back(candidate.c_str());
    }
    UErrorCode status = U_ZERO_ERROR;
    // The selector precomputes, for the given converters, which code points
    // each can round-trip; selecting for a string is then very fast.
    UConverterSelector* selector = ucnvsel_open(names.data(), static_cast<int32_t>(names.size()), nullptr,
                                                UCNV_ROUNDTRIP_SET, &status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return able;
    }
    const icu::UnicodeString text = showcase::from_utf8(utf8);
    UEnumeration* matches = ucnvsel_selectForString(selector, text.getBuffer(), text.length(), &status);
    if (U_SUCCESS(status)) {
        for (const char* name = uenum_next(matches, nullptr, &status); name != nullptr && U_SUCCESS(status);
             name = uenum_next(matches, nullptr, &status)) {
            able.emplace_back(name);
        }
        uenum_close(matches);
    }
    ucnvsel_close(selector);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
    }
    return able;
}

std::string to_hex(std::string_view bytes) {
    std::string out;
    char buffer[8];
    for (const char byte : bytes) {
        std::snprintf(buffer, sizeof(buffer), "%02X ", static_cast<unsigned>(static_cast<unsigned char>(byte)));
        out += buffer;
    }
    if (!out.empty()) out.pop_back();
    return out;
}

std::string from_hex(std::string_view hex) {
    std::string bytes;
    int value = 0;
    int digits = 0;
    for (const char c : hex) {
        int digit = -1;
        if (c >= '0' && c <= '9') digit = c - '0';
        else if (c >= 'a' && c <= 'f') digit = c - 'a' + 10;
        else if (c >= 'A' && c <= 'F') digit = c - 'A' + 10;
        if (digit < 0) continue;
        value = value * 16 + digit;
        if (++digits == 2) {
            bytes.push_back(static_cast<char>(value));
            value = 0;
            digits = 0;
        }
    }
    return bytes;
}

}  // namespace demo
