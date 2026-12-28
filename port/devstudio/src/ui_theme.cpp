#include "ui_theme.h"
#include "studio_process.h"

#include "imgui_internal.h"

#include <cstdarg>
#include <cstdio>

namespace ui {

ImFont *gBody, *gBold, *gMono;
std::map<std::string, ImVec2> *gSpots;

namespace {

float gScale = 1;
bool gIcons;

ImFont *AddFont(std::initializer_list<const char *> files, float size)
{
    for (const char *const file : files) {
        const std::string path = studio::GetSystemFont(file);
        if (!path.empty())
            if (ImFont *const font = ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), size))
                return font;
    }
    return ImGui::GetIO().Fonts->AddFontDefault();
}

bool Merge(const char *file, float size, float down)
{
    const std::string path = studio::GetSystemFont(file);
    if (path.empty())
        return false;
    ImFontConfig config;
    config.MergeMode = true;
    config.GlyphOffset.y = down;
    return ImGui::GetIO().Fonts->AddFontFromFileTTF(path.c_str(), size, &config) != NULL;
}

ImU32 Fade(ImU32 color, float by)
{
    ImVec4 c = ImGui::ColorConvertU32ToFloat4(color);
    c.w *= by;
    return ImGui::ColorConvertFloat4ToU32(c);
}

ImVec2 operator+(ImVec2 a, ImVec2 b) { return ImVec2(a.x + b.x, a.y + b.y); }

}  // namespace

float Px(float size) { return size * gScale; }

void Spot(const char *label)
{
    if (gSpots) {
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        (*gSpots)[label] = ImVec2((a.x + b.x) / 2, (a.y + b.y) / 2);
    }
}

void SetStyle(float scale)
{
    gScale = scale;
    ImGuiStyle &style = ImGui::GetStyle();
    style = ImGuiStyle();
    ImGui::StyleColorsDark();
    style.WindowPadding = ImVec2(0, 0);
    style.WindowRounding = 0;
    style.WindowBorderSize = 0;
    style.ChildRounding = 7;
    style.FrameRounding = 6;
    style.PopupRounding = 7;
    style.GrabRounding = 5;
    style.ScrollbarRounding = 6;
    style.ScrollbarSize = 11;
    style.FramePadding = ImVec2(11, 7);
    style.ItemSpacing = ImVec2(9, 7);
    style.PopupBorderSize = style.ChildBorderSize = style.FrameBorderSize = 1;
    style.ScaleAllSizes(scale);
    style.FontSizeBase = 15;
    style.FontScaleDpi = scale;

    const auto color = [&style](ImGuiCol which, ImU32 to) { style.Colors[which] = ImGui::ColorConvertU32ToFloat4(to); };
    color(ImGuiCol_WindowBg, kBack);
    color(ImGuiCol_PopupBg, kCard);
    color(ImGuiCol_ChildBg, IM_COL32(0, 0, 0, 0));
    color(ImGuiCol_Border, kLine);
    color(ImGuiCol_Text, kText);
    color(ImGuiCol_TextDisabled, kFaint);
    color(ImGuiCol_FrameBg, kField);
    color(ImGuiCol_FrameBgHovered, IM_COL32(18, 23, 26, 255));
    color(ImGuiCol_FrameBgActive, IM_COL32(18, 23, 26, 255));
    color(ImGuiCol_SliderGrab, kGreen);
    color(ImGuiCol_SliderGrabActive, kGreenHot);
    color(ImGuiCol_CheckMark, kMint);
    color(ImGuiCol_Header, IM_COL32(24, 160, 116, 60));
    color(ImGuiCol_HeaderHovered, IM_COL32(24, 160, 116, 45));
    color(ImGuiCol_HeaderActive, IM_COL32(24, 160, 116, 80));
    color(ImGuiCol_ScrollbarBg, IM_COL32(0, 0, 0, 0));
    color(ImGuiCol_ScrollbarGrab, IM_COL32(52, 62, 68, 255));
    color(ImGuiCol_ScrollbarGrabHovered, IM_COL32(72, 84, 91, 255));
    color(ImGuiCol_ScrollbarGrabActive, kGreen);
    color(ImGuiCol_TextSelectedBg, IM_COL32(24, 160, 116, 110));
    color(ImGuiCol_NavCursor, kMint);
    color(ImGuiCol_ModalWindowDimBg, IM_COL32(0, 0, 0, 150));
    color(ImGuiCol_Button, IM_COL32(27, 33, 37, 255));
    color(ImGuiCol_ButtonHovered, IM_COL32(37, 45, 50, 255));
    color(ImGuiCol_ButtonActive, IM_COL32(45, 55, 61, 255));
}

