#include "game/ClientConfig.h"
#include "game/AssetSetup.h"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <optional>
#include <system_error>

namespace Viceroy {

namespace {

std::string trimAscii(std::string_view s) {
    size_t start = 0;
    while (start < s.size() && std::isspace(static_cast<unsigned char>(s[start]))) {
        ++start;
    }
    size_t end = s.size();
    while (end > start && std::isspace(static_cast<unsigned char>(s[end - 1]))) {
        --end;
    }
    return std::string(s.substr(start, end - start));
}

std::string toLowerAscii(std::string_view s) {
    std::string out(s);
    for (char& ch : out) {
        ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
    }
    return out;
}

std::optional<bool> parseBool(std::string_view raw) {
    const std::string lower = toLowerAscii(trimAscii(raw));
    if (lower == "true" || lower == "1" || lower == "yes" || lower == "on") {
        return true;
    }
    if (lower == "false" || lower == "0" || lower == "no" || lower == "off") {
        return false;
    }
    return std::nullopt;
}

PixelAspectMode parsePixelAspect(std::string_view raw) {
    const std::string lower = toLowerAscii(trimAscii(raw));
    if (lower == "crt" || lower == "4:3" || lower == "crt4x3" || lower == "1") {
        return PixelAspectMode::Crt4x3;
    }
    return PixelAspectMode::Square;
}

const char* pixelAspectToString(PixelAspectMode mode) {
    return (mode == PixelAspectMode::Crt4x3) ? "crt" : "square";
}

ScalingFilterMode parseScalingFilter(std::string_view raw) {
    const std::string lower = toLowerAscii(trimAscii(raw));
    if (lower == "linear" || lower == "smooth" || lower == "1") {
        return ScalingFilterMode::Linear;
    }
    return ScalingFilterMode::Nearest;
}

const char* scalingFilterToString(ScalingFilterMode mode) {
    return (mode == ScalingFilterMode::Linear) ? "linear" : "nearest";
}

EdgeScrollMode parseEdgeScrollMode(std::string_view raw) {
    const std::string lower = toLowerAscii(trimAscii(raw));
    if (lower == "fullscreen" || lower == "fullscreen_only" || lower == "1") {
        return EdgeScrollMode::FullscreenOnly;
    }
    if (lower == "off" || lower == "false" || lower == "none" || lower == "2") {
        return EdgeScrollMode::Off;
    }
    return EdgeScrollMode::Always;
}

const char* edgeScrollModeToString(EdgeScrollMode mode) {
    switch (mode) {
        case EdgeScrollMode::FullscreenOnly: return "fullscreen";
        case EdgeScrollMode::Off:            return "off";
        case EdgeScrollMode::Always:
        default:                             return "always";
    }
}

EdgeScrollSpeed parseEdgeScrollSpeed(std::string_view raw) {
    const std::string lower = toLowerAscii(trimAscii(raw));
    if (lower == "slow" || lower == "0" || lower == "3") {
        return EdgeScrollSpeed::Slow;
    }
    if (lower == "fast" || lower == "2" || lower == "12") {
        return EdgeScrollSpeed::Fast;
    }
    return EdgeScrollSpeed::Normal;
}

const char* edgeScrollSpeedToString(EdgeScrollSpeed speed) {
    switch (speed) {
        case EdgeScrollSpeed::Slow: return "slow";
        case EdgeScrollSpeed::Fast: return "fast";
        case EdgeScrollSpeed::Normal:
        default:                    return "normal";
    }
}

UnitAnimationSpeed parseUnitAnimationSpeed(std::string_view raw) {
    const std::string lower = toLowerAscii(trimAscii(raw));
    if (lower == "fast" || lower == "1") {
        return UnitAnimationSpeed::Fast;
    }
    if (lower == "instant" || lower == "2") {
        return UnitAnimationSpeed::Instant;
    }
    return UnitAnimationSpeed::Classic;
}

const char* unitAnimationSpeedToString(UnitAnimationSpeed speed) {
    switch (speed) {
        case UnitAnimationSpeed::Fast:    return "fast";
        case UnitAnimationSpeed::Instant: return "instant";
        case UnitAnimationSpeed::Classic:
        default:                          return "classic";
    }
}

} // namespace

float ClientConfig::edgeScrollSpeedToTilesPerSecond(EdgeScrollSpeed speed) {
    switch (speed) {
        case EdgeScrollSpeed::Slow: return 3.0f;
        case EdgeScrollSpeed::Fast: return 12.0f;
        case EdgeScrollSpeed::Normal:
        default:                    return 6.0f;
    }
}

std::string ClientConfig::defaultConfigPath() {
    if (const char* overridePath = std::getenv("VICEROY_CONFIG_PATH")) {
        if (*overridePath != '\0') {
            return std::string(overridePath);
        }
    }

#if defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) {
        if (*home != '\0') {
            return (std::filesystem::path(home) / "Library" / "Application Support" / "Viceroy" / "viceroy.cfg").string();
        }
    }
#elif defined(_WIN32)
    if (const char* appData = std::getenv("APPDATA")) {
        if (*appData != '\0') {
            return (std::filesystem::path(appData) / "Viceroy" / "viceroy.cfg").string();
        }
    }
#else
    if (const char* xdg = std::getenv("XDG_CONFIG_HOME")) {
        if (*xdg != '\0') {
            return (std::filesystem::path(xdg) / "viceroy" / "viceroy.cfg").string();
        }
    }
    if (const char* home = std::getenv("HOME")) {
        if (*home != '\0') {
            return (std::filesystem::path(home) / ".config" / "viceroy" / "viceroy.cfg").string();
        }
    }
#endif

