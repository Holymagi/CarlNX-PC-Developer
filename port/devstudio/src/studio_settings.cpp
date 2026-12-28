#include "studio_settings.h"
#include "studio_files.h"

#include <cstdlib>

namespace studio {
namespace {

std::string Trim(const std::string &text)
{
    const size_t first = text.find_first_not_of(" \t\r\n");
    return first == std::string::npos ? "" : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
}

void Bool(const std::string &value, bool *to)
{
    if (value == "0" || value == "1")
        *to = value == "1";
}

void Number(const std::string &value, int least, int most, int *to)
{
    char *end;
    const long number = strtol(value.c_str(), &end, 10);
    if (!value.empty() && !*end && number >= least && number <= most)
        *to = (int)number;
}

}  // namespace

Settings ParseSettings(const std::string &text, const std::string &base)
{
    Settings s;
    for (size_t at = text.compare(0, 3, "\xEF\xBB\xBF") == 0 ? 3 : 0; at < text.size();) {
        const size_t end = std::min(text.find('\n', at), text.size());
        const std::string line = Trim(text.substr(at, end - at));
        at = end + 1;
        const size_t equals = line.find('=');
        if (line.empty() || line[0] == ';' || line[0] == '[' || equals == std::string::npos)
            continue;
        const std::string key = Trim(line.substr(0, equals)), value = Trim(line.substr(equals + 1));
        if (key == "SetupDone")
            Bool(value, &s.setupDone);
        else if (key == "GameDir")
            s.gameDir = value.empty() ? "" : AbsolutePath(value, base);
        else if (key == "VirtualSD")
            s.virtualSd = value.empty() ? "" : AbsolutePath(value, base);
        else if (key == "Profile")
            s.profile = value == "docked" ? Profile::Docked : Profile::Handheld;
        else if (key == "FpsLimit")
            s.fpsLimit = value == "30" ? 30 : 60;
        else if (key == "StreamingMB")
            Number(value, kStreamingMin, kStreamingMax, &s.streamingMb);
        else if (key == "Widescreen")
            Bool(value, &s.widescreen);
        else if (key == "Fullscreen")
            Bool(value, &s.fullScreen);
        else if (key == "DebugMenu")
            Bool(value, &s.debugMenu);
        else if (key == "InspectTxd")
            Bool(value, &s.inspectTxd);
        else if (key == "CaseAudit")
            s.caseAudit = value == "off" ? CaseAudit::Off : value == "full" ? CaseAudit::Full : CaseAudit::On;
        else if (key == "CaseStrict")
            Bool(value, &s.caseStrict);
        else if (key == "Mods")
            Bool(value, &s.mods);
        else if (key == "ExtraOptions")
            s.extraOptions = value;
        else if (key == "WindowWidth")
            Number(value, 960, 7680, &s.windowWidth);
        else if (key == "WindowHeight")
            Number(value, 600, 4320, &s.windowHeight);
        else
            s.unknown.emplace_back(key, value);
    }
    return s;
}

std::string FormatSettings(const Settings &s, const std::string &base)
{
    std::string text = "; CarlNX Dev Studio's own settings. The game's are in the virtual SD's user folder.\r\n"
                       "[CarlNXDevStudio]\r\n";
    const auto line = [&text](const char *key, const std::string &value) { text += key + ("=" + value) + "\r\n"; };
    const auto flag = [](bool on) { return std::string(on ? "1" : "0"); };
    line("SetupDone", flag(s.setupDone));
    line("GameDir", s.gameDir);
    line("VirtualSD", RelativeInside(s.virtualSd, base));
    line("Profile", s.profile == Profile::Docked ? "docked" : "handheld");
    line("FpsLimit", std::to_string(s.fpsLimit));
    line("StreamingMB", std::to_string(s.streamingMb));
    line("Widescreen", flag(s.widescreen));
    line("Fullscreen", flag(s.fullScreen));
    line("DebugMenu", flag(s.debugMenu));
    line("InspectTxd", flag(s.inspectTxd));
    line("CaseAudit", s.caseAudit == CaseAudit::Off ? "off" : s.caseAudit == CaseAudit::Full ? "full" : "on");
    line("CaseStrict", flag(s.caseStrict));
    line("Mods", flag(s.mods));
    line("ExtraOptions", s.extraOptions);
    line("WindowWidth", std::to_string(s.windowWidth));
    line("WindowHeight", std::to_string(s.windowHeight));
    for (const auto &other : s.unknown)
        line(other.first.c_str(), other.second);
    return text;
}

bool LoadSettings(const std::string &file, const std::string &base, Settings *settings)
{
    std::string text;
    if (!ReadWholeFile(file, &text))
        return false;
    *settings = ParseSettings(text, base);
    return true;
}

bool SaveSettings(const std::string &file, const std::string &base, const Settings &settings, std::string *error)
{
    return WriteWholeFile(file, FormatSettings(settings, base), error);
}

}  // namespace studio
