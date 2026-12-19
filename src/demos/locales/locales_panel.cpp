// ImGui panel for the "Locales" tab. Drawing only.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "demos/locales/locale.hpp"
#include "demos/locales/resource_bundle.hpp"

#ifndef ICU_SHOWCASE_BUNDLE_DIR
#define ICU_SHOWCASE_BUNDLE_DIR ""
#endif

namespace demo {

void draw_locales_panel() {
    static std::string tag = "zh-TW-u-ca-roc-nu-hanidec";
    static std::string display_locale = "en";
    ui::input("locale##loc", tag);
    ui::samples(tag, {{"zh-TW + keywords", "zh-TW-u-ca-roc-nu-hanidec"},
                      {"sr-Latn-RS", "sr-Latn-RS"},
                      {"deprecated iw", "iw-IL"},
                      {"ICU id", "de_DE@collation=phonebook"},
                      {"ar-EG", "ar-EG"},
                      {"en-GB", "en-GB"},
                      {"ko", "ko"}});
    ui::locale_input("display in##loc", display_locale);

    if (ui::section("Locale")) {
        const LocaleInfo info = describe_locale(tag, display_locale);
        ui::error(info.error);
        std::string keywords;
        for (const auto& keyword : info.unicode_keywords) keywords += keyword.first + "=" + keyword.second + "  ";
        ui::table("locale",
                  {"property", "value"},
                  {{"ICU id (getName)", info.icu_id},
                   {"BCP 47 (toLanguageTag)", info.language_tag},
                   {"language / script / region / variant",
                    info.language + " / " + info.script + " / " + info.region + " / " + info.variant},
                   {"Unicode keywords", keywords},
                   {"addLikelySubtags", info.maximized},
                   {"minimizeSubtags", info.minimized},
                   {"canonicalize", info.canonical},
                   {"ISO 639-2 / ISO 3166 alpha-3", info.iso3_language + " / " + info.iso3_region},
                   {"isRightToLeft", info.right_to_left ? "yes" : "no"},
                   {"display name", info.display_name}});
    }

    if (ui::section("LocaleBuilder")) {
        static std::string language = "sr", script = "Latn", region = "RS", key = "nu", value = "latn";
        ui::input("language##lb", language);
        ui::input("script##lb", script);
        ui::input("region##lb", region);
        ui::input("Unicode key##lb", key);
        ui::input("Unicode value##lb", value);
        std::string error;
        const std::string built = build_locale(language, script, region, key, value, error);
        ui::value("build()", error.empty() ? built : "error: " + error);
        ui::note("Unlike constructing a Locale from a string, the builder rejects ill-formed subtags.");
    }

    if (ui::section("LocaleMatcher")) {
        static std::string supported = "en-GB, en-US, fr, de, zh-Hant, zh-Hans, pt-BR";
        static std::string desired = "en-AU, fr-CA";
        static std::string fallback = "en-US";
        ui::input("supported (app languages)", supported);
        ui::input("desired (user preference)", desired);
        ui::samples(desired, {{"en-AU", "en-AU"}, {"zh-HK", "zh-HK"}, {"pt-PT", "pt-PT"}, {"de-AT, fr", "de-AT, fr"},
                              {"ja", "ja"}});
        ui::input("default if nothing matches", fallback);
        const MatchResult match = match_locales(supported, desired, fallback);
        ui::error(match.error);
        ui::value("best supported locale", match.supported);
        ui::value("matched desired locale", match.desired.empty() ? "(none: default used)" : match.desired);
    }

    if (ui::section("Display names, regions, locale data")) {
        static bool dialect = true, capitalize = false;
        ImGui::Checkbox("dialect names", &dialect);
        ImGui::SameLine();
        ImGui::Checkbox("capitalize for start of sentence", &capitalize);
        const DisplayNames names = display_names(tag, display_locale, dialect, capitalize);
        ui::error(names.error);
        ui::value("locale", names.locale_name);
        ui::value("language / script / region", names.language + " / " + names.script + " / " + names.region);

        static std::string region_code = "KR";
        ImGui::SetNextItemWidth(120.0f);
        ui::input("region code", region_code);
        const RegionInfo region = describe_region(region_code);
        if (!region.error.empty()) {
            ui::error(region.error);
        } else {
            std::string contained;
            for (const std::string& code : region.contained) contained += code + " ";
            ui::value("Region", region.code + ", numeric " + std::to_string(region.numeric_code) + ", " + region.type +
                                    ", inside " + region.containing);
            ui::value("contains", contained);
        }

        const LocaleData data = locale_data(tag);
        ui::error(data.error);
        ui::table("data",
                  {"locale data", "value"},
                  {{"exemplar characters", data.exemplar_characters},
                   {"quotation marks", data.quotation_start + " ... " + data.quotation_end},
                   {"measurement system", data.measurement_system},
                   {"paper size", data.paper_size},
                   {"currency", data.currency_code + "  " + data.currency_name + "  (" +
                                    std::to_string(data.currency_digits) + " decimals)"},
                   {"numbering system", data.numbering_system + "  " + data.numbering_digits}});
    }

    if (ui::section("Resource bundle compiled by genrb")) {
        static std::string bundle_locale = "ko_KR";
        static bool icu_data = false;
        ui::input("bundle locale", bundle_locale);
        ui::samples(bundle_locale, {{"ko_KR", "ko_KR"}, {"ja", "ja"}, {"ar", "ar"}, {"en_AU", "en_AU"},
                                    {"root", "root"}, {"fr (not in bundle)", "fr"}});
        ImGui::Checkbox("open ICU's own locale data instead", &icu_data);
        const std::string path = icu_data ? "" : ICU_SHOWCASE_BUNDLE_DIR;
        const BundleContents contents = load_bundle(path, bundle_locale);
        ui::error(contents.error);
        ui::value("bundle directory", path.empty() ? "(ICU data)" : path);
        ui::value("actual locale", contents.actual_locale);
        ui::value("status", contents.status);
        std::vector<std::vector<std::string>> rows;
        for (const BundleItem& item : contents.items) {
            rows.push_back({item.key, item.type, item.value});
        }
        ui::table("bundle", {"key", "type", "value"}, rows, 280.0f);

        if (!icu_data) {
            std::string found_in, error;
            const std::string app_name = bundle_string(path, bundle_locale, "app_name", found_in, error);
            ui::value("app_name", error.empty() ? app_name + "   (found in: " + found_in + ")" : error);
            ui::note("Keys missing from a locale's bundle are inherited: ko_KR -> ko -> root. The sources are "
                     "data/showcase_bundle/*.txt.");
        }
    }
}

}  // namespace demo
