#include "demos/locales/resource_bundle.hpp"

#include <cstdio>

#include <unicode/locid.h>
#include <unicode/resbund.h>
#include <unicode/ures.h>

#include "common/icu_text.hpp"

namespace demo {

static std::string render(const icu::ResourceBundle& item, std::string& type, int depth);

// Arrays and tables are containers: render their children recursively.
static std::string render_children(const icu::ResourceBundle& container, int depth) {
    std::string out;
    UErrorCode status = U_ZERO_ERROR;
    icu::ResourceBundle copy = container;   // iteration changes the object
    copy.resetIterator();
    while (copy.hasNext() && U_SUCCESS(status)) {
        const icu::ResourceBundle child = copy.getNext(status);
        if (U_FAILURE(status)) break;
        if (!out.empty()) out += ", ";
        const char* key = child.getKey();
        if (key != nullptr && key[0] != '\0') {
            out += key;
            out += "=";
        }
        std::string ignored;
        out += render(child, ignored, depth + 1);
    }
    return out;
}

static std::string render(const icu::ResourceBundle& item, std::string& type, int depth) {
    UErrorCode status = U_ZERO_ERROR;
    switch (item.getType()) {
        case URES_STRING:
            type = "string";
            return "\"" + showcase::to_utf8(item.getString(status)) + "\"";
        case URES_INT:
            type = "int";
            return std::to_string(item.getInt(status));
        case URES_INT_VECTOR: {
            type = "intvector";
            int32_t length = 0;
            const int32_t* values = item.getIntVector(length, status);
            std::string out = "[";
            for (int32_t i = 0; U_SUCCESS(status) && i < length; ++i) {
                if (i > 0) out += ", ";
                out += std::to_string(values[i]);
            }
            return out + "]";
        }
        case URES_BINARY: {
            type = "binary";
            int32_t length = 0;
            const uint8_t* bytes = item.getBinary(length, status);
            std::string out;
            char buffer[8];
            for (int32_t i = 0; U_SUCCESS(status) && i < length && i < 16; ++i) {
                std::snprintf(buffer, sizeof(buffer), "%02X ", bytes[i]);
                out += buffer;
            }
            return out + "(" + std::to_string(length) + " bytes)";
        }
        case URES_ARRAY:
            type = "array";
            return depth > 2 ? "[...]" : "[" + render_children(item, depth) + "]";
        case URES_TABLE:
            type = "table";
            return depth > 2 ? "{...}" : "{" + render_children(item, depth) + "}";
        default:
            type = "other";
            return "";
    }
}

BundleContents load_bundle(const std::string& bundle_path, const std::string& locale) {
    BundleContents contents;
    contents.requested_locale = locale;
    UErrorCode status = U_ZERO_ERROR;

    // A null package name means "ICU's own locale data".
    const char* package = bundle_path.empty() ? nullptr : bundle_path.c_str();
    icu::ResourceBundle bundle(package, icu::Locale(locale.c_str()), status);
    // Opening can succeed with a warning: U_USING_FALLBACK_WARNING means a
    // parent locale was used, U_USING_DEFAULT_WARNING means root (or the
    // default locale). Both are U_SUCCESS.
    contents.status = showcase::error_name(status);
    if (U_FAILURE(status)) {
        contents.error = contents.status;
        return contents;
    }
    status = U_ZERO_ERROR;
    contents.actual_locale = bundle.getLocale(ULOC_ACTUAL_LOCALE, status).getName();
    if (contents.actual_locale.empty()) {
        contents.actual_locale = "root";
    }

    bundle.resetIterator();
    int shown = 0;
    while (bundle.hasNext() && shown < 60) {
        status = U_ZERO_ERROR;
        const icu::ResourceBundle item = bundle.getNext(status);
        if (U_FAILURE(status)) break;
        BundleItem entry;
        entry.key = item.getKey() != nullptr ? item.getKey() : "";
        entry.value = render(item, entry.type, 0);
        if (entry.value.size() > 300) {
            entry.value.resize(300);
            entry.value += " ...";
        }
        contents.items.push_back(entry);
        ++shown;
    }
    return contents;
}

std::string bundle_string(const std::string& bundle_path, const std::string& locale, const std::string& key,
                          std::string& found_in_locale, std::string& error) {
    error.clear();
    found_in_locale.clear();
    UErrorCode status = U_ZERO_ERROR;
    const char* package = bundle_path.empty() ? nullptr : bundle_path.c_str();

    // C API. ures_getByKeyWithFallback is internal; the public way to get
    // inheritance for a top-level key is ures_getByKey on the opened bundle,
    // which searches the parent chain when the key is missing.
    UResourceBundle* bundle = ures_open(package, locale.c_str(), &status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    UResourceBundle* item = ures_getByKey(bundle, key.c_str(), nullptr, &status);
    std::string value;
    if (U_SUCCESS(status)) {
        int32_t length = 0;
        const char16_t* text = ures_getString(item, &length, &status);
        if (U_SUCCESS(status)) {
            value = showcase::to_utf8(text, length);
            // Which bundle did this item come from?
            UErrorCode locale_status = U_ZERO_ERROR;
            const char* actual = ures_getLocaleByType(item, ULOC_ACTUAL_LOCALE, &locale_status);
            found_in_locale = (actual != nullptr && actual[0] != '\0') ? actual : "root";
        }
    }
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
    }
    ures_close(item);       // safe on nullptr
    ures_close(bundle);
    return value;
}

}  // namespace demo
