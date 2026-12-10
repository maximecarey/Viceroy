#include "SaveGameLoader.h"

#include "Dialog.h"
#include "GameState.h"
#include "colonize/SaveGame.h"
#include "screens/GameScreen.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <filesystem>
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

void resolveVsvSaveLabels(
    const Viceroy::DialogManager& dialogManager,
    std::string& outNewSaveLabel,
    std::string& outVsvTag,
    std::string& outAutoTag
) {
    outNewSaveLabel = "New Viceroy Save...";
    outVsvTag = "[VSV]";
    outAutoTag = "[AUTO]";
    if (const auto* entry = dialogManager.getEntry("VICEROY_SAVE_LABELS")) {
        if (entry->lines.size() > 0 && !entry->lines[0].getPlainText().empty()) {
            outNewSaveLabel = entry->lines[0].getPlainText();
        }
        if (entry->lines.size() > 1 && !entry->lines[1].getPlainText().empty()) {
            outVsvTag = entry->lines[1].getPlainText();
        }
        if (entry->lines.size() > 2 && !entry->lines[2].getPlainText().empty()) {
            outAutoTag = entry->lines[2].getPlainText();
        }
    }
}

} // namespace

namespace Viceroy {

std::string sanitizeVsvSaveStem(const std::string& rawName) {
    std::string working = rawName;
    if (Colonize::SaveGame::isVsvPath(working)) {
        working.resize(working.size() - 4);
    }

    std::string out;
    out.reserve(working.size());
    bool lastWasSep = true;
    for (unsigned char ch : working) {
        if (std::isalnum(ch) || ch == '-' || ch == '_') {
            if (ch == '_' && lastWasSep && out.empty()) {
                continue;
            }
            out.push_back(static_cast<char>(ch));
            lastWasSep = (ch == '_');
        } else if (std::isspace(ch) || ch == '/' || ch == '\\' || ch == '.') {
            if (!lastWasSep && !out.empty()) {
                out.push_back('_');
                lastWasSep = true;
            }
        }
        if (out.size() >= 48) {
            break;
        }
    }
    while (!out.empty() && out.back() == '_') {
        out.pop_back();
    }
    return out;
}

std::string buildDefaultVsvSaveStem(const GameState& gameState) {
    std::string leader;
    const int humanIdx = gameState.getHumanPlayerIndex();
    if (humanIdx >= 0) {
        leader = sanitizeVsvSaveStem(trimCString(gameState.getPlayer(humanIdx).name));
    }
    if (leader.empty()) {
        leader = "Viceroy";
    }
    std::string stem = leader + "_" + std::to_string(gameState.getYear());
    if (gameState.isAutumn()) {
        stem += "_Autumn";
    }
    stem = sanitizeVsvSaveStem(stem);
    return stem.empty() ? std::string("Viceroy_Save") : stem;
}

std::string buildVsvAutosaveFilename(const GameState& gameState, int maxRotatingSlots) {
    const bool isDecadeSpring = (gameState.getYear() % 10 == 0) &&
                                !gameState.isAutumn() &&
                                (gameState.getTurn() > 2);
    if (isDecadeSpring) {
        return "AUTOSAVE_DECADE.VSV";
    }
    const int slots = std::clamp(maxRotatingSlots, 1, 20);
    const int slotIndex = static_cast<int>(gameState.getTurn() % static_cast<uint16_t>(slots)) + 1;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "AUTOSAVE_%02d.VSV", slotIndex);
    return std::string(buf);
}

