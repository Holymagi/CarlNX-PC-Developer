// carlnx_dev.exe's command line (platform/pc_dev/pc_cli.cpp): docs/CONCEPT.md's section 5, option by option.
#include "../platform/pc_dev/pc_cli.h"
#include "../platform/pc_dev/pc_vfs.h"

#include <stdio.h>
#include <string.h>

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static std::string error;
static std::string left;  // the arguments not taken

// `line` split at '|'
static bool Parse(const char *line, PortPcOptions *options)
{
    static char text[512];
    char *argv[32];
    int argc = 1;
    argv[0] = (char *)"carlnx_dev";
    snprintf(text, sizeof(text), "%s", line);
    for (char *part = strtok(text, "|"); part; part = strtok(NULL, "|"))
        argv[argc++] = part;
    argv[argc] = NULL;
    *options = PortPcOptions();
    error.clear();
    const bool good = PortPcParseOptions(&argc, argv, options, &error);
    left.clear();
    for (int i = 1; good && i < argc; i++)
        left += (i > 1 ? "|" : "") + std::string(argv[i]);
    if (good)
        CHECK(argv[argc] == NULL);
    return good;
}

int main()
{
    PortPcOptions o;
    CHECK(Parse("", &o) && o.gameDir.empty() && o.virtualSd.empty() && o.caseAudit == CASE_AUDIT_OFF && !o.caseStrict &&
          !o.logStdout && o.widescreen == -1 && !o.fullScreen && PortPcOptionsNotActive(o).empty());
    // the document's own examples
    CHECK(Parse("--game-dir=D:\\Games\\GTASA_v1.0|--virtual-sd=.\\virtual_sd|--profile=handheld|--streaming-mb=128|"
                "--fps-limit=60|--widescreen=1|--debug-menu|--inspect-txd|--case-audit|--case-strict|--log-stdout", &o));
    CHECK(o.gameDir == "D:\\Games\\GTASA_v1.0" && o.virtualSd == ".\\virtual_sd" && o.profile == PC_PROFILE_HANDHELD &&
          o.streamingMb == 128 && o.fpsLimit == 60 && o.widescreen == 1 && o.debugMenu && o.inspectTxd &&
          o.caseAudit == CASE_AUDIT_ON && o.caseStrict && o.logStdout && left.empty() && o.unknown.empty());
    CHECK(PortPcOptionsNotActive(o).empty());
    // a space for '=', folders with spaces and '=', the last one counts, --data
    CHECK(Parse("--game-dir|C:\\My Games\\a=b|--profile|docked|--fps-limit=30|--fps-limit=60", &o) &&
          o.gameDir == "C:\\My Games\\a=b" && o.profile == PC_PROFILE_DOCKED && o.fpsLimit == 60);
    CHECK(Parse("--data=E:\\GTA", &o) && o.gameDir == "E:\\GTA");
    CHECK(Parse("--case-audit=full", &o) && o.caseAudit == CASE_AUDIT_FULL && !o.caseStrict);
    CHECK(Parse("--case-audit|full", &o) && o.caseAudit == CASE_AUDIT_ON && left == "full");
    CHECK(Parse("--case-strict", &o) && o.caseAudit == CASE_AUDIT_ON && o.caseStrict);  // strict has the audit's lines
    CHECK(Parse("--case-audit=full|--case-strict", &o) && o.caseAudit == CASE_AUDIT_FULL && o.caseStrict);
    CHECK(!o.noMods && Parse("--no-mods|--log-stdout", &o) && o.noMods && o.logStdout);
    CHECK(!o.fullScreen && Parse("--fullscreen|--profile=docked", &o) && o.fullScreen && o.profile == PC_PROFILE_DOCKED && left.empty());
    // what it doesn't know stays, and is named
    CHECK(Parse("--new-thing=1|file|--log-stdout|--diagnose", &o) && o.logStdout &&
          left == "--new-thing=1|file|--diagnose" && o.unknown == "--new-thing --diagnose");
    // bad values
    const char *const bad[] = {"--game-dir", "--game-dir=", "--game-dir|--log-stdout", "--virtual-sd=", "--profile=tv",
                               "--profile", "--streaming-mb=49", "--streaming-mb=257", "--streaming-mb=128x",
                               "--streaming-mb=-128", "--streaming-mb=99999999999999", "--fps-limit=45",
                               "--widescreen=2", "--widescreen=", "--case-audit=all", "--case-audit=", "--debug-menu=1",
                               "--log-stdout=0", "--no-mods=1", "--fullscreen=1"};
    for (unsigned i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        const std::string name = std::string(bad[i]).substr(0, strcspn(bad[i], "=|"));
        if (Parse(bad[i], &o) || error.compare(0, name.size() + 7, name + " takes ") != 0) {
            fprintf(stderr, "taken, or no reason given: %s (%s)\n", bad[i], error.c_str());
            failures++;
        }
    }
    if (failures) {
        fprintf(stderr, "pc_dev_cli: %d failed\n", failures);
        return 1;
    }
    printf("pc_dev_cli: ok\n");
    return 0;
}