    return "viceroy.cfg";
}

std::string ClientConfig::defaultSavesDir() {
    if (const char* overridePath = std::getenv("VICEROY_SAVES_PATH")) {
        if (*overridePath != '\0') {
            return std::string(overridePath);
        }
    }

#if defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) {
        if (*home != '\0') {
            return (std::filesystem::path(home) / "Library" / "Application Support" / "Viceroy" / "saves").string();
        }
    }
#elif defined(_WIN32)
    if (const char* appData = std::getenv("APPDATA")) {
        if (*appData != '\0') {
            return (std::filesystem::path(appData) / "Viceroy" / "saves").string();
        }
    }
#else
    if (const char* dataHome = std::getenv("XDG_DATA_HOME")) {
        if (*dataHome != '\0') {
            return (std::filesystem::path(dataHome) / "viceroy" / "saves").string();
        }
    }
    if (const char* home = std::getenv("HOME")) {
        if (*home != '\0') {
            return (std::filesystem::path(home) / ".local" / "share" / "viceroy" / "saves").string();
        }
    }
#endif

    return "saves";
}

std::string ClientConfig::defaultAssetsDir() {
#if defined(__APPLE__)
    if (const char* home = std::getenv("HOME")) {
        if (*home != '\0') {
            return (std::filesystem::path(home) / "Library" / "Application Support" / "Viceroy" / "assets").string();
        }
    }
#elif defined(_WIN32)
    if (const char* appData = std::getenv("APPDATA")) {
        if (*appData != '\0') {
            return (std::filesystem::path(appData) / "Viceroy" / "assets").string();
        }
    }
#else
    if (const char* dataHome = std::getenv("XDG_DATA_HOME")) {
        if (*dataHome != '\0') {
            return (std::filesystem::path(dataHome) / "viceroy" / "assets").string();
        }
    }
    if (const char* home = std::getenv("HOME")) {
        if (*home != '\0') {
            return (std::filesystem::path(home) / ".local" / "share" / "viceroy" / "assets").string();
        }
    }
#endif

    return "assets";
}

std::string ClientConfig::resolveAssetsPath(const std::string& cliOverride,
                                            const std::string& defaultDirOverride) const {
    if (!cliOverride.empty()) {
        return cliOverride;
    }
    if (const char* envPath = std::getenv("VICEROY_ASSETS_PATH")) {
        if (*envPath != '\0') {
            return std::string(envPath);
        }
    }
    if (!_assetsPath.empty()) {
        return _assetsPath;
    }
    const std::string candidate =
        defaultDirOverride.empty() ? defaultAssetsDir() : defaultDirOverride;
    if (!candidate.empty() && validateAssetsDirectory(candidate).valid) {
        return candidate;
    }
    return "";
}

