#include "textrender/text_layout.hpp"

#include <algorithm>
#include <memory>

#include <hb-icu.h>

#include <unicode/brkiter.h>
#include <unicode/locid.h>
#include <unicode/ubidi.h>
#include <unicode/ubrk.h>
#include <unicode/uchar.h>
#include <unicode/utf16.h>

namespace textrender {

namespace {

// Per-UTF-16-unit analysis of the paragraph, shared by itemizing and by the
// per-line work. Owns the paragraph UBiDi object.
struct Analysis {
    const icu::UnicodeString* text = nullptr;
    UBiDi* bidi = nullptr;
    std::vector<UScriptCode> scripts;   // resolved script per code unit
    std::vector<int> fonts;             // font index per code unit

    ~Analysis() {
        if (bidi != nullptr) ubidi_close(bidi);
    }
};

// Characters that should not decide which font a cluster uses: joiners,
// variation selectors and other default-ignorables (no visible glyph needed).
bool is_font_neutral(UChar32 c) {
    return u_hasBinaryProperty(c, UCHAR_DEFAULT_IGNORABLE_CODE_POINT) || u_hasBinaryProperty(c, UCHAR_VARIATION_SELECTOR);
}

// --- script per character ---------------------------------------------------
// uscript_getScript() returns Common for spaces, digits and punctuation and
// Inherited for combining marks. Those must join the run of the text around
// them, otherwise "(" would become a run of its own. Rule used here: take
// the script of the preceding character; leading Common characters take the
// script of the first real letter.
void resolve_scripts(const icu::UnicodeString& text, std::vector<UScriptCode>& scripts) {
    scripts.assign(static_cast<size_t>(text.length()), USCRIPT_COMMON);
    UErrorCode status = U_ZERO_ERROR;
    UScriptCode current = USCRIPT_COMMON;
    int32_t first_real = -1;
    for (int32_t i = 0; i < text.length();) {
        const UChar32 c = text.char32At(i);
        const int32_t next = i + U16_LENGTH(c);
        UScriptCode script = uscript_getScript(c, &status);
        if (script == USCRIPT_COMMON || script == USCRIPT_INHERITED) {
            script = current;
        } else if (current != USCRIPT_COMMON && script != current && uscript_hasScript(c, current)) {
            // Script extensions: the character is also used with the current
            // script (e.g. U+0640 TATWEEL inside Syriac text), so stay in it.
            script = current;
        } else if (first_real < 0) {
            first_real = i;
        }
        current = script;
        for (int32_t k = i; k < next; ++k) scripts[static_cast<size_t>(k)] = script;
        i = next;
    }
    if (first_real > 0) {
        const UScriptCode first = scripts[static_cast<size_t>(first_real)];
        for (int32_t k = 0; k < first_real; ++k) scripts[static_cast<size_t>(k)] = first;
    } else if (first_real < 0) {
        std::fill(scripts.begin(), scripts.end(), USCRIPT_LATIN);   // nothing but Common characters
    }
}

// --- font per character -------------------------------------------------------
// Fallback is decided per grapheme cluster, so that an emoji ZWJ sequence or
// a base letter with its marks never gets split across two fonts.
void resolve_fonts(const icu::UnicodeString& text, const FontCollection& fonts, std::vector<int>& result) {
    result.assign(static_cast<size_t>(text.length()), 0);
    if (fonts.size() == 0) {
        return;
    }
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::BreakIterator> clusters(
        icu::BreakIterator::createCharacterInstance(icu::Locale::getRoot(), status));
    if (U_FAILURE(status) || clusters == nullptr) {
        return;
    }
    clusters->setText(text);

    int current = 0;
    int32_t start = clusters->first();
    for (int32_t limit = clusters->next(); limit != icu::BreakIterator::DONE; start = limit, limit = clusters->next()) {
        // A font qualifies if it has every character of the cluster that
        // needs a glyph.
        auto covers = [&](int font) {
            for (int32_t i = start; i < limit;) {
                const UChar32 c = text.char32At(i);
                i += U16_LENGTH(c);
                if (!is_font_neutral(c) && !fonts.at(font).has_glyph(static_cast<uint32_t>(c))) return false;
            }
            return true;
        };
        int chosen = -1;
        // Whitespace after an emoji: go back to the primary font. The emoji
        // font does have a space, but it is as wide as an emoji.
        const bool space_in_bitmap_font = fonts.at(current).is_bitmap_font() && u_isUWhiteSpace(text.char32At(start));
        if (space_in_bitmap_font && covers(0)) {
            chosen = 0;
        } else if (covers(current)) {
            chosen = current;   // stay with the current font while it works
        } else {
            for (int font = 0; font < fonts.size() && chosen < 0; ++font) {
                if (covers(font)) chosen = font;
            }
        }
        if (chosen < 0) {
            // No single font covers the cluster: fall back on its first character.
            chosen = fonts.font_for(static_cast<uint32_t>(text.char32At(start)), current);
            if (chosen < 0) chosen = 0;     // the primary font will draw its "missing glyph" box
        }
        current = chosen;
        for (int32_t i = start; i < limit; ++i) result[static_cast<size_t>(i)] = chosen;
    }
}

bool analyze(const icu::UnicodeString& text, const FontCollection& fonts, int base_direction, Analysis& analysis,
             std::string& error) {
    analysis.text = &text;
    UErrorCode status = U_ZERO_ERROR;
    analysis.bidi = ubidi_openSized(text.length(), 0, &status);
    const UBiDiLevel level = base_direction == 0 ? 0 : base_direction == 1 ? 1 : UBIDI_DEFAULT_LTR;
    ubidi_setPara(analysis.bidi, text.getBuffer(), text.length(), level, nullptr, &status);
    if (U_FAILURE(status)) {
        error = std::string("ubidi_setPara: ") + u_errorName(status);
        return false;
    }
    resolve_scripts(text, analysis.scripts);
    resolve_fonts(text, fonts, analysis.fonts);
    return true;
}

// Splits [start, limit), which has one bidi level, wherever script or font
// changes. Appends the pieces in logical order.
void split_by_script_and_font(const Analysis& analysis, int32_t start, int32_t limit, int level,
                              std::vector<TextRun>& runs) {
    int32_t run_start = start;
    for (int32_t i = start + 1; i <= limit; ++i) {
        const bool boundary = i == limit ||
                              analysis.scripts[static_cast<size_t>(i)] != analysis.scripts[static_cast<size_t>(run_start)] ||
                              analysis.fonts[static_cast<size_t>(i)] != analysis.fonts[static_cast<size_t>(run_start)];
        if (boundary) {
            TextRun run;
            run.start = run_start;
            run.length = i - run_start;
            run.level = level;
            run.script = analysis.scripts[static_cast<size_t>(run_start)];
            run.font = analysis.fonts[static_cast<size_t>(run_start)];
            runs.push_back(run);
            run_start = i;
        }
    }
}

std::vector<TextRun> logical_runs(const Analysis& analysis) {
    std::vector<TextRun> runs;
    const int32_t length = analysis.text->length();
    for (int32_t position = 0; position < length;) {
        int32_t limit = 0;
        UBiDiLevel level = 0;
        ubidi_getLogicalRun(analysis.bidi, position, &limit, &level);
        split_by_script_and_font(analysis, position, limit, level, runs);
        position = limit;
    }
    return runs;
}

bool is_line_terminator(char16_t c) {
    return c == u'\n' || c == u'\r' || c == 0x2028 || c == 0x2029 || c == 0x000B || c == 0x000C || c == 0x0085;
}

}  // namespace

std::vector<TextRun> itemize(const icu::UnicodeString& text, const FontCollection& fonts, int base_direction,
                             int& paragraph_level, std::string& error) {
    error.clear();
    Analysis analysis;
    if (!analyze(text, fonts, base_direction, analysis, error)) {
        return {};
    }
    paragraph_level = ubidi_getParaLevel(analysis.bidi);
    return logical_runs(analysis);
}

ShapedRun shape(const icu::UnicodeString& text, const TextRun& run, const FontCollection& fonts,
                const std::string& language, bool use_icu_unicode_funcs) {
    ShapedRun shaped;
    shaped.run = run;
    if (run.font < 0 || run.font >= fonts.size() || run.length <= 0) {
        return shaped;
    }
    const Font& font = fonts.at(run.font);

    hb_buffer_t* buffer = hb_buffer_create();
    if (use_icu_unicode_funcs) {
        // Character properties (general category, combining class, script,
        // mirroring, composition) from our ICU instead of HarfBuzz's own
        // tables.
        hb_buffer_set_unicode_funcs(buffer, hb_icu_get_unicode_funcs());
    }
    // The whole paragraph is given with the run as the "item": HarfBuzz sees
    // the characters before and after it as context (important for Arabic
    // joining at run boundaries). Cluster values are then indexes into the
    // paragraph.
    hb_buffer_add_utf16(buffer, reinterpret_cast<const uint16_t*>(text.getBuffer()), text.length(),
                        static_cast<unsigned int>(run.start), run.length);
    hb_buffer_set_direction(buffer, run.right_to_left() ? HB_DIRECTION_RTL : HB_DIRECTION_LTR);
    hb_buffer_set_script(buffer, hb_icu_script_to_script(run.script));     // UScriptCode -> hb_script_t
    hb_buffer_set_language(buffer, hb_language_from_string(language.c_str(), -1));

    hb_shape(font.hb_font(), buffer, nullptr, 0);

    unsigned int count = 0;
    const hb_glyph_info_t* infos = hb_buffer_get_glyph_infos(buffer, &count);
    const hb_glyph_position_t* positions = hb_buffer_get_glyph_positions(buffer, &count);
    shaped.glyphs.reserve(count);
    // hb-ft positions are 26.6 fixed point pixels at the strike's size.
    const float unit = font.scale() / 64.0f;
    for (unsigned int i = 0; i < count; ++i) {
        Glyph glyph;
        glyph.id = infos[i].codepoint;      // after shaping, "codepoint" holds the glyph index
        glyph.cluster = static_cast<int32_t>(infos[i].cluster);
        glyph.advance = static_cast<float>(positions[i].x_advance) * unit;
        glyph.x_offset = static_cast<float>(positions[i].x_offset) * unit;
        glyph.y_offset = static_cast<float>(positions[i].y_offset) * unit;
        shaped.width += glyph.advance;
        shaped.glyphs.push_back(glyph);
    }
    hb_buffer_destroy(buffer);
    return shaped;
}

Paragraph layout(std::string_view utf8, const FontCollection& fonts, const LayoutOptions& options) {
    Paragraph paragraph;
    paragraph.text = icu::UnicodeString::fromUTF8(icu::StringPiece(utf8.data(), static_cast<int32_t>(utf8.size())));
    const icu::UnicodeString& text = paragraph.text;
    if (fonts.size() == 0) {
        paragraph.error = "no fonts loaded";
        return paragraph;
    }

    // ---- 1. itemize ----------------------------------------------------------
    Analysis analysis;
    if (!analyze(text, fonts, options.base_direction, analysis, paragraph.error)) {
        return paragraph;
    }
    paragraph.paragraph_level = ubidi_getParaLevel(analysis.bidi);
    paragraph.runs = logical_runs(analysis);

    // ---- 2. shape every run once, to know how wide each character is ---------
    std::vector<float> advance(static_cast<size_t>(text.length()) + 1, 0.0f);
    for (const TextRun& run : paragraph.runs) {
        ShapedRun shaped = shape(text, run, fonts, options.locale, options.use_icu_unicode_funcs);
        for (const Glyph& glyph : shaped.glyphs) {
            advance[static_cast<size_t>(glyph.cluster)] += glyph.advance;
        }
        paragraph.shaped_runs.push_back(std::move(shaped));
    }

    // ---- 3. line breaking ------------------------------------------------------
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::BreakIterator> breaker(
        icu::BreakIterator::createLineInstance(icu::Locale::forLanguageTag(options.locale, status), status));
    if (U_FAILURE(status) || breaker == nullptr) {
        paragraph.error = std::string("line BreakIterator: ") + u_errorName(status);
        return paragraph;
    }
    breaker->setText(text);

    // Width of [from, to) without trailing spaces (they may hang past the margin).
    auto measure = [&](int32_t from, int32_t to) {
        while (to > from && (u_isUWhiteSpace(text[to - 1]) || is_line_terminator(text[to - 1]))) --to;
        float width = 0.0f;
        for (int32_t i = from; i < to; ++i) width += advance[static_cast<size_t>(i)];
        return width;
    };

    std::vector<std::pair<int32_t, int32_t>> line_ranges;
    int32_t line_start = 0;
    int32_t last_fit = -1;      // last opportunity that still fits on the current line
    breaker->first();
    for (int32_t opportunity = breaker->next(); opportunity != icu::BreakIterator::DONE; opportunity = breaker->next()) {
        paragraph.break_opportunities.push_back(opportunity);
        const int32_t rule_status = breaker->getRuleStatus();
        const bool mandatory = rule_status >= UBRK_LINE_HARD && rule_status < UBRK_LINE_HARD_LIMIT;

        if (options.max_width > 0.0f && measure(line_start, opportunity) > options.max_width && last_fit > line_start) {
            // Too long: end the line at the last opportunity that fitted.
            line_ranges.emplace_back(line_start, last_fit);
            line_start = last_fit;
        }
        last_fit = opportunity;
        if (mandatory || opportunity == text.length()) {
            line_ranges.emplace_back(line_start, opportunity);
            line_start = opportunity;
            last_fit = -1;
        }
    }
    if (line_ranges.empty()) {
        line_ranges.emplace_back(0, text.length());     // empty paragraph: one empty line
    }

    // ---- 4. per line: visual order, final shaping, positions ---------------------
    UBiDi* line_bidi = ubidi_openSized(text.length(), 0, &status);
    float y = 0.0f;
    for (const auto& range : line_ranges) {
        Line line;
        line.start = range.first;
        line.limit = range.second;
        line.ascent = fonts.at(0).ascent();
        line.descent = fonts.at(0).descent();

        // Do not shape the line terminator itself.
        int32_t visible_limit = line.limit;
        while (visible_limit > line.start && is_line_terminator(text[visible_limit - 1])) --visible_limit;

        if (visible_limit > line.start) {
            // ubidi_setLine applies the rules that depend on where the line
            // ends (trailing whitespace takes the paragraph direction).
            status = U_ZERO_ERROR;
            ubidi_setLine(analysis.bidi, line.start, visible_limit, line_bidi, &status);
            const int32_t visual_count = U_SUCCESS(status) ? ubidi_countRuns(line_bidi, &status) : 0;
            float x = 0.0f;
            for (int32_t v = 0; v < visual_count; ++v) {
                int32_t logical_start = 0, length = 0;
                const UBiDiDirection direction = ubidi_getVisualRun(line_bidi, v, &logical_start, &length);
                logical_start += line.start;    // relative to the line -> relative to the paragraph
                const int level = ubidi_getLevelAt(line_bidi, logical_start - line.start);

                std::vector<TextRun> pieces;
                split_by_script_and_font(analysis, logical_start, logical_start + length, level, pieces);
                if (direction == UBIDI_RTL) {
                    std::reverse(pieces.begin(), pieces.end());     // right-to-left: last piece is leftmost
                }
                for (const TextRun& piece : pieces) {
                    PlacedRun placed;
                    placed.shaped = shape(text, piece, fonts, options.locale, options.use_icu_unicode_funcs);
                    placed.x = x;
                    x += placed.shaped.width;
                    const Font& font = fonts.at(piece.font);
                    line.ascent = std::max(line.ascent, font.ascent());
                    line.descent = std::max(line.descent, font.descent());
                    line.runs.push_back(std::move(placed));
                }
            }
            line.width = x;
        }

        // Right-to-left paragraphs are aligned to the right margin.
        if ((paragraph.paragraph_level & 1) != 0 && options.max_width > 0.0f) {
            line.x = std::max(0.0f, options.max_width - line.width);
        }
        line.baseline = y + line.ascent;
        y += line.ascent + line.descent;
        paragraph.width = std::max(paragraph.width, line.x + line.width);
        paragraph.lines.push_back(std::move(line));
    }
    ubidi_close(line_bidi);
    paragraph.height = y;
    return paragraph;
}

std::vector<PositionedGlyph> positioned_glyphs(const Paragraph& paragraph) {
    std::vector<PositionedGlyph> result;
    for (const Line& line : paragraph.lines) {
        for (const PlacedRun& placed : line.runs) {
            float pen = line.x + placed.x;
            for (const Glyph& glyph : placed.shaped.glyphs) {
                PositionedGlyph positioned;
                positioned.font = placed.shaped.run.font;
                positioned.id = glyph.id;
                positioned.x = pen + glyph.x_offset;
                positioned.y = line.baseline - glyph.y_offset;  // HarfBuzz offsets are y-up
                result.push_back(positioned);
                pen += glyph.advance;
            }
        }
    }
    return result;
}

}  // namespace textrender
