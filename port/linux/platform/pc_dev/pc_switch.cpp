// CarlNX PC Developer: the PC's answers to what CarlNX's shared code asks of the console, for the Debug Menu, Freecam
// and the benchmark. Nothing here is Windows' own.
#include "pc_cli.h"

#include <stddef.h>

extern "C" {

// switch_boot.c's on the Switch: in the dock or in the hand is --profile's. Without one (CUSTOM) it's in the hand
int PortSwitchIsDocked(void) { return gPcOptions.profile == PC_PROFILE_DOCKED ? 1 : 0; }

// how often the game was left for the HOME menu or sleep: a PC has neither
unsigned PortSwitchAwayCount(void) { return 0; }

// rwmbr_os.cpp's upscaler on the Switch, always OFF here. Its shaders are GLSL ES 3.10 (textureGather), and the PC's
// context is ANGLE's on Direct3D 11 asked for as ES 2, which is ES 3.0 (docs/pc-dev-guards.md). A mode that
// settings.ini has from a Switch isn't taken, and stays in the file
int PortUpscalerMode() { return 0; }
void PortUpscalerSetMode(int) {}
int PortUpscalerNext(int, int) { return 0; }
const char *PortUpscalerName(int) { return "OFF"; }
int PortUpscalerPreset() { return 0; }
void PortUpscalerSetPreset(int) {}
int PortUpscalerNextPreset(int) { return 0; }
const char *PortUpscalerPresetName() { return NULL; }
const char *PortUpscalerDescription() { return "OFF"; }

}