std::optional<std::string> findExistingVsvSavePath(
    const std::string& vsvSavesDir,
    const std::string& sanitizedStem
) {
    if (vsvSavesDir.empty() || sanitizedStem.empty()) {
        return std::nullopt;
    }
    std::error_code ec;
    const std::filesystem::path dirPath(vsvSavesDir);
    if (!std::filesystem::exists(dirPath, ec) || !std::filesystem::is_directory(dirPath, ec)) {
        return std::nullopt;
    }

    auto toLower = [](std::string s) {
        for (char& ch : s) {
            ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        }
        return s;
    };
    const std::string targetLower = toLower(sanitizedStem + ".vsv");

    for (const auto& entry : std::filesystem::directory_iterator(dirPath, ec)) {
        if (ec) {
            break;
        }
        if (!entry.is_regular_file(ec)) {
            continue;
        }
        if (toLower(entry.path().filename().string()) == targetLower) {
            return entry.path().string();
        }
    }
    return std::nullopt;
}

bool deleteVsvSaveFile(const std::string& filePath) {
    if (filePath.empty() || !Colonize::SaveGame::isVsvPath(filePath)) {
        return false;
    }
    std::error_code ec;
    const std::filesystem::path target(filePath);
    if (!std::filesystem::is_regular_file(target, ec) || ec) {
        return false;
    }
    return std::filesystem::remove(target, ec) && !ec;
}

bool readSaveSlotSummary(const std::string& path, SaveSlotSummary& summary) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file.is_open()) {
        return false;
    }

    const std::streamoff fileSize = file.tellg();
    if (fileSize < 8) {
        return false;
    }
    file.seekg(0, std::ios::beg);

    char magic[8]{};
    file.read(magic, sizeof(magic));
    if (!file) {
        return false;
    }

    Colonize::SaveGameHeader header{};
    std::array<Colonize::PlayerData, Colonize::NUM_NATIONS> players{};
    SaveFileFormat detectedFormat = SaveFileFormat::ClassicSav;

    if (std::memcmp(magic, Colonize::kVsvMagic, 8) == 0) {
        file.seekg(0, std::ios::beg);
        if (!Colonize::SaveGame::parseVsvSummaryFromStream(file, fileSize, header, players)) {
            return false;
        }
        detectedFormat = SaveFileFormat::ViceroyVsv;
    } else if (std::strncmp(magic, "COLONIZE", 8) == 0) {
        if (fileSize < static_cast<std::streamoff>(sizeof(Colonize::SaveGameHeader) +
                                                   sizeof(Colonize::PlayerData) * Colonize::NUM_NATIONS)) {
            return false;
        }
        file.seekg(0, std::ios::beg);
        file.read(reinterpret_cast<char*>(&header), sizeof(Colonize::SaveGameHeader));
        if (!file || std::strncmp(header.signature, "COLONIZE", 8) != 0) {
            return false;
        }
        const bool exceedsClassicCounts =
            header.unitCount > Colonize::MAX_UNITS ||
            header.colonyCount > Colonize::MAX_COLONIES;
        if (header.unitCount > Colonize::MAX_EXTENDED_SAV_UNITS ||
            header.colonyCount > Colonize::MAX_EXTENDED_SAV_COLONIES ||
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
            static_cast<uint64_t>(header.colonyCount) * Colonize::kDosColonyDataSize +
            static_cast<uint64_t>(header.unitCount) * Colonize::kDosUnitDataSize +
            Colonize::kDosNationDataSize * Colonize::NUM_NATIONS +
            static_cast<uint64_t>(header.tribeCount) * Colonize::kDosTribeDataSize +
            Colonize::kDosIndianRelationsDataSize * Colonize::NUM_INDIAN_NATIONS +
            sizeof(Colonize::StuffData) +
            mapLayerBytes * 4 +
            sizeof(Colonize::TailData) +
            static_cast<uint64_t>(header.tradeRouteCount) * sizeof(Colonize::TradeRouteData);
        if (static_cast<uint64_t>(fileSize) < expectedMinSize) {
            return false;
        }

        file.read(reinterpret_cast<char*>(players.data()),
                  sizeof(Colonize::PlayerData) * Colonize::NUM_NATIONS);
        if (!file) {
            return false;
        }

        const uint64_t trailerOffset =
            expectedMinSize -
            static_cast<uint64_t>(header.tradeRouteCount) * sizeof(Colonize::TradeRouteData) +
            static_cast<uint64_t>(Colonize::MAX_TRADE_ROUTES) * sizeof(Colonize::TradeRouteData);
        if (exceedsClassicCounts) {
            if (static_cast<uint64_t>(fileSize) < trailerOffset + 20) {
                return false;
            }
            const uint64_t trailingSize = static_cast<uint64_t>(fileSize) - trailerOffset;
            std::vector<uint8_t> trailing(static_cast<size_t>(trailingSize));
            file.seekg(static_cast<std::streamoff>(trailerOffset), std::ios::beg);
            file.read(reinterpret_cast<char*>(trailing.data()),
                      static_cast<std::streamsize>(trailingSize));
            Colonize::SaveExtensions ext;
            if (!file ||
                !Colonize::SaveGame::parseExtensionsTrailer(trailing, ext) ||
                !ext.hasExtensionBlock ||
                ext.enforceClassicLimits) {
                return false;
            }
        } else if (static_cast<uint64_t>(fileSize) >= trailerOffset + 8) {
            const uint64_t trailingSize = static_cast<uint64_t>(fileSize) - trailerOffset;
            std::vector<uint8_t> trailing(static_cast<size_t>(trailingSize));
            file.seekg(static_cast<std::streamoff>(trailerOffset), std::ios::beg);
            file.read(reinterpret_cast<char*>(trailing.data()),
                      static_cast<std::streamsize>(trailingSize));
            if (!file) {
                return false;
            }
            if (std::memcmp(trailing.data(), Colonize::kSaveExtensionMagic, 8) == 0) {
                Colonize::SaveExtensions ext;
                if (!Colonize::SaveGame::parseExtensionsTrailer(trailing, ext)) {
                    return false;
                }
            }
        }
    } else {
        return false;
    }

    summary = SaveSlotSummary{};
    summary.filePath = path;
    summary.year = header.year;
    summary.autumn = (header.autumn != 0);
    summary.difficultyIndex = static_cast<int>(header.difficulty);
    summary.format = detectedFormat;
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

    std::string newSaveLabel;
    std::string vsvTag;
    std::string autoTag;
    resolveVsvSaveLabels(dialogManager, newSaveLabel, vsvTag, autoTag);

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
            if (slot.isVsv()) {
                option.rightText = slot.isAutosave ? autoTag : vsvTag;
            }
            options.push_back(std::move(option));
        }
        if (saveSlots.size() > 10) {
            dialog->setCompactOptionSpacing(true);
        }
    }

    dialog->setOptions(std::move(options));
    return dialog;
}

