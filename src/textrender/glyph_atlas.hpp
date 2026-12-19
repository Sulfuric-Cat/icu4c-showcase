// A glyph atlas: FreeType rasterizes glyphs into one RGBA image, keyed by
// (font, glyph id). No OpenGL or ImGui here: the atlas is a pixel buffer that
// any renderer can upload as a texture.
//
// Headers:   <ft2build.h> FT_FREETYPE_H
// Library:   Freetype::Freetype (built with libpng for color bitmap glyphs)
// Shows:     FT_Load_Glyph with FT_LOAD_COLOR, FT_Render_Glyph, reading
//            FT_PIXEL_MODE_GRAY (coverage) and FT_PIXEL_MODE_BGRA (color
//            emoji, premultiplied) bitmaps, scaling fixed-size color bitmaps.
// Docs:      https://freetype.org/freetype2/docs/reference/ft2-glyph_retrieval.html
//
// Why keyed by glyph id: after shaping, text is a list of glyph ids. Several
// characters can become one glyph (ligatures, emoji sequences) and one
// character can have many glyphs (Arabic contextual forms), so a cache keyed
// by code point - like Dear ImGui's font atlas - cannot draw shaped text.
#pragma once

#include <cstdint>
#include <unordered_map>
#include <vector>

#include "textrender/font.hpp"

namespace textrender {

struct AtlasGlyph {
    int x = 0, y = 0;               // top-left corner in the atlas, pixels
    int width = 0, height = 0;      // size in the atlas (0 x 0: nothing to draw, e.g. a space)
    float bearing_x = 0.0f;         // from the pen position to the left edge of the bitmap
    float bearing_y = 0.0f;         // from the baseline UP to the top edge of the bitmap
    bool color = false;             // true: RGBA as-is (emoji); false: white + coverage, tint with the text color
};

class GlyphAtlas {
public:
    explicit GlyphAtlas(int size = 1024);

    // Returns the cached glyph, rasterizing it on first use. nullptr if
    // FreeType cannot load the glyph. The pointer stays valid until clear().
    const AtlasGlyph* get(const FontCollection& fonts, int font_index, uint32_t glyph_id);

    int size() const { return size_; }                              // the atlas is size x size pixels
    const std::vector<uint8_t>& pixels() const { return pixels_; }  // RGBA8, straight (not premultiplied) alpha

    // Incremented whenever the pixels change; a renderer compares it with
    // the generation it last uploaded.
    unsigned generation() const { return generation_; }
    size_t glyph_count() const { return glyphs_.size(); }
    // How often the atlas was emptied (see clear()).
    unsigned clear_count() const { return clear_count_; }

    void clear();

private:
    bool allocate(int width, int height, int& x, int& y);

    int size_;
    std::vector<uint8_t> pixels_;
    std::unordered_map<uint64_t, AtlasGlyph> glyphs_;
    // Shelf packer: glyphs are placed left to right in rows.
    int shelf_x_ = 1, shelf_y_ = 1, shelf_height_ = 0;
    unsigned generation_ = 1;
    unsigned clear_count_ = 0;
};

}  // namespace textrender
