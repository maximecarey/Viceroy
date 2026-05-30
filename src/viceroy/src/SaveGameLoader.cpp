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

    auto gameState = GameState::loadFromSaveGame(save);
    if (!gameState) {
        return false;
    }

    summary = SaveSlotSummary{};
    summary.filePath = path;
    summary.year = gameState->getYear();
    summary.autumn = gameState->isAutumn();
    summary.difficultyIndex = static_cast<int>(gameState->getDifficulty());
    summary.humanPlayer = gameState->getHumanPlayerIndex();

    if (summary.humanPlayer >= 0) {
        const auto& player = gameState->getPlayer(summary.humanPlayer);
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