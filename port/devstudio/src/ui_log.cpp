// Live Log: the filters and the lines. The lines are drawn from the kept list, only those in view.
#include "ui_views.h"

#include <algorithm>
#include <ctime>

using namespace studio;

namespace ui {

ImU32 LevelColor(Level level)
{
    switch (level) {
    case Level::Info: return IM_COL32(150, 215, 185, 255);
    case Level::Warn: return kAmber;
    case Level::Error: return IM_COL32(255, 140, 110, 255);
    case Level::Fatal: return kRed;
    default: return kDim;
    }
}

void Views::Lines(LogView *view, ImVec2 size)
{
    const std::vector<unsigned> &lines = app.log.GetVisible(view->filter);
    const auto &all = app.log.GetLines();
    const unsigned long long first = app.log.GetForgotten();
    ImGui::BeginChild("lines", size, 0, ImGuiWindowFlags_HorizontalScrollbar | ImGuiWindowFlags_NoNav);
    ImGui::PushFont(gMono, 13);
    const float pad = Px(12), height = ImGui::GetTextLineHeight() + Px(3);
    if (lines.empty()) {
        view->widest = 0;
        ImGui::SetCursorPos(ImVec2(pad, Px(8)));
        Text(kFaint, all.empty() ? "The game's log is here while it runs." : "No line passes the filter.");
    }
    if (view->follow)
        ImGui::SetScrollY(lines.size() * height + Px(12));
    ImGui::SetCursorPos(ImVec2(0, 0));
    ImGui::Dummy(ImVec2(view->widest + 2 * pad, lines.size() * height + Px(12)));
    const bool hovered = ImGui::IsWindowHovered();
    const ImVec2 origin = ImGui::GetItemRectMin();
    const float top = origin.y + Px(6);

    // the mouse: a line, a range by dragging or Shift; the wheel up lets go of the end
    const ImGuiIO &io = ImGui::GetIO();
    if (hovered && io.MouseWheel > 0)
        view->follow = false;
    if (hovered && io.MouseWheel < 0 && ImGui::GetScrollY() >= ImGui::GetScrollMaxY() - height)
        view->follow = true;
    const auto under = [&]() {
        const float row = (io.MousePos.y - top) / height;
        return first + lines[(size_t)std::min(std::max(row, 0.0f), (float)(lines.size() - 1))];
    };
    const ImVec2 at = ImGui::GetWindowPos();
    const bool overText = io.MousePos.x < at.x + ImGui::GetWindowWidth() - ImGui::GetStyle().ScrollbarSize &&
                          io.MousePos.y < at.y + ImGui::GetWindowHeight() - (ImGui::GetScrollMaxX() > 0 ? ImGui::GetStyle().ScrollbarSize : 0);
    if (!lines.empty() && hovered && overText && ImGui::IsMouseClicked(0)) {
        view->to = under();
        if (!io.KeyShift || !view->selected)
            view->from = view->to;
        view->selected = view->dragging = true;
        view->follow = false;
    }
    if (view->dragging && !lines.empty()) {
        view->to = under();
        if (io.MousePos.y < at.y)
            ImGui::SetScrollY(ImGui::GetScrollY() - height);
        else if (io.MousePos.y > at.y + ImGui::GetWindowHeight())
            ImGui::SetScrollY(ImGui::GetScrollY() + height);
    }
    if (!ImGui::IsMouseDown(0))
        view->dragging = false;
    if (ImGui::IsWindowFocused() && io.KeyCtrl && !lines.empty()) {
        if (ImGui::IsKeyPressed(ImGuiKey_A, false)) {
            view->selected = true;
            view->from = first + lines.front();
            view->to = first + lines.back();
            view->follow = false;
        }
        if (ImGui::IsKeyPressed(ImGuiKey_C, false) && view->selected)
            CopyLines(view, true);
    }

    ImDrawList *const draw = ImGui::GetWindowDrawList();
    const float shownTop = at.y, shownEnd = at.y + ImGui::GetWindowHeight();
    const unsigned long long low = std::min(view->from, view->to), high = std::max(view->from, view->to);
    float widest = view->widest;
    for (size_t i = (size_t)std::max(0.0f, (shownTop - top) / height); i < lines.size(); i++) {
        const float y = top + i * height;
        if (y > shownEnd)
            break;
        const LogLine &line = all[lines[i]];
        if (view->selected && first + lines[i] >= low && first + lines[i] <= high)
            draw->AddRectFilled(ImVec2(at.x, y - Px(1)), ImVec2(at.x + ImGui::GetWindowWidth(), y + height - Px(1)),
                                IM_COL32(24, 160, 116, 70));
        else if (line.level == Level::Error || line.level == Level::Fatal)
            draw->AddRectFilled(ImVec2(at.x, y - Px(1)), ImVec2(at.x + ImGui::GetWindowWidth(), y + height - Px(1)),
                                IM_COL32(248, 113, 113, 22));
        draw->AddText(ImVec2(origin.x + pad, y), LevelColor(line.level), line.text.c_str(), line.text.c_str() + line.text.size());
        widest = std::max(widest, ImGui::CalcTextSize(line.text.c_str()).x);
    }
    view->widest = widest;
    ImGui::PopFont();

    if (ImGui::BeginPopupContextWindow("menu")) {
        if (ImGui::MenuItem("Copy the selection", "Ctrl+C", false, view->selected))
            CopyLines(view, true);
        if (ImGui::MenuItem("Copy all that's shown", NULL, false, !lines.empty()))
            CopyLines(view, false);
        ImGui::EndPopup();
    }
    ImGui::EndChild();
}

void Views::CopyLines(LogView *view, bool selection)
{
    const std::vector<unsigned> &lines = app.log.GetVisible(view->filter);
    const unsigned long long first = app.log.GetForgotten();
    const unsigned long long low = std::min(view->from, view->to), high = std::max(view->from, view->to);
    std::vector<unsigned> chosen;
    for (const unsigned line : lines)
        if (!selection || (first + line >= low && first + line <= high))
            chosen.push_back(line);
    ImGui::SetClipboardText(app.log.GetText(chosen).c_str());
    app.Say("Copied " + std::to_string(chosen.size()) + (chosen.size() == 1 ? " line" : " lines"));
}

void Views::LogPage()
{
    Title("Live Log", "What the game says on stdout, as it says it. It stays here if the game crashes");
    LogFilter &filter = page.filter;

    static const struct { Level level; const char *name; } levels[] = {
        {Level::Info, "INFO"}, {Level::Warn, "WARN"}, {Level::Error, "ERROR"}, {Level::Fatal, "FATAL"}, {Level::Other, "Other"}};
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Px(6), Px(8)));
    for (const auto &level : levels) {
        char label[48];
        snprintf(label, sizeof(label), "%s %u###%s", level.name, app.log.GetCount(level.level), level.name);
        Chip(label, &filter.levels[(int)level.level], LevelColor(level.level));
        Spot(level.name);
        ImGui::SameLine();
    }
    ImGui::Dummy(ImVec2(Px(6), 0));
    // the tags worth a button; the rest are in the list
    static const char *const shown[] = {"VirtualFS", "Inspect", "Mods", "CLEO", "Streaming"};
    const auto has = [&filter](const std::string &tag) {
        return std::find(filter.tags.begin(), filter.tags.end(), tag) != filter.tags.end();
    };
    const auto turn = [&filter, &has](const std::string &tag) {
        if (has(tag))
            filter.tags.erase(std::find(filter.tags.begin(), filter.tags.end(), tag));
        else
            filter.tags.push_back(tag);
    };
    for (const char *const tag : shown) {
        ImGui::SameLine();
        bool on = has(tag);
        const std::string label = std::string("[") + tag + "]";
        if (Chip(label.c_str(), &on, kMint))
            turn(tag);
    }
    ImGui::SameLine();
    unsigned others = 0;
    for (const std::string &tag : filter.tags)
        others += std::find(std::begin(shown), std::end(shown), tag) == std::end(shown);
    bool more = others != 0;
    const std::string moreLabel = others ? "More tags (" + std::to_string(others) + ")###more" : "More tags###more";
    if (Chip(moreLabel.c_str(), &more, kMint))
        ImGui::OpenPopup("tags");
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(10), Px(8)));
    ImGui::SetNextWindowSizeConstraints(ImVec2(Px(160), 0), ImVec2(Px(400), Px(360)));
    if (ImGui::BeginPopup("tags")) {
        std::vector<std::string> names = app.log.GetTags();
        std::sort(names.begin(), names.end());
        if (names.empty())
            Text(kFaint, "None yet");
        for (const std::string &name : names) {
            const bool on = has(name);
            if (ImGui::MenuItem(name.c_str(), NULL, on))
                turn(name);
        }
        if (!filter.tags.empty() && ImGui::MenuItem("Show all tags"))
            filter.tags.clear();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();

    const float right = ImGui::GetContentRegionAvail().x;
    ImGui::SetNextItemWidth(std::max(Px(160), right - Px(500)));
    if (page.focusSearch)
        ImGui::SetKeyboardFocusHere();
    page.focusSearch = false;
    InputString("##search", "Search (Ctrl+F)", &filter.search);
    ImGui::SameLine(0, Px(14));
    const float line = ImGui::GetCursorPosY();
    ImGui::SetCursorPosY(line + Px(6));
    Toggle("Auto-scroll", &page.follow);
    ImGui::SameLine();
    ImGui::SetCursorPosY(line - Px(1));
    Text(kDim, "Auto-scroll");
    ImGui::SameLine(0, Px(14));
    ImGui::SetCursorPosY(line);
    const std::vector<unsigned> &lines = app.log.GetVisible(filter);
    if (Button(page.selected ? "Copy lines###copy" : "Copy all###copy", kCopy, Kind::Plain, ImVec2(Px(116), 0), !lines.empty()))
        CopyLines(&page, page.selected);
    ImGui::SetItemTooltip("%s", page.selected ? "The selected lines" : "All the lines that are shown");
    ImGui::SameLine();
    if (Button("Save...", kSave, Kind::Plain, ImVec2(Px(96), 0), !lines.empty())) {
        char name[64];
        const time_t now = time(NULL);
        strftime(name, sizeof(name), "carlnx_%Y-%m-%d_%H%M%S.log", localtime(&now));
        SaveText(app.log.GetText(lines), name);
    }
    ImGui::SetItemTooltip("The lines that are shown, to a file");
    ImGui::SameLine();
    if (Button("Clear", kTrash, Kind::Plain, ImVec2(Px(88), 0), !app.log.GetLines().empty())) {
        app.log.Clear();
        page.selected = console.selected = false;
    }
    ImGui::PopStyleVar();

    const float bar = Px(50), foot = Px(20);
    const ImVec2 rest(ImGui::GetContentRegionAvail().x, ImGui::GetContentRegionAvail().y - bar - foot);
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kField);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
    ImGui::BeginChild("box", rest, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    Lines(&page, ImVec2(rest.x - Px(2), rest.y - Px(2)));
    ImGui::EndChild();
    ImGui::PushFont(gBody, 13);
    TextF(kFaint, "%u of %u lines", (unsigned)app.log.GetVisible(filter).size(), (unsigned)app.log.GetLines().size());
    if (app.log.GetForgotten()) {
        ImGui::SameLine();
        TextF(kAmber, "(%llu older ones are only in carlnx.log)", app.log.GetForgotten());
    }
    ImGui::PopFont();
    LaunchBar();
}

}  // namespace ui
