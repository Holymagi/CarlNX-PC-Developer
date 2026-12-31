// Virtual SD & Profile: the folders, the game's options, and the optional gta_sa.nro.
#include "ui_views.h"

using namespace studio;

namespace ui {

// a row: a name on the left, its switch on the right
static bool Row(const char *name, const char *line, bool *on)
{
    const float width = ImGui::GetContentRegionAvail().x, left = ImGui::GetCursorPosX(), y = ImGui::GetCursorPosY();
    ImGui::BeginGroup();
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Px(9), Px(1)));
    Text(kText, name);
    ImGui::PushFont(gBody, 13);
    Fitted(kFaint, line, width - Px(60));
    ImGui::PopFont();
    ImGui::PopStyleVar();
    ImGui::EndGroup();
    const float below = ImGui::GetCursorPosY();
    ImGui::SetCursorPos(ImVec2(left + width - Px(38), y + Px(8)));
    const bool pressed = Toggle(name, on);
    ImGui::SetCursorPos(ImVec2(left, below + Px(2)));
    ImGui::Dummy(ImVec2(0, 0));
    return pressed;
}

static void Label(const char *text)
{
    ImGui::PushFont(gBody, 13);
    Text(kDim, text);
    ImGui::PopFont();
}

// what the check found, under the game folder's field. long_: all of it
void Views::GameState(bool long_)
{
    const GameCheck &game = app.game;
    ImGui::PushFont(gBody, 13);
    const auto say = [](Icon icon, ImU32 color, const std::string &text) { Wrapped(color, std::string(IconText(icon)) + "  " + text); };
    if (!game.chosen)
        say(kInfo, kDim, "The folder of your own clean GTA: San Andreas PC v1.0. It is only read, never changed.");
    else if (!game.folder)
        say(kError, kRed, "There is no such folder");
    else if (!game.missing.empty()) {
        std::string names;
        for (size_t i = 0; i < game.missing.size() && i < (long_ ? 6u : 3u); i++)
            names += (i ? ", " : "") + game.missing[i];
        say(kError, kRed, "Not the whole game. Missing: " + names + (game.missing.size() > (long_ ? 6u : 3u) ? "..." : ""));
    } else {
        for (const std::string &warning : game.warnings)
            say(kWarning, kAmber, warning);
        if (game.warnings.empty())
            say(kCheck, kMint, "gta_sa.exe is v1.0's, and all the files are there");
    }
    if (!app.gameProblem.empty())
        say(kError, kRed, app.gameProblem);
    ImGui::PopFont();
}

