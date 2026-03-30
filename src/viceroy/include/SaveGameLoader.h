#pragma once

#include <memory>
#include <string>

namespace Viceroy {

class Screen;

struct SaveSlotSummary {
    std::string filePath;
    std::string leaderName;
    int humanPlayer = -1;
    int difficultyIndex = -1;
    int year = 0;
    bool autumn = false;
};

bool readSaveSlotSummary(const std::string& path, SaveSlotSummary& summary);
std::unique_ptr<Screen> createGameScreenFromSaveFile(const std::string& path);

} // namespace Viceroy