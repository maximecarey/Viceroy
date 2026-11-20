#include "screens/ScoreScreen.h"
#include "managers/AssetManager.h"
#include "rendering/EntityRenderer.h"
#include <algorithm>
#include <cstdio>
#include <vector>

namespace Viceroy {

ScoreScreen::ScoreScreen(
    const GameState& gameState,
    const Colonize::GameData* gameData
)
    : _gameState(gameState)
    , _gameData(gameData) {}

std::string ScoreScreen::getLabel(size_t index, const std::string& fallback) const {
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

void ScoreScreen::onEnter() {
    Screen::onEnter();
    setBackgroundPicture("WOODPAN2.PIK");

    if (_assetManager) {
        _assetManager->loadSpriteSheet("ICONS.SS");
    }
}

ScreenResult ScoreScreen::handleEvent(const SDL_Event& event) {
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        if (key == SDLK_ESCAPE || key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE || key == SDLK_F10) {
            return ScreenResult::PopScreen;
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        return ScreenResult::PopScreen;
    }
    return ScreenResult::Continue;
}

void ScoreScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);
    const SDL_Color trackBg = getColor(PaletteIndex::Black);

    const auto humanNation = _gameState.getHumanNation();
    const int natIdx = static_cast<int>(humanNation);

    // 1. Title: COLONIZATION SCORE
    std::string title = getLabel(114, "COLONIZATION SCORE");
    drawTextVirtual(title, 160, 10, brightYellow, FontType::Normal, TextAlign::Center);

    // 2. Subtitle: <Difficulty> <Leader> of the <Nationality>: <Season> <Year>
    std::string diffName = "Discoverer";
    int diff = std::clamp(static_cast<int>(_gameState.getDifficulty()), 0, 4);
    if (_gameData) {
        if (const auto* d = _gameData->getDifficultyLevel(diff)) {
            diffName = d->name;
        }
    }

    std::string leader = _gameState.getPlayer(natIdx).name;
    if (leader.empty()) {
        leader = "Leader";
    }

    std::string nationality = "English";
    if (_gameData && natIdx < static_cast<int>(_gameData->getCountries().size())) {
        const auto& c = _gameData->getCountries()[natIdx];
        if (!c.nationality.empty()) {
            nationality = c.nationality;
        }
    }

    std::string seasonName = _gameState.isAutumn() ? "Autumn" : "Spring";
    if (_gameData) {
        std::string s = _gameData->getSeasonName(_gameState.isAutumn() ? 1 : 0);
        if (!s.empty()) seasonName = s;
    }
    const int year = _gameState.getYear();
    std::string dateStr = (year >= 1600) ? (seasonName + " " + std::to_string(year)) : std::to_string(year);

    std::string subtitle = diffName + " " + leader + " of the " + nationality + ": " + dateStr;
    drawTextVirtual(subtitle, 160, 20, brightYellow, FontType::Normal, TextAlign::Center);

    // 3. Population score & dense citizen sprites
    int popScore = 0;
    std::vector<int> citizenSprites;

    // A. Colony citizens
    for (const auto& col : _gameState.getColonies()) {
        if (col.nation == natIdx) {
            for (int i = 0; i < col.population && i < 32; ++i) {
                uint8_t prof = col.profession[i];
                if (prof == static_cast<uint8_t>(Colonize::Profession::PettyCriminal) ||
                    prof == static_cast<uint8_t>(Colonize::Profession::IndenturedServant)) {
                    popScore += 1;
                } else if (prof == static_cast<uint8_t>(Colonize::Profession::FreeColonist)) {
                    popScore += 2;
                } else {
                    popScore += 4; // Specialist
                }
                citizenSprites.push_back(EntityRenderer::getCitizenSpriteIndex(prof));
            }
        }
    }

    // B. Units on map
    for (const auto& u : _gameState.getUnits()) {
        if (u.type != 0xFF && u.owner == natIdx) {
            if (u.type == static_cast<uint8_t>(Colonize::UnitType::Colonist)) {
                if (u.profession == static_cast<uint8_t>(Colonize::Profession::PettyCriminal) ||
                    u.profession == static_cast<uint8_t>(Colonize::Profession::IndenturedServant)) {
                    popScore += 1;
                } else if (u.profession == static_cast<uint8_t>(Colonize::Profession::FreeColonist)) {
                    popScore += 2;
                } else {
                    popScore += 4;
                }
                citizenSprites.push_back(EntityRenderer::getCitizenSpriteIndex(u.profession));
            } else {
                auto ut = static_cast<Colonize::UnitType>(u.type);
                if (ut == Colonize::UnitType::Soldier || ut == Colonize::UnitType::Dragoon ||
                    ut == Colonize::UnitType::Pioneer || ut == Colonize::UnitType::Scout ||
                    ut == Colonize::UnitType::Missionary || ut == Colonize::UnitType::Artillery ||
                    ut == Colonize::UnitType::ContinentalArmy || ut == Colonize::UnitType::ContinentalCavalry ||
                    ut == Colonize::UnitType::ToryRegular || ut == Colonize::UnitType::ToryCavalry) {
                    citizenSprites.push_back(EntityRenderer::getUnitSpriteIndex(u));
                }
            }
        }
    }

