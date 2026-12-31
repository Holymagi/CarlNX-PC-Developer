// The frame around the tabs: header, sidebar, launch bar, status bar; and what they share.
#include "ui_views.h"
#include "studio_files.h"

#include <algorithm>
#include <cfloat>

using namespace studio;

namespace ui {

static int Resize(ImGuiInputTextCallbackData *data)
{
    if (data->EventFlag == ImGuiInputTextFlags_CallbackResize) {
        std::string *const text = (std::string *)data->UserData;
        text->resize((size_t)data->BufTextLen);
        data->Buf = &(*text)[0];
    }
    return 0;
}

bool InputString(const char *id, const char *hint, std::string *text, ImGuiInputTextFlags flags)
{
    const bool changed = ImGui::InputTextWithHint(id, hint, &(*text)[0], text->capacity() + 1,
                                                  flags | ImGuiInputTextFlags_CallbackResize, Resize, text);
    Spot(id);
    return changed;
}

void Views::Picked(Pick what, const std::string &path)
{
    std::string error;
    switch (what) {
    case Pick::GameDir:
        app.SetGameDir(path);
        gameDirText = app.settings.gameDir;
        break;
    case Pick::VirtualSd:
        app.SetVirtualSd(path);
        virtualSdText = app.settings.virtualSd;
        break;
    case Pick::Nro:
        app.ImportNro(path);
        break;
    case Pick::SaveText:
        if (WriteWholeFile(path, toSave, &error))
            app.Say("Saved " + path);
        else
            app.Say(error, true);
        break;
    }
}

void Views::SaveText(const std::string &text, const char *name)
{
    toSave = text;
    pick(Pick::SaveText, name);
}

// a folder's field with its Browse button. Taken when it's left or Enter is pressed
bool Views::PathField(const char *id, std::string *typed, const std::string &value, Pick what,
                      void (App::*set)(const std::string &))
{
    ImGui::PushID(id);
    const float browse = Px(92);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - browse - ImGui::GetStyle().ItemSpacing.x);
    InputString(id, "Choose a folder...", typed);
    const bool done = ImGui::IsItemDeactivatedAfterEdit();
    if (done) {
        (app.*set)(*typed);
        *typed = value;  // `value` is the setting itself
    } else if (!ImGui::IsItemActive()) {
        *typed = value;
    }
    ImGui::SameLine();
    const std::string label = std::string("Browse...##") + id;
    if (Button(label.c_str(), kNone, Kind::Plain, ImVec2(browse, ImGui::GetFrameHeight())))
        pick(what, value);
    ImGui::PopID();
    return done;
}

void Views::Header()
{
    ImGui::SetCursorPos(ImVec2(Px(18), Px(12)));
    if (logo) {
        ImGui::Image(logo, ImVec2(Px(36), Px(36)));
        ImGui::SameLine(0, Px(12));
    }
    ImGui::SetCursorPosY(Px(17));
    Heading("CarlNX PC Developer", 19);
    ImGui::SameLine(0, Px(12));
    ImGui::SetCursorPosY(Px(20));
    if (!app.versions.pc.empty()) {
        Pill(("v" + app.versions.pc).c_str(), kMint);
        ImGui::SameLine(0, Px(8));
        ImGui::SetCursorPosY(Px(20));
    }
    const std::string &engine = app.versions.engine;
    Pill(engine.empty() ? "no engine" : ("CarlNX engine v" + engine).c_str(), engine.empty() ? kAmber : kDim);
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    draw->AddLine(ImVec2(0, Px(60)), ImVec2(ImGui::GetWindowWidth(), Px(60)), kLine);
}

