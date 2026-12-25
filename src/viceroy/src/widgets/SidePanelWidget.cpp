#include "SidePanelWidget.h"
#include "Screen.h"
#include "MapViewportWidget.h"
#include "RenderedTextTexture.h"
#include "colonize/GameData.h"
#include "rendering/RenderUtils.h"
#include "rendering/SettlementRenderer.h"
#include "game/FogOfWarSystem.h"
#include "game/MovementSystem.h"
#include "game/NativeSystem.h"
#include "game/UnitActionSystem.h"
#include "game/UnitSelectionDialog.h"
#include "models/Colony.h"

#include <cmath>
#include <algorithm>
#include <cctype>

namespace Viceroy {

namespace {

SDL_Color getPaletteColor(const AssetManager* assetManager, const FontManager* fontManager, uint8_t index) {
    return EntityRenderer::getPaletteColor(assetManager, fontManager, index);
}

std::string trimRight(std::string s) {
    while (!s.empty() && std::isspace(static_cast<unsigned char>(s.back()))) {
        s.pop_back();
    }
    return s;
}

std::string resolveSectionLabel(const LabelManager* labels, const Colonize::GameData* gameData,
                                const std::string& section, size_t index, const std::string& fallback) {
    if (labels) {
        std::string val = labels->getLabel(section, index);
        if (!val.empty()) {
            return trimRight(std::move(val));
        }
    }
    if (gameData && gameData->hasLabelSection(section)) {
        auto lines = gameData->getLabelSectionLines(section);
        if (index < lines.size() && !lines[index].empty()) {
            return trimRight(lines[index]);
        }
    }
    return fallback;
}

std::vector<std::string> wrapPanelTextLines(const Colonize::Font* font, const std::string& text, int maxWidth) {
    if (text.empty() || !font || maxWidth <= 0 || font->measureTextWidth(text) <= maxWidth) {
        return {text};
    }

    std::vector<std::string> lines;
    std::string current;
    size_t pos = 0;
    while (pos < text.size()) {
        while (pos < text.size() && text[pos] == ' ') {
            ++pos;
        }
        if (pos >= text.size()) break;
        size_t nextSpace = text.find(' ', pos);
        if (nextSpace == std::string::npos) {
            nextSpace = text.size();
        }
        const std::string word = text.substr(pos, nextSpace - pos);
        pos = nextSpace;

        auto pushLongWord = [&](const std::string& w) {
            if (font->measureTextWidth(w) <= maxWidth) {
                current = w;
                return;
            }
            std::string chunk;
            for (char ch : w) {
                std::string next = chunk + ch;
                if (!chunk.empty() && font->measureTextWidth(next) > maxWidth) {
                    lines.push_back(chunk);
                    chunk.assign(1, ch);
                } else {
                    chunk = std::move(next);
                }
            }
            current = std::move(chunk);
        };

        if (current.empty()) {
            pushLongWord(word);
        } else {
            const std::string candidate = current + " " + word;
            if (font->measureTextWidth(candidate) <= maxWidth) {
                current = candidate;
            } else {
                lines.push_back(current);
                current.clear();
                pushLongWord(word);
            }
        }
    }
    if (!current.empty()) {
        lines.push_back(current);
    }
    if (lines.empty()) {
        lines.push_back(text);
    }
    return lines;
}

void drawSpriteAtBaseline(SDL_Renderer* renderer, const CachedSpriteSheet& icons, size_t spriteIdx,
                          const SidePanelWidget::PanelLayout& layout, int& localCursorX, int localBaselineY) {
    SDL_Texture* tex = icons.getSprite(spriteIdx);
    if (!tex) {
        return;
    }
    int w = 10;
    int h = 8;
    if (icons.data && spriteIdx < icons.data->getSpriteCount()) {
        w = icons.data->getSprite(spriteIdx).getWidth();
        h = icons.data->getSprite(spriteIdx).getHeight();
    }
    const int iconLocalY = localBaselineY - h;
    const SDL_Rect dst{
        layout.toScreenX(localCursorX),
        layout.toScreenY(iconLocalY),
        static_cast<int>(std::lround(w * layout.scaleX)),
        static_cast<int>(std::lround(h * layout.scaleY))
    };
    SDL_RenderCopy(renderer, tex, nullptr, &dst);
    localCursorX += w + 1;
}

std::string singularizeTitle(std::string title) {
    if (title.size() >= 3 && title.compare(title.size() - 3, 3, "men") == 0) {
        title[title.size() - 2] = 'a';
    } else if (title.size() >= 3 && title.compare(title.size() - 3, 3, "ies") == 0) {
        title.replace(title.size() - 3, 3, "y");
    } else if (!title.empty() && title.back() == 's') {
        title.pop_back();
    }
    return title;
}

} // namespace

SidePanelWidget::SidePanelWidget(Screen& screen, MapViewportWidget& viewport)
    : _screen(screen)
    , _viewport(viewport)
    , _miniMap(screen, viewport) {
}

SidePanelWidget::SidePanelWidget()
    : SidePanelWidget(Screen::getDefaultScreen(), MapViewportWidget::getDefaultViewport()) {
}

SidePanelWidget::~SidePanelWidget() {
    clearTextureCaches();
}

void SidePanelWidget::bindGameState(GameState& gameState) {
    _gameState = &gameState;
    _miniMap.bindGameState(gameState);
}

void SidePanelWidget::clearTextureCaches() {
    _unitRenderer.clearCache();

    for (auto& [_, item] : _textTextureCache) {
        if (item.texture) {
            SDL_DestroyTexture(item.texture);
        }
    }
    _textTextureCache.clear();
}

SidePanelWidget::PanelLayout SidePanelWidget::computeLayout(int screenWidth, int screenHeight,
                                                          float scaleX, float scaleY) {
    PanelLayout layout;
    layout.scaleX = (scaleX > 0.0f) ? scaleX : (static_cast<float>(screenWidth) / 320.0f);
    layout.scaleY = (scaleY > 0.0f) ? scaleY : (static_cast<float>(screenHeight) / 200.0f);
    const int desiredW = std::max(1, static_cast<int>(std::lround(kVirtualWidth * layout.scaleX)));
    layout.screenX = std::max(0, screenWidth - desiredW);
    layout.screenW = std::max(0, screenWidth - layout.screenX);
    layout.screenY = static_cast<int>(std::lround(kVirtualY * layout.scaleY));
    layout.screenH = std::max(0, screenHeight - layout.screenY);
    layout.virtualHeight = (layout.scaleY > 0.0f)
        ? std::max(0, static_cast<int>(std::lround(static_cast<float>(layout.screenH) / layout.scaleY)))
        : layout.screenH;
    return layout;
}

SidePanelWidget::PanelLayout SidePanelWidget::getPanelLayout(SDL_Renderer* renderer) const {
    SDL_Renderer* targetRenderer = renderer ? renderer : _screen.getRenderer();
    int screenWidth = 320;
    int screenHeight = 200;
    _screen.getScreenSize(targetRenderer, screenWidth, screenHeight);
    float sx = 1.0f;
    float sy = 1.0f;
    if (_screen.getRenderer() != nullptr) {
        _screen.getScaleFactors(sx, sy);
    } else {
        _screen.getScaleFactors(targetRenderer, sx, sy);
    }
    return computeLayout(screenWidth, screenHeight, sx, sy);
}

bool SidePanelWidget::isPointInPanel(int screenX, int screenY, const PanelLayout& layout) {
    return screenX >= layout.screenX && screenX < (layout.screenX + layout.screenW) &&
           screenY >= layout.screenY && screenY < (layout.screenY + layout.screenH);
}

bool SidePanelWidget::isPointInPanel(int screenX, int screenY) const {
    return isPointInPanel(screenX, screenY, getPanelLayout());
}

bool SidePanelWidget::isPointInSettlementArea(int screenX, int screenY, const PanelLayout& layout) {
    if (!isPointInPanel(screenX, screenY, layout)) {
        return false;
    }
    const int localY = layout.screenToLocalY(screenY);
    return localY >= kSettlementClickTopOffsetY && localY <= kSettlementClickBottomOffsetY;
}

bool SidePanelWidget::isPointInSettlementArea(int screenX, int screenY) const {
    return isPointInSettlementArea(screenX, screenY, getPanelLayout());
}

bool SidePanelWidget::isPointInInfoArea(int screenX, int screenY, const PanelLayout& layout) {
    if (!isPointInPanel(screenX, screenY, layout)) {
        return false;
    }
    return layout.screenToLocalX(screenX) >= kVirtualDividerThickness &&
           layout.screenToLocalY(screenY) > kHorizontalBarOffsetY;
}

bool SidePanelWidget::isPointInInfoArea(int screenX, int screenY) const {
    return isPointInInfoArea(screenX, screenY, getPanelLayout());
}

bool SidePanelWidget::handleEvent(const SDL_Event& event) {
    const PanelLayout layout = getPanelLayout();
    return _miniMap.handleEventAt(event,
                                  layout.toScreenX(kMiniMapOffsetX),
                                  layout.toScreenY(kMiniMapOffsetY),
                                  layout.scaleX,
                                  layout.scaleY,
                                  _viewport);
}

bool SidePanelWidget::handleEvent(const SDL_Event& event, int screenWidth, int screenHeight,
                                  float scaleX, float scaleY, MapViewportWidget& viewport) {
    const PanelLayout layout = computeLayout(screenWidth, screenHeight, scaleX, scaleY);
    return _miniMap.handleEventAt(event,
                                  layout.toScreenX(kMiniMapOffsetX),
                                  layout.toScreenY(kMiniMapOffsetY),
                                  layout.scaleX,
                                  layout.scaleY,
                                  viewport);
}

bool SidePanelWidget::handleEvent(const SDL_Event& event, float scaleX, float scaleY, MapViewportWidget& viewport) {
    int screenWidth = std::max(1, static_cast<int>(std::lround(320.0f * ((scaleX > 0.0f) ? scaleX : 1.0f))));
    int screenHeight = std::max(1, static_cast<int>(std::lround(200.0f * ((scaleY > 0.0f) ? scaleY : 1.0f))));
    if (_screen.getRenderer() != nullptr) {
        _screen.getScreenSize(screenWidth, screenHeight);
    }
    return handleEvent(event, screenWidth, screenHeight, scaleX, scaleY, viewport);
}

// ============================================================================
// Factored String Formatting Helpers
// ============================================================================

std::string SidePanelWidget::formatLocationString(int x, int y, const LabelManager* labels, const Colonize::GameData* gameData) {
    std::string locat = "Locat:";
    if (labels) {
        std::string l = labels->getLabel("INFO", 1);
        if (!l.empty()) locat = l;
    } else if (gameData && gameData->hasLabelSection("INFO")) {
        auto lines = gameData->getLabelSectionLines("INFO");
        if (lines.size() > 1 && !lines[1].empty()) locat = lines[1];
    }
    while (!locat.empty() && std::isspace(static_cast<unsigned char>(locat.back()))) {
        locat.pop_back();
    }
    return locat + " (" + std::to_string(x) + ", " + std::to_string(y) + ")";
}

std::string SidePanelWidget::formatUnitMovesString(const Colonize::UnitData& unit, const LabelManager* labels, const Colonize::GameData* gameData) {
    std::string movesLabel = "Moves:";
    if (labels) {
        std::string l = labels->getLabel("INFO", 0);
        if (!l.empty()) movesLabel = l;
    } else if (gameData && gameData->hasLabelSection("INFO")) {
        auto lines = gameData->getLabelSectionLines("INFO");
        if (!lines.empty() && !lines[0].empty()) movesLabel = lines[0];
    }
    while (!movesLabel.empty() && std::isspace(static_cast<unsigned char>(movesLabel.back()))) {
        movesLabel.pop_back();
    }

    const int maxSubPoints = (gameData) ? MovementSystem::getMaxSubPoints(*gameData, unit.type) : 3;
    const int remSubPoints = (unit.moves >= maxSubPoints) ? 0 : (maxSubPoints - unit.moves);

    std::string movesVal;
    if (remSubPoints % 3 == 0) {
        movesVal = std::to_string(remSubPoints / 3);
    } else if (remSubPoints > 3) {
        movesVal = std::to_string(remSubPoints / 3) + " " + std::to_string(remSubPoints % 3) + "/3";
    } else {
        movesVal = std::to_string(remSubPoints % 3) + "/3";
    }

    return movesLabel + " " + movesVal;
}

std::string SidePanelWidget::formatUnitNationAndType(const Colonize::UnitData& unit, const Colonize::GameData* gameData) {
    std::string typeName;
    if (gameData && unit.type < gameData->getUnits().size()) {
        typeName = gameData->getUnits()[unit.type].name;
    } else {
        static const char* kFallbackUnitTypes[] = {
            "Colonists", "Soldiers", "Pioneers", "Missionaries", "Dragoons", "Scouts",
            "Regulars", "Cont. Cav.", "Cavalry", "Cont. Army", "Treasure", "Artillery",
            "Wagon Train", "Caravel", "Merchantman", "Galleon", "Privateer", "Frigate",
            "Man-O-War", "Braves", "Armed Braves", "Mtd. Braves", "Mtd. Warriors"
        };
        typeName = (unit.type < 23) ? kFallbackUnitTypes[unit.type] : "Unit";
    }

    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::Privateer)) {
        return "Privateer";
    }

    std::string nationName;
    if (unit.owner < 4) {
        if (gameData && unit.owner < gameData->getCountries().size()) {
            nationName = gameData->getCountries()[unit.owner].nationality;
        } else {
            static const char* kEuropeanNations[] = {"English", "French", "Spanish", "Dutch"};
            nationName = kEuropeanNations[unit.owner];
        }
    } else {
        const int tribeIdx = unit.owner - 4;
        if (gameData && tribeIdx >= 0 && tribeIdx < static_cast<int>(gameData->getTribes().size())) {
            nationName = gameData->getTribes()[tribeIdx].singularName;
        } else {
            static const char* kIndianTribes[] = {"Inca", "Aztec", "Arawak", "Iroquois", "Cherokee", "Apache", "Sioux", "Tupi"};
            nationName = (tribeIdx >= 0 && tribeIdx < 8) ? kIndianTribes[tribeIdx] : "Indian";
        }
    }

    return nationName + " " + typeName;
}