void AddFonts(bool eastAsian)
{
    const auto merge = [eastAsian](float size) {
        gIcons = Merge("segmdl2.ttf", size, 2);
        // large files, so only for who needs them
        if (eastAsian)
            Merge("msyh.ttc", size, 0) || Merge("simsun.ttc", size, 0);
    };
    gBody = AddFont({"segoeui.ttf", "tahoma.ttf"}, 15);
    merge(15);
    gBold = AddFont({"seguisb.ttf", "segoeuib.ttf", "tahomabd.ttf"}, 15);
    merge(15);
    gMono = AddFont({"CascadiaMono.ttf", "consola.ttf", "cour.ttf"}, 13);
    if (eastAsian)
        Merge("msyh.ttc", 13, 0);
}

const char *IconText(Icon icon)
{
    // Segoe MDL2 Assets, in Windows 10 and 11
    static const char *const texts[kIcons] = {
        "", "\xEE\x9D\xA8", "\xEE\x9C\x9A", "\xEE\x9E\xB8", "\xEE\x9D\x96", "\xEE\x9F\xB1", "\xEE\xA3\xBD", "\xEE\x9C\xAC",
        "\xEE\xA0\xB8", "\xEE\x9C\x93", "\xEE\x9C\xBE", "\xEE\x9E\xBA", "\xEE\x9E\x83", "\xEE\xA3\x88", "\xEE\x9D\x8E",
        "\xEE\x9C\xA1", "\xEE\xA5\x86", "\xEE\x9D\x8D", "\xEE\xA2\x9B", "\xEE\x9F\xBC", "\xEE\x9C\xAA"};
    return gIcons ? texts[icon] : "";
}

void Text(ImU32 color, const char *text)
{
    ImGui::PushStyleColor(ImGuiCol_Text, color);
    ImGui::TextUnformatted(text);
    ImGui::PopStyleColor();
}

void TextF(ImU32 color, const char *format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    Text(color, text);
}

void Wrapped(ImU32 color, const std::string &text)
{
    ImGui::PushTextWrapPos(0);
    Text(color, text.c_str());
    ImGui::PopTextWrapPos();
}

void Heading(const char *text, float size)
{
    ImGui::PushFont(gBold, size);
    ImGui::TextUnformatted(text);
    ImGui::PopFont();
}

void Fitted(ImU32 color, const std::string &text, float width)
{
    if (ImGui::CalcTextSize(text.c_str()).x <= width) {
        Text(color, text.c_str());
        return;
    }
    // whole UTF-8 characters
    size_t least = 0, most = text.size();
    const auto cut = [&text](size_t at) {
        while (at > 0 && ((unsigned char)text[at] & 0xC0) == 0x80)
            at--;
        return text.substr(0, at) + "...";
    };
    while (least < most) {
        const size_t middle = (least + most + 1) / 2;
        if (ImGui::CalcTextSize(cut(middle).c_str()).x <= width)
            least = middle;
        else
            most = middle - 1;
    }
    Text(color, cut(least).c_str());
    if (ImGui::IsItemHovered())
        ImGui::SetTooltip("%s", text.c_str());
}

