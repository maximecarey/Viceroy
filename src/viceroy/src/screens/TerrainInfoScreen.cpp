#include "screens/TerrainInfoScreen.h"
#include "screens/ColonizopediaScreen.h"
#include "managers/AssetManager.h"
#include "rendering/TileRenderer.h"
#include "widgets/TerrainBlender.h"
#include "colonize/PhysSprites.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <sstream>
#include <vector>

namespace Viceroy {

static int getTerrainCharacteristicResource(uint8_t l0) {
    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    const bool isForest = !isWater && ((l0 & 0x18) != 0);
    const bool isMountain = (l0 & 0xA0) == 0xA0;
    const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    int baseType = l0 & 0x07;

    if (isWater) return Colonize::PhysResource::Fishery;
    if (isMountain) return Colonize::PhysResource::BigSilver;
    if (isHill) return Colonize::PhysResource::IronOre;

    if (isForest) {
        switch (baseType) {
            case 0: return Colonize::PhysResource::Deer;     // Boreal (Game)
            case 1: return Colonize::PhysResource::Oasis;    // Scrub (Oasis)
            case 2: return Colonize::PhysResource::Fur;      // Mixed (Beaver)
            case 3: return Colonize::PhysResource::Deer;     // Broadleaf (Game)
            case 4: return Colonize::PhysResource::Pine;     // Conifer (Timber)
            case 5: return Colonize::PhysResource::Pine;     // Tropical (Timber)
            case 6: return Colonize::PhysResource::IronOre;  // Wetland (Minerals)
            case 7: return Colonize::PhysResource::IronOre;  // Rain Forest (Minerals)
            default: return -1;
        }
    } else {
        switch (baseType) {
            case 0: return Colonize::PhysResource::IronOre;   // Tundra (Minerals)
            case 1: return Colonize::PhysResource::Oasis;     // Desert (Oasis)
            case 2: return Colonize::PhysResource::Wheat;     // Plains (Wheat)
            case 3: return Colonize::PhysResource::Cotton;    // Prairie (Cotton)
            case 4: return Colonize::PhysResource::Tobacco;   // Grassland (Tobacco)
            case 5: return Colonize::PhysResource::SugarCane; // Savannah (Sugar)
            case 6: return Colonize::PhysResource::IronOre;   // Marsh (Minerals)
            case 7: return Colonize::PhysResource::IronOre;   // Swamp (Minerals)
            default: return -1;
        }
    }
}

TerrainInfoScreen::TerrainInfoScreen(
    const GameState& gameState,
    const Colonize::GameData* gameData,
    int tileX,
    int tileY
)
    : _gameState(gameState)
    , _gameData(gameData)
    , _tileX(std::clamp(tileX, 0, std::max(0, static_cast<int>(gameState.getMapWidth()) - 1)))
    , _tileY(std::clamp(tileY, 0, std::max(0, static_cast<int>(gameState.getMapHeight()) - 1))) {}

std::string TerrainInfoScreen::getLabel(size_t index, const std::string& fallback) const {
    if (getLabelManager()) {
        std::string s = getLabelManager()->getLabel("MISC", index);
        if (!s.empty()) return s;
    }
    if (_gameData) {
        const auto* entry = _gameData->getLabels().getEntry("MISC");
        if (entry && index < entry->lines.size()) {
            return entry->lines[index].getPlainText();
        }
    }
    return fallback;
}

void TerrainInfoScreen::onEnter() {
    Screen::onEnter();
    setBackgroundPicture("WOODPANL.PIK");
    if (_assetManager) {
        _assetManager->loadSpriteSheet("ICONS.SS");
        _assetManager->loadSpriteSheet("TERRAIN.SS");
        _assetManager->loadSpriteSheet("PHYS0.SS");
    }
}

ScreenResult TerrainInfoScreen::handleEvent(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
            return ScreenResult::PopScreen;
        }
        if (key == SDLK_F1) {
            // Jump to Colonizopedia Terrain Category
            const uint8_t l0 = _gameState.getTile(0, _tileX, _tileY).full;
            const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
            const bool isMountain = (l0 & 0xA0) == 0xA0;
            const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
            const bool isForest = !isWater && ((l0 & 0x18) != 0);

            int terrainTypeIdx = l0 & 0x07;
            if (isWater) {
                terrainTypeIdx = 24 + std::min(2, l0 & 0x07);
            } else if (isMountain) {
                terrainTypeIdx = 27;
            } else if (isHill) {
                terrainTypeIdx = 28;
            } else if (isForest) {
                terrainTypeIdx = 8 + (l0 & 0x07);
            }

            pushScreen(std::make_unique<ColonizopediaScreen>(
                _gameState, _gameData, ColonizopediaCategory::Terrain, terrainTypeIdx
            ));
            return ScreenResult::Continue;
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        return ScreenResult::PopScreen;
    }
    return ScreenResult::Continue;
}

