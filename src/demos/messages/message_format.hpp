// Messages and lists.
//
// Headers:   <unicode/msgfmt.h>, <unicode/messageformat2.h>,
//            <unicode/listformatter.h>, <unicode/formattedvalue.h>,
//            <unicode/simpleformatter.h>
// Library:   ICU::i18n (SimpleFormatter: ICU::uc)
// Shows:     MessageFormat patterns with named arguments: {name},
//            {n, number}, {d, date, long}, plural (with =0 and offset),
//            select and selectordinal, nested;
//            MessageFormat 2.0 (.input / .local / .match, :number :string
//            functions) through message2::MessageFormatter;
//            ListFormatter (and / or / unit lists, three widths) with the
//            element spans of the result (FormattedList +
//            ConstrainedFieldPosition); SimpleFormatter ({0} {1} templates).
// Status:    MessageFormat 2.0 is a TECHNOLOGY PREVIEW in ICU 79: the API is
//            marked @internal and may change or disappear.
// Guide:     https://unicode-org.github.io/icu/userguide/format_parse/messages/
//            https://unicode-org.github.io/icu/userguide/format_parse/messages/mf2.html
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace demo {

struct MessageArgument {
    enum class Kind { Text, Number, Date };
    std::string name;
    Kind kind = Kind::Text;
    std::string text;       // Kind::Text
    double number = 0.0;    // Kind::Number, or UDate milliseconds for Kind::Date
};

struct MessageResult {
    std::string text;
    std::string error;      // parse or format error; text may still hold partial output
};

MessageResult format_message(const std::string& pattern, const std::string& locale,
                             const std::vector<MessageArgument>& arguments);

MessageResult format_message2(const std::string& pattern, const std::string& locale,
                              const std::vector<MessageArgument>& arguments);

struct ListSpan {
    bool is_element = false;    // false: the literal text between elements ("and", ",")
    int32_t start = 0, limit = 0;
    std::string text;
};

struct ListResult {
    std::string text;
    std::vector<ListSpan> spans;
    std::string error;
};

// type: 0 and, 1 or, 2 units.  width: 0 wide, 1 short, 2 narrow.
ListResult format_list(const std::vector<std::string>& items, const std::string& locale, int type, int width);

// "{0} of {1}" with positional arguments (no locale, no types).
std::string format_simple_template(const std::string& pattern, const std::string& first, const std::string& second,
                                   std::string& error);

}  // namespace demo