void Views::Sidebar()
{
    static const struct { Tab tab; Icon icon; const char *name; } items[] = {
        {Tab::Dashboard, kPlay, "Dashboard"},
        {Tab::Mods, kPackage, "Mods & CLEO"},
        {Tab::Profile, kSwitch, "Virtual SD & Profile"},
        {Tab::Log, kLog, "Live Log"},
    };
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    const ImVec2 at = ImGui::GetWindowPos(), size = ImGui::GetWindowSize();
    draw->AddLine(ImVec2(at.x + size.x - 1, at.y), ImVec2(at.x + size.x - 1, at.y + size.y), kLine);
    draw->AddText(gBold, Px(12), ImVec2(at.x + Px(18), at.y + Px(18)), kDim, "DEVELOPER WORKSPACE");
    const bool ready = app.WhyNotLaunch().empty();
    draw->AddCircleFilled(ImVec2(at.x + size.x - Px(24), at.y + Px(26)), Px(4), app.IsRunning() ? kMint : ready ? kGreen : kAmber);

    float y = Px(52);
    for (const auto &item : items) {
        ImGui::SetCursorPos(ImVec2(Px(10), y));
        const bool on = app.tab == item.tab;
        if (ImGui::InvisibleButton(item.name, ImVec2(size.x - Px(20), Px(36)), ImGuiButtonFlags_EnableNav))
            app.tab = item.tab;
        Spot(item.name);
        const ImVec2 a = ImGui::GetItemRectMin(), b = ImGui::GetItemRectMax();
        const bool hot = ImGui::IsItemHovered();
        if (on || hot)
            draw->AddRectFilled(a, b, on ? kCardOn : kCard, Px(6));
        if (on)
            draw->AddRectFilled(a, ImVec2(a.x + Px(3), b.y), kMint, Px(2));
        if (ImGui::IsItemFocused() && ImGui::GetIO().NavVisible)
            draw->AddRect(a, b, kMint, Px(6));
        const ImU32 color = on ? kMint : hot ? kText : IM_COL32(205, 212, 215, 255);
        draw->AddText(ImVec2(a.x + Px(14), a.y + Px(8)), color, IconText(item.icon));
        draw->AddText(ImVec2(a.x + Px(42), a.y + Px(8)), color, item.name);
        const unsigned bad = app.log.GetCount(Level::Error) + app.log.GetCount(Level::Fatal);
        if (item.tab == Tab::Log && bad) {
            const std::string count = bad > 99 ? "99+" : std::to_string(bad);
            const float width = ImGui::CalcTextSize(count.c_str()).x;
            draw->AddText(ImVec2(b.x - Px(12) - width, a.y + Px(8)), kRed, count.c_str());
        }
        y += Px(40);
    }

    ImGui::SetCursorPos(ImVec2(Px(12), size.y - Px(104)));
    if (BeginCard("target", ImVec2(size.x - Px(24), Px(92)), false, ImGuiWindowFlags_NoScrollbar)) {
        ImGui::PushFont(gBold, 12);
        Text(kDim, "TARGET");
        ImGui::PopFont();
        ImGui::PushFont(gBody, 13);
        TextF(kDim, "%s, %d FPS", app.settings.profile == Profile::Docked ? "Docked 1080p" : "Handheld 720p", app.settings.fpsLimit);
        Fitted(kDim, "sdmc:/ = " + app.settings.virtualSd, ImGui::GetContentRegionAvail().x);
        ImGui::PopFont();
    }
    EndCard();
}

void Views::StatusBar()
{
    ImDrawList *const draw = ImGui::GetWindowDrawList();
    const ImVec2 at = ImGui::GetWindowPos();
    draw->AddLine(at, ImVec2(at.x + ImGui::GetWindowWidth(), at.y), kLine);
    ImGui::PushFont(gBody, 13);
    char right[160];
    snprintf(right, sizeof(right), "GLES2 (ANGLE / D3D11)   |   FPS limit: %d   |   Streaming budget: %d MB",
             app.settings.fpsLimit, app.settings.streamingMb);
    const float width = ImGui::CalcTextSize(right).x;
    ImGui::SetCursorPos(ImVec2(Px(16), Px(5)));
    Fitted(app.message.empty() ? kDim : app.messageBad ? kRed : kMint,
           app.message.empty() ? "Native PC (no emulation)   |   Your own game files" : app.message,
           ImGui::GetWindowWidth() - width - Px(56));
    ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() - width - Px(16), Px(5)));
    Text(kDim, right);
    ImGui::PopFont();
}

