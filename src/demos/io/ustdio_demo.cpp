#include "demos/io/ustdio_demo.hpp"

#include <cstdio>
#include <fstream>
#include <sstream>

#include <unicode/ucnv.h>
#include <unicode/unistr.h>
#include <unicode/ustdio.h>
#include <unicode/ustream.h>

#include "common/icu_text.hpp"

namespace demo {

// The default converter's name as ICU first determined it from the system.
static const std::string& original_default_converter() {
    static const std::string name = ucnv_getDefaultName();
    return name;
}

static void use_utf8_as_default_converter() {
    original_default_converter();       // remember the system's choice first
    ucnv_setDefaultName("UTF-8");
}

std::string default_converter_name() {
    return original_default_converter();
}

std::string printf_demo(const std::string& locale, const std::string& name, int count, double total) {
    use_utf8_as_default_converter();
    // u_sprintf always formats for the default locale; to choose a locale
    // the output goes through a string UFILE opened for that locale.
    char16_t buffer[256];
    UFILE* out = u_fstropen(buffer, 256, locale.c_str());
    if (out == nullptr) {
        return {};
    }
    icu::UnicodeString uname = showcase::from_utf8(name);    // non-const: getTerminatedBuffer() may append the NUL
    // %S: a NUL-terminated UChar string.  %d and %.2f use the UFILE's
    // locale for digits, grouping and the decimal separator.
    const int32_t written =
        u_fprintf(out, "%S: %d items, total %.2f", uname.getTerminatedBuffer(), count, total);
    u_fclose(out);
    return showcase::to_utf8(buffer, written);
}

ScanResult scanf_demo(const std::string& text) {
    use_utf8_as_default_converter();
    ScanResult result;
    icu::UnicodeString source = showcase::from_utf8(text);
    char16_t word[64] = {};
    // Like sscanf, but the input is UTF-16 and %S reads a UChar string.
    result.fields = u_sscanf(source.getTerminatedBuffer(), "%d %lf %63S", &result.count, &result.amount, word);
    result.word = showcase::to_utf8(icu::UnicodeString(word));
    return result;
}

std::string file_round_trip(const std::string& path, const std::string& text, const std::string& charset,
                            std::string& file_bytes_hex, std::string& error) {
    use_utf8_as_default_converter();
    error.clear();
    file_bytes_hex.clear();

    // u_fopen(filename, mode, locale, codepage): everything written is
    // converted from UTF-16 to `charset`.
    UFILE* out = u_fopen(path.c_str(), "w", nullptr, charset.c_str());
    if (out == nullptr) {
        error = "u_fopen failed for writing (unknown charset or unwritable path)";
        return {};
    }
    icu::UnicodeString source = showcase::from_utf8(text);
    u_fprintf(out, "%S\n", source.getTerminatedBuffer());
    u_fclose(out);

    // Raw bytes, to show what the charset conversion produced.
    {
        std::ifstream raw(path, std::ios::binary);
        char byte;
        char hex[8];
        int shown = 0;
        while (raw.get(byte) && shown < 64) {
            std::snprintf(hex, sizeof(hex), "%02X ", static_cast<unsigned>(static_cast<unsigned char>(byte)));
            file_bytes_hex += hex;
            ++shown;
        }
    }

    UFILE* in = u_fopen(path.c_str(), "r", nullptr, charset.c_str());
    if (in == nullptr) {
        error = "u_fopen failed for reading";
        return {};
    }
    char16_t line[512] = {};
    u_fgets(line, 512, in);
    u_fclose(in);
    std::remove(path.c_str());

    icu::UnicodeString read(line);
    if (read.endsWith(icu::UnicodeString(u"\n"))) {
        read.truncate(read.length() - 1);
    }
    return showcase::to_utf8(read);
}

std::string stream_round_trip(const std::string& text) {
    use_utf8_as_default_converter();
    icu::UnicodeString source = showcase::from_utf8(text);

    // operator<< converts UTF-16 to the default converter's charset.
    std::ostringstream out;
    out << source;

    // operator>> reads one whitespace-delimited token, like std::string.
    std::istringstream in(out.str());
    icu::UnicodeString token, all;
    while (in >> token) {
        if (!all.isEmpty()) all.append(u' ');
        all.append(token);
    }
    return showcase::to_utf8(all);
}

}  // namespace demo
