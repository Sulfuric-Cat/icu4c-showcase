// The text layout pipeline: "ICU itemizes and breaks, HarfBuzz shapes".
//
// Headers:   <unicode/ubidi.h>, <unicode/uscript.h>, <unicode/brkiter.h>,
//            <hb.h>, <hb-icu.h>
// Libraries: ICU::uc, harfbuzz::harfbuzz, harfbuzz::icu (+ font.hpp)
// Shows, in order:
//   1. itemize   split the paragraph into runs that each have ONE bidi
//                embedding level (ubidi), ONE script (uscript, with Common /
//                Inherited characters resolved to their neighbours) and ONE
//                font (fallback by coverage, kept stable inside a grapheme
//                cluster)
//   2. shape     hb_shape() per run: characters -> positioned glyphs,
//                with the script from hb_icu_script_to_script()
//   3. break     choose line ends from ICU's line break opportunities
//   4. reorder   per line, ubidi_setLine + ubidi_getVisualRun give the
//                left-to-right order of the runs
// The result is plain data (glyph ids and positions); rasterizing and
// drawing are in glyph_atlas.hpp and imgui_text.hpp.
// Docs:      https://harfbuzz.github.io/shaping-and-shape-plans.html
//            https://unicode-org.github.io/icu/userguide/transforms/bidi.html
//            https://unicode-org.github.io/icu/userguide/boundaryanalysis/
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <unicode/unistr.h>
#include <unicode/uscript.h>

#include "textrender/font.hpp"

namespace textrender {

// A stretch of text with uniform direction, script and font.
// Indexes are UTF-16 code units into the paragraph.
struct TextRun {
    int32_t start = 0;
    int32_t length = 0;
    int level = 0;                      // bidi embedding level; odd = right-to-left
    UScriptCode script = USCRIPT_COMMON;
    int font = 0;                       // index into the FontCollection
    bool right_to_left() const { return (level & 1) != 0; }
};

struct Glyph {
    uint32_t id = 0;        // glyph index in the run's font (NOT a code point)
    int32_t cluster = 0;    // UTF-16 index of the first character this glyph belongs to
    float advance = 0.0f;   // pixels to move the pen after this glyph
    float x_offset = 0.0f;  // pixels, relative to the pen position
    float y_offset = 0.0f;  // pixels, up is positive
};

// Glyphs are in VISUAL order (left to right), also for right-to-left runs:
// that is how HarfBuzz returns them.
struct ShapedRun {
    TextRun run;
    std::vector<Glyph> glyphs;
    float width = 0.0f;
};

struct PlacedRun {
    ShapedRun shaped;
    float x = 0.0f;         // left edge of the run on its line
};

struct Line {
    int32_t start = 0, limit = 0;   // UTF-16 range of the paragraph on this line
    float x = 0.0f;                 // left edge (right-aligned for RTL paragraphs)
    float baseline = 0.0f;          // y of the baseline, from the top of the paragraph
    float width = 0.0f;
    float ascent = 0.0f, descent = 0.0f;
    std::vector<PlacedRun> runs;    // left to right
};

struct LayoutOptions {
    std::string locale = "en";      // for line breaking and OpenType language features
    int base_direction = -1;        // -1 auto (first strong character), 0 LTR, 1 RTL
    float max_width = 0.0f;         // wrap at this width in pixels; <= 0: only explicit line breaks
    bool use_icu_unicode_funcs = true;  // hb_icu_get_unicode_funcs() vs HarfBuzz's built-in tables
};

struct Paragraph {
    icu::UnicodeString text;
    int paragraph_level = 0;
    std::vector<TextRun> runs;              // itemization of the whole paragraph, logical order
    std::vector<ShapedRun> shaped_runs;     // the same runs shaped before line breaking
    std::vector<int32_t> break_opportunities;   // UTF-16 offsets where a line may end
    std::vector<Line> lines;
    float width = 0.0f, height = 0.0f;
    std::string error;
};

// Step 1 alone.
std::vector<TextRun> itemize(const icu::UnicodeString& text, const FontCollection& fonts, int base_direction,
                             int& paragraph_level, std::string& error);

// Step 2 alone: shapes run.start .. run.start + run.length of `text`. The
// surrounding text is passed to HarfBuzz as context, so joining across the
// run boundary still works.
ShapedRun shape(const icu::UnicodeString& text, const TextRun& run, const FontCollection& fonts,
                const std::string& language, bool use_icu_unicode_funcs);

// All four steps.
Paragraph layout(std::string_view utf8, const FontCollection& fonts, const LayoutOptions& options);

// One glyph ready to draw: which glyph of which font, and where its pen
// position (on the baseline) is. This is the renderer's whole input.
struct PositionedGlyph {
    int font = 0;
    uint32_t id = 0;
    float x = 0.0f, y = 0.0f;   // pen position in pixels, y down, relative to the paragraph's top-left corner
};

// Flattens a Paragraph into pen positions.
std::vector<PositionedGlyph> positioned_glyphs(const Paragraph& paragraph);

}  // namespace textrender
