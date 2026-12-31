// CarlNX PC Developer: the virtual SD's modloader folder. A mod is a folder in it, and its files are read in place of
// the game's: nothing of the game is changed, and a file is replaced whole (two mods' versions aren't merged).
//
// - A file of the game's folder is matched by its path (modloader/Pack/data/handling.cfg), else by its name alone.
// - A file of the archives (gta3.img, gta_int.img, cutscene.img, and player.img's clothes) is matched by its name. A
//   folder named after an archive in the mod (Pack/player.img/coach.txd) keeps its files to the archives.
// - A .dff or .txd the game doesn't have is added, for a mod's own .ide or a special character.
// - A whole archive (Pack/gta3.img) is read in place of the game's of that name, where it is: no copy is made. Mods'
//   single files go over its files too. One that is damaged isn't used (pc_img.h): the mod before it that has the same
//   one is, else the game's own.
// - If two mods have the same file, the last folder in alphabetical order is used. A folder whose name starts with a
//   dot is off.
#pragma once

// what CdStreamOpen is given for the mods' files, which then are one more archive, and its "file" (cdstream_linux.cpp)
#define PC_MODS_IMAGE "modloader"
#define PC_MODS_FD 0x7ffffff0

enum PortPcModKind
{
    PC_MOD_REPLACES = 0,  // a file of the archives the game streams from
    PC_MOD_CLOTHES,       // one of player.img, which the game reads on its own
    PC_MOD_NEW,           // a model or TXD the archives don't have
};

#ifdef __cplusplus
#include <string>
#include <vector>

// finds the mods' files and what each one replaces, with a line in the log for each
void PortPcModsLoad(const std::string &modFolder, const std::string &gameFolder);
// the mod's file for a path that is about to be read; empty for none
std::string PortPcModsFile(const std::string &path);
// the same for an archive the CD stream opens as image number `image`, whose files PortPcModsFileAt then knows as the
// mod's
std::string PortPcModsImage(const std::string &path, int image);
// the names of a folder's files, in alphabetical order (pc_cleo.cpp's too)
std::vector<std::string> PortPcFilesIn(const std::string &folder);
// how many replace a file of the game's folder, for the tests
unsigned PortPcModsLooseCount();

extern "C" {
#endif

// the archives' files: the name in small letters, the place in the mods' own archive and the size, in sectors
int PortPcModsArchiveCount(void);
int PortPcModsArchiveFile(int i, const char **name, unsigned *sector, unsigned *sectors);
// the log's line for one that couldn't be used
void PortPcModsNotUsed(int i, const char *why);

// the CD stream's: whether a name is the mods' archive, which then is image number `image`; and a read of it, as pread
int PortPcModsOpenImage(const char *name, int image);
long long PortPcModsRead(void *buffer, unsigned long long size, long long offset);
// the mod's file at a place of the streaming list (the image in the top 8 bits), as "Pack/infernus.txd", or
// "Pack/gta3.img" for all in a whole archive; NULL for the game's own
const char *PortPcModsFileAt(unsigned place);
// a mod's file that is in the streaming pool, for the line after all of them: how much of it is mods, and the largest
void PortPcModsInPool(unsigned place);  // nothing for a file of the game's, or of a whole archive: most are the game's
void PortPcModsLogPool(void);
// the same for a file of the game's folder
const char *PortPcModsFileFor(const char *path);

#ifdef __cplusplus
}
#endif
