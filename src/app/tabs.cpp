#include "app/tabs.hpp"

// One draw function per tab, defined in src/demos/<area>/<area>_panel.cpp.
namespace demo {
void draw_strings_panel();
}  // namespace demo

namespace app {

const std::vector<Tab>& tabs() {
    static const std::vector<Tab> all = {
        {"Strings & properties", demo::draw_strings_panel},
    };
    return all;
}

}  // namespace app
