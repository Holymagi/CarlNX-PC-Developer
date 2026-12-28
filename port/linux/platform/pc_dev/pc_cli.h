// CarlNX PC Developer: carlnx_dev.exe's command line (docs/CONCEPT.md, section 5). CarlNXDevStudio.exe starts the game
// with it; it works from a terminal just the same.
#pragma once

#include <string>

enum PortPcProfile
{
    PC_PROFILE_NONE = 0,
    PC_PROFILE_HANDHELD,  // 1280x720, touch by the mouse
    PC_PROFILE_DOCKED,    // 1920x1080
};

struct PortPcOptions
{
    std::string gameDir;    // --game-dir=<folder> or --data; empty: not given
    std::string virtualSd;  // --virtual-sd=<folder>; empty: PortPcDefaultVirtualSd (pc_paths.cpp)
    int caseAudit;          // --case-audit[=full]: PortPcCaseAudit (pc_vfs.h)
    bool caseStrict;        // --case-strict: with the audit on
    bool logStdout;         // --log-stdout

    // the target (pc_video.h, pc_game.h, Frontend_PC.cpp)
    int profile;      // --profile=handheld|docked: PortPcProfile
    int streamingMb;  // --streaming-mb=50..256; 0: not given
    int fpsLimit;     // --fps-limit=30|60; 0: not given
    int widescreen;   // --widescreen=0|1; -1: not given
    bool fullScreen;  // --fullscreen: Alt+Enter's, from the start (pc_video.h)
    bool debugMenu;   // --debug-menu
    bool inspectTxd;  // --inspect-txd (pc_inspect.h)
    bool noMods;      // --no-mods: neither modloader nor cleo (pc_mods.h, pc_cleo.h)

    std::string unknown;  // the options it doesn't know, for a warning; they stay in argv

    PortPcOptions();
};

// this start's
extern PortPcOptions gPcOptions;

// Takes the options out of argv ("--name=value" or "--name value"; the last one counts). False, with what's wrong in
// `error`, for a value that isn't one
bool PortPcParseOptions(int *argc, char **argv, PortPcOptions *options, std::string *error);
// the options kept for later that were given, as "--profile=handheld --debug-menu"; empty if none
std::string PortPcOptionsNotActive(const PortPcOptions &options);
