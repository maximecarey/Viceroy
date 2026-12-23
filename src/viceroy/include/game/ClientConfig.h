#pragma once

#include <map>
#include <string>
#include <string_view>

namespace Viceroy {

enum class PixelAspectMode {
    Square = 0,
    Crt4x3 = 1
};

enum class ScalingFilterMode {
    Nearest = 0,
    Linear = 1
};

enum class EdgeScrollMode {
    Always = 0,
    FullscreenOnly = 1,
    Off = 2
};

enum class EdgeScrollSpeed {
    Slow = 0,
    Normal = 1,
    Fast = 2
};

enum class UnitAnimationSpeed {
    Classic = 0,
    Fast = 1,
    Instant = 2
};

/**
 * Persistent global client preferences stored outside .SAV and the Colonization game directory
 * (UI scale, display presentation, controls, audio volumes/SoundFont, and custom flags).
 */
class ClientConfig {
public:
    ClientConfig() = default;

    static std::string defaultConfigPath();
    static std::string defaultSavesDir();
    static std::string defaultAssetsDir();
    static std::string loadDefaultAssetsPath();

    std::string resolveAssetsPath(const std::string& cliOverride = "",
                                  const std::string& defaultDirOverride = "") const;

    bool load(const std::string& path);
    bool save() const;
    bool save(const std::string& path) const;

    const std::string& getFilePath() const { return _filePath; }
    void setFilePath(const std::string& path) { _filePath = path; }

    // 0 = Auto/Fit, 1..4 = explicit UI multiplier
    int getUiScale() const { return _uiScale; }
    void setUiScale(int scale);

    bool isFullscreen() const { return _fullscreen; }
    void setFullscreen(bool enabled) { _fullscreen = enabled; }

    int getWindowWidth() const { return _windowWidth; }
    int getWindowHeight() const { return _windowHeight; }
    void setWindowSize(int width, int height);

    static bool parseResolutionString(std::string_view text, int& outWidth, int& outHeight);
    static std::string formatResolutionString(int width, int height);

    PixelAspectMode getPixelAspectMode() const { return _pixelAspect; }
    void setPixelAspectMode(PixelAspectMode mode) { _pixelAspect = mode; }

    ScalingFilterMode getScalingFilterMode() const { return _scalingFilter; }
    void setScalingFilterMode(ScalingFilterMode mode) { _scalingFilter = mode; }

    bool isVSyncEnabled() const { return _vsync; }
    void setVSyncEnabled(bool enabled) { _vsync = enabled; }

    EdgeScrollMode getEdgeScrollMode() const { return _edgeScrollMode; }
    void setEdgeScrollMode(EdgeScrollMode mode) { _edgeScrollMode = mode; }

    EdgeScrollSpeed getEdgeScrollSpeed() const { return _edgeScrollSpeed; }
    void setEdgeScrollSpeed(EdgeScrollSpeed speed) { _edgeScrollSpeed = speed; }
    static float edgeScrollSpeedToTilesPerSecond(EdgeScrollSpeed speed);
    float getEdgeScrollTilesPerSecond() const { return edgeScrollSpeedToTilesPerSecond(_edgeScrollSpeed); }

    UnitAnimationSpeed getUnitAnimationSpeed() const { return _animationSpeed; }
    void setUnitAnimationSpeed(UnitAnimationSpeed speed) { _animationSpeed = speed; }

    int getUnitMoveSpeedMs() const { return _unitMoveSpeedMs; }
    void setUnitMoveSpeedMs(int ms);

    int getUnitFastMoveSpeedMs() const { return _unitFastMoveSpeedMs; }
    void setUnitFastMoveSpeedMs(int ms);

    bool isSkipOpeningCinematicEnabled() const { return _skipOpeningCinematic; }
    void setSkipOpeningCinematicEnabled(bool enabled) { _skipOpeningCinematic = enabled; }

    bool isSmoothMouseWheelZoomEnabled() const { return _smoothMouseWheelZoom; }
    void setSmoothMouseWheelZoomEnabled(bool enabled) { _smoothMouseWheelZoom = enabled; }

    bool isWindowedSubScreensEnabled() const { return _windowedSubScreens; }
    void setWindowedSubScreensEnabled(bool enabled) { _windowedSubScreens = enabled; }

    // Volume percentages 0..100
    int getMasterVolumePercent() const { return _masterVolume; }
    void setMasterVolumePercent(int percent);

    int getMusicVolumePercent() const { return _musicVolume; }
    void setMusicVolumePercent(int percent);

    int getSfxVolumePercent() const { return _sfxVolume; }
    void setSfxVolumePercent(int percent);

    bool isMusicEchoEnabled() const { return _musicEcho; }
    void setMusicEchoEnabled(bool enabled) { _musicEcho = enabled; }

    bool isUseCustomSoundFontEnabled() const { return _useCustomSoundFont; }
    void setUseCustomSoundFontEnabled(bool enabled) { _useCustomSoundFont = enabled; }

    const std::string& getSoundFontPath() const { return _soundFontPath; }
    void setSoundFontPath(const std::string& path) { _soundFontPath = path; }

    const std::string& getAssetsPath() const { return _assetsPath; }
    void setAssetsPath(const std::string& path) { _assetsPath = path; }

    const std::string& getSavesPath() const { return _savesPath; }
    void setSavesPath(const std::string& path) { _savesPath = path; }
    std::string getEffectiveSavesDir() const {
        return _savesPath.empty() ? defaultSavesDir() : _savesPath;
    }

    int getVsvAutosaveSlots() const { return _vsvAutosaveSlots; }
    void setVsvAutosaveSlots(int count);

    bool getCustomBool(const std::string& key, bool defaultValue = false) const;
    void setCustomBool(const std::string& key, bool value);

    std::string getCustomString(const std::string& key, const std::string& defaultValue = "") const;
    void setCustomString(const std::string& key, const std::string& value);

    const std::map<std::string, bool>& getCustomBools() const { return _customBools; }
    const std::map<std::string, std::string>& getCustomStrings() const { return _customStrings; }

private:
    std::string _filePath;
    int _uiScale = 0;
    bool _fullscreen = false;
    int _windowWidth = 640;
    int _windowHeight = 400;
    PixelAspectMode _pixelAspect = PixelAspectMode::Square;
    ScalingFilterMode _scalingFilter = ScalingFilterMode::Nearest;
    bool _vsync = true;
    EdgeScrollMode _edgeScrollMode = EdgeScrollMode::Always;
    EdgeScrollSpeed _edgeScrollSpeed = EdgeScrollSpeed::Normal;
    UnitAnimationSpeed _animationSpeed = UnitAnimationSpeed::Classic;
    int _unitMoveSpeedMs = 500;
    int _unitFastMoveSpeedMs = 250;
    bool _skipOpeningCinematic = false;
    bool _smoothMouseWheelZoom = false;
    bool _windowedSubScreens = false;
    int _masterVolume = 100;
    int _musicVolume = 75;
    int _sfxVolume = 75;
    bool _musicEcho = true;
    bool _useCustomSoundFont = false;
    std::string _soundFontPath;
    std::string _assetsPath;
    std::string _savesPath;
    int _vsvAutosaveSlots = 5;
    std::map<std::string, bool> _customBools;
    std::map<std::string, std::string> _customStrings;
};

} // namespace Viceroy
