#pragma once

#include <filesystem>
#include <string>

namespace ViceroyTest {

inline std::filesystem::path getSaveFixturesDir() {
    auto p = std::filesystem::current_path();
    while (p.has_parent_path()) {
        const auto dir = p / "tests" / "fixtures";
        if (std::filesystem::exists(dir / "COLONY00.SAV") ||
            std::filesystem::exists(dir / "COLONY01.SAV") ||
            std::filesystem::exists(dir / "COLONY07.SAV")) {
            return dir;
        }
        if (p == p.parent_path()) break;
        p = p.parent_path();
    }
    p = std::filesystem::current_path();
    while (p.has_parent_path()) {
        if (std::filesystem::exists(p / "assets" / "NAMES.TXT")) {
            return p / "assets";
        }
        if (p == p.parent_path()) break;
        p = p.parent_path();
    }
    return std::filesystem::current_path() / "tests" / "fixtures";
}

inline std::string getSaveFixturesDirString() {
    std::string dir = getSaveFixturesDir().string();
    if (!dir.empty() && dir.back() != '/' && dir.back() != '\\') {
        dir.push_back('/');
    }
    return dir;
}

inline std::string getSaveFixturePath(const std::string& filename) {
    return (getSaveFixturesDir() / filename).string();
}

} // namespace ViceroyTest
