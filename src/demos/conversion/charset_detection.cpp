#include "demos/conversion/charset_detection.hpp"

#include <unicode/ucsdet.h>

#include "common/icu_text.hpp"

namespace demo {

std::vector<CharsetMatch> detect_charset(std::string_view bytes, std::string& error) {
    error.clear();
    std::vector<CharsetMatch> result;
    UErrorCode status = U_ZERO_ERROR;
    UCharsetDetector* detector = ucsdet_open(&status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return result;
    }
    // The detector does not copy the input: `bytes` must stay valid.
    ucsdet_setText(detector, bytes.data(), static_cast<int32_t>(bytes.size()), &status);

    int32_t count = 0;
    // The returned array and the matches are owned by the detector.
    const UCharsetMatch** matches = ucsdet_detectAll(detector, &count, &status);
    for (int32_t i = 0; U_SUCCESS(status) && i < count; ++i) {
        CharsetMatch match;
        match.name = ucsdet_getName(matches[i], &status);
        match.language = ucsdet_getLanguage(matches[i], &status);
        match.confidence = ucsdet_getConfidence(matches[i], &status);
        result.push_back(match);
    }
    ucsdet_close(detector);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
    }
    return result;
}

}  // namespace demo
