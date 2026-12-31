// CarlNX PC Developer: --profile's size and window, ANGLE's name (platform/pc_dev/pc_video.cpp), and the streaming
// pool's size and warnings (pc_game.cpp), and the console's answers (pc_switch.cpp).
#include "../platform/platform.h"
#include "../platform/pc_dev/pc_cli.h"
#include "../platform/pc_dev/pc_game.h"
#include "../platform/pc_dev/pc_video.h"

extern "C" {
int PortSwitchAppendReport(const char *name, const char *text);
int PortSwitchIsDocked(void);
unsigned PortSwitchAwayCount(void);
int PortUpscalerMode();
void PortUpscalerSetMode(int mode);
int PortUpscalerNext(int mode, int direction);
const char *PortUpscalerPresetName();
const char *PortUpscalerDescription();
}

#include <direct.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <string>

static int failures;

#define CHECK(condition)                                                                                               \
    do {                                                                                                               \
        if (!(condition)) {                                                                                            \
            fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition);                                            \
            failures++;                                                                                                \
        }                                                                                                              \
    } while (0)

static unsigned long long nowMs = 5000;
unsigned long long PortNanoseconds() { return nowMs * 1000000ull; }

// carlnx.log's lines, in place of pc_log.cpp
static std::string logged;
extern "C" void PortSwitchDiagPush(int, const char *line, unsigned size) { logged.append(line, size); }
extern "C" void PortSwitchDiagFlush(void) {}
extern "C" void PortSwitchDiagClose(void) {}
extern "C" bool PortSwitchDiagOpen(const char *, const char *) { return true; }

static int Count(const char *text)
{
    int count = 0;
    for (size_t at = 0; (at = logged.find(text, at)) != std::string::npos; at++)
        count++;
    return count;
}

static bool GpuNameIs(const char *renderer, const char *name)
{
    char out[48];
    PortPcGpuNameOf(renderer, out, sizeof(out));
    if (strcmp(out, name) != 0)
        fprintf(stderr, "%s: %s\n", renderer, out);
    return strcmp(out, name) == 0;
}

static void Angle()
{
    const char intel[] = "ANGLE (Intel, Intel(R) UHD Graphics (0x000046A3) Direct3D11 vs_5_0 ps_5_0, D3D11)";
    const char nvidia[] = "ANGLE (NVIDIA, NVIDIA GeForce RTX 2050 (0x000025AD) Direct3D11 vs_5_0 ps_5_0, D3D11-31.0)";
    CHECK(PortPcIsAngleD3D11(intel) && PortPcIsAngleD3D11(nvidia));
    CHECK(!PortPcIsAngleD3D11(NULL) && !PortPcIsAngleD3D11(""));
    CHECK(!PortPcIsAngleD3D11("Intel(R) UHD Graphics"));
    CHECK(!PortPcIsAngleD3D11("NVIDIA GeForce RTX 2050/PCIe/SSE2"));
    CHECK(!PortPcIsAngleD3D11("ANGLE (Intel, Intel(R) UHD Graphics Direct3D9Ex vs_3_0 ps_3_0, D3D9)"));
    CHECK(!PortPcIsAngleD3D11("ANGLE (NVIDIA Corporation, NVIDIA GeForce RTX 2050/PCIe/SSE2, OpenGL 4.6.0)"));
    CHECK(!PortPcIsAngleD3D11("ANGLE (NVIDIA, Vulkan 1.3.0 (NVIDIA GeForce RTX 2050 (0x000025AD)), NVIDIA)"));
    CHECK(GpuNameIs(intel, "Intel UHD Graphics") && GpuNameIs(nvidia, "NVIDIA GeForce RTX 2050"));
    CHECK(GpuNameIs("Mesa DRI Intel", "Mesa DRI Intel") && GpuNameIs(NULL, "?") && GpuNameIs("", "?"));
    CHECK(GpuNameIs("ANGLE (x", "x"));  // cut short: no crash
    char gpu[48];
    PortPcSetRenderer(intel);
    PortPcGpuName(gpu, sizeof(gpu));
    CHECK(!strcmp(gpu, "Intel UHD Graphics"));
}

