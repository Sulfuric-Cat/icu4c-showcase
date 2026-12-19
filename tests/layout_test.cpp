// Tests for the text layout pipeline (src/textrender), ICU ParagraphLayout
// and hb-icu. They use the Noto fonts downloaded at configure time and run
// without a window: itemizing, shaping, line layout and the glyph atlas have
// no dependency on ImGui or OpenGL.
#include "check.hpp"

#include <string>
#include <vector>

#include <unicode/unistr.h>
#include <unicode/uscript.h>

#include "demos/layout/hb_icu.hpp"
#include "demos/layout/paragraph_layout.hpp"
#include "demos/layout/text_pipeline.hpp"
#include "textrender/font.hpp"
#include "textrender/glyph_atlas.hpp"
#include "textrender/text_layout.hpp"

using namespace textrender;
using std::string;

// Fallback order of add_noto_fonts().
enum { kLatin = 0, kArabic = 1, kHebrew = 2, kDevanagari = 3, kThai = 4, kKhmer = 5, kCjk = 6, kEmoji = 7 };

static FontCollection& fonts() {
    static FontCollection* collection = nullptr;
    if (collection == nullptr) {
        collection = new FontCollection();
        add_noto_fonts(*collection, ICU_SHOWCASE_FONT_DIR, 32.0f);
    }
    return *collection;
}

static icu::UnicodeString utf16(const char* utf8) {
    return icu::UnicodeString::fromUTF8(utf8);
}

static void test_fonts() {
    CHECK_EQ(fonts().size(), 8);
    if (fonts().size() != 8) return;
    CHECK_EQ(fonts().at(kLatin).name(), string("NotoSans-Regular.ttf"));
    CHECK(fonts().at(kLatin).has_glyph('A'));
    CHECK(!fonts().at(kLatin).has_glyph(0x0633));       // ARABIC LETTER SEEN
    CHECK_EQ(fonts().font_for(0x0633, kLatin), kArabic);
    CHECK_EQ(fonts().font_for(0x05D0, kLatin), kHebrew);
    CHECK_EQ(fonts().font_for(0xD55C, kLatin), kCjk);   // Hangul syllable
    CHECK_EQ(fonts().font_for(0x1F600, kLatin), kEmoji);
    CHECK_EQ(fonts().font_for(0x10FFFD, kLatin), -1);   // private use: no font
    CHECK(fonts().at(kEmoji).is_bitmap_font());         // one 109 px strike, scaled
    CHECK(!fonts().at(kLatin).is_bitmap_font());
    CHECK(fonts().at(kLatin).ascent() > 20.0f && fonts().at(kLatin).descent() > 0.0f);

    FontCollection broken;
    string error;
    CHECK(!broken.add("no/such/font.ttf", 20.0f, error));
    CHECK(!error.empty());
}

