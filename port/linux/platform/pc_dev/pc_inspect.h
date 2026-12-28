// CarlNX PC Developer: --inspect-txd. Each texture dictionary and model the game loads is a line in the log the first
// time, with the textures of peds, vehicles and weapons, and a warning for what is wrong or heavy on a Switch. Nothing
// is changed or refused. The model being drawn is kept too, always, for the render queue's warning.
#pragma once

#ifdef __cplusplus
#include <string>
#include <vector>

struct PortPcTexture
{
    std::string name;
    int width, height, depth, levels;
    const char *format;  // DXT1, 8888, PAL8...
    unsigned bytes;      // in memory: the levels, a palette's as 32 bit
};

// the textures of a TXD in memory. False, with why in `error`, for one that is damaged or not PC's; the ones before the
// fault are kept
bool PortPcParseTxd(const void *data, unsigned size, std::vector<PortPcTexture> *textures, std::string *error);
// what the log warns about, empty for nothing
std::string PortPcTextureWarning(const PortPcTexture &texture);

struct PortPcModel
{
    unsigned vertices, triangles, bones, meshes;  // of all the file's geometries; the most bones of any
    // the bytes of vertices the renderer sends for a mesh: every vertex between the lowest and the highest it uses
    // (openglpipe.cpp), each as long as skinmbr.cpp makes it. The largest, all of them, and what they'd be if each
    // vertex was sent once
    unsigned largestUpload;
    unsigned long long totalUpload, neededUpload;
};

// the sizes of a DFF in memory. False, with why in `error`, for one that can't be read to its end
bool PortPcParseDff(const void *data, unsigned size, PortPcModel *model, std::string *error);
// what the log warns about; maxBones is the renderer's (RQMaxBones)
std::vector<std::string> PortPcModelWarnings(const PortPcModel &model, unsigned maxBones);

extern "C" {
#endif

int PortPcInspectEnabled(void);
// the names the game keeps only as keys: a TXD slot's, and a model's by its key
void PortPcInspectTxdName(int slot, const char *name);
void PortPcInspectModelName(unsigned key, const char *name);
const char *PortPcInspectGetModelName(unsigned key);
// true once for each file: its place in the streaming list and in its archive
int PortPcInspectFirst(int index, unsigned place);
// a TXD of the archives, by its slot; `model` is one that uses it ("vehicle infernus (ID 411)"), or NULL. detail: a line
// for each texture
void PortPcInspectTxd(int slot, const char *model, int detail, const void *data, unsigned size);
void PortPcInspectTxdFile(const char *path, const void *data, unsigned size);
void PortPcInspectDff(const char *name, const char *kind, int id, int slot, const void *data, unsigned size, int maxBones);
// a model of the game's or a mod's on one of the Debug Menu's IDs for story characters
void PortPcInspectStorySlot(int id, const char *name);
// the model whose entity is being drawn, by its ID and its name's key, -1 after it; and " (model bmost, ID 15)" of it,
// or "" between two. The main thread's
void PortPcRenderingModel(int id, unsigned key);
const char *PortPcRenderedModel(void);

#ifdef __cplusplus
}
#endif
