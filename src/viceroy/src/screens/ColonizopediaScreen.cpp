#include "screens/ColonizopediaScreen.h"
#include "managers/AssetManager.h"
#include "rendering/EntityRenderer.h"
#include <algorithm>
#include <cstdio>

namespace Viceroy {

ColonizopediaScreen::ColonizopediaScreen(
    const GameState& gameState,
    const Colonize::GameData* gameData,
    ColonizopediaCategory initialCategory,
    int initialTopicIndex
)
    : _gameState(gameState)
    , _gameData(gameData)
    , _currentCategory(initialCategory)
    , _currentTopicIndex(initialTopicIndex) {}

std::string ColonizopediaScreen::getLabel(size_t index, const std::string& fallback) const {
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

void ColonizopediaScreen::populateTopicsForCategory(ColonizopediaCategory cat) {
    _topics.clear();
    _topicPage = 0;

    switch (cat) {
        case ColonizopediaCategory::Cargo: {
            static const char* kCargoNames[16] = {
                "Food", "Sugar", "Tobacco", "Cotton", "Furs", "Lumber", "Ore", "Silver",
                "Horses", "Rum", "Cigars", "Cloth", "Coats", "Trade Goods", "Tools", "Muskets"
            };
            for (int i = 0; i < 16; ++i) {
                PediaTopic t;
                t.title = kCargoNames[i];
                if (_gameData) {
                    if (const auto* c = _gameData->getCargoByIndex(i)) t.title = c->name;
                }
                t.entryTag = "CARGO" + std::to_string(i);
                t.spriteSheet = "ICONS.SS";
                t.spriteIndex = 22 + i;
                _topics.push_back(t);
            }
            break;
        }
        case ColonizopediaCategory::Units: {
            static const char* kUnitNames[24] = {
                "Colonist", "Soldier", "Pioneer", "Missionary", "Dragoon", "Scout",
                "Regular", "Continental Cavalry", "Cavalry", "Continental Army", "Treasure",
                "Artillery", "Wagon Train", "Caravel", "Merchantman", "Galleon", "Privateer",
                "Frigate", "Man-O'-War", "Indian Brave", "Armed Brave", "Mounted Brave",
                "Mounted Warrior", "Damaged Artillery"
            };
            for (int i = 0; i < 24; ++i) {
                PediaTopic t;
                t.title = kUnitNames[i];
                if (_gameData) {
                    if (const auto* u = _gameData->getUnitByIndex(i)) t.title = u->name;
                }
                t.entryTag = "UNIT" + std::to_string(i);
                t.spriteSheet = "ICONS.SS";
                t.spriteIndex = 68; // Default unit icon
                _topics.push_back(t);
            }
            break;
        }
        case ColonizopediaCategory::Terrain: {
            static const char* kTerrainNames[29] = {
                "Tundra", "Desert", "Plains", "Prairie", "Grassland", "Savannah", "Marsh", "Swamp",
                "Boreal Forest", "Scrub Forest", "Mixed Forest", "Broadleaf Forest", "Conifer Forest",
                "Tropical Forest", "Wetland Forest", "Rain Forest", "Arctic", "Ocean", "Sea Lane",
                "Mountains", "Hills", "Tundra (River)", "Desert (River)", "Plains (River)",
                "Prairie (River)", "Grassland (River)", "Savannah (River)", "Marsh (River)", "Swamp (River)"
            };
            for (int i = 0; i < 29; ++i) {
                PediaTopic t;
                t.title = kTerrainNames[i];
                t.entryTag = "TERRAIN" + std::to_string(i);
                t.spriteSheet = "TERRAIN.SS";
                t.spriteIndex = i % 16;
                _topics.push_back(t);
            }
            break;
        }
        case ColonizopediaCategory::Skills: {
            static const char* kSkillNames[28] = {
                "Expert Farmer", "Master Sugar Planter", "Master Tobacco Planter", "Master Cotton Planter",
                "Expert Fur Trapper", "Expert Lumberjack", "Expert Ore Miner", "Expert Silver Miner",
                "Expert Fisherman", "Master Distiller", "Master Tobacconist", "Master Weaver",
                "Master Fur Trader", "Master Carpenter", "Master Blacksmith", "Master Gunsmith",
                "Firebrand Preacher", "Elder Statesman", "Expert Teacher", "Free Colonist",
                "Hardy Pioneer", "Veteran Soldier", "Seasoned Scout", "Veteran Dragoon",
                "Jesuit Missionary", "Indentured Servant", "Petty Criminal", "Indian Convert"
            };
            for (int i = 0; i < 28; ++i) {
                PediaTopic t;
                t.title = kSkillNames[i];
                if (_gameData) {
                    if (const auto* j = _gameData->getProfessionByIndex(i)) t.title = j->expertTitle;
                }
                t.entryTag = "JOB" + std::to_string(i);
                t.spriteSheet = "ICONS.SS";
                t.spriteIndex = EntityRenderer::getCitizenSpriteIndex(static_cast<uint8_t>(i));
                _topics.push_back(t);
            }
            break;
        }
        case ColonizopediaCategory::Buildings: {
            static const char* kBuildingNames[42] = {
                "Stockade", "Fort", "Fortress", "Armory", "Magazine", "Arsenal",
                "Docks", "Drydock", "Shipyard", "Town Hall (Level 1)", "Town Hall (Level 2)",
                "Town Hall (Level 3)", "Schoolhouse", "College", "University", "Warehouse",
                "Warehouse Expansion", "Stable", "Custom House", "Printing Press", "Newspaper",
                "Weaver's House", "Weaver's Shop", "Textile Mill", "Tobacconist's House",
                "Tobacconist's Shop", "Cigar Factory", "Rum Distiller's House", "Rum Distillery",
                "Rum Factory", "Capitol", "Capitol Expansion", "Fur Trader's House",
                "Fur Trading Post", "Fur Factory", "Carpenter's Shop", "Lumber Mill",
                "Church", "Cathedral", "Blacksmith's House", "Blacksmith's Shop", "Iron Works"
            };
            for (int i = 0; i < 42; ++i) {
                PediaTopic t;
                t.title = kBuildingNames[i];
                if (_gameData && i < static_cast<int>(_gameData->getBuildings().size())) {
                    t.title = _gameData->getBuildings()[i].name;
                }
                t.entryTag = "BUILDING" + std::to_string(i);
                t.spriteSheet = "BUILDING.SS";
                t.spriteIndex = i;
                _topics.push_back(t);
            }
            break;
        }
        case ColonizopediaCategory::FoundingFathers: {
            static const char* kFatherNames[25] = {
                "Adam Smith", "Jakob Fugger", "Peter Minuit", "Peter Stuyvesant", "Jan de Witt",
                "Ferdinand Magellan", "Francisco Coronado", "Hernando de Soto", "Henry Hudson", "Sieur De La Salle",
                "Hernan Cortes", "George Washington", "Paul Revere", "Francis Drake", "John Paul Jones",
                "Thomas Jefferson", "Pocahontas", "Thomas Paine", "Simon Bolivar", "Benjamin Franklin",
                "William Brewster", "William Penn", "Jean de Brebeuf", "Juan de Sepulveda", "Bartolome de las Casas"
            };
            for (int i = 0; i < 25; ++i) {
                PediaTopic t;
                t.title = kFatherNames[i];
                t.entryTag = "FATHER" + std::to_string(i);
                char sheetBuf[16];
                std::snprintf(sheetBuf, sizeof(sheetBuf), "CC-%02d.SS", i);
                t.spriteSheet = sheetBuf;
                t.spriteIndex = 0;
                _topics.push_back(t);
            }
            break;
        }
        case ColonizopediaCategory::Concepts: {
            static const char* kConcepts[12] = {
                "Disband", "Fortify", "Plowing", "Roads", "Sentry", "Trade Route",
                "Veteran Units", "Prices", "Taxes", "Liberty Bells", "Crosses", "Hammers"
            };
            for (int i = 0; i < 12; ++i) {
                PediaTopic t;
                t.title = kConcepts[i];
                t.entryTag = "CONCEPT" + std::to_string(i);
                t.spriteSheet = "ICONS.SS";
                t.spriteIndex = 54 + (i % 10);
                _topics.push_back(t);
            }
            break;
        }
        default:
            break;
    }
}

void ColonizopediaScreen::selectCategory(ColonizopediaCategory category) {
    _currentCategory = category;
    _currentTopicIndex = -1;
    if (category != ColonizopediaCategory::MainCategories) {
        populateTopicsForCategory(category);
    }
}

void ColonizopediaScreen::selectTopic(int topicIndex) {
    if (topicIndex >= 0 && topicIndex < static_cast<int>(_topics.size())) {
        _currentTopicIndex = topicIndex;
    }
}

void ColonizopediaScreen::onEnter() {
    Screen::onEnter();
    setBackgroundPicture("WOODPANL.PIK");
    if (_assetManager) {
        _assetManager->loadSpriteSheet("ICONS.SS");
        _assetManager->loadSpriteSheet("BUILDING.SS");
        _assetManager->loadSpriteSheet("TERRAIN.SS");
    }

    if (_currentCategory != ColonizopediaCategory::MainCategories) {
        populateTopicsForCategory(_currentCategory);
    }
}

ScreenResult ColonizopediaScreen::handleEvent(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        if (key == SDLK_ESCAPE) {
            if (_currentTopicIndex >= 0) {
                _currentTopicIndex = -1;
                return ScreenResult::Continue;
            } else if (_currentCategory != ColonizopediaCategory::MainCategories) {
                _currentCategory = ColonizopediaCategory::MainCategories;
                return ScreenResult::Continue;
            } else {
                return ScreenResult::PopScreen;
            }
        }
        if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) {
            if (_currentTopicIndex >= 0) {
                _currentTopicIndex = -1;
                return ScreenResult::Continue;
            }
        }
        if (_currentTopicIndex >= 0) {
            if (key == SDLK_RIGHT || key == SDLK_DOWN) {
                if (_currentTopicIndex + 1 < static_cast<int>(_topics.size())) {
                    _currentTopicIndex++;
                }
                return ScreenResult::Continue;
            }
            if (key == SDLK_LEFT || key == SDLK_UP) {
                if (_currentTopicIndex > 0) {
                    _currentTopicIndex--;
                }
                return ScreenResult::Continue;
            }
        } else if (_currentCategory != ColonizopediaCategory::MainCategories) {
            if (key == SDLK_RIGHT || key == SDLK_PAGEDOWN) {
                if ((_topicPage + 1) * kTopicsPerPage < static_cast<int>(_topics.size())) {
                    _topicPage++;
                }
                return ScreenResult::Continue;
            }
            if (key == SDLK_LEFT || key == SDLK_PAGEUP) {
                if (_topicPage > 0) {
                    _topicPage--;
                }
                return ScreenResult::Continue;
            }
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        float sx = getScaleX();
        float sy = getScaleY();
        int vx = (sx > 0.0f) ? static_cast<int>(event.button.x / sx) : event.button.x;
        int vy = (sy > 0.0f) ? static_cast<int>(event.button.y / sy) : event.button.y;

        // Exit / OK Button (270..314, 174..194)
        if (vx >= 270 && vx <= 314 && vy >= 174 && vy <= 194) {
            if (_currentTopicIndex >= 0) {
                _currentTopicIndex = -1;
                return ScreenResult::Continue;
            } else if (_currentCategory != ColonizopediaCategory::MainCategories) {
                _currentCategory = ColonizopediaCategory::MainCategories;
                return ScreenResult::Continue;
            } else {
                return ScreenResult::PopScreen;
            }
        }

        // Back button (16..72, 174..194)
        if (vx >= 16 && vx <= 72 && vy >= 174 && vy <= 194) {
            if (_currentTopicIndex >= 0) {
                _currentTopicIndex = -1;
                return ScreenResult::Continue;
            } else if (_currentCategory != ColonizopediaCategory::MainCategories) {
                _currentCategory = ColonizopediaCategory::MainCategories;
                return ScreenResult::Continue;
            }
        }

        // Main Categories clicks
        if (_currentCategory == ColonizopediaCategory::MainCategories) {
            for (size_t i = 0; i < _clickRects.size(); ++i) {
                const auto& r = _clickRects[i];
                if (vx >= r.x && vx <= r.x + r.w && vy >= r.y && vy <= r.y + r.h) {
                    selectCategory(static_cast<ColonizopediaCategory>(i + 1));
                    return ScreenResult::Continue;
                }
            }
        }
        // Topic list clicks
        else if (_currentTopicIndex == -1) {
            // More button (190..250, 174..194)
            if (vx >= 190 && vx <= 250 && vy >= 174 && vy <= 194 && _topics.size() > kTopicsPerPage) {
                if ((_topicPage + 1) * kTopicsPerPage < static_cast<int>(_topics.size())) {
                    _topicPage++;
                } else {
                    _topicPage = 0;
                }
                return ScreenResult::Continue;
            }

            for (size_t i = 0; i < _clickRects.size(); ++i) {
                const auto& r = _clickRects[i];
                if (vx >= r.x && vx <= r.x + r.w && vy >= r.y && vy <= r.y + r.h) {
                    int chosenIdx = _topicPage * kTopicsPerPage + static_cast<int>(i);
                    selectTopic(chosenIdx);
                    return ScreenResult::Continue;
                }
            }
        }
    }
    return ScreenResult::Continue;
}

void ColonizopediaScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    if (_currentTopicIndex >= 0) {
        renderArticle(renderer);
    } else if (_currentCategory != ColonizopediaCategory::MainCategories) {
        renderTopicList(renderer);
    } else {
        renderMainCategories(renderer);
    }
}