std::unique_ptr<Dialog> createNewVsvSaveDialog(
    DialogManager& dialogManager,
    const std::string& defaultName
) {
    auto dialog = dialogManager.createDialog("VICEROY_NEWSAVE");
    if (!dialog) {
        DialogSpec spec;
        spec.name = "VICEROY_NEWSAVE";
        spec.width = 240;
        spec.lines = {"Save Viceroy Game", "Enter a name for this save file:"};
        {
            DialogSpec::Option opt;
            opt.id = "save_name";
            opt.text = "Name:";
            opt.controlType = Colonize::OptionControlType::Input;
            spec.options.push_back(std::move(opt));
        }
        {
            DialogSpec::Option opt;
            opt.id = "confirm_save";
            opt.text = "~Save";
            opt.hotkey = 's';
            spec.options.push_back(std::move(opt));
        }
        {
            DialogSpec::Option opt;
            opt.id = "cancel_save";
            opt.text = "~Cancel";
            opt.hotkey = 'c';
            spec.options.push_back(std::move(opt));
        }
        dialog = dialogManager.createDialog(spec);
        if (!dialog) {
            return nullptr;
        }
    }
    dialog->setOptionInputTextById("save_name", defaultName);
    return dialog;
}

std::unique_ptr<Dialog> createDeleteSaveDialog(
    DialogManager& dialogManager,
    const SaveSlotInfo& slot
) {
    auto dialog = dialogManager.createDialog("VICEROY_DELETESAVE");
    if (!dialog) {
        DialogSpec spec;
        spec.name = "VICEROY_DELETESAVE";
        spec.width = 230;
        spec.lines = {"Delete Save Game?", "Permanently delete %STRING0 (%STRING1)?"};
        {
            DialogSpec::Option opt;
            opt.id = "cancel_delete";
            opt.text = "~Cancel";
            opt.hotkey = 'c';
            spec.options.push_back(std::move(opt));
        }
        {
            DialogSpec::Option opt;
            opt.id = "confirm_delete";
            opt.text = "~Delete";
            opt.hotkey = 'd';
            spec.options.push_back(std::move(opt));
        }
        dialog = dialogManager.createDialog(spec);
        if (!dialog) {
            return nullptr;
        }
    }
    dialog->setPlaceholder("%STRING0", slot.filename);
    dialog->setPlaceholder("@STRING0", slot.filename);
    dialog->setPlaceholder("%string0", slot.filename);
    dialog->setPlaceholder("@string0", slot.filename);
    dialog->setPlaceholder("%STRING1", slot.optionText);
    dialog->setPlaceholder("@STRING1", slot.optionText);
    dialog->setPlaceholder("%string1", slot.optionText);
    dialog->setPlaceholder("@string1", slot.optionText);
    return dialog;
}