std::string SidePanelWidget::formatUnitOrderString(uint8_t order, const Colonize::GameData* gameData) {
    return EntityRenderer::getUnitOrderName(order, gameData);
}

std::string SidePanelWidget::formatUnitOrderString(
    const Colonize::UnitData& unit,
    const GameState* state,
    const Colonize::GameData* gameData
) {
    std::string orderStr = formatUnitOrderString(unit.order, gameData);
    if (unit.order == UnitActionSystem::kOrderTradeRoute && state &&
        state->getTradeRoute(unit.getTradeRouteIndex()) != nullptr) {
        orderStr += " (" + std::to_string(unit.getTradeRouteIndex() + 1) + ")";
        return orderStr;
    }

    if (unit.order == UnitActionSystem::kOrderGoTo) {
        const int gx = static_cast<int>(unit.getGotoX());
        const int gy = static_cast<int>(unit.getGotoY());

        if (unit.isGoToEurope()) {
            std::string homePort;
            if (gameData) {
                if (const auto* country = gameData->getCountryByIndex(unit.owner)) {
                    homePort = trimRight(country->homePort);
                }
            }
            if (!homePort.empty()) {
                orderStr += " " + homePort;
            }
            if (state && (gx > 0 || gy > 0) && MovementSystem::isPacificTile(*state, gx, gy)) {
                std::string pacificLabel;
                if (gameData) {
                    if (const auto* misc = gameData->getLabels().getEntry("MISC")) {
                        constexpr size_t kMiscPacificIndex = 221;
                        if (kMiscPacificIndex < misc->lines.size()) {
                            pacificLabel = trimRight(misc->lines[kMiscPacificIndex].getPlainText());
                        }
                    }
                }
                if (!pacificLabel.empty()) {
                    orderStr += " (" + pacificLabel + ")";
                }
            }
            return orderStr;
        }

        if (state && (gx > 0 || gy > 0)) {
            if (const auto* col = state->getColonyAt(gx, gy);
                col && col->name[0] != '\0' &&
                (col->nation == unit.owner || FogOfWarSystem::isTileVisible(*state, unit.owner, gx, gy))) {
                orderStr += " " + trimRight(std::string(col->name));
                return orderStr;
            }
        }

        const int maxW = state ? state->getMapWidth() : 0xFFFF;
        const int maxH = state ? state->getMapHeight() : 0xFFFF;
        if ((gx > 0 || gy > 0) && gx >= 0 && gy >= 0 && gx < maxW && gy < maxH) {
            orderStr += " (" + std::to_string(gx) + "," + std::to_string(gy) + ")";
        }
    }

    return orderStr;
}

std::string SidePanelWidget::formatColonistProfession(const Colonize::UnitData& unit, const Colonize::GameData* gameData) {
    const uint8_t prof = unit.profession;
    if (gameData && prof < gameData->getProfessions().size()) {
        const auto& p = gameData->getProfessions()[prof];
        if (!p.expertTitle.empty()) {
            return singularizeTitle(p.expertTitle);
        }
        if (!p.name.empty()) return p.name;
    }

    if (prof == 19) return "Free Colonist";
    if (prof == 25) return "Indentured Servant";
    if (prof == 26) return "Petty Criminal";
    if (prof == 27) return "Indian Convert";

    static const char* kJobs[] = {
        "Expert Farmer", "Master Sugar Planter", "Master Tobacco Planter", "Master Cotton Planter",
        "Expert Fur Trapper", "Expert Lumberjack", "Expert Ore Miner", "Expert Silver Miner",
        "Expert Fisherman", "Master Distiller", "Master Tobacconist", "Master Weaver",
        "Master Fur Trader", "Master Carpenter", "Master Blacksmith", "Master Gunsmith",
        "Firebrand Preacher", "Elder Statesman", "Expert Teacher", "Free Colonist",
        "Hardy Pioneer", "Veteran Soldier", "Jesuit Missionary", "Seasoned Scout",
        "Veteran Dragoon", "Indentured Servant", "Petty Criminal", "Indian Convert"
    };
    if (prof < 28) {
        return kJobs[prof];
    }
    return "Colonist";
}

std::string SidePanelWidget::getUnitDisplayName(const Colonize::UnitData& unit, const Colonize::GameData* gameData, const LabelManager* labels) {
    const uint8_t type = unit.type;
    const uint8_t prof = unit.profession;

    if (type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
        return formatColonistProfession(unit, gameData);
    }

    std::string typeName = "Unit";
    if (gameData && type < gameData->getUnits().size()) {
        typeName = gameData->getUnits()[type].name;
    } else {
        static const char* kFallbackUnitNames[] = {
            "Colonist", "Soldier", "Pioneer", "Missionary", "Dragoon", "Scout",
            "Regular", "Cont. Cav.", "Cavalry", "Cont. Army", "Treasure", "Artillery",
            "Wagon Train", "Caravel", "Merchantman", "Galleon", "Privateer", "Frigate",
            "Man-O-War", "Brave", "Armed Brave", "Mtd. Brave", "Mtd. Warrior"
        };
        typeName = (type < 23) ? kFallbackUnitNames[type] : "Unit";
    }

    std::string veteranStr = "Veteran";
    if (labels) {
        std::string v = labels->getLabel("MISC", 65);
        if (!v.empty()) veteranStr = v;
    } else if (gameData && gameData->hasLabelSection("MISC")) {
        auto lines = gameData->getLabelSectionLines("MISC");
        if (lines.size() > 65 && !lines[65].empty()) veteranStr = lines[65];
    }
    while (!veteranStr.empty() && std::isspace(static_cast<unsigned char>(veteranStr.back()))) {
        veteranStr.pop_back();
    }

    std::string damagedStr = "Damaged";
    if (labels) {
        std::string d = labels->getLabel("MISC", 201);
        if (!d.empty()) damagedStr = d;
    } else if (gameData && gameData->hasLabelSection("MISC")) {
        auto lines = gameData->getLabelSectionLines("MISC");
        if (lines.size() > 201 && !lines[201].empty()) damagedStr = lines[201];
    }
    while (!damagedStr.empty() && std::isspace(static_cast<unsigned char>(damagedStr.back()))) {
        damagedStr.pop_back();
    }

    if (type == static_cast<uint8_t>(Colonize::UnitType::Soldier)) {
        return (prof == 21) ? (veteranStr + " " + typeName) : typeName;
    }
    if (type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
        if (prof == 20 && gameData && 20 < gameData->getProfessions().size()) {
            return singularizeTitle(gameData->getProfessions()[20].expertTitle);
        }
        return (prof == 20) ? ("Hardy " + typeName) : typeName;
    }
    if (type == static_cast<uint8_t>(Colonize::UnitType::Missionary)) {
        const uint8_t jesuitProf = static_cast<uint8_t>(Colonize::Profession::JesuitMissionary);
        if (prof == jesuitProf && gameData && jesuitProf < gameData->getProfessions().size()) {
            return singularizeTitle(gameData->getProfessions()[jesuitProf].expertTitle);
        }
        return (prof == jesuitProf) ? ("Jesuit " + typeName) : typeName;
    }
    if (type == static_cast<uint8_t>(Colonize::UnitType::Dragoon)) {
        const bool isVet = (prof == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier) ||
                            prof == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon));
        return isVet ? (veteranStr + " " + typeName) : typeName;
    }
    if (type == static_cast<uint8_t>(Colonize::UnitType::Scout)) {
        const uint8_t scoutProf = static_cast<uint8_t>(Colonize::Profession::SeasonedScout);
        if (prof == scoutProf && gameData && scoutProf < gameData->getProfessions().size()) {
            return singularizeTitle(gameData->getProfessions()[scoutProf].expertTitle);
        }
        return (prof == scoutProf) ? ("Seasoned " + typeName) : typeName;
    }
    if (type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
        return unit.isDamaged() ? (damagedStr + " " + typeName) : typeName;
    }

    return typeName;
}

