// Draws laid-out text (text_layout.hpp) with Dear ImGui's ImDrawList, using
// the glyph atlas (glyph_atlas.hpp) as an OpenGL texture.
//
// Headers:   <imgui.h>, <glad/gl.h>
// Libraries: imgui::imgui, glad::gl
//
// This is the only file of src/textrender that knows about ImGui and OpenGL.
// To use the renderer elsewhere, replace this file: upload
// GlyphAtlas::pixels() as an RGBA texture whenever generation() changes, and
// draw one textured quad per glyph.
#pragma once

#include <vector>

#include <imgui.h>

#include "textrender/glyph_atlas.hpp"
#include "textrender/text_layout.hpp"

namespace textrender {

class TextRenderer {
public:
    explicit TextRenderer(const FontCollection& fonts) : fonts_(fonts) {}
    ~TextRenderer();

    // Draws glyphs with `origin` as the top-left corner. Call between
    // ImGui::NewFrame() and ImGui::Render(), with the GL context current.
    void draw(ImDrawList* draw_list, ImVec2 origin, const std::vector<PositionedGlyph>& glyphs, ImU32 color);

    // Convenience: lays the paragraph out as an ImGui item of its size,
    // optionally with a colored box behind every run.
    void draw_paragraph(const Paragraph& paragraph, ImU32 color, bool show_runs);

    GlyphAtlas& atlas() { return atlas_; }

private:
    void upload_if_changed();

    const FontCollection& fonts_;
    GlyphAtlas atlas_;
    unsigned texture_ = 0;              // GL texture name
    unsigned uploaded_generation_ = 0;
};

}  // namespace textrender
