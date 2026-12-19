// ICU Paragraph Layout (layoutex) on top of icu-le-hb.
//
// Headers:   <layout/ParagraphLayout.h>, <layout/RunArrays.h>,
//            <layout/LEFontInstance.h>
// Libraries: ICU::lx (layoutex), icu-le-hb::icu-le-hb, Freetype::Freetype
// Shows:     implementing icu::LEFontInstance with FreeType (the only thing
//            the layout engine asks of a font: its tables, units per em and
//            pixel size), describing font runs with icu::FontRuns, creating
//            an icu::ParagraphLayout, breaking it into lines of a given
//            width with nextLine(), and reading each line's visual runs:
//            direction, font, glyph ids, positions and glyph-to-character
//            map.
// Status:    a legacy component. ParagraphLayout is part of the ICU sources
//            but is only built on request, and its shaping now comes from
//            HarfBuzz through icu-le-hb. For new code, the pipeline in
//            src/textrender does the same job with current APIs.
// Guide:     https://unicode-org.github.io/icu/userguide/layoutengine/paragraph.html
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include "textrender/font.hpp"
#include "textrender/text_layout.hpp"   // PositionedGlyph

namespace demo {

struct ParagraphLayoutRun {
    bool right_to_left = false;
    int font = 0;                       // index into the FontCollection
    std::string font_name;
    std::vector<uint32_t> glyphs;       // glyph ids; 0xFFFF marks a filler for a character without its own glyph
    std::vector<float> x, y;            // glyph positions relative to the line; one more entry than glyphs (the end)
    std::vector<int32_t> char_indices;  // UTF-16 index of each glyph's character
    int real_glyph_count = 0;           // glyphs that are not fillers
};

struct ParagraphLayoutLine {
    float ascent = 0.0f, descent = 0.0f, leading = 0.0f, width = 0.0f;
    std::vector<ParagraphLayoutRun> runs;   // visual order, left to right
};

struct ParagraphLayoutResult {
    int paragraph_level = 0;
    std::vector<ParagraphLayoutLine> lines;
    int real_glyph_count = 0;
    float height = 0.0f;
    std::string error;
};

// width <= 0: one line. base_direction: -1 auto, 0 LTR, 1 RTL.
ParagraphLayoutResult paragraph_layout(std::string_view utf8, const textrender::FontCollection& fonts, float width,
                                       int base_direction);

// The same output as pen positions, so that it can be drawn with the glyph
// atlas next to the HarfBuzz pipeline's result.
std::vector<textrender::PositionedGlyph> positioned_glyphs(const ParagraphLayoutResult& result);

}  // namespace demo
