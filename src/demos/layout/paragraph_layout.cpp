#include "demos/layout/paragraph_layout.hpp"

#include <map>
#include <memory>

#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_TRUETYPE_TABLES_H

#include <layout/LEFontInstance.h>
#include <layout/ParagraphLayout.h>
#include <layout/RunArrays.h>
#include <unicode/ubidi.h>
#include <unicode/unistr.h>

namespace demo {

namespace {

// LEFontInstance is the layout engine's view of a font. With icu-le-hb the
// engine reads the OpenType tables itself (through HarfBuzz), so the
// important methods are getFontTable(), getUnitsPerEM() and the pixel size;
// the glyph mapping and advance methods remain for API compatibility.
class FreeTypeFontInstance : public icu::LEFontInstance {
public:
    explicit FreeTypeFontInstance(const textrender::Font& font) : font_(font) {}

    // Returns a pointer to the raw bytes of an sfnt table ('GSUB', 'cmap',
    // ...), or nullptr if the font has no such table. The bytes must stay
    // valid for the lifetime of the font instance, so they are cached.
    const void* getFontTable(LETag tag, size_t& length) const override {
        const auto cached = tables_.find(tag);
        if (cached != tables_.end()) {
            length = cached->second.size();
            return cached->second.empty() ? nullptr : cached->second.data();
        }
        std::vector<unsigned char>& table = tables_[tag];
        FT_ULong size = 0;
        // First call with a null buffer asks for the table's length.
        if (FT_Load_Sfnt_Table(font_.face(), tag, 0, nullptr, &size) == 0 && size > 0) {
            table.resize(size);
            if (FT_Load_Sfnt_Table(font_.face(), tag, 0, table.data(), &size) != 0) {
                table.clear();
            }
        }
        length = table.size();
        return table.empty() ? nullptr : table.data();
    }

    // Design units per em. FT_Face::units_per_EM is only meaningful for
    // scalable faces; a bitmap-only font such as Noto Color Emoji still has
    // the value in its 'head' table, which is what the layout engine needs
    // to scale that font's advances.
    le_int32 getUnitsPerEM() const override {
        const TT_Header* head = static_cast<const TT_Header*>(FT_Get_Sfnt_Table(font_.face(), FT_SFNT_HEAD));
        if (head != nullptr && head->Units_Per_EM != 0) {
            return head->Units_Per_EM;
        }
        return font_.face()->units_per_EM != 0 ? font_.face()->units_per_EM : 1000;
    }

    LEGlyphID mapCharToGlyph(LEUnicode32 ch) const override {
        return FT_Get_Char_Index(font_.face(), static_cast<FT_ULong>(ch));
    }

    void getGlyphAdvance(LEGlyphID glyph, LEPoint& advance) const override {
        advance.fX = 0.0f;
        advance.fY = 0.0f;
        if (FT_Load_Glyph(font_.face(), LE_GET_GLYPH(glyph), FT_LOAD_NO_HINTING | FT_LOAD_COLOR) == 0) {
            advance.fX = static_cast<float>(font_.face()->glyph->advance.x) / 64.0f * font_.scale();
        }
    }

    // Glyph outline points (for hinted attachment); not provided.
    le_bool getGlyphPoint(LEGlyphID, le_int32, LEPoint&) const override { return false; }

    float getXPixelsPerEm() const override { return font_.pixel_size(); }
    float getYPixelsPerEm() const override { return font_.pixel_size(); }
    float getScaleFactorX() const override { return 1.0f; }
    float getScaleFactorY() const override { return 1.0f; }

