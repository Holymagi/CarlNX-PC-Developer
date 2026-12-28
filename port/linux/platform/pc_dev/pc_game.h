// CarlNX PC Developer: what the game's own code asks of the PC build: --debug-menu, and the streaming pool's size and
// warnings (--streaming-mb). The game's files declare the functions themselves, as they do the Switch's.
#pragma once

extern "C" {
int PortPcDebugMenuEnabled(void);
// CStreaming's memory, in bytes (CStreaming::Init2, once a start): --streaming-mb, else settings.ini's
// StreamingBudgetMB, else the 128 MB the Switch has at most by itself
unsigned PortPcStreamingBudget(void);
// CStreaming::MakeSpaceFor: `used` of the pool's `limit` bytes; nothingLeft when no more can be unloaded for a file
// that takes it to `used`. 1 if that was a line in the log
int PortPcPoolNote(int used, int limit, int nothingLeft);
}

// When the pool is worth a line. It's a cache, so it fills up in normal play: that's said once, and again only after it
// was well below; a file that doesn't fit even with everything unloaded is said each time, at most every ten seconds
class PortPcPoolWatch
{
public:
    enum Line { NOTHING, NEAR_LIMIT, OVER_LIMIT };
    PortPcPoolWatch() : saidNear(false), saidOver(false), overSince(0), overCount(0) {}
    Line Note(long long used, long long limit, bool nothingLeft, unsigned long long nowMs);
    unsigned Times() const { return overCount; }  // OVER_LIMIT's: how often, with those not said since the last line

private:
    bool saidNear, saidOver;
    unsigned long long overSince;
    unsigned overCount;
};
