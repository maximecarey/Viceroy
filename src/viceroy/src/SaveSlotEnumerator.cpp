#include "SaveGameLoader.h"

#include "LabelManager.h"
#include "colonize/GameData.h"

#include <cstdio>
#include <string>
#include <vector>

namespace Viceroy {

std::vector<SaveSlotInfo> enumerateSaveSlots(
    const std::string& assetsPath,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
) {
    std::vector<SaveSlotInfo> saveSlots;

    for (int slot = 0; slot < 10; ++slot) {
        char filenameBuffer[32];
        std::snprintf(filenameBuffer, sizeof(filenameBuffer), "COLONY%02d.SAV", slot);
        std::string filename(filenameBuffer);

        std::string fullPath = assetsPath;
        if (!fullPath.empty() && fullPath.back() != '/' && fullPath.back() != '\\') {
            fullPath += '/';
        }
        fullPath += filename;

        SaveSlotSummary summary;
        if (!readSaveSlotSummary(fullPath, summary)) {
            continue;
        }

        SaveSlotInfo info;
        info.slotNumber = slot;
        info.filename = filename;
        info.displayName = std::string("COLONY") + (slot < 10 ? "0" : "") + std::to_string(slot);
        info.filePath = summary.filePath;
        info.year = summary.year;
        info.autumn = summary.autumn;
        info.leaderName = summary.leaderName;

        if (gameData) {
            if (const auto* difficulty = gameData->getDifficultyLevel(summary.difficultyIndex)) {
                info.difficultyName = difficulty->name;
            }
            if (const auto* country = gameData->getCountryByIndex(summary.humanPlayer)) {
                info.nationName = country->nationality;
            }
        }

        if (info.leaderName.empty()) {
            info.leaderName = "Unknown Leader";
        }
        if (info.nationName.empty()) {
            info.nationName = "Unknown Nation";
        }
        if (info.difficultyName.empty()) {
            info.difficultyName = "Unknown Difficulty";
        }

        const std::string ofThe = labelManager ? labelManager->getMiscLabel(19) : "of the";
        const std::string season = gameData ? gameData->getSeasonName(static_cast<int>(info.autumn))
                                            : (info.autumn ? "Autumn" : "Spring");

        info.optionText = info.difficultyName + " " +
                          info.leaderName + "  " + ofThe + " " + info.nationName + ", " +
                          season + " " + std::to_string(info.year);

        saveSlots.push_back(std::move(info));
    }

    return saveSlots;
}

} // namespace Viceroy

