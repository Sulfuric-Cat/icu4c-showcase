#include "demos/layout/text_pipeline.hpp"

#include <algorithm>
#include <cstdio>

#include <unicode/uscript.h>
#include <unicode/unistr.h>
#include <unicode/utf16.h>

#include "common/icu_text.hpp"

namespace demo {

static std::string number(float value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.2f", value);
    return buffer;
}

std::string script_label(UScriptCode script) {
    return std::string(uscript_getName(script)) + " (" + uscript_getShortName(script) + ")";
}

std::vector<std::vector<std::string>> run_rows(const textrender::Paragraph& paragraph,
                                               const textrender::FontCollection& fonts) {
    std::vector<std::vector<std::string>> rows;
    for (const textrender::TextRun& run : paragraph.runs) {
        rows.push_back({std::to_string(run.start), std::to_string(run.length),
                        showcase::to_utf8(paragraph.text.tempSubString(run.start, run.length)),
                        std::to_string(run.level), run.right_to_left() ? "RTL" : "LTR", script_label(run.script),
                        run.font < fonts.size() ? fonts.at(run.font).name() : "?"});
    }
    return rows;
}

std::vector<std::vector<std::string>> glyph_rows(const textrender::Paragraph& paragraph,
                                                 const textrender::ShapedRun& run) {
    std::vector<std::vector<std::string>> rows;
    // A cluster runs from its index to the next larger cluster index used in
    // the run (or the end of the run).
    std::vector<int32_t> starts;
    for (const textrender::Glyph& glyph : run.glyphs) starts.push_back(glyph.cluster);
    std::sort(starts.begin(), starts.end());
    starts.erase(std::unique(starts.begin(), starts.end()), starts.end());
    int index = 0;
    for (const textrender::Glyph& glyph : run.glyphs) {
        const auto next = std::upper_bound(starts.begin(), starts.end(), glyph.cluster);
        const int32_t limit = next != starts.end() ? *next : run.run.start + run.run.length;
        rows.push_back({std::to_string(index++), std::to_string(glyph.id), std::to_string(glyph.cluster),
                        showcase::to_utf8(paragraph.text.tempSubStringBetween(glyph.cluster, limit)),
                        number(glyph.advance), number(glyph.x_offset), number(glyph.y_offset)});
    }
    return rows;
}

std::vector<std::vector<std::string>> line_rows(const textrender::Paragraph& paragraph) {
    std::vector<std::vector<std::string>> rows;
    int index = 0;
    for (const textrender::Line& line : paragraph.lines) {
        std::string runs;
        for (const textrender::PlacedRun& placed : line.runs) {
            runs += "[" + showcase::to_utf8(paragraph.text.tempSubString(placed.shaped.run.start, placed.shaped.run.length)) + "] ";
        }
        rows.push_back({std::to_string(index++), std::to_string(line.start), std::to_string(line.limit),
                        number(line.width), runs});
    }
    return rows;
}

PipelineComparison compare(const textrender::Paragraph& pipeline, const ParagraphLayoutResult& paragraph_layout) {
    PipelineComparison result;
    std::vector<uint32_t> ours, theirs;
    result.pipeline_lines = static_cast<int>(pipeline.lines.size());
    for (const textrender::Line& line : pipeline.lines) {
        result.pipeline_width = std::max(result.pipeline_width, line.width);
        for (const textrender::PlacedRun& placed : line.runs) {
            for (const textrender::Glyph& glyph : placed.shaped.glyphs) ours.push_back(glyph.id);
        }
    }
    result.paragraph_layout_lines = static_cast<int>(paragraph_layout.lines.size());
    for (const ParagraphLayoutLine& line : paragraph_layout.lines) {
        result.paragraph_layout_width = std::max(result.paragraph_layout_width, line.width);
        for (const ParagraphLayoutRun& run : line.runs) {
            for (const uint32_t id : run.glyphs) {
                if (id < 0xFFFE) theirs.push_back(id);
            }
        }
    }
    result.pipeline_glyphs = static_cast<int>(ours.size());
    result.paragraph_layout_glyphs = static_cast<int>(theirs.size());
    result.same_glyph_ids = ours == theirs;
    return result;
}

}  // namespace demo
