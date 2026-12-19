// The text layout pipeline as a demo: "ICU itemizes and breaks, HarfBuzz
// shapes, FreeType rasterizes".
//
// The pipeline itself is in src/textrender (text_layout.hpp is the place to
// start reading: itemize -> shape -> break -> reorder). This file only turns
// its intermediate data into rows for display and compares the result with
// ICU's ParagraphLayout for the same input.
//
// Headers:   "textrender/text_layout.hpp", <unicode/uscript.h>
// Libraries: ICU::uc, harfbuzz::harfbuzz, harfbuzz::icu, Freetype::Freetype
// Docs:      https://harfbuzz.github.io/what-harfbuzz-doesnt-do.html
//            (why itemizing, line breaking and font fallback are the
//            caller's job)
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

#include <unicode/umachine.h>

#include "demos/layout/paragraph_layout.hpp"
#include "textrender/text_layout.hpp"

namespace demo {

// "Arabic (Arab)" for a UScriptCode.
std::string script_label(UScriptCode script);

// Table rows for display: {start, length, text, level, direction, script, font}.
std::vector<std::vector<std::string>> run_rows(const textrender::Paragraph& paragraph,
                                               const textrender::FontCollection& fonts);

// {#, glyph id, cluster, characters of the cluster, advance, x offset, y offset}
std::vector<std::vector<std::string>> glyph_rows(const textrender::Paragraph& paragraph,
                                                 const textrender::ShapedRun& run);

// {#, start, limit, width, runs (visual order)}
std::vector<std::vector<std::string>> line_rows(const textrender::Paragraph& paragraph);

struct PipelineComparison {
    int pipeline_lines = 0, paragraph_layout_lines = 0;
    int pipeline_glyphs = 0, paragraph_layout_glyphs = 0;
    float pipeline_width = 0.0f, paragraph_layout_width = 0.0f;     // widest line
    bool same_glyph_ids = false;    // identical glyph id sequence in drawing order
};

PipelineComparison compare(const textrender::Paragraph& pipeline, const ParagraphLayoutResult& paragraph_layout);

}  // namespace demo
