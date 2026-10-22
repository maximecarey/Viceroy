#pragma once

#include <cstdint>

namespace Viceroy {

/**
 * Constants governing unit movement animations and pacing on the world map.
 * 
 * Authentic MS-DOS Colonization (VICEROY.EXE) Pacing:
 * - Engine reprograms 8253/8254 PIT Channel 0 with divisor 1960 (0x07A8):
 *     PIT frequency = 1,193,182 Hz / 1960 = 608.766 Hz (1.64267 ms per tick).
 * - Standard Piece Slide (16 pixels per 16x16 tile):
 *     16 pixel strides at 20 ticks (0x0014 = 32.85 ms) per stride:
 *     Full 16-pixel tile translation = 16 * 32.85 ms = 525.6 ms (~0.500s).
 * - Fast Piece Slide (bit 2 of gameOptions):
 *     8 double-pixel strides at 20 ticks (or 16 strides at 8 ticks = 13.14 ms):
 *     Full 16-pixel fast translation = ~250 ms (~0.250s).
 * - Inter-Step Pause (between consecutive tile steps):
 *     Pause duration = 120 ticks (0x0078) = 197.12 ms (~0.200s).
 */
inline constexpr float kUnitMoveTranslationDurationSec = 0.500f;       ///< Standard tile translation duration (0.500s = 500ms)
inline constexpr float kUnitMoveFastTranslationDurationSec = 0.250f;   ///< Fast piece slide translation duration (0.250s = 250ms)
inline constexpr float kUnitMoveStepPauseDurationSec = 0.200f;         ///< Inter-step pause duration (0.200s = 200ms)

inline constexpr uint32_t kUnitMoveTranslationDurationMs = 500;       ///< Standard tile translation duration (milliseconds)
inline constexpr uint32_t kUnitMoveFastTranslationDurationMs = 250;   ///< Fast piece slide translation duration (milliseconds)
inline constexpr uint32_t kUnitMoveStepPauseDurationMs = 200;         ///< Inter-step pause duration (milliseconds)

/**
 * Get the translation duration in seconds based on the "Fast piece slide" game option.
 * @param fastPieceSlide True if "Fast piece slide" is enabled in GameOptions.
 * @return Translation duration in seconds (0.250f if fast, 0.500f if standard).
 */
inline constexpr float getUnitMoveTranslationDurationSec(bool fastPieceSlide) {
    return fastPieceSlide ? kUnitMoveFastTranslationDurationSec : kUnitMoveTranslationDurationSec;
}

/**
 * Get the translation duration in milliseconds based on the "Fast piece slide" game option.
 * @param fastPieceSlide True if "Fast piece slide" is enabled in GameOptions.
 * @return Translation duration in milliseconds (250 if fast, 500 if standard).
 */
inline constexpr uint32_t getUnitMoveTranslationDurationMs(bool fastPieceSlide) {
    return fastPieceSlide ? kUnitMoveFastTranslationDurationMs : kUnitMoveTranslationDurationMs;
}

} // namespace Viceroy
