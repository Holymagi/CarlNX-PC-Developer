// CarlNX Dev Studio: what is in the game's folder and on the virtual SD. Everything here only reads, but SetModOn.
#pragma once

#include <map>
#include <string>
#include <vector>

namespace studio {

// where the game keeps things on the virtual SD (sdmc:/switch/CarlNX)
std::string CarlNXFolder(const std::string &virtualSd);

struct GameCheck
{
    std::vector<std::string> missing;   // needed: the game isn't started without them
    std::vector<std::string> warnings;  // it is, with these said
    bool chosen = false, folder = false;
    unsigned long long exeSize = 0;

    bool IsReady() const { return folder && missing.empty(); }
};

GameCheck CheckGame(const std::string &gameDir);

// a whole archive in a mod, read in place of the game's of that name
struct Archive
{
    std::string shown;  // below the mod's folder
    std::string name;   // "gta3.img"
    unsigned files = 0;
    unsigned moved = 0;  // files that aren't where the list's order puts them: it needs a rebuild for the Switch
    std::string why;     // why it isn't used; empty if it is
};

// A mod as the engine takes it (docs/pc-dev-guards.md): a folder in modloader, off if its name starts with a dot
struct Mod
{
    std::string folder;  // its name on the disk
    std::string name;    // without the dot
    bool on = true;
    std::map<std::string, unsigned> types;  // "txd": 3; only the types the engine reads
    unsigned files = 0, others = 0, asi = 0, scripts = 0;
    unsigned long long bytes = 0;
    std::vector<std::string> heavy;  // over 8 MB: not a whole archive, but the files in it
    std::vector<Archive> archives;
};

struct Script
{
    std::string name;
    unsigned long long bytes = 0;
    bool runs = true;  // .cs; not .asi or .cleo
};

struct SdScan
{
    std::vector<Mod> mods;        // in the engine's order: the last one wins
    unsigned looseFiles = 0;      // mod files straight in modloader
    std::vector<Script> scripts;
    std::vector<std::string> saves;

    unsigned CountOn() const;
    unsigned CountScripts() const;
};

SdScan ScanSd(const std::string &virtualSd);
std::string DescribeTypes(const Mod &mod);  // "3 .txd, 2 .dff"
std::string DescribeBytes(unsigned long long bytes);

// by renaming the folder: ".Pack" is off. `folder` gets the new name
bool SetModOn(const std::string &virtualSd, const Mod &mod, bool on, std::string *folder, std::string *error);

}  // namespace studio
