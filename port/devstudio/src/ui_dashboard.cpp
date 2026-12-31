// The Dashboard: the three cards, the quick toggles, the console, and the panel of a session that ended badly.
#include "ui_views.h"
#include "studio_files.h"

#include <algorithm>

using namespace studio;

namespace ui {

// a card's icon and title, with a pill on the right
static void CardTop(Icon icon, const char *title, const char *pill, ImU32 color)
{
    ImGui::PushFont(gBody, 20);
    Text(color, IconText(icon));
    ImGui::PopFont();
    if (pill) {
        const float room = ImGui::GetWindowWidth() - Px(14) - PillWidth(pill);
        ImGui::SameLine(room);
        Pill(pill, color);
    }
    Heading(title, 15.5f);
}

void Views::Dashboard()
{
    Title("Modding Workspace", "Your game files, mods and the Switch's limits, tested natively");
    const float bar = Px(50);
    ImGui::BeginChild("scroll", ImVec2(0, ImGui::GetContentRegionAvail().y - bar));

    const float gap = Px(12), width = (ImGui::GetContentRegionAvail().x - 2 * gap) / 3;
    const ImVec2 card(width, Px(122));
    const auto small = [](const std::string &text) {
        ImGui::PushFont(gBody, 13);
        Fitted(kDim, text, ImGui::GetContentRegionAvail().x);
        ImGui::PopFont();
    };
    const GameCheck &game = app.game;
    const bool ready = game.IsReady() && app.gameProblem.empty();
    if (BeginCard("game", card, ready, ImGuiWindowFlags_NoScrollbar)) {
        CardTop(kSave, "GTA:SA PC v1.0 (your own copy)", ready ? game.warnings.empty() ? "READY" : "CHECK" : "NEEDED",
                ready && game.warnings.empty() ? kMint : kAmber);
        small(app.settings.gameDir.empty() ? "No folder chosen" : app.settings.gameDir);
        small(!game.chosen ? "Setup asks for it" : !game.folder ? "The folder isn't there" : !game.missing.empty() ?
              "Missing: " + game.missing[0] + (game.missing.size() > 1 ? " and more" : "") : !game.warnings.empty() ?
              game.warnings[0] : "gta_sa.exe is v1.0's, all files there");
    }
    EndCard();
    ImGui::SameLine(0, gap);
    const unsigned on = app.sd.CountOn(), scripts = app.sd.CountScripts();
    if (BeginCard("mods", card, app.settings.mods && (on || scripts), ImGuiWindowFlags_NoScrollbar)) {
        CardTop(kPackage, "Mods & Skins (modloader / cleo)", !app.settings.mods ? "OFF" : on || scripts ? "ACTIVE" : "NONE",
                !app.settings.mods ? kAmber : on || scripts ? kMint : kDim);
        std::string names;
        std::map<std::string, unsigned> types;
        for (const Mod &mod : app.sd.mods)
            if (mod.on) {
                names += (names.empty() ? "" : ", ") + mod.name;
                for (const auto &type : mod.types)
                    types[type.first] += type.second;
            }
        small(!app.settings.mods ? "The clean game is started (--no-mods)" : names.empty() ? "No mod folder is on" : names);
        small(std::to_string(types["dff"]) + " .dff, " + std::to_string(types["txd"]) + " .txd, " +
              (types["img"] ? std::to_string(types["img"]) + " .img, " : "") + std::to_string(scripts) +
              (scripts == 1 ? " script" : " scripts"));
    }
    EndCard();
    ImGui::SameLine(0, gap);
    if (BeginCard("profile", card, false, ImGuiWindowFlags_NoScrollbar)) {
        const bool docked = app.settings.profile == Profile::Docked;
        CardTop(kSwitch, "Switch Target Profile", NULL, kText);
        small(std::string(docked ? "Docked 1920x1080" : "Handheld 1280x720") + ", " + std::to_string(app.settings.fpsLimit) + " FPS" +
              (app.settings.fullScreen ? ", fullscreen" : ""));
        small("Streaming budget: " + std::to_string(app.settings.streamingMb) + " MB, GLES2");
    }
    EndCard();

    ImGui::Dummy(ImVec2(0, Px(1)));
    Heading("Quick Toggles", 16);
    const ImVec2 toggle((ImGui::GetContentRegionAvail().x - gap) / 2, Px(54));
    Settings &s = app.settings;
    bool changed = ToggleCard("Debug Menu", "F10 or L3 + R3 opens it in the game", &s.debugMenu, toggle);
    ImGui::SameLine(0, gap);
    changed |= ToggleCard("Widescreen 16:9", "Proportional HUD, menus and radar", &s.widescreen, toggle);
    changed |= ToggleCard("Skin & TXD Inspector", "Each model and texture in the log, with warnings", &s.inspectTxd, toggle);
    ImGui::SameLine(0, gap);
    changed |= ToggleCard("Mods & Scripts", "Off starts the clean game, to compare", &s.mods, toggle);
    if (changed)
        app.Changed();

    ImGui::Dummy(ImVec2(0, Px(1)));
    const ImVec2 rest(ImGui::GetContentRegionAvail().x, std::max(Px(120), ImGui::GetContentRegionAvail().y));
    if (app.ended && app.end.IsBad()) {
        CrashPanel(rest);
    } else {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0, 0));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, kField);
        ImGui::BeginChild("console", rest, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
        ImGui::PopStyleColor();
        ImGui::PopStyleVar();
        const ImVec2 at = ImGui::GetWindowPos();
        ImGui::GetWindowDrawList()->AddRectFilled(at, ImVec2(at.x + rest.x, at.y + Px(32)), kCard, Px(7), ImDrawFlags_RoundTop);
        ImGui::SetCursorPos(ImVec2(Px(12), Px(6)));
        Heading("Live carlnx.log", 14.5f);
        ImGui::SetCursorPos(ImVec2(0, Px(33)));
        Lines(&console, ImVec2(rest.x, rest.y - Px(34)));
        ImGui::EndChild();
    }
    ImGui::EndChild();
    LaunchBar();
}

