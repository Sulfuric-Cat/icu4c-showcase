#include "app/ui.hpp"

#include <imgui.h>
#include <imgui_stdlib.h>

namespace ui {

bool section(const char* title, bool default_open) {
    return ImGui::CollapsingHeader(title, default_open ? ImGuiTreeNodeFlags_DefaultOpen : 0);
}

bool input(const char* label, std::string& value) {
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.72f);
    return ImGui::InputText(label, &value);
}

bool input_multiline(const char* label, std::string& value, int lines) {
    const ImVec2 size(ImGui::GetContentRegionAvail().x * 0.72f,
                      ImGui::GetTextLineHeight() * static_cast<float>(lines) + ImGui::GetStyle().FramePadding.y * 2.0f);
    return ImGui::InputTextMultiline(label, &value, size);
}

bool combo(const char* label, int& index, std::initializer_list<const char*> items) {
    const int count = static_cast<int>(items.size());
    if (index < 0 || index >= count) index = 0;
    bool changed = false;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.4f);
    if (ImGui::BeginCombo(label, items.begin()[index])) {
        for (int i = 0; i < count; ++i) {
            if (ImGui::Selectable(items.begin()[i], i == index)) {
                index = i;
                changed = true;
            }
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool combo(const char* label, int& index, const std::vector<std::string>& items) {
    const int count = static_cast<int>(items.size());
    if (count == 0) return false;
    if (index < 0 || index >= count) index = 0;
    bool changed = false;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x * 0.4f);
    if (ImGui::BeginCombo(label, items[static_cast<size_t>(index)].c_str())) {
        for (int i = 0; i < count; ++i) {
            ImGui::PushID(i);
            if (ImGui::Selectable(items[static_cast<size_t>(i)].c_str(), i == index)) {
                index = i;
                changed = true;
            }
            ImGui::PopID();
        }
        ImGui::EndCombo();
    }
    return changed;
}

bool samples(std::string& target, std::initializer_list<std::pair<const char*, const char*>> samples) {
    bool changed = false;
    ImGui::TextDisabled("samples:");
    for (const auto& sample : samples) {
        ImGui::SameLine();
        ImGui::PushID(sample.first);
        if (ImGui::SmallButton(sample.first)) {
            target = sample.second;
            changed = true;
        }
        ImGui::PopID();
    }
    return changed;
}

void value(const char* label, const std::string& value) {
    ImGui::TextDisabled("%s", label);
    ImGui::SameLine();
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(value.c_str(), value.c_str() + value.size());
    ImGui::PopTextWrapPos();
    if (ImGui::IsItemClicked(ImGuiMouseButton_Right)) {
        ImGui::SetClipboardText(value.c_str());
    }
}

void output(const char* id, const std::string& text, int lines) {
    const ImVec2 size(ImGui::GetContentRegionAvail().x * 0.72f,
                      ImGui::GetTextLineHeight() * static_cast<float>(lines) + ImGui::GetStyle().FramePadding.y * 2.0f);
    // InputTextMultiline in read-only mode gives selection and copy for free.
    std::string copy = text;
    ImGui::InputTextMultiline(id, &copy, size, ImGuiInputTextFlags_ReadOnly);
}

void table(const char* id, std::initializer_list<const char*> headers,
           const std::vector<std::vector<std::string>>& rows, float max_height) {
    const int columns = static_cast<int>(headers.size());
    ImGuiTableFlags flags = ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg | ImGuiTableFlags_SizingFixedFit |
                            ImGuiTableFlags_Resizable;
    ImVec2 size(0.0f, 0.0f);
    if (max_height > 0.0f) {
        flags |= ImGuiTableFlags_ScrollY;
        const float needed = ImGui::GetTextLineHeightWithSpacing() * (static_cast<float>(rows.size()) + 1.5f);
        size.y = needed < max_height ? needed : max_height;
    }
    if (!ImGui::BeginTable(id, columns, flags, size)) {
        return;
    }
    if (max_height > 0.0f) {
        ImGui::TableSetupScrollFreeze(0, 1);
    }
    for (const char* header : headers) {
        ImGui::TableSetupColumn(header);
    }
    ImGui::TableHeadersRow();
    for (const auto& row : rows) {
        ImGui::TableNextRow();
        for (int column = 0; column < columns && column < static_cast<int>(row.size()); ++column) {
            ImGui::TableSetColumnIndex(column);
            const std::string& cell = row[static_cast<size_t>(column)];
            ImGui::TextUnformatted(cell.c_str(), cell.c_str() + cell.size());
        }
    }
    ImGui::EndTable();
}

bool locale_input(const char* label, std::string& locale) {
    ImGui::PushID(label);
    ImGui::SetNextItemWidth(170.0f);
    bool changed = ImGui::InputText(label, &locale);
    for (const char* preset : {"en", "en-GB", "de", "fr", "tr", "ru", "ar", "hi", "th", "ja", "ko", "zh"}) {
        ImGui::SameLine(0.0f, 4.0f);
        if (ImGui::SmallButton(preset)) {
            locale = preset;
            changed = true;
        }
    }
    ImGui::PopID();
    return changed;
}

std::vector<std::string> split_lines(const std::string& text) {
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size()) {
        size_t end = text.find('\n', start);
        if (end == std::string::npos) end = text.size();
        if (end > start) lines.push_back(text.substr(start, end - start));
        start = end + 1;
    }
    return lines;
}

void note(const char* text) {
    ImGui::PushStyleColor(ImGuiCol_Text, ImGui::GetStyleColorVec4(ImGuiCol_TextDisabled));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(text);
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

void error(const std::string& message) {
    if (message.empty()) {
        return;
    }
    ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.0f, 0.45f, 0.4f, 1.0f));
    ImGui::PushTextWrapPos(0.0f);
    ImGui::TextUnformatted(message.c_str(), message.c_str() + message.size());
    ImGui::PopTextWrapPos();
    ImGui::PopStyleColor();
}

}  // namespace ui
