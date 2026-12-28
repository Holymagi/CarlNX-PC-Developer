// CarlNX PC Developer: --inspect-txd (pc_inspect.h). The files' layout is RenderWare's: chunks of a 12-byte header (type,
// size, version) and their data. In a TXD, a native texture is a struct of the platform, names and format, then the
// levels. In a DFF, a clump's geometries each have a struct of the vertices and triangles, and an extension with the
// meshes' indices and the skin.
#include "../platform.h"
#include "pc_cli.h"
#include "pc_inspect.h"
#include "pc_mods.h"

#include <stdio.h>
#include <string.h>

#include <map>
#include <set>

namespace {
const unsigned CHUNK_STRUCT = 0x01, CHUNK_EXTENSION = 0x03, CHUNK_GEOMETRY = 0x0F, CHUNK_CLUMP = 0x10,
               CHUNK_NATIVE = 0x15, CHUNK_DICTIONARY = 0x16, CHUNK_GEOMETRY_LIST = 0x1A, CHUNK_MESHES = 0x50E,
               CHUNK_SKIN = 0x116;
const unsigned PLATFORM_D3D8 = 8, PLATFORM_D3D9 = 9;
const unsigned RASTER_PAL4 = 0x4000, RASTER_PAL8 = 0x2000;
const unsigned NATIVE_HEADER = 88;
const int LARGE = 1024;  // the game's own largest
// a skinned model's: about five times the clean game's largest, cssmokevest.dff's 2089 vertices and 2704 triangles
const unsigned HEAVY_VERTICES = 10000, HEAVY_TRIANGLES = 15000;
// the render queue as it starts (RenderQueue.cpp), and what a command has beside its data (RQBuffer.cpp, HasFree)
const unsigned QUEUE = 0x100000, QUEUE_EXTRA = 64 + 7;

std::map<int, std::string> txdNames;
std::map<unsigned, std::string> modelNames;
std::set<unsigned long long> seen;
std::string from;  // ", from modloader/Pack/x.txd" for the file PortPcInspectFirst was last asked about
int renderedId = -1;
unsigned renderedKey;

unsigned Read32(const unsigned char *p) { return p[0] | p[1] << 8 | p[2] << 16 | (unsigned)p[3] << 24; }
unsigned Read16(const unsigned char *p) { return p[0] | p[1] << 8; }

struct Chunk
{
    unsigned type, size;
    const unsigned char *data;
};

// the chunk at *at, which then is the next one's place
bool NextChunk(const unsigned char **at, const unsigned char *end, Chunk *chunk)
{
    if (end - *at < 12)
        return false;
    chunk->type = Read32(*at);
    chunk->size = Read32(*at + 4);
    chunk->data = *at + 12;
    if (chunk->size > (size_t)(end - chunk->data))
        return false;
    *at = chunk->data + chunk->size;
    return true;
}

const char *RasterName(unsigned raster)
{
    if (raster & RASTER_PAL8)
        return "PAL8";
    if (raster & RASTER_PAL4)
        return "PAL4";
    switch (raster & 0xF00) {
    case 0x100: return "1555";
    case 0x200: return "565";
    case 0x300: return "4444";
    case 0x400: return "LUM8";
    case 0x500: return "8888";
    case 0x600: return "888";
    case 0xA00: return "555";
    default: return "unknown";
    }
}

const char *FormatName(unsigned platform, unsigned raster, unsigned d3dFormat, unsigned last)
{
    static const char *const dxt[] = {"DXT1", "DXT2", "DXT3", "DXT4", "DXT5"};
    unsigned number = 0;
    if (platform == PLATFORM_D3D8)
        number = last;  // D3D8's has the DXT number there
    else if ((d3dFormat & 0xFFFFFF) == ('D' | 'X' << 8 | 'T' << 16))
        number = (d3dFormat >> 24) - '0';
    return number >= 1 && number <= 5 ? dxt[number - 1] : RasterName(raster);
}

std::string Name(const unsigned char *p)
{
    std::string name;
    for (int i = 0; i < 32 && p[i]; i++)
        name += p[i] >= ' ' && p[i] < 127 ? (char)p[i] : '?';
    return name;
}

bool ParseNative(const Chunk &native, PortPcTexture *texture, std::string *error)
{
    const unsigned char *at = native.data, *end = native.data + native.size;
    Chunk data;
    if (!NextChunk(&at, end, &data) || data.type != CHUNK_STRUCT || data.size < 8) {
        *error = "a texture is cut short";
        return false;
    }
    const unsigned platform = Read32(data.data);
    if (platform != PLATFORM_D3D8 && platform != PLATFORM_D3D9) {
        *error = "a texture isn't in PC's format (made for a console or a phone?)";
        return false;
    }
    if (data.size < NATIVE_HEADER) {
        *error = "a texture is cut short";
        return false;
    }
    const unsigned char *p = data.data;
    const unsigned raster = Read32(p + 72);
    texture->name = Name(p + 8);
    texture->width = Read16(p + 80);
    texture->height = Read16(p + 82);
    texture->depth = p[84];
    texture->levels = p[85];
    texture->format = FormatName(platform, raster, Read32(p + 76), p[87]);
    texture->bytes = 0;

    const unsigned char *level = p + NATIVE_HEADER, *dataEnd = p + data.size;
    const bool palette = (raster & (RASTER_PAL8 | RASTER_PAL4)) != 0;
    if (palette) {
        const unsigned paletteSize = raster & RASTER_PAL8 ? 256 * 4 : 32 * 4;
        if ((size_t)(dataEnd - level) < paletteSize) {
            *error = texture->name + " is cut short";
            return false;
        }
        level += paletteSize;
    }
    for (int i = 0; i < texture->levels; i++) {
        if (dataEnd - level < 4 || Read32(level) > (size_t)(dataEnd - level - 4)) {
            *error = texture->name + " is cut short";
            return false;
        }
        const unsigned size = Read32(level);
        texture->bytes += palette ? size * 4 : size;
        level += 4 + size;
    }
    return true;
}

bool PowerOfTwo(int size) { return size > 0 && (size & (size - 1)) == 0; }

unsigned Kb(unsigned bytes) { return (bytes + 1023) / 1024; }

float ReadFloat(const unsigned char *p)
{
    const unsigned bits = Read32(p);
    float value;
    memcpy(&value, &bits, sizeof(value));
    return value;
}

struct Mesh
{
    unsigned lowest, highest;
    bool used;
    Mesh() : lowest(0), highest(0), used(false) {}
    void Add(unsigned index)
    {
        lowest = used && lowest < index ? lowest : index;
        highest = used && highest > index ? highest : index;
        used = true;
    }
};

// the meshes of a geometry's extension: flags, their number, all the indices' number; for each its indices' number, its
// material and the indices
bool ParseMeshes(const Chunk &chunk, unsigned vertices, std::vector<Mesh> *meshes)
{
    const unsigned char *at = chunk.data, *end = chunk.data + chunk.size;
    if (chunk.size < 12)
        return false;
    const unsigned count = Read32(at + 4);
    at += 12;
    for (unsigned i = 0; i < count; i++) {
        if (end - at < 8 || Read32(at) > (size_t)(end - at - 8) / 4)
            return false;
        const unsigned indices = Read32(at);
        at += 8;
        Mesh mesh;
        for (unsigned j = 0; j < indices; j++, at += 4) {
            if (Read32(at) >= vertices)
                return false;
            mesh.Add(Read32(at));
        }
        meshes->push_back(mesh);
    }
    return true;
}

bool ParseGeometry(const Chunk &geometry, PortPcModel *model, std::string *error)
{
    const unsigned char *at = geometry.data, *end = geometry.data + geometry.size;
    Chunk info, chunk;
    if (!NextChunk(&at, end, &info) || info.type != CHUNK_STRUCT || info.size < 16) {
        *error = "a geometry is cut short";
        return false;
    }
    const unsigned flags = Read32(info.data), triangles = Read32(info.data + 4), vertices = Read32(info.data + 8);
    if (flags & 0x01000000) {
        *error = "its geometry isn't in PC's format (made for a console or a phone?)";
        return false;
    }
    const unsigned coordinates = flags & 0x00FF0000 ? flags >> 16 & 0xFF : flags & 0x80 ? 2 : flags & 0x04 ? 1 : 0;
    const bool prelit = (flags & 0x08) != 0, normals = (flags & 0x10) != 0;
    // colours, texture coordinates, triangles (two indices, the material, the third)
    const unsigned long long before = 16 + (unsigned long long)vertices * ((prelit ? 4 : 0) + 8 * coordinates);
    if (before + (unsigned long long)triangles * 8 > info.size) {
        *error = "a geometry is cut short";
        return false;
    }

    std::vector<Mesh> meshes;
    unsigned bones = 0;
    const unsigned char *weights = NULL;  // four floats a vertex, if any vertex has four
    bool hasMeshes = false;
    while (NextChunk(&at, end, &chunk)) {
        if (chunk.type != CHUNK_EXTENSION)
            continue;
        const unsigned char *inside = chunk.data, *insideEnd = chunk.data + chunk.size;
        Chunk plugin;
        while (NextChunk(&inside, insideEnd, &plugin)) {
            if (plugin.type == CHUNK_MESHES) {
                hasMeshes = true;
                if (!ParseMeshes(plugin, vertices, &meshes)) {
                    *error = "its meshes are damaged";
                    return false;
                }
            } else if (plugin.type == CHUNK_SKIN && plugin.size >= 4) {
                bones = plugin.data[0];
                const unsigned long long place = 4 + plugin.data[1] + 4ull * vertices;
                if (place + 16ull * vertices > plugin.size) {
                    *error = "its skin is cut short";
                    return false;
                }
                if (plugin.data[2] == 4)
                    weights = plugin.data + place;
            }
        }
    }
    if (!hasMeshes) {
        // RenderWare makes a mesh of each material's triangles
        std::map<unsigned, Mesh> made;
        for (unsigned i = 0; i < triangles; i++) {
            const unsigned char *triangle = info.data + before + i * 8;
            const unsigned a = Read16(triangle), b = Read16(triangle + 2), c = Read16(triangle + 6);
            if (a >= vertices || b >= vertices || c >= vertices) {
                *error = "its triangles are damaged";
                return false;
            }
            Mesh &mesh = made[Read16(triangle + 4)];
            mesh.Add(a);
            mesh.Add(b);
            mesh.Add(c);
        }
        for (std::map<unsigned, Mesh>::const_iterator i = made.begin(); i != made.end(); ++i)
            meshes.push_back(i->second);
    }

    const unsigned stride = 12 + (normals ? 12 : 0) + (prelit ? 4 : 0) + 8 * coordinates;
    unsigned longest = stride;
    for (size_t i = 0; i < meshes.size(); i++) {
        if (!meshes[i].used)
            continue;
        const unsigned sent = meshes[i].highest - meshes[i].lowest + 1;
        unsigned skin = bones ? 8 : 0;
        // a fourth weight that matters makes them 16-bit: skinmbr.cpp looks at as many vertices from the first one
        for (unsigned j = 0; weights && skin == 8 && j < sent; j++)
            if (ReadFloat(weights + j * 16 + 12) >= 0.07f)
                skin = 12;
        const unsigned long long bytes = (unsigned long long)sent * (stride + skin);
        if (bytes > model->largestUpload)
            model->largestUpload = (unsigned)bytes;
        model->totalUpload += bytes;
        longest = longest > stride + skin ? longest : stride + skin;
    }
    model->neededUpload += (unsigned long long)vertices * longest;
    model->vertices += vertices;
    model->triangles += triangles;
    model->meshes += (unsigned)meshes.size();
    model->bones = model->bones > bones ? model->bones : bones;
    return true;
}

std::string TxdName(int slot)
{
    const std::map<int, std::string>::const_iterator found = txdNames.find(slot);
    const bool known = found != txdNames.end() && !found->second.empty();
    if (known && found->second != "*")
        return found->second + ".txd";
    char text[48];
    // the game calls the slots it puts together CJ's clothes in "*" (CTxdStore::Initialise)
    snprintf(text, sizeof(text), known ? "CJ's clothes, TXD slot %d" : "TXD slot %d", slot);
    return text;
}

// the modloader folder's file, if it is one
void From(const char *mod) { from = mod ? std::string(", from modloader/") + mod : std::string(); }

void Report(const std::string &txd, const char *model, bool detail, const void *data, unsigned size)
{
    std::vector<PortPcTexture> textures;
    std::string error;
    const bool good = PortPcParseTxd(data, size, &textures, &error);
    unsigned bytes = 0;
    for (size_t i = 0; i < textures.size(); i++)
        bytes += textures[i].bytes;
    PortSwitchLogInfo("[Inspect] %s: %u texture(s), %u KB%s%s%s", txd.c_str(), (unsigned)textures.size(), Kb(bytes),
                      model ? ", " : "", model ? model : "", from.c_str());
    for (size_t i = 0; i < textures.size(); i++) {
        const PortPcTexture &t = textures[i];
        const std::string warning = PortPcTextureWarning(t);
        if (!warning.empty())
            PortSwitchLogWarn("[Inspect] %s: %s is %dx%d %s, %u KB: %s", txd.c_str(), t.name.c_str(), t.width, t.height,
                              t.format, Kb(t.bytes), warning.c_str());
        else if (detail)
            PortSwitchLogInfo("[Inspect]   %s %dx%d %s, %d level(s), %u KB", t.name.c_str(), t.width, t.height, t.format,
                              t.levels, Kb(t.bytes));
    }
    if (!good)
        PortSwitchLogWarn("[Inspect] %s: %s", txd.c_str(), error.c_str());
}
}  // namespace