static void test_itemize() {
    int level = -1;
    string error;
    // "abc " | Hebrew
    const icu::UnicodeString mixed = utf16("abc אבג");
    const std::vector<TextRun> runs = itemize(mixed, fonts(), -1, level, error);
    CHECK(error.empty());
    CHECK_EQ(level, 0);
    CHECK_EQ(runs.size(), size_t{2});
    if (runs.size() == 2) {
        CHECK_EQ(runs[0].start, 0);
        CHECK_EQ(runs[0].length, 4);            // the space stays with the Latin run
        CHECK_EQ(runs[0].level, 0);
        CHECK(runs[0].script == USCRIPT_LATIN);
        CHECK_EQ(runs[0].font, kLatin);
        CHECK_EQ(runs[1].start, 4);
        CHECK_EQ(runs[1].length, 3);
        CHECK_EQ(runs[1].level, 1);
        CHECK(runs[1].right_to_left());
        CHECK(runs[1].script == USCRIPT_HEBREW);
        CHECK_EQ(runs[1].font, kHebrew);
    }

    // An emoji ZWJ sequence is one cluster and must stay in one font.
    const icu::UnicodeString family = utf16("a👩‍👩‍👧‍👦");
    const std::vector<TextRun> emoji_runs = itemize(family, fonts(), -1, level, error);
    CHECK_EQ(emoji_runs.size(), size_t{2});
    if (emoji_runs.size() == 2) {
        CHECK_EQ(emoji_runs[1].font, kEmoji);
        CHECK_EQ(emoji_runs[1].length, family.length() - 1);
    }

    // Numbers inside Arabic get their own (even) level but keep the script.
    const std::vector<TextRun> arabic = itemize(utf16("سلام 123"), fonts(), -1, level, error);
    CHECK_EQ(level, 1);
    CHECK(arabic.size() >= size_t{2});
    if (arabic.size() >= 2) {
        CHECK_EQ(arabic.front().level, 1);
        CHECK_EQ(arabic.back().level, 2);
        CHECK(arabic.back().script == USCRIPT_ARABIC);
    }

    // Base direction can be forced.
    itemize(utf16("abc"), fonts(), 1, level, error);
    CHECK_EQ(level, 1);
}

static void test_shape() {
    int level = 0;
    string error;

    // Arabic: letters take joining forms, and the output is in visual order.
    // (Whether lam + alef becomes one ligature glyph or two joined glyphs is
    // the font's choice; Noto Sans Arabic uses two.)
    const icu::UnicodeString salam = utf16("سلام");
    const std::vector<TextRun> runs = itemize(salam, fonts(), -1, level, error);
    CHECK_EQ(runs.size(), size_t{1});
    const ShapedRun arabic = shape(salam, runs[0], fonts(), "ar", true);
    CHECK(arabic.glyphs.size() == size_t{3} || arabic.glyphs.size() == size_t{4});
    CHECK(arabic.width > 0.0f);
    if (!arabic.glyphs.empty()) {
        CHECK(arabic.glyphs.front().cluster > arabic.glyphs.back().cluster);    // leftmost glyph = last letter
        // The glyph for the first letter is a contextual (initial) form, not
        // the font's default glyph for U+0633.
        const uint32_t nominal_seen = FT_Get_Char_Index(fonts().at(kArabic).face(), 0x0633);
        CHECK(arabic.glyphs.back().id != nominal_seen);
        CHECK_EQ(arabic.glyphs.back().cluster, 0);
    }
    // The same letter alone keeps its default (isolated) glyph.
    const icu::UnicodeString seen = utf16("س");
    const ShapedRun isolated = shape(seen, itemize(seen, fonts(), -1, level, error)[0], fonts(), "ar", true);
    CHECK_EQ(isolated.glyphs.size(), size_t{1});
    CHECK_EQ(isolated.glyphs[0].id, static_cast<uint32_t>(FT_Get_Char_Index(fonts().at(kArabic).face(), 0x0633)));

    // Devanagari: conjunct + reordered vowel sign.
    const icu::UnicodeString kshi = utf16("क्षि");      // ka, virama, ssa, vowel sign i
    const std::vector<TextRun> deva = itemize(kshi, fonts(), -1, level, error);
    CHECK_EQ(deva.size(), size_t{1});
    CHECK(deva[0].script == USCRIPT_DEVANAGARI);
    const ShapedRun conjunct = shape(kshi, deva[0], fonts(), "hi", true);
    CHECK(conjunct.glyphs.size() < size_t{4});          // ka + virama + ssa became one glyph
    CHECK(!conjunct.glyphs.empty());
    for (const Glyph& glyph : conjunct.glyphs) {
        CHECK_EQ(glyph.cluster, 0);                     // the whole syllable is one cluster
    }

    // Emoji ZWJ sequence: seven code points, one glyph.
    const icu::UnicodeString family = utf16("👩‍👩‍👧‍👦");
    const std::vector<TextRun> emoji = itemize(family, fonts(), -1, level, error);
    CHECK_EQ(emoji.size(), size_t{1});
    const ShapedRun one = shape(family, emoji[0], fonts(), "en", true);
    CHECK_EQ(one.glyphs.size(), size_t{1});
    CHECK(one.width > 20.0f && one.width < 60.0f);      // scaled from the 109 px strike to about 32 px

    // Thai: marks stack on their base (zero advance, non-zero offset or own glyph).
    const icu::UnicodeString thai = utf16("น้ำ");
    const std::vector<TextRun> thai_runs = itemize(thai, fonts(), -1, level, error);
    CHECK_EQ(thai_runs.size(), size_t{1});
    CHECK_EQ(thai_runs[0].font, kThai);
    CHECK(!shape(thai, thai_runs[0], fonts(), "th", true).glyphs.empty());
}

