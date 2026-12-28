// CarlNX Dev Studio: what the launcher remembers, in CarlNXDevStudio.ini next to it. Nothing here is the game's: its
// own settings (gta_sa.set, settings.ini) stay the game's to write. All paths and texts are UTF-8.
#pragma once

#include <string>
#include <utility>
#include <vector>

namespace studio {

enum class Profile { Handheld, Docked };
enum class CaseAudit { Off, On, Full };

const int kStreamingMin = 50, kStreamingMax = 256, kStreamingSwitch = 128;  // --streaming-mb's

struct Settings
{
    bool setupDone = false;
    std::string gameDir;    // absolute, or empty
    std::string virtualSd;  // absolute; in the file relative to the launcher's folder when it is inside it

    Profile profile = Profile::Handheld;
    int fpsLimit = 60;
    int streamingMb = kStreamingSwitch;
    bool widescreen = true;
    bool fullScreen = false;  // --fullscreen
    bool debugMenu = true;
    bool inspectTxd = false;
    CaseAudit caseAudit = CaseAudit::On;
    bool caseStrict = false;
    bool mods = true;          // off: --no-mods
    std::string extraOptions;  // given to the game as they are: the options of an engine newer than this launcher

    int windowWidth = 1345, windowHeight = 757;

    // lines of the file this version doesn't know, kept for the one that does
    std::vector<std::pair<std::string, std::string>> unknown;
};

// `base` is the launcher's folder. A value that isn't one leaves the default
Settings ParseSettings(const std::string &text, const std::string &base);
std::string FormatSettings(const Settings &settings, const std::string &base);

// False if there is no file (first start)
bool LoadSettings(const std::string &file, const std::string &base, Settings *settings);
// written whole to a file next to it, then renamed
bool SaveSettings(const std::string &file, const std::string &base, const Settings &settings, std::string *error);

}  // namespace studio
