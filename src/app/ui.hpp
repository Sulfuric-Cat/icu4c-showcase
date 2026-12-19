// Small ImGui helpers shared by the demo panels, so each panel is mostly
// "read inputs, call the plain demo function, show the result".
#pragma once

#include <initializer_list>
#include <string>
#include <utility>
#include <vector>

namespace ui {

// CollapsingHeader; returns true while open.
bool section(const char* title, bool default_open = true);

// Text inputs bound to std::string. Return true when edited.
bool input(const char* label, std::string& value);
bool input_multiline(const char* label, std::string& value, int lines = 3);

// Combo box over string literals. Returns true when the selection changed.
bool combo(const char* label, int& index, std::initializer_list<const char*> items);
bool combo(const char* label, int& index, const std::vector<std::string>& items);

// A row of small buttons that overwrite `target` with a sample text.
// Each sample is {button label, text}.
bool samples(std::string& target, std::initializer_list<std::pair<const char*, const char*>> samples);

// "label  value" with the value wrapped and selectable for copying.
void value(const char* label, const std::string& value);

// Read-only multi-line output box.
void output(const char* id, const std::string& text, int lines = 4);

// Table of strings with a header row. max_height = 0: grow with content.
void table(const char* id, std::initializer_list<const char*> headers,
           const std::vector<std::vector<std::string>>& rows, float max_height = 0.0f);

// Narrow text input for a locale id plus quick-pick buttons.
bool locale_input(const char* label, std::string& locale);

// "a\nb\n" -> {"a", "b"} (empty lines dropped); for list-style inputs.
std::vector<std::string> split_lines(const std::string& text);

void note(const char* text);                // dimmed, wrapped
void error(const std::string& message);     // red, wrapped; nothing if empty

}  // namespace ui
