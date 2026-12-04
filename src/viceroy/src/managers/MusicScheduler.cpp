#include "MusicScheduler.h"

#include <algorithm>

namespace Viceroy {

MusicScheduler::MusicScheduler(uint32_t seed) : _rng(seed) {}

std::vector<Colonize::MusicId> MusicScheduler::getPool(MusicContext context) {
    switch (context) {
        case MusicContext::Independence:
            return std::vector<Colonize::MusicId>(
                Colonize::kIndependenceMusicTracks.begin(),
                Colonize::kIndependenceMusicTracks.end());
        case MusicContext::Military:
            return std::vector<Colonize::MusicId>(
                Colonize::kMilitaryMusicTracks.begin(),
                Colonize::kMilitaryMusicTracks.end());
        case MusicContext::Indian:
            return std::vector<Colonize::MusicId>(
                Colonize::kIndianMusicTracks.begin(),
                Colonize::kIndianMusicTracks.end());
        case MusicContext::Colonial:
        default:
            return std::vector<Colonize::MusicId>(
                Colonize::kGeneralMusicTracks.begin(),
                Colonize::kGeneralMusicTracks.end());
    }
}

const std::deque<Colonize::MusicId>& MusicScheduler::getHistory(MusicContext context) const {
    switch (context) {
        case MusicContext::Independence: return _independenceHistory;
        case MusicContext::Military:     return _militaryHistory;
        case MusicContext::Indian:       return _indianHistory;
        case MusicContext::Colonial:
        default:                         return _colonialHistory;
    }
}

void MusicScheduler::reset() {
    _colonialHistory.clear();
    _independenceHistory.clear();
    _militaryHistory.clear();
    _indianHistory.clear();
    _manualOverride = false;
    _lastContext = MusicContext::Colonial;
}

Colonize::MusicId MusicScheduler::selectNextTrack(MusicContext context) {
    _lastContext = context;
    const auto pool = getPool(context);
    if (pool.empty()) {
        return Colonize::MusicId::None;
    }

    auto& history = [&]() -> std::deque<Colonize::MusicId>& {
        switch (context) {
            case MusicContext::Independence: return _independenceHistory;
            case MusicContext::Military:     return _militaryHistory;
            case MusicContext::Indian:       return _indianHistory;
            case MusicContext::Colonial:
            default:                         return _colonialHistory;
        }
    }();

    const size_t maxHistory = (context == MusicContext::Colonial) ? 3u : 1u;

    std::vector<Colonize::MusicId> candidates;
    candidates.reserve(pool.size());
    for (Colonize::MusicId track : pool) {
        if (std::find(history.begin(), history.end(), track) == history.end()) {
            candidates.push_back(track);
        }
    }
    if (candidates.empty()) {
        candidates = pool;
    }

    std::uniform_int_distribution<size_t> dist(0, candidates.size() - 1);
    const Colonize::MusicId chosen = candidates[dist(_rng)];

    history.push_back(chosen);
    while (history.size() > maxHistory) {
        history.pop_front();
    }

    return chosen;
}

} // namespace Viceroy