// a tab's title, with what every tab has on the right
void Views::Title(const char *title, const char *line)
{
    const float top = ImGui::GetCursorPosY(), left = ImGui::GetCursorPosX(), right = left + ImGui::GetContentRegionAvail().x;
    Heading(title, 23);
    ImGui::PushFont(gBody, 13.5f);
    Text(kDim, line);
    ImGui::PopFont();
    const float bottom = ImGui::GetCursorPosY();
    const float refresh = Px(100), folder = Px(130), setup = Px(92), gap = Px(8);
    ImGui::SetCursorPos(ImVec2(right - refresh - folder - setup - 2 * gap, top + Px(6)));
    if (Button("Refresh", kRefresh, Kind::Plain, ImVec2(refresh, 0))) {
        app.Refresh();
        app.Say("Looked again at the game's folder and the virtual SD");
    }
    ImGui::SameLine(0, gap);
    if (Button("Open Folder", kFolder, Kind::Plain, ImVec2(folder, 0)))
        app.Open("");
    ImGui::SetItemTooltip("%s", app.GetFolder("").c_str());
    ImGui::SameLine(0, gap);
    if (Button("Setup", kGear, Kind::Plain, ImVec2(setup, 0)))
        app.setup = true;
    ImGui::SetCursorPos(ImVec2(left, bottom + Px(8)));
}

void Views::LaunchBar()
{
    const bool running = app.IsRunning();
    const std::string &why = app.WhyNotLaunch();
    const float width = Px(214), force = Px(120);
    const float left = ImGui::GetCursorPosX(), top = ImGui::GetCursorPosY(), room = ImGui::GetContentRegionAvail().x;
    ImGui::SetCursorPos(ImVec2(left, top + Px(15)));
    if (running)
        Text(app.CanForce() ? kAmber : kMint, app.CanForce() ? "The game hasn't closed yet. Force stop loses what isn't saved." :
                                     "The game is running. Changes here are for its next start.");
    else if (!why.empty())
        Fitted(kAmber, why, room - width - Px(16));
    else {
        TextF(kDim, "%s   |   mods %s   |   inspector %s", app.settings.caseStrict ? "strict case" : "case audit",
              app.settings.mods ? "on" : "off", app.settings.inspectTxd ? "on" : "off");
    }
    if (running && app.CanForce()) {
        ImGui::SetCursorPos(ImVec2(left + room - width - force - Px(10), top + Px(5)));
        if (Button("Force stop", kNone, Kind::Danger, ImVec2(force, Px(42))))
            ImGui::OpenPopup("Force stop the game?");
    }
    ImGui::SetCursorPos(ImVec2(left + room - width, top + Px(5)));
    if (running) {
        if (Button("STOP GAME", kStop, Kind::Danger, ImVec2(width, Px(42))))
            app.Stop();
        ImGui::SetItemTooltip("Closes it like its window's X (Shift+F5)");
    } else {
        if (Button("LAUNCH NATIVE", kPlay, Kind::Primary, ImVec2(width, Px(42)), why.empty()))
            app.Launch();
        ImGui::SetItemTooltip("Starts carlnx_dev.exe, no emulation (F5)");
    }

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(20), Px(18)));
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Force stop the game?", NULL, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize)) {
        Heading("Force stop the game?");
        Text(kDim, "It ends at once. Nothing since its last save is kept.");
        ImGui::Dummy(ImVec2(0, Px(6)));
        if (Button("End the game", kNone, Kind::Danger) || !running) {
            app.ForceStop();
            ImGui::CloseCurrentPopup();
        }
        ImGui::SameLine();
        if (Button("Keep waiting") || ImGui::IsKeyPressed(ImGuiKey_Escape))
            ImGui::CloseCurrentPopup();
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

