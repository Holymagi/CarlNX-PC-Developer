// CarlNX Dev Studio: carlnx.log's lines as they come from the game's stdout, "[00:01.234] [WARN] [Mods] text", their
// filter, and what a session's end was.
#pragma once

#include <deque>
#include <string>
#include <vector>

namespace studio {

enum class Level : unsigned char { Info, Warn, Error, Fatal, Other };
const int kLevels = 5;

struct LogLine
{
    std::string text;
    Level level;
    short tag;  // GetTags()' number, or -1
};

struct LogFilter
{
    bool levels[kLevels] = {true, true, true, true, true};
    std::vector<std::string> tags;  // "VirtualFS"; empty: all
    std::string search;             // whatever the case (ASCII)

    bool operator==(const LogFilter &other) const;
};

class Log
{
public:
    explicit Log(size_t most = 200000) : m_most(most) {}

    // bytes as they were read: a line can be in several
    void Add(const char *data, size_t size);
    // a last line with no end
    void Finish();
    // a line of the launcher's own
    void AddOwn(Level level, const std::string &text);
    void Clear();

    const std::deque<LogLine> &GetLines() const { return m_lines; }
    const std::vector<std::string> &GetTags() const { return m_tags; }
    unsigned GetCount(Level level) const { return m_counts[(int)level]; }
    unsigned long long GetForgotten() const { return m_first; }  // the oldest, over the most it keeps

    // The lines the filter leaves, as numbers in GetLines(). Kept between calls: only new lines are looked at
    const std::vector<unsigned> &GetVisible(const LogFilter &filter);
    std::string GetText(const std::vector<unsigned> &lines) const;

private:
    void Line(std::string text);
    void Push(LogLine line);
    bool Passes(const LogLine &line, const LogFilter &filter, const std::string &search) const;

    size_t m_most;
    std::deque<LogLine> m_lines;
    unsigned long long m_first = 0;  // the first line's number since the start
    std::string m_part;              // of a line whose end hasn't come
    std::vector<std::string> m_tags;
    unsigned m_counts[kLevels] = {};

    LogFilter m_filter;
    std::vector<unsigned> m_visible;
    unsigned long long m_visibleFirst = 0, m_looked = 0;
    bool m_stale = true;
};

// `tag` gets "Mods" for "[Mods]", or nothing
Level ParseLine(const std::string &text, std::string *tag);

enum class EndKind { Clean, Closed, Stopped, BadOptions, NotStarted, Crashed, Failed };

struct SessionEnd
{
    EndKind kind = EndKind::Clean;
    unsigned code = 0;
    std::string title, detail;
    std::vector<std::string> before;  // the last lines before the crash
    std::vector<std::string> report;  // its [FATAL] lines

    bool IsBad() const { return kind != EndKind::Clean && kind != EndKind::Closed && kind != EndKind::Stopped; }
    std::string GetText() const;
};

// asked: the launcher asked the game's window to close; killed: it ended the process
SessionEnd DescribeEnd(const Log &log, unsigned code, bool asked, bool killed);

}  // namespace studio
