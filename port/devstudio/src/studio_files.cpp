#include "studio_files.h"

#include <fstream>
#include <iterator>

namespace fs = std::filesystem;

namespace studio {

fs::path ToPath(const std::string &utf8) { return fs::u8path(utf8); }
std::string FromPath(const fs::path &path) { return path.u8string(); }

std::string Join(const std::string &folder, const std::string &name) { return FromPath(ToPath(folder) / ToPath(name)); }

std::string AbsolutePath(const std::string &path, const std::string &base)
{
    fs::path full = ToPath(path);
    if (full.is_relative())
        full = ToPath(base) / full;
    full = full.lexically_normal().make_preferred();
    if (!full.has_filename() && full.has_relative_path())
        full = full.parent_path();
    return FromPath(full);
}

std::string RelativeInside(const std::string &path, const std::string &base)
{
    if (path.empty() || base.empty())
        return path;
    const fs::path relative = ToPath(path).lexically_relative(ToPath(base));
    if (relative.empty() || *relative.begin() == ".." || relative == ".")
        return path;
    return FromPath(relative);
}

std::string LowerAscii(std::string text)
{
    for (char &c : text)
        if (c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
    return text;
}

std::string FileType(const std::string &name)
{
    const size_t dot = name.find_last_of("./\\");
    return dot == std::string::npos || name[dot] != '.' ? "" : LowerAscii(name.substr(dot + 1));
}

bool IsFolder(const std::string &path)
{
    std::error_code error;
    return !path.empty() && fs::is_directory(ToPath(path), error);
}

bool IsFile(const std::string &path)
{
    std::error_code error;
    return !path.empty() && fs::is_regular_file(ToPath(path), error);
}

unsigned long long FileSize(const std::string &path)
{
    std::error_code error;
    const auto size = fs::file_size(ToPath(path), error);
    return error ? 0 : size;
}

bool ReadWholeFile(const std::string &path, std::string *data)
{
    std::ifstream file(ToPath(path), std::ios::binary);
    if (!file)
        return false;
    data->assign(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    return !file.bad();
}

bool WriteWholeFile(const std::string &path, const std::string &data, std::string *error)
{
    const fs::path to = ToPath(path);
    fs::path part = to;
    part += ".tmp";
    std::error_code code;
    {
        std::ofstream file(part, std::ios::binary | std::ios::trunc);
        file.write(data.data(), (std::streamsize)data.size());
        file.close();
        if (!file) {
            *error = "Can't write " + path;
            fs::remove(part, code);
            return false;
        }
    }
    fs::rename(part, to, code);
    if (!code)
        return true;
    *error = "Can't write " + path + ": " + code.message();
    fs::remove(part, code);
    return false;
}

bool MakeFolders(const std::string &path, std::string *error)
{
    std::error_code code;
    fs::create_directories(ToPath(path), code);
    if (!code && IsFolder(path))
        return true;
    *error = "Can't make the folder " + path + (code ? ": " + code.message() : "");
    return false;
}

}  // namespace studio
