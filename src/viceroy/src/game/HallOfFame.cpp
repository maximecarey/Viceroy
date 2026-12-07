#include "game/HallOfFame.h"

#include <algorithm>
#include <cstring>
#include <filesystem>
#include <fstream>

namespace Viceroy {

HallOfFame::HallOfFame() {
    clear();
}

void HallOfFame::clear() {
    for (auto& e : _entries) {
        std::memset(&e, 0, sizeof(e));
        e.nation = -1;
        e.difficulty = -1;
        e.score = -1;
        e.ratingPercent = -1;
        e.rankIndex = -1;
    }
}

std::string HallOfFame::resolveFilePath(const std::string& assetsPath) {
    namespace fs = std::filesystem;
    fs::path dir = assetsPath.empty() ? fs::path("assets") : fs::path(assetsPath);
    fs::path upper = dir / "HALLFAME.DAT";
    if (fs::exists(upper)) {
        return upper.string();
    }
    fs::path lower = dir / "hallfame.dat";
    if (fs::exists(lower)) {
        return lower.string();
    }
    return upper.string();
}

bool HallOfFame::loadFromFile(const std::string& filepath) {
    std::ifstream in(filepath, std::ios::binary);
    if (!in.is_open()) {
        return false;
    }

    std::array<HallOfFameEntry, kMaxEntries> buf{};
    for (auto& e : buf) {
        std::memset(&e, 0, sizeof(e));
        e.nation = -1;
        e.difficulty = -1;
        e.score = -1;
        e.ratingPercent = -1;
        e.rankIndex = -1;
    }
    in.read(reinterpret_cast<char*>(buf.data()), static_cast<std::streamsize>(kFileSize));
    const std::streamsize bytesRead = in.gcount();
    if (bytesRead < static_cast<std::streamsize>(sizeof(HallOfFameEntry)) ||
        (bytesRead % static_cast<std::streamsize>(sizeof(HallOfFameEntry))) != 0) {
        return false;
    }
    _entries = buf;
    return true;
}

bool HallOfFame::saveToFile(const std::string& filepath) const {
    std::ofstream out(filepath, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        return false;
    }
    out.write(reinterpret_cast<const char*>(_entries.data()),
              static_cast<std::streamsize>(kFileSize));
    return out.good();
}

bool HallOfFame::loadFromAssetsDir(const std::string& assetsPath) {
    return loadFromFile(resolveFilePath(assetsPath));
}

bool HallOfFame::saveToAssetsDir(const std::string& assetsPath) const {
    return saveToFile(resolveFilePath(assetsPath));
}

bool HallOfFame::recordEntry(const HallOfFameEntry& entry) {
    int idx = recordEntryWithIndex(entry);
    return idx >= 0 && idx < static_cast<int>(kMaxEntries);
}

int HallOfFame::recordEntryWithIndex(const HallOfFameEntry& entry) {
    if (!entry.isValid()) {
        return -1;
    }

    struct Candidate {
        HallOfFameEntry entry;
        bool isNew;
    };

    std::vector<Candidate> candidates;
    for (const auto& existing : getValidEntries()) {
        candidates.push_back({existing, false});
    }
    candidates.push_back({entry, true});

    // DOS 0x3AD18: sort descending by ratingPercent; existing entries stay ahead on tie.
    std::stable_sort(candidates.begin(), candidates.end(),
                     [](const Candidate& a, const Candidate& b) {
                         if (a.entry.ratingPercent != b.entry.ratingPercent) {
                             return a.entry.ratingPercent > b.entry.ratingPercent;
                         }
                         return false;
                     });

    int insertedIdx = -1;
    for (size_t i = 0; i < candidates.size(); ++i) {
        if (candidates[i].isNew) {
            insertedIdx = static_cast<int>(i);
            break;
        }
    }

    clear();
    for (size_t i = 0; i < kMaxEntries && i < candidates.size(); ++i) {
        _entries[i] = candidates[i].entry;
    }
    return insertedIdx;
}

std::vector<HallOfFameEntry> HallOfFame::getValidEntries() const {
    std::vector<HallOfFameEntry> valid;
    for (const auto& e : _entries) {
        if (e.isValid()) {
            valid.push_back(e);
        }
    }
    return valid;
}

} // namespace Viceroy
