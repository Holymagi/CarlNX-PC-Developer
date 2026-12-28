// The first start's page: the game's folder and the virtual SD, and nothing else.
#include "ui_views.h"

#include <algorithm>

using namespace studio;

namespace ui {

void Views::Setup()
{
    const ImVec2 size = ImGui::GetWindowSize();
    const float width = std::min(Px(716), size.x - Px(40)), left = (size.x - width) / 2;
    const auto centered = [&size](ImU32 color, const char *text) {
        ImGui::SetCursorPosX((size.x - ImGui::CalcTextSize(text).x) / 2);
        Text(color, text);
    };
    ImGui::SetCursorPosY(std::max(Px(18), (size.y - Px(590)) / 2));
    if (logo) {
        ImGui::SetCursorPosX((size.x - Px(84)) / 2);
        ImGui::Image(logo, ImVec2(Px(84), Px(84)));
    }
    ImGui::PushFont(gBold, 27);
    centered(kText, "Welcome to CarlNX PC Developer");
    ImGui::PopFont();
    centered(kDim, "A native Windows workbench for GTA: San Andreas mods, with the Switch's limits");
    ImGui::Dummy(ImVec2(0, Px(10)));

    const bool ready = app.game.IsReady() && app.gameProblem.empty();
    ImGui::SetCursorPosX(left);
    if (BeginCard("one", ImVec2(width, 0))) {
        Heading("1. Your GTA: San Andreas PC v1.0 folder", 16);
        if (ready) {
            const char *const state = app.game.warnings.empty() ? "VERIFIED" : "USABLE";
            ImGui::SameLine(ImGui::GetWindowWidth() - Px(14) - PillWidth(state));
            Pill(state, app.game.warnings.empty() ? kMint : kAmber);
        }
        PathField("##game", &gameDirText, app.settings.gameDir, Pick::GameDir, &App::SetGameDir);
        GameState(true);
    }
    EndCard();
    ImGui::Dummy(ImVec2(0, Px(4)));
    ImGui::SetCursorPosX(left);
    if (BeginCard("two", ImVec2(width, 0))) {
        Heading("2. The virtual SD", 16);
        PathField("##sd", &virtualSdText, app.settings.virtualSd, Pick::VirtualSd, &App::SetVirtualSd);
        ImGui::PushFont(gBody, 13);
        if (app.sdProblem.empty())
            Wrapped(kDim, "Stands for the Switch's microSD card (sdmc:/). Its switch/CarlNX folder has user, modloader and cleo; "
                          "they are made if they aren't there.");
        else
            Wrapped(kRed, app.sdProblem);
        ImGui::PopFont();
    }
    EndCard();
    ImGui::Dummy(ImVec2(0, Px(6)));
    ImGui::SetCursorPosX(left);
    const float y = ImGui::GetCursorPosY(), button = Px(212);
    ImGui::SetCursorPosY(y + Px(10));
    Text(kFaint, "No Switch, prod.keys or emulator needed");
    ImGui::SetCursorPos(ImVec2(left + width - button, y));
    if (Button("Continue to Dashboard", kNone, Kind::Primary, ImVec2(button, Px(40)), ready && app.sdProblem.empty())) {
        app.settings.setupDone = true;
        app.Changed();
        app.setup = false;
        app.tab = Tab::Dashboard;
    }
    ImGui::Dummy(ImVec2(0, Px(10)));
}

}  // namespace ui
