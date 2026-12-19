// Tests for the text-level demos: strings, properties, case mapping,
// normalization, bidi and boundary analysis.
#include "check.hpp"

#include <string>
#include <vector>

#include "demos/bidi/bidi.hpp"
#include "demos/breaks/breaks.hpp"
#include "demos/casemap/case_mapping.hpp"
#include "demos/normalization/normalization.hpp"
#include "demos/strings/char_properties.hpp"
#include "demos/strings/unicode_string.hpp"
#include "demos/strings/utf_iteration.hpp"

using namespace demo;
using std::string;

static void test_strings() {
    const StringInfo info = describe_string("a😀");
    CHECK_EQ(info.utf8_bytes, 5);
    CHECK_EQ(info.utf16_units, 3);
    CHECK_EQ(info.code_points, 2);
    CHECK(info.has_supplementary);
    CHECK_EQ(info.reversed, string("😀a"));

    CHECK_EQ(substring_by_code_points("a😀b", 1, 1), string("😀"));
    CHECK_EQ(find_and_replace("hello", "l", "L"), string("heLLo"));
    CHECK_EQ(unescape("caf\\u00E9"), string("café"));
    CHECK_EQ(escape_non_ascii("é😀"), string("\\u00E9\\U0001F600"));

    // U+FF21 vs U+1F600: the two orders disagree.
    CHECK(compare_code_unit_order("\xEF\xBC\xA1", "😀") > 0);
    CHECK(compare_code_point_order("\xEF\xBC\xA1", "😀") < 0);

    string round_trip;
    CHECK(c_api_round_trip("héllo 한글", round_trip).rfind("U_", 0) == 0);
    CHECK_EQ(round_trip, string("héllo 한글"));
}

static void test_iteration() {
    // "a", an ill-formed lead byte, "(".
    const string broken = "a\xC3\x28";
    const std::vector<CodePointEntry> macros = iterate_utf8_macros(broken);
    const std::vector<CodePointEntry> cpp = iterate_utf8_cpp(broken);
    CHECK_EQ(macros.size(), size_t{3});
    CHECK_EQ(cpp.size(), size_t{3});
    CHECK(macros[0].well_formed && !macros[1].well_formed && macros[2].well_formed);
    CHECK(cpp[0].well_formed && !cpp[1].well_formed && cpp[2].well_formed);
    CHECK_EQ(cpp[1].code_point, 0xFFFD);

    const std::vector<CodePointEntry> utext = iterate_utext("é😀");
    CHECK_EQ(utext.size(), size_t{2});
    CHECK_EQ(utext[0].length, 2);       // native index = bytes
    CHECK_EQ(utext[1].length, 4);
    CHECK_EQ(utext[1].code_point, 0x1F600);
    CHECK_EQ(iterate_utext_backwards("ab").front(), static_cast<UChar32>('b'));

    const std::u16string utf16 = to_utf16("a😀");
    CHECK_EQ(utf16.size(), size_t{3});
    CHECK_EQ(iterate_utf16_macros(utf16).size(), size_t{2});
    CHECK_EQ(iterate_utf16_cpp(utf16)[1].length, 2);
    CHECK_EQ(to_utf32("a😀").size(), size_t{2});
    CHECK_EQ(hex_units(std::string_view("é")), string("C3 A9"));
}

static void test_properties() {
    const CharInfo a = describe_code_point('a');
    CHECK_EQ(a.name, string("LATIN SMALL LETTER A"));
    CHECK_EQ(a.general_category, string("Lowercase_Letter"));
    CHECK_EQ(a.script, string("Latin"));
    CHECK(a.is_alphabetic);

    CHECK_EQ(describe_code_point(0x00BD).numeric_value, string("0.5"));     // VULGAR FRACTION ONE HALF
    CHECK_EQ(describe_code_point(0xD55C).east_asian_width, string("Wide")); // Hangul syllable
    CHECK(describe_code_point(0x1F600).is_emoji_presentation);
    CHECK(!describe_code_point(0x0640).script_extensions.empty());          // ARABIC TATWEEL

    CHECK_EQ(code_point_from_name("GRINNING FACE"), 0x1F600);
    CHECK_EQ(code_point_from_name("NO SUCH NAME"), -1);
    CHECK(is_rgi_emoji("👩‍👩‍👧‍👦"));
    CHECK(!is_rgi_emoji("ab"));

    const SetResult set = parse_unicode_set("[a-c{ch}]", 10);
    CHECK(set.ok);
    CHECK_EQ(set.size, 4);
    CHECK_EQ(set.code_points.size(), size_t{3});
    CHECK_EQ(set.strings.size(), size_t{1});
    CHECK(!parse_unicode_set("[a-", 10).ok);

    string error;
    const auto runs = span_text("abc123", "[0-9]", error);
    CHECK_EQ(runs.size(), size_t{2});
    CHECK(runs[0].first == "abc" && !runs[0].second);
    CHECK(runs[1].first == "123" && runs[1].second);
}

