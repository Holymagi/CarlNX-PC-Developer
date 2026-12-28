// CarlNX PC Developer: CarlNXVirtualFS, the Switch's SD card as a folder of the PC, and the check of file names' case.
//
// - "sdmc:/..." is the virtual SD's folder (--virtual-sd), so sdmc:/switch/CarlNX/user is its switch\CarlNX\user.
// - Windows finds a file in any case. A name that isn't the disk's own is a mod's mistake where the SD card or a mod
//   loader takes names as they are, so --case-audit says so and --case-strict refuses the file.
// - The game's own files are asked for in another case all the time (every one of data\gta.dat's entries), and the
//   Switch build matches those without case. They are counted, named with --case-audit=full, and never refused.
#pragma once

#include <string>

enum PortPcCaseAudit
{
    CASE_AUDIT_OFF  = 0,
    CASE_AUDIT_ON   = 1,  // each mod and user file once, the game's own as a count
    CASE_AUDIT_FULL = 2,  // each of the game's own too
};

// the card's folder, absolute, and the check
void PortPcVfsStart(const std::string &sdFolder, int audit, bool strict);
// the game's folder and the user folder, once they're known. The user folder may be outside the card ($GTASA_USER_DIR)
// and both have a second name when the path is long (PortGameUserDirectory's 8.3 one)
void PortPcVfsSetGameFolder(const std::string &folder, const std::string &gamesName = std::string());
void PortPcVfsSetUserFolder(const std::string &folder, const std::string &gamesName);

// "sdmc:/..." as the folder's path; any other path as it is
std::string PortPcVfsMap(const std::string &path);
// checks the case of a path that is about to be used: false if --case-strict refuses it
bool PortPcVfsCheck(const std::string &path);
// the same for a mod's file and the name the game has for it, which are compared without the disk: the line in the log,
// and false if --case-strict refuses it
bool PortPcVfsNote(const std::string &requested, const std::string &disk);
// what comes after the game's folder in a path below it: false for any other path
bool PortPcVfsGamePath(const std::string &path, std::string *rest);
// whether a path may be written, renamed or deleted: nothing in the game's folder may, but for the user folder and the
// card where they are inside it. A refused one is a line in the log, once
bool PortPcVfsWritable(const std::string &path);
// checks the card's own folders and settings.ini, which the port opens without the game
void PortPcVfsCheckLayout();
// the count of the game's own files, in the log; nothing if it hasn't changed since the last time
void PortPcVfsLogSummary();

// the counts, for the tests
void PortPcVfsCounts(unsigned *gameFiles, unsigned *modFiles, unsigned *refused);
