// CarlNX PC Developer: the port's folders on Windows, in place of paths.cpp.
//
// - The game's folder (clean PC v1.0 files, only read): `--game-dir=<folder>` or the port's `--data <folder>` (pc_cli.h);
//   else $GTASA_DATA, the working directory if it's the game's, or the one remembered from the last start (data-folder in
//   the user folder).
// - The virtual SD, the Switch's sdmc:/ (pc_vfs.h): `--virtual-sd=<folder>`, else virtual_sd next to carlnx_dev.exe. A
//   carlnx_dev.exe in its CMake build folder has the source tree's virtual_sd instead, so that deleting the build doesn't
//   take the saves with it.
// - The user folder (saves, gta_sa.set, settings.ini, carlnx.log, Gallery, User Tracks): the virtual SD's
//   switch\CarlNX\user, or $GTASA_USER_DIR if --virtual-sd isn't given.
//
// The game keeps both in fixed buffers: a save's path in 100 bytes (CGenericGameStorage::ms_LoadFileName), CFileMgr's
// root and current folder in 128 with folder names appended. A longer path is given as its 8.3 form; if that is
// too long as well the start fails and says so, as the game would cut the path or write past the buffer.
#include "../platform.h"

#include "pc_cli.h"
#include "pc_vfs.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <unistd.h>

// the compat header's renames: this file works on real paths
#undef fopen
#undef chdir
#undef mkdir
#undef getcwd

namespace {

// what the game can keep: "\GTASAsf8.b" in 100 bytes, and CFileMgr's folders ("\AUDIO\CONFIG\") in 128
const size_t kGamePathLimit = 80;

std::string CurrentDirectory()
{
    char text[1024];
    return getcwd(text, sizeof(text)) ? text : ".";
}

std::string Backslashes(std::string path)
{
    for (size_t i = 0; i < path.size(); i++)
        if (path[i] == '/')
            path[i] = '\\';
    while (path.size() > 1 && path[path.size() - 1] == '\\' && path[path.size() - 2] != ':')
        path.erase(path.size() - 1);
    return path;
}

std::string Absolute(const std::string &path)
{
    char full[1024];
    return _fullpath(full, path.c_str(), sizeof(full)) ? Backslashes(full) : Backslashes(path);
}

void MakeFolders(const std::string &path)
{
    for (size_t i = 1; i <= path.size(); i++)
        if ((i == path.size() || path[i] == '\\') && path[i - 1] != ':')
            mkdir(path.substr(0, i).c_str());
}

std::string GamePath(const std::string &folder)
{
    char alias[1024];
    if (folder.size() <= kGamePathLimit || !PortPcShortPath(folder.c_str(), alias, sizeof(alias)))
        return folder;
    return alias;
}

bool FitsTheGame(const char *what, const std::string &folder)
{
    if (GamePath(folder).size() <= kGamePathLimit)
        return true;
    fprintf(stderr, "[ERROR] carlnx_dev: the %s folder's path is too long for the game (%u characters, "
            "%u at most): %s\n",
            what, (unsigned)folder.size(), (unsigned)kGamePathLimit, folder.c_str());
    return false;
}

bool IsGameFolder() { return access("models\\gta3.img", R_OK) == 0 && access("data\\gta.dat", R_OK) == 0; }

std::string RememberedDataFile() { return std::string(PortUserDirectory()) + "\\data-folder"; }

std::string Remembered()
{
    std::string folder;
    FILE *file = fopen(RememberedDataFile().c_str(), "r");
    if (!file)
        return folder;
    char line[1024];
    if (fgets(line, sizeof(line), file))
        folder = line;
    fclose(file);
    while (!folder.empty() && (folder[folder.size() - 1] == '\n' || folder[folder.size() - 1] == '\r'))
        folder.erase(folder.size() - 1);
    return folder;
}

void Remember(const std::string &folder)
{
    if (Remembered() == folder)
        return;
    FILE *file = fopen(RememberedDataFile().c_str(), "w");
    if (!file)
        return;
    fprintf(file, "%s\n", folder.c_str());
    fclose(file);
}

std::string DefaultVirtualSd()
{
    char exe[1024];
    const std::string start = PortPcExeFolder(exe, sizeof(exe)) ? std::string(exe) : CurrentDirectory();
    if (access((start + "\\CMakeCache.txt").c_str(), F_OK) == 0)
        for (std::string folder = start; folder.find('\\') != std::string::npos;
             folder.erase(folder.find_last_of('\\')))
            if (access((folder + "\\port\\linux\\CMakeLists.txt").c_str(), F_OK) == 0)
                return folder + "\\virtual_sd";
    return start + "\\virtual_sd";
}

const char kCarlNXFolder[] = "\\switch\\CarlNX";

}  // namespace

