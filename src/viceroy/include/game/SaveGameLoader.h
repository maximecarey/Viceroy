#pragma once

#include <memory>
#include <optional>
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

enum class SaveFileFormat {
    ClassicSav,
    ViceroyVsv
};

enum class SaveSlotKind {
    Slot,
    CreateNewVsv
};

struct SaveSlotSummary {
    std::string filePath;
    std::string leaderName;
    int humanPlayer = -1;
    int difficultyIndex = -1;
    int year = 0;
    bool autumn = false;
    SaveFileFormat format = SaveFileFormat::ClassicSav;

    bool isVsv() const { return format == SaveFileFormat::ViceroyVsv; }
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
    bool isAutosave = false;
    SaveSlotKind kind = SaveSlotKind::Slot;
    SaveFileFormat format = SaveFileFormat::ClassicSav;
    std::string optionText;

    bool isVsv() const { return format == SaveFileFormat::ViceroyVsv; }
    bool isCreateNewVsv() const { return kind == SaveSlotKind::CreateNewVsv; }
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
    const LabelManager* labelManager,
    const std::string& vsvSavesPath = ""
);

std::vector<SaveSlotInfo> enumerateAllSaveSlots(
    const std::string& assetsPath,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager,
    bool includeNewVsvAction = false,
    const std::string& vsvSavesPath = ""
);

std::string sanitizeVsvSaveStem(const std::string& rawName);
std::string buildDefaultVsvSaveStem(const GameState& gameState);
std::string buildVsvAutosaveFilename(const GameState& gameState, int maxRotatingSlots);
std::optional<std::string> findExistingVsvSavePath(
    const std::string& vsvSavesDir,
    const std::string& sanitizedStem
);
bool deleteVsvSaveFile(const std::string& filePath);

std::unique_ptr<Dialog> createLoadGameDialog(
    DialogManager& dialogManager,
    const std::vector<SaveSlotInfo>& saveSlots
);

std::unique_ptr<Dialog> createSaveGameDialog(
    DialogManager& dialogManager,
    const std::vector<SaveSlotInfo>& saveSlots,
    bool requiresNativeSaveFormat = false
);

std::unique_ptr<Dialog> createNewVsvSaveDialog(
    DialogManager& dialogManager,
    const std::string& defaultName
);

std::unique_ptr<Dialog> createDeleteSaveDialog(
    DialogManager& dialogManager,
    const SaveSlotInfo& slot
);

std::unique_ptr<Dialog> createOverwriteSaveDialog(
    DialogManager& dialogManager,
    const std::string& filename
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