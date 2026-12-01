#pragma once

#include <memory>
#include <string>
#include <vector>

namespace Colonize {
class GameData;
}

namespace Viceroy {

class Dialog;
class DialogManager;
class GameState;
class LabelManager;
class Screen;

struct SaveSlotSummary {
    std::string filePath;
    std::string leaderName;
    int humanPlayer = -1;
    int difficultyIndex = -1;
    int year = 0;
    bool autumn = false;
};

struct SaveSlotInfo {
    int slotNumber = 0;
    std::string filename;
    std::string displayName;
    std::string filePath;
    std::string leaderName;
    std::string nationName;
    std::string difficultyName;
    int year = 0;
    bool autumn = false;
    bool occupied = false;
    std::string optionText;
};

enum class LoadSaveGameStatus {
    Success,
    InvalidFormat,
    Error
};

struct LoadSaveGameResult {
    LoadSaveGameStatus status = LoadSaveGameStatus::Error;
    std::unique_ptr<GameState> gameState;
    std::string filename;
};

enum class SaveGameStatus {
    Success,
    Error
};

struct SaveGameResult {
    SaveGameStatus status = SaveGameStatus::Error;
    std::string filename;
    std::string description;
};

bool readSaveSlotSummary(const std::string& path, SaveSlotSummary& summary);

std::string formatSaveSlotDescription(
    const SaveSlotSummary& summary,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
);

std::vector<SaveSlotInfo> enumerateSaveSlots(
    const std::string& assetsPath,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
);

std::vector<SaveSlotInfo> enumerateAllSaveSlots(
    const std::string& assetsPath,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
);

std::unique_ptr<Dialog> createLoadGameDialog(
    DialogManager& dialogManager,
    const std::vector<SaveSlotInfo>& saveSlots
);

std::unique_ptr<Dialog> createSaveGameDialog(
    DialogManager& dialogManager,
    const std::vector<SaveSlotInfo>& saveSlots
);

LoadSaveGameResult loadSaveGameFromFile(const std::string& filePath);

SaveGameResult saveGameToFile(
    GameState& gameState,
    const std::string& filePath,
    const Colonize::GameData* gameData = nullptr,
    const LabelManager* labelManager = nullptr
);

std::unique_ptr<Dialog> createLoadConfirmationDialog(
    DialogManager& dialogManager,
    LoadSaveGameStatus status,
    const std::string& filename
);

std::unique_ptr<Dialog> createSaveConfirmationDialog(
    DialogManager& dialogManager,
    SaveGameStatus status,
    const std::string& filename,
    const std::string& description
);

std::unique_ptr<Screen> createGameScreenFromSaveFile(const std::string& path);

} // namespace Viceroy