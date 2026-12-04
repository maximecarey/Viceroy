#pragma once

#include <colonize/MusicId.h>
#include <cstdint>
#include <deque>
#include <random>
#include <vector>

namespace Viceroy {

enum class MusicContext : uint8_t {
    Colonial = 0,
    Independence = 1,
    Military = 2,
    Indian = 3
};

/**
 * Contextual background music selector implementing the MS-DOS Colonization
 * playlist pools and non-repeating LRU exclusion filter (K=3 for Colonial,
 * K=1 for Independence/Military/Indian).
 */
class MusicScheduler {
public:
    explicit MusicScheduler(uint32_t seed = 0x1492u);

    /**
     * Select the next non-repeating track from the pool for `context`.
     */
    Colonize::MusicId selectNextTrack(MusicContext context);

    /**
     * Get the candidate pool for a given MusicContext.
     */
    static std::vector<Colonize::MusicId> getPool(MusicContext context);

    /**
     * Reset per-pool history and override flags.
     */
    void reset();

    void setManualOverride(bool manual) { _manualOverride = manual; }
    bool isManualOverride() const { return _manualOverride; }

    MusicContext getLastContext() const { return _lastContext; }
    const std::deque<Colonize::MusicId>& getHistory(MusicContext context) const;

private:
    std::deque<Colonize::MusicId> _colonialHistory;
    std::deque<Colonize::MusicId> _independenceHistory;
    std::deque<Colonize::MusicId> _militaryHistory;
    std::deque<Colonize::MusicId> _indianHistory;

    MusicContext _lastContext = MusicContext::Colonial;
    bool _manualOverride = false;
    std::mt19937 _rng;
};

} // namespace Viceroy