void ColonizopediaScreen::renderMainCategories(SDL_Renderer* renderer) {
    const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
    const SDL_Color gold = getColor(PaletteIndex::GoldEmphasis);
    const SDL_Color lightBeige = getColor(PaletteIndex::LightBeige);
    const SDL_Color textWhite = getColor(PaletteIndex::White);
    const SDL_Color panelBg = getColor(PaletteIndex::BrownSelection);
    const SDL_Color panelBorder = getColor(PaletteIndex::BrownBorder);

    // Title: ENCYCLOPEDIA OF COLONIZATION (LABELS.TXT 123)
    std::string title = getLabel(123, "ENCYCLOPEDIA OF COLONIZATION");
    drawTextVirtual(title, 160, 14, brightYellow, FontType::Normal, TextAlign::Center);

    SDL_Rect mainBox{ 32, 30, 256, 138 };
    drawFilledRect(mainBox, panelBg, true);
    drawStrokedRect(mainBox, panelBorder, 1, true);

    drawTextVirtual("Select a Category to browse:", 160, 36, gold, FontType::Tiny, TextAlign::Center);

    static const char* kCategories[7] = {
        "1. Cargo Types",
        "2. Unit Types",
        "3. Terrain Types",
        "4. Colonist Skills",
        "5. Colony Buildings",
        "6. Founding Fathers",
        "7. Game Concepts"
    };

    _clickRects.clear();
    int rowY = 50;
    for (int i = 0; i < 7; ++i) {
        SDL_Rect itemRect{ 44, rowY, 232, 14 };
        _clickRects.push_back(itemRect);

        drawFilledRect(itemRect, getColor(PaletteIndex::Black), true);
        drawStrokedRect(itemRect, panelBorder, 1, true);
        drawTextVirtual(kCategories[i], 52, rowY + 3, textWhite, FontType::Tiny, TextAlign::Left);

        rowY += 16;
    }

    // Exit Button
    SDL_Rect exitBtn{ 272, 174, 34, 16 };
    drawFilledRect(exitBtn, panelBg, true);
    drawStrokedRect(exitBtn, panelBorder, 1, true);
    std::string exitStr = getLabel(125, "(Exit)");
    drawTextVirtual(exitStr, 289, 178, brightYellow, FontType::Normal, TextAlign::Center);
}

