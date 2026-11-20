#pragma once

#include "Palette.h"
#include <cstddef>
#include <cstdint>
#include <istream>
#include <string>
#include <vector>

namespace Colonize {

#pragma pack(push, 1)

/**
 * Single palette rotation band entry from MS-DOS Colonization CYCLE.DAT.
 */
struct ColorCycleEntry {
    uint8_t length;      // Entries in band (CYCLE.DAT: 8)
    uint8_t position;    // Current rotation step (reset to 0 at init)
    uint8_t startIndex;  // First VGA palette index (CYCLE.DAT: 120 = 0x78)
    uint8_t delayTicks;  // Ticks between steps (CYCLE.DAT: 35 = 0x23)
};

/**
 * Binary 34-byte format of MS-DOS Colonization CYCLE.DAT.
 */
struct ColorCycleFileData {
    uint16_t count;
    ColorCycleEntry entries[8];
};

#pragma pack(pop)
static_assert(sizeof(ColorCycleEntry) == 4, "ColorCycleEntry must be 4 bytes");
static_assert(sizeof(ColorCycleFileData) == 34, "CYCLE.DAT must be 34 bytes");

/**
 * Implements authentic MS-DOS VICEROY.EXE water palette cycling driven by CYCLE.DAT.
 * Rotates palette indices in each band rightward at the PIT IRQ0 timer rate
 * (~60.8766 Hz: 1193181.8181818 / (1960 * 2 * 5)).
 */
class ColorCycle {
public:
    static constexpr double kDosTickRateHz = 1193181.8181818 / (1960.0 * 2.0 * 5.0);

    bool loadFromStream(std::istream& stream);
    bool loadFromFile(const std::string& filename);

    size_t getBandCount() const { return _bands.size(); }
    const ColorCycleEntry& getBand(size_t index) const { return _bands[index].entry; }
    uint8_t getBandPosition(size_t index) const {
        return (index < _bands.size()) ? _bands[index].entry.position : 0;
    }

    bool isIndexCycled(uint8_t paletteIndex) const;
    bool hasActiveBands() const;

    bool isEnabled() const { return _enabled; }
    void setEnabled(bool enabled);
    void reset();

    uint64_t getGeneration() const { return _generation; }

    /**
     * Advance active bands by `deltaTime` seconds.
     * @return True if any band stepped and incremented generation.
     */
    bool update(float deltaTime);

    /**
     * Produce a palette copying `targetPalette` and overlaying cycled ranges
     * sampled from `sourcePalette` (or `targetPalette` when `sourcePalette == nullptr`).
     */
    Palette applyToPalette(const Palette& targetPalette, const Palette* sourcePalette = nullptr) const;

private:
    struct BandState {
        ColorCycleEntry entry{};
        double accumulatedTicks = 0.0;
    };

    std::vector<BandState> _bands;
    bool _enabled = false;
    uint64_t _generation = 0;
};

} // namespace Colonize