void Views::Profile()
{
    Title("Virtual SD & Profile", "Where the files are, and what the game is started with");
    Settings &s = app.settings;
    bool changed = false;
    const float bar = Px(50), gap = Px(12), width = (ImGui::GetContentRegionAvail().x - gap - Px(12)) / 2;
    ImGui::BeginChild("scroll", ImVec2(0, ImGui::GetContentRegionAvail().y - bar));

    ImGui::BeginGroup();
    if (BeginCard("folders", ImVec2(width, 0))) {
        Heading("Folders", 15.5f);
        Label("Your GTA: San Andreas PC v1.0 (only read)");
        PathField("##game", &gameDirText, s.gameDir, Pick::GameDir, &App::SetGameDir);
        GameState(false);
        ImGui::Dummy(ImVec2(0, Px(2)));
        Label("Virtual SD (sdmc:/)");
        PathField("##sd", &virtualSdText, s.virtualSd, Pick::VirtualSd, &App::SetVirtualSd);
        if (!app.sdProblem.empty())
            Wrapped(kRed, app.sdProblem);
        const float third = (ImGui::GetContentRegionAvail().x - Px(16)) / 3;
        const char *const names[] = {"modloader", "cleo", "user"};
        for (int i = 0; i < 3; i++) {
            if (i)
                ImGui::SameLine(0, Px(8));
            if (Button(names[i], kFolder, Kind::Plain, ImVec2(third, Px(32))))
                app.Open(names[i]);
        }
        ImGui::PushFont(gBody, 13);
        TextF(kFaint, "%u mod(s) on, %u script(s), %u save(s)", app.sd.CountOn(), app.sd.CountScripts(), (unsigned)app.sd.saves.size());
        ImGui::PopFont();
    }
    EndCard();
    if (BeginCard("nro", ImVec2(width, 0))) {
        Heading("Switch parity (optional)", 15.5f);
        ImGui::SameLine();
        const NroInfo &nro = app.nro;
        const bool same = nro.good && !app.versions.engine.empty() && PlainVersion(nro.version) == PlainVersion(app.versions.engine);
        Pill(!nro.found ? "not imported" : !nro.good ? "not readable" : same ? "same version" : "other version",
             !nro.found ? kDim : same ? kMint : kAmber);
        ImGui::PushFont(gBody, 13);
        if (nro.good) {
            Fitted(kText, nro.name + " " + nro.version + "   " + DescribeBytes(nro.size), ImGui::GetContentRegionAvail().x);
            Fitted(kDim, "SHA-256 " + nro.sha256, ImGui::GetContentRegionAvail().x - Px(4));
            if (!same && !app.versions.engine.empty())
                Wrapped(kAmber, "The PC engine is v" + app.versions.engine + ", so the two may not behave the same.");
        } else if (nro.found) {
            Wrapped(kAmber, "gta_sa.nro on the virtual SD: " + nro.error);
        }
        Wrapped(kFaint, "The Switch's gta_sa.nro, only to compare its version. The PC never runs it and doesn't need it.");
        ImGui::PopFont();
        if (Button(nro.found ? "Replace from file..." : "Import from file...", kFolder))
            pick(Pick::Nro, "");
        if (nro.good) {
            ImGui::SameLine();
            if (Button("Copy SHA-256", kCopy))
                ImGui::SetClipboardText(nro.sha256.c_str());
        }
    }
    EndCard();
    if (BeginCard("more", ImVec2(width, 0))) {
        Heading("Command line", 15.5f);
        Label("Extra options, for an engine newer than this launcher");
        ImGui::SetNextItemWidth(-FLT_MIN);
        if (InputString("##extra", "none", &s.extraOptions))
            changed = true;
        ImGui::PushFont(gMono, 12);
        Wrapped(kFaint, app.GetCommandLine());
        ImGui::PopFont();
        if (Button("Copy command", kCopy)) {
            ImGui::SetClipboardText(app.GetCommandLine().c_str());
            app.Say("The command line is on the clipboard");
        }
    }
    EndCard();
    ImGui::EndGroup();

    ImGui::SameLine(0, gap);
    ImGui::BeginGroup();
    if (BeginCard("profile", ImVec2(width, 0))) {
        Heading("Switch profile", 15.5f);
        const float all = ImGui::GetContentRegionAvail().x;
        const char *const profiles[] = {"Handheld 1280x720", "Docked 1920x1080"};
        int profile = s.profile == Profile::Docked;
        if (Segments("profiles", profiles, 2, &profile, all)) {
            s.profile = profile ? Profile::Docked : Profile::Handheld;
            changed = true;
        }
        Label(profile ? "Without a border, on the whole screen" : s.fullScreen ? "In the menus, the mouse is a finger on the touchscreen" :
              "In a window. In the menus, the mouse is a finger on the touchscreen");
        const char *const rates[] = {"30 FPS", "60 FPS"};
        int rate = s.fpsLimit == 60;
        if (Segments("rates", rates, 2, &rate, all)) {
            s.fpsLimit = rate ? 60 : 30;
            changed = true;
        }
        ImGui::Dummy(ImVec2(0, Px(1)));
        Label("Streaming budget");
        const bool own = s.streamingMb != kStreamingSwitch;
        ImGui::SetNextItemWidth(own ? all - Px(148) : all);
        if (ImGui::SliderInt("##streaming", &s.streamingMb, kStreamingMin, kStreamingMax, "%d MB", ImGuiSliderFlags_AlwaysClamp))
            changed = true;
        Spot("##streaming");
        if (own) {
            ImGui::SameLine();
            if (Button("Switch: 128 MB", kNone, Kind::Plain, ImVec2(Px(139), ImGui::GetFrameHeight()))) {
                s.streamingMb = kStreamingSwitch;
                changed = true;
            }
        }
        ImGui::Dummy(ImVec2(0, Px(1)));
        changed |= Row("Widescreen 16:9", "Proportional HUD, menus and radar", &s.widescreen);
        changed |= Row("Borderless fullscreen", "The picture scaled to the screen. Alt+Enter or F11 in the game", &s.fullScreen);
        changed |= Row("Debug Menu", "F10 or L3 + R3 opens it in the game", &s.debugMenu);
    }
    EndCard();
    if (BeginCard("checks", ImVec2(width, 0))) {
        Heading("Checks", 15.5f);
        Label("File names whose case the Switch wouldn't match");
        const char *const audits[] = {"Off", "Mods and saves", "Full"};
        int audit = (int)s.caseAudit;
        if (Segments("audits", audits, 3, &audit, ImGui::GetContentRegionAvail().x)) {
            s.caseAudit = (CaseAudit)audit;
            changed = true;
        }
        ImGui::Dummy(ImVec2(0, Px(1)));
        changed |= Row("Strict case", "A mod's file with a wrong case isn't used, as on the Switch", &s.caseStrict);
        changed |= Row("Skin & TXD Inspector", "Each model and texture in the log, with warnings", &s.inspectTxd);
        changed |= Row("Mods & Scripts", "Off starts the clean game (--no-mods)", &s.mods);
    }
    EndCard();
    ImGui::EndGroup();
    ImGui::EndChild();
    if (changed)
        app.Changed();
    LaunchBar();
}

}  // namespace ui
