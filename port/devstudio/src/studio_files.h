// CarlNX Dev Studio: files and paths by UTF-8 names, on std::filesystem. Paths are shown and kept with the system's
// separators.
#pragma once

#include <filesystem>
#include <string>

namespace studio {

std::filesystem::path ToPath(const std::string &utf8);
std::string FromPath(const std::filesystem::path &path);

std::string Join(const std::string &folder, const std::string &name);
// normal, without a separator at the end; a relative one is `base`'s
std::string AbsolutePath(const std::string &path, const std::string &base);
// relative if it's inside `base`, so that a portable folder can be moved; else as it is
std::string RelativeInside(const std::string &path, const std::string &base);
std::string LowerAscii(std::string text);
// "txd" of "a/B.TXD"
std::string FileType(const std::string &name);

bool IsFolder(const std::string &path);
bool IsFile(const std::string &path);
unsigned long long FileSize(const std::string &path);  // 0 for none

bool ReadWholeFile(const std::string &path, std::string *data);
// to path.tmp first, then renamed over it
bool WriteWholeFile(const std::string &path, const std::string &data, std::string *error);
bool MakeFolders(const std::string &path, std::string *error);

}  // namespace studio
