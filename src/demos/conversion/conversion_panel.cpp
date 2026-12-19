// ImGui panel for the "Conversion" tab. Drawing only.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/fonts.hpp"
#include "app/ui.hpp"
#include "demos/conversion/charset_detection.hpp"
#include "demos/conversion/converters.hpp"

namespace demo {

void draw_conversion_panel() {
    static std::string text = "Grüße, 日本語, 한국어, € and 😀";
    static std::string charset = "Shift_JIS";
    static int action = 2;
    static bool fallbacks = false;
    static const std::vector<std::string> all_converters = available_converters();

    ui::input("Unicode text##conv", text);
    ui::samples(text, {{"mixed", "Grüße, 日本語, 한국어, € and 😀"},
                       {"Latin-1 range", "Crème brûlée, façade, Ærøskøbing"},
                       {"Cyrillic", "Съешь же ещё этих мягких французских булок"},
                       {"fullwidth", "ＡＢＣ１２３"}});
    ui::input("charset##conv", charset);
    ui::samples(charset, {{"Shift_JIS", "Shift_JIS"}, {"EUC-KR", "EUC-KR"}, {"windows-1252", "windows-1252"},
                          {"ISO-8859-1", "ISO-8859-1"}, {"GB18030", "GB18030"}, {"UTF-16LE", "UTF-16LE"},
                          {"UTF-7", "UTF-7"}, {"SCSU", "SCSU"}, {"BOCU-1", "BOCU-1"}, {"ibm-37 (EBCDIC)", "ibm-37"}});
    ui::combo("on unmappable / malformed", action,
              {"stop with an error", "skip", "substitute", "escape as &#xNNNN;", "escape as \\uNNNN"});
    ImGui::Checkbox("use fallback (best-fit) mappings", &fallbacks);

    if (ui::section("Unicode -> charset -> Unicode")) {
        const auto on_error = static_cast<ConversionErrorAction>(action);
        const ConversionResult encoded = encode(text, charset, on_error, fallbacks);
        if (!encoded.error.empty()) {
            ui::error("encode: " + encoded.error);
        } else {
            ImGui::PushFont(app::fonts().mono, 0.0f);
            ui::value("bytes", to_hex(encoded.bytes));
            ImGui::PopFont();
            ui::value("size", std::to_string(encoded.bytes.size()) + " bytes (UTF-8: " + std::to_string(text.size()) +
                                  ")");
            const ConversionResult decoded = decode(encoded.bytes, charset, on_error);
            ui::value("decoded again", decoded.error.empty() ? decoded.bytes : decoded.error);
        }
        ui::note("SCSU and BOCU-1 are Unicode compression schemes: every character round-trips, in fewer bytes "
                 "than UTF-8 for most non-Latin text. Fallbacks allow lossy best-fit mappings such as fullwidth "
                 "A to A.");
    }

    if (ui::section("Decode raw bytes")) {
        static std::string hex = "93 FA 96 7B 8C EA FF 41";
        static std::string source_charset = "Shift_JIS";
        ui::input("bytes (hex)", hex);
        ui::input("as charset", source_charset);
        const std::string bytes = from_hex(hex);
        const ConversionResult decoded = decode(bytes, source_charset, static_cast<ConversionErrorAction>(action));
        ui::value("text", decoded.error.empty() ? decoded.bytes : decoded.error);
        int32_t signature_length = 0;
        const std::string signature = detect_unicode_signature(bytes, signature_length);
        ui::value("ucnv_detectUnicodeSignature",
                  signature.empty() ? "no byte order mark"
                                    : signature + " (" + std::to_string(signature_length) + " byte signature)");
    }

    if (ui::section("Charset detection (ucsdet)")) {
        static int sample_charset = 0;
        ui::combo("encode the text above as", sample_charset,
                  {"UTF-8", "Shift_JIS", "EUC-KR", "windows-1252", "windows-1251", "UTF-16LE", "Big5"});
        const char* names[] = {"UTF-8", "Shift_JIS", "EUC-KR", "windows-1252", "windows-1251", "UTF-16LE", "Big5"};
        const ConversionResult sample = encode(text, names[sample_charset], ConversionErrorAction::Substitute, false);
        std::string error;
        std::vector<std::vector<std::string>> rows;
        for (const CharsetMatch& match : detect_charset(sample.bytes, error)) {
            rows.push_back({match.name, match.language, std::to_string(match.confidence)});
        }
        ui::error(error);
        ui::table("matches", {"charset", "language", "confidence"}, rows, 200.0f);
        ui::note("Detection is statistical. It needs a few dozen bytes of natural-language text, and single-byte "
                 "charsets of the same family are easily confused.");
    }

    if (ui::section("Converter information and selection")) {
        const ConverterInfo info = describe_converter(charset);
        if (!info.error.empty()) {
            ui::error(info.error);
        } else {
            ui::value("canonical name", info.canonical_name);
            ui::value("MIME name", info.mime_name);
            ui::value("bytes per character",
                      std::to_string(info.min_bytes_per_char) + " to " + std::to_string(info.max_bytes_per_char));
            std::string aliases;
            for (const std::string& alias : info.aliases) aliases += alias + "  ";
            ui::value("aliases", aliases);
        }
        ui::value("converters available", std::to_string(all_converters.size()));

        std::string error;
        std::string able;
        for (const std::string& name : charsets_able_to_encode(
                 text, {"US-ASCII", "ISO-8859-1", "windows-1252", "Shift_JIS", "EUC-KR", "GB18030", "UTF-8"}, error)) {
            able += name + "  ";
        }
        ui::error(error);
        ui::value("UConverterSelector: can encode the text", able.empty() ? "(none of the candidates)" : able);
    }
}

}  // namespace demo
