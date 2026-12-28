// CarlNX PC Developer: the streaming pool and the menu's switch (pc_game.h). Nothing here is Windows' own.
#include "pc_game.h"
#include "pc_cli.h"

#include "../platform.h"

namespace {
const int POOL_DEFAULT_MB = 128;
const int POOL_MIN_MB = 50, POOL_MAX_MB = 256;  // settings.cpp's on the Switch, and --streaming-mb's
const unsigned long long OVER_EVERY_MS = 10000;
const double MB = 1024.0 * 1024.0;
}  // namespace

extern "C" int PortPcDebugMenuEnabled(void) { return gPcOptions.debugMenu ? 1 : 0; }

extern "C" unsigned PortPcStreamingBudget(void)
{
    int budget = POOL_DEFAULT_MB, wanted = 0;
    const char *how = "the default";
    if (gPcOptions.streamingMb) {
        budget = gPcOptions.streamingMb;
        how = "--streaming-mb";
    } else if (PortSettingsGetInt("GTA:San Andreas", "StreamingBudgetMB", &wanted) && wanted > 0) {
        budget = wanted < POOL_MIN_MB ? POOL_MIN_MB : wanted > POOL_MAX_MB ? POOL_MAX_MB : wanted;
        how = "settings.ini";
    }
    PortSwitchLogInfo("[Streaming] budget=%dMB (%s)", budget, how);
    return (unsigned)budget * 1024u * 1024u;
}

PortPcPoolWatch::Line PortPcPoolWatch::Note(long long used, long long limit, bool nothingLeft, unsigned long long nowMs)
{
    if (nothingLeft && used > limit) {
        saidNear = true;
        overCount++;
        if (saidOver && nowMs - overSince < OVER_EVERY_MS)
            return NOTHING;
        saidOver = true;
        overSince = nowMs;
        return OVER_LIMIT;
    }
    if (used * 4 < limit * 3)
        saidNear = false;
    else if (!saidNear && used * 10 > limit * 9) {
        saidNear = true;
        return NEAR_LIMIT;
    }
    return NOTHING;
}

extern "C" int PortPcPoolNote(int used, int limit, int nothingLeft)
{
    static PortPcPoolWatch watch;
    static unsigned said;
    switch (watch.Note(used, limit, nothingLeft != 0, PortNanoseconds() / 1000000)) {
    case PortPcPoolWatch::NEAR_LIMIT:
        PortSwitchLogWarn("[Streaming] The pool is nearly full: %.1f of %.0f MB. The least used models are unloaded to "
                          "make room", used / MB, limit / MB);
        return 1;
    case PortPcPoolWatch::OVER_LIMIT:
        PortSwitchLogWarn("[Streaming] The pool is over its limit: %.1f of %.0f MB, and nothing more can be unloaded "
                          "(%u time(s) since the last line)", used / MB, limit / MB, watch.Times() - said);
        said = watch.Times();
        return 1;
    default:
        return 0;
    }
}
