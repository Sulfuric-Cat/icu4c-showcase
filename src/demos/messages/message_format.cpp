#include "demos/messages/message_format.hpp"

#include <map>
#include <memory>

#include <unicode/fmtable.h>
#include <unicode/formattedvalue.h>
#include <unicode/listformatter.h>
#include <unicode/locid.h>
#include <unicode/messageformat2.h>
#include <unicode/msgfmt.h>
#include <unicode/parseerr.h>
#include <unicode/simpleformatter.h>
#include <unicode/unistr.h>

#include "common/icu_text.hpp"

namespace demo {

static icu::Locale locale_of(const std::string& tag) {
    UErrorCode status = U_ZERO_ERROR;
    return icu::Locale::forLanguageTag(tag, status);
}

MessageResult format_message(const std::string& pattern, const std::string& locale,
                             const std::vector<MessageArgument>& arguments) {
    MessageResult result;
    UErrorCode status = U_ZERO_ERROR;
    UParseError parse_error;
    const icu::MessageFormat format(showcase::from_utf8(pattern), locale_of(locale), parse_error, status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status) + " at offset " + std::to_string(parse_error.offset);
        return result;
    }

    // Named arguments are passed as two parallel arrays. Formattable is
    // ICU's variant type; kIsDate marks a double as a UDate.
    std::vector<icu::UnicodeString> names;
    std::vector<icu::Formattable> values;
    for (const MessageArgument& argument : arguments) {
        names.push_back(showcase::from_utf8(argument.name));
        switch (argument.kind) {
            case MessageArgument::Kind::Text:
                values.emplace_back(showcase::from_utf8(argument.text));
                break;
            case MessageArgument::Kind::Number:
                values.emplace_back(argument.number);
                break;
            case MessageArgument::Kind::Date:
                values.emplace_back(argument.number, icu::Formattable::kIsDate);
                break;
        }
    }
    icu::UnicodeString text;
    format.format(names.data(), values.data(), static_cast<int32_t>(names.size()), text, status);
    result.text = showcase::to_utf8(text);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
    }
    return result;
}

MessageResult format_message2(const std::string& pattern, const std::string& locale,
                              const std::vector<MessageArgument>& arguments) {
    MessageResult result;
#if UCONFIG_NO_MF2
    (void)pattern; (void)locale; (void)arguments;
    result.error = "this ICU build has MessageFormat 2.0 disabled (UCONFIG_NO_MF2)";
#else
    using icu::message2::MessageFormatter;
    UErrorCode status = U_ZERO_ERROR;
    UParseError parse_error;

    MessageFormatter::Builder builder(status);
    builder.setPattern(showcase::from_utf8(pattern), parse_error, status).setLocale(locale_of(locale));
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status) + " at line " + std::to_string(parse_error.line) + ", offset " +
                       std::to_string(parse_error.offset);
        return result;
    }
    MessageFormatter formatter = builder.build(status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }

    // MF2 has its own Formattable type (message2::Formattable).
    std::map<icu::UnicodeString, icu::message2::Formattable> values;
    for (const MessageArgument& argument : arguments) {
        const icu::UnicodeString name = showcase::from_utf8(argument.name);
        if (argument.kind == MessageArgument::Kind::Text) {
            values[name] = icu::message2::Formattable(showcase::from_utf8(argument.text));
        } else {
            values[name] = icu::message2::Formattable(argument.number);
        }
    }
    const icu::message2::MessageArguments message_arguments(values, status);

    // In the default "best effort" mode a formatting problem (for example an
    // unresolved variable) still returns text with a {fallback} in it AND
    // sets an error code, so both are reported.
    const icu::UnicodeString text = formatter.formatToString(message_arguments, status);
    result.text = showcase::to_utf8(text);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
    }
#endif
    return result;
}

ListResult format_list(const std::vector<std::string>& items, const std::string& locale, int type, int width) {
    ListResult result;
    UErrorCode status = U_ZERO_ERROR;
    const UListFormatterType list_type =
        type == 0 ? ULISTFMT_TYPE_AND : type == 1 ? ULISTFMT_TYPE_OR : ULISTFMT_TYPE_UNITS;
    const UListFormatterWidth list_width =
        width == 0 ? ULISTFMT_WIDTH_WIDE : width == 1 ? ULISTFMT_WIDTH_SHORT : ULISTFMT_WIDTH_NARROW;
    const std::unique_ptr<icu::ListFormatter> formatter(
        icu::ListFormatter::createInstance(locale_of(locale), list_type, list_width, status));
    if (U_FAILURE(status) || formatter == nullptr) {
        result.error = showcase::error_name(status);
        return result;
    }
    std::vector<icu::UnicodeString> strings;
    for (const std::string& item : items) {
        strings.push_back(showcase::from_utf8(item));
    }
    // formatStringsToValue returns the text together with field positions.
    const icu::FormattedList formatted =
        formatter->formatStringsToValue(strings.data(), static_cast<int32_t>(strings.size()), status);
    const icu::UnicodeString text = formatted.toString(status);
    if (U_FAILURE(status)) {
        result.error = showcase::error_name(status);
        return result;
    }
    result.text = showcase::to_utf8(text);

    icu::ConstrainedFieldPosition position;
    position.constrainCategory(UFIELD_CATEGORY_LIST);
    while (formatted.nextPosition(position, status) && U_SUCCESS(status)) {
        ListSpan span;
        span.is_element = position.getField() == ULISTFMT_ELEMENT_FIELD;
        span.start = position.getStart();
        span.limit = position.getLimit();
        span.text = showcase::to_utf8(text.tempSubStringBetween(span.start, span.limit));
        result.spans.push_back(span);
    }
    return result;
}

std::string format_simple_template(const std::string& pattern, const std::string& first, const std::string& second,
                                   std::string& error) {
    error.clear();
    UErrorCode status = U_ZERO_ERROR;
    const icu::SimpleFormatter formatter(showcase::from_utf8(pattern), status);
    icu::UnicodeString text;
    formatter.format(showcase::from_utf8(first), showcase::from_utf8(second), text, status);
    if (U_FAILURE(status)) {
        error = showcase::error_name(status);
        return {};
    }
    return showcase::to_utf8(text);
}

}  // namespace demo
