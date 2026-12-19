// UI fonts for Dear ImGui.
//
// ImGui maps one code point to one glyph and draws left to right, so this
// font setup is for "normal" UI text (labels, tables, unshaped samples).
// Text that needs shaping is drawn by src/textrender instead.
//
// Since ImGui 1.92 glyphs are rasterized on demand, so no glyph ranges are
// passed: fonts are merged into one ImFont, and for each code point the
// first merged font that has a glyph wins. GlyphExcludeRanges removes a range
// from one font so that a later font can provide it.
#include "app/fonts.hpp"

#include <cstdio>
#include <filesystem>

#include <imgui.h>
#ifdef IMGUI_ENABLE_FREETYPE
#include <imgui_freetype.h>
#endif

namespace app {

static Fonts g_fonts;
static std::string g_directory;

const Fonts& fonts() {
    return g_fonts;
}

const std::string& font_directory() {
    return g_directory;
}

static bool exists(const std::string& path) {
    std::error_code ignored;
    // The path is UTF-8; a char8_t string tells std::filesystem so (a plain
    // std::string would be read in the system code page on Windows).
    return std::filesystem::exists(std::filesystem::path(std::u8string(path.begin(), path.end())), ignored);
}

Fonts load_fonts(const std::string& directory, float size_pixels) {
    ImGuiIO& io = ImGui::GetIO();
    Fonts result;
    g_directory = directory;

    // --- UI font: Noto Sans first, the other scripts merged after it --------
    const std::string base = directory + "/NotoSans-Regular.ttf";
    if (exists(base)) {
        result.ui = io.Fonts->AddFontFromFileTTF(base.c_str(), size_pixels);
    }
    if (result.ui == nullptr) {
        std::fprintf(stderr, "fonts: %s not found, using ImGui's built-in font\n", base.c_str());
        result.ui = io.Fonts->AddFontDefault();
        result.mono = result.ui;
        g_fonts = result;
        return result;
    }

    const char* merged[] = {
        "NotoSansArabic-Regular.ttf", "NotoSansHebrew-Regular.ttf", "NotoSansDevanagari-Regular.ttf",
        "NotoSansThai-Regular.ttf",   "NotoSansKhmer-Regular.ttf",
    };
    for (const char* name : merged) {
        const std::string path = directory + "/" + name;
        if (!exists(path)) continue;
        ImFontConfig config;
        config.MergeMode = true;
        io.Fonts->AddFontFromFileTTF(path.c_str(), size_pixels, &config);
    }

    // CJK: the font also has monochrome glyphs for a few emoji-block
    // characters (U+1F200 "enclosed ideographic" and others). Excluding the
    // emoji planes here lets the color emoji font below provide them.
    static const ImWchar cjk_exclude[] = {0x1F000, 0x1FAFF, 0};
    const std::string cjk = directory + "/NotoSansCJKkr-Regular.otf";
    if (exists(cjk)) {
        ImFontConfig config;
        config.MergeMode = true;
        config.GlyphExcludeRanges = cjk_exclude;
        io.Fonts->AddFontFromFileTTF(cjk.c_str(), size_pixels, &config);
    }

#ifdef IMGUI_ENABLE_FREETYPE
    // Color emoji. Noto Color Emoji is a bitmap font with a single strike of
    // 109 pixels per em, and imgui_freetype does not rescale bitmaps itself:
    //   _Bitmap     makes FreeType select the strike (nominal size request)
    //   _LoadColor  loads the BGRA bitmaps instead of a gray fallback
    //   RasterizerDensity = 109 / size: FreeType is asked for the 109 px
    //               strike, and ImGui scales the result back down to `size`.
    const std::string emoji = directory + "/NotoColorEmoji.ttf";
    if (exists(emoji)) {
        ImFontConfig config;
        config.MergeMode = true;
        config.FontLoaderFlags = ImGuiFreeTypeLoaderFlags_LoadColor | ImGuiFreeTypeLoaderFlags_Bitmap;
        config.RasterizerDensity = 109.0f / size_pixels;
        io.Fonts->AddFontFromFileTTF(emoji.c_str(), size_pixels, &config);
    }
#endif

    // --- fixed-width font ---------------------------------------------------
    const std::string mono = directory + "/NotoSansMono-Regular.ttf";
    if (exists(mono)) {
        result.mono = io.Fonts->AddFontFromFileTTF(mono.c_str(), size_pixels);
    }
    if (result.mono == nullptr) {
        result.mono = result.ui;
    }

    g_fonts = result;
    return result;
}

}  // namespace app