std::string SidePanelWidget::formatUnitListLabel(const Colonize::UnitData& unit, const Colonize::GameData* gameData, const LabelManager* labels) {
    const uint8_t type = unit.type;

    if (type == static_cast<uint8_t>(Colonize::UnitType::Pioneer)) {
        std::string toolsName = "Tools";
        if (gameData) {
            if (const auto* cargo = gameData->getCargoByIndex(static_cast<int>(Colonize::CargoType::Tools));
                cargo && !cargo->name.empty()) {
                toolsName = cargo->name;
            }
        }
        const int tools = static_cast<int>(unit.getPioneerTools());
        const std::string toolsText = std::to_string(tools) + " " + toolsName;
        if (unit.profession == static_cast<uint8_t>(Colonize::Profession::HardyPioneer)) {
            const std::string expertStr = resolveSectionLabel(labels, gameData, "MISC", 4, "Expert");
            return expertStr + " " + toolsText;
        }
        return toolsText;
    }

    const bool isColonistBased =
        (type == static_cast<uint8_t>(Colonize::UnitType::Colonist) ||
         type == static_cast<uint8_t>(Colonize::UnitType::Soldier) ||
         type == static_cast<uint8_t>(Colonize::UnitType::Missionary) ||
         type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) ||
         type == static_cast<uint8_t>(Colonize::UnitType::Scout) ||
         type == static_cast<uint8_t>(Colonize::UnitType::ContinentalCavalry) ||
         type == static_cast<uint8_t>(Colonize::UnitType::ContinentalArmy));

    if (isColonistBased) {
        const uint8_t prof = (unit.profession == 28)
            ? static_cast<uint8_t>(Colonize::Profession::FreeColonist)
            : unit.profession;

        static const char* kShortJobNames[] = {
            "Farmer", "Sugar Planter", "Tobacco Planter", "Cotton Planter",
            "Fur Trapper", "Lumberjack", "Ore Miner", "Silver Miner",
            "Fisherman", "Distiller", "Tobacconist", "Weaver",
            "Fur Trader", "Carpenter", "Blacksmith", "Gunsmith",
            "Preacher", "Statesman", "Teacher", "Colonist",
            "Pioneer", "Soldier", "Scout", "Dragoon",
            "Missionary", "Ind. Servant", "Criminal", "Convert"
        };
        std::string shortJobName = (prof < 28) ? kShortJobNames[prof] : "Colonist";
        if (gameData && prof < gameData->getProfessions().size() && !gameData->getProfessions()[prof].name.empty()) {
            shortJobName = gameData->getProfessions()[prof].name;
        }

        const bool isSkilled =
            (prof != static_cast<uint8_t>(Colonize::Profession::FreeColonist) &&
             prof != static_cast<uint8_t>(Colonize::Profession::IndenturedServant) &&
             prof != static_cast<uint8_t>(Colonize::Profession::PettyCriminal) &&
             prof != static_cast<uint8_t>(Colonize::Profession::IndianConvert) &&
             prof < 28);

        if ((type == static_cast<uint8_t>(Colonize::UnitType::Soldier) ||
             type == static_cast<uint8_t>(Colonize::UnitType::Dragoon)) &&
            (prof == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier) ||
             prof == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon))) {
            return resolveSectionLabel(labels, gameData, "MISC", 65, "Veteran");
        }
        if ((type == static_cast<uint8_t>(Colonize::UnitType::Scout) &&
             prof == static_cast<uint8_t>(Colonize::Profession::SeasonedScout)) ||
            (type == static_cast<uint8_t>(Colonize::UnitType::Missionary) &&
             prof == static_cast<uint8_t>(Colonize::Profession::JesuitMissionary))) {
            return resolveSectionLabel(labels, gameData, "MISC", 4, "Expert");
        }

        if (type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
            return shortJobName;
        }
        return isSkilled ? shortJobName : "";
    }

    if (type == static_cast<uint8_t>(Colonize::UnitType::Treasure)) {
        const std::string goldStr = resolveSectionLabel(labels, gameData, "MISC", 59, "Gold");
        return goldStr + " " + std::to_string(static_cast<int>(unit.profession) * 100);
    }

    static const char* kFallbackUnitNames[] = {
        "Colonists", "Soldiers", "Pioneers", "Missionaries", "Dragoons", "Scouts",
        "Regulars", "Cont. Cav.", "Cavalry", "Cont. Army", "Treasure", "Artillery",
        "Wagon Train", "Caravel", "Merchantman", "Galleon", "Privateer", "Frigate",
        "Man-O-War", "Braves", "Armed Braves", "Mtd. Braves", "Mtd. Warrior"
    };
    std::string typeName = (type < 23) ? kFallbackUnitNames[type] : "Unit";
    if (gameData && type < gameData->getUnits().size() && !gameData->getUnits()[type].name.empty()) {
        typeName = gameData->getUnits()[type].name;
    }

    if (type == static_cast<uint8_t>(Colonize::UnitType::Artillery) && unit.isDamaged()) {
        const std::string damagedStr = resolveSectionLabel(labels, gameData, "MISC", 201, "Damaged");
        return damagedStr + " " + typeName;
    }

    return typeName;
}

std::string SidePanelWidget::getTerrainTypeName(int tileX, int tileY, const GameState& state, const Colonize::GameData* gameData) {
    if (tileY == 0 || tileY == state.getMapHeight() - 1) {
        if (gameData && !gameData->getOtherTerrain().empty()) {
            return gameData->getOtherTerrain()[0].name;
        }
        return "Arctic";
    }

    const uint8_t l0 = state.getTile(0, tileX, tileY).full;
    const uint8_t forestBits = l0 & Colonize::TerrainFeature::ForestMask;
    const bool isWater = (forestBits == Colonize::TerrainFeature::Sea);

    if (isWater) {
        const int seaType = (l0 & Colonize::TerrainFeature::TerrainTypeMask);
        if (seaType == 2) {
            if (gameData && gameData->getOtherTerrain().size() > 2) {
                return gameData->getOtherTerrain()[2].name;
            }
            return "Sea Lane";
        }
        if (gameData && gameData->getOtherTerrain().size() > 1) {
            return gameData->getOtherTerrain()[1].name;
        }
        return "Ocean";
    }

    if ((l0 & 0x20) != 0) {
        if ((l0 & 0x80) != 0) {
            if (gameData && gameData->getOtherTerrain().size() > 3) {
                return gameData->getOtherTerrain()[3].name;
            }
            return "Mountains";
        } else {
            if (gameData && gameData->getOtherTerrain().size() > 4) {
                return gameData->getOtherTerrain()[4].name;
            }
            return "Hills";
        }
    }

    const int baseType = (l0 & Colonize::TerrainFeature::TerrainTypeMask);
    const bool isForest = (forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest);

    if (isForest) {
        std::string fWord = "Forest";
        if (gameData && !gameData->getOtherTerrainNames().empty()) {
            fWord = gameData->getOtherTerrainNames()[0];
        }
        static const char* kForestedNames[] = {
            "Boreal", "Scrub", "Mixed", "Broadleaf", "Conifer", "Tropical", "Wetland", "Rain"
        };
        std::string fName = (baseType < 8) ? kForestedNames[baseType] : "Forest";
        if (gameData && baseType < static_cast<int>(gameData->getForestedTerrain().size())) {
            fName = gameData->getForestedTerrain()[baseType].name;
        }
        return fName + " " + fWord;
    } else {
        static const char* kUnforestedNames[] = {
            "Tundra", "Desert", "Plains", "Prairie", "Grassland", "Savannah", "Marsh", "Swamp"
        };
        if (gameData && baseType < static_cast<int>(gameData->getUnforestedTerrain().size())) {
            return gameData->getUnforestedTerrain()[baseType].name;
        }
        return (baseType < 8) ? kUnforestedNames[baseType] : "Land";
    }
}

std::string SidePanelWidget::getTerrainOwnerName(int tileX, int tileY, const GameState& state, const Colonize::GameData* gameData) {
    const uint8_t l0 = state.getTile(0, tileX, tileY).full;
    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    if (isWater) {
        return "";
    }

    const uint8_t l2 = state.getTile(2, tileX, tileY).full;
    const int owner = (l2 >> 4) & 0x0F;

    if (owner < 4) {
        std::string newWorld = state.getNewWorldName(owner);
        if (!newWorld.empty()) {
            return newWorld;
        }
        if (gameData && owner < static_cast<int>(gameData->getCountries().size())) {
            const std::string& cName = gameData->getCountries()[owner].colonyName;
            if (!cName.empty()) return cName;
        }
        static const char* kColonyNames[] = {"New England", "New France", "New Spain", "New Netherlands"};
        return kColonyNames[owner];
    } else if (owner <= 11) {
        const int tribeIdx = owner - 4;
        if (gameData && tribeIdx < static_cast<int>(gameData->getTribes().size())) {
            return gameData->getTribes()[tribeIdx].singularName;
        }
        static const char* kIndianTribes[] = {"Inca", "Aztec", "Arawak", "Iroquois", "Cherokee", "Apache", "Sioux", "Tupi"};
        return (tribeIdx < 8) ? kIndianTribes[tribeIdx] : "";
    }

    return "";
}

std::vector<std::string> SidePanelWidget::getTerrainFeatureStrings(int tileX, int tileY, const GameState& state,
                                                                   const Colonize::GameData* gameData,
                                                                   const LabelManager* labels,
                                                                   bool includeElevation) {
    std::vector<std::string> features;
    const uint8_t l0 = state.getTile(0, tileX, tileY).full;
    const uint8_t l1 = state.getTile(1, tileX, tileY).full;
    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;

    const bool isMountain = (l0 & 0xA0) == 0xA0;
    const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    const bool isMajorRiver = (l0 & 0xC0) == 0xC0;
    const bool isRiver = (l0 & 0x40) != 0 && !isMajorRiver;

    std::string mtnStr = "Mountains";
    std::string hillStr = "Hills";
    std::string majRiverStr = "Major River";
    std::string minorRiverStr = "Minor River";
    std::string roadStr = resolveSectionLabel(labels, gameData, "MISC", 31, "Road");
    std::string plowedStr = resolveSectionLabel(labels, gameData, "MISC", 83, "Plowed");

    if (gameData) {
        if (gameData->getOtherTerrain().size() > 3) {
            mtnStr = gameData->getOtherTerrain()[3].name;
        }
        if (gameData->getOtherTerrain().size() > 4) {
            hillStr = gameData->getOtherTerrain()[4].name;
        }
        if (gameData->getOtherTerrainNames().size() >= 4) {
            // @OTHER_NAMES: Forest (0), River (1), Major River (2), Minor River (3)
            majRiverStr = gameData->getOtherTerrainNames()[2];
            minorRiverStr = gameData->getOtherTerrainNames()[3];
        }
    }

    if (includeElevation) {
        if (isMountain) features.push_back("(" + mtnStr + ")");
        else if (isHill) features.push_back("(" + hillStr + ")");
    }

    if (isMajorRiver) features.push_back("(" + majRiverStr + ")");
    else if (isRiver) features.push_back("(" + minorRiverStr + ")");

    if (!isWater) {
        const bool isRoad = ((l1 & 0x08) != 0) || (state.getColonyAt(tileX, tileY) != nullptr);
        if (isRoad) features.push_back("(" + roadStr + ")");

        const bool isImproved = (l1 & 0x40) != 0;
        const uint8_t forestBits = l0 & Colonize::TerrainFeature::ForestMask;
        const bool isForest = (forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest);
        if (isImproved && !isForest && !isMountain && !isHill) {
            features.push_back("(" + plowedStr + ")");
        }
    }

    return features;
}

