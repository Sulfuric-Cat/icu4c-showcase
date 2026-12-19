#include "textrender/imgui_text.hpp"

#include <glad/gl.h>

namespace textrender {

TextRenderer::~TextRenderer() {
    if (texture_ != 0) {
        glDeleteTextures(1, &texture_);
    }
}

void TextRenderer::upload_if_changed() {
    if (texture_ != 0 && uploaded_generation_ == atlas_.generation()) {
        return;
    }
    if (texture_ == 0) {
        glGenTextures(1, &texture_);
        glBindTexture(GL_TEXTURE_2D, texture_);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    } else {
        glBindTexture(GL_TEXTURE_2D, texture_);
    }
    // The whole atlas is uploaded again. Glyphs are added rarely (only the
    // first time each one is seen), so this stays cheap.
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, atlas_.size(), atlas_.size(), 0, GL_RGBA, GL_UNSIGNED_BYTE,
                 atlas_.pixels().data());
    glBindTexture(GL_TEXTURE_2D, 0);
    uploaded_generation_ = atlas_.generation();
}

void TextRenderer::draw(ImDrawList* draw_list, ImVec2 origin, const std::vector<PositionedGlyph>& glyphs,
                        ImU32 color) {
    // Rasterize first. If the atlas fills up in the middle it is cleared and
    // restarted, which invalidates the glyphs added earlier in this call, so
    // in that case everything is added once more.
    const unsigned clears = atlas_.clear_count();
    for (const PositionedGlyph& glyph : glyphs) {
        atlas_.get(fonts_, glyph.font, glyph.id);
    }
    if (atlas_.clear_count() != clears) {
        for (const PositionedGlyph& glyph : glyphs) {
            atlas_.get(fonts_, glyph.font, glyph.id);
        }
    }
    upload_if_changed();

    const float inverse_size = 1.0f / static_cast<float>(atlas_.size());
    const ImTextureRef texture(static_cast<ImTextureID>(texture_));
    for (const PositionedGlyph& positioned : glyphs) {
        const AtlasGlyph* glyph = atlas_.get(fonts_, positioned.font, positioned.id);
        if (glyph == nullptr || glyph->width == 0 || glyph->height == 0) {
            continue;
        }
        const ImVec2 top_left(origin.x + positioned.x + glyph->bearing_x, origin.y + positioned.y - glyph->bearing_y);
        const ImVec2 bottom_right(top_left.x + static_cast<float>(glyph->width),
                                  top_left.y + static_cast<float>(glyph->height));
        const ImVec2 uv0(static_cast<float>(glyph->x) * inverse_size, static_cast<float>(glyph->y) * inverse_size);
        const ImVec2 uv1(static_cast<float>(glyph->x + glyph->width) * inverse_size,
                         static_cast<float>(glyph->y + glyph->height) * inverse_size);
        // Color glyphs keep their own colors; coverage glyphs are tinted.
        draw_list->AddImage(texture, top_left, bottom_right, uv0, uv1, glyph->color ? IM_COL32_WHITE : color);
    }
}

void TextRenderer::draw_paragraph(const Paragraph& paragraph, ImU32 color, bool show_runs) {
    const ImVec2 origin = ImGui::GetCursorScreenPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    if (show_runs) {
        // One translucent box per run: blue for left-to-right, orange for
        // right-to-left.
        for (const Line& line : paragraph.lines) {
            for (const PlacedRun& placed : line.runs) {
                const ImVec2 a(origin.x + line.x + placed.x, origin.y + line.baseline - line.ascent);
                const ImVec2 b(a.x + placed.shaped.width, origin.y + line.baseline + line.descent);
                const bool rtl = placed.shaped.run.right_to_left();
                draw_list->AddRectFilled(a, b, rtl ? IM_COL32(255, 150, 60, 45) : IM_COL32(80, 160, 255, 45));
                draw_list->AddRect(a, b, rtl ? IM_COL32(255, 150, 60, 150) : IM_COL32(80, 160, 255, 150));
            }
        }
    }
    draw(draw_list, origin, positioned_glyphs(paragraph), color);
    // Reserve the space so that following ImGui items are placed below.
    ImGui::Dummy(ImVec2(paragraph.width > 1.0f ? paragraph.width : 1.0f, paragraph.height > 1.0f ? paragraph.height : 1.0f));
}

}  // namespace textrender
