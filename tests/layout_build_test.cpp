// Checks the layout dependency chain itself: zlib, libpng, FreeType,
// HarfBuzz (+ hb-ft, hb-icu), icu-le-hb and ICU layoutex all link into one
// executable, and each reports the pinned version.
#include "check.hpp"

#include <cstring>
#include <string>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <hb-ft.h>
#include <hb-icu.h>
#include <hb.h>

#include <png.h>
#include <zlib.h>

#include <layout/LayoutEngine.h>
#include <layout/ParagraphLayout.h>
#include <unicode/uscript.h>

int main() {
    // zlib and libpng.
    CHECK_EQ(std::string(zlibVersion()), std::string("1.4"));
    CHECK_EQ(std::string(png_get_libpng_ver(nullptr)), std::string("1.6.59"));

    // FreeType.
    FT_Library library = nullptr;
    const FT_Error error = FT_Init_FreeType(&library);
    CHECK_EQ(error, 0);
    FT_Int major = 0, minor = 0, patch = 0;
    FT_Library_Version(library, &major, &minor, &patch);
    CHECK_EQ(major, 2);
    CHECK_EQ(minor, 15);
    CHECK_EQ(patch, 0);
    FT_Done_FreeType(library);

    // HarfBuzz core, and hb-ft (references FreeType from HarfBuzz).
    CHECK_EQ(std::string(hb_version_string()), std::string("15.2.0"));
    // Taking the address is enough to make the linker resolve hb-ft (and
    // through it FreeType); "volatile" keeps the comparison from being
    // folded away as always true.
    hb_font_t* (*volatile create_font)(FT_Face) = hb_ft_font_create_referenced;
    CHECK(create_font != nullptr);

    // hb-icu (references ICU from HarfBuzz).
    CHECK(hb_icu_get_unicode_funcs() != nullptr);
    CHECK(hb_icu_script_to_script(USCRIPT_ARABIC) == HB_SCRIPT_ARABIC);
    CHECK(hb_icu_script_from_script(HB_SCRIPT_THAI) == USCRIPT_THAI);

    // ICU layoutex (ParagraphLayout) on icu-le-hb (LayoutEngine).
    const char16_t latin[] = u"plain";
    const char16_t arabic[] = u"\u0633\u0644\u0627\u0645";
    CHECK(!icu::ParagraphLayout::isComplex(latin, 5));
    CHECK(icu::ParagraphLayout::isComplex(arabic, 4));
    CHECK(icu::LayoutEngine::getStaticClassID() != nullptr);

    return check::result();
}
