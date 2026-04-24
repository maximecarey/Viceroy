#include "SaveGameLoader.h"

#include "screens/GameScreen.h"
#include "GameState.h"
#include "colonize/SaveGame.h"

namespace {

template <size_t N>
std::string trimCString(const char (&value)[N]) {
    size_t length = 0;
    while (length < N && value[length] != '\0') {
        ++length;
    }

    while (length > 0 && value[length - 1] == ' ') {
        --length;
    }

    return std::string(value, length);
}

} // namespace

namespace Viceroy {

bool readSaveSlotSummary(const std::string& path, SaveSlotSummary& summary) {
    Colonize::SaveGame save;
    if (!save.load(path) || !save.isValid()) {
        return false;
    }

    summary = SaveSlotSummary{};
    summary.filePath = path;
    summary.year = save.getYear();
    summary.autumn = save.isAutumn();
    summary.difficultyIndex = static_cast<int>(save.getDifficulty());
    summary.humanPlayer = save.findHumanPlayer();

    if (summary.humanPlayer >= 0) {
        const auto& player = save.getPlayer(summary.humanPlayer);
        summary.leaderName = trimCString(player.name);
    }

    return true;
}

std::unique_ptr<Screen> createGameScreenFromSaveFile(const std::string& path) {
    Colonize::SaveGame save;
    if (!save.load(path) || !save.isValid()) {
        return nullptr;
    }

    auto gameState = GameState::loadFromSaveGame(save);
    if (!gameState) {
        return nullptr;
    }

    return std::make_unique<GameScreen>(std::move(gameState));
}

} // namespace Viceroy