std::vector<std::string> SidePanelWidget::getTerrainResourceStrings(int tileX, int tileY, const GameState& state,
                                                                    const Colonize::GameData* gameData,
                                                                    const LabelManager* labels) {
    std::vector<std::string> resources;
    if (tileX < 1 || tileX >= state.getMapWidth() - 1 || tileY < 1 || tileY >= state.getMapHeight() - 1) {
        return resources;
    }

    auto getResStr = [&](size_t idx, const std::string& fallback) -> std::string {
        if (gameData && idx < gameData->getResources().size()) {
            return "(" + gameData->getResources()[idx].name + ")";
        }
        return "(" + fallback + ")";
    };

    const uint8_t l0 = state.getTile(0, tileX, tileY).full;
    const uint8_t l1 = state.getTile(1, tileX, tileY).full;
    const uint8_t l2 = state.getTile(2, tileX, tileY).full;
    const uint8_t forestBits = l0 & Colonize::TerrainFeature::ForestMask;
    const bool isWater = (forestBits == Colonize::TerrainFeature::Sea);
    const bool isForest = (forestBits == Colonize::TerrainFeature::LightForest || forestBits == Colonize::TerrainFeature::HeavyForest);
    const bool isDepleted = (l1 & 0x04) != 0;

    const uint8_t offsetByte = state.getTail().getMapFeatureSeed();
    const int prime = (offsetByte != 0) ? (offsetByte & 0x0F) : 8;
    const int lcr = (offsetByte != 0) ? ((offsetByte >> 4) & 0x0F) : 7;

    // 1. Lost City Rumors
    if (!isWater) {
        static const int rumorPatterns[4][4] = {
            {2, 19, 96, 113}, {36, 53, 70, 87}, {10, 27, 104, 121}, {44, 61, 78, 95}
        };
        const int rVal = (tileX + 64 * lcr + 68 * prime + (tileY / 4) * 12) % 128;
        const int rowMod = tileY % 4;
        bool isRumor = false;
        for (int i = 0; i < 4; ++i) {
            if (rumorPatterns[rowMod][i] == rVal) {
                isRumor = true;
                break;
            }
        }
        if (isRumor) {
            const uint8_t explorer = (l2 >> 4) & 0x0F;
            if (explorer == 0x0F) {
                std::string rumorText = "Lost City Rumor";
                if (labels) {
                    std::string l = labels->getLabel("MISC", 15);
                    if (!l.empty()) rumorText = l;
                }
                resources.push_back("(" + rumorText + ")");
                return resources;
            }
        }
    }

    // 2. Prime Resources
    static const int primePatterns[4][8] = {
        {0, 10, 17, 27, 34, 40, 51, 57},
        {4, 14, 21, 31, 38, 44, 55, 61},
        {2, 8, 19, 25, 32, 42, 49, 59},
        {6, 12, 23, 29, 36, 46, 53, 63}
    };
    const int rowMod = tileY % 4;

    if (isForest) {
        const int fVal = (tileX + 4 * prime + (tileY / 4) * 12 + 60) % 64;
        bool isPrime = false;
        for (int i = 0; i < 8; ++i) {
            if (primePatterns[rowMod][i] == fVal) {
                isPrime = true;
                break;
            }
        }
        if (isPrime && !isDepleted) {
            const int baseType = l0 & 0x07;
            switch (baseType) {
                case 0: resources.push_back(getResStr(9, "Game")); break;
                case 1: resources.push_back(getResStr(1, "Oasis")); break;
                case 2: resources.push_back(getResStr(8, "Beaver")); break;
                case 3: resources.push_back(getResStr(9, "Game")); break;
                case 4: resources.push_back(getResStr(10, "Prime Timber")); break;
                case 5: resources.push_back(getResStr(11, "Prime Timber")); break;
                case 6: resources.push_back(getResStr(6, "Minerals")); break;
                case 7: resources.push_back(getResStr(6, "Minerals")); break;
                default: break;
            }
        }
    } else {
        const int uVal = (tileX + 4 * prime + (tileY / 4) * 12) % 64;
        bool isPrime = false;
        for (int i = 0; i < 8; ++i) {
            if (primePatterns[rowMod][i] == uVal) {
                isPrime = true;
                break;
            }
        }
        if (isPrime) {
            if (isWater) {
                if (!isDepleted) {
                    bool nearLand = false;
                    for (int dy = -2; dy <= 2 && !nearLand; ++dy) {
                        for (int dx = -2; dx <= 2; ++dx) {
                            int nx = tileX + dx;
                            int ny = tileY + dy;
                            if (nx >= 1 && nx < state.getMapWidth() - 1 && ny >= 1 && ny < state.getMapHeight() - 1) {
                                uint8_t nTerrain = state.getTile(0, nx, ny).full;
                                if ((nTerrain & Colonize::TerrainFeature::Sea) != Colonize::TerrainFeature::Sea) {
                                    nearLand = true;
                                    break;
                                }
                            }
                        }
                    }
                    if (nearLand) {
                        resources.push_back(getResStr(7, "Fishery"));
                    }
                }
                return resources;
            }

            const bool isMountain = (l0 & 0xA0) == 0xA0;
            const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
            if (isMountain) {
                resources.push_back(isDepleted ? getResStr(0, "Depleted Mine") : getResStr(12, "Silver Deposit"));
            } else if (isHill) {
                resources.push_back(getResStr(13, "Ore Deposit"));
            } else if (!isDepleted) {
                const int baseType = l0 & 0x07;
                switch (baseType) {
                    case 0: resources.push_back(getResStr(6, "Minerals")); break;
                    case 1: resources.push_back(getResStr(1, "Oasis")); break;
                    case 2: resources.push_back(getResStr(2, "Wheat")); break;
                    case 3: resources.push_back(getResStr(3, "Prime Cotton")); break;
                    case 4: resources.push_back(getResStr(4, "Prime Tobacco")); break;
                    case 5: resources.push_back(getResStr(5, "Prime Sugar")); break;
                    case 6: resources.push_back(getResStr(6, "Minerals")); break;
                    case 7: resources.push_back(getResStr(6, "Minerals")); break;
                    default: break;
                }
            }
        }
    }

    return resources;
}

int SidePanelWidget::getColonySpriteIndex(uint8_t stockadeLevel) {
    return EntityRenderer::getColonySpriteIndex(stockadeLevel);
}

int SidePanelWidget::getIndianVillageSpriteIndex(uint8_t nation) {
    return EntityRenderer::getIndianVillageSpriteIndex(nation);
}

int SidePanelWidget::getCargoSpriteIndex(int cargoType, int16_t quantity) {
    if (cargoType < 0 || cargoType >= 16) return -1;
    return (quantity >= 100) ? (22 + cargoType) : (38 + cargoType);
}

std::vector<std::pair<int, int16_t>> SidePanelWidget::selectTopColonyCargos(const int16_t stock[16]) {
    struct CargoItem {
        int type = 0;
        int16_t qty = 0;
    };
    std::vector<CargoItem> validCargos;
    for (int i = 0; i < 16; ++i) {
        if (stock[i] > 0) {
            validCargos.push_back({i, stock[i]});
        }
    }
    std::stable_sort(validCargos.begin(), validCargos.end(), [](const CargoItem& a, const CargoItem& b) {
        if (a.qty != b.qty) return a.qty > b.qty;
        return a.type < b.type;
    });
    if (validCargos.size() > 5) {
        validCargos.resize(5);
    }
    std::vector<std::pair<int, int16_t>> result;
    result.reserve(validCargos.size());
    for (const auto& item : validCargos) {
        result.emplace_back(item.type, item.qty);
    }
    return result;
}

std::string SidePanelWidget::getNativeHabitationType(uint8_t nation, bool isCapital, const Colonize::GameData* gameData) {
    if (isCapital) {
        return "Capital";
    }
    const int normalized = (nation >= 4) ? (nation - 4) : nation;
    if (gameData && normalized < static_cast<int>(gameData->getTribes().size())) {
        int tech = gameData->getTribes()[normalized].techLevel;
        if (tech < static_cast<int>(gameData->getCivLevels().size())) {
            return gameData->getCivLevels()[tech].settlementName;
        }
    }
    if (normalized == 0 || normalized == 1) return "City";
    if (normalized >= 2 && normalized <= 4) return "Village";
    return "Camp";
}

std::string SidePanelWidget::getEndOfTurnLabel(const LabelManager* labels, const Colonize::GameData* gameData) {
    return resolveSectionLabel(labels, gameData, "MISC", 2, "");
}

uint8_t SidePanelWidget::getEndOfTurnBlinkColorIndex(bool blinkVisible) {
    return blinkVisible ? PaletteIndex::White : PaletteIndex::Black;
}

std::string SidePanelWidget::getWaitingForTurnLabel(const LabelManager* labels, const Colonize::GameData* gameData) {
    constexpr size_t kMiscWaitingForTurnIndex = 222;
    return resolveSectionLabel(labels, gameData, "MISC", kMiscWaitingForTurnIndex, "");
}

std::string SidePanelWidget::getPressSpaceToSkipLabel(const LabelManager* labels, const Colonize::GameData* gameData) {
    constexpr size_t kMiscPressSpaceToSkipIndex = 223;
    return resolveSectionLabel(labels, gameData, "MISC", kMiscPressSpaceToSkipIndex, "");
}

std::string SidePanelWidget::getForeignTurnFactionName(int owner, const Colonize::GameData* gameData) {
    if (owner >= 0 && owner < 4) {
        if (gameData && owner < static_cast<int>(gameData->getCountries().size())) {
            const std::string& name = gameData->getCountries()[owner].name;
            if (!name.empty()) {
                return name;
            }
        }
        return "";
    }
    if (owner >= 4 && owner < 12) {
        const int tribeIdx = owner - 4;
        if (gameData && tribeIdx < static_cast<int>(gameData->getTribes().size())) {
            const std::string& name = gameData->getTribes()[tribeIdx].pluralName;
            if (!name.empty()) {
                return name;
            }
        }
        return "";
    }
    return "";
}