bool PortPcParseTxd(const void *data, unsigned size, std::vector<PortPcTexture> *textures, std::string *error)
{
    textures->clear();
    error->clear();
    const unsigned char *at = (const unsigned char *)data, *end = at + size;
    Chunk dictionary, info;
    if (size < 12 || Read32(at) != CHUNK_DICTIONARY) {
        *error = "not a texture dictionary";
        return false;
    }
    if (!NextChunk(&at, end, &dictionary)) {
        *error = "the file is cut short";
        return false;
    }
    at = dictionary.data;
    end = dictionary.data + dictionary.size;
    if (!NextChunk(&at, end, &info) || info.type != CHUNK_STRUCT || info.size < 4) {
        *error = "the file is cut short";
        return false;
    }
    const unsigned count = Read16(info.data);
    for (unsigned i = 0; i < count; i++) {
        Chunk native;
        if (!NextChunk(&at, end, &native) || native.type != CHUNK_NATIVE) {
            *error = "the file is cut short";
            return false;
        }
        PortPcTexture texture;
        if (!ParseNative(native, &texture, error))
            return false;
        textures->push_back(texture);
    }
    return true;
}

std::string PortPcTextureWarning(const PortPcTexture &texture)
{
    std::string warning;
    if (texture.width <= 0 || texture.height <= 0)
        return "it has no size";
    if (!PowerOfTwo(texture.width) || !PowerOfTwo(texture.height))
        warning = "its size isn't a power of two";
    if (texture.width > LARGE || texture.height > LARGE)
        warning += std::string(warning.empty() ? "" : "; ") + "over 1024 pixels, a lot for the Switch's streaming pool";
    return warning;
}