std::string ClientConfig::loadDefaultAssetsPath() {
    ClientConfig cfg;
    cfg.load(defaultConfigPath());
    return cfg.resolveAssetsPath();
}

bool ClientConfig::load(const std::string& path) {
    _filePath = path;
    _uiScale = 0;
    _fullscreen = false;
    _windowWidth = 640;
    _windowHeight = 400;
    _pixelAspect = PixelAspectMode::Square;
    _scalingFilter = ScalingFilterMode::Nearest;
    _vsync = true;
    _edgeScrollMode = EdgeScrollMode::Always;
    _edgeScrollSpeed = EdgeScrollSpeed::Normal;
    _animationSpeed = UnitAnimationSpeed::Classic;
    _unitMoveSpeedMs = 500;
    _unitFastMoveSpeedMs = 250;
    _skipOpeningCinematic = false;
    _smoothMouseWheelZoom = false;
    _windowedSubScreens = false;
    _masterVolume = 100;
    _musicVolume = 75;
    _sfxVolume = 75;
    _musicEcho = true;
    _useCustomSoundFont = false;
    _soundFontPath.clear();
    _assetsPath.clear();
    _savesPath.clear();
    _vsvAutosaveSlots = 5;
    _customBools.clear();
    _customStrings.clear();

    if (path.empty() || !std::filesystem::exists(path)) {
        return true;
    }

    std::ifstream in(path);
    if (!in.is_open()) {
        return false;
    }

    bool sawUseCustomSoundFont = false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        std::string trimmed = trimAscii(line);
        if (trimmed.empty() || trimmed[0] == '#' || trimmed[0] == ';' || trimmed[0] == '[') {
            continue;
        }
        const size_t eqPos = trimmed.find('=');
        if (eqPos == std::string::npos) {
            continue;
        }
        const std::string key = toLowerAscii(trimAscii(trimmed.substr(0, eqPos)));
        const std::string val = trimAscii(trimmed.substr(eqPos + 1));
        if (key.empty()) {
            continue;
        }

        if (key == "ui_scale") {
            try {
                setUiScale(std::stoi(val));
            } catch (...) {
            }
        } else if (key == "fullscreen") {
            if (auto b = parseBool(val)) {
                _fullscreen = *b;
            }
        } else if (key == "window_width") {
            try {
                const int w = std::stoi(val);
                if (w >= 320) {
                    _windowWidth = w;
                }
            } catch (...) {
            }
        } else if (key == "window_height") {
            try {
                const int h = std::stoi(val);
                if (h >= 200) {
                    _windowHeight = h;
                }
            } catch (...) {
            }
        } else if (key == "pixel_aspect") {
            _pixelAspect = parsePixelAspect(val);
        } else if (key == "scaling_filter") {
            _scalingFilter = parseScalingFilter(val);
        } else if (key == "vsync") {
            if (auto b = parseBool(val)) {
                _vsync = *b;
            }
        } else if (key == "edge_scroll") {
            _edgeScrollMode = parseEdgeScrollMode(val);
        } else if (key == "edge_scroll_speed") {
            _edgeScrollSpeed = parseEdgeScrollSpeed(val);
        } else if (key == "animation_speed") {
            _animationSpeed = parseUnitAnimationSpeed(val);
        } else if (key == "unit_move_speed_ms") {
            try {
                setUnitMoveSpeedMs(std::stoi(val));
            } catch (...) {
            }
        } else if (key == "unit_fast_move_speed_ms") {
            try {
                setUnitFastMoveSpeedMs(std::stoi(val));
            } catch (...) {
            }
        } else if (key == "skip_intro") {
            if (auto b = parseBool(val)) {
                _skipOpeningCinematic = *b;
            }
        } else if (key == "master_volume") {
            try {
                setMasterVolumePercent(std::stoi(val));
            } catch (...) {
            }
        } else if (key == "music_volume") {
            try {
                setMusicVolumePercent(std::stoi(val));
            } catch (...) {
            }
        } else if (key == "sfx_volume") {
            try {
                setSfxVolumePercent(std::stoi(val));
            } catch (...) {
            }
        } else if (key == "music_echo") {
            if (auto b = parseBool(val)) {
                _musicEcho = *b;
            }
        } else if (key == "use_custom_soundfont") {
            if (auto b = parseBool(val)) {
                _useCustomSoundFont = *b;
                sawUseCustomSoundFont = true;
            }
        } else if (key == "soundfont") {
            _soundFontPath = val;
        } else if (key == "assets_path") {
            _assetsPath = val;
        } else if (key == "saves_path") {
            _savesPath = val;
        } else if (key == "autosave_slots") {
            try {
                setVsvAutosaveSlots(std::stoi(val));
            } catch (...) {
            }
        } else if (key == "smooth_zoom") {
            if (auto b = parseBool(val)) {
                _smoothMouseWheelZoom = *b;
            }
        } else if (key == "windowed_subscreens") {
            if (auto b = parseBool(val)) {
                _windowedSubScreens = *b;
            }
        } else if (auto b = parseBool(val)) {
            _customBools[key] = *b;
        } else {
            _customStrings[key] = val;
        }
    }

    if (!sawUseCustomSoundFont && !_soundFontPath.empty()) {
        _useCustomSoundFont = true;
    }

    return true;
}

