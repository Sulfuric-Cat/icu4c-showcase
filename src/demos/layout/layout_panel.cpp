// ImGui panels for the three layout tabs: "Text pipeline", "Paragraph
// Layout" and "hb-icu". Drawing only; the logic is in src/textrender and in
// paragraph_layout.cpp, text_pipeline.cpp and hb_icu.cpp.
#include <cstdio>
#include <string>
#include <vector>

#include <imgui.h>

#include "app/fonts.hpp"
#include "app/ui.hpp"
#include "common/icu_text.hpp"
#include "demos/layout/hb_icu.hpp"
#include "demos/layout/paragraph_layout.hpp"
#include "demos/layout/text_pipeline.hpp"
#include "textrender/imgui_text.hpp"
#include "textrender/text_layout.hpp"

namespace demo {

namespace {

// Fonts and renderer shared by the three tabs, created on first use. They
// are intentionally never destroyed: the OpenGL texture goes away with the
// context when the program exits.
struct LayoutState {
    textrender::FontCollection fonts;
    textrender::TextRenderer* renderer = nullptr;
    int loaded = 0;
};

LayoutState& state() {
    static LayoutState* shared = nullptr;
    if (shared == nullptr) {
        shared = new LayoutState();
        shared->loaded = textrender::add_noto_fonts(shared->fonts, app::font_directory(), 30.0f);
        shared->renderer = new textrender::TextRenderer(shared->fonts);
    }
    return *shared;
}

std::string number(float value) {
    char buffer[32];
    std::snprintf(buffer, sizeof(buffer), "%.1f", value);
    return buffer;
}

const char* const kMixedSample =
    "The Arabic for peace is سلام, in Hindi शांति, in Thai สันติภาพ and in Hebrew שלום. 👩‍👩‍👧‍👦 🇰🇷 fi ffl";

// Text input, samples and layout settings used by two of the tabs.
struct Inputs {
    std::string text = kMixedSample;
    std::string locale = "en";
    float width = 760.0f;
    int direction = 0;      // 0 auto, 1 LTR, 2 RTL
    bool show_runs = true;
    bool icu_funcs = true;
};

void draw_inputs(Inputs& inputs, const char* id) {
    ImGui::PushID(id);
    ui::input_multiline("text", inputs.text, 3);
    ui::samples(inputs.text,
                {{"mixed", kMixedSample},
                 {"Arabic", "مفتاح معايير الويب! النص العربي يُكتب من اليمين إلى اليسار (123) مع English."},
                 {"Hindi", "हिन्दी में क्षत्रिय, श्री, द्वितीय और कृष्ण जैसे संयुक्ताक्षर होते हैं।"},
                 {"Thai", "ภาษาไทยไม่มีช่องว่างระหว่างคำ จึงต้องใช้พจนานุกรมในการตัดบรรทัด น้ำ ที่ ปั้น"},
                 {"Hebrew + numbers", "זוהי פסקה בעברית עם מספרים 2026 ועם English words בתוכה."},
                 {"emoji", "👩‍👩‍👧‍👦 👋🏽 🏳️‍🌈 🇰🇷 🇯🇵 1️⃣ #️⃣ 🧑🏿‍🚀 ❤️‍🔥"},
                 {"Korean + CJK", "한국어 텍스트와 日本語のテキスト、中文文本。"},
                 {"ligatures", "office affluent fjord final"}});
    ImGui::SetNextItemWidth(360.0f);
    ImGui::SliderFloat("line width (pixels)", &inputs.width, 120.0f, 1200.0f, "%.0f");
    ui::combo("base direction", inputs.direction, {"auto (first strong character)", "left-to-right", "right-to-left"});
    ImGui::PopID();
}

int base_direction(const Inputs& inputs) {
    return inputs.direction - 1;    // -1 auto, 0 LTR, 1 RTL
}

}  // namespace

void draw_text_pipeline_panel() {
    static Inputs inputs;
    LayoutState& shared = state();
    if (shared.loaded == 0) {
        ui::error("No fonts could be loaded from " + app::font_directory());
        return;
    }
    draw_inputs(inputs, "pipeline");
    ui::locale_input("locale (line breaking, language)##pipeline", inputs.locale);
    ImGui::Checkbox("show runs (blue LTR, orange RTL)", &inputs.show_runs);
    ImGui::SameLine();
    ImGui::Checkbox("HarfBuzz uses ICU's Unicode functions (hb-icu)", &inputs.icu_funcs);

    textrender::LayoutOptions options;
    options.locale = inputs.locale;
    options.base_direction = base_direction(inputs);
    options.max_width = inputs.width;
    options.use_icu_unicode_funcs = inputs.icu_funcs;
    const textrender::Paragraph paragraph = textrender::layout(inputs.text, shared.fonts, options);
    ui::error(paragraph.error);
    const ParagraphLayoutResult legacy = paragraph_layout(inputs.text, shared.fonts, inputs.width, options.base_direction);

    const ImU32 color = ImGui::GetColorU32(ImGuiCol_Text);
    if (ui::section("ICU itemizes and breaks, HarfBuzz shapes, FreeType rasterizes")) {
        shared.renderer->draw_paragraph(paragraph, color, inputs.show_runs);
        ui::note("Each box is one run: one bidi level, one script, one font. Glyphs come from an RGBA atlas keyed "
                 "by glyph id, drawn with ImDrawList.");
    }

    if (ui::section("ICU ParagraphLayout (icu-le-hb) for the same input")) {
        ui::error(legacy.error);
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        shared.renderer->draw(ImGui::GetWindowDrawList(), origin, positioned_glyphs(legacy), color);
        ImGui::Dummy(ImVec2(inputs.width, legacy.height > 1.0f ? legacy.height : 1.0f));

        const PipelineComparison comparison = compare(paragraph, legacy);
        ui::table("comparison",
                  {"", "pipeline", "ParagraphLayout"},
                  {{"lines", std::to_string(comparison.pipeline_lines), std::to_string(comparison.paragraph_layout_lines)},
                   {"glyphs", std::to_string(comparison.pipeline_glyphs), std::to_string(comparison.paragraph_layout_glyphs)},
                   {"widest line", number(comparison.pipeline_width), number(comparison.paragraph_layout_width)},
                   {"same glyph ids in drawing order", comparison.same_glyph_ids ? "yes" : "no", ""}});
        ui::note("Both shape with HarfBuzz, so glyphs normally agree. Differences come from itemizing (ParagraphLayout "
                 "has its own script runs and an older script list), from line-end choices, and from alignment: "
                 "ParagraphLayout does not right-align right-to-left paragraphs.");
    }

    if (ui::section("ImGui's own text path, for contrast", false)) {
        ui::value("ImGui::Text", inputs.text);
        ui::note("One glyph per code point, left to right: no joining, no reordering, no conjuncts, no ZWJ "
                 "sequences. This is why shaped text needs the pipeline above.");
    }

    if (ui::section("Intermediate data: runs")) {
        ui::value("paragraph level", std::to_string(paragraph.paragraph_level));
        ui::table("runs", {"start", "length", "text", "level", "dir", "script (hb_icu_script_to_script)", "font"},
                  run_rows(paragraph, shared.fonts), 240.0f);
    }

    if (ui::section("Intermediate data: glyphs of one run")) {
        static int selected = 0;
        if (!paragraph.shaped_runs.empty()) {
            if (selected >= static_cast<int>(paragraph.shaped_runs.size())) selected = 0;
            ImGui::SetNextItemWidth(260.0f);
            ImGui::SliderInt("run", &selected, 0, static_cast<int>(paragraph.shaped_runs.size()) - 1);
            const textrender::ShapedRun& run = paragraph.shaped_runs[static_cast<size_t>(selected)];
            ui::value("run text", showcase::to_utf8(paragraph.text.tempSubString(run.run.start, run.run.length)));
            ui::table("glyphs", {"#", "glyph id", "cluster", "characters", "advance", "x offset", "y offset"},
                      glyph_rows(paragraph, run), 260.0f);
            ui::note("Glyphs are in visual order. 'cluster' is the UTF-16 index of the first character a glyph "
                     "belongs to: several glyphs can share one cluster, and one glyph can cover several characters.");
        }
    }

    if (ui::section("Intermediate data: lines and break opportunities", false)) {
        ui::table("lines", {"#", "start", "limit", "width", "runs in visual order"}, line_rows(paragraph), 200.0f);
        std::string opportunities;
        for (const int32_t offset : paragraph.break_opportunities) opportunities += std::to_string(offset) + " ";
        ui::value("line break opportunities (UTF-16 offsets)", opportunities);
    }
}

void draw_paragraph_layout_panel() {
    static Inputs inputs;
    LayoutState& shared = state();
    if (shared.loaded == 0) {
        ui::error("No fonts could be loaded from " + app::font_directory());
        return;
    }
    draw_inputs(inputs, "paragraph");
    const ParagraphLayoutResult result = paragraph_layout(inputs.text, shared.fonts, inputs.width, base_direction(inputs));
    ui::error(result.error);

    if (ui::section("icu::ParagraphLayout")) {
        const ImVec2 origin = ImGui::GetCursorScreenPos();
        ImDrawList* draw_list = ImGui::GetWindowDrawList();
        // The requested line width, as a guide.
        draw_list->AddRect(origin, ImVec2(origin.x + inputs.width, origin.y + result.height), IM_COL32(120, 120, 120, 90));
        shared.renderer->draw(draw_list, origin, positioned_glyphs(result), ImGui::GetColorU32(ImGuiCol_Text));
        ImGui::Dummy(ImVec2(inputs.width, result.height > 1.0f ? result.height : 1.0f));
        ui::value("paragraph level", std::to_string(result.paragraph_level));
        ui::value("lines", std::to_string(result.lines.size()));
        ui::value("glyphs", std::to_string(result.real_glyph_count));
    }

    if (ui::section("Visual runs per line")) {
        std::vector<std::vector<std::string>> rows;
        int line_index = 0;
        for (const ParagraphLayoutLine& line : result.lines) {
            int run_index = 0;
            for (const ParagraphLayoutRun& run : line.runs) {
                std::string glyphs;
                for (size_t g = 0; g < run.glyphs.size() && g < 10; ++g) {
                    glyphs += (run.glyphs[g] >= 0xFFFE ? std::string("-") : std::to_string(run.glyphs[g])) + " ";
                }
                if (run.glyphs.size() > 10) glyphs += "...";
                std::string characters;
                for (size_t g = 0; g < run.char_indices.size() && g < 10; ++g) {
                    characters += std::to_string(run.char_indices[g]) + " ";
                }
                rows.push_back({std::to_string(line_index), std::to_string(run_index++), run.right_to_left ? "RTL" : "LTR",
                                run.font_name, std::to_string(run.real_glyph_count),
                                number(run.x.front()) + " .. " + number(run.x.back()), glyphs, characters});
            }
            ++line_index;
        }
        ui::table("visual runs",
                  {"line", "run", "direction", "font", "glyphs", "x from .. to", "glyph ids ('-' = filler)",
                   "char indices"},
                  rows, 320.0f);
        ui::note("ParagraphLayout takes font runs from the caller and finds bidi levels and script runs itself. "
                 "The old LayoutEngine API returns one entry per UTF-16 unit, so characters that merged into a "
                 "ligature or cluster appear as filler entries.");
    }
}

void draw_hb_icu_panel() {
    LayoutState& shared = state();

    if (ui::section("Versions")) {
        const UnicodeVersions versions = unicode_versions();
        ui::table("versions",
                  {"", "version", "Unicode data"},
                  {{"HarfBuzz (built-in tables)", versions.harfbuzz, versions.harfbuzz_unicode},
                   {"ICU (through hb-icu)", versions.icu, versions.icu_unicode}});
        ui::note("When both are on the same Unicode version, identical results below are the expected outcome. "
                 "With hb-icu they stay identical when ICU is upgraded on its own.");
    }

    if (ui::section("Property by property")) {
        static int first = 0x0000, last = 0x2FFFF;
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputInt("first code point (hex)", &first, 1, 0x100, ImGuiInputTextFlags_CharsHexadecimal);
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputInt("last code point (hex)", &last, 1, 0x100, ImGuiInputTextFlags_CharsHexadecimal);
        // The comparison walks up to a million code points: cache it until
        // the range changes instead of repeating it every frame.
        static int cached_first = -1, cached_last = -1, compared = 0;
        static std::vector<PropertyDifference> differences;
        if (first != cached_first || last != cached_last) {
            differences = compare_unicode_funcs(first, last, 200, compared);
            cached_first = first;
            cached_last = last;
        }
        ui::value("code points compared", std::to_string(compared));
        ui::value("differences found", differences.empty() ? "none" : std::to_string(differences.size()) + " (first 200 shown)");
        std::vector<std::vector<std::string>> rows;
        for (const PropertyDifference& difference : differences) {
            rows.push_back({showcase::code_point_label(difference.code_point), difference.property, difference.builtin,
                            difference.icu});
        }
        ui::table("differences", {"code point", "property", "HarfBuzz built-in", "ICU"}, rows, 240.0f);
        ui::note("General category, combining class, script and mirroring, asked through "
                 "hb_unicode_funcs_get_default() and hb_icu_get_unicode_funcs().");
    }

    if (ui::section("Shaping with both")) {
        static std::string text = kMixedSample;
        ui::input_multiline("text##hbicu", text, 2);
        if (shared.loaded > 0) {
            const ShapingComparison comparison = compare_shaping(text, shared.fonts, "en");
            ui::value("glyphs (built-in / ICU)",
                      std::to_string(comparison.builtin_glyphs) + " / " + std::to_string(comparison.icu_glyphs));
            ui::value("result", comparison.identical ? "identical glyph ids, clusters and advances"
                                                     : std::to_string(comparison.differing_runs) + " run(s) differ");
        }
        std::vector<std::vector<std::string>> rows;
        for (const ScriptMapping& mapping : script_mappings(text)) {
            rows.push_back({mapping.icu_script, mapping.harfbuzz_tag, mapping.round_trips ? "yes" : "no"});
        }
        ui::table("scripts", {"UScriptCode", "hb_icu_script_to_script", "round trip"}, rows, 220.0f);
    }
}

}  // namespace demo
