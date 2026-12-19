// Tests for transliteration, regular expressions, IDNA / StringPrep / spoof
// checks, the I/O library and the trie structures.
#include "check.hpp"

#include <filesystem>
#include <string>
#include <vector>

#include "demos/internals/tries.hpp"
#include "demos/io/ustdio_demo.hpp"
#include "demos/regex/regex.hpp"
#include "demos/security/security.hpp"
#include "demos/translit/transliteration.hpp"

using namespace demo;
using std::string;

static bool has(const string& text, const string& part) {
    return text.find(part) != string::npos;
}

static void test_transliteration() {
    string error;
    CHECK(transliterator_ids().size() > size_t{100});
    CHECK_EQ(transliterate("Москва", "Any-Latin; Latin-ASCII", false, error), string("Moskva"));
    CHECK(error.empty());
    CHECK_EQ(transliterate("café", "NFD; [:Nonspacing Mark:] Remove; NFC", false, error), string("cafe"));
    CHECK_EQ(transliterate("a", "Any-Hex/Unicode", false, error), string("U+0061"));
    CHECK_EQ(transliterate("カタカナ", "Latin-Katakana", /*inverse=*/true, error), string("katakana"));
    CHECK_EQ(transliterate("한글", "Hangul-Latin", false, error), string("hangeul"));
    transliterate("x", "No-Such-Transform", false, error);
    CHECK(!error.empty());

    CHECK_EQ(transliterate_with_rules("abc", "a > x; c > z;", error), string("xbz"));
    CHECK(error.empty());
    transliterate_with_rules("abc", "a > ;;; >", error);
    CHECK(!error.empty());
    CHECK(!transliterator_display_name("Greek-Latin", "en").empty());
}

static void test_regex() {
    string error;
    const std::vector<RegexMatch> hangul = regex_find_all("\\p{Script=Hangul}+", "abc 한글 def 조선", {}, error);
    CHECK(error.empty());
    CHECK_EQ(hangul.size(), size_t{2});
    if (hangul.size() == 2) {
        CHECK_EQ(hangul[0].groups[0], string("한글"));
        CHECK_EQ(hangul[0].start, 4);
    }

    const std::vector<RegexMatch> dated = regex_find_all("(?<year>\\d{4})-(\\d{2})", "on 2026-12 and 1999-01", {}, error);
    CHECK_EQ(dated.size(), size_t{2});
    if (!dated.empty()) {
        CHECK_EQ(dated[0].groups.size(), size_t{3});
        CHECK_EQ(dated[0].groups[1], string("2026"));
    }

    RegexFlags insensitive;
    insensitive.case_insensitive = true;
    CHECK_EQ(regex_find_all("ÉCOLE", "école", insensitive, error).size(), size_t{1});
    CHECK(regex_find_all("ÉCOLE", "école", {}, error).empty());

    CHECK_EQ(regex_replace_all("(\\w+)@(\\w+)", "ann@example", "$2 at $1", {}, error), string("example at ann"));
    CHECK(regex_split(",\\s*", "a, b,c", error) == (std::vector<string>{"a", "b", "c"}));

    regex_find_all("(unclosed", "x", {}, error);
    CHECK(!error.empty());
}