std::unique_ptr<Dialog> createOverwriteSaveDialog(
    DialogManager& dialogManager,
    const std::string& filename
) {
    auto dialog = dialogManager.createDialog("VICEROY_OVERWRITESAVE");
    if (!dialog) {
        DialogSpec spec;
        spec.name = "VICEROY_OVERWRITESAVE";
        spec.width = 230;
        spec.lines = {
            "Overwrite Save Game?",
            "A save file named %STRING0 already exists. Overwrite it?"
        };
        {
            DialogSpec::Option opt;
            opt.id = "cancel_overwrite";
            opt.text = "~Cancel";
            opt.hotkey = 'c';
            spec.options.push_back(std::move(opt));
        }
        {
            DialogSpec::Option opt;
            opt.id = "confirm_overwrite";
            opt.text = "~Overwrite";
            opt.hotkey = 'o';
            spec.options.push_back(std::move(opt));
        }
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

std::unique_ptr<Dialog> createSaveGameDialog(
    DialogManager& dialogManager,
    const std::vector<SaveSlotInfo>& saveSlots,
    bool requiresNativeSaveFormat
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

    std::string newSaveLabel;
    std::string vsvTag;
    std::string autoTag;
    resolveVsvSaveLabels(dialogManager, newSaveLabel, vsvTag, autoTag);

    std::vector<DialogOption> options;
    options.reserve(saveSlots.size());
    for (const auto& slot : saveSlots) {
        DialogOption option;
        if (slot.isCreateNewVsv()) {
            option.id = "new_vsv_save";
            option.text = slot.optionText.empty() ? newSaveLabel : slot.optionText;
            option.rightText = vsvTag;
            option.enabled = true;
        } else {
            option.text = slot.optionText;
            if (slot.isVsv()) {
                option.rightText = slot.isAutosave ? autoTag : vsvTag;
                option.enabled = true;
            } else {
                option.enabled = !requiresNativeSaveFormat;
            }
        }
        options.push_back(std::move(option));
    }
    if (saveSlots.size() > 10) {
        dialog->setCompactOptionSpacing(true);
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

    if (gameState.requiresNativeSaveFormat() && !Colonize::SaveGame::isVsvPath(filePath)) {
        result.status = SaveGameStatus::Error;
        return result;
    }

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