const char *PortPcVirtualSd()
{
    static std::string folder;
    if (folder.empty())
        folder = Absolute(gPcOptions.virtualSd.empty() ? DefaultVirtualSd() : gPcOptions.virtualSd);
    return folder.c_str();
}

const char *PortUserDirectory()
{
    static std::string folder;
    if (folder.empty()) {
        const char *own = getenv("GTASA_USER_DIR");
        if (own && *own && gPcOptions.virtualSd.empty()) {
            folder = Absolute(own);
        } else {
            const std::string carlnx = std::string(PortPcVirtualSd()) + kCarlNXFolder;
            folder = carlnx + "\\user";
            MakeFolders(carlnx + "\\modloader");
            MakeFolders(carlnx + "\\cleo");
        }
        MakeFolders(folder);
    }
    return folder.c_str();
}

const char *PortCacheDirectory()
{
    static std::string folder;
    if (folder.empty()) {
        folder = std::string(PortUserDirectory()) + "\\cache";
        MakeFolders(folder);
    }
    return folder.c_str();
}

const char *PortGameUserDirectory()
{
    static std::string folder;
    if (folder.empty())
        folder = GamePath(PortUserDirectory());
    return folder.c_str();
}

bool PortSelectDataDirectory(int *, char **)
{
    // the user folder first: a relative $GTASA_USER_DIR is the starting folder's
    PortUserDirectory();

    const char *given = gPcOptions.gameDir.empty() ? NULL : gPcOptions.gameDir.c_str();
    const char *source = "--game-dir";
    if (!given) {
        given = getenv("GTASA_DATA");
        source = "GTASA_DATA";
    }
    if (given && *given) {
        if (chdir(Absolute(given).c_str()) != 0) {
            fprintf(stderr, "[ERROR] carlnx_dev: can't open the game folder %s (%s): %s\n", given, source,
                    strerror(errno));
            return false;
        }
    } else if (!IsGameFolder()) {
        std::string start = CurrentDirectory(), last = Remembered();
        if (!last.empty() && chdir(last.c_str()) == 0 && !IsGameFolder())
            chdir(start.c_str());  // named in the message below
    }
    if (!IsGameFolder()) {
        fprintf(stderr,
                "[ERROR] carlnx_dev: %s isn't the game's folder (no models\\gta3.img or data\\gta.dat).\n"
                "        Give your clean GTA: San Andreas PC v1.0 folder with --game-dir=<folder> (or --data, or GTASA_DATA).\n",
                CurrentDirectory().c_str());
        return false;
    }
    if (!FitsTheGame("game", CurrentDirectory()) || !FitsTheGame("user", PortUserDirectory()))
        return false;
    Remember(CurrentDirectory());
    PortPcVfsSetGameFolder(CurrentDirectory(), GamePath(CurrentDirectory()));
    if (getenv("GTASA_PORT_TRACE"))
        fprintf(stderr, "paths: data %s, user %s\n", CurrentDirectory().c_str(), PortUserDirectory());
    return true;
}

extern "C" char *gtasa_getcwd(char *buffer, size_t size)
{
    std::string folder = GamePath(CurrentDirectory());
    if (!buffer || folder.size() + 1 > size) {
        errno = ERANGE;
        return NULL;
    }
    memcpy(buffer, folder.c_str(), folder.size() + 1);
    return buffer;
}