uint8_t SidePanelWidget::getForeignTurnColorIndex(int owner, const Colonize::GameData* gameData) {
    if (owner >= 0 && owner < 4) {
        static constexpr uint8_t kDefaultEuroIndices[4] = {
            PaletteIndex::NationEngland,
            PaletteIndex::NationFrance,
            PaletteIndex::NationSpain,
            PaletteIndex::NationNetherlands
        };
        if (gameData && owner < static_cast<int>(gameData->getCountries().size())) {
            return static_cast<uint8_t>(gameData->getCountries()[owner].colorIndex);
        }
        return kDefaultEuroIndices[owner];
    }
    if (owner >= 4 && owner < 12) {
        const int tribeIdx = owner - 4;
        static constexpr uint8_t kDefaultTribeIndices[8] = {
            PaletteIndex::TribeInca,
            PaletteIndex::TribeAztec,
            PaletteIndex::TribeArawak,
            PaletteIndex::TribeIroquois,
            PaletteIndex::TribeCherokee,
            PaletteIndex::TribeApache,
            PaletteIndex::TribeSioux,
            PaletteIndex::TribeTupi
        };
        if (gameData && tribeIdx < static_cast<int>(gameData->getTribes().size())) {
            return static_cast<uint8_t>(gameData->getTribes()[tribeIdx].colorIndex);
        }
        return kDefaultTribeIndices[tribeIdx];
    }
    return PaletteIndex::Black;
}

uint8_t SidePanelWidget::getForeignTurnDarkColorIndex(int owner, const Colonize::GameData* gameData) {
    if (owner >= 0 && owner < 4) {
        static constexpr uint8_t kDefaultEuroDarkIndices[4] = {
            PaletteIndex::NationEnglandDark,
            PaletteIndex::NationFranceDark,
            PaletteIndex::NationSpainDark,
            PaletteIndex::NationNetherlandsDark
        };
        if (gameData && owner < static_cast<int>(gameData->getCountries().size())) {
            const uint8_t lightIdx = static_cast<uint8_t>(gameData->getCountries()[owner].colorIndex);
            return (lightIdx >= 8) ? static_cast<uint8_t>(lightIdx - 8) : kDefaultEuroDarkIndices[owner];
        }
        return kDefaultEuroDarkIndices[owner];
    }
    if (owner >= 4 && owner < 12) {
        static constexpr uint8_t kDefaultTribeDarkIndices[8] = {
            PaletteIndex::TribeIncaDark,
            PaletteIndex::TribeAztecDark,
            PaletteIndex::TribeArawakDark,
            PaletteIndex::TribeIroquoisDark,
            PaletteIndex::TribeCherokeeDark,
            PaletteIndex::TribeApacheDark,
            PaletteIndex::TribeSiouxDark,
            PaletteIndex::TribeTupiDark
        };
        return kDefaultTribeDarkIndices[owner - 4];
    }
    return PaletteIndex::Black;
}

void SidePanelWidget::renderForeignTurnIndicator(SDL_Renderer* renderer, AssetManager* assetManager,
                                                 const Colonize::Font* tinyFont, FontManager* fontManager,
                                                 LabelManager* labelManager,
                                                 const Colonize::GameData* gameData, const PanelLayout& layout) {
    if (_foreignTurnOwner < 0 || !renderer) {
        return;
    }

    const int stripeLocalY = std::max(kContextStartOffsetY, layout.virtualHeight - kForeignTurnStripeHeight);
    const int stripeScreenX = layout.toScreenX(kVirtualDividerThickness);
    const int stripeScreenW = std::max(1, (layout.screenX + layout.screenW) - stripeScreenX);
    const int stripeScreenY = layout.toScreenY(stripeLocalY);
    const int stripeScreenH = std::max(1, (layout.screenY + layout.screenH) - stripeScreenY);

    // Status lines below Gold/Tax: "Waiting for your turn" and optional gold "(Press space to skip)"
    if (tinyFont) {
        int curLocalY = kContextStartOffsetY;
        const int lineStep = std::max(7, static_cast<int>(tinyFont->getMaxHeight()) + 1);
        const std::string waitingStr = getWaitingForTurnLabel(labelManager, gameData);
        if (!waitingStr.empty()) {
            const SDL_Color greenCol = getPaletteColor(assetManager, fontManager, PaletteIndex::TextGreen);
            const auto lines = wrapPanelTextLines(tinyFont, waitingStr, kHeaderMaxTextWidth);
            for (const auto& line : lines) {
                if (curLocalY + lineStep > stripeLocalY) {
                    break;
                }
                drawPanelText(renderer, tinyFont, line, layout, kContentLeftPad, curLocalY, greenCol);
                curLocalY += lineStep;
            }
        }
        if (_canSkipForeignTurn) {
            const std::string skipStr = getPressSpaceToSkipLabel(labelManager, gameData);
            if (!skipStr.empty()) {
                const SDL_Color goldCol = getPaletteColor(assetManager, fontManager, PaletteIndex::GoldEmphasis);
                const auto lines = wrapPanelTextLines(tinyFont, skipStr, kHeaderMaxTextWidth);
                for (const auto& line : lines) {
                    if (curLocalY + lineStep > stripeLocalY) {
                        break;
                    }
                    drawPanelText(renderer, tinyFont, line, layout, kContentLeftPad, curLocalY, goldCol);
                    curLocalY += lineStep;
                }
            }
        }
    }

    const SDL_Color stripeCol = getPaletteColor(
        assetManager, fontManager, getForeignTurnColorIndex(_foreignTurnOwner, gameData));
    drawFilledRect(renderer, stripeCol, SDL_Rect{stripeScreenX, stripeScreenY, stripeScreenW, stripeScreenH});

    const std::string factionName = getForeignTurnFactionName(_foreignTurnOwner, gameData);
    if (!factionName.empty() && tinyFont) {
        const int innerW = kVirtualWidth - kVirtualDividerThickness;
        const int textW = tinyFont->measureTextWidth(factionName);
        const int fontH = static_cast<int>(tinyFont->getMaxHeight());
        const int textLocalX = kVirtualDividerThickness + std::max(0, (innerW - textW) / 2);
        const int textLocalY = stripeLocalY + std::max(0, (kForeignTurnStripeHeight - fontH) / 2);
        const SDL_Color darkCol = getPaletteColor(
            assetManager, fontManager, getForeignTurnDarkColorIndex(_foreignTurnOwner, gameData));
        drawPanelText(renderer, tinyFont, factionName, layout, textLocalX, textLocalY, darkCol, true);
    }
}

// ============================================================================
// Main Rendering & Sub-Component Routines
// ============================================================================

void SidePanelWidget::drawPanelText(SDL_Renderer* renderer, const Colonize::Font* font,
                                    const std::string& text, const PanelLayout& layout,
                                    int localX, int localY, SDL_Color color, bool flatColor) {
    if (!font || text.empty()) return;

    if (layout.scaleX != _cachedTextScaleX || layout.scaleY != _cachedTextScaleY ||
        _textTextureCache.size() >= 256) {
        for (auto& [_, item] : _textTextureCache) {
            if (item.texture) {
                SDL_DestroyTexture(item.texture);
            }
        }
        _textTextureCache.clear();
        _cachedTextScaleX = layout.scaleX;
        _cachedTextScaleY = layout.scaleY;
    }

    const std::string cacheKey = text + "_" + std::to_string(color.r) + "_" + std::to_string(color.g) + "_" +
                                 std::to_string(color.b) + "_" + std::to_string(layout.scaleX) + "_" +
                                 std::to_string(layout.scaleY) + (flatColor ? "_flat" : "_shad");

    SDL_Texture* texture = nullptr;
    auto it = _textTextureCache.find(cacheKey);
    int texW = 0;
    int texH = 0;

    if (it != _textTextureCache.end()) {
        texture = it->second.texture;
        texW = it->second.width;
        texH = it->second.height;
    } else {
        Colonize::TextRenderOptions opts;
        opts.textColor = SDLUtil::toRGBA(color);
        if (flatColor) {
            opts.highlightColor = opts.textColor;
            opts.shadowColor = opts.textColor;
        } else {
            const SDL_Color brown = _screen.getColor(PaletteIndex::BrownHighlight);
            const SDL_Color black = _screen.getColor(PaletteIndex::Black);
            opts.highlightColor = SDLUtil::toRGBA(brown);
            opts.shadowColor = SDLUtil::toRGBA(black);
        }

        Colonize::RenderedText rt = font->renderText(text, opts);
        texW = static_cast<int>(std::lround(rt.width * layout.scaleX));
        texH = static_cast<int>(std::lround(rt.height * layout.scaleY));
        if (texW <= 0 || texH <= 0) return;

        texture = SDLUtil::createTextureFromRenderedText(renderer, rt);
        if (!texture) return;
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        _textTextureCache[cacheKey] = {texture, texW, texH};
    }

    const SDL_Rect dstRect{
        layout.toScreenX(localX),
        layout.toScreenY(localY),
        texW,
        texH
    };
    SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
}

void SidePanelWidget::renderUnitCompositeIcon(SDL_Renderer* renderer, const CachedSpriteSheet& icons,
                                             const Colonize::Font* tinyFont, const Colonize::UnitData& unit,
                                             const PanelLayout& layout, int localX, int localY,
                                             const Colonize::Palette* palette, const Colonize::GameData* gameData) {
    const int humanNation = _gameState ? _gameState->getHumanPlayerIndex() : -1;
    _unitRenderer.render(renderer, icons, tinyFont, unit,
                         layout.toScreenX(localX), layout.toScreenY(localY),
                         1.0f, layout.scaleX, layout.scaleY,
                         false, palette, gameData, humanNation);
}

