#include "studio_nro.h"
#include "studio_files.h"
#include "studio_scan.h"

#include <algorithm>
#include <cstdint>
#include <cstring>

namespace studio {
namespace {

const unsigned long long kMostBytes = 512ull << 20;
const size_t kNacpSize = 0x4000, kTitle = 0x300, kTitles = 16, kAuthor = 0x200, kVersion = 0x3060;

uint64_t Read(const std::string &data, size_t at, int bytes)
{
    uint64_t value = 0;
    for (int i = bytes - 1; i >= 0; i--)
        value = value << 8 | (unsigned char)data[at + i];
    return value;
}

// up to `most` bytes, to the first zero, without control characters
std::string Text(const std::string &data, size_t at, size_t most)
{
    std::string text = data.substr(at, most);
    text.resize(strnlen(text.c_str(), text.size()));
    for (char &c : text)
        if ((unsigned char)c < 32)
            c = ' ';
    return text;
}

NroInfo Parse(const std::string &data)
{
    NroInfo info;
    info.found = true;
    info.size = data.size();
    if (data.size() < 0x80 || data.compare(0x10, 4, "NRO0") != 0) {
        info.error = "not an .nro file";
        return info;
    }
    const uint64_t assets = Read(data, 0x18, 4);
    if (assets < 0x80 || assets + 0x38 > data.size() || data.compare(assets, 4, "ASET") != 0) {
        info.error = "an .nro without a version (no NACP)";
        return info;
    }
    const uint64_t offset = Read(data, assets + 0x18, 8), size = Read(data, assets + 0x20, 8);
    if (size < kNacpSize || offset > data.size() || assets + offset + kNacpSize > data.size()) {
        info.error = "an .nro without a version (no NACP)";
        return info;
    }
    const size_t nacp = (size_t)(assets + offset);
    for (size_t i = 0; i < kTitles && info.name.empty(); i++) {
        info.name = Text(data, nacp + i * kTitle, kAuthor);
        info.author = Text(data, nacp + i * kTitle + kAuthor, 0x100);
    }
    info.version = Text(data, nacp + kVersion, 0x10);
    info.sha256 = Sha256(data);
    info.good = true;
    return info;
}

NroInfo Load(const std::string &path, std::string *data)
{
    NroInfo info;
    info.size = FileSize(path);
    info.found = IsFile(path);
    if (!info.found)
        return info;
    if (info.size > kMostBytes || !ReadWholeFile(path, data)) {
        info.error = info.size > kMostBytes ? "too large for an .nro" : "can't be read";
        return info;
    }
    return Parse(*data);
}

}  // namespace

NroInfo ReadNro(const std::string &path)
{
    std::string data;
    return Load(path, &data);
}

std::string NroPath(const std::string &virtualSd) { return Join(CarlNXFolder(virtualSd), "gta_sa.nro"); }

bool ImportNro(const std::string &from, const std::string &virtualSd, NroInfo *info, std::string *error)
{
    std::string data;
    const NroInfo read = Load(from, &data);
    if (!read.good) {
        *error = from + ": " + (read.found ? read.error : "no such file");
        return false;
    }
    if (!MakeFolders(CarlNXFolder(virtualSd), error) || !WriteWholeFile(NroPath(virtualSd), data, error))
        return false;
    *info = read;
    return true;
}

std::string PlainVersion(const std::string &text)
{
    const size_t first = text.find_first_of("0123456789");
    if (first == std::string::npos)
        return "";
    std::string version = text.substr(first, text.find_first_not_of("0123456789.", first) - first);
    while (!version.empty() && version.back() == '.')
        version.pop_back();
    // Windows' fourth number
    if (std::count(version.begin(), version.end(), '.') == 3 && version.compare(version.size() - 2, 2, ".0") == 0)
        version.resize(version.size() - 2);
    return version;
}

std::string Sha256(const std::string &data)
{
    static const uint32_t k[64] = {
        0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
        0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
        0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
        0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
        0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
        0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
        0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
        0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2};
    uint32_t h[8] = {0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19};
    const auto turn = [](uint32_t x, int n) { return x >> n | x << (32 - n); };
    const auto block = [&](const unsigned char *p) {
        uint32_t w[64], v[8];
        for (int i = 0; i < 16; i++)
            w[i] = (uint32_t)p[i * 4] << 24 | p[i * 4 + 1] << 16 | p[i * 4 + 2] << 8 | p[i * 4 + 3];
        for (int i = 16; i < 64; i++)
            w[i] = w[i - 16] + (turn(w[i - 15], 7) ^ turn(w[i - 15], 18) ^ w[i - 15] >> 3) + w[i - 7] +
                   (turn(w[i - 2], 17) ^ turn(w[i - 2], 19) ^ w[i - 2] >> 10);
        memcpy(v, h, sizeof(v));
        for (int i = 0; i < 64; i++) {
            const uint32_t a = v[7] + (turn(v[4], 6) ^ turn(v[4], 11) ^ turn(v[4], 25)) +
                               ((v[4] & v[5]) ^ (~v[4] & v[6])) + k[i] + w[i];
            const uint32_t b = (turn(v[0], 2) ^ turn(v[0], 13) ^ turn(v[0], 22)) +
                               ((v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]));
            memmove(v + 1, v, 7 * sizeof(v[0]));
            v[4] += a;
            v[0] = a + b;
        }
        for (int i = 0; i < 8; i++)
            h[i] += v[i];
    };
    const unsigned char *bytes = (const unsigned char *)data.data();
    size_t at = 0;
    for (; at + 64 <= data.size(); at += 64)
        block(bytes + at);
    unsigned char last[128] = {};
    const size_t left = data.size() - at, total = left < 56 ? 64 : 128;
    memcpy(last, bytes + at, left);
    last[left] = 0x80;
    for (int i = 0; i < 8; i++)
        last[total - 1 - i] = (unsigned char)((uint64_t)data.size() * 8 >> (8 * i));
    block(last);
    if (total == 128)
        block(last + 64);
    std::string text;
    for (const uint32_t word : h)
        for (int i = 28; i >= 0; i -= 4)
            text += "0123456789abcdef"[word >> i & 15];
    return text;
}

}  // namespace studio