static void Profiles()
{
    int width = 7, height = 7;
    gPcOptions = PortPcOptions();
    CHECK(!PortPcProfileSize(&width, &height) && width == 7 && !strcmp(PortPcProfileName(), "CUSTOM") && !PortSwitchIsDocked());
    gPcOptions.profile = PC_PROFILE_HANDHELD;
    CHECK(PortPcProfileSize(&width, &height) && width == 1280 && height == 720);
    CHECK(!strcmp(PortPcProfileName(), "HANDHELD") && PortSwitchIsDocked() == 0);
    CHECK(PortPcProfileWindow(1920, 1080) == PC_WINDOW_FRAMED && PortPcProfileWindow(1366, 768) == PC_WINDOW_FRAMED);
    CHECK(PortPcProfileWindow(1280, 720) == PC_WINDOW_FULL_SCREEN);
    gPcOptions.profile = PC_PROFILE_DOCKED;
    CHECK(PortPcProfileSize(&width, &height) && width == 1920 && height == 1080);
    CHECK(!strcmp(PortPcProfileName(), "DOCKED") && PortSwitchIsDocked() == 1);
    CHECK(PortPcProfileWindow(1920, 1080) == PC_WINDOW_FULL_SCREEN);  // 1:1
    CHECK(PortPcProfileWindow(1366, 768) == PC_WINDOW_FULL_SCREEN);   // scaled
    CHECK(PortPcProfileWindow(1920, 1200) == PC_WINDOW_FULL_SCREEN);  // 1:1, bars above and below
    CHECK(PortPcProfileWindow(2560, 1440) == PC_WINDOW_BORDERLESS);
    CHECK(PortSwitchAwayCount() == 0);
    PortUpscalerSetMode(3);  // from a Switch's settings.ini
    CHECK(PortUpscalerMode() == 0 && PortUpscalerNext(0, 1) == 0 && !PortUpscalerPresetName());
    CHECK(!strcmp(PortUpscalerDescription(), "OFF"));
}

static bool Fits(int gameWidth, int gameHeight, int roomWidth, int roomHeight, int width, int height)
{
    int w = 0, h = 0;
    PortPcFitWindow(gameWidth, gameHeight, roomWidth, roomHeight, &w, &h);
    if (w != width || h != height)
        fprintf(stderr, "%dx%d in %dx%d: %dx%d\n", gameWidth, gameHeight, roomWidth, roomHeight, w, h);
    return w == width && h == height;
}

// Alt+Enter: the whole desktop, and back to the window there was, or to a framed one where that was the whole desktop
static void FullScreen()
{
    const PortPcWindow all[] = {PC_WINDOW_FRAMED, PC_WINDOW_BORDERLESS, PC_WINDOW_FULL_SCREEN};
    for (int i = 0; i < 3; i++) {
        CHECK(PortPcWindowAsked(PC_FULL_SCREEN_NOT_ASKED, all[i]) == all[i]);
        CHECK(PortPcWindowAsked(PC_FULL_SCREEN_ON, all[i]) == PC_WINDOW_FULL_SCREEN);
    }
    CHECK(PortPcWindowAsked(PC_FULL_SCREEN_OFF, PC_WINDOW_FRAMED) == PC_WINDOW_FRAMED);
    CHECK(PortPcWindowAsked(PC_FULL_SCREEN_OFF, PC_WINDOW_BORDERLESS) == PC_WINDOW_BORDERLESS);
    CHECK(PortPcWindowAsked(PC_FULL_SCREEN_OFF, PC_WINDOW_FULL_SCREEN) == PC_WINDOW_FRAMED);
    CHECK(Fits(1280, 720, 1920, 1040, 1280, 720) && Fits(1920, 1080, 2560, 1400, 1920, 1080));
    CHECK(Fits(1920, 1080, 1920, 1040, 1664, 936));   // docked on a desktop of the same size, with a taskbar
    CHECK(Fits(1920, 1080, 1080, 1880, 972, 546));    // a desktop on its side
    CHECK(Fits(1280, 720, 1280, 680, 1088, 612));
    CHECK(Fits(1920, 1080, 0, 0, 1920, 1080) && Fits(0, 0, 1920, 1040, 0, 0));  // not known: as it is
}

