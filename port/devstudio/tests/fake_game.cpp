// A stand-in for carlnx_dev.exe: it takes the command line with the engine's own parser (pc_cli.cpp), says what it got
// in the log's form, and then ends in the way --fake asks for.
#include "../../linux/platform/pc_dev/pc_cli.h"

#include <fcntl.h>
#include <io.h>
#include <windows.h>

#include <cstdio>
#include <cstring>
#include <string>

int main(int argc, char **argv)
{
    _setmode(1, _O_BINARY);
    std::string error;
    if (!PortPcParseOptions(&argc, argv, &gPcOptions, &error)) {
        fprintf(stderr, "[ERROR] carlnx_dev: %s\n", error.c_str());
        return 2;
    }
    const PortPcOptions &o = gPcOptions;
    printf("[00:00.000] [INFO] [Boot] game=%s|sd=%s|profile=%d|fps=%d|mb=%d|wide=%d|debug=%d|inspect=%d|audit=%d|strict=%d|"
           "nomods=%d|full=%d|stdout=%d|unknown=%s\n",
           o.gameDir.c_str(), o.virtualSd.c_str(), o.profile, o.fpsLimit, o.streamingMb, o.widescreen, o.debugMenu,
           o.inspectTxd, o.caseAudit, o.caseStrict, o.noMods, o.fullScreen, o.logStdout, o.unknown.c_str());
    for (int i = 1; i < argc; i++)
        printf("[00:00.000] [INFO] [Boot] left=%s\n", argv[i]);
    char folder[1024];
    GetCurrentDirectoryA(sizeof(folder), folder);
    printf("[00:00.000] [INFO] [Boot] cwd=%s console=%d\n", folder, GetConsoleWindow() != NULL);
    fflush(stdout);
    const char *mode = "";
    for (int i = 1; i < argc; i++)
        if (!strncmp(argv[i], "--fake=", 7))
            mode = argv[i] + 7;
    if (!strcmp(mode, "crash")) {
        printf("[00:01.000] [INFO] [Mods] taxi.dff (in the archives) <- Pack/taxi.dff\n"
               "[00:01.001] [FATAL] [CRASH] exception 0xc0000005 (reading 0x10) on thread 1, callers first to last:\n"
               "[00:01.002] [FATAL]   carlnx_dev.exe+0x20bb (image 0x1400020bb)\n");
        fflush(stdout);
        SetErrorMode(SEM_NOGPFAULTERRORBOX);
        *(volatile int *)0x10 = 1;
    } else if (!strcmp(mode, "flood")) {
        for (int i = 0; i < 300000; i++)
            printf("[00:02.000] [%s] [Inspect] line %d of the flood\n", i % 100 ? "INFO" : "WARN", i);
    } else if (!strcmp(mode, "skin")) {
        printf("[00:02.000] [INFO] [Inspect] bmost.txd: 5 texture(s), 2390 KB, ped bmost (ID 15)\n"
               "[00:02.001] [INFO] [Inspect] DFF bmost.dff: ped, ID 15, 2490 KB, bmost.txd, 31541 vertices, 44987 triangles, "
               "32 bones, largest mesh 1233 KB, from modloader/Skins/bmost.dff\n"
               "[00:02.002] [WARN] [Inspect] bmost.dff: 31541 vertices and 44987 triangles, a lot for the Switch (the clean "
               "game's largest skin has 2089 and 2704)\n"
               "[00:02.003] [WARN] [Inspect] bmost.dff: a mesh of 1233 KB, over the render queue's 1024 KB: the queue grows "
               "for it, and CarlNX before v0.6.0 crashes\n"
               "[00:02.004] [WARN] [Inspect] bmost.dff: its meshes take 3491 KB where 1233 KB would do: sort the vertices by "
               "material\n"
               "[00:02.005] [WARN] [RenderQueue] grown from 1048576 to 1245184 bytes for a 1143824 byte command (model "
               "bmost, ID 15)\n");
    } else if (!strcmp(mode, "cut")) {
        printf("[00:03.000] [ERROR] [VirtualFS] a line with no end");
        fflush(stdout);
        TerminateProcess(GetCurrentProcess(), 7);
    } else if (!strcmp(mode, "nostart")) {
        fprintf(stderr, "[ERROR] carlnx_dev: X:\\none isn't the game's folder\n");
        return 1;
    } else if (!strcmp(mode, "wait")) {
        Sleep(30000);
    } else if (!strcmp(mode, "window")) {
        // a window whose X ends it, as the game's does
        WNDCLASSA type = {};
        type.lpfnWndProc = [](HWND window, UINT message, WPARAM a, LPARAM b) -> LRESULT {
            if (message == WM_CLOSE) {
                PostQuitMessage(0);
                return 0;
            }
            return DefWindowProcA(window, message, a, b);
        };
        type.lpszClassName = "FakeGame";
        RegisterClassA(&type);
        CreateWindowA("FakeGame", "FakeGame", WS_POPUP | WS_VISIBLE, 0, 0, 1, 1, NULL, NULL, NULL, NULL);
        printf("[00:00.100] [INFO] [State] window\n");
        fflush(stdout);
        MSG message;
        while (GetMessageA(&message, NULL, 0, 0) > 0)
            DispatchMessageA(&message);
        printf("[00:00.200] [INFO] [Lifecycle] Log flushed and closed cleanly.\n");
    }
    return 0;
}
