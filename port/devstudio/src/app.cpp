#include "app.h"
#include "studio_command.h"
#include "studio_files.h"

namespace studio {
namespace {

const char kUserBelow[] = "switch\\CarlNX\\user";  // what the game adds to the virtual SD's path
const auto kSaveAfter = std::chrono::milliseconds(700);
const auto kForceAfter = std::chrono::seconds(4);

}  // namespace

App::App(const std::string &folder, const std::string &gameExe, std::function<void()> wake)
    : m_folder(folder), m_gameExe(Join(folder, gameExe)), m_file(Join(folder, "CarlNXDevStudio.ini")),
      m_wake(std::move(wake))
{
    LoadSettings(m_file, m_folder, &settings);
    if (settings.virtualSd.empty())
        settings.virtualSd = DefaultVirtualSd();
    setup = !settings.setupDone;
    Refresh();
}

// The game's own rule (pc_paths.cpp): next to it, or the source tree's for a build folder
std::string App::DefaultVirtualSd() const
{
    if (IsFile(Join(m_folder, "CMakeCache.txt")))
        for (std::filesystem::path at = ToPath(m_folder); at != at.parent_path(); at = at.parent_path())
            if (IsFile(Join(FromPath(at), "port\\linux\\CMakeLists.txt")))
                return Join(FromPath(at), "virtual_sd");
    return Join(m_folder, "virtual_sd");
}

void App::Refresh()
{
    game = CheckGame(settings.gameDir);
    sd = ScanSd(settings.virtualSd);
    // hashed again only when it changed: this runs each time the window comes to the front
    std::error_code none;
    const std::string nroPath = NroPath(settings.virtualSd);
    const auto time = std::filesystem::last_write_time(ToPath(nroPath), none);
    const std::string key = nroPath + "|" + std::to_string(FileSize(nroPath)) + "|" +
                            std::to_string(none ? 0 : (long long)time.time_since_epoch().count());
    if (key != m_nroKey) {
        nro = ReadNro(nroPath);
        m_nroKey = key;
    }
    gameVersion = GetFileVersion(m_gameExe);

    std::string taken;
    gameProblem.clear();
    sdProblem.clear();
    if (game.folder)
        PathForGame(settings.gameDir, "", &taken, &gameProblem);
    PathForGame(settings.virtualSd, kUserBelow, &taken, &sdProblem);

    if (!IsFile(m_gameExe))
        m_whyNot = FromPath(ToPath(m_gameExe).filename()) + " isn't next to the launcher";
    else if (!game.chosen)
        m_whyNot = "Choose your GTA: San Andreas PC v1.0 folder first";
    else if (!game.folder)
        m_whyNot = "The game's folder isn't there: " + settings.gameDir;
    else if (!game.missing.empty())
        m_whyNot = "The game's folder isn't complete: " + game.missing[0] +
                   (game.missing.size() > 1 ? " and " + std::to_string(game.missing.size() - 1) + " more" : "") + " missing";
    else if (!gameProblem.empty())
        m_whyNot = gameProblem;
    else
        m_whyNot = sdProblem;
}

bool App::Launch()
{
    if (IsRunning())
        return false;
    Refresh();
    std::string error = m_whyNot, gameDir, virtualSd;
    // the folders first: a short name is only of a folder that is there
    for (const char *const name : {"user", "modloader", "cleo"})
        if (error.empty())
            MakeFolders(GetFolder(name), &error);
    if (error.empty() && PathForGame(settings.gameDir, "", &gameDir, &error))
        PathForGame(settings.virtualSd, kUserBelow, &virtualSd, &error);
    if (!error.empty()) {
        Say(error, true);
        return false;
    }

    log.Clear();
    ended = m_asked = m_killed = false;
    const std::vector<std::string> args = BuildArguments(settings, gameDir, virtualSd);
    log.AddOwn(Level::Info, "Starting " + QuoteForWindows([&] {
                   std::vector<std::string> parts(1, FromPath(ToPath(m_gameExe).filename()));
                   parts.insert(parts.end(), args.begin(), args.end());
                   return parts;
               }()));
    // the thread that reads keeps these, not this App
    const auto incoming = std::make_shared<Incoming>();
    const std::function<void()> wake = m_wake;
    GameProcess::Events events;
    events.output = [incoming, wake](const char *data, size_t size) {
        std::unique_lock<std::mutex> lock(incoming->mutex);
        incoming->bytes.append(data, size);
        if (!incoming->woken) {
            incoming->woken = true;
            lock.unlock();
            wake();
        }
    };
    events.ended = [incoming, wake](unsigned code) {
        {
            std::lock_guard<std::mutex> lock(incoming->mutex);
            incoming->ended = true;
            incoming->code = code;
        }
        wake();
    };
    m_game.reset(new GameProcess);
    if (!m_game->Start(m_gameExe, args, m_folder, std::move(events), &error)) {
        log.AddOwn(Level::Error, error);
        Say(error, true);
        return false;
    }
    m_incoming = incoming;
    m_live = true;
    Say("The game is running (process " + std::to_string(m_game->GetId()) + ")");
    return true;
}

void App::Stop()
{
    if (!IsRunning())
        return;
    if (!m_asked)
        m_askedAt = std::chrono::steady_clock::now();
    m_asked = true;
    Say(m_game->AskToClose() ? "Asked the game to close" : "The game has no window yet, so it can't be asked to close");
}

bool App::CanForce() const
{
    return IsRunning() && m_asked && std::chrono::steady_clock::now() - m_askedAt > kForceAfter;
}

void App::ForceStop()
{
    if (!IsRunning())
        return;
    m_killed = true;
    m_game->Kill();
}

bool App::Pump()
{
    bool news = false;
    if (m_live) {
        std::string bytes;
        bool over;
        unsigned code;
        {
            std::lock_guard<std::mutex> lock(m_incoming->mutex);
            bytes.swap(m_incoming->bytes);
            m_incoming->woken = false;
            over = m_incoming->ended;
            code = m_incoming->code;
        }
        news = !bytes.empty() || over;
        log.Add(bytes.data(), bytes.size());
        if (over) {
            log.Finish();
            end = DescribeEnd(log, code, m_asked, m_killed);
            ended = true;
            m_live = false;
            log.AddOwn(end.IsBad() ? Level::Error : Level::Info, end.title + (end.detail.empty() ? "" : ". " + end.detail));
            Say(end.title, end.IsBad());
            Refresh();
        }
    }
    if (m_unsaved && std::chrono::steady_clock::now() - m_changed > kSaveAfter)
        SaveNow();
    return news;
}

void App::SaveNow()
{
    if (!m_unsaved)
        return;
    m_unsaved = false;
    std::string error;
    if (!SaveSettings(m_file, m_folder, settings, &error))
        Say(error, true);
}

std::string App::GetCommandLine() const
{
    std::vector<std::string> parts(1, FromPath(ToPath(m_gameExe).filename()));
    for (const std::string &arg : BuildArguments(settings, settings.gameDir, settings.virtualSd))
        parts.push_back(arg);
    return QuoteForWindows(parts);
}

std::string App::GetFolder(const char *name) const
{
    const std::string carlnx = CarlNXFolder(settings.virtualSd);
    return *name ? Join(carlnx, name) : carlnx;
}

void App::Open(const char *name)
{
    std::string error;
    const std::string folder = GetFolder(name);
    if (!MakeFolders(folder, &error))
        Say(error, true);
    else if (!OpenFolder(folder))
        Say("Can't open " + folder, true);
}

void App::SetMod(const Mod &mod, bool on)
{
    if (IsRunning()) {
        Say("Close the game before turning a mod on or off", true);
        return;
    }
    std::string folder, error;
    if (SetModOn(settings.virtualSd, mod, on, &folder, &error))
        Say(mod.name + (on ? " is on" : " is off") + " (its folder is " + folder + ")");
    else
        Say(error, true);
    Refresh();
}

void App::ImportNro(const std::string &from)
{
    std::string error;
    if (studio::ImportNro(from, settings.virtualSd, &nro, &error))
        Say("gta_sa.nro " + nro.version + " is on the virtual SD");
    else
        Say(error, true);
    m_nroKey.clear();
    Refresh();
}

void App::SetGameDir(const std::string &path)
{
    settings.gameDir = path.empty() ? "" : AbsolutePath(path, m_folder);
    Changed();
    Refresh();
}

void App::SetVirtualSd(const std::string &path)
{
    settings.virtualSd = path.empty() ? DefaultVirtualSd() : AbsolutePath(path, m_folder);
    Changed();
    Refresh();
}

}  // namespace studio
