// CarlNX Dev Studio: the Switch's gta_sa.nro, as a reference for its version only, and optional: nothing needs it. Only
// its headers are read, for the name and version homebrew menus show; its code is never looked at or run.
#pragma once

#include <string>

namespace studio {

struct NroInfo
{
    bool found = false;  // there is a file
    bool good = false;   // it is an .nro with a NACP
    std::string name, author, version, sha256, error;
    unsigned long long size = 0;
};

NroInfo ReadNro(const std::string &path);
std::string NroPath(const std::string &virtualSd);  // switch/CarlNX/gta_sa.nro
// a copy of `from` there, whole or not at all
bool ImportNro(const std::string &from, const std::string &virtualSd, NroInfo *info, std::string *error);

std::string Sha256(const std::string &data);
// "0.8.1" of "v0.8.1 BETA" and "0.8.1.0", for comparing
std::string PlainVersion(const std::string &text);

}  // namespace studio