void ColonizopediaScreen::renderTopicList(SDL_Renderer* renderer) {
    const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
    const SDL_Color gold = getColor(PaletteIndex::GoldEmphasis);
    const SDL_Color lightBeige = getColor(PaletteIndex::LightBeige);
    const SDL_Color textWhite = getColor(PaletteIndex::White);
    const SDL_Color panelBg = getColor(PaletteIndex::BrownSelection);
    const SDL_Color panelBorder = getColor(PaletteIndex::BrownBorder);

    static const char* kCategoryTitles[8] = {
        "Categories", "Cargo Types", "Unit Types", "Terrain Types",
        "Colonist Skills", "Colony Buildings", "Founding Fathers", "Game Concepts"
    };
    int catIdx = static_cast<int>(_currentCategory);
    std::string catTitle = (catIdx >= 0 && catIdx < 8) ? kCategoryTitles[catIdx] : "Articles";
    drawTextVirtual(catTitle, 160, 14, brightYellow, FontType::Normal, TextAlign::Center);

    SDL_Rect listPanel{ 16, 28, 288, 142 };
    drawFilledRect(listPanel, panelBg, true);
    drawStrokedRect(listPanel, panelBorder, 1, true);

    _clickRects.clear();
    int startIdx = _topicPage * kTopicsPerPage;
    int endIdx = std::min(static_cast<int>(_topics.size()), startIdx + kTopicsPerPage);

    // 2-column list (6 rows x 2 cols = 12 items)
    for (int i = startIdx; i < endIdx; ++i) {
        int itemIdx = i - startIdx;
        int col = (itemIdx < 6) ? 0 : 1;
        int row = (itemIdx < 6) ? itemIdx : (itemIdx - 6);

        int itemX = (col == 0) ? 22 : 162;
        int itemY = 34 + row * 22;

        SDL_Rect itemRect{ itemX, itemY, 136, 19 };
        _clickRects.push_back(itemRect);

        drawFilledRect(itemRect, getColor(PaletteIndex::Black), true);
        drawStrokedRect(itemRect, panelBorder, 1, true);

        const auto& t = _topics[i];
        if (!t.spriteSheet.empty()) {
            drawSprite(t.spriteSheet, t.spriteIndex, itemX + 3, itemY + 2);
        }
        std::string nameStr = t.title;
        if (nameStr.length() > 18) nameStr = nameStr.substr(0, 16) + "..";
        drawTextVirtual(nameStr, itemX + 22, itemY + 5, textWhite, FontType::Tiny, TextAlign::Left);
    }

    // Back to Categories button
    SDL_Rect backBtn{ 16, 174, 60, 16 };
    drawFilledRect(backBtn, panelBg, true);
    drawStrokedRect(backBtn, panelBorder, 1, true);
    drawTextVirtual("Categories", 46, 178, lightBeige, FontType::Tiny, TextAlign::Center);

    // Pagination info & More button
    if (_topics.size() > kTopicsPerPage) {
        char pageBuf[32];
        std::snprintf(pageBuf, sizeof(pageBuf), "Page %d of %d", _topicPage + 1,
                      static_cast<int>((_topics.size() + kTopicsPerPage - 1) / kTopicsPerPage));
        drawTextVirtual(pageBuf, 88, 178, lightBeige, FontType::Tiny, TextAlign::Left);

        SDL_Rect moreBtn{ 190, 174, 56, 16 };
        drawFilledRect(moreBtn, panelBg, true);
        drawStrokedRect(moreBtn, panelBorder, 1, true);
        std::string moreStr = getLabel(124, "(More)");
        drawTextVirtual(moreStr, 218, 178, gold, FontType::Tiny, TextAlign::Center);
    }

    // Exit Button
    SDL_Rect exitBtn{ 272, 174, 34, 16 };
    drawFilledRect(exitBtn, panelBg, true);
    drawStrokedRect(exitBtn, panelBorder, 1, true);
    std::string exitStr = getLabel(125, "(Exit)");
    drawTextVirtual(exitStr, 289, 178, brightYellow, FontType::Normal, TextAlign::Center);
}

