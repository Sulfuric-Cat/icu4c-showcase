#include "textrender/glyph_atlas.hpp"

#include <algorithm>
#include <cmath>

namespace textrender {

GlyphAtlas::GlyphAtlas(int size) : size_(size), pixels_(static_cast<size_t>(size) * static_cast<size_t>(size) * 4, 0) {}

void GlyphAtlas::clear() {
    std::fill(pixels_.begin(), pixels_.end(), uint8_t{0});
    glyphs_.clear();
    shelf_x_ = 1;
    shelf_y_ = 1;
    shelf_height_ = 0;
    ++generation_;
    ++clear_count_;
}

bool GlyphAtlas::allocate(int width, int height, int& x, int& y) {
    const int padding = 1;      // keeps neighbours from bleeding in when the texture is filtered
    if (shelf_x_ + width + padding > size_) {
        shelf_x_ = 1;
        shelf_y_ += shelf_height_ + padding;
        shelf_height_ = 0;
    }
    if (shelf_y_ + height + padding > size_) {
        return false;
    }
    x = shelf_x_;
    y = shelf_y_;
    shelf_x_ += width + padding;
    shelf_height_ = std::max(shelf_height_, height);
    return true;
}

const AtlasGlyph* GlyphAtlas::get(const FontCollection& fonts, int font_index, uint32_t glyph_id) {
    const uint64_t key = (static_cast<uint64_t>(static_cast<uint32_t>(font_index)) << 32) | glyph_id;
    const auto found = glyphs_.find(key);
    if (found != glyphs_.end()) {
        return &found->second;
    }
    if (font_index < 0 || font_index >= fonts.size()) {
        return nullptr;
    }
    const Font& font = fonts.at(font_index);
    FT_Face face = font.face();

    // FT_LOAD_COLOR: for fonts with color bitmaps the slot receives a BGRA
    // bitmap; for outline fonts it has no effect. FT_LOAD_NO_HINTING matches
    // the unhinted advances used for shaping.
    FT_Error error = FT_Load_Glyph(face, glyph_id, FT_LOAD_COLOR | FT_LOAD_NO_HINTING);
    if (error != 0) {
        return nullptr;
    }
    FT_GlyphSlot slot = face->glyph;
    if (slot->format != FT_GLYPH_FORMAT_BITMAP) {
        error = FT_Render_Glyph(slot, FT_RENDER_MODE_NORMAL);   // outline -> 8-bit coverage
        if (error != 0) {
            return nullptr;
        }
    }
    const FT_Bitmap& bitmap = slot->bitmap;
    const bool is_color = bitmap.pixel_mode == FT_PIXEL_MODE_BGRA;
    if (bitmap.pixel_mode != FT_PIXEL_MODE_GRAY && !is_color) {
        return nullptr;     // monochrome and LCD bitmaps are not requested here
    }

    // Color strikes have a fixed size (109 px for Noto Color Emoji): scale
    // them to the font's pixel size while copying.
    const float scale = font.scale();
    const int source_width = static_cast<int>(bitmap.width);
    const int source_height = static_cast<int>(bitmap.rows);
    const int width = scale == 1.0f ? source_width : std::max(source_width > 0 ? 1 : 0, static_cast<int>(std::lround(static_cast<float>(source_width) * scale)));
    const int height = scale == 1.0f ? source_height : std::max(source_height > 0 ? 1 : 0, static_cast<int>(std::lround(static_cast<float>(source_height) * scale)));

    AtlasGlyph glyph;
    glyph.width = width;
    glyph.height = height;
    glyph.bearing_x = static_cast<float>(slot->bitmap_left) * scale;
    glyph.bearing_y = static_cast<float>(slot->bitmap_top) * scale;
    glyph.color = is_color;

    if (width > 0 && height > 0) {
        if (!allocate(width, height, glyph.x, glyph.y)) {
            // Atlas full: start over. Glyphs still needed are rasterized
            // again on their next use.
            clear();
            if (!allocate(width, height, glyph.x, glyph.y)) {
                return nullptr;     // larger than the whole atlas
            }
        }
        // Reads one source pixel as straight-alpha RGBA.
        auto source = [&](int sx, int sy, float rgba[4]) {
            const uint8_t* row = bitmap.buffer + static_cast<ptrdiff_t>(sy) * bitmap.pitch;
            if (is_color) {
                // FreeType delivers BGRA with premultiplied alpha.
                const uint8_t* p = row + sx * 4;
                rgba[0] = p[2]; rgba[1] = p[1]; rgba[2] = p[0]; rgba[3] = p[3];
            } else {
                // Coverage only: white, with the coverage as alpha, so the
                // renderer can tint it with any text color.
                rgba[0] = rgba[1] = rgba[2] = static_cast<float>(row[sx]);
                rgba[3] = static_cast<float>(row[sx]);
            }
        };
        for (int dy = 0; dy < height; ++dy) {
            for (int dx = 0; dx < width; ++dx) {
                // Box filter over the source pixels this destination pixel
                // covers (exactly one when scale == 1). Averaging is done on
                // premultiplied values, which is the correct way to filter.
                const int x0 = scale == 1.0f ? dx : static_cast<int>(static_cast<float>(dx) / scale);
                const int y0 = scale == 1.0f ? dy : static_cast<int>(static_cast<float>(dy) / scale);
                const int x1 = scale == 1.0f ? dx + 1 : std::min(source_width, std::max(x0 + 1, static_cast<int>(std::ceil(static_cast<float>(dx + 1) / scale))));
                const int y1 = scale == 1.0f ? dy + 1 : std::min(source_height, std::max(y0 + 1, static_cast<int>(std::ceil(static_cast<float>(dy + 1) / scale))));
                float sum[4] = {0, 0, 0, 0};
                int count = 0;
                for (int sy = y0; sy < y1; ++sy) {
                    for (int sx = x0; sx < x1; ++sx) {
                        float rgba[4];
                        source(sx, sy, rgba);
                        for (int c = 0; c < 4; ++c) sum[c] += rgba[c];
                        ++count;
                    }
                }
                uint8_t* out = &pixels_[(static_cast<size_t>(glyph.y + dy) * static_cast<size_t>(size_) + static_cast<size_t>(glyph.x + dx)) * 4];
                if (count == 0) continue;
                const float alpha = sum[3] / static_cast<float>(count);
                if (is_color) {
                    // Un-premultiply for a straight-alpha texture.
                    for (int c = 0; c < 3; ++c) {
                        const float value = alpha > 0.0f ? (sum[c] / static_cast<float>(count)) * 255.0f / alpha : 0.0f;
                        out[c] = static_cast<uint8_t>(std::min(255.0f, value));
                    }
                } else {
                    out[0] = out[1] = out[2] = 255;
                }
                out[3] = static_cast<uint8_t>(alpha);
            }
        }
        ++generation_;
    }
    return &glyphs_.emplace(key, glyph).first->second;
}

}  // namespace textrender
