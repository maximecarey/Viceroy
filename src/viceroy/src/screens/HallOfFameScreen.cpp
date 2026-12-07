#include "screens/HallOfFameScreen.h"
#include "game/GameState.h"
#include "managers/AssetManager.h"
#include "PaletteConstants.h"

#include <algorithm>
#include <cstring>

namespace Viceroy {

HallOfFameScreen::HallOfFameScreen(
    int highlightIndex,
    const HallOfFameEntry* overflowEntry,
    std::function<void()> onDismiss
)
    : _highlightIndex(highlightIndex)
    , _hasOverflowEntry(overflowEntry != nullptr && highlightIndex >= static_cast<int>(HallOfFame::kMaxEntries))
    , _onDismiss(std::move(onDismiss)) {
    if (_hasOverflowEntry && overflowEntry) {
        _overflowEntry = *overflowEntry;
    }
}

std::string HallOfFameScreen::getMiscLabel(size_t index, const std::string& fallback) const {
    if (getLabelManager()) {
        std::string s = getLabelManager()->getLabel("MISC", index);
        if (!s.empty()) {
            return s;
        }
    }
    if (getGameData()) {
        const auto* entry = getGameData()->getLabels().getEntry("MISC");
        if (entry && index < entry->lines.size()) {
            return entry->lines[index].getPlainText();
        }
    }
    return fallback;
}

void HallOfFameScreen::onEnter() {
    Screen::onEnter();
    _dismissed = false;
    setBackgroundPicture("WOODPANL.PIK");
    _hallOfFame.loadFromAssetsDir(getAssetsPath());
    _entries = _hallOfFame.getValidEntries();
    if (_hasOverflowEntry && _entries.size() >= HallOfFame::kMaxEntries) {
        // DOS 0x3AD2E: if a 6th overflow entry exists, display it in slot 4 highlighted
        _entries[HallOfFame::kMaxEntries - 1] = _overflowEntry;
    }
}

ScreenResult HallOfFameScreen::handleEvent(const SDL_Event& event) {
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
        if (_dismissed) {
            return ScreenResult::Continue;
        }
        if (_onDismiss) {
            _dismissed = true;
            auto cb = std::move(_onDismiss);
            if (getScreenManager()) {
                getScreenManager()->popScreen();
            }
            cb();
            return ScreenResult::Continue;
        }
        return ScreenResult::PopScreen;
    }
    return ScreenResult::Continue;
}

void HallOfFameScreen::render(SDL_Renderer* renderer) {
    Screen::render(renderer);

    const SDL_Color brightYellow = getColor(PaletteIndex::BrightYellow);
    const SDL_Color textGreen = getColor(PaletteIndex::TextGreen);

    const std::string title = getMiscLabel(192, "COLONIZATION HALL OF FAME");
    drawTextVirtual(title, 160, 4, textGreen, FontType::Normal, TextAlign::Center);

    const std::string ofTheWord = getMiscLabel(19, "of the");
    const std::string coloniesWord = getMiscLabel(95, "Colonies");
    const std::string toWord = getMiscLabel(193, "to");
    const std::string adWord = getMiscLabel(194, "A.D.");
    const std::string presidentWord = getMiscLabel(195, "President");
    const std::string generalWord = getMiscLabel(196, "General, Continental Army");
    const std::string leaderWord = getMiscLabel(197, "Leader");
    const std::string scoreWord = getMiscLabel(198, "Score");
    std::string ratingWord = getMiscLabel(199, "Colonization Rating");
    std::replace(ratingWord.begin(), ratingWord.end(), '_', ' ');

    if (_entries.empty()) {
        return;
    }

    int y = 17;
    const int rowStep = 36;
    const size_t maxShow = std::min(_entries.size(), HallOfFame::kMaxEntries);
    for (size_t i = 0; i < maxShow; ++i) {
        const auto& e = _entries[i];
        const bool isOverflowRow = (_hasOverflowEntry && i == HallOfFame::kMaxEntries - 1);
        const bool isHighlighted = (static_cast<int>(i) == _highlightIndex) || isOverflowRow;
        const SDL_Color rowColor = isHighlighted ? brightYellow : textGreen;
        const int displayRank = isOverflowRow ? 6 : static_cast<int>(i + 1);

        std::string nationality;
        std::string independentName;
        if (getGameData() && e.nation >= 0 &&
            static_cast<size_t>(e.nation) < getGameData()->getCountries().size()) {
            const auto& country = getGameData()->getCountries()[static_cast<size_t>(e.nation)];
            nationality = country.nationality;
            independentName = country.independentName;
        }

        std::string diffName;
        if (getGameData() && e.difficulty >= 0 && e.difficulty <= 4) {
            if (const auto* d = getGameData()->getDifficultyLevel(e.difficulty)) {
                diffName = d->name;
            }
        }

        const std::string entryName(e.name, strnlen(e.name, sizeof(e.name)));
        std::string line1 = std::to_string(displayRank) + ". ";
        if (!diffName.empty()) {
            line1 += diffName + " ";
        }
        line1 += entryName;
        if (!nationality.empty()) {
            line1 += " " + ofTheWord + " " + nationality;
        }

        std::string roleRealm;
        if (e.wonIndependence != 0) {
            roleRealm = presidentWord + ", " + (!independentName.empty() ? independentName : nationality);
        } else if (e.inRevolution != 0) {
            roleRealm = generalWord + ", " + (!independentName.empty() ? independentName : nationality);
        } else {
            roleRealm = leaderWord + ", " + nationality + " " + coloniesWord;
        }

        const int endYr = (e.year > 0) ? e.year : 1492;
        std::string line2 = roleRealm + " " + toWord + " " + adWord + " " +
                            std::to_string(endYr) + ".  " + scoreWord + ": " +
                            std::to_string(e.score);

        const int ratingPct = (e.ratingPercent >= 0) ? e.ratingPercent : 0;
        std::string line3 = "--- " + ratingWord + ": " + std::to_string(ratingPct) + "% ---";

        drawTextVirtual(line1, 10, y, rowColor, FontType::Normal, TextAlign::Left);
        drawTextVirtual(line2, 22, y + 10, rowColor, FontType::Normal, TextAlign::Left);
        drawTextVirtual(line3, 160, y + 20, rowColor, FontType::Normal, TextAlign::Center);

        y += rowStep;
    }
}

} // namespace Viceroy