static void Pool()
{
    const long long MB = 1024 * 1024;
    typedef PortPcPoolWatch W;
    W watch;
    // said once past 90 %, and again only after less than 75 %
    CHECK(watch.Note(0, 128 * MB, false, 0) == W::NOTHING && watch.Note(115 * MB, 128 * MB, false, 0) == W::NOTHING);
    CHECK(watch.Note(116 * MB, 128 * MB, false, 1) == W::NEAR_LIMIT);
    CHECK(watch.Note(127 * MB, 128 * MB, false, 2) == W::NOTHING);
    CHECK(watch.Note(96 * MB, 128 * MB, false, 3) == W::NOTHING && watch.Note(120 * MB, 128 * MB, false, 4) == W::NOTHING);
    CHECK(watch.Note(95 * MB, 128 * MB, false, 5) == W::NOTHING);
    CHECK(watch.Note(120 * MB, 128 * MB, false, 6) == W::NEAR_LIMIT);
    // over it, with nothing left: every ten seconds at most, from the first on
    CHECK(watch.Note(128 * MB, 128 * MB, true, 7) == W::NOTHING);  // it just fits
    CHECK(watch.Note(130 * MB, 128 * MB, true, 8) == W::OVER_LIMIT && watch.Times() == 1);
    CHECK(watch.Note(131 * MB, 128 * MB, true, 9) == W::NOTHING && watch.Note(131 * MB, 128 * MB, true, 10007) == W::NOTHING);
    CHECK(watch.Note(131 * MB, 128 * MB, true, 10008) == W::OVER_LIMIT && watch.Times() == 4);
    CHECK(watch.Note(131 * MB, 128 * MB, false, 10009) == W::NOTHING);  // near was said with it
    W first;
    CHECK(first.Note(300 * MB, 256 * MB, true, 0) == W::OVER_LIMIT);  // at time 0 too

    // the lines, with the largest pool (its bytes fit an int32)
    CHECK(PortPcPoolNote(240 * MB, 256 * MB, 0) == 1);
    CHECK(PortPcPoolNote(257 * MB, 256 * MB, 1) == 1);
    CHECK(PortPcPoolNote(258 * MB, 256 * MB, 1) == 0);
    nowMs += 10000;
    PortPcPoolNote(259 * MB, 256 * MB, 1);
    CHECK(Count("nearly full: 240.0 of 256 MB") == 1);
    CHECK(Count("over its limit: ") == 2 && Count("257.0 of 256 MB, and nothing more can be unloaded (1 time(s)") == 1 &&
          Count("259.0 of 256 MB, and nothing more can be unloaded (2 time(s)") == 1);
}

static void Budget()
{
    const unsigned MB = 1024 * 1024;
    CHECK(PortPcStreamingBudget() == 128 * MB && Count("budget=128MB (the default)") == 1);
    PortSettingsSetInt("GTA:San Andreas", "StreamingBudgetMB", 90);
    CHECK(PortPcStreamingBudget() == 90 * MB && Count("budget=90MB (settings.ini)") == 1);
    PortSettingsSetInt("GTA:San Andreas", "StreamingBudgetMB", 20);
    CHECK(PortPcStreamingBudget() == 50 * MB);
    PortSettingsSetInt("GTA:San Andreas", "StreamingBudgetMB", 9999);
    CHECK(PortPcStreamingBudget() == 256 * MB);
    PortSettingsSetInt("GTA:San Andreas", "StreamingBudgetMB", 0);
    CHECK(PortPcStreamingBudget() == 128 * MB);
    PortSettingsSetInt("GTA:San Andreas", "StreamingBudgetMB", 90);
    gPcOptions.streamingMb = 60;
    CHECK(PortPcStreamingBudget() == 60 * MB && Count("budget=60MB (--streaming-mb)") == 1);
}

// the benchmark's report: beside the user folder, not in it, and a second one goes after the first
static void Report()
{
    CHECK(PortSwitchAppendReport("report.txt", "one ") == 1 && PortSwitchAppendReport("report.txt", "two") == 1);
    const std::string path = std::string(PortPcVirtualSd()) + "/switch/CarlNX/report.txt";
    char text[16] = "";
    FILE *file = fopen(path.c_str(), "rb");
    CHECK(file != NULL);
    if (file) {
        fread(text, 1, sizeof(text) - 1, file);
        fclose(file);
    }
    CHECK(!strcmp(text, "one two"));
}

int main()
{
    // settings.ini in a folder of this test's own, before anything asks where the virtual SD is: the default one is the
    // developer's
    char folder[64];
    snprintf(folder, sizeof(folder), "pc_dev_play_%u", (unsigned)(clock() + time(NULL)));
    _mkdir(folder);
    gPcOptions.virtualSd = folder;
    if (!strstr(PortPcVirtualSd(), folder) || !strstr(PortUserDirectory(), folder)) {
        fprintf(stderr, "pc_dev_play: the virtual SD is %s\n", PortPcVirtualSd());
        return 1;
    }

    double process = 0, free = 0, total = 0;
    CHECK(PortPcMemory(&process, &free, &total) && process > 0.1 && free > 1 && total > free);
    CHECK(!PortPcDebugMenuEnabled());
    gPcOptions.debugMenu = true;
    CHECK(PortPcDebugMenuEnabled());
    Angle();
    Profiles();
    FullScreen();
    Pool();
    Report();

    gPcOptions = PortPcOptions();
    Budget();
    const std::string remove = std::string("rmdir /s /q ") + folder;
    system(remove.c_str());

    if (failures) {
        fprintf(stderr, "pc_dev_play: %d failed\n", failures);
        return 1;
    }
    printf("pc_dev_play: ok\n");
    return 0;
}