    // Citizens Line
    std::string citizensLabel = nationality + " " + getLabel(115, "Citizens") + ": +" + std::to_string(popScore);
    drawTextVirtual(citizensLabel, 14, 34, textGreen, FontType::Normal, TextAlign::Left);

    // Draw citizen sprites densely packed horizontally
    int curX = 14;
    int curY = 44;
    const int stepX = 7;
    const int maxX = 296;

    for (int sIdx : citizenSprites) {
        drawSprite("ICONS.SS", sIdx, curX, curY);
        curX += stepX;
        if (curX + 16 > maxX) {
            curX = 14;
            curY += 13;
        }
    }

    int nextSectionY = citizenSprites.empty() ? 60 : (curY + 18);
    if (nextSectionY < 76) nextSectionY = 76;

    // 4. Continental Congress
    int fatherCount = 0;
    std::vector<std::string> fatherNames;
    for (int i = 0; i < Colonize::NUM_FOUNDING_FATHERS; ++i) {
        if (_gameState.getFoundingFatherOwner(i) == natIdx) {
            fatherCount++;
            if (_gameData && i < static_cast<int>(_gameData->getFoundingFathers().size())) {
                fatherNames.push_back(_gameData->getFoundingFathers()[i].name);
            }
        }
    }

    int congressScore = fatherCount * 5;
    std::string congressLabel = nationality + " " + getLabel(134, "Continental Congress") + ": +" + std::to_string(congressScore);
    drawTextVirtual(congressLabel, 14, nextSectionY, textGreen, FontType::Normal, TextAlign::Left);

    // 4-column Founding Fathers layout
    int fRowY = nextSectionY + 11;
    const int colWidth = 72;
    for (size_t fIdx = 0; fIdx < fatherNames.size(); ++fIdx) {
        int col = static_cast<int>(fIdx % 4);
        int row = static_cast<int>(fIdx / 4);
        drawTextVirtual(fatherNames[fIdx], 14 + col * colWidth, fRowY + row * 10, textGreen, FontType::Tiny, TextAlign::Left);
    }

    // 5. Treasury, Rebel Sentiment, Total Score
    int treasury = _gameState.getGold(humanNation);
    int treasuryScore = treasury / 1000;
    int rebelSentiment = _gameState.calculateRebelSentiment(humanNation);
    int finalScore = _gameData ? _gameState.calculateFinalScore(humanNation, *_gameData)
                               : (popScore + congressScore + treasuryScore + rebelSentiment);

    int bottomTextY = 148;
    std::string goldLabel = getLabel(59, "Gold") + ": (" + std::to_string(treasury) + "g) +" + std::to_string(treasuryScore);
    std::string rebelLabel = getLabel(69, "Rebel") + " " + getLabel(71, "Sentiment") + ": +" + std::to_string(rebelSentiment);
    std::string totalScoreLabel = getLabel(121, "Total Score") + ": " + std::to_string(finalScore);

    drawTextVirtual(goldLabel, 14, bottomTextY, brightYellow, FontType::Normal, TextAlign::Left);
    drawTextVirtual(rebelLabel, 14, bottomTextY + 10, brightYellow, FontType::Normal, TextAlign::Left);
    drawTextVirtual(totalScoreLabel, 14, bottomTextY + 20, brightYellow, FontType::Normal, TextAlign::Left);

    // 6. Score Progress Bar at the bottom
    SDL_Rect trackRect{ 34, 185, 252, 9 };
    drawFilledRect(trackRect, trackBg, true);

    int fillW = std::clamp((finalScore * 250) / 1000, 0, 250);
    if (fillW > 0) {
        SDL_Rect fillRect{ 35, 186, fillW, 7 };
        drawFilledRect(fillRect, textGreen, true);
    }
}

} // namespace Viceroy
