// CarlNX PC Developer's tests: .img archives made here, whose files are all of one letter
#pragma once

#include <stdlib.h>
#include <string>
#include <vector>

struct MadeFile
{
    std::string name;
    unsigned sectors;
    char letter;
    unsigned sector;  // where it is
};

// "a.dff:2:x b.txd:1:y:900": two sectors of x, then one of y, at sector 900. Without the last number, after the one before
static inline std::vector<MadeFile> MakeFiles(const std::string &text)
{
    std::vector<MadeFile> files;
    for (size_t at = 0; at < text.size();) {
        size_t end = text.find(' ', at);
        if (end == std::string::npos)
            end = text.size();
        const std::string one = text.substr(at, end - at);
        const size_t size = one.find(':'), letter = one.find(':', size + 1);
        MadeFile file;
        file.name = one.substr(0, size);
        file.sectors = (unsigned)strtoul(one.c_str() + size + 1, NULL, 10);
        file.letter = one[letter + 1];
        file.sector = one.size() > letter + 2 ? (unsigned)strtoul(one.c_str() + letter + 3, NULL, 10) : 0;
        files.push_back(file);
        at = end + 1;
    }
    unsigned next = (8 + 32 * (unsigned)files.size() + 2047) / 2048;
    for (size_t i = 0; i < files.size(); i++) {
        if (files[i].sector == 0)
            files[i].sector = next;
        next = files[i].sector + files[i].sectors;
    }
    return files;
}

static inline std::string Number(unsigned value, int bytes)
{
    std::string text;
    for (int i = 0; i < bytes; i++)
        text += (char)(value >> i * 8 & 0xff);
    return text;
}

// "VER2", the number of files and the list of them, to the end of its sector
static inline std::string MakeImgHead(const std::vector<MadeFile> &files)
{
    std::string head = "VER2" + Number((unsigned)files.size(), 4);
    for (size_t i = 0; i < files.size(); i++)
        head += Number(files[i].sector, 4) + Number(files[i].sectors, 4) +
                (files[i].name + std::string(24, '\0')).substr(0, 24);
    head.resize((head.size() + 2047) / 2048 * 2048);
    return head;
}

static inline std::string MakeImg(const std::string &text)
{
    const std::vector<MadeFile> files = MakeFiles(text);
    std::string made = MakeImgHead(files);
    for (size_t i = 0; i < files.size(); i++)
        made += std::string((size_t)files[i].sectors * 2048, files[i].letter);
    return made;
}
