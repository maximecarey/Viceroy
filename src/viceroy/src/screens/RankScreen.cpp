#include "screens/RankScreen.h"
#include "PaletteConstants.h"
#include "colonize/MusicId.h"
#include "managers/AssetManager.h"
#include "managers/SoundManager.h"

#include <algorithm>
#include <cstdio>
#include <vector>

namespace Viceroy {

namespace {

std::string trimSpaces(std::string s) {
    size_t first = 0;
    while (first < s.size() && (s[first] == ' ' || s[first] == '\t' || s[first] == '\r')) {
        ++first;
    }
    size_t last = s.size();
    while (last > first && (s[last - 1] == ' ' || s[last - 1] == '\t' || s[last - 1] == '\r')) {
        --last;
    }
    return s.substr(first, last - first);
}

std::string replaceAll(std::string text, const std::string& from, const std::string& to) {
    if (from.empty()) {
        return text;
    }
    size_t pos = 0;
    while ((pos = text.find(from, pos)) != std::string::npos) {
        text.replace(pos, from.size(), to);
        pos += to.size();
    }
    return text;
}

std::pair<std::string, std::string> splitScoreLine(const std::string& raw, const std::string& leaderName) {
    const size_t commaPos = raw.find(',');
    if (commaPos == std::string::npos) {
        return {trimSpaces(raw), leaderName};
    }
    std::string rankTitle = trimSpaces(raw.substr(0, commaPos));
    std::string dedication = trimSpaces(raw.substr(commaPos + 1));
    dedication = replaceAll(dedication, "%STRING0", leaderName);
    return {rankTitle, dedication};
}

} // namespace

RankScreen::RankScreen(
    int ratingPercent,
    int rankIndex,
    std::string countryName,
    std::string leaderName,
    std::function<void()> onDismiss
)
    : _ratingPercent(std::max(0, ratingPercent))
    , _rankIndex(std::clamp(rankIndex, -1, 23))
    , _countryName(std::move(countryName))
    , _leaderName(std::move(leaderName))
    , _onDismiss(std::move(onDismiss)) {
}

void RankScreen::onEnter() {
    Screen::onEnter();
    setBackgroundPicture("WOODPAN2.PIK");

    if (_assetManager && _rankIndex >= 0) {
        char sheetName[32];
        std::snprintf(sheetName, sizeof(sheetName), "SCORE%02d.SS",
                      std::clamp(_rankIndex + 1, 1, 24));
        _assetManager->loadSpriteSheet(sheetName);
    }

    // DOS 0x3A8F7: rank-dependent fanfare / endgame tune
    if (getSoundManager()) {
        Colonize::MusicId track = Colonize::MusicId::SmokyTune;
        if (_rankIndex >= 23) {
            track = Colonize::MusicId::FiddlersDance;
        } else if (_rankIndex > 6) {
            track = Colonize::MusicId::JineTheCavalry;
        }
        getSoundManager()->playEventMusic(track);
    }
}

ScreenResult RankScreen::handleEvent(const SDL_Event& event) {
    if (_dismissed) {
        return ScreenResult::Continue;
    }

    bool dismiss = false;
    if (event.type == SDL_KEYDOWN) {
        SDL_Keycode key = event.key.keysym.sym;
        if (key == SDLK_ESCAPE || key == SDLK_RETURN ||
            key == SDLK_KP_ENTER || key == SDLK_SPACE) {
            dismiss = true;
        }
    } else if (event.type == SDL_MOUSEBUTTONDOWN && event.button.button == SDL_BUTTON_LEFT) {
        dismiss = true;
    }

    if (dismiss) {
        _dismissed = true;
        if (_onDismiss) {
            auto cb = std::move(_onDismiss);
            cb();
            return ScreenResult::Continue;
        }
        return ScreenResult::PopScreen;
    }
    return ScreenResult::Continue;
}

void RankScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);

    // 1. @EXPLOITS centered header at top of WOODPAN2.PIK
    std::vector<std::string> exploitLines;
    if (getGameData()) {
        if (const auto* entry = getGameData()->getGameText().getEntry("EXPLOITS")) {
            for (const auto& line : entry->lines) {
                std::string s = line.getPlainText();
                if (s.empty() || s[0] == '@') {
                    continue;
                }
                s = replaceAll(s, "%NUMBER0%%", std::to_string(_ratingPercent) + "%");
                s = replaceAll(s, "%NUMBER0", std::to_string(_ratingPercent));
                s = replaceAll(s, "%STRING0", _countryName);
                exploitLines.push_back(std::move(s));
            }
        }
    }
    if (exploitLines.empty()) {
        exploitLines.push_back("COLONIZATION RATING: " + std::to_string(_ratingPercent) + "%");
    }

    int headerY = 5;
    for (const auto& line : exploitLines) {
        drawTextVirtual(line, 160, headerY, brightYellow, FontType::Normal, TextAlign::Center);
        headerY += 8;
    }

    if (_rankIndex < 0) {
        return;
    }

    // 2. Left portrait (SCORE%02d.SS sprite 0 includes its own recessed wooden frame) + caption
    char sheetName[32];
    std::snprintf(sheetName, sizeof(sheetName), "SCORE%02d.SS",
                  std::clamp(_rankIndex + 1, 1, 24));

    int portraitW = 142;
    if (_assetManager) {
        if (auto sheet = _assetManager->loadSpriteSheet(sheetName)) {
            if (!sheet->sprites.empty() && sheet->sprites[0].width > 0) {
                portraitW = sheet->sprites[0].width;
            }
        }
    }
    const int portraitX = 104 - portraitW / 2;
    const int portraitY = 39;
    drawSprite(sheetName, 0, portraitX, portraitY);

    // 3. @SCORE rank title ladder (bottom-right) and portrait dedication caption (x=104, y=142)
    std::vector<std::string> scoreLines;
    if (getGameData()) {
        if (const auto* scoreEntry = getGameData()->getGameText().getEntry("SCORE")) {
            for (const auto& line : scoreEntry->lines) {
                std::string s = line.getPlainText();
                if (!s.empty() && s[0] != '@') {
                    scoreLines.push_back(std::move(s));
                }
            }
        }
    }

    if (_rankIndex < static_cast<int>(scoreLines.size())) {
        // DOS 0x3AAF2: strrchr(leaderName, ' ') extracts surname when multi-word
        std::string displayName = _leaderName;
        const size_t lastSpace = displayName.rfind(' ');
        if (lastSpace != std::string::npos && lastSpace + 1 < displayName.size()) {
            displayName = displayName.substr(lastSpace + 1);
        }

        auto [rankTitle, dedication] = splitScoreLine(scoreLines[_rankIndex], displayName);
        if (!dedication.empty()) {
            drawTextVirtual(dedication, 104, 142, brightYellow,
                            FontType::Normal, TextAlign::Center);
        }

        // Bottom-right @SCORE ladder building upward from rank 0 (y = 187, step = 8)
        const int ladderX = 240;
        const int bottomRowY = 187;
        const int rowStep = 8;
        const int maxVisibleRows = 18;
        const int startIdx = std::max(0, _rankIndex - maxVisibleRows + 1);
        for (int i = startIdx; i <= _rankIndex && i < static_cast<int>(scoreLines.size()); ++i) {
            auto [itemTitle, unusedDed] = splitScoreLine(scoreLines[i], displayName);
            const int rowY = bottomRowY - (i - startIdx) * rowStep;
            const SDL_Color col = (i == _rankIndex) ? brightYellow : textGreen;
            drawTextVirtual(itemTitle, ladderX, rowY, col, FontType::Normal, TextAlign::Center);
        }
    }
}

} // namespace Viceroy