void SidePanelWidget::renderSettlementBlock(SDL_Renderer* renderer, AssetManager* assetManager,
                                           const Colonize::Font* tinyFont, FontManager* fontManager,
                                           LabelManager* labelManager,
                                           const Colonize::GameData* gameData, int tileX, int tileY,
                                           const PanelLayout& layout, int& curLocalY,
                                           bool activeUnitOnColony) {
    if (!_gameState) return;

    auto icons = assetManager ? assetManager->loadSpriteSheet("ICONS.SS") : nullptr;

    const SDL_Color greenCol = getPaletteColor(assetManager, fontManager, PaletteIndex::TextGreen);
    const Colonize::Palette* palette = (fontManager && fontManager->getPalette()) ? fontManager->getPalette().get() :
        (assetManager && assetManager->getDefaultPalette() ? assetManager->getDefaultPalette().get() : nullptr);
    (void)activeUnitOnColony;

    // 1. Check for Colony
    const Colonize::ColonyData* colony = _gameState->getColonyAt(tileX, tileY);

    if (colony) {
        // Settlement icon at (kContentLeftPad, curLocalY)
        const int iconLocalX = kContentLeftPad;
        const int iconLocalY = curLocalY;
        if (icons) {
            ColonyRenderOptions opts;
            opts.zoomFactor = 1.0f;
            opts.scaleX = layout.scaleX;
            opts.scaleY = layout.scaleY;
            opts.centerOverCell = false;
            opts.targetInScreenPixels = true;
            SettlementRenderer::renderColony(renderer, *icons, colony->buildings.stockade, colony->nation,
                                             layout.toScreenX(iconLocalX), layout.toScreenY(iconLocalY), opts);
        }

        // Colony name at kSettlementTextOffsetX, bottom-aligned with icon (icon height 16, font height 6 -> Y = curLocalY + 10)
        drawPanelText(renderer, tinyFont, colony->name, layout, kSettlementTextOffsetX, iconLocalY + 10, greenCol);

        curLocalY = iconLocalY + 16 + 8;

        // Player's colony: "With:" + goods icons
        const bool isPlayerColony = (colony->nation == static_cast<uint8_t>(_gameState->getHumanNation()));
        if (isPlayerColony) {
            const std::string withLabel = resolveSectionLabel(labelManager, gameData, "INFO", 2, "With:");

            auto validCargos = selectTopColonyCargos(colony->stock);
            if (!validCargos.empty()) {
                drawPanelText(renderer, tinyFont, withLabel, layout, kContentLeftPad, curLocalY, greenCol);

                int withW = tinyFont ? tinyFont->measureTextWidth(withLabel) : 20;
                int goodsLocalX = kContentLeftPad + withW + 2;
                if (icons) {
                    for (const auto& item : validCargos) {
                        // Normal icon if quantity >= 100 (22..37), grayed out if < 100 (38..53)
                        const int cargoSpriteIdx = getCargoSpriteIndex(item.first, item.second);
                        if (cargoSpriteIdx >= 0) {
                            drawSpriteAtBaseline(renderer, *icons, static_cast<size_t>(cargoSpriteIdx),
                                                 layout, goodsLocalX, curLocalY + 10);
                        }
                    }
                }
                curLocalY += 12;
            }
        }

        return;
    }

    // 2. Check for Native Village
    const Colonize::TribeData* tribe = nullptr;
    int villageIdx = -1;
    const auto& tribes = _gameState->getTribes();
    for (size_t i = 0; i < tribes.size(); ++i) {
        if (tribes[i].x == tileX && tribes[i].y == tileY) {
            tribe = &tribes[i];
            villageIdx = static_cast<int>(i);
            break;
        }
    }

    if (tribe) {
        const int iconLocalX = kContentLeftPad;
        const int iconLocalY = curLocalY;
        if (icons) {
            int exclamCount = 0;
            uint8_t exclamColor = PaletteIndex::SelectionGreen;
            int rivalNation = -1;
            int threatVal = -1;
            const int humanNation = _gameState->getHumanPlayerIndex();
            if (humanNation >= 0 && villageIdx >= 0) {
                Colonize::GameData fallbackData;
                const auto* threatGd = gameData ? gameData : &fallbackData;
                exclamCount = NativeSystem::getExclamCount(*_gameState, villageIdx, static_cast<uint8_t>(humanNation));
                exclamColor = NativeSystem::getExclamColor(*_gameState, villageIdx, static_cast<uint8_t>(humanNation));
                rivalNation = NativeSystem::getRivalAlarmNation(*_gameState, villageIdx, static_cast<uint8_t>(humanNation));
                int hatedNation = NativeSystem::calculateVillageThreat(*_gameState, *threatGd, villageIdx, &threatVal);
                if (hatedNation != humanNation) {
                    threatVal = 0;
                }
            }
            VillageRenderOptions opts;
            opts.zoomFactor = 1.0f;
            opts.scaleX = layout.scaleX;
            opts.scaleY = layout.scaleY;
            opts.centerOverCell = false;
            opts.targetInScreenPixels = true;
            opts.palette = palette;
            opts.gameData = gameData;
            opts.exclamCount = exclamCount;
            opts.exclamColor = exclamColor;
            opts.rivalNationBg = rivalNation;
            opts.exclamThreatValue = threatVal;
            SettlementRenderer::renderIndianVillage(renderer, *icons, tribe->nation, tribe->mission, tribe->state.capital != 0,
                                                    layout.toScreenX(iconLocalX), layout.toScreenY(iconLocalY), opts);
        }

        // Text at kSettlementTextOffsetX: Line 1 = {Nation}, Line 2 = {Type of habitation}
        const int normNat = (tribe->nation >= 4) ? (tribe->nation - 4) : tribe->nation;
        std::string tribeNation = "Indian";
        if (gameData && normNat < static_cast<int>(gameData->getTribes().size())) {
            tribeNation = gameData->getTribes()[normNat].singularName;
        } else {
            static const char* kIndianTribes[] = {"Inca", "Aztec", "Arawak", "Iroquois", "Cherokee", "Apache", "Sioux", "Tupi"};
            tribeNation = (normNat < 8) ? kIndianTribes[normNat] : "Indian";
        }

        const std::string habitation = getNativeHabitationType(tribe->nation, tribe->state.capital != 0, gameData);

        drawPanelText(renderer, tinyFont, tribeNation, layout, kSettlementTextOffsetX, iconLocalY + 4, greenCol);
        drawPanelText(renderer, tinyFont, habitation, layout, kSettlementTextOffsetX, iconLocalY + 10, greenCol);

        curLocalY = iconLocalY + 16 + 8;

        // Mission notice (e.g. "Dutch Mission")
        if (tribe->mission >= 0 && tribe->mission != -1 && static_cast<uint8_t>(tribe->mission) != 0xFF) {
            const int missionNation = tribe->mission & 0x03;
            static const char* kEuroNats[] = {"English", "French", "Spanish", "Dutch"};
            std::string euroNat = kEuroNats[missionNation];
            if (gameData && missionNation < static_cast<int>(gameData->getCountries().size())) {
                euroNat = gameData->getCountries()[missionNation].nationality;
            }

            std::string missionWord = "Mission";
            if (labelManager) {
                std::string m = labelManager->getLabel("MISC", 27);
                if (!m.empty()) missionWord = m;
            } else if (gameData && gameData->hasLabelSection("MISC")) {
                auto lines = gameData->getLabelSectionLines("MISC");
                if (lines.size() > 27 && !lines[27].empty()) missionWord = lines[27];
            }
            while (!missionWord.empty() && std::isspace(static_cast<unsigned char>(missionWord.back()))) {
                missionWord.pop_back();
            }

            const std::string missionStr = euroNat + " " + missionWord;
            drawPanelText(renderer, tinyFont, missionStr, layout, kContentLeftPad, curLocalY, greenCol);
            curLocalY += 7;
        }

        // Alarmed notice (e.g. "Alarmed by English")
        int alarmedNation = -1;
        Colonize::GameData fallbackData;
        const auto* threatGd = gameData ? gameData : &fallbackData;
        int threatVal = 0;
        int threatNation = (villageIdx >= 0)
            ? NativeSystem::calculateVillageThreat(*_gameState, *threatGd, villageIdx, &threatVal)
            : -1;

        if (threatNation >= 0 && threatVal > 0) {
            alarmedNation = threatNation;
        } else if (tribe->hasAnyAlarm()) {
            if (threatNation >= 0) {
                alarmedNation = threatNation;
            } else {
                int maxAlarm = 0;
                for (int p = 0; p < 4; ++p) {
                    if (tribe->getAlarm(p) > maxAlarm) {
                        maxAlarm = tribe->getAlarm(p);
                        alarmedNation = p;
                    }
                }
                if (alarmedNation < 0) {
                    // Find threatening nation from highest aggression
                    int maxAggr = 0;
                    const auto& rel = _gameState->getIndianRelations()[std::clamp(normNat, 0, 7)];
                    for (int p = 0; p < 4; ++p) {
                        if (rel.aggr[p].aggr > maxAggr) {
                            maxAggr = rel.aggr[p].aggr;
                            alarmedNation = p;
                        }
                    }
                }
            }
        }
        if (alarmedNation >= 0) {
            static const char* kEuroNats[] = {"English", "French", "Spanish", "Dutch"};
            std::string nat = kEuroNats[alarmedNation];
            if (gameData && alarmedNation < static_cast<int>(gameData->getCountries().size())) {
                nat = gameData->getCountries()[alarmedNation].nationality;
            }

            std::string alarmedLabel = "Alarmed by";
            if (labelManager) {
                std::string l = labelManager->getLabel("MISC", 39);
                if (!l.empty()) alarmedLabel = l;
            } else if (gameData && gameData->hasLabelSection("MISC")) {
                auto lines = gameData->getLabelSectionLines("MISC");
                if (lines.size() > 39 && !lines[39].empty()) alarmedLabel = lines[39];
            }
            while (!alarmedLabel.empty() && std::isspace(static_cast<unsigned char>(alarmedLabel.back()))) {
                alarmedLabel.pop_back();
            }

            const std::string alarmedStr = alarmedLabel + " " + nat;
            drawPanelText(renderer, tinyFont, alarmedStr, layout, kContentLeftPad, curLocalY, greenCol);
            curLocalY += 7;
        }
    }
}