static void test_case_mapping() {
    CHECK_EQ(map_case("i", CaseOperation::Upper, "tr").text, string("İ"));     // Turkish dotted capital I
    CHECK_EQ(map_case("i", CaseOperation::Upper, "en").text, string("I"));
    CHECK_EQ(map_case("άλφα", CaseOperation::Upper, "el").text, string("ΑΛΦΑ")); // Greek: accents dropped
    CHECK_EQ(map_case("ijsland", CaseOperation::Title, "nl").text, string("IJsland"));
    CHECK_EQ(map_case("hello wORLD", CaseOperation::Title, "en").text, string("Hello World"));

    TitleOptions keep_rest;
    keep_rest.no_lowercase = true;
    CHECK_EQ(map_case("hello wORLD", CaseOperation::Title, "en", keep_rest).text, string("Hello WORLD"));

    const CaseResult sharp_s = map_case("Straße", CaseOperation::Upper, "de");
    CHECK_EQ(sharp_s.text, string("STRASSE"));
    CHECK(!sharp_s.edits.empty());
    CHECK_EQ(map_case("Straße", CaseOperation::Fold, "").text, string("strasse"));
    CHECK(equals_ignoring_case("Straße", "STRASSE"));

    string error;
    CHECK_EQ(to_upper_utf8("istanbul", "tr", error), string("İSTANBUL"));
    CHECK(error.empty());
}

static void test_normalization() {
    CHECK_EQ(normalize("e\u0301", NormalizationForm::NFC).text, string("é"));
    CHECK_EQ(normalize("é", NormalizationForm::NFD).text, string("e\u0301"));
    CHECK_EQ(normalize("é", NormalizationForm::NFD).quick_check, string("NO"));
    CHECK(normalize("é", NormalizationForm::NFC).is_normalized);
    CHECK_EQ(normalize("ﬁ", NormalizationForm::NFKC).text, string("fi"));
    CHECK_EQ(normalize("Ａ", NormalizationForm::NFKC_Casefold).text, string("a"));
    CHECK_EQ(decomposition(0xE9, NormalizationForm::NFD), string("U+0065 U+0301"));
    CHECK(decomposition('a', NormalizationForm::NFD).empty());

    CHECK(canonically_equivalent("é", "e\u0301", false));
    CHECK(!canonically_equivalent("é", "E\u0301", false));
    CHECK(canonically_equivalent("é", "E\u0301", true));
    CHECK(canonical_equivalents("é", 10).size() >= size_t{2});

    // Only Latin letters are composed; the Hangul jamo stay decomposed.
    const NormalizationResult filtered =
        normalize_filtered("e\u0301 \u1112\u1161", NormalizationForm::NFC, "[[:Latin:][:Mn:]]");
    CHECK(filtered.error.empty());
    CHECK_EQ(filtered.text, string("é \u1112\u1161"));
}

static void test_bidi() {
    const BidiResult mixed = analyze_bidi("abc אבג def", BaseDirection::Auto);
    CHECK(mixed.error.empty());
    CHECK_EQ(mixed.paragraph_level, 0);
    CHECK_EQ(mixed.direction, string("MIXED"));
    CHECK_EQ(mixed.visual_runs.size(), size_t{3});
    CHECK(mixed.visual_runs[1].right_to_left);
    CHECK_EQ(mixed.visual_text, string("abc גבא def"));
    CHECK_EQ(mixed.levels.size(), size_t{11});

    CHECK_EQ(analyze_bidi("אבג", BaseDirection::Auto).direction, string("RTL"));
    CHECK_EQ(analyze_bidi("abc", BaseDirection::RightToLeft).paragraph_level, 1);

    string error;
    CHECK_EQ(bidi_transform("abc אבג", true, BaseDirection::LeftToRight, false, error), string("abc גבא"));
    CHECK(error.empty());

    // Shaped Arabic uses presentation forms (U+FE70..U+FEFF).
    const string shaped = shape_arabic("سلام", ArabicShapingOptions{}, error);
    CHECK(error.empty());
    CHECK(shaped != "سلام");
    CHECK(static_cast<unsigned char>(shaped[0]) == 0xEF);   // UTF-8 lead byte of U+F000..U+FFFF
    ArabicShapingOptions digits;
    digits.european_to_arabic_digits = true;
    CHECK_EQ(shape_arabic("123", digits, error), string("١٢٣"));
}

static void test_breaks() {
    string error;
    const std::vector<Segment> words = segments("Hello, world", BreakKind::Word, "en", error);
    CHECK(error.empty());
    CHECK_EQ(words.size(), size_t{4});
    CHECK_EQ(words[0].text, string("Hello"));
    CHECK_EQ(words[0].status, string("letter"));

    // One user-perceived character each: e + combining accent, a ZWJ family.
    CHECK_EQ(segments("e\u0301👩‍👩‍👧‍👦", BreakKind::Character, "en", error).size(), size_t{2});

    // Thai has no spaces between words: the dictionary finds them.
    const std::vector<Segment> thai = segments("สวัสดีครับ", BreakKind::Word, "th", error);
    CHECK_EQ(thai.size(), size_t{2});
    CHECK_EQ(thai[0].text, string("สวัสดี"));

    CHECK(segments("one two", BreakKind::Line, "en", error).size() == size_t{2});

    const string sentence = "Mr. Smith went home. He slept.";
    CHECK_EQ(segments(sentence, BreakKind::Sentence, "en", error).size(), size_t{3});
    CHECK_EQ(sentences_with_suppressions(sentence, "en", {}, error).size(), size_t{2});
    CHECK(error.empty());

    const std::vector<Segment> custom = custom_rule_segments("abc123", "[a-z]+ {100}; [0-9]+ {200}; .;", error);
    CHECK(error.empty());
    CHECK_EQ(custom.size(), size_t{2});
    if (custom.size() == 2) {
        CHECK_EQ(custom[0].rule_status, 100);
        CHECK_EQ(custom[1].rule_status, 200);
    }
    custom_rule_segments("abc", "[a-z", error);
    CHECK(!error.empty());
}

int main() {
    test_strings();
    test_iteration();
    test_properties();
    test_case_mapping();
    test_normalization();
    test_bidi();
    test_breaks();
    return check::result();
}
