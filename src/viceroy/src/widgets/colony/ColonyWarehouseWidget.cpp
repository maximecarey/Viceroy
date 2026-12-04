#include "widgets/colony/ColonyWarehouseWidget.h"
#include "screens/ColonyScreen.h"
#include "models/Colony.h"
#include "AssetManager.h"
#include "PaletteConstants.h"
#include <cmath>
#include <cstring>

namespace Viceroy {

ColonyWarehouseWidget::ColonyWarehouseWidget(ColonyScreen& screen)
    : _screen(screen) {
}

void ColonyWarehouseWidget::render(SDL_Renderer* renderer, const Colonize::ColonyData& colony, float scaleX, float scaleY) {
    // Render COLONY.PIK warehouse slice (0, 58, 320, 14) to (0, 186, 320, 14)
    if (_screen._assetManager) {
        auto pik = _screen._assetManager->loadPicture("COLONY.PIK");
        if (pik && pik->texture) {
            SDL_Rect srcRect{0, 58, 320, 14};
            SDL_Rect dstRect{
                0,
                static_cast<int>(std::lround(186.0f * scaleY)),
                static_cast<int>(std::lround(320.0f * scaleX)),
                static_cast<int>(std::lround(14.0f * scaleY))
            };
            SDL_RenderCopy(renderer, pik->texture, &srcRect, &dstRect);
        }
    }

    const SDL_Color whiteCol = _screen.getColor(PaletteIndex::White);
    const SDL_Color goldCol = _screen.getColor(PaletteIndex::StockYellow);
    const SDL_Color blueCol = _screen.getColor(PaletteIndex::StockBlue);
    const SDL_Color darkRedCol = _screen.getColor(PaletteIndex::DarkRed);
    const SDL_Color greenBorder = _screen.getColor(PaletteIndex::SelectionGreen);

    int capacity = Colony::getWarehouseCapacity(colony);
    auto iconsSS = _screen._iconsSheet ? _screen._iconsSheet : (_screen._assetManager ? _screen._assetManager->loadSpriteSheet("ICONS.SS") : nullptr);

    // 16 cargo bins at x = 0..303
    for (int i = 0; i < 16; ++i) {
        const int binX = i * 19;
        const int16_t stockQty = colony.stock[i];

        // Active bin green selection outline with scaled stroke framing the cell
        if (i == _screen._selectedCargoBin) {
            _screen.drawStrokedRect(ColonyScreen::getStockBinRect(i), greenBorder, 1, true);
        }

        // Cargo commodity icon: always use colored version, even if stock == 0
        size_t spriteIdx = 22 + i;
        int iconW = 10;
        if (iconsSS && iconsSS->data && spriteIdx < iconsSS->data->getSpriteCount()) {
            iconW = iconsSS->data->getSprite(spriteIdx).getWidth();
        }
        int iconX = binX + (20 - iconW) / 2;
        _screen.drawSprite(renderer, "ICONS.SS", spriteIdx, iconX, 181, scaleX, scaleY);

        if (_screen._gameState && _screen._gameState->isColonyLabelsOnCargoAndTerrainEnabled() &&
            _screen.getGameData() && i < static_cast<int>(_screen.getGameData()->getCargos().size())) {
            std::string cName = _screen.getGameData()->getCargos()[i].name;
            if (cName.size() > 4) cName = cName.substr(0, 4);
            _screen.drawTextVirtual(cName, binX + 10, 175, whiteCol, FontType::Tiny, TextAlign::Center);
        }

        // Quantity text: centered in bottom middle of cell (y = 194)
        std::string s = std::to_string(stockQty);
        int textW = _screen.measureText(s, FontType::Tiny);
        int textX = binX + (20 - textW) / 2;
        const int textY = 194;

        const int binCapacity = (i == 0) ? 200 : capacity;
        uint16_t customHouseBits = 0;
        std::memcpy(&customHouseBits, &colony.customHouse, sizeof(uint16_t));
        const bool customExported = (colony.buildings.customHouse > 0) && (i >= 1) && (((customHouseBits >> i) & 1) != 0);

        if (stockQty > binCapacity) {
            // Above stocking capability: entire number is dark red
            _screen.drawTextVirtual(s, textX, textY, darkRedCol, FontType::Tiny, TextAlign::Left);
        } else if (customExported) {
            // Custom House auto-export enabled for this commodity: green number
            _screen.drawTextVirtual(s, textX, textY, greenBorder, FontType::Tiny, TextAlign::Left);
        } else if (stockQty >= 100) {
            // Multiple of 100: first digit is yellow, remainder is dark blue
            std::string firstDigit = s.substr(0, 1);
            std::string remainder = s.substr(1);
            _screen.drawTextVirtual(firstDigit, textX, textY, goldCol, FontType::Tiny, TextAlign::Left);
            int firstW = _screen.measureText(firstDigit, FontType::Tiny);
            _screen.drawTextVirtual(remainder, textX + firstW, textY, blueCol, FontType::Tiny, TextAlign::Left);
        } else {
            // Stock < 100 (including 0): dark blue
            _screen.drawTextVirtual(s, textX, textY, blueCol, FontType::Tiny, TextAlign::Left);
        }
    }

    // Slot 17 (Exit button at x = 304..319, y = 176..199, text at x = 306, y = 179)
    std::string exitText = _screen.getLabel("MISC", 210, "Exit");
    _screen.drawTextVirtual(exitText, 306, 179, whiteCol, FontType::Tiny, TextAlign::Left);
}

} // namespace Viceroy
