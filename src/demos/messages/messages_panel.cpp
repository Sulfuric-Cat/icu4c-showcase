// ImGui panel for the "Messages & lists" tab. Drawing only.
#include <string>
#include <vector>

#include <imgui.h>

#include "app/ui.hpp"
#include "demos/datetime/calendars.hpp"     // now_millis() for the {when, date} argument
#include "demos/messages/message_format.hpp"

namespace demo {

void draw_messages_panel() {
    static std::string locale = "en";
    static std::string name = "Ann", gender = "female";
    static double count = 3;
    ui::locale_input("locale##msg", locale);
    ui::input("name (text)", name);
    ImGui::SetNextItemWidth(160.0f);
    ImGui::InputDouble("count (number)", &count, 1.0, 10.0, "%.0f");
    ui::input("gender (text: female / male / other)", gender);

    std::vector<MessageArgument> arguments(4);
    arguments[0].name = "name";
    arguments[0].text = name;
    arguments[1].name = "count";
    arguments[1].kind = MessageArgument::Kind::Number;
    arguments[1].number = count;
    arguments[2].name = "gender";
    arguments[2].text = gender;
    arguments[3].name = "when";
    arguments[3].kind = MessageArgument::Kind::Date;
    arguments[3].number = now_millis();

    if (ui::section("MessageFormat")) {
        static std::string pattern =
            "{gender, select, female {{name} added {count, plural, =0 {nothing} one {# photo} other {# photos}} to her album} "
            "male {{name} added {count, plural, =0 {nothing} one {# photo} other {# photos}} to his album} "
            "other {{name} added {count, plural, =0 {nothing} one {# photo} other {# photos}} to their album}} on {when, date, long}.";
        ui::input_multiline("pattern##mf1", pattern, 4);
        ui::samples(pattern,
                    {{"plural", "{name} has {count, plural, =0 {no messages} one {# message} other {# messages}}."},
                     {"plural offset", "{count, plural, offset:1 =0 {Nobody} =1 {{name}} one {{name} and # other} other {{name} and # others}} liked this."},
                     {"ordinal", "You finished {count, selectordinal, one {#st} two {#nd} few {#rd} other {#th}}."},
                     {"number styles", "{count, number, percent} / {count, number, currency} / {count, spellout}"},
                     {"date + time", "On {when, date, full} at {when, time, short}"},
                     {"Korean", "{name}님이 사진 {count, plural, other {#장}}을 추가했습니다."}});
        const MessageResult result = format_message(pattern, locale, arguments);
        ui::value("result", result.text);
        ui::error(result.error);
        ui::note("Arguments: {name} and {gender} are text, {count} a number, {when} the current date. "
                 "'#' inside plural is the number, formatted for the locale.");
    }

    if (ui::section("MessageFormat 2.0 (technology preview)")) {
        static std::string pattern = ".input {$count :number}\n.match $count\n0   {{{$name} added nothing.}}\none {{{$name} added {$count} photo.}}\n*   {{{$name} added {$count} photos.}}";
        ui::input_multiline("pattern##mf2", pattern, 6);
        ui::samples(pattern,
                    {{"simple", "Hello, {$name}!"},
                     {"match", ".input {$count :number}\n.match $count\n0   {{{$name} added nothing.}}\none {{{$name} added {$count} photo.}}\n*   {{{$name} added {$count} photos.}}"},
                     {"local + options", ".local $shown = {$count :number minimumFractionDigits=2}\n{{Total: {$shown}}}"},
                     {"markup", "Click {#link}here{/link}, {$name}."},
                     {"unresolved variable", "Hello, {$nobody}!"}});
        const MessageResult result = format_message2(pattern, locale, arguments);
        ui::value("result", result.text);
        ui::error(result.error);
        ui::note("MessageFormat 2.0 is a technology preview in ICU 79 (API marked @internal). In best-effort mode "
                 "an unresolved variable still yields text with a {fallback} plus an error code.");
    }

    if (ui::section("ListFormatter")) {
        static std::string items = "apples\npears\nplums";
        static int type = 0, width = 0;
        ui::input_multiline("items (one per line)", items, 3);
        ui::combo("type", type, {"and", "or", "units"});
        ui::combo("width", width, {"wide", "short", "narrow"});
        const ListResult list = format_list(ui::split_lines(items), locale, type, width);
        ui::error(list.error);
        ui::value("formatted", list.text);
        std::vector<std::vector<std::string>> rows;
        for (const ListSpan& span : list.spans) {
            rows.push_back({span.is_element ? "element" : "literal", std::to_string(span.start),
                            std::to_string(span.limit), "\"" + span.text + "\""});
        }
        ui::table("spans", {"field", "start", "limit", "text"}, rows, 200.0f);
    }

    if (ui::section("SimpleFormatter", false)) {
        static std::string pattern = "{0} of {1}";
        static std::string first = "Page 3", second = "12";
        ui::input("template", pattern);
        ui::input("{0}", first);
        ui::input("{1}", second);
        std::string error;
        ui::value("result", format_simple_template(pattern, first, second, error));
        ui::error(error);
    }
}

}  // namespace demo
