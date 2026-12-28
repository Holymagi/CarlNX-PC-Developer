// CarlNX Dev Studio: what only the system can do. studio_win32.cpp is Windows'; another system needs a file like it.
#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace studio {

// The game as a process of its own: its crash is only an exit code here.
class GameProcess
{
public:
    // called from the reading thread: `data` as it came from its stdout and stderr; and once at the end, with nothing
    // after it
    struct Events
    {
        std::function<void(const char *data, size_t size)> output;
        std::function<void(unsigned code)> ended;
    };

    GameProcess();
    ~GameProcess();  // leaves a running game running
    GameProcess(const GameProcess &) = delete;
    GameProcess &operator=(const GameProcess &) = delete;

    // `folder`: where it starts. No window of a console
    bool Start(const std::string &exe, const std::vector<std::string> &args, const std::string &folder, Events events,
               std::string *error);
    bool IsRunning() const;
    unsigned long GetId() const;
    // like its window's X: the game ends by itself. False if it has no window (yet)
    bool AskToClose();
    void Kill();

private:
    struct State;
    std::shared_ptr<State> m_state;
};

std::string GetExeFolder();
// "0.8.1" of the exe's version resource; empty for none
std::string GetFileVersion(const std::string &exe);
// The path as the game can take it: its buffers have 80 characters, and its command line is in the system's code page.
// The 8.3 form where that helps. False, with why, if there's no such form. `below` is what the game adds to it
bool PathForGame(const std::string &path, const std::string &below, std::string *out, std::string *error);
// in Explorer. False if it can't be opened
bool OpenFolder(const std::string &folder);
std::string GetSystemFont(const char *file);  // its path; empty if the system has no such font
std::string GetIconPng();  // the largest picture of this exe's icon; empty for none

}  // namespace studio
