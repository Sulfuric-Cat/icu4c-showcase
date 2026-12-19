// ImGui panels for the "Security & IDN", "I/O" and "Data internals" tabs.
// Drawing only.
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "common/icu_text.hpp"
#include "demos/internals/tries.hpp"
#include "demos/io/ustdio_demo.hpp"
#include "demos/security/security.hpp"

namespace demo {

static std::string joined(const std::vector<std::string>& items, const char* empty) {
    if (items.empty()) return empty;
    std::string out;
    for (const std::string& item : items) {
        if (!out.empty()) out += "; ";
        out += item;
    }
    return out;
}

void draw_security_panel() {
    if (ui::section("IDNA (UTS #46)")) {
        static std::string name = "bücher.example";
        static IdnaOptions options;
        ui::input("domain name", name);
        ui::samples(name, {{"bücher", "bücher.example"}, {"faß (ß)", "faß.de"}, {"Korean", "한국.kr"},
                           {"Punycode", "xn--bcher-kva.example"}, {"empty label", "a..b"},
                           {"mixed bidi", "אבג1.example"}, {"uppercase", "EXAMPLE。COM"}});
        ImGui::Checkbox("nontransitional", &options.nontransitional);
        ImGui::SameLine();
        ImGui::Checkbox("STD3 rules", &options.use_std3_rules);
        ImGui::SameLine();
        ImGui::Checkbox("check bidi", &options.check_bidi);
        ImGui::SameLine();
        ImGui::Checkbox("check ZWJ/ZWNJ context", &options.check_contextj);
        const IdnaResult ascii = idna_to_ascii(name, options);
        const IdnaResult unicode = idna_to_unicode(name, options);
        ui::error(ascii.error);
        ui::value("nameToASCII", ascii.output);
        ui::value("  problems", joined(ascii.errors, "none"));
        ui::value("nameToUnicode", unicode.output);
        ui::value("  problems", joined(unicode.errors, "none"));
        ui::value("transitional processing would differ", ascii.transitional_different ? "yes" : "no");
    }

    if (ui::section("StringPrep")) {
        static std::string text = "User\u00ADName Ⅸ";
        static int profile = 1;
        const char* profiles[] = {"nameprep", "saslprep", "nodeprep", "resourceprep", "ldap"};
        ui::input("input##sprep", text);
        ui::combo("profile", profile, {"RFC 3491 Nameprep", "RFC 4013 SASLprep", "RFC 3920 Nodeprep",
                                       "RFC 3920 Resourceprep", "RFC 4518 LDAP"});
        std::string error;
        const std::string prepared = stringprep(text, profiles[profile], error);
        ui::value("prepared", error.empty() ? prepared : "rejected: " + error);
        ui::value("code points", showcase::code_point_list(prepared));
        ui::note("A profile maps (case folding, deleting soft hyphens), normalizes, then rejects prohibited "
                 "characters. Used for user names and passwords before comparison.");
    }

    if (ui::section("SpoofChecker (UTS #39)")) {
        static std::string identifier = "p\u0430ypal";
        ui::input("identifier", identifier);
        ui::samples(identifier, {{"Latin", "paypal"}, {"Cyrillic a", "p\u0430ypal"}, {"all Cyrillic", "\u0440\u0430\u0443\u0440\u0430\u04cf"},
                                 {"mixed digits", "a1\u0661"}, {"invisible", "pay\u200Bpal"},
                                 {"Latin + Han", "abc中文"}});
        const SpoofResult result = spoof_check(identifier);
        ui::error(result.error);
        ui::value("code points", showcase::code_point_list(identifier));
        ui::value("restriction level", result.restriction_level);
        ui::value("failed checks", joined(result.failed_checks, "none"));
        ui::value("skeleton", result.skeleton);

        static std::string other = "paypal";
        ui::input("compare with", other);
        std::string error;
        ui::value("confusable", joined(confusable(identifier, other, error), "not confusable"));
        ui::error(error);
        ui::note("Two strings are confusable when their skeletons are equal. Store skeletons to detect a new "
                 "account name that looks like an existing one.");
    }
}

void draw_io_panel() {
    static std::string locale = "de";
    ui::locale_input("locale##io", locale);
    ui::value("ICU default converter on this system", default_converter_name());
    ui::note("ustdio/ustream convert char data with the default converter. These demos switch it to UTF-8 so "
             "the output is the same on every platform.");

    if (ui::section("u_fprintf / u_sscanf")) {
        static std::string name = "Größe";
        static int count = 1234;
        static double total = 5678.9;
        ui::input("name (%S)", name);
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputInt("count (%d)", &count);
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputDouble("total (%.2f)", &total);
        ui::value("u_fprintf(\"%S: %d items, total %.2f\")", printf_demo(locale, name, count, total));

        static std::string to_scan = "42 3.5 hello";
        ui::input("u_sscanf(\"%d %lf %S\") input", to_scan);
        const ScanResult scanned = scanf_demo(to_scan);
        ui::value("fields read", std::to_string(scanned.fields));
        ui::value("values", std::to_string(scanned.count) + ", " + std::to_string(scanned.amount) + ", \"" +
                                scanned.word + "\"");
    }

    if (ui::section("UFILE with a charset, ustream")) {
        static std::string text = "Grüße 한글 €";
        static std::string charset = "UTF-16LE";
        ui::input("text##io", text);
        ui::input("file charset", charset);
        ui::samples(charset, {{"UTF-8", "UTF-8"}, {"UTF-16LE", "UTF-16LE"}, {"EUC-KR", "EUC-KR"},
                              {"ISO-8859-1", "ISO-8859-1"}});
        const std::string path = (std::filesystem::temp_directory_path() / "icu4c_showcase_io_demo.txt").string();
        std::string bytes, error;
        const std::string read_back = file_round_trip(path, text, charset, bytes, error);
        ui::error(error);
        ui::value("bytes written by u_fprintf", bytes);
        ui::value("read back with u_fgets", read_back);
        ui::value("operator<< then operator>>", stream_round_trip(text));
    }
}

void draw_internals_panel() {
    if (ui::section("Versions")) {
        std::vector<std::vector<std::string>> rows;
        for (const auto& entry : version_info()) rows.push_back({entry.first, entry.second});
        ui::table("versions", {"what", "value"}, rows);
    }

    if (ui::section("BytesTrie / UCharsTrie")) {
        static std::string keys = "a=1\nab=2\nabc=3\nabout=4\nb=5\n한=10\n한글=11\n한국=12";
        static std::string input = "about";
        static int kind = 0;
        ui::input_multiline("entries (key=value per line)", keys, 5);
        ui::input("lookup##trie", input);
        ui::combo("trie", kind, {"BytesTrie (UTF-8 bytes)", "UCharsTrie (UTF-16 units)"});
        std::vector<TrieEntry> entries;
        for (const std::string& line : ui::split_lines(keys)) {
            const size_t equals = line.rfind('=');
            if (equals == std::string::npos) continue;
            entries.push_back({line.substr(0, equals), std::atoi(line.c_str() + equals + 1)});
        }
        const TrieLookup lookup = kind == 0 ? bytes_trie_lookup(entries, input) : uchars_trie_lookup(entries, input);
        ui::error(lookup.error);
        ui::value("serialized size", std::to_string(lookup.serialized_size) + (kind == 0 ? " bytes" : " UTF-16 units"));
        std::vector<std::vector<std::string>> steps;
        for (const TrieStep& step : lookup.steps) steps.push_back({step.consumed, step.result});
        ui::table("steps", {"input so far", "trie.next() says"}, steps, 220.0f);
        std::string prefixes;
        for (const TrieEntry& entry : lookup.prefix_matches) prefixes += entry.key + "=" + std::to_string(entry.value) + "  ";
        ui::value("keys that are prefixes of the input", prefixes);
        std::string all;
        for (const TrieEntry& entry : lookup.all_entries) all += entry.key + "=" + std::to_string(entry.value) + "  ";
        ui::value("iterator over the whole trie", all);
    }

    if (ui::section("UCPTrie (code point trie)")) {
        static int lookup = 0xAC00;
        ImGui::SetNextItemWidth(160.0f);
        ImGui::InputInt("code point to look up", &lookup, 1, 16, ImGuiInputTextFlags_CharsHexadecimal);
        const CodePointTrieResult trie = code_point_trie(
            {{0x41, 0x5A, 1}, {0x61, 0x7A, 2}, {0x3040, 0x309F, 3}, {0xAC00, 0xD7A3, 4}, {0x1F600, 0x1F64F, 5}}, 0,
            lookup);
        ui::error(trie.error);
        ui::value("ucptrie_get", std::to_string(trie.lookup_value));
        ui::value("serialized size", std::to_string(trie.serialized_size) + " bytes for all of U+0000..U+10FFFF");
        std::vector<std::vector<std::string>> rows;
        for (const CodePointRange& range : trie.ranges) {
            rows.push_back({showcase::code_point_label(range.start), showcase::code_point_label(range.end),
                            std::to_string(range.value)});
        }
        ui::table("ranges", {"start", "end", "value"}, rows, 240.0f);
        ui::note("Values: 1 A-Z, 2 a-z, 3 Hiragana, 4 Hangul syllables, 5 emoticons, 0 everything else. This is "
                 "the structure behind ICU's character property lookups.");
    }
}

}  // namespace demo
