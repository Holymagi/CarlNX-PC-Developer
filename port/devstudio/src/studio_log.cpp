#include "studio_log.h"
#include "studio_files.h"

#include <algorithm>
#include <cstdio>

namespace studio {
namespace {

const size_t kLongestLine = 16384;  // a line with no end isn't the log's
const size_t kLinesBefore = 25;

// "[...]" at `at`, which goes on past it and the space
bool Bracket(const std::string &text, size_t *at, std::string *inside)
{
    if (*at >= text.size() || text[*at] != '[')
        return false;
    const size_t end = text.find(']', *at);
    if (end == std::string::npos)
        return false;
    *inside = text.substr(*at + 1, end - *at - 1);
    *at = end + 1;
    if (*at < text.size() && text[*at] == ' ')
        ++*at;
    return true;
}

bool LevelOf(const std::string &name, Level *level)
{
    static const char *const names[] = {"INFO", "WARN", "ERROR", "FATAL"};
    for (int i = 0; i < 4; i++)
        if (name == names[i]) {
            *level = (Level)i;
            return true;
        }
    return false;
}

bool IsTag(const std::string &text)
{
    if (text.empty() || text.size() > 24 || !((text[0] >= 'A' && text[0] <= 'Z') || (text[0] >= 'a' && text[0] <= 'z')))
        return false;
    return std::all_of(text.begin(), text.end(), [](char c) {
        return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c == '_' || c == '-';
    });
}

}  // namespace

bool LogFilter::operator==(const LogFilter &other) const
{
    return std::equal(levels, levels + kLevels, other.levels) && tags == other.tags && search == other.search;
}

Level ParseLine(const std::string &text, std::string *tag)
{
    tag->clear();
    std::string inside;
    size_t at = 0;
    Level level = Level::Other;
    if (!Bracket(text, &at, &inside))
        return level;
    // the time first, but for what the game says before its log is open
    if (!LevelOf(inside, &level) && !(Bracket(text, &at, &inside) && LevelOf(inside, &level)))
        return Level::Other;
    if (Bracket(text, &at, &inside) && IsTag(inside))
        *tag = inside;
    return level;
}

void Log::Add(const char *data, size_t size)
{
    const char *const end = data + size;
    while (data < end) {
        const char *newline = std::find(data, end, '\n');
        m_part.append(data, newline);
        if (newline == end && m_part.size() <= kLongestLine)
            return;
        std::string line;
        line.swap(m_part);
        Line(std::move(line));
        data = newline == end ? end : newline + 1;
    }
}

void Log::Finish()
{
    if (m_part.empty())
        return;
    std::string line;
    line.swap(m_part);
    Line(std::move(line));
}

void Log::AddOwn(Level level, const std::string &text)
{
    static const char *const names[] = {"INFO", "WARN", "ERROR", "FATAL", "INFO"};
    Finish();
    Line(std::string("[") + names[(int)level] + "] [Studio] " + text);
}

void Log::Line(std::string text)
{
    while (!text.empty() && text.back() == '\r')
        text.pop_back();
    if (text.empty())
        return;
    std::string tag;
    LogLine line;
    line.level = ParseLine(text, &tag);
    line.tag = -1;
    if (!tag.empty()) {
        const auto found = std::find(m_tags.begin(), m_tags.end(), tag);
        if (found != m_tags.end() || m_tags.size() < 1000) {
            line.tag = (short)(found - m_tags.begin());
            if (found == m_tags.end())
                m_tags.push_back(tag);
        }
    }
    line.text = std::move(text);
    Push(std::move(line));
}

void Log::Push(LogLine line)
{
    m_counts[(int)line.level]++;
    m_lines.push_back(std::move(line));
    while (m_lines.size() > m_most) {
        m_lines.pop_front();
        m_first++;
    }
}

void Log::Clear()
{
    m_lines.clear();
    m_part.clear();
    m_tags.clear();
    std::fill(m_counts, m_counts + kLevels, 0u);
    m_first = 0;
    m_stale = true;
}

bool Log::Passes(const LogLine &line, const LogFilter &filter, const std::string &search) const
{
    if (!filter.levels[(int)line.level])
        return false;
    if (!filter.tags.empty() &&
        (line.tag < 0 || std::find(filter.tags.begin(), filter.tags.end(), m_tags[line.tag]) == filter.tags.end()))
        return false;
    return search.empty() || LowerAscii(line.text).find(search) != std::string::npos;
}

const std::vector<unsigned> &Log::GetVisible(const LogFilter &filter)
{
    if (m_stale || !(filter == m_filter)) {
        m_filter = filter;
        m_visible.clear();
        m_visibleFirst = m_looked = m_first;
        m_stale = false;
    }
    if (m_visibleFirst != m_first) {
        // the oldest lines are gone: the numbers move down by as many
        const unsigned long long gone = m_first - m_visibleFirst;
        const auto kept = std::lower_bound(m_visible.begin(), m_visible.end(), gone,
                                           [](unsigned line, unsigned long long to) { return line < to; });
        m_visible.erase(m_visible.begin(), kept);
        for (unsigned &line : m_visible)
            line -= (unsigned)gone;
        m_visibleFirst = m_first;
        m_looked = std::max(m_looked, m_first);
    }
    const std::string search = LowerAscii(filter.search);
    for (; m_looked < m_first + m_lines.size(); m_looked++)
        if (Passes(m_lines[(size_t)(m_looked - m_first)], filter, search))
            m_visible.push_back((unsigned)(m_looked - m_first));
    return m_visible;
}

std::string Log::GetText(const std::vector<unsigned> &lines) const
{
    std::string text;
    for (const unsigned line : lines)
        if (line < m_lines.size())
            text += m_lines[line].text + "\r\n";
    return text;
}

SessionEnd DescribeEnd(const Log &log, unsigned code, bool asked, bool killed)
{
    SessionEnd end;
    end.code = code;
    const auto &lines = log.GetLines();
    size_t first = lines.size();
    for (size_t i = 0; i < lines.size(); i++)
        if (lines[i].level == Level::Fatal) {
            first = std::min(first, i);
            end.report.push_back(lines[i].text);
        }
    const size_t last = first == lines.size() ? lines.size() : first;
    for (size_t i = last > kLinesBefore ? last - kLinesBefore : 0; i < last; i++)
        end.before.push_back(lines[i].text);

    char number[32];
    snprintf(number, sizeof(number), code >= 0x80000000u ? "0x%08X" : "%u", code);
    if (killed) {
        end.kind = EndKind::Stopped;
        end.title = "The game was stopped";
        end.detail = "Force stop ended it, so nothing after its last save is kept.";
    } else if (code >= 0xC0000000u || (code != 0 && !end.report.empty() && code != 1)) {
        end.kind = EndKind::Crashed;
        end.title = "The game crashed";
        end.detail = std::string("Exit code ") + number + (code == 0xC0000005u ? " (access violation)" :
                     code == 0xC00000FDu ? " (stack overflow)" : code == 0xC0000135u ? " (a DLL is missing)" : "") + ".";
    } else if (code == 2) {
        end.kind = EndKind::BadOptions;
        end.title = "The game refused an option";
        end.detail = "Exit code 2. The last lines say which one.";
    } else if (code == 1) {
        end.kind = EndKind::NotStarted;
        end.title = "The game couldn't start";
        end.detail = "Exit code 1. The last lines say why.";
    } else if (code != 0) {
        end.kind = EndKind::Failed;
        end.title = "The game ended with an error";
        end.detail = std::string("Exit code ") + number + ".";
    } else if (asked) {
        end.kind = EndKind::Closed;
        end.title = "The game was closed";
    } else {
        end.title = "The game ended normally";
    }
    return end;
}

std::string SessionEnd::GetText() const
{
    std::string text = title + "\r\n" + (detail.empty() ? "" : detail + "\r\n");
    if (!before.empty())
        text += "\r\nLast lines:\r\n";
    for (const std::string &line : before)
        text += line + "\r\n";
    if (!report.empty())
        text += "\r\nCrash report:\r\n";
    for (const std::string &line : report)
        text += line + "\r\n";
    return text;
}

}  // namespace studio
