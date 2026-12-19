// ICU's I/O library: Unicode versions of printf/scanf and iostream support.
//
// Headers:   <unicode/ustdio.h>, <unicode/ustream.h>
// Library:   ICU::io
// Shows:     u_sprintf with ICU's format specifiers (%S for a UChar string,
//            %d / %f formatted for a locale), u_sscanf, a UFILE with an
//            explicit charset (u_fopen / u_fprintf / u_fgets), and
//            operator<< / operator>> for icu::UnicodeString on std streams.
// Guide:     https://unicode-org.github.io/icu/userguide/io/
//
// Note on charsets: ustream and the char* overloads of ustdio convert with
// ICU's *default converter*, which is the process code page on Windows
// (e.g. windows-949) and UTF-8 almost everywhere else. The functions here
// call ucnv_setDefaultName("UTF-8") first so that the result is the same on
// every platform.
#pragma once

#include <string>

namespace demo {

// u_sprintf("%S has %d items, total %.2f") with the locale's number format.
std::string printf_demo(const std::string& locale, const std::string& name, int count, double total);

struct ScanResult {
    int fields = 0;         // number of conversions that succeeded
    int count = 0;
    double amount = 0.0;
    std::string word;
};

// u_sscanf(text, "%d %lf %S")
ScanResult scanf_demo(const std::string& text);

// Writes `text` to a file in `charset` with u_fprintf, reads it back with
// u_fgets, returns what was read. `file_bytes_hex` receives the raw bytes.
std::string file_round_trip(const std::string& path, const std::string& text, const std::string& charset,
                            std::string& file_bytes_hex, std::string& error);

// UnicodeString -> std::ostream -> std::istream -> UnicodeString.
std::string stream_round_trip(const std::string& text);

// Name of ICU's default converter before these demos change it.
std::string default_converter_name();

}  // namespace demo
