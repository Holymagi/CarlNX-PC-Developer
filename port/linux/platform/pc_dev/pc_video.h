// CarlNX PC Developer: which GL the game may start on, and --profile's screen (docs/CONCEPT.md, section 5). No Win32
// and no SDL here: window_sdl2.cpp and osw_linux.cpp ask.
#pragma once

// GL_RENDERER is ANGLE's on Direct3D 11, the one GL ES the PC build is checked on
bool PortPcIsAngleD3D11(const char *renderer);
// the GPU's name out of ANGLE's GL_RENDERER: "ANGLE (Intel, Intel(R) UHD Graphics (0x000046A3) Direct3D11 vs_5_0
// ps_5_0, D3D11)" gives "Intel UHD Graphics"
void PortPcGpuNameOf(const char *renderer, char *out, unsigned size);
// the context's GL_RENDERER, for PortPcGpuName
void PortPcSetRenderer(const char *renderer);

// --profile's size, the Switch's in the hand or in the dock. False without --profile
bool PortPcProfileSize(int *width, int *height);
enum PortPcWindow {
    PC_WINDOW_FRAMED,      // a normal window with that much inside
    PC_WINDOW_BORDERLESS,  // a window of that size and nothing round it
    PC_WINDOW_FULL_SCREEN  // the whole desktop, the picture scaled to it (1:1 on a desktop of the same size)
};
// the window for the profile on a desktop of this size
PortPcWindow PortPcProfileWindow(int desktopWidth, int desktopHeight);

// Borderless full screen, by --fullscreen, Alt+Enter or F11. Only the window changes: the game's size stays the
// profile's, and the renderer scales the picture to the window
enum PortPcFullScreen { PC_FULL_SCREEN_NOT_ASKED, PC_FULL_SCREEN_ON, PC_FULL_SCREEN_OFF };
// the window for what was asked; `normal` is the one without it. Out of a full screen that is the normal one, it's a
// framed window
PortPcWindow PortPcWindowAsked(PortPcFullScreen asked, PortPcWindow normal);
// the framed window's inside in that case: the game's size, or less, in its aspect, where the desktop's free part has no
// room for it and the frame
void PortPcFitWindow(int gameWidth, int gameHeight, int roomWidth, int roomHeight, int *width, int *height);

extern "C" {
// the Debug Menu's header (CarlNXDebugMenu.cpp)
const char *PortPcProfileName(void);
void PortPcGpuName(char *out, unsigned size);
}