bool ClientConfig::save() const {
    return save(_filePath.empty() ? defaultConfigPath() : _filePath);
}

bool ClientConfig::save(const std::string& path) const {
    if (path.empty()) {
        return false;
    }

    const std::filesystem::path targetPath(path);
    if (targetPath.has_parent_path()) {
        std::error_code ec;
        std::filesystem::create_directories(targetPath.parent_path(), ec);
        if (ec) {
            return false;
        }
    }

    const std::string tmpPath = path + ".tmp";
    {
        std::ofstream out(tmpPath, std::ios::trunc);
        if (!out.is_open()) {
            return false;
        }

        out << "# Viceroy Client Configuration\n"
            << "[display]\n"
            << "ui_scale = " << _uiScale << "\n"
            << "fullscreen = " << (_fullscreen ? "true" : "false") << "\n"
            << "window_width = " << _windowWidth << "\n"
            << "window_height = " << _windowHeight << "\n"
            << "pixel_aspect = " << pixelAspectToString(_pixelAspect) << "\n"
            << "scaling_filter = " << scalingFilterToString(_scalingFilter) << "\n"
            << "vsync = " << (_vsync ? "true" : "false") << "\n"
            << "windowed_subscreens = " << (_windowedSubScreens ? "true" : "false") << "\n"
            << "\n[controls]\n"
            << "edge_scroll = " << edgeScrollModeToString(_edgeScrollMode) << "\n"
            << "edge_scroll_speed = " << edgeScrollSpeedToString(_edgeScrollSpeed) << "\n"
            << "animation_speed = " << unitAnimationSpeedToString(_animationSpeed) << "\n"
            << "unit_move_speed_ms = " << _unitMoveSpeedMs << "\n"
            << "unit_fast_move_speed_ms = " << _unitFastMoveSpeedMs << "\n"
            << "smooth_zoom = " << (_smoothMouseWheelZoom ? "true" : "false") << "\n"
            << "skip_intro = " << (_skipOpeningCinematic ? "true" : "false") << "\n"
            << "\n[audio]\n"
            << "master_volume = " << _masterVolume << "\n"
            << "music_volume = " << _musicVolume << "\n"
            << "sfx_volume = " << _sfxVolume << "\n"
            << "music_echo = " << (_musicEcho ? "true" : "false") << "\n"
            << "use_custom_soundfont = " << (_useCustomSoundFont ? "true" : "false") << "\n"
            << "soundfont = " << _soundFontPath << "\n"
            << "\n[paths]\n"
            << "assets_path = " << _assetsPath << "\n"
            << "saves_path = " << _savesPath << "\n"
            << "\n[saves]\n"
            << "autosave_slots = " << _vsvAutosaveSlots << "\n";

        if (!_customBools.empty() || !_customStrings.empty()) {
            out << "\n[custom]\n";
            for (const auto& [k, v] : _customBools) {
                out << k << " = " << (v ? "true" : "false") << "\n";
            }
            for (const auto& [k, v] : _customStrings) {
                out << k << " = " << v << "\n";
            }
        }

        out.flush();
        if (!out.good()) {
            out.close();
            std::error_code ec;
            std::filesystem::remove(tmpPath, ec);
            return false;
        }
    }

    std::error_code ec;
    std::filesystem::rename(tmpPath, targetPath, ec);
    if (ec) {
        std::filesystem::remove(tmpPath, ec);
        return false;
    }
    return true;
}