static void test_layout() {
    LayoutOptions options;
    const string text = "Hello world, this is a long line of text that must wrap several times.";

    options.max_width = 0.0f;
    const Paragraph single = layout(text, fonts(), options);
    CHECK(single.error.empty());
    CHECK_EQ(single.lines.size(), size_t{1});
    CHECK(single.width > 300.0f);
    CHECK(!single.break_opportunities.empty());

    options.max_width = 260.0f;
    const Paragraph wrapped = layout(text, fonts(), options);
    CHECK(wrapped.lines.size() > size_t{2});
    int32_t expected_start = 0;
    size_t glyph_total = 0;
    for (const Line& line : wrapped.lines) {
        CHECK_EQ(line.start, expected_start);           // lines are contiguous
        CHECK(line.width <= options.max_width + 0.5f);
        expected_start = line.limit;
        for (const PlacedRun& run : line.runs) glyph_total += run.shaped.glyphs.size();
    }
    CHECK_EQ(expected_start, wrapped.text.length());
    CHECK_EQ(positioned_glyphs(wrapped).size(), glyph_total);
    CHECK(wrapped.height > wrapped.lines.size() * 30.0f);

    // Explicit line breaks.
    options.max_width = 0.0f;
    CHECK_EQ(layout("one\ntwo\nthree", fonts(), options).lines.size(), size_t{3});

    // Mixed directions on one line: "abc " | Hebrew | " " | "def", left to
    // right on screen. (The space after the Hebrew word is left-to-right
    // like the paragraph but stays in the Hebrew font, so it is its own run.)
    const Paragraph mixed = layout("abc אבג def", fonts(), options);
    CHECK_EQ(mixed.lines.size(), size_t{1});
    if (mixed.lines.size() == 1) {
        const std::vector<PlacedRun>& runs = mixed.lines[0].runs;
        CHECK_EQ(runs.size(), size_t{4});
        if (runs.size() == 4) {
            CHECK(runs[0].x < runs[1].x && runs[1].x < runs[2].x && runs[2].x < runs[3].x);
            CHECK(!runs[0].shaped.run.right_to_left());
            CHECK(runs[1].shaped.run.right_to_left());
            CHECK_EQ(runs[1].shaped.run.start, 4);
            CHECK_EQ(runs[1].shaped.run.font, static_cast<int>(kHebrew));
            CHECK(!runs[3].shaped.run.right_to_left());
            CHECK_EQ(runs[3].shaped.run.start, 8);
        }
    }

    // A right-to-left paragraph: the Latin word is the LEFTMOST run, and the
    // line is aligned to the right margin.
    options.max_width = 500.0f;
    const Paragraph rtl = layout("אבג abc", fonts(), options);
    CHECK_EQ(rtl.paragraph_level, 1);
    if (rtl.lines.size() == 1 && !rtl.lines[0].runs.empty()) {
        CHECK(rtl.lines[0].x > 0.0f);
        CHECK(!rtl.lines[0].runs.front().shaped.run.right_to_left());
        CHECK(rtl.lines[0].runs.back().shaped.run.right_to_left());
    }

    // Thai wraps although it has no spaces (dictionary-based opportunities).
    options.max_width = 200.0f;
    options.locale = "th";
    CHECK(layout("ภาษาไทยไม่มีช่องว่างระหว่างคำจึงต้องใช้พจนานุกรม", fonts(), options).lines.size() > size_t{1});
}

