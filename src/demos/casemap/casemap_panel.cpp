// ImGui panels for the "Case mapping" and "Normalization" tabs. Drawing only.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "common/icu_text.hpp"
#include "demos/casemap/case_mapping.hpp"
#include "demos/normalization/normalization.hpp"

namespace demo {

void draw_casemap_panel() {
    static std::string text = "istanbul ısparta, straße, άλφα ωμέγα, ijsland";
    static std::string locale = "tr";
    ui::input_multiline("text##case", text, 2);
    ui::samples(text, {{"Turkish i", "istanbul ısparta TITREŞIM"},
                       {"German ß", "straße Maße"},
                       {"Greek accents", "άλφα ωμέγα Αθήνα"},
                       {"Dutch ij", "ijsland ijmuiden"},
                       {"Lithuanian", "i̇̀ J̃ Į̃"}});
    ui::locale_input("locale##case", locale);
    ui::samples(locale, {{"tr", "tr"}, {"lt", "lt"}, {"el", "el"}, {"nl", "nl"}, {"root", ""}});

    if (ui::section("CaseMap: upper / lower / title / fold")) {
        static TitleOptions title_options;
        static bool turkic = false;
        ImGui::Checkbox("no lowercase", &title_options.no_lowercase);
        ImGui::SameLine();
        ImGui::Checkbox("no break adjustment", &title_options.no_break_adjustment);
        ImGui::SameLine();
        ImGui::Checkbox("whole string", &title_options.whole_string);
        ImGui::SameLine();
        ImGui::Checkbox("sentences", &title_options.sentences);
        ImGui::SameLine();
        ImGui::Checkbox("fold: Turkic i", &turkic);

        const struct { const char* label; CaseOperation operation; } operations[] = {
            {"toUpper", CaseOperation::Upper},
            {"toLower", CaseOperation::Lower},
            {"toTitle", CaseOperation::Title},
            {"fold", CaseOperation::Fold},
        };
        for (const auto& entry : operations) {
            const CaseResult result = map_case(text, entry.operation, locale, title_options, turkic);
            ui::value(entry.label, result.error.empty() ? result.text : result.error);
        }

        static int edits_of = 0;
        ui::combo("show Edits of", edits_of, {"toUpper", "toLower", "toTitle", "fold"});
        const CaseResult detailed = map_case(text, operations[edits_of].operation, locale, title_options, turkic);
        std::vector<std::vector<std::string>> rows;
        for (const CaseEdit& edit : detailed.edits) {
            rows.push_back({std::to_string(edit.source_index), edit.source_text, std::to_string(edit.result_index),
                            edit.result_text});
        }
        ui::table("edits", {"source index", "source", "result index", "replacement"}, rows, 220.0f);
        ui::note("Edits lists only the changed spans, with UTF-16 indexes into both strings: enough to map a "
                 "cursor or styling from the original to the result.");
    }

    if (ui::section("UTF-8 case mapping and comparison")) {
        std::string error;
        ui::value("ucasemap_utf8ToUpper", to_upper_utf8(text, locale, error));
        ui::error(error);
        static std::string a = "Straße", b = "STRASSE";
        ui::input("a##casecmp", a);
        ui::input("b##casecmp", b);
        ui::value("caseCompare() == 0", equals_ignoring_case(a, b) ? "equal ignoring case" : "different");
    }
}

void draw_normalization_panel() {
    static std::string text = "e\u0301 ﬁ ① Å \u1112\u1161\u11AB Ａ";
    ui::input("text##norm", text);
    ui::samples(text, {{"combining", "e\u0301 a\u0308 n\u0303"},
                       {"compatibility", "ﬁ ① ㎏ Ａ ｶ"},
                       {"Hangul jamo", "\u1112\u1161\u11AB\u1100\u1173\u11AF"},
                       {"Angstrom", "\u212B \u00C5 A\u030A"}});

    if (ui::section("Normalizer2")) {
        std::vector<std::vector<std::string>> rows;
        for (const NormalizationForm form : {NormalizationForm::NFC, NormalizationForm::NFD, NormalizationForm::NFKC,
                                             NormalizationForm::NFKD, NormalizationForm::NFKC_Casefold}) {
            const NormalizationResult result = normalize(text, form);
            rows.push_back({form_name(form), result.text, showcase::code_point_list(result.text), result.quick_check,
                            result.is_normalized ? "yes" : "no", std::to_string(result.span_quick_check_yes)});
        }
        ui::table("forms", {"form", "result", "code points", "quickCheck", "isNormalized", "spanQuickCheckYes"}, rows);
        ui::note("quickCheck is about the INPUT: YES = already in that form, MAYBE = needs the full check.");
    }

    if (ui::section("Decomposition of each character")) {
        std::vector<std::vector<std::string>> rows;
        for (const UChar32 c : showcase::code_points(text)) {
            const std::string canonical = decomposition(c, NormalizationForm::NFD);
            const std::string compatibility = decomposition(c, NormalizationForm::NFKD);
            if (canonical.empty() && compatibility.empty()) continue;
            rows.push_back({showcase::code_point_label(c),
                            showcase::to_utf8(c), canonical, compatibility});
        }
        ui::table("decompositions", {"code point", "char", "canonical (NFD)", "compatibility (NFKD)"}, rows, 220.0f);
    }

    if (ui::section("Equivalence, filtering, all equivalents")) {
        static std::string a = "é", b = "E\u0301";
        static bool ignore_case = true;
        ui::input("a##normcmp", a);
        ui::input("b##normcmp", b);
        ImGui::Checkbox("ignore case", &ignore_case);
        ui::value("unorm_compare", canonically_equivalent(a, b, ignore_case) ? "canonically equivalent" : "different");

        static std::string filter = "[[:Latin:][:Mn:]]";
        ui::input("FilteredNormalizer2 set", filter);
        const NormalizationResult filtered = normalize_filtered(text, NormalizationForm::NFC, filter);
        ui::value("NFC of only those characters", filtered.error.empty() ? filtered.text : filtered.error);

        std::string all;
        for (const std::string& equivalent : canonical_equivalents(text, 12)) {
            all += showcase::code_point_list(equivalent) + "\n";
        }
        ui::output("##equivalents", all, 5);
        ui::note("CanonicalIterator: every string canonically equivalent to the input (first 12).");
    }
}

}  // namespace demo
