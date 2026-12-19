#include "app/tabs.hpp"

// One draw function per tab, defined in the *_panel.cpp files under
// src/demos/. Each panel only draws; the ICU calls are in the plain
// .hpp/.cpp pairs next to it.
namespace demo {
void draw_strings_panel();
void draw_casemap_panel();
void draw_normalization_panel();
void draw_bidi_panel();
void draw_breaks_panel();
void draw_conversion_panel();
void draw_locales_panel();
void draw_collation_panel();
void draw_numbers_panel();
void draw_datetime_panel();
void draw_messages_panel();
void draw_translit_panel();
void draw_regex_panel();
void draw_security_panel();
void draw_io_panel();
void draw_internals_panel();
#ifdef ICU_SHOWCASE_WITH_LAYOUT
void draw_paragraph_layout_panel();
void draw_text_pipeline_panel();
void draw_hb_icu_panel();
#endif
}  // namespace demo

namespace app {

const std::vector<Tab>& tabs() {
    static const std::vector<Tab> all = {
        {"Strings & properties", demo::draw_strings_panel},
        {"Case mapping", demo::draw_casemap_panel},
        {"Normalization", demo::draw_normalization_panel},
        {"BiDi & Arabic shaping", demo::draw_bidi_panel},
        {"Boundaries", demo::draw_breaks_panel},
        {"Conversion", demo::draw_conversion_panel},
        {"Locales", demo::draw_locales_panel},
        {"Collation", demo::draw_collation_panel},
        {"Numbers", demo::draw_numbers_panel},
        {"Date & time", demo::draw_datetime_panel},
        {"Messages & lists", demo::draw_messages_panel},
        {"Transliteration", demo::draw_translit_panel},
        {"Regular expressions", demo::draw_regex_panel},
        {"Security & IDN", demo::draw_security_panel},
        {"I/O", demo::draw_io_panel},
        {"Data internals", demo::draw_internals_panel},
#ifdef ICU_SHOWCASE_WITH_LAYOUT_TABS
        {"Paragraph Layout", demo::draw_paragraph_layout_panel},
        {"Text pipeline", demo::draw_text_pipeline_panel},
        {"hb-icu", demo::draw_hb_icu_panel},
#endif
    };
    return all;
}

}  // namespace app
