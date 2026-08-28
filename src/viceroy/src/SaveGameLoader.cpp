#include "SaveGameLoader.h"

#include "Dialog.h"
#include "GameState.h"
#include "colonize/SaveGame.h"
#include "screens/GameScreen.h"

#include <cstdio>
#include <cstring>
#include <fstream>
#include <iostream>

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

std::string extractFilename(const std::string& path) {
    const size_t lastSlash = path.find_last_of("/\\");
    if (lastSlash != std::string::npos) {
        return path.substr(lastSlash + 1);
    }
    return path;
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


std::unique_ptr<Dialog> createLoadGameDialog(
    DialogManager& dialogManager,
    const std::vector<SaveSlotInfo>& saveSlots
) {
    auto dialog = dialogManager.createDialog("LOADGAME");
    if (!dialog) {
        DialogSpec spec;
        spec.name = "LOADGAME";
        spec.x = 16;
        spec.y = 10;
        spec.width = 286;
        spec.smallFont = true;
        dialog = dialogManager.createDialog(spec);
        if (!dialog) {
            return nullptr;
        }
    }
    dialog->useSmallFont(true);

    std::vector<DialogOption> options;
    if (saveSlots.empty()) {
        DialogOption option;
        option.text = "No valid save games found";
        option.enabled = false;
        options.push_back(std::move(option));
    } else {
        options.reserve(saveSlots.size());
        for (const auto& slot : saveSlots) {
            DialogOption option;
            option.text = slot.optionText;
            options.push_back(std::move(option));
        }
    }

    dialog->setOptions(std::move(options));
    return dialog;
}

LoadSaveGameResult loadSaveGameFromFile(const std::string& filePath) {
    LoadSaveGameResult result;
    result.filename = extractFilename(filePath);

    std::ifstream file(filePath, std::ios::binary);
    if (!file.is_open()) {
        result.status = LoadSaveGameStatus::Error;
        return result;
    }

    Colonize::SaveGameHeader header{};
    file.read(reinterpret_cast<char*>(&header), sizeof(Colonize::SaveGameHeader));
    if (!file || std::strncmp(header.signature, "COLONIZE", 8) != 0) {
        result.status = LoadSaveGameStatus::InvalidFormat;
        return result;
    }

    if (header.unitCount > Colonize::MAX_UNITS ||
        header.colonyCount > Colonize::MAX_COLONIES ||
        header.tribeCount > Colonize::MAX_TRIBES) {
        result.status = LoadSaveGameStatus::InvalidFormat;
        return result;
    }
    file.close();

    Colonize::SaveGame save;
    if (!save.load(filePath) || !save.isValid()) {
        result.status = LoadSaveGameStatus::InvalidFormat;
        return result;
    }

    auto gameState = GameState::loadFromSaveGame(save);
    if (!gameState) {
        result.status = LoadSaveGameStatus::Error;
        return result;
    }

    result.status = LoadSaveGameStatus::Success;
    result.gameState = std::move(gameState);
    return result;
}

std::unique_ptr<Dialog> createLoadConfirmationDialog(
    DialogManager& dialogManager,
    LoadSaveGameStatus status,
    const std::string& filename
) {
    std::string dialogName;
    std::string fallbackText;

    switch (status) {
        case LoadSaveGameStatus::Success:
            dialogName = "LOADGOOD";
            fallbackText = "Loaded %STRING0 successfully.";
            break;
        case LoadSaveGameStatus::InvalidFormat:
            dialogName = "LOADNOT";
            fallbackText = "%STRING0 is not a valid save file.";
            break;
        case LoadSaveGameStatus::Error:
        default:
            dialogName = "LOADERROR";
            fallbackText = "Error loading game %STRING0.";
            break;
    }

    auto dialog = dialogManager.createDialog(dialogName);
    if (!dialog) {
        DialogSpec spec;
        spec.name = dialogName;
        spec.width = 190;
        spec.lines = {fallbackText};
        dialog = dialogManager.createDialog(spec);
        if (!dialog) {
            return nullptr;
        }
    }

    dialog->setPlaceholder("%STRING0", filename);
    dialog->setPlaceholder("@STRING0", filename);
    dialog->setPlaceholder("%string0", filename);
    dialog->setPlaceholder("@string0", filename);

    return dialog;
}

std::unique_ptr<Screen> createGameScreenFromSaveFile(const std::string& path) {
    auto result = loadSaveGameFromFile(path);
    if (result.status != LoadSaveGameStatus::Success || !result.gameState) {
        return nullptr;
    }

    return std::make_unique<GameScreen>(std::move(result.gameState));
}

} // namespace Viceroy