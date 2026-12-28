// CarlNX Dev Studio: the window's contents, drawn each frame from the App. Each tab has a file of its own.
#pragma once

#include "app.h"
#include "ui_theme.h"

#include <functional>
#include <string>

namespace ui {

// what a system dialog is open for
enum class Pick { GameDir, VirtualSd, Nro, SaveText };

struct LogView
{
    studio::LogFilter filter;
    bool follow = true;
    bool selected = false, dragging = false;
    unsigned long long from = 0, to = 0;  // lines since the start, so that they stay the same ones
    float widest = 0;
    bool focusSearch = false;
};

struct Views
{
    explicit Views(studio::App &a) : app(a) {}

    void Draw(ImVec2 size);

    studio::App &app;
    ImTextureID logo = 0;
    // opens a dialog; its answer comes to Picked(). `start` is a folder or a file name
    std::function<void(Pick, const std::string &start)> pick;
    std::string toSave;  // SaveText's
    void Picked(Pick what, const std::string &path);

    void AskToQuit();
    bool quit = false;

    LogView console, page;  // the Dashboard's, and Live Log's
    std::string gameDirText, virtualSdText;  // being typed

private:
    void Header();
    void Sidebar();
    void StatusBar();
    void QuitQuestion();
    void Title(const char *title, const char *line);
    void LaunchBar();
    void Dashboard();
    void CrashPanel(ImVec2 size);
    void Mods();
    void Profile();
    void LogPage();
    void Setup();
    void Lines(LogView *view, ImVec2 size);
    void CopyLines(LogView *view, bool selection);
    void SaveText(const std::string &text, const char *name);
    bool PathField(const char *id, std::string *typed, const std::string &value, Pick what, void (studio::App::*set)(const std::string &));
    void GameState(bool long_);

    bool m_ask = false, m_quitAfterGame = false;
};

ImU32 LevelColor(studio::Level level);
bool InputString(const char *id, const char *hint, std::string *text, ImGuiInputTextFlags flags = 0);

}  // namespace ui