void SidePanelWidget::renderActiveUnitContext(SDL_Renderer* renderer, AssetManager* assetManager,
                                             const Colonize::Font* tinyFont, FontManager* fontManager,
                                             LabelManager* labelManager,
                                             const Colonize::GameData* gameData, const Colonize::UnitData& unit,
                                             const PanelLayout& layout, int& curLocalY) {
    auto icons = assetManager ? assetManager->loadSpriteSheet("ICONS.SS") : nullptr;

    const SDL_Color greenCol = getPaletteColor(assetManager, fontManager, PaletteIndex::TextGreen);
    const SDL_Color goldCol = getPaletteColor(assetManager, fontManager, PaletteIndex::GoldEmphasis);

    const Colonize::Palette* palette = (fontManager && fontManager->getPalette()) ? fontManager->getPalette().get() :
        (assetManager && assetManager->getDefaultPalette() ? assetManager->getDefaultPalette().get() : nullptr);

    // 1. Unit icon at (kContentLeftPad, curLocalY) (virtual 16x16)
    if (icons) {
        renderUnitCompositeIcon(renderer, *icons, tinyFont, unit, layout, kContentLeftPad, curLocalY, palette, gameData);
    }

    // 2. Moves and Locat at kActiveUnitTextOffsetX, centered vertically on the 16px icon
    const std::string movesStr = formatUnitMovesString(unit, labelManager, gameData);
    const std::string locatStr = formatLocationString(unit.x, unit.y, labelManager, gameData);

    drawPanelText(renderer, tinyFont, movesStr, layout, kActiveUnitTextOffsetX, curLocalY + 2, greenCol);
    drawPanelText(renderer, tinyFont, locatStr, layout, kActiveUnitTextOffsetX, curLocalY + 9, greenCol);

    curLocalY += 16 + 2; // 2px underneath the unit icon

    // 3. {Nation} {Type of unit}
    const std::string nationTypeStr = formatUnitNationAndType(unit, gameData);
    drawPanelText(renderer, tinyFont, nationTypeStr, layout, kContentLeftPad, curLocalY, greenCol);
    curLocalY += 7;

    // 4. Profession / Veteran status
    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
        const std::string profStr = formatColonistProfession(unit, gameData);
        drawPanelText(renderer, tinyFont, profStr, layout, kContentLeftPad, curLocalY, greenCol);
        curLocalY += 7;
    } else if ((unit.type == static_cast<uint8_t>(Colonize::UnitType::Soldier) &&
                unit.profession == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier)) ||
               (unit.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) &&
                (unit.profession == static_cast<uint8_t>(Colonize::Profession::VeteranSoldier) ||
                 unit.profession == static_cast<uint8_t>(Colonize::Profession::VeteranDragoon)))) {
        std::string veteranStr = "Veteran";
        if (labelManager) {
            std::string v = labelManager->getLabel("MISC", 65);
            if (!v.empty()) veteranStr = v;
        } else if (gameData && gameData->hasLabelSection("MISC")) {
            auto lines = gameData->getLabelSectionLines("MISC");
            if (lines.size() > 65 && !lines[65].empty()) veteranStr = lines[65];
        }
        while (!veteranStr.empty() && std::isspace(static_cast<unsigned char>(veteranStr.back()))) {
            veteranStr.pop_back();
        }
        drawPanelText(renderer, tinyFont, veteranStr, layout, kContentLeftPad, curLocalY, goldCol);
        curLocalY += 7;
    }

    // 5. Orders line (written in gold)
    const std::string orderStr = formatUnitOrderString(unit, _gameState, gameData);
    const auto orderLines = wrapPanelTextLines(tinyFont, orderStr, kVirtualWidth - kContentLeftPad - 2);
    for (const auto& line : orderLines) {
        drawPanelText(renderer, tinyFont, line, layout, kContentLeftPad, curLocalY, goldCol);
        curLocalY += 7;
    }

    // 6. Terrain type, features, and resources
    const std::string terrainTypeStr = "(" + getTerrainTypeName(unit.x, unit.y, *_gameState, gameData) + ")";
    drawPanelText(renderer, tinyFont, terrainTypeStr, layout, kContentLeftPad, curLocalY, greenCol);
    curLocalY += 7;

    const auto features = getTerrainFeatureStrings(unit.x, unit.y, *_gameState, gameData, labelManager, false);
    for (const auto& feat : features) {
        drawPanelText(renderer, tinyFont, feat, layout, kContentLeftPad, curLocalY, greenCol);
        curLocalY += 7;
    }

    const auto resources = getTerrainResourceStrings(unit.x, unit.y, *_gameState, gameData, labelManager);
    for (const auto& res : resources) {
        drawPanelText(renderer, tinyFont, res, layout, kContentLeftPad, curLocalY, greenCol);
        curLocalY += 7;
    }

    // 7. Carrier Commodity Cargo ("With:") & Passenger Tracking
    std::vector<int> activeCarrierPassengers;
    bool drewCarrierWith = false;
    const int activeUnitIdx = _gameState ? _gameState->getActiveUnitIndex() : -1;
    const int carrierCap = Colony::getCarrierCargoCapacity(unit, gameData);
    if (carrierCap > 0 && _gameState && activeUnitIdx >= 0) {
        activeCarrierPassengers = gameData ? MovementSystem::getContainedUnits(*_gameState, *gameData, activeUnitIdx)
                                           : MovementSystem::getContainedUnits(*_gameState, activeUnitIdx);
        const int activeHolds = unit.getActiveCommodityHoldCount();
        bool hasCargo = false;
        for (int s = 0; s < activeHolds; ++s) {
            if (unit.cargoHold[s] > 0) {
                hasCargo = true;
                break;
            }
        }
        if (hasCargo) {
            curLocalY += 3;
            const std::string withLabel = resolveSectionLabel(labelManager, gameData, "INFO", 2, "With:");

            drawPanelText(renderer, tinyFont, withLabel, layout, kContentLeftPad, curLocalY + 2, greenCol);
            const int withW = tinyFont ? tinyFont->measureTextWidth(withLabel) : 20;
            int goodsLocalX = kContentLeftPad + withW + 2;

            if (icons) {
                for (int s = 0; s < activeHolds; ++s) {
                    if (unit.cargoHold[s] > 0) {
                        const uint8_t cType = unit.getCargoItem(s);
                        const uint8_t qty = unit.cargoHold[s];
                        const int cargoSpriteIdx = getCargoSpriteIndex(cType, qty);
                        if (cargoSpriteIdx >= 0) {
                            drawSpriteAtBaseline(renderer, *icons, static_cast<size_t>(cargoSpriteIdx),
                                                 layout, goodsLocalX, curLocalY + 10);
                        }
                    }
                }
            }

            curLocalY += 12;
            drewCarrierWith = true;
        }
    }

    // 8. If active unit is on a colony or native village tile, render settlement display
    const bool onSettlement = (_gameState->getColonyAt(unit.x, unit.y) != nullptr) ||
                              (_gameState->getTribeAt(unit.x, unit.y) != nullptr);
    if (onSettlement) {
        if (!drewCarrierWith) {
            curLocalY += 3;
        }
        renderSettlementBlock(renderer, assetManager, tinyFont, fontManager, labelManager, gameData,
                              unit.x, unit.y, layout, curLocalY, true);
        curLocalY += 1;
    } else if (!drewCarrierWith) {
        curLocalY += 3;
    }

    // 9. Carried passengers & other units on the same tile
    renderTileUnitList(renderer, assetManager, tinyFont, palette, labelManager, gameData,
                       unit.x, unit.y, layout, curLocalY, activeUnitIdx, nullptr,
                       activeCarrierPassengers.empty() ? nullptr : &activeCarrierPassengers);
}

void SidePanelWidget::renderTileUnitList(SDL_Renderer* renderer, AssetManager* assetManager,
                                         const Colonize::Font* tinyFont, const Colonize::Palette* palette,
                                         LabelManager* labelManager, const Colonize::GameData* gameData,
                                         int tileX, int tileY, const PanelLayout& layout, int& curLocalY,
                                         int excludeUnitIdx, const std::unordered_set<int>* excludeSet,
                                         const std::vector<int>* prioritizeUnits) {
    if (!_gameState) return;

    auto icons = assetManager ? assetManager->loadSpriteSheet("ICONS.SS") : nullptr;
    const SDL_Color goldCol = getPaletteColor(assetManager, nullptr, PaletteIndex::GoldEmphasis);
    const SDL_Color greenCol = getPaletteColor(assetManager, nullptr, PaletteIndex::TextGreen);
    const auto& units = _gameState->getUnits();
    const int humanNation = _gameState->getHumanPlayerIndex();
    const int fontH = tinyFont ? static_cast<int>(tinyFont->getMaxHeight()) : 6;
    const int effectiveBottom = _awaitingEndOfTurn ? (layout.virtualHeight - 2 - fontH - 2) : layout.virtualHeight;

    std::vector<int> tileUnitIndices;
    for (int i = 0; i < static_cast<int>(units.size()); ++i) {
        if (i == excludeUnitIdx) continue;
        if (excludeSet && excludeSet->count(i) > 0) continue;
        const auto& u = units[i];
        if (u.type != 0xFF && !u.isInEuropeOrTransit() && u.x == tileX && u.y == tileY) {
            tileUnitIndices.push_back(i);
        }
    }

    std::vector<int> sortedIndices;
    sortedIndices.reserve(tileUnitIndices.size());
    if (prioritizeUnits && !prioritizeUnits->empty()) {
        std::unordered_set<int> tileSet(tileUnitIndices.begin(), tileUnitIndices.end());
        std::unordered_set<int> added;
        for (int pIdx : *prioritizeUnits) {
            if (tileSet.count(pIdx) > 0 && added.insert(pIdx).second) {
                sortedIndices.push_back(pIdx);
            }
        }
        std::vector<int> remainingIndices;
        remainingIndices.reserve(tileUnitIndices.size());
        for (int idx : tileUnitIndices) {
            if (added.count(idx) == 0) {
                remainingIndices.push_back(idx);
            }
        }
        const auto sortedRemaining = sortUnitsForTileSelection(*_gameState, gameData, remainingIndices);
        sortedIndices.insert(sortedIndices.end(), sortedRemaining.begin(), sortedRemaining.end());
    } else {
        sortedIndices = sortUnitsForTileSelection(*_gameState, gameData, tileUnitIndices);
    }

    for (int idx : sortedIndices) {
        const auto& u = units[idx];
        if (u.type == 0xFF) {
            continue;
        }

        const bool isPlayerUnit = (humanNation >= 0 && u.owner == static_cast<uint8_t>(humanNation));
        std::vector<std::string> oLines;
        int extraHeight = 0;
        if (isPlayerUnit) {
            const std::string oName = formatUnitOrderString(u, _gameState, gameData);
            oLines = wrapPanelTextLines(tinyFont, oName, kVirtualWidth - kUnitListTextOffsetX - 2);
            extraHeight = (oLines.size() > 1) ? static_cast<int>(oLines.size() - 1) * 6 : 0;
        }

        if (curLocalY + 16 + extraHeight > effectiveBottom) {
            if (curLocalY + fontH <= effectiveBottom) {
                const std::string moreStr = resolveSectionLabel(labelManager, gameData, "MISC", 105, "+ More +");
                drawPanelText(renderer, tinyFont, moreStr, layout, kContentLeftPad, curLocalY, greenCol);
            }
            break;
        }

        if (icons) {
            renderUnitCompositeIcon(renderer, *icons, tinyFont, u, layout, kContentLeftPad, curLocalY, palette, gameData);
        }

        if (isPlayerUnit) {
            const int unitCarrierCap = Colony::getCarrierCargoCapacity(u, gameData);
            const int unitActiveHolds = u.getActiveCommodityHoldCount();
            bool hasCommodityCargo = false;
            if (unitCarrierCap > 0) {
                for (int s = 0; s < unitActiveHolds; ++s) {
                    if (u.cargoHold[s] > 0) {
                        hasCommodityCargo = true;
                        break;
                    }
                }
            }

            if (unitCarrierCap > 0 && hasCommodityCargo) {
                if (icons) {
                    int goodsLocalX = kUnitListTextOffsetX;
                    for (int s = 0; s < unitActiveHolds; ++s) {
                        if (u.cargoHold[s] > 0) {
                            const uint8_t cType = u.getCargoItem(s);
                            const uint8_t qty = u.cargoHold[s];
                            const int cargoSpriteIdx = getCargoSpriteIndex(cType, qty);
                            if (cargoSpriteIdx >= 0) {
                                drawSpriteAtBaseline(renderer, *icons, static_cast<size_t>(cargoSpriteIdx),
                                                     layout, goodsLocalX, curLocalY + 10);
                            }
                        }
                    }
                }
            } else {
                const std::string line1 = formatUnitListLabel(u, gameData, labelManager);
                if (!line1.empty()) {
                    drawPanelText(renderer, tinyFont, line1, layout, kUnitListTextOffsetX, curLocalY + 4, goldCol);
                }
            }

            int orderLineY = curLocalY + 10;
            for (const auto& oLine : oLines) {
                drawPanelText(renderer, tinyFont, oLine, layout, kUnitListTextOffsetX, orderLineY, goldCol);
                orderLineY += 6;
            }
            curLocalY += extraHeight;
        } else {
            const std::string enemyStr = formatUnitNationAndType(u, gameData);
            drawPanelText(renderer, tinyFont, enemyStr, layout, kUnitListTextOffsetX, curLocalY + 5, goldCol);
        }

        curLocalY += 16 + 2; // 2px vertical spacing between units
    }
}

