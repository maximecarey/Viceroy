#include "SidePanelWidget.h"
#include "Screen.h"
#include "MapViewportWidget.h"
#include "RenderedTextTexture.h"
#include "colonize/GameData.h"
#include "rendering/RenderUtils.h"
#include "rendering/SettlementRenderer.h"
#include "game/MovementSystem.h"
#include "game/NativeSystem.h"
#include "models/Colony.h"

#include <cmath>
#include <algorithm>
#include <cctype>

namespace Viceroy {

namespace {

SDL_Color getPaletteColor(const AssetManager* assetManager, const FontManager* fontManager, uint8_t index) {
    return EntityRenderer::getPaletteColor(assetManager, fontManager, index);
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

bool SidePanelWidget::handleEvent(const SDL_Event& event) {
    return _miniMap.handleEvent(event);
}

bool SidePanelWidget::handleEvent(const SDL_Event& event, float scaleX, float scaleY, MapViewportWidget& viewport) {
    return _miniMap.handleEvent(event, scaleX, scaleY, viewport);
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

std::string SidePanelWidget::formatColonistProfession(const Colonize::UnitData& unit, const Colonize::GameData* gameData) {
    const uint8_t prof = unit.profession;
    if (prof == 19) return "Free Colonist";
    if (prof == 25) return "Indentured Servant";
    if (prof == 26) return "Petty Criminal";
    if (prof == 27) return "Indian Convert";

    if (gameData && prof < gameData->getProfessions().size()) {
        const auto& p = gameData->getProfessions()[prof];
        if (!p.expertTitle.empty()) {
            return singularizeTitle(p.expertTitle);
        }
        if (!p.name.empty()) return p.name;
    }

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
        if (prof == 22 && gameData && 22 < gameData->getProfessions().size()) {
            return singularizeTitle(gameData->getProfessions()[22].expertTitle);
        }
        return (prof == 22) ? ("Jesuit " + typeName) : typeName;
    }
    if (type == static_cast<uint8_t>(Colonize::UnitType::Dragoon)) {
        return (prof == 24) ? (veteranStr + " " + typeName) : typeName;
    }
    if (type == static_cast<uint8_t>(Colonize::UnitType::Scout)) {
        if (prof == 23 && gameData && 23 < gameData->getProfessions().size()) {
            return singularizeTitle(gameData->getProfessions()[23].expertTitle);
        }
        return (prof == 23) ? ("Seasoned " + typeName) : typeName;
    }
    if (type == static_cast<uint8_t>(Colonize::UnitType::Artillery)) {
        return unit.isDamaged() ? (damagedStr + " " + typeName) : typeName;
    }

    return typeName;
}

std::string SidePanelWidget::getTerrainTypeName(int tileX, int tileY, const GameState& state, const Colonize::GameData* gameData) {
    if (tileY == 0 || tileY == Colonize::MAP_HEIGHT - 1) {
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
    std::string riverStr = "River";
    std::string roadStr = "Road";
    std::string plowedStr = "Plowed";

    if (labels) {
        std::string lRoad = labels->getLabel("MISC", 31);
        if (!lRoad.empty()) roadStr = lRoad;
        std::string lPlowed = labels->getLabel("MISC", 83);
        if (!lPlowed.empty()) plowedStr = lPlowed;
    }
    if (gameData && gameData->getOtherTerrainNames().size() >= 4) {
        // @OTHER_NAMES: Forest (0), River (1), Major River (2), Minor River (3)
        riverStr = gameData->getOtherTerrainNames()[1];
        majRiverStr = gameData->getOtherTerrainNames()[2];
    }

    if (includeElevation) {
        if (isMountain) features.push_back("(" + mtnStr + ")");
        else if (isHill) features.push_back("(" + hillStr + ")");
    }

    if (isMajorRiver) features.push_back("(" + majRiverStr + ")");
    else if (isRiver) features.push_back("(" + riverStr + ")");

    if (!isWater) {
        const bool isRoad = (l1 & 0x08) != 0;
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
    if (tileX < 1 || tileX >= Colonize::MAP_WIDTH - 1 || tileY < 1 || tileY >= Colonize::MAP_HEIGHT - 1) {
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
                            if (nx >= 1 && nx < Colonize::MAP_WIDTH - 1 && ny >= 1 && ny < Colonize::MAP_HEIGHT - 1) {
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

// ============================================================================
// Main Rendering & Sub-Component Routines
// ============================================================================

void SidePanelWidget::drawPanelText(SDL_Renderer* renderer, const Colonize::Font* font,
                                    const std::string& text, int virtualX, int virtualY,
                                    SDL_Color color, float scaleX, float scaleY) {
    if (!font || text.empty()) return;

    const std::string cacheKey = text + "_" + std::to_string(color.r) + "_" + std::to_string(color.g) + "_" +
                                 std::to_string(color.b) + "_" + std::to_string(scaleX) + "_" + std::to_string(scaleY);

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
        opts.highlightColor = Colonize::RGBA{121, 72, 52, 255}; // PaletteIndex::BrownHighlight
        opts.shadowColor = Colonize::RGBA{0, 0, 0, 255};       // PaletteIndex::Black

        Colonize::RenderedText rt = font->renderText(text, opts);
        texW = static_cast<int>(std::lround(rt.width * scaleX));
        texH = static_cast<int>(std::lround(rt.height * scaleY));
        if (texW <= 0 || texH <= 0) return;

        texture = SDLUtil::createTextureFromRenderedText(renderer, rt);
        if (!texture) return;
        SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
        _textTextureCache[cacheKey] = {texture, texW, texH};
    }

    const SDL_Rect dstRect{
        static_cast<int>(std::lround(virtualX * scaleX)),
        static_cast<int>(std::lround(virtualY * scaleY)),
        texW,
        texH
    };
    SDL_RenderCopy(renderer, texture, nullptr, &dstRect);
}

void SidePanelWidget::renderUnitCompositeIcon(SDL_Renderer* renderer, const CachedSpriteSheet& icons,
                                             const Colonize::Font* tinyFont, const Colonize::UnitData& unit,
                                             int virtualX, int virtualY, float scaleX, float scaleY,
                                             const Colonize::Palette* palette, const Colonize::GameData* gameData) {
    const int humanNation = _gameState ? _gameState->getHumanPlayerIndex() : -1;
    _unitRenderer.renderVirtual(renderer, icons, tinyFont, unit,
                                virtualX, virtualY, scaleX, scaleY, false, palette, gameData, humanNation);
}

void SidePanelWidget::renderSettlementBlock(SDL_Renderer* renderer, AssetManager* assetManager,
                                           const Colonize::Font* tinyFont, FontManager* fontManager,
                                           LabelManager* labelManager,
                                           const Colonize::GameData* gameData, int tileX, int tileY,
                                           int panelX, int& curY, float scaleX, float scaleY,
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
        // Settlement icon at panelX + 1, curY
        const int iconVirtualX = panelX + 1;
        const int iconVirtualY = curY;
        if (icons) {
            ColonyRenderOptions opts;
            opts.zoomFactor = 1.0f;
            opts.scaleX = scaleX;
            opts.scaleY = scaleY;
            opts.centerOverCell = false;
            SettlementRenderer::renderColony(renderer, *icons, colony->buildings.stockade, colony->nation,
                                             iconVirtualX, iconVirtualY, opts);
        }

        // Colony name at panelX + 23, bottom-aligned with icon (icon height 16, font height 6 -> Y = curY + 10)
        drawPanelText(renderer, tinyFont, colony->name, panelX + 23, iconVirtualY + 10, greenCol, scaleX, scaleY);

        curY = iconVirtualY + 16 + 8;

        // Player's colony: "With:" + goods icons
        const bool isPlayerColony = (colony->nation == static_cast<uint8_t>(_gameState->getHumanNation()));
        if (isPlayerColony) {
            std::string withLabel = "With:";
            if (labelManager) {
                std::string l = labelManager->getLabel("INFO", 2);
                if (!l.empty()) withLabel = l;
            } else if (gameData && gameData->hasLabelSection("INFO")) {
                auto lines = gameData->getLabelSectionLines("INFO");
                if (lines.size() > 2 && !lines[2].empty()) withLabel = lines[2];
            }
            while (!withLabel.empty() && std::isspace(static_cast<unsigned char>(withLabel.back()))) {
                withLabel.pop_back();
            }

            auto validCargos = selectTopColonyCargos(colony->stock);
            if (!validCargos.empty()) {
                drawPanelText(renderer, tinyFont, withLabel, panelX + 2, curY, greenCol, scaleX, scaleY);

                // Measure "With:" width
                int withW = 20;
                if (tinyFont) {
                    withW = tinyFont->measureTextWidth(withLabel);
                }

                int goodsX = panelX + 2 + withW + 2;
                for (const auto& item : validCargos) {
                    // Use normal icon if quantity >= 100 (sprites 22..37), grayed out if < 100 (sprites 38..53)
                    const int cargoSpriteIdx = getCargoSpriteIndex(item.first, item.second);
                    SDL_Texture* cargoTex = icons ? icons->getSprite(static_cast<size_t>(cargoSpriteIdx)) : nullptr;
                    if (cargoTex) {
                        int cW = 10, cH = 8;
                        if (icons->data && static_cast<size_t>(cargoSpriteIdx) < icons->data->getSpriteCount()) {
                            cW = icons->data->getSprite(static_cast<size_t>(cargoSpriteIdx)).getWidth();
                            cH = icons->data->getSprite(static_cast<size_t>(cargoSpriteIdx)).getHeight();
                        }
                        const int iconY = (curY + 6) - cH;
                        const SDL_Rect cDst{
                            static_cast<int>(std::lround(goodsX * scaleX)),
                            static_cast<int>(std::lround(iconY * scaleY)),
                            static_cast<int>(std::lround(cW * scaleX)),
                            static_cast<int>(std::lround(cH * scaleY))
                        };
                        SDL_RenderCopy(renderer, cargoTex, nullptr, &cDst);
                        goodsX += cW + 1;
                    }
                }
                curY += 7;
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
        const int iconVirtualX = panelX + 1;
        const int iconVirtualY = curY;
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
            opts.scaleX = scaleX;
            opts.scaleY = scaleY;
            opts.centerOverCell = false;
            opts.palette = palette;
            opts.gameData = gameData;
            opts.exclamCount = exclamCount;
            opts.exclamColor = exclamColor;
            opts.rivalNationBg = rivalNation;
            opts.exclamThreatValue = threatVal;
            SettlementRenderer::renderIndianVillage(renderer, *icons, tribe->nation, tribe->mission, tribe->state.capital != 0,
                                                    iconVirtualX, iconVirtualY, opts);
        }

        // Text at panelX + 23: Line 1 = {Nation}, Line 2 = {Type of habitation}
        const int normNat = (tribe->nation >= 4) ? (tribe->nation - 4) : tribe->nation;
        std::string tribeNation = "Indian";
        if (gameData && normNat < static_cast<int>(gameData->getTribes().size())) {
            tribeNation = gameData->getTribes()[normNat].singularName;
        } else {
            static const char* kIndianTribes[] = {"Inca", "Aztec", "Arawak", "Iroquois", "Cherokee", "Apache", "Sioux", "Tupi"};
            tribeNation = (normNat < 8) ? kIndianTribes[normNat] : "Indian";
        }

        const std::string habitation = getNativeHabitationType(tribe->nation, tribe->state.capital != 0, gameData);

        drawPanelText(renderer, tinyFont, tribeNation, panelX + 23, iconVirtualY + 4, greenCol, scaleX, scaleY);
        drawPanelText(renderer, tinyFont, habitation, panelX + 23, iconVirtualY + 10, greenCol, scaleX, scaleY);

        curY = iconVirtualY + 16 + 8;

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
            drawPanelText(renderer, tinyFont, missionStr, panelX + 2, curY, greenCol, scaleX, scaleY);
            curY += 7;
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
        } else if (tribe->state.artillery != 0 || tribe->panic > 0) {
            if (threatNation >= 0) {
                alarmedNation = threatNation;
            } else {
                // Find threatening nation from highest aggression
                int maxAggr = -1;
                const auto& rel = _gameState->getIndianRelations()[std::clamp(normNat, 0, 7)];
                for (int p = 0; p < 4; ++p) {
                    if (rel.aggr[p].aggr > maxAggr && rel.aggr[p].aggr > 0) {
                        maxAggr = rel.aggr[p].aggr;
                        alarmedNation = p;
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
            drawPanelText(renderer, tinyFont, alarmedStr, panelX + 2, curY, greenCol, scaleX, scaleY);
            curY += 7;
        }
    }
}

void SidePanelWidget::renderActiveUnitContext(SDL_Renderer* renderer, AssetManager* assetManager,
                                             const Colonize::Font* tinyFont, FontManager* fontManager,
                                             LabelManager* labelManager,
                                             const Colonize::GameData* gameData, const Colonize::UnitData& unit,
                                             int panelX, int& curY, float scaleX, float scaleY) {
    auto icons = assetManager ? assetManager->loadSpriteSheet("ICONS.SS") : nullptr;

    const SDL_Color greenCol = getPaletteColor(assetManager, fontManager, PaletteIndex::TextGreen);
    const SDL_Color goldCol = getPaletteColor(assetManager, fontManager, PaletteIndex::GoldEmphasis);

    const Colonize::Palette* palette = (fontManager && fontManager->getPalette()) ? fontManager->getPalette().get() :
        (assetManager && assetManager->getDefaultPalette() ? assetManager->getDefaultPalette().get() : nullptr);

    // 1. Unit icon at panelX + 1, curY (virtual 16x16)
    if (icons) {
        renderUnitCompositeIcon(renderer, *icons, tinyFont, unit, panelX + 1, curY, scaleX, scaleY, palette, gameData);
    }

    // 2. Moves and Locat at panelX + 20, centered vertically on the 16px icon
    const std::string movesStr = formatUnitMovesString(unit, labelManager, gameData);
    const std::string locatStr = formatLocationString(unit.x, unit.y, labelManager, gameData);

    drawPanelText(renderer, tinyFont, movesStr, panelX + 18, curY + 2, greenCol, scaleX, scaleY);
    drawPanelText(renderer, tinyFont, locatStr, panelX + 18, curY + 9, greenCol, scaleX, scaleY);

    curY += 16 + 2; // 2px underneath the unit icon

    // 3. {Nation} {Type of unit}
    const std::string nationTypeStr = formatUnitNationAndType(unit, gameData);
    drawPanelText(renderer, tinyFont, nationTypeStr, panelX + 2, curY, greenCol, scaleX, scaleY);
    curY += 7;

    // 4. Profession / Veteran status
    if (unit.type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
        const std::string profStr = formatColonistProfession(unit, gameData);
        drawPanelText(renderer, tinyFont, profStr, panelX + 2, curY, greenCol, scaleX, scaleY);
        curY += 7;
    } else if ((unit.type == static_cast<uint8_t>(Colonize::UnitType::Soldier) && unit.profession == 21) ||
               (unit.type == static_cast<uint8_t>(Colonize::UnitType::Dragoon) && unit.profession == 24)) {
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
        drawPanelText(renderer, tinyFont, veteranStr, panelX + 2, curY, goldCol, scaleX, scaleY);
        curY += 7;
    }

    // 5. Orders line (written in gold)
    const std::string orderStr = formatUnitOrderString(unit.order, gameData);
    drawPanelText(renderer, tinyFont, orderStr, panelX + 2, curY, goldCol, scaleX, scaleY);
    curY += 7;

    // 5b. Carrier Cargo & Passengers
    int carrierCap = Colony::getCarrierCargoCapacity(unit, gameData);
    if (carrierCap > 0 && _gameState) {
        int unitIdx = _gameState->getActiveUnitIndex();
        auto contained = gameData ? MovementSystem::getContainedUnits(*_gameState, *gameData, unitIdx)
                                  : MovementSystem::getContainedUnits(*_gameState, unitIdx);
        bool hasCargo = false;
        for (int s = 0; s < carrierCap; ++s) {
            if (unit.cargoHold[s] > 0) {
                hasCargo = true;
                break;
            }
        }
        if (hasCargo || !contained.empty()) {
            std::string withLabel = "With:";
            if (labelManager) {
                std::string l = labelManager->getLabel("INFO", 2);
                if (!l.empty()) withLabel = l;
            } else if (gameData && gameData->hasLabelSection("INFO")) {
                auto lines = gameData->getLabelSectionLines("INFO");
                if (lines.size() > 2 && !lines[2].empty()) withLabel = lines[2];
            }
            while (!withLabel.empty() && std::isspace(static_cast<unsigned char>(withLabel.back()))) {
                withLabel.pop_back();
            }

            drawPanelText(renderer, tinyFont, withLabel, panelX + 2, curY, greenCol, scaleX, scaleY);
            int withW = 20;
            if (tinyFont) {
                withW = tinyFont->measureTextWidth(withLabel);
            }

            int goodsX = panelX + 2 + withW + 2;

            for (int pIdx : contained) {
                if (pIdx >= 0 && pIdx < static_cast<int>(_gameState->getUnits().size())) {
                    const auto& pu = _gameState->getUnits()[pIdx];
                    int spriteIdx = EntityRenderer::getUnitSpriteIndex(pu);
                    if (spriteIdx >= 0 && icons) {
                        SDL_Texture* pTex = icons->getSprite(static_cast<size_t>(spriteIdx));
                        if (pTex) {
                            int pW = 10, pH = 8;
                            if (icons->data && static_cast<size_t>(spriteIdx) < icons->data->getSpriteCount()) {
                                pW = icons->data->getSprite(static_cast<size_t>(spriteIdx)).getWidth();
                                pH = icons->data->getSprite(static_cast<size_t>(spriteIdx)).getHeight();
                            }
                            const int iconY = (curY + 6) - pH;
                            const SDL_Rect pDst{
                                static_cast<int>(std::lround(goodsX * scaleX)),
                                static_cast<int>(std::lround(iconY * scaleY)),
                                static_cast<int>(std::lround(pW * scaleX)),
                                static_cast<int>(std::lround(pH * scaleY))
                            };
                            SDL_RenderCopy(renderer, pTex, nullptr, &pDst);
                            goodsX += pW + 1;
                        }
                    }
                }
            }

            for (int s = 0; s < carrierCap; ++s) {
                if (unit.cargoHold[s] > 0) {
                    uint8_t cType = unit.getCargoItem(s);
                    uint8_t qty = unit.cargoHold[s];
                    int cargoSpriteIdx = getCargoSpriteIndex(cType, qty);
                    SDL_Texture* cargoTex = icons ? icons->getSprite(static_cast<size_t>(cargoSpriteIdx)) : nullptr;
                    if (cargoTex) {
                        int cW = 10, cH = 8;
                        if (icons->data && static_cast<size_t>(cargoSpriteIdx) < icons->data->getSpriteCount()) {
                            cW = icons->data->getSprite(static_cast<size_t>(cargoSpriteIdx)).getWidth();
                            cH = icons->data->getSprite(static_cast<size_t>(cargoSpriteIdx)).getHeight();
                        }
                        const int iconY = (curY + 6) - cH;
                        const SDL_Rect cDst{
                            static_cast<int>(std::lround(goodsX * scaleX)),
                            static_cast<int>(std::lround(iconY * scaleY)),
                            static_cast<int>(std::lround(cW * scaleX)),
                            static_cast<int>(std::lround(cH * scaleY))
                        };
                        SDL_RenderCopy(renderer, cargoTex, nullptr, &cDst);
                        goodsX += cW + 1;
                    }
                }
            }

            curY += 7;
        }
    }

    // 6. Terrain features and resources
    const auto features = getTerrainFeatureStrings(unit.x, unit.y, *_gameState, gameData, labelManager);
    for (const auto& feat : features) {
        drawPanelText(renderer, tinyFont, feat, panelX + 2, curY, greenCol, scaleX, scaleY);
        curY += 7;
    }

    const auto resources = getTerrainResourceStrings(unit.x, unit.y, *_gameState, gameData, labelManager);
    for (const auto& res : resources) {
        drawPanelText(renderer, tinyFont, res, panelX + 2, curY, greenCol, scaleX, scaleY);
        curY += 7;
    }

    // 7. If active unit is on a colony or native village tile, render remainder of settlement display
    const bool onSettlement = (_gameState->getColonyAt(unit.x, unit.y) != nullptr) ||
                              (_gameState->getTribeAt(unit.x, unit.y) != nullptr);
    if (onSettlement) {
        curY += 4;
        renderSettlementBlock(renderer, assetManager, tinyFont, fontManager, labelManager, gameData,
                              unit.x, unit.y, panelX, curY, scaleX, scaleY, true);
    }
}

void SidePanelWidget::renderTileContext(SDL_Renderer* renderer, AssetManager* assetManager,
                                       const Colonize::Font* tinyFont, FontManager* fontManager,
                                       LabelManager* labelManager,
                                       const Colonize::GameData* gameData, int tileX, int tileY,
                                       int panelX, int& curY, float scaleX, float scaleY) {
    const SDL_Color greenCol = getPaletteColor(assetManager, fontManager, PaletteIndex::TextGreen);
    const SDL_Color goldCol = getPaletteColor(assetManager, fontManager, PaletteIndex::GoldEmphasis);
    const Colonize::Palette* palette = (fontManager && fontManager->getPalette()) ? fontManager->getPalette().get() :
        (assetManager && assetManager->getDefaultPalette() ? assetManager->getDefaultPalette().get() : nullptr);

    // 1. Line 1: Locat:   (x, y) continent
    uint8_t continent = _gameState ? (_gameState->getTile(2, tileX, tileY).full & 0x0F) : 0;
    const std::string locatStr = formatLocationString(tileX, tileY, labelManager, gameData) + " " + std::to_string(continent);
    drawPanelText(renderer, tinyFont, locatStr, panelX + 2, curY, greenCol, scaleX, scaleY);
    curY += 7;

    // 2. Line 2: Territory Owner Name (if present)
    const std::string ownerStr = getTerrainOwnerName(tileX, tileY, *_gameState, gameData);
    if (!ownerStr.empty()) {
        drawPanelText(renderer, tinyFont, ownerStr, panelX + 2, curY, greenCol, scaleX, scaleY);
        curY += 7;
    }

    // 3. Line 3: (Terrain Type)
    const std::string terrainTypeStr = "(" + getTerrainTypeName(tileX, tileY, *_gameState, gameData) + ")";
    drawPanelText(renderer, tinyFont, terrainTypeStr, panelX + 2, curY, greenCol, scaleX, scaleY);
    curY += 7;

    // 4. Terrain features (one per line, without duplicate elevation which is already in terrainTypeStr)
    const auto features = getTerrainFeatureStrings(tileX, tileY, *_gameState, gameData, labelManager, false);
    for (const auto& feat : features) {
        drawPanelText(renderer, tinyFont, feat, panelX + 2, curY, greenCol, scaleX, scaleY);
        curY += 7;
    }

    // 5. Resources (one per line)
    const auto resources = getTerrainResourceStrings(tileX, tileY, *_gameState, gameData, labelManager);
    for (const auto& res : resources) {
        drawPanelText(renderer, tinyFont, res, panelX + 2, curY, greenCol, scaleX, scaleY);
        curY += 7;
    }

    // 4px space before settlement
    curY += 4;

    // 6. Settlement block (if colony or native village present)
    const bool hasSettlement = (_gameState->getColonyAt(tileX, tileY) != nullptr) ||
                               (_gameState->getTribeAt(tileX, tileY) != nullptr);

    if (hasSettlement) {
        renderSettlementBlock(renderer, assetManager, tinyFont, fontManager, labelManager, gameData,
                              tileX, tileY, panelX, curY, scaleX, scaleY, false);
        curY += 4;
    }

    // 7. Unit listing on cell
    auto icons = assetManager ? assetManager->loadSpriteSheet("ICONS.SS") : nullptr;

    const auto& units = _gameState->getUnits();
    const int humanNation = _gameState->getHumanPlayerIndex();

    for (const auto& u : units) {
        if (u.type == 0xFF || u.x != tileX || u.y != tileY) {
            continue;
        }

        if (icons) {
            renderUnitCompositeIcon(renderer, *icons, tinyFont, u, panelX + 1, curY, scaleX, scaleY, palette, gameData);
        }

        const bool isPlayerUnit = (humanNation >= 0 && u.owner == static_cast<uint8_t>(humanNation));
        if (isPlayerUnit) {
            const std::string uName = getUnitDisplayName(u, gameData, labelManager);
            const std::string oName = formatUnitOrderString(u.order, gameData);
            drawPanelText(renderer, tinyFont, uName, panelX + 20, curY + 2, goldCol, scaleX, scaleY);
            drawPanelText(renderer, tinyFont, oName, panelX + 20, curY + 8, goldCol, scaleX, scaleY);
        } else {
            const std::string enemyStr = formatUnitNationAndType(u, gameData);
            drawPanelText(renderer, tinyFont, enemyStr, panelX + 20, curY + 5, goldCol, scaleX, scaleY);
        }

        curY += 16 + 2; // 2px vertical spacing between units
    }
}

void SidePanelWidget::render(SDL_Renderer* renderer) {
    if (!renderer) {
        renderer = _screen.getRenderer();
    }
    if (!renderer) {
        return;
    }
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
    render(renderer,
           _screen.getAssetManager(),
           _screen.getFontManager().get(),
           _screen.getLabelManager(),
           _screen.getGameData().get(),
           _viewport,
           _screen.getScaleX(),
           _screen.getScaleY());
#pragma clang diagnostic pop
}

void SidePanelWidget::render(SDL_Renderer* renderer, AssetManager* assetManager, FontManager* fontManager,
                             LabelManager* labelManager, const Colonize::GameData* gameData,
                             const MapViewportWidget& viewport,
                             float scaleX, float scaleY) {
    if (!_gameState) return;

    int screenWidth = 320;
    int screenHeight = 200;
    SDL_GetRendererOutputSize(renderer, &screenWidth, &screenHeight);

    // Compute scale factors directly from renderer output size (matching MapViewportWidget)
    scaleX = static_cast<float>(screenWidth) / 320.0f;
    scaleY = static_cast<float>(screenHeight) / 200.0f;

    const int panelX = static_cast<int>(std::lround(kVirtualX * scaleX));
    const int panelWidth = screenWidth - panelX;

    // 1px black vertical divider (starts at horizontal menu line kVirtualY, not 0)
    const int dividerStartY = static_cast<int>(std::lround(kVirtualY * scaleY));
    const int dividerHeight = screenHeight - dividerStartY;
    SDL_Rect dividerRect{
        panelX,
        dividerStartY,
        std::max(1, static_cast<int>(std::lround(scaleX))),
        dividerHeight
    };
    const SDL_Color blackCol = getPaletteColor(assetManager, fontManager, PaletteIndex::Black);
    drawFilledRect(renderer, blackCol, dividerRect);

    // MiniMap Widget
    _miniMap.render(renderer, scaleX, scaleY, viewport);

    // 1px horizontal black bar below mini-map
    const int barY = static_cast<int>(std::lround((MiniMapWidget::kVirtualY + MiniMapWidget::kVirtualHeight) * scaleY));
    const int barThickness = std::max(1, static_cast<int>(std::lround(scaleY)));
    const SDL_Rect barRect{panelX, barY, panelWidth, barThickness};
    drawFilledRect(renderer, blackCol, barRect);

    const Colonize::Font* tinyFont = fontManager ? fontManager->getFont(FontType::Tiny) : nullptr;
    const SDL_Color greenCol = getPaletteColor(assetManager, fontManager, PaletteIndex::TextGreen);

    // Season & Year at panelTextX = 242, Y = 51
    std::string seasonName = _gameState->isAutumn() ? "Autumn" : "Spring";
    if (gameData) {
        std::string s = gameData->getSeasonName(_gameState->isAutumn() ? 1 : 0);
        if (!s.empty()) seasonName = s;
    }
    const std::string seasonYear = seasonName + " " + std::to_string(_gameState->getYear());
    drawPanelText(renderer, tinyFont, seasonYear, 242, 51, greenCol, scaleX, scaleY);

    // Gold & Tax at panelTextX = 242, Y = 58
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
    if (tinyFont && tinyFont->measureTextWidth(row2Buffer) > 75) {
        std::snprintf(row2Buffer, sizeof(row2Buffer), "%s %u %s %u%%",
                      goldLabel.c_str(), gold, taxLabel.c_str(), taxRate);
    }
    drawPanelText(renderer, tinyFont, row2Buffer, 242, 58, greenCol, scaleX, scaleY);

    // 4px space between Gold text and contextual section -> Y = 68
    int curY = 68;

    const int activeUnitIdx = _gameState->getActiveUnitIndex();
    if (activeUnitIdx >= 0 && activeUnitIdx < static_cast<int>(_gameState->getUnits().size()) &&
        _gameState->getUnits()[activeUnitIdx].type != 0xFF) {
        const auto& unit = _gameState->getUnits()[activeUnitIdx];
        renderActiveUnitContext(renderer, assetManager, tinyFont, fontManager, labelManager, gameData,
                                unit, kVirtualX, curY, scaleX, scaleY);
    } else {
        const SDL_Point selectedTile = viewport.getSelectedTile();
        if (selectedTile.x >= 0 && selectedTile.x < Colonize::MAP_WIDTH &&
            selectedTile.y >= 0 && selectedTile.y < Colonize::MAP_HEIGHT) {
            renderTileContext(renderer, assetManager, tinyFont, fontManager, labelManager, gameData,
                              selectedTile.x, selectedTile.y, kVirtualX, curY, scaleX, scaleY);
        }
    }
}

} // namespace Viceroy