static void test_atlas() {
    GlyphAtlas atlas(512);
    const unsigned initial_generation = atlas.generation();
    const uint32_t letter = FT_Get_Char_Index(fonts().at(kLatin).face(), 'A');
    const AtlasGlyph* a = atlas.get(fonts(), kLatin, letter);
    CHECK(a != nullptr);
    if (a == nullptr) return;
    CHECK(a->width > 5 && a->height > 10);
    CHECK(!a->color);
    CHECK(atlas.generation() != initial_generation);
    CHECK(atlas.get(fonts(), kLatin, letter) == a);     // cached

    // Coverage glyph: white pixels, coverage in alpha.
    bool has_ink = false;
    for (int y = 0; y < a->height; ++y) {
        for (int x = 0; x < a->width; ++x) {
            const uint8_t* pixel = &atlas.pixels()[(static_cast<size_t>(a->y + y) * 512 + static_cast<size_t>(a->x + x)) * 4];
            if (pixel[3] > 200) {
                has_ink = true;
                CHECK_EQ(static_cast<int>(pixel[0]), 255);
            }
        }
    }
    CHECK(has_ink);

    // Color emoji: needs FreeType's PNG support (CBDT), scaled to the font size.
    const uint32_t grin = FT_Get_Char_Index(fonts().at(kEmoji).face(), 0x1F600);
    const AtlasGlyph* emoji = atlas.get(fonts(), kEmoji, grin);
    CHECK(emoji != nullptr);
    if (emoji != nullptr) {
        CHECK(emoji->color);
        CHECK(emoji->width >= 24 && emoji->width <= 48);
        bool has_color = false;
        for (int y = 0; y < emoji->height && !has_color; ++y) {
            for (int x = 0; x < emoji->width && !has_color; ++x) {
                const uint8_t* pixel = &atlas.pixels()[(static_cast<size_t>(emoji->y + y) * 512 + static_cast<size_t>(emoji->x + x)) * 4];
                has_color = pixel[3] > 200 && pixel[0] > pixel[2] + 40;     // the yellow face: red well above blue
            }
        }
        CHECK(has_color);
    }

    // A space has a glyph but nothing to draw.
    const AtlasGlyph* space = atlas.get(fonts(), kLatin, FT_Get_Char_Index(fonts().at(kLatin).face(), ' '));
    CHECK(space != nullptr && space->width == 0);

    // Filling the atlas restarts it instead of failing.
    GlyphAtlas tiny(64);
    for (uint32_t id = 30; id < 90; ++id) tiny.get(fonts(), kLatin, id);
    CHECK(tiny.clear_count() > 0u);
}