    le_int32 getAscent() const override { return static_cast<le_int32>(font_.ascent() + 0.5f); }
    le_int32 getDescent() const override { return static_cast<le_int32>(font_.descent() + 0.5f); }
    le_int32 getLeading() const override {
        const float leading = font_.line_height() - font_.ascent() - font_.descent();
        return leading > 0.0f ? static_cast<le_int32>(leading + 0.5f) : 0;
    }

private:
    const textrender::Font& font_;
    mutable std::map<LETag, std::vector<unsigned char>> tables_;
};

}  // namespace

ParagraphLayoutResult paragraph_layout(std::string_view utf8, const textrender::FontCollection& fonts, float width,
                                       int base_direction) {
    ParagraphLayoutResult result;
    const icu::UnicodeString text =
        icu::UnicodeString::fromUTF8(icu::StringPiece(utf8.data(), static_cast<int32_t>(utf8.size())));
    if (fonts.size() == 0 || text.isEmpty()) {
        result.error = fonts.size() == 0 ? "no fonts loaded" : "";
        return result;
    }

    std::vector<std::unique_ptr<FreeTypeFontInstance>> instances;
    for (int i = 0; i < fonts.size(); ++i) {
        instances.push_back(std::make_unique<FreeTypeFontInstance>(fonts.at(i)));
    }

    // Font runs: which font to use up to which character index.
    // ParagraphLayout finds bidi levels and scripts on its own, but font
    // fallback is the caller's job. The itemizer of the pipeline provides it.
    int paragraph_level = 0;
    std::string error;
    const std::vector<textrender::TextRun> runs = textrender::itemize(text, fonts, base_direction, paragraph_level, error);
    if (!error.empty()) {
        result.error = error;
        return result;
    }
    icu::FontRuns font_runs(0);
    for (size_t i = 0; i < runs.size(); ++i) {
        const bool last_of_font = i + 1 == runs.size() || runs[i + 1].font != runs[i].font;
        if (last_of_font) {
            font_runs.add(instances[static_cast<size_t>(runs[i].font)].get(), runs[i].start + runs[i].length);
        }
    }

    LEErrorCode status = LE_NO_ERROR;
    const UBiDiLevel level = base_direction == 0 ? 0 : base_direction == 1 ? 1 : UBIDI_DEFAULT_LTR;
    // The layout keeps pointers to the text and the run arrays: both must
    // outlive it. Level, script and locale runs are optional (nullptr).
    icu::ParagraphLayout layout(text.getBuffer(), text.length(), &font_runs, nullptr, nullptr, nullptr, level,
                                /*vertical=*/false, status);
    if (LE_FAILURE(status)) {
        result.error = "ParagraphLayout failed with LEErrorCode " + std::to_string(static_cast<int>(status));
        return result;
    }
    result.paragraph_level = layout.getParagraphLevel();

    // nextLine() returns one line at a time, as much text as fits in
    // `width`; the caller owns each Line. A width <= 0 returns the rest of
    // the paragraph as one line.
    for (;;) {
        const std::unique_ptr<icu::ParagraphLayout::Line> line(layout.nextLine(width));
        if (line == nullptr) {
            break;
        }
        ParagraphLayoutLine out_line;
        out_line.ascent = static_cast<float>(line->getAscent());
        out_line.descent = static_cast<float>(line->getDescent());
        out_line.leading = static_cast<float>(line->getLeading());
        out_line.width = static_cast<float>(line->getWidth());

        for (le_int32 r = 0; r < line->countRuns(); ++r) {
            const icu::ParagraphLayout::VisualRun* run = line->getVisualRun(r);    // owned by the line
            ParagraphLayoutRun out_run;
            out_run.right_to_left = run->getDirection() == UBIDI_RTL;
            for (int i = 0; i < fonts.size(); ++i) {
                if (run->getFont() == instances[static_cast<size_t>(i)].get()) out_run.font = i;
            }
            out_run.font_name = fonts.at(out_run.font).name();

            const le_int32 count = run->getGlyphCount();
            const LEGlyphID* glyphs = run->getGlyphs();
            const float* positions = run->getPositions();          // x, y pairs; count + 1 of them
            const le_int32* char_map = run->getGlyphToCharMap();
            for (le_int32 g = 0; g < count; ++g) {
                const uint32_t id = LE_GET_GLYPH(glyphs[g]);
                out_run.glyphs.push_back(id);
                out_run.char_indices.push_back(char_map[g]);
                // 0xFFFF / 0xFFFE are "deleted glyph" fillers: the old
                // LayoutEngine API promises one glyph per UTF-16 unit.
                if (id < 0xFFFE) ++out_run.real_glyph_count;
            }
            for (le_int32 g = 0; g <= count; ++g) {
                out_run.x.push_back(positions[2 * g]);
                out_run.y.push_back(positions[2 * g + 1]);
            }
            result.real_glyph_count += out_run.real_glyph_count;
            out_line.runs.push_back(std::move(out_run));
        }
        result.height += out_line.ascent + out_line.descent + out_line.leading;
        result.lines.push_back(std::move(out_line));
    }
    return result;
}

std::vector<textrender::PositionedGlyph> positioned_glyphs(const ParagraphLayoutResult& result) {
    std::vector<textrender::PositionedGlyph> glyphs;
    float top = 0.0f;
    for (const ParagraphLayoutLine& line : result.lines) {
        const float baseline = top + line.ascent;
        for (const ParagraphLayoutRun& run : line.runs) {
            for (size_t g = 0; g < run.glyphs.size(); ++g) {
                if (run.glyphs[g] >= 0xFFFE) continue;     // filler
                textrender::PositionedGlyph glyph;
                glyph.font = run.font;
                glyph.id = run.glyphs[g];
                glyph.x = run.x[g];
                glyph.y = baseline + run.y[g];      // icu-le-hb positions are already y-down
                glyphs.push_back(glyph);
            }
        }
        top += line.ascent + line.descent + line.leading;
    }
    return glyphs;
}

}  // namespace demo
