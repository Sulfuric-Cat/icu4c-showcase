// Checks the ICU build itself: the libraries link, the embedded data loads,
// and the versions are the pinned ones.
#include "check.hpp"

#include <string>

#include <unicode/locid.h>
#include <unicode/measunit.h>
#include <unicode/numberformatter.h>
#include <unicode/uchar.h>
#include <unicode/uclean.h>
#include <unicode/ulocdata.h>
#include <unicode/ustdio.h>
#include <unicode/uversion.h>

#include "common/icu_text.hpp"

int main() {
    UErrorCode status = U_ZERO_ERROR;

    // u_init() loads the common data; it fails with U_FILE_ACCESS_ERROR if
    // the data library is the stub instead of the real data.
    u_init(&status);
    CHECK_EQ(showcase::error_name(status), std::string("U_ZERO_ERROR"));

    UVersionInfo icu_version;
    u_getVersion(icu_version);
    CHECK_EQ(static_cast<int>(icu_version[0]), 79);

    UVersionInfo unicode_version;
    u_getUnicodeVersion(unicode_version);
    CHECK_EQ(static_cast<int>(unicode_version[0]), 18);

    UVersionInfo cldr_version;
    ulocdata_getCLDRVersion(cldr_version, &status);
    CHECK(U_SUCCESS(status));
    CHECK_EQ(static_cast<int>(cldr_version[0]), 49);

    // i18n + locale data.
    status = U_ZERO_ERROR;
    const icu::UnicodeString formatted =
        icu::number::NumberFormatter::withLocale(icu::Locale("de")).formatDouble(1234567.5, status).toString(status);
    CHECK(U_SUCCESS(status));
    CHECK_EQ(showcase::to_utf8(formatted), std::string("1.234.567,5"));

    // delete[] on arrays of ICU objects. Clang 22 with the MSVC ABI
    // miscompiles this without the workaround in cmake/ICU.cmake (it frees
    // a pointer to the first element); a debug CRT then aborts right here.
    icu::UnicodeString* strings = new icu::UnicodeString[3];
    strings[2] = u"x";
    delete[] strings;
    // The same thing inside ICU: usage-based formatting keeps a
    // LocalArray<MeasureUnit>.
    status = U_ZERO_ERROR;
    const icu::UnicodeString distance = icu::number::NumberFormatter::withLocale(icu::Locale("de"))
                                            .unit(icu::MeasureUnit::getMeter())
                                            .usage("road")
                                            .formatDouble(1500, status)
                                            .toString(status);
    CHECK(U_SUCCESS(status));
    CHECK(showcase::to_utf8(distance).find("km") != std::string::npos);

    // io library.
    char16_t buffer[32];
    const int32_t written = u_sprintf(buffer, "%d-%s", 42, "ok");
    CHECK_EQ(showcase::to_utf8(buffer, written), std::string("42-ok"));

    return check::result();
}