static void test_paragraph_layout() {
    const demo::ParagraphLayoutResult latin = demo::paragraph_layout("Hello world", fonts(), 0.0f, -1);
    CHECK(latin.error.empty());
    CHECK_EQ(latin.lines.size(), size_t{1});
    CHECK_EQ(latin.real_glyph_count, 11);

    LayoutOptions options;
    const demo::PipelineComparison same = demo::compare(layout("Hello world", fonts(), options), latin);
    CHECK_EQ(same.pipeline_glyphs, same.paragraph_layout_glyphs);
    CHECK(same.same_glyph_ids);

    const demo::ParagraphLayoutResult mixed = demo::paragraph_layout("Hello سلام", fonts(), 0.0f, -1);
    CHECK(mixed.error.empty());
    CHECK_EQ(mixed.paragraph_level, 0);
    bool has_rtl = false, has_ltr = false;
    for (const demo::ParagraphLayoutLine& line : mixed.lines) {
        for (const demo::ParagraphLayoutRun& run : line.runs) {
            (run.right_to_left ? has_rtl : has_ltr) = true;
            CHECK_EQ(run.x.size(), run.glyphs.size() + 1);
            if (run.right_to_left) CHECK_EQ(run.font, static_cast<int>(kArabic));
        }
    }
    CHECK(has_rtl && has_ltr);
    // Same Arabic shaping as the pipeline: 3 glyphs for the 4 letters.
    const demo::PipelineComparison arabic = demo::compare(layout("Hello سلام", fonts(), options), mixed);
    CHECK_EQ(arabic.pipeline_glyphs, arabic.paragraph_layout_glyphs);

    // The bitmap-only emoji font must scale like the others (its units per
    // em come from the 'head' table): three words and two emoji fit easily.
    const demo::ParagraphLayoutResult emoji = demo::paragraph_layout("aaa 😀 bbb 😀 ccc", fonts(), 760.0f, -1);
    CHECK_EQ(emoji.lines.size(), size_t{1});
    if (emoji.lines.size() == 1) {
        CHECK(emoji.lines[0].width > 150.0f && emoji.lines[0].width < 400.0f);
    }

    const demo::ParagraphLayoutResult wrapped = demo::paragraph_layout(
        "Hello world, this is a long line of text that must wrap several times.", fonts(), 260.0f, -1);
    CHECK(wrapped.lines.size() > size_t{2});
    CHECK(!demo::positioned_glyphs(wrapped).empty());
    CHECK(!demo::run_rows(layout("abc אבג", fonts(), options), fonts()).empty());
}

static void test_hb_icu() {
    const demo::UnicodeVersions versions = demo::unicode_versions();
    CHECK_EQ(versions.harfbuzz, string("15.2.0"));
    CHECK(versions.icu.rfind("79.", 0) == 0);
    CHECK(versions.harfbuzz_unicode.rfind("18.", 0) == 0);
    CHECK(versions.icu_unicode.rfind("18.", 0) == 0);

    // Same Unicode version on both sides: the two sets of functions agree.
    int compared = 0;
    const std::vector<demo::PropertyDifference> differences = demo::compare_unicode_funcs(0x0000, 0x2FFF, 20, compared);
    CHECK_EQ(compared, 0x3000);
    CHECK(differences.empty());
    for (const demo::PropertyDifference& difference : differences) {
        std::printf("  U+%04X %s: built-in %s, ICU %s\n", static_cast<unsigned>(difference.code_point),
                    difference.property.c_str(), difference.builtin.c_str(), difference.icu.c_str());
    }

    const demo::ShapingComparison shaping =
        demo::compare_shaping("The Arabic for peace is سلام, in Hindi शांति, Thai สันติภาพ.", fonts(), "en");
    CHECK(shaping.identical);
    CHECK(shaping.builtin_glyphs > 30);

    const std::vector<demo::ScriptMapping> mappings = demo::script_mappings("aب");
    CHECK_EQ(mappings.size(), size_t{2});
    if (mappings.size() == 2) {
        CHECK_EQ(mappings[0].harfbuzz_tag, string("Latn"));
        CHECK_EQ(mappings[1].harfbuzz_tag, string("Arab"));
        CHECK(mappings[0].round_trips && mappings[1].round_trips);
    }
}

int main() {
    // The section name is printed first so that a crash can be located.
    const struct { const char* name; void (*run)(); } sections[] = {
        {"fonts", test_fonts},   {"itemize", test_itemize},                   {"shape", test_shape},
        {"layout", test_layout}, {"atlas", test_atlas},                       {"paragraph layout", test_paragraph_layout},
        {"hb-icu", test_hb_icu},
    };
    for (const auto& section : sections) {
        std::puts(section.name);
        std::fflush(stdout);
        section.run();
    }
    return check::result();
}
