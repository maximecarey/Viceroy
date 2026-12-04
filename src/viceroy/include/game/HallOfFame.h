#pragma once

#include <array>
#include <cstdint>
#include <string>
#include <vector>

namespace Viceroy {

#pragma pack(push, 1)
/**
 * Binary record matching MS-DOS HALLFAME.DAT (42 bytes per entry, 5 entries = 210 bytes).
 */
struct HallOfFameEntry {
    char name[24]{};
    int16_t nation = -1;          // 0..3 European nation, -1 = empty slot
    int16_t inRevolution = 0;     // +0x1A: 1 if independence had been declared
    int16_t wonIndependence = 0;  // +0x1C: 1 if War of Independence won
    int16_t year = 0;             // +0x1E: Retirement/completion year
    int16_t season = 0;           // +0x20: 0 = Spring, 1 = Autumn
    int16_t difficulty = -1;      // +0x22: 0..4, or -1 if unranked
    int16_t score = -1;           // +0x24: Final colonization score (-1 = empty)
    int16_t ratingPercent = -1;   // +0x26: Colonization Rating % (-1 = empty)
    int16_t rankIndex = -1;       // +0x28: @SCORE rank index 0..23 (-1 = unranked / empty)

    bool isValid() const {
        return nation >= 0 && nation < 4 && score >= 0 && ratingPercent >= 0 && name[0] != '\0';
    }
};
#pragma pack(pop)
static_assert(sizeof(HallOfFameEntry) == 42, "HallOfFameEntry must be 42 bytes");

class HallOfFame {
public:
    static constexpr size_t kMaxEntries = 5;
    static constexpr size_t kFileSize = kMaxEntries * sizeof(HallOfFameEntry);

    HallOfFame();

    bool loadFromFile(const std::string& filepath);
    bool saveToFile(const std::string& filepath) const;

    bool loadFromAssetsDir(const std::string& assetsPath);
    bool saveToAssetsDir(const std::string& assetsPath) const;

    /**
     * Insert a candidate entry, sort descending by ratingPercent (ties keep existing ahead),
     * and clamp to top 5.
     * @return True if the entry made it into the top 5 Hall of Fame.
     */
    bool recordEntry(const HallOfFameEntry& entry);

    /**
     * Insert a candidate entry, returning its 0-based placement index (0..4 if in top 5,
     * 5 if 6th overflow outside top 5, or -1 if invalid).
     */
    int recordEntryWithIndex(const HallOfFameEntry& entry);

    std::vector<HallOfFameEntry> getValidEntries() const;
    const std::array<HallOfFameEntry, kMaxEntries>& getRawEntries() const { return _entries; }

    static std::string resolveFilePath(const std::string& assetsPath);

private:
    void clear();
    std::array<HallOfFameEntry, kMaxEntries> _entries{};
};

} // namespace Viceroy