bool Button(const char *label, Icon icon, Kind kind, ImVec2 size, bool enabled)
{
    const char *const end = ImGui::FindRenderedTextEnd(label);
    const char *const mark = IconText(icon);
    const ImVec2 text = ImGui::CalcTextSize(label, end), glyph = ImGui::CalcTextSize(mark);
    const float gap = *mark && end != label ? Px(8) : 0, content = glyph.x + gap + text.x;
    if (size.x <= 0)
        size.x = content + Px(26);
    if (size.y <= 0)
        size.y = Px(34);
    ImGui::BeginDisabled(!enabled);
    const bool pressed = ImGui::InvisibleButton(label, size, ImGuiButtonFlags_EnableNav);
    ImGui::EndDisabled();
    Spot(label);
    const bool hot = enabled && ImGui::IsItemHovered(), down = hot && ImGui::IsItemActive();
    ImU32 back = down ? IM_COL32(45, 55, 61, 255) : hot ? IM_COL32(37, 45, 50, 255) : IM_COL32(27, 33, 37, 255);
    ImU32 line = kLine, fore = kText;
    if (kind == Kind::Primary) {
        back = down ? IM_COL32(20, 138, 100, 255) : hot ? kGreenHot : kGreen;
        line = kGreenHot;
        fore = IM_COL32(255, 255, 255, 255);
    } else if (kind == Kind::Danger) {
        back = down ? IM_COL32(96, 36, 40, 255) : hot ? IM_COL32(82, 32, 36, 255) : kRedBack;
        line = IM_COL32(140, 58, 62, 255);
        fore = IM_COL32(255, 205, 205, 255);
    } else if (kind == Kind::Quiet) {
        back = hot ? IM_COL32(30, 37, 41, 255) : 0;
        line = 0;
        fore = hot ? kText : kDim;
    }
    const float fade = enabled ? 1.0f : 0.4f;
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
    draw->AddRectFilled(from, to, Fade(back, fade), Px(6));
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
        line = kMint;
    draw->AddRect(from, to, Fade(line, fade), Px(6));
    const ImVec2 at(from.x + (size.x - content) / 2, from.y + (size.y - text.y) / 2);
    draw->AddText(at, Fade(fore, fade), mark);
    draw->AddText(ImVec2(at.x + glyph.x + gap, at.y), Fade(fore, fade), label, end);
    return pressed;
}

static void DrawSwitch(ImVec2 at, bool on, bool hot, float fade)
{
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    const ImVec2 size(Px(38), Px(21));
    const float r = size.y / 2;
    draw->AddRectFilled(at, at + size, Fade(on ? (hot ? kGreenHot : kGreen) : hot ? IM_COL32(66, 76, 82, 255) : IM_COL32(52, 61, 66, 255), fade), r);
    draw->AddCircleFilled(ImVec2(on ? at.x + size.x - r : at.x + r, at.y + r), r - Px(3), Fade(IM_COL32(245, 248, 249, 255), fade));
}

bool Toggle(const char *id, bool *on, bool enabled)
{
    ImGui::BeginDisabled(!enabled);
    const bool pressed = ImGui::InvisibleButton(id, ImVec2(Px(38), Px(21)), ImGuiButtonFlags_EnableNav);
    ImGui::EndDisabled();
    Spot(id);
    if (pressed)
        *on = !*on;
    DrawSwitch(ImGui::GetItemRectMin(), *on, enabled && ImGui::IsItemHovered(), enabled ? 1.0f : 0.4f);
    if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
        ImGui::GetWindowDrawList()->AddRect(ImGui::GetItemRectMin(), ImGui::GetItemRectMax(), kMint, Px(11));
    return pressed;
}

bool ToggleCard(const char *title, const char *line, bool *on, ImVec2 size)
{
    const bool pressed = ImGui::InvisibleButton(title, size, ImGuiButtonFlags_EnableNav);
    Spot(title);
    if (pressed)
        *on = !*on;
    const bool hot = ImGui::IsItemHovered();
    const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(from, to, hot ? IM_COL32(27, 33, 38, 255) : kCard, Px(7));
    draw->AddRect(from, to, ImGui::IsItemFocused() && ImGui::GetIO().NavVisible ? kMint : kLine, Px(7));
    const float middle = (from.y + to.y) / 2;
    draw->PushClipRect(from, ImVec2(to.x - Px(58), to.y), true);
    draw->AddText(gBold, Px(15), ImVec2(from.x + Px(12), middle - Px(20)), kText, title);
    draw->AddText(gBody, Px(13), ImVec2(from.x + Px(12), middle + Px(1)), kDim, line);
    draw->PopClipRect();
    DrawSwitch(ImVec2(to.x - Px(50), middle - Px(10.5f)), *on, hot, 1);
    return pressed;
}

