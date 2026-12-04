#include "SaveGameLoader.h"

#include "Dialog.h"
#include "GameState.h"
#include "colonize/SaveGame.h"
#include "screens/GameScreen.h"

#include <cstring>
#include <fstream>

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
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return false;
    }

    const std::streamoff fileSize = file.tellg();
    if (fileSize < static_cast<std::streamoff>(sizeof(Colonize::SaveGameHeader) +
                                               sizeof(Colonize::PlayerData) * Colonize::NUM_NATIONS)) {
        return false;
    }
    file.seekg(0, std::ios::beg);

    Colonize::SaveGameHeader header{};
    file.read(reinterpret_cast<char*>(&header), sizeof(Colonize::SaveGameHeader));
    if (!file || std::strncmp(header.signature, "COLONIZE", 8) != 0) {
        return false;
    }
    if (header.unitCount > Colonize::MAX_UNITS ||
        header.colonyCount > Colonize::MAX_COLONIES ||
        header.tribeCount > Colonize::MAX_TRIBES ||
        header.tradeRouteCount > Colonize::MAX_TRADE_ROUTES ||
        header.mapSizeX < Colonize::MIN_MAP_WIDTH ||
        header.mapSizeY < Colonize::MIN_MAP_HEIGHT ||
        header.mapSizeX > Colonize::MAX_MAP_WIDTH ||
        header.mapSizeY > Colonize::MAX_MAP_HEIGHT) {
        return false;
    }

    const uint64_t mapLayerBytes =
        static_cast<uint64_t>(header.mapSizeX) * static_cast<uint64_t>(header.mapSizeY);
    const uint64_t expectedMinSize =
        sizeof(Colonize::SaveGameHeader) +
        sizeof(Colonize::PlayerData) * Colonize::NUM_NATIONS +
        sizeof(Colonize::OtherData) +
        static_cast<uint64_t>(header.colonyCount) * sizeof(Colonize::ColonyData) +
        static_cast<uint64_t>(header.unitCount) * sizeof(Colonize::UnitData) +
        sizeof(Colonize::NationData) * Colonize::NUM_NATIONS +
        static_cast<uint64_t>(header.tribeCount) * sizeof(Colonize::TribeData) +
        sizeof(Colonize::IndianRelationsData) * Colonize::NUM_INDIAN_NATIONS +
        sizeof(Colonize::StuffData) +
        mapLayerBytes * 4 +
        sizeof(Colonize::TailData) +
        static_cast<uint64_t>(header.tradeRouteCount) * sizeof(Colonize::TradeRouteData);
    if (static_cast<uint64_t>(fileSize) < expectedMinSize) {
        return false;
    }

    std::array<Colonize::PlayerData, Colonize::NUM_NATIONS> players{};
    file.read(reinterpret_cast<char*>(players.data()),
              sizeof(Colonize::PlayerData) * Colonize::NUM_NATIONS);
    if (!file) {
        return false;
    }

    summary = SaveSlotSummary{};
    summary.filePath = path;
    summary.year = header.year;
    summary.autumn = (header.autumn != 0);
    summary.difficultyIndex = static_cast<int>(header.difficulty);
    summary.humanPlayer = -1;
    for (int i = 0; i < Colonize::NUM_NATIONS; ++i) {
        if (players[i].control == static_cast<uint8_t>(Colonize::PlayerControl::Human)) {
            summary.humanPlayer = i;
            summary.leaderName = trimCString(players[i].name);
            break;
        }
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

std::unique_ptr<Dialog> createSaveGameDialog(
    DialogManager& dialogManager,
    const std::vector<SaveSlotInfo>& saveSlots
) {
    auto dialog = dialogManager.createDialog("SAVEGAME");
    if (!dialog) {
        DialogSpec spec;
        spec.name = "SAVEGAME";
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
    options.reserve(saveSlots.size());
    for (const auto& slot : saveSlots) {
        DialogOption option;
        option.text = slot.optionText;
        options.push_back(std::move(option));
    }

    dialog->setOptions(std::move(options));
    return dialog;
}

LoadSaveGameResult loadSaveGameFromFile(const std::string& filePath) {
    LoadSaveGameResult result;
    result.filename = extractFilename(filePath);

    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        result.status = LoadSaveGameStatus::Error;
        return result;
    }

    const std::streamoff fileSize = file.tellg();
    file.seekg(0, std::ios::beg);

    Colonize::SaveGame save;
    if (!save.loadFromStream(file, fileSize) || !save.isValid()) {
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

SaveGameResult saveGameToFile(
    GameState& gameState,
    const std::string& filePath,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
) {
    SaveGameResult result;
    result.filename = extractFilename(filePath);

    SaveSlotSummary summary;
    summary.filePath = filePath;
    summary.year = gameState.getYear();
    summary.autumn = gameState.isAutumn();
    summary.difficultyIndex = static_cast<int>(gameState.getDifficulty());
    summary.humanPlayer = gameState.getHumanPlayerIndex();
    if (summary.humanPlayer >= 0) {
        const auto& player = gameState.getPlayer(summary.humanPlayer);
        summary.leaderName = trimCString(player.name);
    }
    result.description = formatSaveSlotDescription(summary, gameData, labelManager);

    if (gameState.isTailConnectivityDirty()) {
        gameState.recomputeTailConnectivity();
    }
    if (gameState.isDosStatsDirty()) {
        gameState.refreshDosSummaryTables(gameData);
    } else if (gameState.hasInvalidDosMapFlags()) {
        gameState.syncDosMapFlags();
        gameState.refreshDosSummaryTables(gameData);
    }

    Colonize::SaveGame save = gameState.toSaveGame();
    const bool ok = save.save(filePath);
    result.status = ok ? SaveGameStatus::Success : SaveGameStatus::Error;
    return result;
}

std::unique_ptr<Dialog> createLoadConfirmationDialog(
    DialogManager& dialogManager,
    LoadSaveGameStatus status,
    const std::string& filename
) {
    std::string dialogName;

    switch (status) {
        case LoadSaveGameStatus::Success:
            dialogName = "LOADGOOD";
            break;
        case LoadSaveGameStatus::InvalidFormat:
            dialogName = "LOADNOT";
            break;
        case LoadSaveGameStatus::Error:
        default:
            dialogName = "LOADERROR";
            break;
    }

    auto dialog = dialogManager.createDialog(dialogName);
    if (!dialog) {
        return nullptr;
    }

    dialog->setPlaceholder("%STRING0", filename);
    dialog->setPlaceholder("@STRING0", filename);
    dialog->setPlaceholder("%string0", filename);
    dialog->setPlaceholder("@string0", filename);

    return dialog;
}

std::unique_ptr<Dialog> createSaveConfirmationDialog(
    DialogManager& dialogManager,
    SaveGameStatus status,
    const std::string& filename,
    const std::string& description
) {
    const std::string dialogName =
        (status == SaveGameStatus::Success) ? "SAVEGOOD" : "SAVEERROR";

    auto dialog = dialogManager.createDialog(dialogName);
    if (!dialog) {
        return nullptr;
    }

    dialog->setPlaceholder("%STRING0", filename);
    dialog->setPlaceholder("@STRING0", filename);
    dialog->setPlaceholder("%string0", filename);
    dialog->setPlaceholder("@string0", filename);
    dialog->setPlaceholder("%STRING1", description);
    dialog->setPlaceholder("@STRING1", description);
    dialog->setPlaceholder("%string1", description);
    dialog->setPlaceholder("@string1", description);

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