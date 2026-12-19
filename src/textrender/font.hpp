// Fonts for the text pipeline: one FreeType face + one HarfBuzz font each,
// and an ordered fallback list.
//
// Headers:   <ft2build.h> FT_FREETYPE_H, <hb.h>, <hb-ft.h>
// Libraries: Freetype::Freetype, harfbuzz::harfbuzz
// Shows:     FT_New_Face, FT_Set_Pixel_Sizes / FT_Select_Size (bitmap
//            strikes), hb_ft_font_create_referenced, font fallback by
//            character coverage (FT_Get_Char_Index).
// Docs:      https://freetype.org/freetype2/docs/reference/ft2-face_creation.html
//            https://harfbuzz.github.io/integration-freetype.html
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include <ft2build.h>
#include FT_FREETYPE_H

#include <hb.h>

namespace textrender {

// One font file at one pixel size.
class Font {
public:
    ~Font();
    Font(const Font&) = delete;
    Font& operator=(const Font&) = delete;

    FT_Face face() const { return face_; }
    hb_font_t* hb_font() const { return hb_font_; }
    const std::string& name() const { return name_; }   // file name without directory

    float pixel_size() const { return pixel_size_; }
    // Bitmap-only fonts (color emoji) have fixed strikes. `scale` converts
    // the strike's pixels to the requested size; it is 1 for outline fonts.
    float scale() const { return scale_; }
    bool is_bitmap_font() const { return scale_ != 1.0f; }

    float ascent() const { return ascent_; }        // pixels above the baseline
    float descent() const { return descent_; }      // pixels below the baseline (positive)
    float line_height() const { return line_height_; }

    // Does the font map this code point to a glyph (cmap lookup)?
    bool has_glyph(uint32_t code_point) const;

private:
    friend class FontCollection;
    Font() = default;

    FT_Face face_ = nullptr;
    hb_font_t* hb_font_ = nullptr;
    std::string name_;
    float pixel_size_ = 0.0f;
    float scale_ = 1.0f;
    float ascent_ = 0.0f, descent_ = 0.0f, line_height_ = 0.0f;
};

// The FreeType library handle plus fonts in fallback order: index 0 is the
// primary font, later fonts are tried when a character is missing.
class FontCollection {
public:
    FontCollection();
    ~FontCollection();
    FontCollection(const FontCollection&) = delete;
    FontCollection& operator=(const FontCollection&) = delete;

    // Returns false and fills `error` if FreeType cannot open the file.
    bool add(const std::string& path, float pixel_size, std::string& error);

    int size() const { return static_cast<int>(fonts_.size()); }
    const Font& at(int index) const { return *fonts_[static_cast<size_t>(index)]; }

    // Index of the first font that has a glyph for the code point, trying
    // `preferred` first (so a run keeps its font while it can). -1 if none.
    int font_for(uint32_t code_point, int preferred) const;

    const std::string& init_error() const { return init_error_; }

private:
    FT_Library library_ = nullptr;
    std::vector<std::unique_ptr<Font>> fonts_;
    std::string init_error_;
};

// Loads the Noto fonts downloaded by cmake/Fonts.cmake in a sensible
// fallback order (Latin, Arabic, Hebrew, Devanagari, Thai, Khmer, CJK, emoji).
// Missing files are skipped. Returns the number of fonts loaded.
int add_noto_fonts(FontCollection& fonts, const std::string& directory, float pixel_size);

}  // namespace textrender
