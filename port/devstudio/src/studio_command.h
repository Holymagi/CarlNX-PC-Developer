// CarlNX Dev Studio: the game's command line (docs/CONCEPT.md, section 5). The options are the only thing the launcher
// and carlnx_dev.exe share, so that either can be newer than the other.
#pragma once

#include "studio_settings.h"

#include <string>
#include <vector>

namespace studio {

// `gameDir` and `virtualSd` as the game can take them (PathForGame)
std::vector<std::string> BuildArguments(const Settings &settings, const std::string &gameDir,
                                        const std::string &virtualSd);
// "--a \"b c\"" into its parts; a quote that isn't closed ends with the text
std::vector<std::string> SplitOptions(const std::string &text);
// one command line for CreateProcess, which the C runtime takes apart into the same parts
std::string QuoteForWindows(const std::vector<std::string> &parts);

}  // namespace studio
