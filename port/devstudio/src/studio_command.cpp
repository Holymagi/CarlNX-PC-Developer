#include "studio_command.h"

namespace studio {

std::vector<std::string> BuildArguments(const Settings &s, const std::string &gameDir, const std::string &virtualSd)
{
    std::vector<std::string> args;
    args.push_back("--game-dir=" + gameDir);
    args.push_back("--virtual-sd=" + virtualSd);
    args.push_back(s.profile == Profile::Docked ? "--profile=docked" : "--profile=handheld");
    args.push_back("--fps-limit=" + std::to_string(s.fpsLimit));
    args.push_back("--streaming-mb=" + std::to_string(s.streamingMb));
    args.push_back(s.widescreen ? "--widescreen=1" : "--widescreen=0");
    if (s.fullScreen)
        args.push_back("--fullscreen");
    if (s.debugMenu)
        args.push_back("--debug-menu");
    if (s.inspectTxd)
        args.push_back("--inspect-txd");
    if (s.caseAudit != CaseAudit::Off)
        args.push_back(s.caseAudit == CaseAudit::Full ? "--case-audit=full" : "--case-audit");
    if (s.caseStrict)
        args.push_back("--case-strict");
    if (!s.mods)
        args.push_back("--no-mods");
    for (const std::string &extra : SplitOptions(s.extraOptions))
        args.push_back(extra);
    // last, and always: the console and the crash report are made of it
    args.push_back("--log-stdout");
    return args;
}

std::vector<std::string> SplitOptions(const std::string &text)
{
    std::vector<std::string> parts;
    std::string part;
    bool quoted = false, any = false;
    for (const char c : text) {
        if (c == '"') {
            quoted = !quoted;
            any = true;
        } else if (!quoted && (c == ' ' || c == '\t')) {
            if (any)
                parts.push_back(part);
            part.clear();
            any = false;
        } else {
            part += c;
            any = true;
        }
    }
    if (any)
        parts.push_back(part);
    return parts;
}

std::string QuoteForWindows(const std::vector<std::string> &parts)
{
    std::string line;
    for (const std::string &part : parts) {
        if (!line.empty())
            line += ' ';
        if (!part.empty() && part.find_first_of(" \t\"") == std::string::npos) {
            line += part;
            continue;
        }
        // backslashes count only before a quote, where each is doubled
        line += '"';
        size_t slashes = 0;
        for (const char c : part) {
            if (c == '\\') {
                slashes++;
                continue;
            }
            line.append(c == '"' ? slashes * 2 + 1 : slashes, '\\');
            slashes = 0;
            line += c;
        }
        line.append(slashes * 2, '\\');
        line += '"';
    }
    return line;
}

}  // namespace studio