void Views::AskToQuit()
{
    if (app.IsRunning())
        m_ask = true;
    else
        quit = true;
}

void Views::QuitQuestion()
{
    if (m_ask)
        ImGui::OpenPopup("Quit?");
    m_ask = false;
    if (m_quitAfterGame && !app.IsRunning())
        quit = true;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(20), Px(18)));
    ImGui::SetNextWindowPos(ImGui::GetMainViewport()->GetCenter(), ImGuiCond_Always, ImVec2(0.5f, 0.5f));
    if (ImGui::BeginPopupModal("Quit?", NULL, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize)) {
        Heading("The game is still running");
        Text(kDim, m_quitAfterGame ? "Waiting for it to close..." : "Its log goes on in carlnx.log if you leave it.");
        ImGui::Dummy(ImVec2(0, Px(6)));
        if (Button("Close the game too", kNone, Kind::Primary, ImVec2(0, 0), !m_quitAfterGame)) {
            m_quitAfterGame = true;
            app.Stop();
        }
        ImGui::SameLine();
        if (Button("Leave it running"))
            quit = true;
        ImGui::SameLine();
        if (Button("Cancel") || ImGui::IsKeyPressed(ImGuiKey_Escape) || !app.IsRunning()) {
            m_quitAfterGame = false;
            ImGui::CloseCurrentPopup();
        }
        ImGui::EndPopup();
    }
    ImGui::PopStyleVar();
}

void Views::Draw(ImVec2 size)
{
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(size);
    ImGui::Begin("Studio", NULL, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
                                     ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    const bool typing = ImGui::GetIO().WantTextInput, control = ImGui::GetIO().KeyCtrl;
    if (ImGui::IsKeyPressed(ImGuiKey_F5, false) && !app.setup) {
        if (ImGui::GetIO().KeyShift)
            app.Stop();
        else if (app.WhyNotLaunch().empty())
            app.Launch();
    }
    for (int i = 0; i < 4; i++)
        if (control && !typing && ImGui::IsKeyPressed((ImGuiKey)(ImGuiKey_1 + i), false))
            app.tab = (Tab)i;
    if (control && ImGui::IsKeyPressed(ImGuiKey_F, false)) {
        app.tab = Tab::Log;
        page.focusSearch = true;
    }

    Header();
    const float header = Px(61), status = Px(28), side = Px(224);
    if (app.setup) {
        ImGui::SetCursorPos(ImVec2(0, header));
        ImGui::BeginChild("setup", ImVec2(size.x, size.y - header - status));
        Setup();
        ImGui::EndChild();
    } else {
        ImGui::SetCursorPos(ImVec2(0, header));
        ImGui::PushStyleColor(ImGuiCol_ChildBg, kSide);
        ImGui::BeginChild("side", ImVec2(side, size.y - header - status), 0, ImGuiWindowFlags_NoScrollbar);
        ImGui::PopStyleColor();
        Sidebar();
        ImGui::EndChild();
        ImGui::SetCursorPos(ImVec2(side, header));
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(Px(20), Px(14)));
        ImGui::BeginChild("page", ImVec2(size.x - side, size.y - header - status), ImGuiChildFlags_AlwaysUseWindowPadding,
                          ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);
        ImGui::PopStyleVar();
        switch (app.tab) {
        case Tab::Dashboard: Dashboard(); break;
        case Tab::Mods: Mods(); break;
        case Tab::Profile: Profile(); break;
        case Tab::Log: LogPage(); break;
        }
        ImGui::EndChild();
    }
    ImGui::SetCursorPos(ImVec2(0, size.y - status));
    ImGui::BeginChild("status", ImVec2(size.x, status), 0, ImGuiWindowFlags_NoScrollbar);
    StatusBar();
    ImGui::EndChild();
    QuitQuestion();
    ImGui::End();
}

}  // namespace ui
