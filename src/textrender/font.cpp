#include "textrender/font.hpp"

#include <hb-ft.h>

namespace textrender {

Font::~Font() {
    if (hb_font_ != nullptr) hb_font_destroy(hb_font_);
    if (face_ != nullptr) FT_Done_Face(face_);
}

bool Font::has_glyph(uint32_t code_point) const {
    return FT_Get_Char_Index(face_, code_point) != 0;
}

FontCollection::FontCollection() {
    const FT_Error error = FT_Init_FreeType(&library_);
    if (error != 0) {
        library_ = nullptr;
        init_error_ = "FT_Init_FreeType failed with error " + std::to_string(error);
    }
}

FontCollection::~FontCollection() {
    fonts_.clear();     // faces must be released before the library
    if (library_ != nullptr) FT_Done_FreeType(library_);
}

bool FontCollection::add(const std::string& path, float pixel_size, std::string& error) {
    error.clear();
    if (library_ == nullptr) {
        error = init_error_;
        return false;
    }
    std::unique_ptr<Font> font(new Font());
    FT_Error ft_error = FT_New_Face(library_, path.c_str(), 0, &font->face_);
    if (ft_error != 0) {
        error = "FT_New_Face(" + path + ") failed with error " + std::to_string(ft_error);
        return false;
    }
    font->pixel_size_ = pixel_size;
    const size_t slash = path.find_last_of("/\\");
    font->name_ = slash == std::string::npos ? path : path.substr(slash + 1);

    FT_Face face = font->face_;
    if (FT_IS_SCALABLE(face)) {
        ft_error = FT_Set_Pixel_Sizes(face, 0, static_cast<FT_UInt>(pixel_size + 0.5f));
    } else if (face->num_fixed_sizes > 0) {
        // Bitmap-only font (Noto Color Emoji: one strike of 109 px/em).
        // Pick the strike closest to the requested size and remember the
        // factor that scales it to that size.
        int best = 0;
        for (int i = 1; i < face->num_fixed_sizes; ++i) {
            const float current = static_cast<float>(face->available_sizes[i].y_ppem) / 64.0f;
            const float chosen = static_cast<float>(face->available_sizes[best].y_ppem) / 64.0f;
            if ((current >= pixel_size && current < chosen) || (chosen < pixel_size && current > chosen)) {
                best = i;
            }
        }
        ft_error = FT_Select_Size(face, best);
        font->scale_ = pixel_size / (static_cast<float>(face->available_sizes[best].y_ppem) / 64.0f);
    } else {
        ft_error = FT_Err_Invalid_Pixel_Size;
    }
    if (ft_error != 0) {
        error = "setting the size of " + font->name_ + " failed with error " + std::to_string(ft_error);
        return false;
    }

    // FreeType metrics are 26.6 fixed point (1/64 pixel).
    const FT_Size_Metrics& metrics = face->size->metrics;
    font->ascent_ = static_cast<float>(metrics.ascender) / 64.0f * font->scale_;
    font->descent_ = -static_cast<float>(metrics.descender) / 64.0f * font->scale_;
    font->line_height_ = static_cast<float>(metrics.height) / 64.0f * font->scale_;

    // The HarfBuzz font reads glyph metrics through this FT_Face at the size
    // just selected. "_referenced" makes HarfBuzz hold a reference to the
    // face. Positions come back in 26.6 pixels.
    font->hb_font_ = hb_ft_font_create_referenced(face);
    // Advances straight from the font, without hinting, so that text scales
    // smoothly; FT_LOAD_COLOR so that bitmap strikes are used for metrics.
    hb_ft_font_set_load_flags(font->hb_font_, FT_LOAD_NO_HINTING | FT_LOAD_COLOR);

    fonts_.push_back(std::move(font));
    return true;
}

int FontCollection::font_for(uint32_t code_point, int preferred) const {
    if (preferred >= 0 && preferred < size() && at(preferred).has_glyph(code_point)) {
        return preferred;
    }
    for (int i = 0; i < size(); ++i) {
        if (at(i).has_glyph(code_point)) {
            return i;
        }
    }
    return -1;
}

int add_noto_fonts(FontCollection& fonts, const std::string& directory, float pixel_size) {
    const char* files[] = {
        "NotoSans-Regular.ttf",        "NotoSansArabic-Regular.ttf", "NotoSansHebrew-Regular.ttf",
        "NotoSansDevanagari-Regular.ttf", "NotoSansThai-Regular.ttf",   "NotoSansKhmer-Regular.ttf",
        "NotoSansCJKkr-Regular.otf",   "NotoColorEmoji.ttf",
    };
    int loaded = 0;
    for (const char* file : files) {
        std::string error;
        if (fonts.add(directory + "/" + file, pixel_size, error)) {
            ++loaded;
        }
    }
    return loaded;
}

}  // namespace textrender
