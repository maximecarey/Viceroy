#include "SaveGameLoader.h"

#include "LabelManager.h"
#include "colonize/GameData.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <filesystem>
#include <string>
#include <vector>

namespace Viceroy {

namespace {

std::string toLowerAscii(std::string value) {
    for (char& ch : value) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return value;
}

std::string joinAssetPath(const std::string& assetsPath, const std::string& filename) {
    std::string fullPath = assetsPath;
    if (!fullPath.empty() && fullPath.back() != '/' && fullPath.back() != '\\') {
        fullPath += '/';
    }
    fullPath += filename;
    return fullPath;
}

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

SaveSlotInfo makeSlotFromSummary(
    int slotNumber,
    const std::string& filename,
    const std::string& displayName,
    SaveFileFormat format,
    const SaveSlotSummary& summary,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager
) {
    SaveSlotInfo info;
    info.slotNumber = slotNumber;
    info.filename = filename;
    info.displayName = displayName;
    info.filePath = summary.filePath;
    info.format = format;
    info.occupied = true;
    info.year = summary.year;
    info.autumn = summary.autumn;
    info.leaderName = summary.leaderName;
    info.difficultyName = resolveDifficultyName(summary, gameData);
    info.nationName = resolveNationName(summary, gameData);
    const std::string desc = formatResolvedSaveSlotDescription(
        summary, info.leaderName, info.nationName, info.difficultyName, gameData, labelManager);
    if (format == SaveFileFormat::ViceroyVsv) {
        const std::string stemLower = toLowerAscii(displayName);
        info.isAutosave = (stemLower.rfind("autosave", 0) == 0);
        info.optionText = displayName.empty() ? desc : (displayName + ": " + desc);
    } else {
        info.optionText = desc;
    }
    return info;
}

struct DiscoveredVsvEntry {
    SaveSlotInfo info;
    std::filesystem::file_time_type mtime{};
};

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
    const LabelManager* labelManager,
    bool includeNewVsvAction,
    const std::string& vsvSavesPath
) {
    std::vector<SaveSlotInfo> saveSlots;
    saveSlots.reserve(24);

    const std::string noneLabel = labelManager ? labelManager->none() : "";

    // 1. Classic MS-DOS .SAV slots in assetsPath (COLONY00.SAV .. COLONY09.SAV)
    for (int slot = 0; slot < 10; ++slot) {
        char filenameBuffer[32];
        std::snprintf(filenameBuffer, sizeof(filenameBuffer), "COLONY%02d.SAV", slot);
        std::string filename(filenameBuffer);
        std::string fullPath = joinAssetPath(assetsPath, filename);

        SaveSlotSummary summary;
        if (readSaveSlotSummary(fullPath, summary) && !summary.isVsv()) {
            saveSlots.push_back(makeSlotFromSummary(
                slot,
                filename,
                std::string("COLONY") + (slot < 10 ? "0" : "") + std::to_string(slot),
                SaveFileFormat::ClassicSav,
                summary,
                gameData,
                labelManager));
        } else {
            SaveSlotInfo info;
            info.slotNumber = slot;
            info.filename = filename;
            info.displayName = std::string("COLONY") + (slot < 10 ? "0" : "") + std::to_string(slot);
            info.filePath = fullPath;
            info.format = SaveFileFormat::ClassicSav;
            info.occupied = false;
            info.optionText = noneLabel;
            saveSlots.push_back(std::move(info));
        }
    }

    // 2. Native Viceroy .VSV section underneath .SAV slots (stored strictly in user vsvSavesPath)
    if (includeNewVsvAction) {
        SaveSlotInfo createEntry;
        createEntry.slotNumber = -1;
        createEntry.kind = SaveSlotKind::CreateNewVsv;
        createEntry.format = SaveFileFormat::ViceroyVsv;
        createEntry.occupied = false;
        saveSlots.push_back(std::move(createEntry));
    }

    if (!vsvSavesPath.empty()) {
        std::error_code ec;
        const std::filesystem::path dirPath(vsvSavesPath);
        if (std::filesystem::exists(dirPath, ec) && std::filesystem::is_directory(dirPath, ec)) {
            std::vector<DiscoveredVsvEntry> discovered;
            for (const auto& entry : std::filesystem::directory_iterator(dirPath, ec)) {
                if (ec) {
                    break;
                }
                if (!entry.is_regular_file(ec)) {
                    continue;
                }
                const std::string extLower = toLowerAscii(entry.path().extension().string());
                if (extLower != ".vsv") {
                    continue;
                }
                SaveSlotSummary summary;
                if (readSaveSlotSummary(entry.path().string(), summary) && summary.isVsv()) {
                    DiscoveredVsvEntry item;
                    item.info = makeSlotFromSummary(
                        -1,
                        entry.path().filename().string(),
                        entry.path().stem().string(),
                        SaveFileFormat::ViceroyVsv,
                        summary,
                        gameData,
                        labelManager);
                    std::error_code timeEc;
                    item.mtime = entry.last_write_time(timeEc);
                    discovered.push_back(std::move(item));
                }
            }

            // Manual saves before rotating autosaves; newest first within each group,
            // tie-broken case-insensitively by filename.
            std::sort(discovered.begin(), discovered.end(),
                      [](const DiscoveredVsvEntry& a, const DiscoveredVsvEntry& b) {
                          if (a.info.isAutosave != b.info.isAutosave) {
                              return !a.info.isAutosave;
                          }
                          if (a.mtime != b.mtime) {
                              return a.mtime > b.mtime;
                          }
                          return toLowerAscii(a.info.filename) < toLowerAscii(b.info.filename);
                      });

            for (auto& item : discovered) {
                saveSlots.push_back(std::move(item.info));
            }
        }
    }

    return saveSlots;
}

std::vector<SaveSlotInfo> enumerateSaveSlots(
    const std::string& assetsPath,
    const Colonize::GameData* gameData,
    const LabelManager* labelManager,
    const std::string& vsvSavesPath
) {
    auto allSlots = enumerateAllSaveSlots(assetsPath, gameData, labelManager, false, vsvSavesPath);
    std::vector<SaveSlotInfo> saveSlots;
    for (auto& slot : allSlots) {
        if (slot.occupied && !slot.isCreateNewVsv()) {
            saveSlots.push_back(std::move(slot));
        }
    }
    return saveSlots;
}

} // namespace Viceroy