static void test_security() {
    const IdnaOptions options;
    const IdnaResult ascii = idna_to_ascii("bücher.example", options);
    CHECK(ascii.error.empty() && ascii.errors.empty());
    CHECK_EQ(ascii.output, string("xn--bcher-kva.example"));
    CHECK_EQ(idna_to_unicode("xn--bcher-kva.example", options).output, string("bücher.example"));
    CHECK(!idna_to_ascii("a..b", options).errors.empty());         // empty label
    CHECK(!idna_to_ascii("-a.example", options).errors.empty());   // leading hyphen

    // ß: kept by nontransitional processing, mapped to "ss" by transitional.
    const IdnaResult sharp_s = idna_to_ascii("faß.de", options);
    CHECK_EQ(sharp_s.output, string("xn--fa-hia.de"));
    CHECK(sharp_s.transitional_different);
    IdnaOptions transitional;
    transitional.nontransitional = false;
    CHECK_EQ(idna_to_ascii("faß.de", transitional).output, string("fass.de"));

    string error;
    CHECK_EQ(stringprep("I\u00ADX", "saslprep", error), string("IX"));     // soft hyphen is mapped to nothing
    CHECK(error.empty());
    CHECK_EQ(stringprep("ExAmple", "nameprep", error), string("example"));  // nameprep case-folds
    stringprep("a\u0007b", "saslprep", error);                              // control characters are prohibited
    CHECK(!error.empty());

    const SpoofResult plain = spoof_check("paypal");
    CHECK(plain.error.empty());
    CHECK(plain.failed_checks.empty());
    CHECK_EQ(plain.restriction_level, string("ASCII"));

    const string fake = "p\u0430ypal";     // CYRILLIC SMALL LETTER A
    const SpoofResult mixed = spoof_check(fake);
    CHECK(!mixed.failed_checks.empty());
    CHECK_EQ(mixed.skeleton, plain.skeleton);
    CHECK(!confusable("paypal", fake, error).empty());
    CHECK(confusable("paypal", "google", error).empty());
}

static void test_io() {
    CHECK(!default_converter_name().empty());

    const string english = printf_demo("en", "Total", 3, 5.5);
    CHECK(has(english, "Total: 3 items") && has(english, "5.50"));
    CHECK(has(printf_demo("de", "Summe", 3, 5.5), "5,50"));

    const ScanResult scanned = scanf_demo("42 3.5 hello");
    CHECK_EQ(scanned.fields, 3);
    CHECK_EQ(scanned.count, 42);
    CHECK_EQ(scanned.amount, 3.5);
    CHECK_EQ(scanned.word, string("hello"));

    const string path = (std::filesystem::temp_directory_path() / "icu4c_showcase_io_test.txt").string();
    string bytes, error;
    CHECK_EQ(file_round_trip(path, "héllo 한글", "UTF-8", bytes, error), string("héllo 한글"));
    CHECK(error.empty());
    CHECK_EQ(file_round_trip(path, "héllo", "ISO-8859-1", bytes, error), string("héllo"));
    CHECK(bytes.rfind("68 E9 6C", 0) == 0);     // é is the single byte E9 in Latin-1

    CHECK_EQ(stream_round_trip("héllo wörld 한글"), string("héllo wörld 한글"));
}

static void test_internals() {
    const std::vector<TrieEntry> entries = {{"a", 1}, {"ab", 2}, {"abc", 3}, {"b", 4}};
    const TrieLookup bytes = bytes_trie_lookup(entries, "abx");
    CHECK(bytes.error.empty());
    CHECK_EQ(bytes.steps.size(), size_t{3});
    CHECK_EQ(bytes.steps[2].result, string("no match"));
    CHECK_EQ(bytes.prefix_matches.size(), size_t{2});
    CHECK_EQ(bytes.prefix_matches[1].value, 2);
    CHECK_EQ(bytes.all_entries.size(), size_t{4});
    CHECK(bytes.serialized_size > 0);
    CHECK(!bytes_trie_lookup({{"a", 1}, {"a", 2}}, "a").error.empty());     // duplicate key

    const TrieLookup uchars = uchars_trie_lookup({{"한", 1}, {"한글", 2}, {"한국", 3}}, "한글날");
    CHECK(uchars.error.empty());
    CHECK_EQ(uchars.prefix_matches.size(), size_t{2});
    CHECK_EQ(uchars.all_entries.size(), size_t{3});

    const CodePointTrieResult trie = code_point_trie({{0x41, 0x5A, 1}, {0x61, 0x7A, 2}}, 0, 'b');
    CHECK(trie.error.empty());
    CHECK_EQ(trie.lookup_value, 2u);
    CHECK(trie.serialized_size > 0);
    bool found = false;
    for (const CodePointRange& range : trie.ranges) {
        if (range.start == 0x41 && range.end == 0x5A && range.value == 1) found = true;
    }
    CHECK(found);

    const auto versions = version_info();
    CHECK(!versions.empty());
    CHECK(versions[0].second.rfind("79.", 0) == 0);
}

int main() {
    test_transliteration();
    test_regex();
    test_security();
    test_io();
    test_internals();
    return check::result();
}
