#include "demos/breaks/breaks.hpp"

#include <memory>

#include <unicode/brkiter.h>
#include <unicode/filteredbrk.h>
#include <unicode/locid.h>
#include <unicode/parseerr.h>
#include <unicode/rbbi.h>
#include <unicode/ubrk.h>
#include <unicode/unistr.h>

#include "common/icu_text.hpp"

namespace demo {

// The rule status of a boundary says what kind of segment ended there. The
// values come in ranges; the enums give each range's start and limit.
static std::string status_label(BreakKind kind, int32_t status) {
    switch (kind) {
        case BreakKind::Word:
            if (status >= UBRK_WORD_IDEO && status < UBRK_WORD_IDEO_LIMIT) return "ideographic";
            if (status >= UBRK_WORD_KANA && status < UBRK_WORD_KANA_LIMIT) return "kana";
            if (status >= UBRK_WORD_LETTER && status < UBRK_WORD_LETTER_LIMIT) return "letter";
            if (status >= UBRK_WORD_NUMBER && status < UBRK_WORD_NUMBER_LIMIT) return "number";
            return "none (space, punctuation)";
        case BreakKind::Line:
            return status >= UBRK_LINE_HARD && status < UBRK_LINE_HARD_LIMIT ? "hard (mandatory)" : "soft (opportunity)";
        case BreakKind::Sentence:
            return status >= UBRK_SENTENCE_SEP && status < UBRK_SENTENCE_SEP_LIMIT ? "separator (newline)"
                                                                                  : "terminator";
        case BreakKind::Character:
            break;
    }
    return "";
}

// Walks an iterator that already has its text set.
static std::vector<Segment> collect(icu::BreakIterator& iterator, const icu::UnicodeString& text, BreakKind kind) {
    std::vector<Segment> result;
    int32_t start = iterator.first();
    for (int32_t limit = iterator.next(); limit != icu::BreakIterator::DONE; start = limit, limit = iterator.next()) {
        Segment segment;
        segment.start = start;
        segment.limit = limit;
        segment.text = showcase::to_utf8(text.tempSubStringBetween(start, limit));
        segment.rule_status = iterator.getRuleStatus();
        segment.status = status_label(kind, segment.rule_status);
        result.push_back(segment);
    }
    return result;
}

static std::unique_ptr<icu::BreakIterator> create(BreakKind kind, const icu::Locale& locale, UErrorCode& status) {
    switch (kind) {
        case BreakKind::Character:
            return std::unique_ptr<icu::BreakIterator>(icu::BreakIterator::createCharacterInstance(locale, status));
        case BreakKind::Word:
            return std::unique_ptr<icu::BreakIterator>(icu::BreakIterator::createWordInstance(locale, status));
        case BreakKind::Line:
            return std::unique_ptr<icu::BreakIterator>(icu::BreakIterator::createLineInstance(locale, status));
        case BreakKind::Sentence:
            return std::unique_ptr<icu::BreakIterator>(icu::BreakIterator::createSentenceInstance(locale, status));
    }
    status = U_ILLEGAL_ARGUMENT_ERROR;
    return nullptr;
}

std::vector<Segment> segments(std::string_view text, BreakKind kind, const std::string& locale, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const std::unique_ptr<icu::BreakIterator> iterator = create(kind, icu::Locale(locale.c_str()), status);
    if (U_FAILURE(status) || iterator == nullptr) {
        error = showcase::error_name(status);
        return {};
    }
    // setText keeps a reference: `source` must stay alive while iterating.
    const icu::UnicodeString source = showcase::from_utf8(text);
    iterator->setText(source);
    return collect(*iterator, source, kind);
}

std::vector<Segment> custom_rule_segments(std::string_view text, std::string_view rules, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    UParseError parse_error;
    icu::RuleBasedBreakIterator iterator(showcase::from_utf8(rules), parse_error, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status) + " at rule line " + std::to_string(parse_error.line) + ", column " +
                std::to_string(parse_error.offset);
        return {};
    }
    const icu::UnicodeString source = showcase::from_utf8(text);
    iterator.setText(source);
    // Custom rules define their own status values ({100} tags in the rules),
    // so no label is derived here; the raw value is reported.
    return collect(iterator, source, BreakKind::Character);
}

std::vector<Segment> sentences_with_suppressions(std::string_view text, const std::string& locale,
                                                 const std::vector<std::string>& abbreviations, std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    // Start from the locale's own suppression list (CLDR data, e.g. "Mr.",
    // "Dr." for English) and add the caller's abbreviations.
    const std::unique_ptr<icu::FilteredBreakIteratorBuilder> builder(
        icu::FilteredBreakIteratorBuilder::createInstance(icu::Locale(locale.c_str()), status));
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    for (const std::string& abbreviation : abbreviations) {
        builder->suppressBreakAfter(showcase::from_utf8(abbreviation), status);
    }
    icu::BreakIterator* base = icu::BreakIterator::createSentenceInstance(icu::Locale(locale.c_str()), status);
    // wrapIteratorWithFilter takes ownership of `base`.
    const std::unique_ptr<icu::BreakIterator> filtered(builder->wrapIteratorWithFilter(base, status));
    if (U_FAILURE(status) || filtered == nullptr) {
        error = showcase::error_name(status);
        return {};
    }
    const icu::UnicodeString source = showcase::from_utf8(text);
    filtered->setText(source);
    return collect(*filtered, source, BreakKind::Sentence);
}

}  // namespace demo
