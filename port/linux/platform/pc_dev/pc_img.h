// CarlNX PC Developer: a .img archive's directory, for the modloader folder (pc_mods.cpp) and the launcher
// (port/devstudio). San Andreas' kind: "VER2", the number of files, and 32 bytes for each. Only that is read, a few
// hundred KB of an archive of any size, and nothing is kept open here.
#pragma once

#include <stdio.h>
#include <string>
#include <vector>

#define PC_IMG_SECTOR 2048
#define PC_IMG_NAME 24  // with the 0 at its end

struct PortPcImgFile
{
    std::string name;  // as the archive has it
    unsigned sector, sectors;

    unsigned long long Bytes() const { return (unsigned long long)sectors * PC_IMG_SECTOR; }
};

// From the start of `file`, whose size may be over 4 GB. False, with why in `error`, for one the game can't use: another
// kind, cut short, or with a file that isn't all in it. `files` then has those that could be read
bool PortPcImgRead(FILE *file, std::vector<PortPcImgFile> *files, std::string *error);
// How many files don't begin where the one before in the list ends. The clean game's archives have none; a tool that
// changes an archive without rebuilding it leaves some. The PC Developer reads them right, but the Switch's game and the
// PC's own read files that are next to each other in the list together, and take the wrong data for the second
unsigned PortPcImgCountMoved(const std::vector<PortPcImgFile> &files);
