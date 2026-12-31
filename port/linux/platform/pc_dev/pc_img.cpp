// CarlNX PC Developer: a .img archive's directory (pc_img.h). No header of the port's here: the launcher has this file too.
#include "pc_img.h"

#include <string.h>
#ifdef _WIN32
#include <io.h>
#else
#include <sys/stat.h>
#endif

namespace {

const unsigned HEAD = 8, ENTRY = 32;
const unsigned MOST_FILES = 1 << 20;         // 64 times the clean gta3.img's
const unsigned LAST_SECTOR = 0xffffff;       // a place in the streaming list has 24 bits for it
const char kKind[] = "VER2";

unsigned Read16(const unsigned char *at) { return at[0] | at[1] << 8; }
unsigned Read32(const unsigned char *at) { return Read16(at) | Read16(at + 2) << 16; }

// 64-bit on every system: Windows' long, and so ftell, has 32
bool GetSize(FILE *file, unsigned long long *size)
{
#ifdef _WIN32
    const long long length = _filelengthi64(_fileno(file));
#else
    struct stat info;
    const long long length = fstat(fileno(file), &info) == 0 ? (long long)info.st_size : -1;
#endif
    *size = length < 0 ? 0 : (unsigned long long)length;
    return length >= 0;
}

std::string Number(unsigned value)
{
    char text[16];
    snprintf(text, sizeof(text), "%u", value);
    return text;
}

// the archive's first fault is the one that is said
void Fail(std::string *error, const std::string &why)
{
    if (error->empty())
        *error = why;
}

}  // namespace

bool PortPcImgRead(FILE *file, std::vector<PortPcImgFile> *files, std::string *error)
{
    unsigned char head[HEAD];
    unsigned long long size;
    files->clear();
    error->clear();
    if (!GetSize(file, &size) || fread(head, 1, HEAD, file) != HEAD) {
        *error = "it's too short for an archive";
        return false;
    }
    if (memcmp(head, kKind, 4) != 0) {
        *error = "it isn't a San Andreas archive (no VER2 at its start)";
        return false;
    }
    const unsigned count = Read32(head + 4);
    if (count == 0) {
        *error = "there are no files in it";
        return false;
    }
    if (count > MOST_FILES || HEAD + (unsigned long long)count * ENTRY > size) {
        *error = "it's cut short or damaged: its list of " + Number(count) + " files isn't all there";
        return false;
    }

    std::vector<unsigned char> list((size_t)count * ENTRY);
    if (fread(&list[0], 1, list.size(), file) != list.size()) {
        *error = "its list of files can't be read";
        return false;
    }
    files->reserve(count);
    for (unsigned i = 0; i < count; i++) {
        const unsigned char *const entry = &list[(size_t)i * ENTRY];
        const char *const name = (const char *)entry + ENTRY - PC_IMG_NAME;
        const void *const end = memchr(name, 0, PC_IMG_NAME);
        if (!end || end == name) {
            Fail(error, "it's damaged: the name of file " + Number(i + 1) + " of " + Number(count) + " is wrong");
            continue;
        }
        PortPcImgFile found;
        found.name = name;
        found.sector = Read32(entry);
        // the size in the archive, if it's given, goes before the one to stream (CStreaming::LoadCdDirectory)
        found.sectors = Read16(entry + 6) ? Read16(entry + 6) : Read16(entry + 4);
        files->push_back(found);
        // to the end of the last sector, or of the file: some tools don't fill that sector
        const unsigned long long last = (unsigned long long)found.sector + found.sectors;
        if (last > LAST_SECTOR || last * PC_IMG_SECTOR >= size + PC_IMG_SECTOR)
            Fail(error, "it's cut short or damaged: " + found.name + " is past its end");
    }
    return error->empty();
}

unsigned PortPcImgCountMoved(const std::vector<PortPcImgFile> &files)
{
    unsigned moved = 0;
    for (size_t i = 1; i < files.size(); i++)
        moved += files[i].sector != files[i - 1].sector + files[i - 1].sectors;
    return moved;
}
