// The Unicode Bidirectional Algorithm (UAX #9) and Arabic shaping.
//
// Headers:   <unicode/ubidi.h>, <unicode/ubiditransform.h>, <unicode/ushape.h>
// Library:   ICU::uc
// Shows:     ubidi_setPara, paragraph level and direction, per-character
//            embedding levels, visual runs, logical <-> visual index maps,
//            ubidi_writeReordered (with mirroring), ubiditransform_transform
//            (logical <-> visual in one call), u_shapeArabic (contextual
//            letter forms as presentation-form code points, digit shaping).
// Guide:     https://unicode-org.github.io/icu/userguide/transforms/bidi.html
//
// Note: u_shapeArabic maps letters to the Arabic Presentation Forms block. It
// predates OpenType shaping and is meant for terminals and legacy systems;
// real text rendering shapes with HarfBuzz (see src/textrender).
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace demo {

enum class BaseDirection { Auto, LeftToRight, RightToLeft };

struct BidiRun {
    int32_t logical_start = 0;  // UTF-16 index into the logical text
    int32_t length = 0;
    int level = 0;              // even = left-to-right, odd = right-to-left
    bool right_to_left = false;
    std::string text;           // the run's text in logical order
};

struct BidiResult {
    int paragraph_level = 0;
    std::string direction;              // "LTR", "RTL" or "MIXED"
    std::vector<int> levels;            // one per UTF-16 code unit
    std::vector<BidiRun> visual_runs;   // left to right on the line
    std::vector<int32_t> logical_to_visual;
    std::string visual_text;            // characters in display order, mirrored
    std::string error;
};

BidiResult analyze_bidi(std::string_view text, BaseDirection base);

// Logical -> visual (or back) in one call with ubiditransform.
// `shape_arabic` additionally applies u_shapeArabic letter shaping.
std::string bidi_transform(std::string_view text, bool to_visual, BaseDirection base, bool shape_arabic,
                           std::string& error);

struct ArabicShapingOptions {
    bool shape_letters = true;          // U_SHAPE_LETTERS_SHAPE (false: unshape)
    bool european_to_arabic_digits = false;     // U_SHAPE_DIGITS_EN2AN
    bool extended_digits = false;       // Eastern Arabic-Indic digits (Persian/Urdu) instead of Arabic-Indic
    bool lam_alef_ligatures_resize = true;      // U_SHAPE_LENGTH_GROW_SHRINK
};

std::string shape_arabic(std::string_view text, const ArabicShapingOptions& options, std::string& error);

}  // namespace demo
