#include "screens/CongressScreen.h"
#include "game/CongressSystem.h"
#include "managers/AssetManager.h"
#include "models/Colony.h"
#include "rendering/RenderUtils.h"
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

namespace Viceroy {

struct FatherPlacement {
    int fatherId;
    int x;
    int y;
};

// Ground truth 25-entry Z-index permutation and exact coordinates from VICEROY.EXE
static const FatherPlacement kPlacements[25] = {
    {  6,   5,  33 }, // Francisco de Coronado (CC-06.SS)
    { 20,  73,  39 }, // William Brewster (CC-20.SS)
    {  1, 110,  41 }, // Jakob Fugger (CC-01.SS)
    { 23, 168,  44 }, // Juan de Sepulveda (CC-23.SS)
    { 24, 197,  39 }, // Bartolome de Las Casas (CC-24.SS)
    { 22, 228,  42 }, // Jean de Brebeuf (CC-22.SS)
    {  7, 282,  32 }, // Hernando de Soto (CC-07.SS)
    {  3,  39,  40 }, // Peter Stuyvesant (CC-03.SS)
    {  8,  97,  46 }, // Henry Hudson (CC-08.SS)
    { 18, 184,  37 }, // Simon Bolivar (CC-18.SS)
    {  4, 242,  34 }, // Jan de Witt (CC-04.SS)
    { 21,  15,  47 }, // William Penn (CC-21.SS)
    { 10, 131,  39 }, // Hernan Cortes (CC-10.SS)
    { 13, 190,  53 }, // Francis Drake (CC-13.SS)
    {  0, 253,  46 }, // Adam Smith (CC-00.SS)
    { 17,   0,  53 }, // Thomas Paine (CC-17.SS)
    {  5,  50,  54 }, // Ferdinand Magellan (CC-05.SS)
    { 12,   0,  64 }, // Paul Revere (CC-12.SS)
    { 15,  96,  56 }, // Thomas Jefferson (CC-15.SS)
    { 11, 154,  60 }, // George Washington (CC-11.SS)
    {  2, 268,  61 }, // Peter Minuit (CC-02.SS)
    {  9,  39,  65 }, // Sieur de La Salle (CC-09.SS)
    { 14, 225,  64 }, // John Paul Jones (CC-14.SS)
    { 19, 118,  86 }, // Benjamin Franklin (CC-19.SS)
    { 16, 243,  67 }  // Pocahontas (CC-16.SS)
};

CongressScreen::CongressScreen(const GameState& gameState, const Colonize::GameData* gameData)
    : _gameState(gameState)
    , _gameData(gameData) {}

const Colonize::GameData* CongressScreen::getEffectiveGameData() const {
    if (_gameData) return _gameData;
    return getGameData().get();
}

std::string CongressScreen::getLabel(const std::string& section, size_t index, const std::string& fallback) const {
    if (getLabelManager()) {
        std::string s = getLabelManager()->getLabel(section, index);
        if (!s.empty()) return s;
    }
    const auto* gd = getEffectiveGameData();
    if (gd) {
        const auto* entry = gd->getLabels().getEntry(section);
        if (entry) {
            size_t cleanIdx = 0;
            for (const auto& line : entry->lines) {
                std::string s = line.getPlainText();
                if (!s.empty() && s[0] != ';') {
                    if (cleanIdx == index) return s;
                    cleanIdx++;
                }
            }
        }
    }
    return fallback;
}

void CongressScreen::setMode(CongressScreenMode mode) {
    _mode = mode;
    if (_mode == CongressScreenMode::ActivitiesReport) {
        setBackgroundPicture("REPORT3.PIK");
    } else {
        setBackgroundPicture("CCBKGD.PIK");
    }
}

void CongressScreen::onEnter() {
    setMode(CongressScreenMode::ActivitiesReport);

    if (_assetManager) {
        _assetManager->loadSpriteSheet("ICONS.SS");
        _assetManager->loadPicture("REPORT3.PIK");
        _assetManager->loadPicture("CCBKGD.PIK");

        // Preload sprites for elected fathers
        const int humanNation = _gameState.getHumanPlayerIndex();
        if (humanNation >= 0) {
            for (const auto& p : kPlacements) {
                if (_gameState.hasFoundingFather(static_cast<uint8_t>(humanNation),
                                                 static_cast<Colonize::FoundingFatherId>(p.fatherId))) {
                    char sheetName[32];
                    std::snprintf(sheetName, sizeof(sheetName), "CC-%02d.SS", p.fatherId);
                    _assetManager->loadSpriteSheet(sheetName);
                }
            }
        }
    }
}

ScreenResult CongressScreen::handleEvent(const SDL_Event& event) {
    if (_mode == CongressScreenMode::ActivitiesReport) {
        if (event.type == SDL_KEYDOWN) {
            if (event.key.keysym.sym == SDLK_ESCAPE) {
                return ScreenResult::PopScreen;
            }
            setMode(CongressScreenMode::CongressRoom);
            return ScreenResult::Continue;
        }
        if (event.type == SDL_MOUSEBUTTONDOWN) {
            setMode(CongressScreenMode::CongressRoom);
            return ScreenResult::Continue;
        }
        return ScreenResult::Continue;
    }

    // CongressRoom mode: any key or click exits
    if (event.type == SDL_KEYDOWN) {
        return ScreenResult::PopScreen;
    }
    if (event.type == SDL_MOUSEBUTTONDOWN) {
        return ScreenResult::PopScreen;
    }
    return ScreenResult::Continue;
}

void CongressScreen::render(SDL_Renderer* renderer) {
    if (_mode == CongressScreenMode::ActivitiesReport) {
        renderActivitiesReport(renderer);
    } else {
        renderCongressRoom(renderer);
    }
}

void CongressScreen::renderActivitiesReport(SDL_Renderer* renderer) {
    // 1. REPORT3.PIK background
    Screen::render(renderer);

    const int humanNation = _gameState.getHumanPlayerIndex();
    if (humanNation < 0) return;
    const auto nation = static_cast<Colonize::Nation>(humanNation);
    const float sx = getScaleX();
    const float sy = getScaleY();
    const auto* gd = getEffectiveGameData();

    // 2. Title: CONTINENTAL CONGRESS ACTIVITIES (LABELS.TXT @MISC index 37)
    // In original DOS Colonization, the title is rendered in FontType::Tiny, LightBeige (VGA 144), centered at y=5
    std::string titleText = getLabel("MISC", 37, "CONTINENTAL CONGRESS ACTIVITIES");
    drawTextVirtual(renderer, titleText, 160, 5, getColor(PaletteIndex::LightBeige), FontType::Tiny, TextAlign::Center);

    // 3. Next Continental Congress Session: (Candidate Name) (LABELS.TXT @MISC index 112)
    std::string candName = getLabel("MISC", 3, "None");
    int nextFather = _gameState.getNation(humanNation).nextFoundingFather;
    if (nextFather >= 0 && gd && nextFather < static_cast<int>(gd->getFoundingFathers().size())) {
        candName = gd->getFoundingFathers()[nextFather].name;
    } else if (_gameState.getFoundingFatherCount(nation) >= 25) {
        candName = getLabel("MISC", 134, "Continental Congress") + " " + getLabel("MISC", 127, "COMPLETE");
    }
    std::string nextText = getLabel("MISC", 112, "Next Continental Congress Session") + ": (" + candName + ")";
    drawTextVirtual(renderer, nextText, 4, 24, getColor(PaletteIndex::BrightYellow), FontType::Tiny);

    // Liberty Bells Row with black count badge and compacted bell icons
    int bellsTotal = _gameState.getLibertyBellsTotal(nation);
    if (bellsTotal > 0) {
        ResourceRenderOptions opts;
        opts.availableWidth = 186;
        opts.drawNumber = true;
        opts.scaleX = sx;
        opts.scaleY = sy;
        opts.defaultStep = 12;
        opts.minStep = 2;
        drawResourceIcons(renderer, "ICONS.SS", 62, bellsTotal, 4, 35, opts);
    }

    // 4. Rebel Sentiment: X%   Tory Sentiment:   Y% (LABELS.TXT @MISC indices 69, 70, 71)
    int totalPop = 0;
    int totalRebels = 0;
    for (const auto& col : _gameState.getColonies()) {
        if (col.nation == humanNation) {
            totalPop += col.population;
            uint32_t rebels = col.rebelDividend;
            uint32_t divisor = col.rebelDivisor;
            int solPct = (divisor > 0) ? static_cast<int>(rebels * 100 / divisor) : 0;
            if (_gameState.hasFoundingFather(col.nation, Colonize::FoundingFatherId::SimonBolivar)) {
                solPct += 20;
            }
            solPct = std::clamp(solPct, 0, 100);
            totalRebels += (col.population * solPct + 50) / 100;
        }
    }
    int rebelPct = (totalPop > 0) ? std::clamp((totalRebels * 100) / totalPop, 0, 100) : 0;
    int toryPct = 100 - rebelPct;
    std::string rebelWord = getLabel("MISC", 69, "Rebel");
    std::string toryWord = getLabel("MISC", 70, "Tory");
    std::string sentimentWord = getLabel("MISC", 71, "Sentiment");
    std::string sentText = rebelWord + " " + sentimentWord + ": " + std::to_string(rebelPct) + "%  " +
                           toryWord + " " + sentimentWord + ": " + std::to_string(toryPct) + "%";
    drawTextVirtual(renderer, sentText, 4, 58, getColor(PaletteIndex::BrightYellow), FontType::Tiny);

    // Sentiment Icons (Rebel flag 123, Crown 124) - 15 total icons in classic layout
    constexpr int kMaxSentimentIcons = 15;
    int rebelIcons = 0;
    if (rebelPct > 0) {
        rebelIcons = std::max(1, (rebelPct * kMaxSentimentIcons + 50) / 100);
    }
    int toryIcons = kMaxSentimentIcons - rebelIcons;
    for (int i = 0; i < rebelIcons; ++i) {
        drawSprite(renderer, "ICONS.SS", 123, 4 + i * 14, 68, sx, sy);
    }
    for (int i = 0; i < toryIcons; ++i) {
        drawSprite(renderer, "ICONS.SS", 124, 4 + (rebelIcons + i) * 14, 68, sx, sy);
    }

    // 5. Expeditionary Force (LABELS.TXT @MISC index 85)
    std::string country;
    if (gd) {
        const auto* c = gd->getCountryByIndex(humanNation);
        if (c && !c->nationality.empty()) {
            country = c->nationality;
        }
    }
    if (country.empty()) {
        country = _gameState.getPlayer(humanNation).country;
    }
    if (country.empty()) {
        country = "Royal";
    }
    std::string forceTitle = country + " " + getLabel("MISC", 85, "Expeditionary Force") + ":";
    drawTextVirtual(renderer, forceTitle, 4, 90, getColor(PaletteIndex::BrightYellow), FontType::Tiny);

    uint16_t regulars = _gameState.getHeader().expeditionaryForce[0];
    uint16_t cavalry = _gameState.getHeader().expeditionaryForce[1];
    uint16_t manOfWar = _gameState.getHeader().expeditionaryForce[2];
    uint16_t artillery = _gameState.getHeader().expeditionaryForce[3];

    // Fallback to starting REF if uninitialized in state
    if (regulars == 0 && cavalry == 0 && manOfWar == 0 && artillery == 0) {
        int diff = static_cast<int>(_gameState.getDifficulty());
        static const uint16_t kDefRegulars[]  = {15, 17, 21, 25, 31};
        static const uint16_t kDefCavalry[]   = { 5,  6,  9, 11, 14};
        static const uint16_t kDefArtillery[] = { 2,  3,  4,  5,  7};
        static const uint16_t kDefManOfWar[]  = { 2,  2,  3,  4,  4};
        int dIdx = std::clamp(diff, 0, 4);
        regulars = kDefRegulars[dIdx];
        cavalry = kDefCavalry[dIdx];
        artillery = kDefArtillery[dIdx];
        manOfWar = kDefManOfWar[dIdx];
    }

    // Units rendered using standard drawResourceIcons with badge across continuous columns (no gaps)
    if (regulars > 0) {
        ResourceRenderOptions opts;
        opts.availableWidth = 140;
        opts.drawNumber = true;
        opts.scaleX = sx;
        opts.scaleY = sy;
        opts.defaultStep = 8;
        opts.minStep = 2;
        drawResourceIcons(renderer, "ICONS.SS", 125, regulars, 4, 102, opts);
    }
    if (cavalry > 0) {
        ResourceRenderOptions opts;
        opts.availableWidth = 57;
        opts.drawNumber = true;
        opts.scaleX = sx;
        opts.scaleY = sy;
        opts.defaultStep = 9;
        opts.minStep = 2;
        drawResourceIcons(renderer, "ICONS.SS", 126, cavalry, 144, 102, opts);
    }
    if (artillery > 0) {
        ResourceRenderOptions opts;
        opts.availableWidth = 67;
        opts.drawNumber = true;
        opts.scaleX = sx;
        opts.scaleY = sy;
        opts.defaultStep = 8;
        opts.minStep = 2;
        drawResourceIcons(renderer, "ICONS.SS", 9, artillery, 201, 102, opts);
    }
    if (manOfWar > 0) {
        ResourceRenderOptions opts;
        opts.availableWidth = 46;
        opts.drawNumber = true;
        opts.scaleX = sx;
        opts.scaleY = sy;
        opts.defaultStep = 8;
        opts.minStep = 2;
        drawResourceIcons(renderer, "ICONS.SS", 127, manOfWar, 268, 102, opts);
    }

    // 6. Founding Fathers (LABELS.TXT @MISC index 89)
    drawTextVirtual(renderer, getLabel("MISC", 89, "Founding Fathers") + ":", 4, 124, getColor(PaletteIndex::BrightYellow), FontType::Tiny);

    std::vector<std::string> fatherNames;
    for (int i = 0; i < Colonize::NUM_FOUNDING_FATHERS; ++i) {
        if (_gameState.getFoundingFatherOwner(i) == static_cast<int8_t>(humanNation)) {
            if (gd && i < static_cast<int>(gd->getFoundingFathers().size())) {
                fatherNames.push_back(gd->getFoundingFathers()[i].name);
            }
        }
    }

    int curX = 4;
    int curY = 134;
    const int maxLineWidth = 200; // Leave room before advisor desk
    for (size_t i = 0; i < fatherNames.size(); ++i) {
        std::string item = fatherNames[i];
        int itemW = measureText(item, FontType::Tiny);
        if (curX > 4 && curX + itemW > maxLineWidth) {
            curX = 4;
            curY += 9;
        }
        drawTextVirtual(renderer, item, curX, curY, getColor(PaletteIndex::LightBeige), FontType::Tiny);
        curX += itemW + 28; // Authentic spacing between names matching DOS ground truth
    }

    // 7. OK Button at bottom right (LABELS.TXT @MISC index 46)
    SDL_Rect okRect = {286, 184, 30, 14};
    drawStrokedRect(okRect, getColor(PaletteIndex::DarkRed), 1, true);
    drawTextVirtual(renderer, getLabel("MISC", 46, "OK"), 301, 188, getColor(PaletteIndex::BrightYellow), FontType::Tiny, TextAlign::Center);
}

void CongressScreen::renderCongressRoom(SDL_Renderer* renderer) {
    // 1. Room background
    Screen::render(renderer);

    const int humanNation = _gameState.getHumanPlayerIndex();
    if (humanNation < 0) return;

    // 2. Draw all elected Founding Fathers in exact ground-truth Z-index order
    for (const auto& p : kPlacements) {
        if (_gameState.hasFoundingFather(static_cast<uint8_t>(humanNation),
                                         static_cast<Colonize::FoundingFatherId>(p.fatherId))) {
            char sheetName[32];
            std::snprintf(sheetName, sizeof(sheetName), "CC-%02d.SS", p.fatherId);
            drawSprite(renderer, sheetName, 0, p.x, p.y, getScaleX(), getScaleY());
        }
    }
}

} // namespace Viceroy