bool PortPcParseDff(const void *data, unsigned size, PortPcModel *model, std::string *error)
{
    memset(model, 0, sizeof(*model));
    error->clear();
    const unsigned char *at = (const unsigned char *)data, *end = at + size;
    Chunk clump, list, geometry;
    // an animation of the texture coordinates may be ahead of the clump
    do {
        if (!NextChunk(&at, end, &clump)) {
            *error = "the file is cut short";
            return false;
        }
        if (clump.type == 0) {
            *error = "not a model";
            return false;
        }
    } while (clump.type != CHUNK_CLUMP);
    at = clump.data;
    end = clump.data + clump.size;
    while (NextChunk(&at, end, &list)) {
        if (list.type != CHUNK_GEOMETRY_LIST)
            continue;
        const unsigned char *inside = list.data, *insideEnd = list.data + list.size;
        while (NextChunk(&inside, insideEnd, &geometry))
            if (geometry.type == CHUNK_GEOMETRY && !ParseGeometry(geometry, model, error))
                return false;
    }
    return true;
}

std::vector<std::string> PortPcModelWarnings(const PortPcModel &model, unsigned maxBones)
{
    std::vector<std::string> warnings;
    char text[256];
    if (model.bones && (model.vertices > HEAVY_VERTICES || model.triangles > HEAVY_TRIANGLES)) {
        snprintf(text, sizeof(text), "%u vertices and %u triangles, a lot for the Switch (the clean game's largest skin "
                 "has 2089 and 2704)", model.vertices, model.triangles);
        warnings.push_back(text);
    }
    if (model.largestUpload > QUEUE - QUEUE_EXTRA) {
        snprintf(text, sizeof(text), "a mesh of %u KB, over the render queue's %u KB: the queue grows for it, and "
                 "CarlNX before v0.6.0 crashes", Kb(model.largestUpload), Kb(QUEUE));
        warnings.push_back(text);
    }
    if (model.totalUpload > QUEUE && model.totalUpload > 2 * model.neededUpload) {
        snprintf(text, sizeof(text), "its meshes take %u KB where %u KB would do: sort the vertices by material",
                 (unsigned)((model.totalUpload + 1023) / 1024), (unsigned)((model.neededUpload + 1023) / 1024));
        warnings.push_back(text);
    }
    if (model.bones > maxBones) {
        snprintf(text, sizeof(text), "%u bones, over the renderer's %u: the CPU has to move its vertices, which is slow",
                 model.bones, maxBones);
        warnings.push_back(text);
    }
    return warnings;
}

