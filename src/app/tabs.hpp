// The list of demo tabs. Each panel lives in src/demos/<area>/<area>_panel.cpp
// and exposes one draw function.
#pragma once

#include <vector>

namespace app {

struct Tab {
    const char* name;
    void (*draw)();
};

const std::vector<Tab>& tabs();

}  // namespace app
