// Loads the Noto fonts into Dear ImGui's font atlas.
#pragma once

#include <string>

struct ImFont;

namespace app {

struct Fonts {
    ImFont* ui = nullptr;       // Noto Sans + merged scripts (+ color emoji with FreeType)
    ImFont* mono = nullptr;     // Noto Sans Mono, for code unit dumps and tables
};

// `directory` holds the files downloaded by cmake/Fonts.cmake. Missing files
// are skipped; if nothing can be loaded ImGui's built-in font is used.
Fonts load_fonts(const std::string& directory, float size_pixels);

const Fonts& fonts();

}  // namespace app
