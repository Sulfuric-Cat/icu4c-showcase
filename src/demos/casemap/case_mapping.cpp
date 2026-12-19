#include "demos/casemap/case_mapping.hpp"

#include <vector>

#include <unicode/casemap.h>
#include <unicode/edits.h>
#include <unicode/stringoptions.h>
#include <unicode/ucasemap.h>
#include <unicode/unistr.h>

#include "common/icu_text.hpp"

namespace demo {

CaseResult map_case(std::string_view text, CaseOperation operation, const std::string& locale,
                    const TitleOptions& title_options, bool turkic) {
    CaseResult result;
    const icu::UnicodeString source = showcase::from_utf8(text);

    uint32_t options = 0;
    if (operation == CaseOperation::Title) {
        if (title_options.no_lowercase) options |= U_TITLECASE_NO_LOWERCASE;
        if (title_options.no_break_adjustment) options |= U_TITLECASE_NO_BREAK_ADJUSTMENT;
        if (title_options.whole_string) options |= U_TITLECASE_WHOLE_STRING;
        if (title_options.sentences) options |= U_TITLECASE_SENTENCES;
    } else if (operation == CaseOperation::Fold && turkic) {
        options |= U_FOLD_CASE_EXCLUDE_SPECIAL_I;
    }

    // Case mapping can lengthen a string (ß -> SS, ŉ -> ʼN), so the result
    // buffer is sized generously and the call is retried on overflow.
    std::vector<char16_t> buffer(static_cast<size_t>(source.length()) * 3 + 16);
    icu::Edits edits;
    int32_t length = 0;
    for (int attempt = 0; attempt < 2; ++attempt) {
        UErrorCode status = U_ZERO_ERROR;
        edits.reset();
        const int32_t capacity = static_cast<int32_t>(buffer.size());
        switch (operation) {
            case CaseOperation::Upper:
                length = icu::CaseMap::toUpper(locale.c_str(), options, source.getBuffer(), source.length(),
                                               buffer.data(), capacity, &edits, status);
                break;
            case CaseOperation::Lower:
                length = icu::CaseMap::toLower(locale.c_str(), options, source.getBuffer(), source.length(),
                                               buffer.data(), capacity, &edits, status);
                break;
            case CaseOperation::Title:
                // nullptr iterator: CaseMap creates the word (or sentence)
                // break iterator that the options ask for.
                length = icu::CaseMap::toTitle(locale.c_str(), options, nullptr, source.getBuffer(), source.length(),
                                               buffer.data(), capacity, &edits, status);
                break;
            case CaseOperation::Fold:
                length = icu::CaseMap::fold(options, source.getBuffer(), source.length(), buffer.data(), capacity,
                                            &edits, status);
                break;
        }
        if (status == U_BUFFER_OVERFLOW_ERROR) {
            buffer.resize(static_cast<size_t>(length) + 1);
            continue;
        }
        if (U_FAILURE(status)) {
            result.error = showcase::error_name(status);
            return result;
        }
        break;
    }
    result.text = showcase::to_utf8(buffer.data(), length);

    // Edits records, span by span, what was copied unchanged and what was
    // replaced. The fine iterator reports every replacement separately.
    UErrorCode status = U_ZERO_ERROR;
    icu::Edits::Iterator it = edits.getFineIterator();
    while (it.next(status)) {
        if (!it.hasChange()) {
            continue;
        }
        CaseEdit edit;
        edit.changed = true;
        edit.source_index = it.sourceIndex();
        edit.source_length = it.oldLength();
        edit.result_index = it.destinationIndex();
        edit.result_length = it.newLength();
        edit.source_text = showcase::to_utf8(source.getBuffer() + edit.source_index, edit.source_length);
        edit.result_text = showcase::to_utf8(buffer.data() + edit.result_index, edit.result_length);
        result.edits.push_back(edit);
    }
    return result;
}

std::string to_upper_utf8(std::string_view text, const std::string& locale, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    UCaseMap* case_map = ucasemap_open(locale.c_str(), 0, &status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    std::string result(text.size() * 3 + 16, '\0');
    const int32_t length = ucasemap_utf8ToUpper(case_map, result.data(), static_cast<int32_t>(result.size()),
                                                text.data(), static_cast<int32_t>(text.size()), &status);
    ucasemap_close(case_map);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    result.resize(static_cast<size_t>(length));
    return result;
}

bool equals_ignoring_case(std::string_view a, std::string_view b) {
    return showcase::from_utf8(a).caseCompare(showcase::from_utf8(b), U_FOLD_CASE_DEFAULT) == 0;
}

}  // namespace demo
