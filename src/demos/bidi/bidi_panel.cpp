// ImGui panels for the "BiDi & Arabic shaping" and "Boundaries" tabs.
// Drawing only.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "common/icu_text.hpp"
#include "demos/bidi/bidi.hpp"
#include "demos/breaks/breaks.hpp"

namespace demo {

void draw_bidi_panel() {
    static std::string text = "The title is مفتاح معايير الويب in Arabic (and \"שלום\" in Hebrew).";
    static int base = 0;
    ui::input_multiline("logical text##bidi", text, 2);
    ui::samples(text, {{"English + Arabic", "The title is مفتاح معايير الويب in Arabic (and \"שלום\" in Hebrew)."},
                       {"Arabic + numbers", "العدد 123 و 456 (مثال)"},
                       {"Hebrew + English", "זה משפט עם English words באמצע."},
                       {"brackets", "abc (אבג) [דהו] def"}});
    ui::combo("base direction", base, {"auto (first strong character)", "left-to-right", "right-to-left"});
    const BaseDirection direction = static_cast<BaseDirection>(base);

    if (ui::section("ubidi: levels, runs, reordering")) {
        const BidiResult result = analyze_bidi(text, direction);
        ui::error(result.error);
        ui::value("paragraph level", std::to_string(result.paragraph_level));
        ui::value("direction", result.direction);
        ui::value("visual order (ubidi_writeReordered)", result.visual_text);
        ui::note("ImGui draws code points left to right without shaping, so the reordered string above is in "
                 "the right ORDER but Arabic letters are not joined. The Text pipeline tab renders it properly.");

        std::string levels;
        for (const int level : result.levels) {
            levels += std::to_string(level);
            levels += ' ';
        }
        ui::value("levels per UTF-16 unit", levels);

        std::vector<std::vector<std::string>> rows;
        int visual_index = 0;
        for (const BidiRun& run : result.visual_runs) {
            rows.push_back({std::to_string(visual_index++), std::to_string(run.logical_start),
                            std::to_string(run.length), std::to_string(run.level),
                            run.right_to_left ? "RTL" : "LTR", run.text});
        }
        ui::table("runs", {"visual #", "logical start", "length", "level", "direction", "text (logical order)"},
                  rows, 240.0f);
    }

    if (ui::section("ubiditransform + u_shapeArabic")) {
        static bool shape = true;
        ImGui::Checkbox("shape Arabic letters while transforming", &shape);
        std::string error;
        ui::value("logical -> visual", bidi_transform(text, true, direction, shape, error));
        ui::error(error);

        static std::string arabic = "السلام عليكم 2026";
        static ArabicShapingOptions options;
        ui::input("Arabic text", arabic);
        ImGui::Checkbox("shape letters (off: unshape)", &options.shape_letters);
        ImGui::SameLine();
        ImGui::Checkbox("digits -> Arabic-Indic", &options.european_to_arabic_digits);
        ImGui::SameLine();
        ImGui::Checkbox("extended (Persian) digits", &options.extended_digits);
        const std::string shaped = shape_arabic(arabic, options, error);
        ui::error(error);
        ui::value("u_shapeArabic", shaped);
        ui::value("code points", showcase::code_point_list(shaped));
        ui::note("Shaped letters are presentation-form code points (U+FE70..U+FEFF): each has a fixed "
                 "isolated / initial / medial / final glyph, so even unshaped renderers show joined-looking text.");
    }
}

void draw_breaks_panel() {
    static std::string text = "Hello, world! Dr. Smith paid $3.50 (in 2026). สวัสดีครับ 日本語のテキスト。 👩‍👩‍👧‍👦 e\u0301";
    static std::string locale = "en";
    static int kind = 1;
    ui::input_multiline("text##breaks", text, 3);
    ui::samples(text, {{"English", "Hello, world! Dr. Smith paid $3.50 (in 2026). Can't stop."},
                       {"Thai", "ภาษาไทยไม่มีช่องว่างระหว่างคำ"},
                       {"Khmer", "ភាសាខ្មែរមិនមានដកឃ្លារវាងពាក្យទេ"},
                       {"Japanese", "日本語のテキストは単語の間にスペースがありません。"},
                       {"Chinese", "中文文本在单词之间没有空格。"},
                       {"graphemes", "👩‍👩‍👧‍👦 🇰🇷 e\u0301 각 நி क्षि"}});
    ui::combo("iterator", kind, {"character (grapheme cluster)", "word", "line", "sentence"});
    ui::locale_input("locale##breaks", locale);
    ui::samples(locale, {{"ja@lb=strict", "ja@lb=strict"},
                         {"ja@lb=loose", "ja@lb=loose"},
                         {"ja@lw=phrase", "ja@lw=phrase"},
                         {"ko@lw=keepall", "ko@lw=keepall"},
                         {"en@ss=standard", "en@ss=standard"}});

    if (ui::section("BreakIterator")) {
        std::string error;
        const std::vector<Segment> result = segments(text, static_cast<BreakKind>(kind), locale, error);
        ui::error(error);
        std::string joined;
        for (const Segment& segment : result) {
            joined += segment.text + " | ";
        }
        ui::value("segments", joined);
        std::vector<std::vector<std::string>> rows;
        for (const Segment& segment : result) {
            rows.push_back({std::to_string(segment.start), std::to_string(segment.limit), segment.text,
                            std::to_string(segment.rule_status), segment.status});
        }
        ui::table("segments", {"start", "limit", "text", "rule status", "meaning"}, rows, 260.0f);
        ui::note("Thai, Lao, Khmer, Burmese and CJK have no spaces between words: ICU finds the boundaries with "
                 "dictionaries. lb= and lw= keywords tailor line breaking (CSS line-break / word-break).");
    }

    if (ui::section("Sentences with abbreviation suppression", false)) {
        static std::string abbreviations = "approx.\nFig.";
        ui::input_multiline("extra abbreviations (one per line)", abbreviations, 2);
        std::string error;
        std::string joined;
        for (const Segment& segment : sentences_with_suppressions(text, locale, ui::split_lines(abbreviations), error)) {
            joined += "[" + segment.text + "] ";
        }
        ui::error(error);
        ui::value("FilteredBreakIteratorBuilder", joined);
    }

    if (ui::section("Custom rules (RuleBasedBreakIterator)", false)) {
        static std::string rules = "[a-zA-Z]+ {100};\n[0-9]+ {200};\n[\\ ]+ {300};\n.;";
        ui::input_multiline("rules", rules, 4);
        std::string error;
        std::vector<std::vector<std::string>> rows;
        for (const Segment& segment : custom_rule_segments(text, rules, error)) {
            rows.push_back({segment.text, std::to_string(segment.rule_status)});
        }
        ui::error(error);
        ui::table("custom", {"segment", "status {tag}"}, rows, 200.0f);
    }
}

}  // namespace demo
