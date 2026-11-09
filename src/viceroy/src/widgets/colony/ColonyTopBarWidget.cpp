#include "widgets/colony/ColonyTopBarWidget.h"
#include "screens/ColonyScreen.h"
#include "GameState.h"
#include "PaletteConstants.h"

namespace Viceroy {

ColonyTopBarWidget::ColonyTopBarWidget(ColonyScreen& screen)
    : _screen(screen) {
}

void ColonyTopBarWidget::render(SDL_Renderer* /*renderer*/, const Colonize::ColonyData& colony, float /*scaleX*/, float /*scaleY*/) {
    // Top Bar (0, 0, 320, 7) on tiled WOODTILE.SS background
    _screen.fillTiledRect(SDL_Rect{0, 0, 320, 7}, "WOODTILE.SS", 0);

    const SDL_Color greenCol = _screen.getColor(PaletteIndex::TextGreen);

    // Season and Year from GameState
    std::string seasonStr = "Spring";
    int year = 1531;
    if (_screen._gameState) {
        seasonStr = _screen._gameState->isAutumn() ? "Autumn" : "Spring";
        year = _screen._gameState->getYear();
    }

    int humanNation = _screen._gameState ? _screen._gameState->getHumanPlayerIndex() : colony.nation;
    if (humanNation < 0) humanNation = colony.nation;
    uint32_t gold = _screen._gameState ? _screen._gameState->getGold(static_cast<Colonize::Nation>(humanNation)) : 0;

    std::string title = std::string(colony.name) + ".  " + seasonStr + ", " + std::to_string(year) + ".  Gold: " + std::to_string(gold) + "$";
    int titleW = _screen.measureText(title, FontType::Tiny);
    int startX = 160 - titleW / 2;
    int startY = 1;

    // Green text centered across the entire screen horizontally at y = 1
    _screen.drawTextVirtual(title, startX, startY, greenCol, FontType::Tiny, TextAlign::Left);
}

} // namespace Viceroy
