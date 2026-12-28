// CarlNX PC Developer: the .cs scripts of the virtual SD's cleo folder, for trying them without a Switch. The Switch
// has a port of CLEO 5 in a plugin, which this isn't: here a script runs beside the game's own (they aren't in its list,
// so no save has them), with the game's commands and the part of CLEO 4's that doesn't depend on the 32-bit PC game.
//
// - Raw memory and x86 calls (0A8C, 0A8D, 0AA5 to 0AA8...) stop the script, with the opcode and its place in the log. So
//   does an unknown opcode, a jump out of the script and a loop without a wait. The game goes on.
// - A script's files are those of the cleo folder, however it names them (CLEO\x.ini). It has no others.
// - .asi and .cleo files are x86 code: they're named in the log and skipped.
#pragma once

#ifdef __cplusplus
extern "C" {
#endif

void PortPcCleoInit(void);                       // CTheScripts::Init's: a new game or a load starts the scripts again
void PortPcCleoProcess(unsigned milliseconds);   // CTheScripts::Process', after the game's own scripts
// what is running, for a crash's report: "" for nothing
void PortPcCleoState(char *text, unsigned size);

// pc_cleo_game.cpp's: what CLEO's commands ask the game for
int PortPcCleoKey(int virtualKey);
void PortPcCleoTextBox(const char *text);
void PortPcCleoText(char *text, unsigned milliseconds, int now);  // the game keeps the pointer, so the text must stay
void PortPcCleoBigText(char *text, unsigned milliseconds, int style);
enum
{
    PC_CLEO_GEARS,
    PC_CLEO_GEAR,
    PC_CLEO_SIREN,
    PC_CLEO_ENGINE,
    PC_CLEO_SET_ENGINE,
};
int PortPcCleoVehicle(int what, int handle, int value, int *result);  // 0 if there is no such vehicle
int PortPcCleoVehicleName(int model, char name[8]);

#ifdef __cplusplus
}
#endif