void SidePanelWidget::renderTileContext(SDL_Renderer* renderer, AssetManager* assetManager,
                                       const Colonize::Font* tinyFont, FontManager* fontManager,
                                       LabelManager* labelManager,
                                       const Colonize::GameData* gameData, int tileX, int tileY,
                                       const PanelLayout& layout, int& curLocalY) {
    const SDL_Color greenCol = getPaletteColor(assetManager, fontManager, PaletteIndex::TextGreen);
    const Colonize::Palette* palette = (fontManager && fontManager->getPalette()) ? fontManager->getPalette().get() :
        (assetManager && assetManager->getDefaultPalette() ? assetManager->getDefaultPalette().get() : nullptr);

    // 1. Line 1: Locat:   (x, y) continent
    uint8_t continent = _gameState ? (_gameState->getTile(2, tileX, tileY).full & 0x0F) : 0;
    const std::string locatStr = formatLocationString(tileX, tileY, labelManager, gameData) + " " + std::to_string(continent);
    drawPanelText(renderer, tinyFont, locatStr, layout, kContentLeftPad, curLocalY, greenCol);
    curLocalY += 7;

    // 2. Line 2: Territory Owner Name (if present)
    const std::string ownerStr = getTerrainOwnerName(tileX, tileY, *_gameState, gameData);
    if (!ownerStr.empty()) {
        drawPanelText(renderer, tinyFont, ownerStr, layout, kContentLeftPad, curLocalY, greenCol);
        curLocalY += 7;
    }

    // 3. Line 3: (Terrain Type)
    const std::string terrainTypeStr = "(" + getTerrainTypeName(tileX, tileY, *_gameState, gameData) + ")";
    drawPanelText(renderer, tinyFont, terrainTypeStr, layout, kContentLeftPad, curLocalY, greenCol);
    curLocalY += 7;

    // 4. Terrain features (one per line, without duplicate elevation which is already in terrainTypeStr)
    const auto features = getTerrainFeatureStrings(tileX, tileY, *_gameState, gameData, labelManager, false);
    for (const auto& feat : features) {
        drawPanelText(renderer, tinyFont, feat, layout, kContentLeftPad, curLocalY, greenCol);
        curLocalY += 7;
    }

    // 5. Resources (one per line)
    const auto resources = getTerrainResourceStrings(tileX, tileY, *_gameState, gameData, labelManager);
    for (const auto& res : resources) {
        drawPanelText(renderer, tinyFont, res, layout, kContentLeftPad, curLocalY, greenCol);
        curLocalY += 7;
    }

    // 4px space before settlement
    curLocalY += 4;

    // 6. Settlement block (if colony or native village present)
    const bool hasSettlement = (_gameState->getColonyAt(tileX, tileY) != nullptr) ||
                               (_gameState->getTribeAt(tileX, tileY) != nullptr);

    if (hasSettlement) {
        renderSettlementBlock(renderer, assetManager, tinyFont, fontManager, labelManager, gameData,
                              tileX, tileY, layout, curLocalY, false);
        curLocalY += 2;
    }

    // 7. Unit listing on cell (units without orders first, ordered units at the end)
    renderTileUnitList(renderer, assetManager, tinyFont, palette, labelManager, gameData,
                       tileX, tileY, layout, curLocalY, -1, nullptr);
}

void SidePanelWidget::render(SDL_Renderer* renderer) {
    if (!renderer) {
        renderer = _screen.getRenderer();
    }
    if (!renderer) {
        return;
    }
    float sx = 1.0f;
    float sy = 1.0f;
    if (_screen.getRenderer() != nullptr) {
        _screen.getScaleFactors(sx, sy);
    } else {
        _screen.getScaleFactors(renderer, sx, sy);
    }
    renderImpl(renderer,
               _screen.getAssetManager(),
               _screen.getFontManager().get(),
               _screen.getLabelManager(),
               _screen.getGameData().get(),
               _viewport,
               sx,
               sy);
}

void SidePanelWidget::render(SDL_Renderer* renderer, AssetManager* assetManager, FontManager* fontManager,
                             LabelManager* labelManager, const Colonize::GameData* gameData,
                             const MapViewportWidget& viewport,
                             float scaleX, float scaleY) {
    renderImpl(renderer, assetManager, fontManager, labelManager, gameData, viewport, scaleX, scaleY);
}

void SidePanelWidget::renderImpl(SDL_Renderer* renderer, AssetManager* assetManager, FontManager* fontManager,
                                 LabelManager* labelManager, const Colonize::GameData* gameData,
                                 const MapViewportWidget& viewport,
                                 float scaleX, float scaleY) {
    if (!_gameState || !renderer) return;

    int screenWidth = 320;
    int screenHeight = 200;
    _screen.getScreenSize(renderer, screenWidth, screenHeight);

    const PanelLayout layout = computeLayout(screenWidth, screenHeight, scaleX, scaleY);

    // 1px black vertical divider along the panel's left edge (starts at panel top screenY)
    SDL_Rect dividerRect{
        layout.toScreenX(0),
        layout.toScreenY(0),
        std::max(1, static_cast<int>(std::lround(layout.scaleX))),
        layout.screenH
    };
    const SDL_Color blackCol = getPaletteColor(assetManager, fontManager, PaletteIndex::Black);
    drawFilledRect(renderer, blackCol, dividerRect);

    // MiniMap Widget positioned relative to side panel origin
    _miniMap.renderAt(renderer,
                      layout.toScreenX(kMiniMapOffsetX),
                      layout.toScreenY(kMiniMapOffsetY),
                      layout.scaleX,
                      layout.scaleY,
                      viewport);

    // 1px horizontal black bar below mini-map
    const int barThickness = std::max(1, static_cast<int>(std::lround(layout.scaleY)));
    const SDL_Rect barRect{layout.toScreenX(0), layout.toScreenY(kHorizontalBarOffsetY), layout.screenW, barThickness};
    drawFilledRect(renderer, blackCol, barRect);

    const Colonize::Font* tinyFont = fontManager ? fontManager->getFont(FontType::Tiny) : nullptr;
    const SDL_Color greenCol = getPaletteColor(assetManager, fontManager, PaletteIndex::TextGreen);

    // Season & Year at (kContentLeftPad, kSeasonOffsetY)
    std::string seasonName = _gameState->isAutumn() ? "Autumn" : "Spring";
    if (gameData) {
        std::string s = gameData->getSeasonName(_gameState->isAutumn() ? 1 : 0);
        if (!s.empty()) seasonName = s;
    }
    const std::string seasonYear = seasonName + " " + std::to_string(_gameState->getYear());
    drawPanelText(renderer, tinyFont, seasonYear, layout, kContentLeftPad, kSeasonOffsetY, greenCol);

    // Gold & Tax at (kContentLeftPad, kGoldOffsetY)
    std::string goldLabel = "Gold:";
    std::string taxLabel = "Tax:";
    if (labelManager) {
        std::string l1 = labelManager->getLabel("CTITLE", 1);
        if (!l1.empty()) goldLabel = l1;
        std::string l9 = labelManager->getLabel("CTITLE", 9);
        if (!l9.empty()) taxLabel = l9;
    }
    while (!goldLabel.empty() && std::isspace(static_cast<unsigned char>(goldLabel.back()))) {
        goldLabel.pop_back();
    }
    while (!taxLabel.empty() && std::isspace(static_cast<unsigned char>(taxLabel.back()))) {
        taxLabel.pop_back();
    }

    const Colonize::Nation humanNation = _gameState->getHumanNation();
    const uint32_t gold = _gameState->getGold(humanNation);
    const uint8_t taxRate = _gameState->getTaxRate(humanNation);

    char row2Buffer[128];
    std::snprintf(row2Buffer, sizeof(row2Buffer), "%s %u  %s %u%%",
                  goldLabel.c_str(), gold, taxLabel.c_str(), taxRate);
    if (tinyFont && tinyFont->measureTextWidth(row2Buffer) > kHeaderMaxTextWidth) {
        std::snprintf(row2Buffer, sizeof(row2Buffer), "%s %u %s %u%%",
                      goldLabel.c_str(), gold, taxLabel.c_str(), taxRate);
    }
    drawPanelText(renderer, tinyFont, row2Buffer, layout, kContentLeftPad, kGoldOffsetY, greenCol);

    // 4px space between Gold text and contextual section -> panel-relative Y = kContextStartOffsetY
    int curLocalY = kContextStartOffsetY;

    if (_foreignTurnOwner >= 0) {
        renderForeignTurnIndicator(renderer, assetManager, tinyFont, fontManager, labelManager, gameData, layout);
        return;
    }

    const int activeUnitIdx = _gameState->getActiveUnitIndex();
    if (_gameState->getHeader().viewMode == 0 &&
        activeUnitIdx >= 0 && activeUnitIdx < static_cast<int>(_gameState->getUnits().size()) &&
        _gameState->getUnits()[activeUnitIdx].type != 0xFF) {
        const auto& unit = _gameState->getUnits()[activeUnitIdx];
        renderActiveUnitContext(renderer, assetManager, tinyFont, fontManager, labelManager, gameData,
                                unit, layout, curLocalY);
    } else {
        const SDL_Point selectedTile = viewport.getSelectedTile();
        if (selectedTile.x >= 0 && selectedTile.x < _gameState->getMapWidth() &&
            selectedTile.y >= 0 && selectedTile.y < _gameState->getMapHeight()) {
            renderTileContext(renderer, assetManager, tinyFont, fontManager, labelManager, gameData,
                              selectedTile.x, selectedTile.y, layout, curLocalY);
        }
        if (_awaitingEndOfTurn) {
            const std::string endOfTurnStr = getEndOfTurnLabel(labelManager, gameData);
            if (!endOfTurnStr.empty()) {
                const int fontH = tinyFont ? static_cast<int>(tinyFont->getMaxHeight()) : 6;
                const int maxEndOfTurnLocalY = std::max(kContextStartOffsetY, layout.virtualHeight - 2 - fontH);
                const int endOfTurnLocalY = std::min(curLocalY, maxEndOfTurnLocalY);
                const uint8_t blinkColorIdx = getEndOfTurnBlinkColorIndex(viewport.isSelectionBlinkVisible());
                const SDL_Color blinkCol = getPaletteColor(assetManager, fontManager, blinkColorIdx);
                drawPanelText(renderer, tinyFont, endOfTurnStr, layout, kContentLeftPad, endOfTurnLocalY, blinkCol, true);
            }
        }
    }
}

} // namespace Viceroy