void ColonizopediaScreen::renderArticle(SDL_Renderer* renderer) {
    if (_currentTopicIndex < 0 || _currentTopicIndex >= static_cast<int>(_topics.size())) return;

    const auto& topic = _topics[_currentTopicIndex];
    const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
    const SDL_Color gold = getColor(PaletteIndex::GoldEmphasis);
    const SDL_Color lightBeige = getColor(PaletteIndex::LightBeige);
    const SDL_Color textWhite = getColor(PaletteIndex::White);
    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);
    const SDL_Color panelBg = getColor(PaletteIndex::BrownSelection);
    const SDL_Color panelBorder = getColor(PaletteIndex::BrownBorder);

    // Title at top
    drawTextVirtual(topic.title, 160, 14, brightYellow, FontType::Normal, TextAlign::Center);

    SDL_Rect articleBox{ 16, 28, 288, 142 };
    drawFilledRect(articleBox, panelBg, true);
    drawStrokedRect(articleBox, panelBorder, 1, true);

    // Left Icon Card Box at (22, 34, 52, 52)
    SDL_Rect iconBox{ 22, 34, 52, 52 };
    drawFilledRect(iconBox, getColor(PaletteIndex::Black), true);
    drawStrokedRect(iconBox, panelBorder, 1, true);

    if (!topic.spriteSheet.empty()) {
        drawSprite(topic.spriteSheet, topic.spriteIndex, 32, 44);
    }

    // Article Content lookup from PEDIA.TXT
    std::string articleText;
    std::string specialEffect;
    if (_gameData) {
        const auto& pedia = _gameData->getPedia();
        if (const auto* entry = pedia.getEntry(topic.entryTag)) {
            for (const auto& line : entry->lines) {
                std::string t = line.getPlainText();
                if (!t.empty()) {
                    if (t.find('{') != std::string::npos) {
                        specialEffect += t + " ";
                    } else {
                        articleText += t + " ";
                    }
                }
            }
        }
    }

    if (articleText.empty() && specialEffect.empty()) {
        articleText = topic.title + " is an integral component of the colonization and development of the New World.";
    }

    // Right of icon: Topic Header Details
    drawTextVirtual(topic.title, 82, 36, gold, FontType::Normal, TextAlign::Left);
    drawTextVirtual("Colonizopedia Reference Guide", 82, 48, lightBeige, FontType::Tiny, TextAlign::Left);

    // Render formatted text spans in body
    int textY = 92;
    size_t charPos = 0;
    while (charPos < articleText.length() && textY < 156) {
        size_t len = std::min<size_t>(54, articleText.length() - charPos);
        // Find last space
        if (charPos + len < articleText.length()) {
            size_t sp = articleText.rfind(' ', charPos + len);
            if (sp != std::string::npos && sp > charPos) {
                len = sp - charPos;
            }
        }
        std::string lineStr = articleText.substr(charPos, len);
        drawTextVirtual(lineStr, 24, textY, textWhite, FontType::Tiny, TextAlign::Left);
        charPos += len;
        while (charPos < articleText.length() && articleText[charPos] == ' ') charPos++;
        textY += 9;
    }

    // Special Effect / Rule summary
    if (!specialEffect.empty() && textY < 162) {
        if (specialEffect.length() > 54) specialEffect = specialEffect.substr(0, 52) + "..";
        drawTextVirtual(specialEffect, 24, textY, textGreen, FontType::Tiny, TextAlign::Left);
    }

    // Navigation Buttons at bottom
    // Back to Topics (16..68, 174..194)
    SDL_Rect backBtn{ 16, 174, 52, 16 };
    drawFilledRect(backBtn, panelBg, true);
    drawStrokedRect(backBtn, panelBorder, 1, true);
    drawTextVirtual("Topics", 42, 178, lightBeige, FontType::Tiny, TextAlign::Center);

    // Prev / Next indicators
    char navBuf[48];
    std::snprintf(navBuf, sizeof(navBuf), "< Article %d / %d >", _currentTopicIndex + 1, static_cast<int>(_topics.size()));
    drawTextVirtual(navBuf, 160, 178, gold, FontType::Tiny, TextAlign::Center);

    // Exit Button
    SDL_Rect exitBtn{ 272, 174, 34, 16 };
    drawFilledRect(exitBtn, panelBg, true);
    drawStrokedRect(exitBtn, panelBorder, 1, true);
    std::string exitStr = getLabel(125, "(Exit)");
    drawTextVirtual(exitStr, 289, 178, brightYellow, FontType::Normal, TextAlign::Center);
}

} // namespace Viceroy
