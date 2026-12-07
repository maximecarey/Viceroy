#include "widgets/colony/ColonyTopBarWidget.h"
#include "screens/ColonyScreen.h"
#include "GameState.h"
#include "PaletteConstants.h"
#include "rendering/LabelManager.h"

namespace Viceroy {

ColonyTopBarWidget::ColonyTopBarWidget(ColonyScreen& screen)
    : _screen(screen) {
}

void ColonyTopBarWidget::render(SDL_Renderer* /*renderer*/, const Colonize::ColonyData& colony, float /*scaleX*/, float /*scaleY*/) {
    // Top Bar (0, 0, 320, 7) on tiled WOODTILE.SS background
    _screen.fillTiledRect(SDL_Rect{0, 0, 320, 7}, "WOODTILE.SS", 0);

    const SDL_Color greenCol = _screen.getColor(PaletteIndex::TextGreen);

    // Season and Year from GameState & GameData (@SEASONS)
    const size_t seasonIdx = (_screen._gameState && _screen._gameState->isAutumn()) ? 1u : 0u;
    std::string seasonStr = (seasonIdx == 1u) ? "Autumn" : "Spring";
    if (const auto gd = _screen.getGameData()) {
        const auto& seasons = gd->getSeasons();
        if (seasonIdx < seasons.size() && !seasons[seasonIdx].empty()) {
            seasonStr = seasons[seasonIdx];
        }
    }
    int year = 1531;
    if (_screen._gameState) {
        year = _screen._gameState->getYear();
    }

    int humanNation = _screen._gameState ? _screen._gameState->getHumanPlayerIndex() : colony.nation;
    if (humanNation < 0) humanNation = colony.nation;
    uint32_t gold = _screen._gameState ? _screen._gameState->getGold(static_cast<Colonize::Nation>(humanNation)) : 0;

    std::string goldLabel = "Gold:";
    if (const auto lm = _screen.getLabelManager()) {
        const std::string lbl = lm->getLabel("CTITLE", 1);
        if (!lbl.empty()) {
            goldLabel = lbl;
        }
    }

    std::string title = std::string(colony.name) + ".  " + seasonStr + ", " + std::to_string(year) + ".  " + goldLabel + " " + std::to_string(gold) + "$";
    int titleW = _screen.measureText(title, FontType::Tiny);
    int startX = 160 - titleW / 2;
    int startY = 1;

    // Green text centered across the entire screen horizontally at y = 1
    _screen.drawTextVirtual(title, startX, startY, greenCol, FontType::Tiny, TextAlign::Left);
}

} // namespace Viceroy
