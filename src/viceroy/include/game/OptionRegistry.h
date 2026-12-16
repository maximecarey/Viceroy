#pragma once

#include <functional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include "NativeFileDialog.h"

namespace Viceroy {

class ClientConfig;
class Dialog;
class GameState;

/**
 * Persistence scope for a registered engine option.
 */
enum class OptionScope {
    GlobalConfig,  // Stored locally in ClientConfig (outside .SAV)
    CampaignSave   // Stored per-campaign in GameState / .SAV "VCRYEXT\0" trailer
};

struct OptionContext {
    GameState* gameState = nullptr;
    ClientConfig* clientConfig = nullptr;
    std::function<void()> onDisplayConfigChanged;
    int currentWindowWidth = 0;
    int currentWindowHeight = 0;
    std::function<void()> onAudioConfigChanged;
    std::string assetsPath;
    std::string vsvSavesPath;
    std::function<void(const std::string&)> onSavesPathChanged;
};

struct BooleanOptionBinding {
    std::string id;
    OptionScope scope = OptionScope::CampaignSave;
    std::function<bool(const OptionContext&)> get;
    std::function<void(OptionContext&, bool)> set;
    std::function<void(OptionContext&, bool)> onChanged;
    std::function<bool(const OptionContext&)> isEnabled;
};

struct ChoiceOptionBinding {
    std::string id;
    OptionScope scope = OptionScope::GlobalConfig;
    std::function<std::vector<std::string>(const OptionContext&)> getChoices;
    std::function<int(const OptionContext&, const std::vector<std::string>&)> getIndex;
    std::function<void(OptionContext&, int, const std::string&)> setIndex;
    std::function<void(OptionContext&, int, const std::string&)> onChanged;
    std::function<bool(const OptionContext&)> isEnabled;
};

struct TextOptionBinding {
    std::string id;
    OptionScope scope = OptionScope::GlobalConfig;
    std::function<std::string(const OptionContext&)> get;
    std::function<void(OptionContext&, const std::string&)> set;
    std::function<void(OptionContext&, const std::string&)> onChanged;
    std::function<bool(const OptionContext&)> isEnabled;
    std::vector<NativeFileFilter> fileFilters;
};

/**
 * Registry mapping *.EXT @id= option identifiers to engine state and
 * persistence scopes (GlobalConfig vs. CampaignSave).
 */
class OptionRegistry {
public:
    OptionRegistry() = default;

    void registerBoolOption(BooleanOptionBinding binding);
    void registerChoiceOption(ChoiceOptionBinding binding);
    void registerTextOption(TextOptionBinding binding);
    void unregisterOption(std::string_view id);
    void clear();

    bool hasOption(std::string_view id) const;
    const BooleanOptionBinding* findOption(std::string_view id) const;
    const ChoiceOptionBinding* findChoiceOption(std::string_view id) const;
    const TextOptionBinding* findTextOption(std::string_view id) const;

    /**
     * Register Viceroy's built-in extension switches and selectors:
     *   - ui_scale               (GlobalConfig choice)
     *   - window_resolution      (GlobalConfig choice)
     *   - fullscreen             (GlobalConfig bool)
     *   - enforce_classic_limits (CampaignSave bool)
     *   - allow_river_navigation (CampaignSave bool)
     *   - smooth_zoom            (GlobalConfig bool)
     *   - windowed_subscreens    (GlobalConfig bool)
     */
    void registerBuiltinViceroyOptions();

    bool hasRegisteredOptions(const Dialog& dialog) const;
    void loadDialogStates(Dialog& dialog, const OptionContext& ctx) const;
    void refreshDialogOption(Dialog& dialog,
                             std::string_view optionId,
                             const OptionContext& ctx) const;
    void refreshDialogEnabledStates(Dialog& dialog, const OptionContext& ctx) const;
    void saveDialogStates(const Dialog& dialog,
                          OptionContext& ctx,
                          bool* outGlobalConfigChanged = nullptr) const;
    bool applyDialogOptionToggle(const Dialog& dialog,
                                 int optionIndex,
                                 OptionContext& ctx,
                                 bool* outGlobalConfigChanged = nullptr) const;

private:
    std::unordered_map<std::string, BooleanOptionBinding> _boolOptions;
    std::unordered_map<std::string, ChoiceOptionBinding> _choiceOptions;
    std::unordered_map<std::string, TextOptionBinding> _textOptions;
};

} // namespace Viceroy
