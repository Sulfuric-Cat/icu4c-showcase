// Tests for the conversion and locale demos, including the resource bundle
// compiled by genrb at build time.
#include "check.hpp"

#include <algorithm>
#include <string>
#include <vector>

#include "demos/conversion/charset_detection.hpp"
#include "demos/conversion/converters.hpp"
#include "demos/locales/locale.hpp"
#include "demos/locales/resource_bundle.hpp"

using namespace demo;
using std::string;

template <typename T>
static bool contains(const std::vector<T>& items, const T& item) {
    return std::find(items.begin(), items.end(), item) != items.end();
}

static void test_converters() {
    CHECK(available_converters().size() > size_t{100});
    const ConverterInfo sjis = describe_converter("Shift_JIS");
    CHECK(sjis.error.empty());
    CHECK_EQ(sjis.max_bytes_per_char, 2);
    CHECK(!sjis.aliases.empty());

    CHECK_EQ(encode("é", "ISO-8859-1", ConversionErrorAction::Stop, false).bytes, string("\xE9"));
    CHECK_EQ(decode("\xE9", "ISO-8859-1", ConversionErrorAction::Stop).bytes, string("é"));
    CHECK_EQ(decode("\x93\xFA\x96\x7B", "Shift_JIS", ConversionErrorAction::Stop).bytes, string("日本"));

    // The euro sign does not exist in Latin-1.
    CHECK(!encode("€", "ISO-8859-1", ConversionErrorAction::Stop, false).error.empty());
    CHECK_EQ(encode("a€", "ISO-8859-1", ConversionErrorAction::Skip, false).bytes, string("a"));
    CHECK_EQ(encode("€", "ISO-8859-1", ConversionErrorAction::Substitute, false).bytes, string("\x1A"));
    CHECK_EQ(encode("€", "ISO-8859-1", ConversionErrorAction::EscapeXml, false).bytes, string("&#x20AC;"));
    // Malformed input when decoding.
    CHECK_EQ(decode("a\xFF", "UTF-8", ConversionErrorAction::Substitute).bytes, string("a\xEF\xBF\xBD"));
    CHECK(!decode("a\xFF", "UTF-8", ConversionErrorAction::Stop).error.empty());

    // Compression schemes round-trip, and beat UTF-8 for non-Latin text.
    const string text = "Съешь же ещё этих мягких французских булок";
    for (const char* scheme : {"SCSU", "BOCU-1"}) {
        const ConversionResult packed = encode(text, scheme, ConversionErrorAction::Stop, false);
        CHECK(packed.error.empty());
        CHECK(packed.bytes.size() < text.size());
        CHECK_EQ(decode(packed.bytes, scheme, ConversionErrorAction::Stop).bytes, text);
    }

    int32_t signature_length = 0;
    CHECK_EQ(detect_unicode_signature("\xEF\xBB\xBF" "abc", signature_length), string("UTF-8"));
    CHECK_EQ(signature_length, 3);
    CHECK(detect_unicode_signature("abc", signature_length).empty());

    string error;
    const std::vector<string> able = charsets_able_to_encode("é", {"ISO-8859-1", "US-ASCII", "UTF-8"}, error);
    CHECK(error.empty());
    CHECK_EQ(able.size(), size_t{2});

    CHECK_EQ(from_hex(to_hex("\x01\xAB")), string("\x01\xAB"));

    const std::vector<CharsetMatch> matches = detect_charset(
        "한국어 텍스트는 유니코드 UTF-8 인코딩으로 저장되어 있습니다. 문자 집합 감지는 통계적입니다.", error);
    CHECK(error.empty());
    CHECK(!matches.empty());
    if (!matches.empty()) {
        CHECK_EQ(matches[0].name, string("UTF-8"));
    }
}

