#pragma once

#include <cstdint>

namespace Viceroy {
namespace PaletteIndex {

// Standard DOS Colonization VGA UI Palette Indices (from VICEROY.PAL)

constexpr uint8_t Black = 0;             // RGB(0, 0, 0) - Outer borders, font shadow, canvas clear
constexpr uint8_t White = 15;            // RGB(255, 255, 255) - White text on active selections
constexpr uint8_t TextGreen = 68;        // RGB(85, 149, 52) - Default UI body text & labels
constexpr uint8_t TextDisabled = 78;     // RGB(93, 101, 52) - Muted/disabled menu and option text
constexpr uint8_t GoldEmphasis = 80;     // RGB(206, 149, 52) - Gold text emphasis and hotkeys
constexpr uint8_t GoldHighlight = 145;   // RGB(255, 255, 141) - Font highlight for gold & map selection box
constexpr uint8_t BrownHighlight = 128;  // RGB(121, 72, 52) - Inner bevel highlight & font highlight for green text
constexpr uint8_t BrownBorder = 136;     // RGB(80, 44, 32) - Dialog mid-brown border ring
constexpr uint8_t BrownSelection = 138;  // RGB(60, 32, 24) - Dialog & menu selection bar, inner bevel shadow
constexpr uint8_t TransparentMask = 255; // RGB(206, 206, 206) - Upper layer sprite transparency mask

// Mini-Map Widget Palette Indices
constexpr uint8_t MiniMapBorder = 6;        // RGB(170, 85, 0) #aa5500 - Classic Brown Mini-Map border
constexpr uint8_t MiniMapViewport = 15;     // RGB(255, 255, 255) #ffffff - Viewport rectangle indicator

} // namespace PaletteIndex
} // namespace Viceroy