extern "C" int PortPcInspectEnabled(void) { return gPcOptions.inspectTxd ? 1 : 0; }

extern "C" void PortPcInspectTxdName(int slot, const char *name)
{
    if (gPcOptions.inspectTxd)
        txdNames[slot] = name;
}

extern "C" void PortPcInspectModelName(unsigned key, const char *name)
{
    modelNames[key] = name;
}

extern "C" const char *PortPcInspectGetModelName(unsigned key)
{
    const std::map<unsigned, std::string>::const_iterator found = modelNames.find(key);
    return found == modelNames.end() || found->second.empty() ? "(no name)" : found->second.c_str();
}

extern "C" int PortPcInspectFirst(int index, unsigned place)
{
    From(PortPcModsFileAt(place));
    return seen.insert((unsigned long long)(unsigned)index << 32 | place).second ? 1 : 0;
}

extern "C" void PortPcInspectTxd(int slot, const char *model, int detail, const void *data, unsigned size)
{
    Report(TxdName(slot), model, detail != 0, data, size);
}

extern "C" void PortPcInspectTxdFile(const char *path, const void *data, unsigned size)
{
    From(PortPcModsFileFor(path));
    Report(path, NULL, false, data, size);
}

extern "C" void PortPcInspectDff(const char *name, const char *kind, int id, int slot, const void *data, unsigned size,
                                 int maxBones)
{
    PortPcModel model;
    std::string error;
    char sizes[128] = "", bones[24] = "";
    const bool good = PortPcParseDff(data, size, &model, &error);
    if (model.bones)
        snprintf(bones, sizeof(bones), ", %u bones", model.bones);
    if (good)
        snprintf(sizes, sizeof(sizes), ", %u vertices, %u triangles%s, largest mesh %u KB", model.vertices,
                 model.triangles, bones, Kb(model.largestUpload));
    PortSwitchLogInfo("[Inspect] DFF %s.dff: %s, ID %d, %u KB, %s%s%s", name, kind, id, Kb(size), TxdName(slot).c_str(),
                      sizes, from.c_str());
    if (!good) {
        PortSwitchLogWarn("[Inspect] %s.dff: not checked, %s", name, error.c_str());
        return;
    }
    const std::vector<std::string> warnings = PortPcModelWarnings(model, maxBones > 0 ? maxBones : 128);
    for (size_t i = 0; i < warnings.size(); i++)
        PortSwitchLogWarn("[Inspect] %s.dff: %s", name, warnings[i].c_str());
}

extern "C" void PortPcInspectStorySlot(int id, const char *name)
{
    PortSwitchLogWarn("[Inspect] Model %s uses ID %d. The Debug Menu's story characters need 273 and 289 free: they are off",
                      name, id);
}

extern "C" void PortPcRenderingModel(int id, unsigned key)
{
    renderedId = id;
    renderedKey = key;
}

extern "C" const char *PortPcRenderedModel(void)
{
    static char text[64];
    if (renderedId < 0)
        return "";
    snprintf(text, sizeof(text), " (model %s, ID %d)", PortPcInspectGetModelName(renderedKey), renderedId);
    return text;
}
