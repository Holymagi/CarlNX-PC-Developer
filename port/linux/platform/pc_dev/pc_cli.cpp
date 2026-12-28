// CarlNX PC Developer: the command line (pc_cli.h). Nothing here is Windows' own.
#include "pc_cli.h"
#include "pc_vfs.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

PortPcOptions gPcOptions;

PortPcOptions::PortPcOptions()
    : caseAudit(CASE_AUDIT_OFF), caseStrict(false), logStdout(false), profile(PC_PROFILE_NONE), streamingMb(0),
      fpsLimit(0), widescreen(-1), fullScreen(false), debugMenu(false), inspectTxd(false), noMods(false)
{
}

namespace {

// StreamingBudgetMB's limits in settings.ini on the Switch (settings.cpp)
const int kStreamingMinMb = 50;
const int kStreamingMaxMb = 256;

enum { NO_VALUE, NEEDS_VALUE, MAY_HAVE_VALUE };

struct Option
{
    const char *name;
    int value;
    const char *wants;  // for the error
};

const Option kOptions[] = {
    {"--game-dir", NEEDS_VALUE, "a folder"},
    {"--data", NEEDS_VALUE, "a folder"},
    {"--virtual-sd", NEEDS_VALUE, "a folder"},
    {"--profile", NEEDS_VALUE, "handheld or docked"},
    {"--streaming-mb", NEEDS_VALUE, "a whole number of MB, 50 to 256"},
    {"--fps-limit", NEEDS_VALUE, "30 or 60"},
    {"--widescreen", NEEDS_VALUE, "0 or 1"},
    {"--case-audit", MAY_HAVE_VALUE, "no value, or full"},
    {"--fullscreen", NO_VALUE, "no value"},
    {"--debug-menu", NO_VALUE, "no value"},
    {"--inspect-txd", NO_VALUE, "no value"},
    {"--case-strict", NO_VALUE, "no value"},
    {"--log-stdout", NO_VALUE, "no value"},
    {"--no-mods", NO_VALUE, "no value"},
};

// a whole number from `least` to `most`
bool Number(const char *text, int least, int most, int *value)
{
    char *end;
    if (*text < '0' || *text > '9')
        return false;
    const long number = strtol(text, &end, 10);
    if (*end || number < least || number > most)
        return false;
    *value = (int)number;
    return true;
}

bool Set(PortPcOptions *options, const char *name, const char *value)
{
    if (!strcmp(name, "--game-dir") || !strcmp(name, "--data")) {
        options->gameDir = value;
        return *value != '\0';
    }
    if (!strcmp(name, "--virtual-sd")) {
        options->virtualSd = value;
        return *value != '\0';
    }
    if (!strcmp(name, "--profile")) {
        options->profile = !strcmp(value, "handheld") ? PC_PROFILE_HANDHELD :
                           !strcmp(value, "docked") ? PC_PROFILE_DOCKED : PC_PROFILE_NONE;
        return options->profile != PC_PROFILE_NONE;
    }
    if (!strcmp(name, "--streaming-mb"))
        return Number(value, kStreamingMinMb, kStreamingMaxMb, &options->streamingMb);
    if (!strcmp(name, "--fps-limit"))
        return Number(value, 30, 60, &options->fpsLimit) && (options->fpsLimit == 30 || options->fpsLimit == 60);
    if (!strcmp(name, "--widescreen"))
        return Number(value, 0, 1, &options->widescreen);
    if (!strcmp(name, "--case-audit")) {
        options->caseAudit = value && !strcmp(value, "full") ? CASE_AUDIT_FULL : CASE_AUDIT_ON;
        return !value || options->caseAudit == CASE_AUDIT_FULL;
    }
    if (!strcmp(name, "--fullscreen"))
        options->fullScreen = true;
    else if (!strcmp(name, "--debug-menu"))
        options->debugMenu = true;
    else if (!strcmp(name, "--inspect-txd"))
        options->inspectTxd = true;
    else if (!strcmp(name, "--case-strict"))
        options->caseStrict = true;
    else if (!strcmp(name, "--log-stdout"))
        options->logStdout = true;
    else if (!strcmp(name, "--no-mods"))
        options->noMods = true;
    return true;
}

}  // namespace

bool PortPcParseOptions(int *argc, char **argv, PortPcOptions *options, std::string *error)
{
    int kept = *argc < 1 ? 0 : 1;
    for (int i = 1; i < *argc; i++) {
        const char *equals = strchr(argv[i], '=');
        const std::string name = equals ? std::string(argv[i], equals - argv[i]) : std::string(argv[i]);
        const Option *option = NULL;
        for (unsigned k = 0; k < sizeof(kOptions) / sizeof(kOptions[0]); k++)
            if (name == kOptions[k].name)
                option = &kOptions[k];
        if (!option) {
            if (name.compare(0, 2, "--") == 0)
                options->unknown += (options->unknown.empty() ? "" : " ") + name;
            argv[kept++] = argv[i];
            continue;
        }
        const char *value = equals ? equals + 1 : NULL;
        // "--name value"; another option after it isn't its value
        if (!value && option->value == NEEDS_VALUE && i + 1 < *argc && strncmp(argv[i + 1], "--", 2) != 0)
            value = argv[++i];
        if ((option->value == NEEDS_VALUE && !value) || (option->value == NO_VALUE && value) ||
            !Set(options, option->name, value)) {
            *error = name + " takes " + option->wants + (value ? std::string(", not '") + value + "'" : "");
            return false;
        }
    }
    argv[kept] = NULL;
    *argc = kept;
    if (options->caseStrict && options->caseAudit == CASE_AUDIT_OFF)
        options->caseAudit = CASE_AUDIT_ON;
    return true;
}

std::string PortPcOptionsNotActive(const PortPcOptions &options)
{
    (void)options;  // none since PR 4
    return "";
}
