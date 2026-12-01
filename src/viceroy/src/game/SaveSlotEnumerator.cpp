#include "SaveGameLoader.h"

#include "LabelManager.h"
#include "colonize/GameData.h"

#include <cstdio>
#include <string>
#include <vector>

namespace Viceroy {

namespace {

std::string resolveNationName(const SaveSlotSummary& summary, const Colonize::GameData* gameData) {
    if (gameData) {
        if (const auto* country = gameData->getCountryByIndex(summary.humanPlayer)) {
            if (!country->nationality.empty()) {
                return country->nationality;
            }
        }
    }
    return "";
}

std::string resolveDifficultyName(const SaveSlotSummary& summary, const Colonize::GameData* gameData) {
    if (gameData) {
        if (const auto* difficulty = gameData->getDifficultyLevel(summary.difficultyIndex)) {
            if (!difficulty->name.empty()) {
                return difficulty->name;
            }
        }
    }
    return "";
}

std::string formatResolvedSaveSlotDescription(
    const SaveSlotSummary& summary,
    const std::string& leaderName,
    const std::string& nationName,
    const std::string& difficultyName,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
) {
    const std::string ofThe = labelManager ? labelManager->getMiscLabel(19) : "";
    const std::string season = gameData ? gameData->getSeasonName(static_cast<int>(summary.autumn)) : "";

    std::string left;
    if (!difficultyName.empty() && !leaderName.empty()) {
        left = difficultyName + " " + leaderName;
    } else if (!difficultyName.empty()) {
        left = difficultyName;
    } else {
        left = leaderName;
    }

    std::string right;
    if (!ofThe.empty() && !nationName.empty()) {
        right = ofThe + " " + nationName;
    } else if (!nationName.empty()) {
        right = nationName;
    }

    std::string subject = left;
    if (!right.empty()) {
        if (!subject.empty()) {
            subject += "  ";
        }
        subject += right;
    }

    const std::string dateStr =
        season.empty() ? std::to_string(summary.year)
                       : (season + " " + std::to_string(summary.year));

    return subject.empty() ? dateStr : (subject + ", " + dateStr);
}

} // namespace

std::string formatSaveSlotDescription(
    const SaveSlotSummary& summary,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
) {
    const std::string nationName = resolveNationName(summary, gameData);
    const std::string difficultyName = resolveDifficultyName(summary, gameData);
    return formatResolvedSaveSlotDescription(
        summary, summary.leaderName, nationName, difficultyName, gameData, labelManager);
}

std::vector<SaveSlotInfo> enumerateAllSaveSlots(
    const std::string& assetsPath,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
) {
    std::vector<SaveSlotInfo> saveSlots;
    saveSlots.reserve(10);

    const std::string noneLabel = labelManager ? labelManager->none() : "";

    for (int slot = 0; slot < 10; ++slot) {
        char filenameBuffer[32];
        std::snprintf(filenameBuffer, sizeof(filenameBuffer), "COLONY%02d.SAV", slot);
        std::string filename(filenameBuffer);

        std::string fullPath = assetsPath;
        if (!fullPath.empty() && fullPath.back() != '/' && fullPath.back() != '\\') {
            fullPath += '/';
        }
        fullPath += filename;

        SaveSlotInfo info;
        info.slotNumber = slot;
        info.filename = filename;
        info.displayName = std::string("COLONY") + (slot < 10 ? "0" : "") + std::to_string(slot);
        info.filePath = fullPath;

        SaveSlotSummary summary;
        if (readSaveSlotSummary(fullPath, summary)) {
            info.occupied = true;
            info.filePath = summary.filePath;
            info.year = summary.year;
            info.autumn = summary.autumn;
            info.leaderName = summary.leaderName;
            info.difficultyName = resolveDifficultyName(summary, gameData);
            info.nationName = resolveNationName(summary, gameData);
            info.optionText = formatResolvedSaveSlotDescription(
                summary, info.leaderName, info.nationName, info.difficultyName, gameData, labelManager);
        } else {
            info.occupied = false;
            info.optionText = noneLabel;
        }

        saveSlots.push_back(std::move(info));
    }

    return saveSlots;
}

std::vector<SaveSlotInfo> enumerateSaveSlots(
    const std::string& assetsPath,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
) {
    auto allSlots = enumerateAllSaveSlots(assetsPath, gameData, labelManager);
    std::vector<SaveSlotInfo> saveSlots;
    for (auto& slot : allSlots) {
        if (slot.occupied) {
            saveSlots.push_back(std::move(slot));
        }
    }
    return saveSlots;
}

} // namespace Viceroy

