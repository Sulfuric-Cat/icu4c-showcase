#include "demos/bidi/bidi.hpp"

#include <unicode/ubidi.h>
#include <unicode/ubiditransform.h>
#include <unicode/unistr.h>
#include <unicode/ushape.h>

#include "common/icu_text.hpp"

namespace demo {

static UBiDiLevel paragraph_level(BaseDirection base) {
    switch (base) {
        case BaseDirection::LeftToRight: return 0;
        case BaseDirection::RightToLeft: return 1;
        // "Auto": take the direction of the first strong character, and
        // left-to-right if there is none (rule P2/P3 with an LTR default).
        case BaseDirection::Auto: break;
    }
    return UBIDI_DEFAULT_LTR;
}

BidiResult analyze_bidi(std::string_view text, BaseDirection base) {
    BidiResult result;
    const icu::UnicodeString source = showcase::from_utf8(text);
    UErrorCode status = U_ZERO_ERROR;

    UBiDi* bidi = ubidi_openSized(source.length(), 0, &status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    // The UBiDi object keeps a pointer to the text: `source` must outlive it.
    ubidi_setPara(bidi, source.getBuffer(), source.length(), paragraph_level(base), nullptr, &status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        ubidi_close(bidi);
        return result;
    }

    result.paragraph_level = ubidi_getParaLevel(bidi);
    switch (ubidi_getDirection(bidi)) {
        case UBIDI_LTR: result.direction = "LTR"; break;
        case UBIDI_RTL: result.direction = "RTL"; break;
        default: result.direction = "MIXED"; break;
    }

    const UBiDiLevel* levels = ubidi_getLevels(bidi, &status);
    if (U_SUCCESS(status)) {
        result.levels.assign(levels, levels + source.length());
    }

    // Visual runs: stretches of one direction, in the order they appear on
    // the line from left to right. Each run stores its logical position.
    const int32_t run_count = ubidi_countRuns(bidi, &status);
    for (int32_t i = 0; U_SUCCESS(status) && i < run_count; ++i) {
        BidiRun run;
        const UBiDiDirection direction = ubidi_getVisualRun(bidi, i, &run.logical_start, &run.length);
        run.right_to_left = direction == UBIDI_RTL;
        run.level = run.length > 0 ? result.levels[static_cast<size_t>(run.logical_start)] : 0;
        run.text = showcase::to_utf8(source.getBuffer() + run.logical_start, run.length);
        result.visual_runs.push_back(run);
    }

    result.logical_to_visual.resize(static_cast<size_t>(source.length()));
    if (source.length() > 0) {
        ubidi_getLogicalMap(bidi, result.logical_to_visual.data(), &status);
    }

    // Reordered text. UBIDI_DO_MIRRORING replaces "(" by ")" etc. in
    // right-to-left runs so that brackets still face the right way.
    icu::UnicodeString visual;
    char16_t* buffer = visual.getBuffer(source.length() + 1);
    const int32_t length =
        ubidi_writeReordered(bidi, buffer, source.length() + 1, UBIDI_DO_MIRRORING, &status);
    visual.releaseBuffer(U_SUCCESS(status) ? length : 0);
    result.visual_text = showcase::to_utf8(visual);

    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
    }
    ubidi_close(bidi);
    return result;
}

std::string bidi_transform(std::string_view text, bool to_visual, BaseDirection base, bool shape_arabic,
                           std::string& error) {
    error.clear();
    const icu::UnicodeString source = showcase::from_utf8(text);
    UErrorCode status = U_ZERO_ERROR;
    UBiDiTransform* transform = ubiditransform_open(&status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    const UBiDiLevel level = paragraph_level(base);
    const uint32_t shaping =
        shape_arabic ? (U_SHAPE_LETTERS_SHAPE | U_SHAPE_LENGTH_FIXED_SPACES_NEAR) : U_SHAPE_LETTERS_NOOP;

    icu::UnicodeString result;
    const int32_t capacity = source.length() * 2 + 8;
    char16_t* buffer = result.getBuffer(capacity);
    const int32_t length = ubiditransform_transform(
        transform, source.getBuffer(), source.length(), buffer, capacity,
        level, to_visual ? UBIDI_LOGICAL : UBIDI_VISUAL,    // input: level and order
        level, to_visual ? UBIDI_VISUAL : UBIDI_LOGICAL,    // output: level and order
        UBIDI_MIRRORING_ON, shaping, &status);
    result.releaseBuffer(U_SUCCESS(status) ? length : 0);
    ubiditransform_close(transform);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(result);
}

std::string shape_arabic(std::string_view text, const ArabicShapingOptions& options, std::string& error) {
    error.clear();
    const icu::UnicodeString source = showcase::from_utf8(text);

    uint32_t flags = U_SHAPE_TEXT_DIRECTION_LOGICAL;
    flags |= options.shape_letters ? U_SHAPE_LETTERS_SHAPE : U_SHAPE_LETTERS_UNSHAPE;
    // Lam + Alef becomes one ligature code point: either let the string get
    // shorter, or keep its length and pad with a space.
    flags |= options.lam_alef_ligatures_resize ? U_SHAPE_LENGTH_GROW_SHRINK : U_SHAPE_LENGTH_FIXED_SPACES_NEAR;
    if (options.european_to_arabic_digits) {
        flags |= U_SHAPE_DIGITS_EN2AN;
        flags |= options.extended_digits ? U_SHAPE_DIGIT_TYPE_AN_EXTENDED : U_SHAPE_DIGIT_TYPE_AN;
    }

    UErrorCode status = U_ZERO_ERROR;
    icu::UnicodeString result;
    const int32_t capacity = source.length() * 2 + 8;
    char16_t* buffer = result.getBuffer(capacity);
    const int32_t length = u_shapeArabic(source.getBuffer(), source.length(), buffer, capacity, flags, &status);
    result.releaseBuffer(U_SUCCESS(status) ? length : 0);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(result);
}

}  // namespace demo
