// CarlNX Dev Studio: what the launcher knows and does, with nothing of how it's drawn. All of it is the main thread's; the
// game's output comes in through Pump().
#pragma once

#include "studio_log.h"
#include "studio_nro.h"
#include "studio_process.h"
#include "studio_scan.h"
#include "studio_settings.h"

#include <chrono>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

namespace studio {

enum class Tab { Dashboard, Mods, Profile, Log };

class App
{
public:
    // `folder` is the launcher's: its .ini, the game's exe and, unless another is chosen, the virtual SD are in it. `wake`
    // is called from any thread when Pump() has something to do
    App(const std::string &folder, const std::string &gameExe, std::function<void()> wake);

    // the files are looked at again: the game's folder, the mods, the .nro
    void Refresh();
    // new output, the game's end, settings to write. True if there is something to draw
    bool Pump();
    void Changed() { m_unsaved = true; m_changed = std::chrono::steady_clock::now(); }
    void SaveNow();

    // empty if the game can be started, else the reason
    const std::string &WhyNotLaunch() const { return m_whyNot; }
    bool Launch();
    bool IsRunning() const { return m_game && m_game->IsRunning(); }
    void Stop();       // asks its window to close
    void ForceStop();  // ends the process
    bool CanForce() const;  // it was asked, and hasn't closed

    std::string GetCommandLine() const;
    std::string GetGameExe() const { return m_gameExe; }
    std::string GetFolder(const char *name) const;  // "modloader", "cleo" or "user"; "" for CarlNX itself
    void Open(const char *name);
    void SetMod(const Mod &mod, bool on);
    void ImportNro(const std::string &from);
    void SetGameDir(const std::string &path);
    void SetVirtualSd(const std::string &path);
    std::string DefaultVirtualSd() const;

    Settings settings;
    Tab tab = Tab::Dashboard;
    bool setup = false;  // the first start's page, or asked for

    GameCheck game;
    SdScan sd;
    NroInfo nro;
    std::string sdProblem, gameProblem;  // of their paths
    ExeVersions versions;  // carlnx_dev.exe's

    Log log;
    bool ended = false;  // `end` is the last session's
    SessionEnd end;
    std::string message;  // a line for the status bar, bad or not
    bool messageBad = false;

    void Say(const std::string &text, bool bad = false) { message = text; messageBad = bad; }

private:
    struct Incoming
    {
        std::mutex mutex;
        std::string bytes;
        bool woken = false, ended = false;
        unsigned code = 0;
    };

    std::string m_folder, m_gameExe, m_file, m_nroKey;
    std::function<void()> m_wake;
    std::string m_whyNot;
    bool m_unsaved = false;
    std::chrono::steady_clock::time_point m_changed, m_askedAt;
    std::unique_ptr<GameProcess> m_game;
    std::shared_ptr<Incoming> m_incoming;
    bool m_asked = false, m_killed = false, m_live = false;
};

}  // namespace studio