static void test_locales() {
    const LocaleInfo taiwan = describe_locale("zh-TW", "en");
    CHECK(taiwan.error.empty());
    CHECK_EQ(taiwan.language, string("zh"));
    CHECK_EQ(taiwan.region, string("TW"));
    CHECK_EQ(taiwan.maximized, string("zh-Hant-TW"));
    CHECK_EQ(taiwan.minimized, string("zh-TW"));
    CHECK_EQ(taiwan.display_name, string("Chinese (Taiwan)"));

    CHECK_EQ(describe_locale("iw", "en").canonical, string("he"));     // deprecated code
    CHECK(describe_locale("ar-EG", "en").right_to_left);
    const LocaleInfo phonebook = describe_locale("de-u-co-phonebk", "en");
    CHECK_EQ(phonebook.unicode_keywords.size(), size_t{1});
    CHECK_EQ(phonebook.unicode_keywords[0].second, string("phonebk"));
    CHECK_EQ(describe_locale("ko_KR", "en").language_tag, string("ko-KR"));    // ICU id accepted too

    string error;
    CHECK_EQ(build_locale("sr", "Latn", "RS", "nu", "latn", error), string("sr-Latn-RS-u-nu-latn"));
    CHECK(error.empty());
    build_locale("not a language", "", "", "", "", error);
    CHECK(!error.empty());

    const string supported = "en-GB, en-US, fr, zh-Hant";
    CHECK_EQ(match_locales(supported, "en-AU", "en-US").supported, string("en-GB"));
    CHECK_EQ(match_locales(supported, "zh-HK", "en-US").supported, string("zh-Hant"));
    CHECK_EQ(match_locales(supported, "ja, fr-CA", "en-US").supported, string("fr"));
    CHECK_EQ(match_locales(supported, "ja", "en-US").supported, string("en-US"));  // nothing matches: default

    CHECK_EQ(display_names("en-GB", "en", true, false).locale_name, string("British English"));
    CHECK_EQ(display_names("en-GB", "en", false, false).locale_name, string("English (United Kingdom)"));
    CHECK_EQ(display_names("ko-KR", "ja", false, false).region, string("韓国"));

    const RegionInfo korea = describe_region("KR");
    CHECK(korea.error.empty());
    CHECK_EQ(korea.numeric_code, 410);
    CHECK_EQ(korea.containing, string("030"));
    CHECK(contains(describe_region("030").contained, string("KR")));

    const LocaleData ko = locale_data("ko");
    CHECK_EQ(ko.currency_code, string("KRW"));
    CHECK_EQ(ko.currency_digits, 0);
    CHECK_EQ(ko.measurement_system, string("SI (metric)"));
    CHECK_EQ(locale_data("en-US").measurement_system, string("US"));
    CHECK_EQ(locale_data("ar-EG").numbering_system, string("arab"));
    CHECK(!ko.exemplar_characters.empty());

    CHECK(contains(available_locales(), string("ko_KR")));
}

static void test_resource_bundle() {
    const string bundle = ICU_SHOWCASE_BUNDLE_DIR;

    const BundleContents ko = load_bundle(bundle, "ko");
    CHECK(ko.error.empty());
    CHECK_EQ(ko.actual_locale, string("ko"));
    bool found_greeting = false;
    for (const BundleItem& item : ko.items) {
        if (item.key == "greeting") {
            found_greeting = true;
            CHECK_EQ(item.type, string("string"));
            CHECK_EQ(item.value, string("\"안녕하세요\""));
        }
    }
    CHECK(found_greeting);

    // ko_KR has no bundle of its own: ICU falls back to ko and says so.
    const BundleContents ko_kr = load_bundle(bundle, "ko_KR");
    CHECK_EQ(ko_kr.status, string("U_USING_FALLBACK_WARNING"));
    CHECK_EQ(ko_kr.actual_locale, string("ko"));

    // Types in root.
    const BundleContents root = load_bundle(bundle, "root");
    CHECK(root.error.empty());
    for (const BundleItem& item : root.items) {
        if (item.key == "answer") CHECK_EQ(item.value, string("42"));
        if (item.key == "primes") CHECK_EQ(item.type, string("intvector"));
        if (item.key == "signature") CHECK_EQ(item.type, string("binary"));
        if (item.key == "weekdays") CHECK_EQ(item.type, string("array"));
        if (item.key == "menu") CHECK_EQ(item.type, string("table"));
    }

    // Per-item fallback: ko has no app_name, so it comes from root.
    string found_in, error;
    CHECK_EQ(bundle_string(bundle, "ko", "app_name", found_in, error), string("ICU4C Showcase"));
    CHECK_EQ(found_in, string("root"));
    CHECK_EQ(bundle_string(bundle, "ja", "greeting", found_in, error), string("こんにちは"));
    CHECK_EQ(found_in, string("ja"));
    bundle_string(bundle, "ko", "no_such_key", found_in, error);
    CHECK_EQ(error, string("U_MISSING_RESOURCE_ERROR"));

    // ICU's own locale data through the same API.
    CHECK(!load_bundle("", "de").items.empty());
}

int main() {
    test_converters();
    test_locales();
    test_resource_bundle();
    return check::result();
}
