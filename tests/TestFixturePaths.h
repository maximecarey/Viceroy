#pragma once

#include <filesystem>
#include <string>
#include "game/ClientConfig.h"

namespace ViceroyTest {

inline std::filesystem::path getAssetsDir() {
    const std::string configured = Viceroy::ClientConfig::loadDefaultAssetsPath();
    if (configured.empty()) {
        return {};
    }
    std::filesystem::path dir(configured);
    std::error_code ec;
    if (std::filesystem::is_directory(dir, ec)) {
        return dir;
    }
    return {};
}

inline std::string getAssetsDirString() {
    const auto dir = getAssetsDir();
    if (dir.empty()) {
        return {};
    }
    std::string str = dir.string();
    if (!str.empty() && str.back() != '/' && str.back() != '\\') {
        str.push_back('/');
    }
    return str;
}

inline std::string getAssetPath(const std::string& filename) {
    const auto dir = getAssetsDir();
    if (dir.empty()) {
        return filename;
    }
    return (dir / filename).string();
}

inline std::filesystem::path getTempArtifactPath(const std::string& filename) {
    return std::filesystem::temp_directory_path() / filename;
}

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
    const auto configuredAssets = getAssetsDir();
    if (!configuredAssets.empty() && std::filesystem::exists(configuredAssets / "NAMES.TXT")) {
        return configuredAssets;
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