void ClientConfig::setUiScale(int scale) {
    _uiScale = std::clamp(scale, 0, 8);
}

void ClientConfig::setWindowSize(int width, int height) {
    _windowWidth = std::max(320, width);
    _windowHeight = std::max(200, height);
}

void ClientConfig::setMasterVolumePercent(int percent) {
    _masterVolume = std::clamp(percent, 0, 100);
}

void ClientConfig::setMusicVolumePercent(int percent) {
    _musicVolume = std::clamp(percent, 0, 100);
}

void ClientConfig::setSfxVolumePercent(int percent) {
    _sfxVolume = std::clamp(percent, 0, 100);
}

void ClientConfig::setVsvAutosaveSlots(int count) {
    _vsvAutosaveSlots = std::clamp(count, 1, 20);
}

bool ClientConfig::parseResolutionString(std::string_view text, int& outWidth, int& outHeight) {
    size_t i = 0;
    while (i < text.size() && std::isspace(static_cast<unsigned char>(text[i]))) {
        ++i;
    }
    int w = 0;
    bool hasW = false;
    while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
        hasW = true;
        w = w * 10 + (text[i] - '0');
        if (w > 16384) return false;
        ++i;
    }
    if (!hasW || i >= text.size() || (text[i] != 'x' && text[i] != 'X')) {
        return false;
    }
    ++i;
    int h = 0;
    bool hasH = false;
    while (i < text.size() && std::isdigit(static_cast<unsigned char>(text[i]))) {
        hasH = true;
        h = h * 10 + (text[i] - '0');
        if (h > 16384) return false;
        ++i;
    }
    if (!hasH || w < 320 || h < 200) {
        return false;
    }
    outWidth = w;
    outHeight = h;
    return true;
}

std::string ClientConfig::formatResolutionString(int width, int height) {
    return std::to_string(std::max(320, width)) + "x" + std::to_string(std::max(200, height));
}

void ClientConfig::setUnitMoveSpeedMs(int ms) {
    _unitMoveSpeedMs = std::clamp(ms, 25, 2000);
}

void ClientConfig::setUnitFastMoveSpeedMs(int ms) {
    _unitFastMoveSpeedMs = std::clamp(ms, 25, 2000);
}

bool ClientConfig::getCustomBool(const std::string& key, bool defaultValue) const {
    const std::string lower = toLowerAscii(key);
    if (auto it = _customBools.find(lower); it != _customBools.end()) {
        return it->second;
    }
    if (auto it = _customStrings.find(lower); it != _customStrings.end()) {
        if (auto b = parseBool(it->second)) {
            return *b;
        }
    }
    return defaultValue;
}

void ClientConfig::setCustomBool(const std::string& key, bool value) {
    const std::string lower = toLowerAscii(key);
    _customStrings.erase(lower);
    _customBools[lower] = value;
}

std::string ClientConfig::getCustomString(const std::string& key, const std::string& defaultValue) const {
    const std::string lower = toLowerAscii(key);
    if (auto it = _customStrings.find(lower); it != _customStrings.end()) {
        return it->second;
    }
    if (auto it = _customBools.find(lower); it != _customBools.end()) {
        return it->second ? "true" : "false";
    }
    return defaultValue;
}

void ClientConfig::setCustomString(const std::string& key, const std::string& value) {
    const std::string lower = toLowerAscii(key);
    _customBools.erase(lower);
    _customStrings[lower] = value;
}

} // namespace Viceroy