void Views::CrashPanel(ImVec2 size)
{
    const SessionEnd &end = app.end;
    ImGui::PushStyleColor(ImGuiCol_ChildBg, IM_COL32(32, 20, 22, 255));
    ImGui::PushStyleColor(ImGuiCol_Border, IM_COL32(120, 50, 54, 255));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(14), Px(10)));
    ImGui::BeginChild("crash", size, ImGuiChildFlags_Borders, ImGuiWindowFlags_NoScrollbar);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor(2);
    const float right = ImGui::GetWindowWidth() - Px(14), top = ImGui::GetCursorPosY();
    Heading((std::string(IconText(kError)) + "  " + end.title).c_str(), 16);
    Text(IM_COL32(230, 180, 180, 255), end.detail.c_str());
    const float below = ImGui::GetCursorPosY();
    ImGui::SetCursorPos(ImVec2(right - Px(362), top + Px(2)));
    if (Button("Copy report", kCopy, Kind::Plain, ImVec2(Px(130), 0))) {
        ImGui::SetClipboardText(end.GetText().c_str());
        app.Say("The report is on the clipboard");
    }
    ImGui::SameLine(0, Px(8));
    if (Button("Save report...", kSave, Kind::Plain, ImVec2(Px(142), 0)))
        SaveText(end.GetText(), "carlnx_crash.txt");
    ImGui::SameLine(0, Px(8));
    if (Button("Close##crash", kNone, Kind::Plain, ImVec2(Px(74), 0)))
        app.ended = false;
    ImGui::SetCursorPosY(below + Px(2));
    ImGui::PushStyleColor(ImGuiCol_ChildBg, kField);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(10), Px(8)));
    ImGui::BeginChild("report", ImVec2(0, 0), ImGuiChildFlags_AlwaysUseWindowPadding, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::PopStyleVar();
    ImGui::PopStyleColor();
    ImGui::PushFont(gMono, 13);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0, Px(2)));
    std::string tag;
    for (const std::string &line : end.before)
        Text(LevelColor(ParseLine(line, &tag)), line.c_str());
    if (!end.report.empty())
        ImGui::Separator();
    for (const std::string &line : end.report)
        Text(kRed, line.c_str());
    if (ImGui::IsWindowAppearing() && !end.report.empty())
        ImGui::SetScrollY((float)end.before.size() * (ImGui::GetTextLineHeight() + Px(2)) - Px(60));
    ImGui::PopStyleVar();
    ImGui::PopFont();
    ImGui::EndChild();
    ImGui::EndChild();
}

}  // namespace ui
