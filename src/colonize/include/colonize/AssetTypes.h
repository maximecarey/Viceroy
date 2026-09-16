#pragma once

namespace Colonize {
    enum class AssetType {
        PICTURE,    // .PIK - Game pictures/images
        SPRITE,     // .SS  - Sprite sheets
        FONT,       // .FF  - Font files
        ANIMATION,  // .MOV - Animation sequences
        MAP,        // .MP  - Map files
        SAVEGAME,   // .SAV - Save game files
        PALETTE,    // .PAL - Palette files
        AUDIO,      // .BIN - Digitized sound effects (COLDIG.BIN)
        SOUNDTRACK  // .COL - Musical soundtrack (GSOUND.COL)
    };
}
