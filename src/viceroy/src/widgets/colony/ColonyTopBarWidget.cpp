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
    _screen.fillTiledRect(SDL_Rect{0, 0, 320, 6}, "WOODTILE.SS", 0);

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

    std::string title = std::string(colony.name) + ".  " + seasonStr + ", " + std::to_string(year) + ".  Gold: " + std::to_string(gold);
    int titleW = _screen.measureText(title, FontType::Tiny);
    int totalBlockW = titleW + 8; // 3px space + 5px coin
    int startX = 160 - totalBlockW / 2;
    int startY = 1; // Vertically centered in top bar (y=0 top padding, y=1..5 font, y=6 divider)

    // Green text centered across the entire screen horizontally and vertically in top bar
    _screen.drawTextVirtual(title, startX, startY, greenCol, FontType::Tiny, TextAlign::Left);

    // Draw gold coin icon immediately after gold text vertically centered at startY
    int coinX = startX + titleW + 3;
    int coinY = startY;
    // Outer border
    _screen.drawFilledRect(SDL_Rect{coinX, coinY, 5, 5}, _screen.getColor(PaletteIndex::BrownSelection));
    // Inner gold fill
    _screen.drawFilledRect(SDL_Rect{coinX + 1, coinY + 1, 3, 3}, _screen.getColor(PaletteIndex::CoinGold));
    // Highlight pixel
    _screen.drawFilledRect(SDL_Rect{coinX + 1, coinY + 1, 1, 1}, _screen.getColor(PaletteIndex::GoldHighlight));
    // Shadow pixel
    _screen.drawFilledRect(SDL_Rect{coinX + 3, coinY + 3, 1, 1}, _screen.getColor(PaletteIndex::CoinShadow));

    // Left and Right cycling arrows
    if (_screen._playerColonyIndices.size() > 1) {
        _screen.drawTextVirtual("<", 6, startY, greenCol, FontType::Tiny, TextAlign::Left);
        _screen.drawTextVirtual(">", 312, startY, greenCol, FontType::Tiny, TextAlign::Right);
    }
}

} // namespace Viceroy