std::vector<std::string> TerrainInfoScreen::wrapText(const std::string& text, int maxWidth, FontType fontType) const {
    std::vector<std::string> lines;
    if (text.empty() || maxWidth <= 0) return lines;

    std::istringstream stream(text);
    std::string word;
    std::string currentLine;

    while (stream >> word) {
        std::string testLine = currentLine.empty() ? word : (currentLine + " " + word);
        if (measureText(testLine, fontType) <= maxWidth) {
            currentLine = std::move(testLine);
        } else {
            if (!currentLine.empty()) {
                lines.push_back(currentLine);
            }
            currentLine = word;
        }
    }
    if (!currentLine.empty()) {
        lines.push_back(currentLine);
    }
    return lines;
}

void TerrainInfoScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    const SDL_Color pediaGold = getColor(PaletteIndex::PediaGold);
    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);
    const SDL_Color outerBorder = getColor(PaletteIndex::BrownSelection);
    const SDL_Color innerBorder = getColor(PaletteIndex::BrownBevelLight);

    const uint8_t l0 = _gameState.getTile(0, _tileX, _tileY).full;
    const bool isWater = (l0 & Colonize::TerrainFeature::Sea) == Colonize::TerrainFeature::Sea;
    const bool isForest = !isWater && ((l0 & 0x18) != 0);
    const bool isMountain = (l0 & 0xA0) == 0xA0;
    const bool isHill = (l0 & 0x20) != 0 && (l0 & 0x80) == 0;
    const bool hasRiver = (l0 & 0xC0) != 0;

    int terrainIdx = l0 & 0x07;
    std::string terrainName = "Plains";
    int moveCost = 1;
    int defenseBonus = 0;
    Colonize::TerrainYield yields{};

    if (_gameData) {
        if (isWater) {
            const auto& other = _gameData->getOtherTerrain();
            int oIdx = (l0 & 0x01) ? 1 : 0;
            if (oIdx < static_cast<int>(other.size())) {
                terrainName = other[oIdx].name;
                moveCost = other[oIdx].movementCost;
                defenseBonus = other[oIdx].defensiveBonus * 25;
                yields = other[oIdx].yield;
            }
        } else if (isForest) {
            const auto& forList = _gameData->getForestedTerrain();
            if (terrainIdx < static_cast<int>(forList.size())) {
                terrainName = forList[terrainIdx].name;
                moveCost = forList[terrainIdx].movementCost;
                defenseBonus = forList[terrainIdx].defensiveBonus * 25;
                yields = forList[terrainIdx].yield;
            }
        } else if (isMountain) {
            const auto& other = _gameData->getOtherTerrain();
            if (other.size() > 3) {
                terrainName = other[3].name;
                moveCost = other[3].movementCost;
                defenseBonus = other[3].defensiveBonus * 25;
                yields = other[3].yield;
            } else {
                terrainName = "Mountains";
                moveCost = 3;
                defenseBonus = 150;
                yields.oreMiner = 4;
                yields.silverMiner = 1;
            }
        } else if (isHill) {
            const auto& other = _gameData->getOtherTerrain();
            if (other.size() > 4) {
                terrainName = other[4].name;
                moveCost = other[4].movementCost;
                defenseBonus = other[4].defensiveBonus * 25;
                yields = other[4].yield;
            } else {
                terrainName = "Hills";
                moveCost = 2;
                defenseBonus = 100;
                yields.farmer = 1;
                yields.oreMiner = 4;
            }
        } else {
            const auto& unforList = _gameData->getUnforestedTerrain();
            if (terrainIdx < static_cast<int>(unforList.size())) {
                terrainName = unforList[terrainIdx].name;
                moveCost = unforList[terrainIdx].movementCost;
                defenseBonus = unforList[terrainIdx].defensiveBonus * 25;
                yields = unforList[terrainIdx].yield;
            }
        }
    }

    std::string fullTerrainName = terrainName;
    if (isForest) {
        std::string forestWord = "Forest";
        if (_gameData && !_gameData->getOtherTerrainNames().empty() &&
            !_gameData->getOtherTerrainNames()[0].empty()) {
            forestWord = _gameData->getOtherTerrainNames()[0];
        }
        if (fullTerrainName.find(forestWord) == std::string::npos &&
            fullTerrainName.find("Forest") == std::string::npos &&
            fullTerrainName.find("forest") == std::string::npos) {
            fullTerrainName += " " + forestWord;
        }
    }

    // 1. Title & Subtitle in FontType::Tiny, PediaGold (centered at 160, y=5 and y=13 per DOS ground truth)
    drawTextVirtual(getLabel(108, "ENCYCLOPEDIA OF COLONIZATION"), 160, 5, pediaGold, FontType::Tiny, TextAlign::Center);
    std::string subTitle = "(" + fullTerrainName + ": Terrain Type)";
    drawTextVirtual(subTitle, 160, 13, pediaGold, FontType::Tiny, TextAlign::Center);

    // 2. Tile Graphic Box at (7, 21, 52, 52) with 48x48 viewport at (9, 23)
    SDL_Rect outerRect{ 7, 21, 52, 52 };
    SDL_Rect innerRect{ 8, 22, 50, 50 };
    drawStrokedRect(outerRect, outerBorder, 1, false);
    drawStrokedRect(innerRect, innerBorder, 1, false);

    // Set viewport clip rect for seamless 48x48 terrain window
    SDL_Rect prevClip;
    SDL_bool hasClip = SDL_RenderIsClipEnabled(renderer);
    if (hasClip) {
        SDL_RenderGetClipRect(renderer, &prevClip);
    }

    float scaleX = getScaleX();
    float scaleY = getScaleY();
    SDL_Rect screenClip{
        static_cast<int>(std::lround(9 * scaleX)),
        static_cast<int>(std::lround(23 * scaleY)),
        static_cast<int>(std::lround(48 * scaleX)),
        static_cast<int>(std::lround(48 * scaleY))
    };
    SDL_RenderSetClipRect(renderer, &screenClip);

    // Render 3x3 actual map tiles (16x16 each) centered on (_tileX, _tileY)
    TerrainBlender terrainBlender;
    for (int dy = -1; dy <= 1; ++dy) {
        for (int dx = -1; dx <= 1; ++dx) {
            int tx = _tileX + dx;
            int ty = _tileY + dy;
            if (tx >= 0 && tx < _gameState.getMapWidth() && ty >= 0 && ty < _gameState.getMapHeight()) {
                int vx = 9 + (dx + 1) * 16;
                int vy = 23 + (dy + 1) * 16;
                SDL_Rect tileDst{
                    static_cast<int>(std::lround(vx * scaleX)),
                    static_cast<int>(std::lround(vy * scaleY)),
                    static_cast<int>(std::lround(16 * scaleX)),
                    static_cast<int>(std::lround(16 * scaleY))
                };
                TileRenderer::renderTile(renderer, *_assetManager, _gameState, terrainBlender,
                                         tx, ty, tileDst, true, true, true);
            }
        }
    }

    int resSprite = TileRenderer::getResourceSpriteIndex(_gameState, _tileX, _tileY);
    if (resSprite == -1) {
        resSprite = getTerrainCharacteristicResource(l0);
    }

    // Ensure center tile displays the characteristic natural resource sprite (e.g. Deer 98, Minerals 95)
    // if not already drawn by the procedural tile renderer
    if (resSprite != -1 && TileRenderer::getResourceSpriteIndex(_gameState, _tileX, _tileY) == -1) {
        drawSprite("PHYS0.SS", resSprite, 25, 39);
    }

    // Restore original clip rect
    if (hasClip) {
        SDL_RenderSetClipRect(renderer, &prevClip);
    } else {
        SDL_RenderSetClipRect(renderer, nullptr);
    }

    // 3. Specialist Harvest Rows
    std::string primeResName;
    std::string primeFarmerStr;
    std::string primePlanterStr;
    std::string primeTrapperStr;
    std::string primeLumberStr;
    std::string primeOreStr;
    std::string primeSilverStr;

    auto getResourceName = [this](int resIdx, const std::string& fallback) {
        if (_gameData && resIdx >= 0 && resIdx < static_cast<int>(_gameData->getResources().size()) &&
            !_gameData->getResources()[resIdx].name.empty()) {
            return _gameData->getResources()[resIdx].name;
        }
        return fallback;
    };

    if (resSprite == Colonize::PhysResource::Deer) {
        primeResName = getResourceName(9, "Game");
        primeFarmerStr = "+2/4";
        primeTrapperStr = "+2";
    } else if (resSprite == Colonize::PhysResource::Fur) {
        primeResName = getResourceName(8, "Beaver");
        primeTrapperStr = "+3";
    } else if (resSprite == Colonize::PhysResource::IronOre) {
        primeResName = getResourceName(6, "Minerals");
        primeOreStr = "+3";
    } else if (resSprite == Colonize::PhysResource::Oasis) {
        primeResName = getResourceName(1, "Oasis");
        primeFarmerStr = "+2";
    } else if (resSprite == Colonize::PhysResource::Wheat) {
        primeResName = getResourceName(2, "Wheat");
        primeFarmerStr = "+2";
    } else if (resSprite == Colonize::PhysResource::Cotton) {
        primeResName = getResourceName(3, "Cotton");
        primePlanterStr = "+2";
    } else if (resSprite == Colonize::PhysResource::Tobacco) {
        primeResName = getResourceName(4, "Tobacco");
        primePlanterStr = "+2";
    } else if (resSprite == Colonize::PhysResource::SugarCane) {
        primeResName = getResourceName(5, "Sugar");
        primePlanterStr = "+2";
    } else if (resSprite == Colonize::PhysResource::Pine) {
        primeResName = getResourceName(10, "Timber");
        primeLumberStr = "+2";
    } else if (resSprite == Colonize::PhysResource::BigSilver) {
        primeResName = getResourceName(12, "Silver Deposit");
        primeSilverStr = "+2";
    } else if (resSprite == Colonize::PhysResource::SmallSilver) {
        primeResName = getResourceName(12, "Silver Deposit");
        primeSilverStr = "+1";
    }

    struct HarvestRow {
        int spriteIndex;
        std::string nameAndYield;
        std::string improvement;
        std::string resourceBonus;
        int resourceSprite;
        std::string expert;
    };
    std::vector<HarvestRow> rows;

    // Farmer row (minimum 2 food on land per Colonization engine rules)
    int farmerBase = std::max(2, yields.farmer + (hasRiver ? 1 : 0));
    if (farmerBase > 0 || !primeFarmerStr.empty()) {
        rows.push_back({
            81,
            "Farmer: " + std::to_string(farmerBase),
            "Plow/River: +1",
            primeFarmerStr.empty() ? "" : (primeResName + ": " + primeFarmerStr),
            primeFarmerStr.empty() ? -1 : resSprite,
            "Expert: +3"
        });
    }

    // Cash crop planter row (Cotton, Tobacco, or Sugar)
    int planterSprite = 84;
    std::string planterTitle = "Cotton Planter";
    int planterYield = yields.cottonPlanter;
    if (yields.tobaccoPlanter > planterYield) {
        planterSprite = 83;
        planterTitle = "Tobacco Planter";
        planterYield = yields.tobaccoPlanter;
    }
    if (yields.sugarPlanter > planterYield) {
        planterSprite = 82;
        planterTitle = "Sugar Planter";
        planterYield = yields.sugarPlanter;
    }
    if (planterYield > 0 || !primePlanterStr.empty()) {
        rows.push_back({
            planterSprite,
            planterTitle + ": " + std::to_string(std::max(1, planterYield)),
            "Plow/River: +1",
            primePlanterStr.empty() ? "" : (primeResName + ": " + primePlanterStr),
            primePlanterStr.empty() ? -1 : resSprite,
            "Expert: x2"
        });
    }

    // Fur Trapper row
    int trapperYield = yields.furTrapper;
    if (trapperYield > 0 || !primeTrapperStr.empty()) {
        rows.push_back({
            85,
            "Fur Trapper: " + std::to_string(std::max(1, trapperYield)),
            "Road/River: +2",
            primeTrapperStr.empty() ? "" : (primeResName + ": " + primeTrapperStr),
            primeTrapperStr.empty() ? -1 : resSprite,
            "Expert: x2"
        });
    }

    // Lumberjack row (doubled on forested terrain per Colonization engine rules)
    int lumberYield = isForest ? (yields.lumberjack * 2) : yields.lumberjack;
    if (lumberYield > 0 || !primeLumberStr.empty()) {
        rows.push_back({
            86,
            "Lumberjack: " + std::to_string(std::max(1, lumberYield)),
            "Road/River: +2",
            primeLumberStr.empty() ? "" : (primeResName + ": " + primeLumberStr),
            primeLumberStr.empty() ? -1 : resSprite,
            "Expert: x2"
        });
    }

    // Ore Miner row
    int oreYield = yields.oreMiner;
    if (oreYield > 0 || !primeOreStr.empty()) {
        rows.push_back({
            87,
            "Ore Miner: " + std::to_string(std::max(1, oreYield)),
            "Road/River: +1",
            primeOreStr.empty() ? "" : (primeResName + ": " + primeOreStr),
            primeOreStr.empty() ? -1 : resSprite,
            "Expert: x2"
        });
    }

    // Silver Miner row
    int silverYield = yields.silverMiner;
    if (silverYield > 0 || !primeSilverStr.empty()) {
        rows.push_back({
            88,
            "Silver Miner: " + std::to_string(std::max(1, silverYield)),
            "Road/River: +1",
            primeSilverStr.empty() ? "" : (primeResName + ": " + primeSilverStr),
            primeSilverStr.empty() ? -1 : resSprite,
            "Expert: x2"
        });
    }

    // Draw rows with authentic spacing: rowY = 27 + i * 16
    for (size_t i = 0; i < rows.size(); ++i) {
        const auto& r = rows[i];
        int rowY = 27 + static_cast<int>(i) * 16;

        // Colonist icon at (63, rowY - 4)
        drawSprite("ICONS.SS", r.spriteIndex, 63, rowY - 4);

        int curX = 75;

        // 1. Profession title & base yield in GOLD (starts at x=75)
        drawTextVirtual(r.nameAndYield, curX, rowY, pediaGold, FontType::Tiny, TextAlign::Left);
        curX += measureText(r.nameAndYield, FontType::Tiny) + 10;

        // 2. Improvement in GREEN
        if (!r.improvement.empty()) {
            drawTextVirtual(r.improvement, curX, rowY, textGreen, FontType::Tiny, TextAlign::Left);
            curX += measureText(r.improvement, FontType::Tiny) + 10;
        }

        // 3. Tile resource bonus in GOLD (with sprite)
        if (!r.resourceBonus.empty()) {
            if (r.resourceSprite != -1) {
                drawSprite("PHYS0.SS", r.resourceSprite, curX, rowY - 5);
                curX += 16;
            }
            drawTextVirtual(r.resourceBonus, curX, rowY, pediaGold, FontType::Tiny, TextAlign::Left);
            curX += measureText(r.resourceBonus, FontType::Tiny) + 10;
        }

        // 4. Expert bonus in GREEN
        if (!r.expert.empty()) {
            drawTextVirtual(r.expert, curX, rowY, textGreen, FontType::Tiny, TextAlign::Left);
        }
    }

    // Move Cost & Ambush Bonus in GREEN at statsY = 27 + rows.size() * 16 (y=91 for 4 rows, y=107 for 5 rows)
    int statsY = 27 + static_cast<int>(rows.size()) * 16;
    char bufStats[96];
    std::snprintf(bufStats, sizeof(bufStats), "Move Cost: %d   Defense or Ambush Bonus: +%d%%", moveCost, defenseBonus);
    drawTextVirtual(bufStats, 75, statsY, textGreen, FontType::Tiny, TextAlign::Left);

    // 4. Lower Section: Section Title in GOLD, Description in GREEN, Clearing Note in GOLD on its own separated line
    std::string sectionTitle = fullTerrainName;
    std::transform(sectionTitle.begin(), sectionTitle.end(), sectionTitle.begin(), ::toupper);

    std::string pediaDesc = "This is productive territory for harvesting local crops, lumber, and resources.";
    std::string clearText = "";

    if (_gameData) {
        int tagIdx = (l0 & 0x07) + (isForest ? 8 : 0);
        if (isMountain) tagIdx = 27;
        else if (isHill) tagIdx = 28;
        else if (isWater) tagIdx = (l0 & 0x01) ? 26 : 25;

        std::string tag = "TERRAIN" + std::to_string(tagIdx);
        const auto* entry = _gameData->getPedia().getEntry(tag);
        if (entry && !entry->lines.empty()) {
            std::string t0 = entry->lines[0].getPlainText();
            if (!t0.empty() && t0[0] == '^') t0 = t0.substr(1);
            if (!t0.empty() && t0.front() == '{' && t0.back() == '}') {
                t0 = t0.substr(1, t0.length() - 2);
            }
            if (!t0.empty()) {
                sectionTitle = t0;
            }

            std::string desc;
            std::string bonus;
            bool inBonus = false;

            for (size_t i = 1; i < entry->lines.size(); ++i) {
                const auto& fline = entry->lines[i];
                if ((fline.centered && fline.getPlainText().empty()) || fline.getFormattedText() == "^") {
                    inBonus = true;
                    continue;
                }
                std::string clean = fline.getPlainText();
                if (!fline.spans.empty() && fline.spans[0].emphasized && !desc.empty()) {
                    inBonus = true;
                }
                if (clean.empty())
                    continue;

                if (inBonus) {
                    if (!bonus.empty())
                        bonus += " ";
                    bonus += clean;
                } else {
                    if (!desc.empty())
                        desc += " ";
                    desc += clean;
                }
            }

            if (!desc.empty()) pediaDesc = desc;
            if (!bonus.empty()) clearText = bonus;
        }
    }

    // 4. Lower Section: Section Title in GOLD, Description in GREEN, Clearing Note in GOLD
    // Left and right margins are symmetric (10 pixels each), giving maxWidth = 300
    const int leftMargin = 10;
    const int rightMargin = 10;
    const int maxWidth = 320 - leftMargin - rightMargin; // 300 pixels

    // Section title in GOLD (y=108 for 4 rows, y=124 for 5 rows)
    int titleY = statsY + 17;
    drawTextVirtual(sectionTitle, leftMargin, titleY, pediaGold, FontType::Tiny, TextAlign::Left);

    // Description in GREEN (y=116 for 4 rows, y=132 for 5 rows) wrapped to maxWidth
    int curY = titleY + 8;
    auto descLines = wrapText(pediaDesc, maxWidth, FontType::Tiny);
    for (const auto& line : descLines) {
        drawTextVirtual(line, leftMargin, curY, textGreen, FontType::Tiny, TextAlign::Left);
        curY += 8;
    }

    // Clearing note in GOLD on its own separated line (empty line gap of 6px after description)
    if (!clearText.empty()) {
        int clearY = curY + 6;
        auto clearLines = wrapText(clearText, maxWidth, FontType::Tiny);
        for (const auto& line : clearLines) {
            drawTextVirtual(line, leftMargin, clearY, pediaGold, FontType::Tiny, TextAlign::Left);
            clearY += 8;
        }
    }
}

} // namespace Viceroy
