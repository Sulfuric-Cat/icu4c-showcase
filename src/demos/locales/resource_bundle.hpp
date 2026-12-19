// Resource bundles.
//
// Headers:   <unicode/resbund.h>, <unicode/ures.h>
// Library:   ICU::uc
// Tool:      genrb (ICU::genrb) compiles the .txt sources to .res at build
//            time; see icu_add_resource_bundle() in cmake/ICU.cmake and
//            data/showcase_bundle/*.txt.
// Shows:     opening an application bundle by directory + locale, the
//            fallback chain (ko_KR -> ko -> root) and how to see which bundle
//            a value really came from, the resource types (string, integer,
//            array, table, integer vector, binary), and reading ICU's own
//            locale data through the same API.
// Guide:     https://unicode-org.github.io/icu/userguide/locale/resources.html
#pragma once

#include <string>
#include <vector>

namespace demo {

struct BundleItem {
    std::string key;
    std::string type;       // "string", "int", "array", "table", "intvector", "binary"
    std::string value;      // rendered for display
};

struct BundleContents {
    std::string requested_locale;
    std::string actual_locale;      // the bundle the top level was loaded from
    std::string status;             // U_ZERO_ERROR, U_USING_FALLBACK_WARNING, U_USING_DEFAULT_WARNING
    std::vector<BundleItem> items;
    std::string error;
};

// bundle_path: directory holding <locale>.res files (the "package name").
// Pass an empty path to open ICU's own locale data instead.
BundleContents load_bundle(const std::string& bundle_path, const std::string& locale);

// One string by key, with the locale it was actually found in. Demonstrates
// per-item fallback: a key missing in "ko" is taken from "root".
std::string bundle_string(const std::string& bundle_path, const std::string& locale, const std::string& key,
                          std::string& found_in_locale, std::string& error);

}  // namespace demo
