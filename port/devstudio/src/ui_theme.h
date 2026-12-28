// CarlNX Dev Studio: the look (Grove Emerald) and the widgets that ImGui has no form of. Sizes are in the design's
// pixels, times the display's scale by Px().
#pragma once

#include "imgui.h"

#include <map>
#include <string>

namespace ui {

const ImU32 kBack = IM_COL32(14, 17, 19, 255);
const ImU32 kSide = IM_COL32(18, 22, 25, 255);
const ImU32 kCard = IM_COL32(22, 27, 31, 255);
const ImU32 kCardOn = IM_COL32(17, 38, 33, 255);
const ImU32 kField = IM_COL32(12, 15, 17, 255);
const ImU32 kLine = IM_COL32(42, 50, 55, 255);
const ImU32 kLineOn = IM_COL32(31, 107, 82, 255);
const ImU32 kText = IM_COL32(232, 237, 239, 255);
const ImU32 kDim = IM_COL32(148, 160, 166, 255);
const ImU32 kFaint = IM_COL32(104, 116, 122, 255);
const ImU32 kGreen = IM_COL32(24, 160, 116, 255);
const ImU32 kGreenHot = IM_COL32(31, 184, 134, 255);
const ImU32 kMint = IM_COL32(74, 222, 168, 255);
const ImU32 kAmber = IM_COL32(245, 185, 80, 255);
const ImU32 kRed = IM_COL32(248, 113, 113, 255);
const ImU32 kRedBack = IM_COL32(58, 24, 27, 255);

extern ImFont *gBody, *gBold, *gMono;
float Px(float size);

// colours and spacing. `scale` is the display's
void SetStyle(float scale);
// from the system's folder, once. They have no fixed size
void AddFonts(bool eastAsian);

// The UI test (tests/ui_test.cpp) finds what it clicks by its label here; NULL in the launcher
extern std::map<std::string, ImVec2> *gSpots;
void Spot(const char *label);  // the last item is `label`

enum class Kind { Plain, Primary, Danger, Quiet };
enum Icon { kNone, kPlay, kStop, kPackage, kScript, kCard_, kLog, kRefresh, kFolder, kGear, kCheck, kWarning, kError, kCopy,
            kSave, kSearch, kInfo, kTrash, kGame, kSwitch, kArrow, kIcons };

const char *IconText(Icon icon);  // empty without Windows' icon font

void Text(ImU32 color, const char *text);
void TextF(ImU32 color, const char *format, ...) IM_FMTARGS(2);
void Wrapped(ImU32 color, const std::string &text);
void Heading(const char *text, float size = 18);
// cut with "..." to the width, whole in a tooltip
void Fitted(ImU32 color, const std::string &text, float width);

bool Button(const char *label, Icon icon = kNone, Kind kind = Kind::Plain, ImVec2 size = ImVec2(0, 0), bool enabled = true);
bool Toggle(const char *id, bool *on, bool enabled = true);
// a card with a title, a line and a switch; the whole of it is the switch
bool ToggleCard(const char *title, const char *line, bool *on, ImVec2 size);
bool Chip(const char *label, bool *on, ImU32 color);
bool Segments(const char *id, const char *const *names, int count, int *chosen, float width);
void Pill(const char *text, ImU32 color);
float PillWidth(const char *text);

bool BeginCard(const char *id, ImVec2 size, bool lit = false, ImGuiWindowFlags flags = 0);
void EndCard();

}  // namespace ui