bool Chip(const char *label, bool *on, ImU32 color)
{
    const char *const end = ImGui::FindRenderedTextEnd(label);
    ImGui::PushFont(gBody, 13);
    const ImVec2 text = ImGui::CalcTextSize(label, end), size(text.x + Px(20), Px(26));
    const bool pressed = ImGui::InvisibleButton(label, size, ImGuiButtonFlags_EnableNav);
    Spot(label);
    if (pressed)
        *on = !*on;
    const bool hot = ImGui::IsItemHovered();
    const ImVec2 from = ImGui::GetItemRectMin(), to = ImGui::GetItemRectMax();
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(from, to, *on ? Fade(color, hot ? 0.30f : 0.20f) : hot ? IM_COL32(30, 37, 41, 255) : kCard, size.y / 2);
    draw->AddRect(from, to, ImGui::IsItemFocused() && ImGui::GetIO().NavVisible ? kMint : *on ? Fade(color, 0.65f) : kLine, size.y / 2);
    draw->AddText(ImVec2(from.x + Px(10), from.y + (size.y - text.y) / 2), *on ? color : kFaint, label, end);
    ImGui::PopFont();
    return pressed;
}

bool Segments(const char *id, const char *const *names, int count, int *chosen, float width)
{
    bool changed = false;
    ImGui::PushID(id);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, 0));
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    const ImVec2 from = ImGui::GetCursorScreenPos(), size(width / count, Px(34));
    draw->AddRectFilled(from, ImVec2(from.x + width, from.y + size.y), kField, Px(6));
    for (int i = 0; i < count; i++) {
        if (i)
            ImGui::SameLine();
        if (ImGui::InvisibleButton(names[i], size, ImGuiButtonFlags_EnableNav) && *chosen != i) {
            *chosen = i;
            changed = true;
        }
        Spot(names[i]);
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        const bool hot = ImGui::IsItemHovered(), on = *chosen == i;
        if (on || hot)
            draw->AddRectFilled(ImVec2(a.x + Px(3), a.y + Px(3)), ImVec2(b.x - Px(3), b.y - Px(3)),
                                on ? kGreen : IM_COL32(30, 37, 41, 255), Px(5));
        if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
            draw->AddRect(a, b, kMint, Px(6));
        const ImVec2 text = ImGui::CalcTextSize(names[i]);
        draw->AddText(ImVec2((a.x + b.x - text.x) / 2, (a.y + b.y - text.y) / 2), on ? IM_COL32(255, 255, 255, 255) : kDim, names[i]);
    }
    draw->AddRect(from, ImVec2(from.x + width, from.y + size.y), kLine, Px(6));
    ImGui::PopStyleVar();
    ImGui::PopID();
    return changed;
}

float PillWidth(const char *text)
{
    ImGui::PushFont(gBold, 12);
    const float width = ImGui::CalcTextSize(text).x + Px(18);
    ImGui::PopFont();
    return width;
}

void Pill(const char *text, ImU32 color)
{
    ImGui::PushFont(gBold, 12);
    const ImVec2 inside = ImGui::CalcTextSize(text), size(inside.x + Px(18), Px(22)), from = ImGui::GetCursorScreenPos();
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    draw->AddRectFilled(from, from + size, Fade(color, 0.16f), size.y / 2);
    draw->AddRect(from, from + size, Fade(color, 0.55f), size.y / 2);
    draw->AddText(ImVec2(from.x + Px(9), from.y + (size.y - inside.y) / 2), color, text);
    ImGui::Dummy(size);
    ImGui::PopFont();
}

bool BeginCard(const char *id, ImVec2 size, bool lit, ImGuiWindowFlags flags)
{
    ImGui::PushStyleColor(ImGuiCol_ChildBg, lit ? kCardOn : kCard);
    ImGui::PushStyleColor(ImGuiCol_Border, lit ? kLineOn : kLine);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(14), Px(12)));
    const bool shown = ImGui::BeginChild(id, size, ImGuiChildFlags_Borders | (size.y == 0 ? ImGuiChildFlags_AutoResizeY : 0), flags);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    return shown;
}

void EndCard() { ImGui::EndChild(); }

}  // namespace ui
