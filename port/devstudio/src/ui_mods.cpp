// Mods & CLEO: what is in modloader and cleo, and each mod's switch.
#include "ui_views.h"

using namespace studio;

namespace ui {

void Views::Mods()
{
    Title("Mods & CLEO", "The folders in modloader, in the order the engine takes them, and the scripts in cleo");
    const bool running = app.IsRunning();
    if (ToggleCard("Load mods and scripts", "Off starts the clean game with --no-mods. Nothing is renamed or moved",
                   &app.settings.mods, ImVec2(ImGui::GetContentRegionAvail().x, Px(54))))
        app.Changed();
    ImGui::Dummy(ImVec2(0, Px(1)));

    const float bar = Px(50), gap = Px(12), room = ImGui::GetContentRegionAvail().x;
    const float height = ImGui::GetContentRegionAvail().y - bar, left = (room - gap) * 0.64f;
    const auto top = [this](const char *title, const char *button, const char *folder) {
        const float y = ImGui::GetCursorPosY();
        ImGui::SetCursorPosY(y + Px(5));
        Heading(title, 15.5f);
        const float width = Px(150);
        ImGui::SetCursorPos(ImVec2(ImGui::GetWindowWidth() - Px(14) - width, y));
        if (Button(button, kFolder, Kind::Plain, ImVec2(width, Px(30))))
            app.Open(folder);
        ImGui::Dummy(ImVec2(0, Px(2)));
    };
    if (BeginCard("modlist", ImVec2(left, height))) {
        top("Mods", "Open modloader", "modloader");
        ImGui::BeginChild("rows");
        if (app.sd.mods.empty())
            Wrapped(kFaint, "No mods yet. Each folder in modloader is one: put a skin's .txd and .dff in a folder of its own there.");
        if (running && !app.sd.mods.empty())
            Text(kAmber, "Close the game to turn a mod on or off.");
        const std::vector<Mod> mods = app.sd.mods;  // a switch scans again
        ImDrawList *const draw = ImGui::GetWindowDrawList();
        for (const Mod &mod : mods) {
            ImGui::PushID(mod.folder.c_str());
            const float y = ImGui::GetCursorPosY(), width = ImGui::GetContentRegionAvail().x;
            bool on = mod.on;
            ImGui::SetCursorPos(ImVec2(width - Px(44), y + Px(8)));
            if (Toggle(("mod " + mod.name).c_str(), &on, !running))
                app.SetMod(mod, on);
            ImGui::SetCursorPos(ImVec2(0, y + Px(2)));
            ImGui::PushFont(gBold, 15);
            Fitted(mod.on ? kText : kFaint, mod.name, width - Px(60));
            ImGui::PopFont();
            ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(Px(9), Px(2)));
            ImGui::PushFont(gBody, 13);
            Fitted(mod.on ? kDim : kFaint, DescribeTypes(mod) + "   " + DescribeBytes(mod.bytes), width - Px(60));
            for (const Archive &archive : mod.archives) {
                if (archive.why.empty())
                    Fitted(mod.on ? kDim : kFaint, archive.shown + ": whole archive, " + std::to_string(archive.files) +
                           (archive.files == 1 ? " file" : " files"), width - Px(60));
                else
                    Fitted(kAmber, archive.shown + " isn't used: " + archive.why, width - Px(60));
                if (archive.why.empty() && archive.moved)
                    Fitted(kAmber, archive.shown + " needs a rebuild: the Switch can read the wrong data for " +
                           std::to_string(archive.moved) + (archive.moved == 1 ? " file" : " files"), width - Px(60));
            }
            for (const std::string &heavy : mod.heavy)
                Fitted(kAmber, "Heavy for the streaming pool: " + heavy, width - Px(60));
            if (mod.asi)
                TextF(kAmber, "%u .asi skipped: x86 code for the 32-bit PC game", mod.asi);
            if (mod.scripts)
                TextF(kAmber, "%u .cs skipped: scripts go in the cleo folder", mod.scripts);
            ImGui::PopFont();
            ImGui::PopStyleVar();
            ImGui::Dummy(ImVec2(0, Px(2)));
            const ImVec2 line = ImGui::GetCursorScreenPos();
            draw->AddLine(line, ImVec2(line.x + width, line.y), kLine);
            ImGui::Dummy(ImVec2(0, Px(2)));
            ImGui::PopID();
        }
        if (app.sd.looseFiles)
            TextF(kDim, "And %u file(s) straight in modloader", app.sd.looseFiles);
        ImGui::EndChild();
    }
    EndCard();
    ImGui::SameLine(0, gap);
    if (BeginCard("scripts", ImVec2(room - gap - left, height))) {
        top("Scripts", "Open cleo", "cleo");
        ImGui::BeginChild("rows");
        if (app.sd.scripts.empty())
            Wrapped(kFaint, "No scripts yet. The .cs files in cleo start with the game.");
        for (const Script &script : app.sd.scripts) {
            const float width = ImGui::GetContentRegionAvail().x;
            Fitted(script.runs ? kText : kFaint, std::string(IconText(kScript)) + "  " + script.name, width - Px(86));
            const std::string note = script.runs ? DescribeBytes(script.bytes) : "skipped";
            ImGui::SameLine(width - ImGui::CalcTextSize(note.c_str()).x);
            Text(script.runs ? kDim : kAmber, note.c_str());
        }
        if (!app.sd.scripts.empty())
            Wrapped(kFaint, "One that stops here for a missing opcode may still work on the Switch: the log says why it stopped.");
        ImGui::EndChild();
    }
    EndCard();
    LaunchBar();
}

}  // namespace ui
