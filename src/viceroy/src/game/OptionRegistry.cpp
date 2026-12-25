#include "game/OptionRegistry.h"

#include "game/ClientConfig.h"
#include "game/GameState.h"
#include "widgets/Dialog.h"

#include <SDL2/SDL.h>
#include <algorithm>
#include <array>
#include <cctype>
#include <cstdlib>
#include <filesystem>
#include <utility>

namespace Viceroy {

namespace {

int nearestPercentChoiceIndex(int percent) {
    static constexpr std::array<int, 5> kSteps = {0, 25, 50, 75, 100};
    int bestIdx = 0;
    int bestDiff = std::abs(percent - kSteps[0]);
    for (size_t i = 1; i < kSteps.size(); ++i) {
        const int diff = std::abs(percent - kSteps[i]);
        if (diff < bestDiff) {
            bestDiff = diff;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

int parsePercentChoice(const std::string& choice, int fallback) {
    try {
        return std::clamp(std::stoi(choice), 0, 100);
    } catch (...) {
        return fallback;
    }
}

int parseMillisecondsChoice(const std::string& choice, int fallback) {
    try {
        return std::clamp(std::stoi(choice), 25, 2000);
    } catch (...) {
        return fallback;
    }
}

int nearestMillisecondsChoiceIndex(int ms, const std::vector<std::string>& choices) {
    if (choices.empty()) {
        return 0;
    }
    int bestIdx = 0;
    int bestDiff = std::abs(ms - parseMillisecondsChoice(choices[0], ms));
    for (size_t i = 1; i < choices.size(); ++i) {
        const int diff = std::abs(ms - parseMillisecondsChoice(choices[i], ms));
        if (diff < bestDiff) {
            bestDiff = diff;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

int parseTilesChoice(const std::string& choice, int fallback) {
    try {
        return std::clamp(std::stoi(choice), 1, 64);
    } catch (...) {
        return fallback;
    }
}

int nearestTilesChoiceIndex(int tiles, const std::vector<std::string>& choices) {
    if (choices.empty()) {
        return 0;
    }
    int bestIdx = 0;
    int bestDiff = std::abs(tiles - parseTilesChoice(choices[0], tiles));
    for (size_t i = 1; i < choices.size(); ++i) {
        const int diff = std::abs(tiles - parseTilesChoice(choices[i], tiles));
        if (diff < bestDiff) {
            bestDiff = diff;
            bestIdx = static_cast<int>(i);
        }
    }
    return bestIdx;
}

} // namespace

void OptionRegistry::registerBoolOption(BooleanOptionBinding binding) {
    if (binding.id.empty()) {
        return;
    }
    _choiceOptions.erase(binding.id);
    _textOptions.erase(binding.id);
    _boolOptions[binding.id] = std::move(binding);
}

void OptionRegistry::registerChoiceOption(ChoiceOptionBinding binding) {
    if (binding.id.empty()) {
        return;
    }
    _boolOptions.erase(binding.id);
    _textOptions.erase(binding.id);
    _choiceOptions[binding.id] = std::move(binding);
}

void OptionRegistry::registerTextOption(TextOptionBinding binding) {
    if (binding.id.empty()) {
        return;
    }
    _boolOptions.erase(binding.id);
    _choiceOptions.erase(binding.id);
    _textOptions[binding.id] = std::move(binding);
}

void OptionRegistry::unregisterOption(std::string_view id) {
    const std::string key(id);
    _boolOptions.erase(key);
    _choiceOptions.erase(key);
    _textOptions.erase(key);
}

void OptionRegistry::clear() {
    _boolOptions.clear();
    _choiceOptions.clear();
    _textOptions.clear();
}

bool OptionRegistry::hasOption(std::string_view id) const {
    return findOption(id) != nullptr ||
           findChoiceOption(id) != nullptr ||
           findTextOption(id) != nullptr;
}

const BooleanOptionBinding* OptionRegistry::findOption(std::string_view id) const {
    if (id.empty()) {
        return nullptr;
    }
    auto it = _boolOptions.find(std::string(id));
    return (it != _boolOptions.end()) ? &it->second : nullptr;
}

const ChoiceOptionBinding* OptionRegistry::findChoiceOption(std::string_view id) const {
    if (id.empty()) {
        return nullptr;
    }
    auto it = _choiceOptions.find(std::string(id));
    return (it != _choiceOptions.end()) ? &it->second : nullptr;
}

const TextOptionBinding* OptionRegistry::findTextOption(std::string_view id) const {
    if (id.empty()) {
        return nullptr;
    }
    auto it = _textOptions.find(std::string(id));
    return (it != _textOptions.end()) ? &it->second : nullptr;
}

void OptionRegistry::registerBuiltinViceroyOptions() {
    registerChoiceOption(ChoiceOptionBinding{
        "ui_scale",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>& choices) {
            if (!ctx.clientConfig || choices.empty()) {
                return 0;
            }
            return std::clamp(ctx.clientConfig->getUiScale(),
                              0, static_cast<int>(choices.size()) - 1);
        },
        [](OptionContext& ctx, int idx, const std::string&) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setUiScale(std::clamp(idx, 0, 4));
            }
        },
        [](OptionContext& ctx, int, const std::string&) {
            if (ctx.onDisplayConfigChanged) {
                ctx.onDisplayConfigChanged();
            }
        },
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "window_resolution",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) -> std::vector<std::string> {
            static constexpr std::array<std::pair<int, int>, 11> kPresets = {{
                {640, 400},
                {960, 600},
                {1280, 800},
                {1280, 720},
                {1600, 900},
                {1920, 1080},
                {2560, 1080},
                {2560, 1440},
                {3440, 1440},
                {3840, 1600},
                {5120, 1440},
            }};
            std::vector<std::string> choices;
            choices.reserve(kPresets.size() + 2);
            auto addUnique = [&](int w, int h) {
                if (w < 320 || h < 200) {
                    return;
                }
                std::string label = ClientConfig::formatResolutionString(w, h);
                if (std::find(choices.begin(), choices.end(), label) == choices.end()) {
                    choices.push_back(std::move(label));
                }
            };
            for (const auto& [w, h] : kPresets) {
                addUnique(w, h);
            }
            if ((SDL_WasInit(SDL_INIT_VIDEO) & SDL_INIT_VIDEO) != 0) {
                SDL_DisplayMode dm{};
                if (SDL_GetDesktopDisplayMode(0, &dm) == 0 && dm.w >= 320 && dm.h >= 200) {
                    addUnique(dm.w, dm.h);
                }
            }
            const bool isFullscreen = ctx.clientConfig && ctx.clientConfig->isFullscreen();
            if (!isFullscreen && ctx.currentWindowWidth >= 320 && ctx.currentWindowHeight >= 200) {
                addUnique(ctx.currentWindowWidth, ctx.currentWindowHeight);
            } else if (ctx.clientConfig) {
                addUnique(ctx.clientConfig->getWindowWidth(), ctx.clientConfig->getWindowHeight());
            }
            return choices;
        },
        [](const OptionContext& ctx, const std::vector<std::string>& choices) {
            if (choices.empty()) {
                return 0;
            }
            const bool isFullscreen = ctx.clientConfig && ctx.clientConfig->isFullscreen();
            int targetW = 0;
            int targetH = 0;
            if (!isFullscreen && ctx.currentWindowWidth >= 320 && ctx.currentWindowHeight >= 200) {
                targetW = ctx.currentWindowWidth;
                targetH = ctx.currentWindowHeight;
            } else if (ctx.clientConfig) {
                targetW = ctx.clientConfig->getWindowWidth();
                targetH = ctx.clientConfig->getWindowHeight();
            } else {
                return 0;
            }
            const std::string target = ClientConfig::formatResolutionString(targetW, targetH);
            for (size_t i = 0; i < choices.size(); ++i) {
                if (choices[i] == target) {
                    return static_cast<int>(i);
                }
            }
            return 0;
        },
        [](OptionContext& ctx, int, const std::string& choiceText) {
            if (!ctx.clientConfig) {
                return;
            }
            int w = 0;
            int h = 0;
            if (ClientConfig::parseResolutionString(choiceText, w, h)) {
                ctx.clientConfig->setWindowSize(w, h);
            }
        },
        [](OptionContext& ctx, int, const std::string&) {
            if (ctx.onDisplayConfigChanged) {
                ctx.onDisplayConfigChanged();
            }
        },
        [](const OptionContext& ctx) {
            return !ctx.clientConfig || !ctx.clientConfig->isFullscreen();
        }
    });

    registerBoolOption(BooleanOptionBinding{
        "fullscreen",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) {
            return ctx.clientConfig ? ctx.clientConfig->isFullscreen() : false;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setFullscreen(val);
            }
        },
        [](OptionContext& ctx, bool) {
            if (ctx.onDisplayConfigChanged) {
                ctx.onDisplayConfigChanged();
            }
        },
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "pixel_aspect",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>&) {
            return (ctx.clientConfig &&
                    ctx.clientConfig->getPixelAspectMode() == PixelAspectMode::Crt4x3) ? 1 : 0;
        },
        [](OptionContext& ctx, int idx, const std::string&) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setPixelAspectMode(
                    (idx == 1) ? PixelAspectMode::Crt4x3 : PixelAspectMode::Square);
            }
        },
        [](OptionContext& ctx, int, const std::string&) {
            if (ctx.onDisplayConfigChanged) {
                ctx.onDisplayConfigChanged();
            }
        },
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "scaling_filter",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>&) {
            return (ctx.clientConfig &&
                    ctx.clientConfig->getScalingFilterMode() == ScalingFilterMode::Linear) ? 1 : 0;
        },
        [](OptionContext& ctx, int idx, const std::string&) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setScalingFilterMode(
                    (idx == 1) ? ScalingFilterMode::Linear : ScalingFilterMode::Nearest);
            }
        },
        [](OptionContext& ctx, int, const std::string&) {
            if (ctx.onDisplayConfigChanged) {
                ctx.onDisplayConfigChanged();
            }
        },
        {}
    });

    registerBoolOption(BooleanOptionBinding{
        "vsync",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) {
            return ctx.clientConfig ? ctx.clientConfig->isVSyncEnabled() : true;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setVSyncEnabled(val);
            }
        },
        [](OptionContext& ctx, bool) {
            if (ctx.onDisplayConfigChanged) {
                ctx.onDisplayConfigChanged();
            }
        },
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "edge_scroll",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>&) {
            if (!ctx.clientConfig) {
                return 0;
            }
            return std::clamp(static_cast<int>(ctx.clientConfig->getEdgeScrollMode()), 0, 2);
        },
        [](OptionContext& ctx, int idx, const std::string&) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setEdgeScrollMode(
                    static_cast<EdgeScrollMode>(std::clamp(idx, 0, 2)));
            }
        },
        {},
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "edge_scroll_speed",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>&) {
            if (!ctx.clientConfig) {
                return 1;
            }
            return std::clamp(static_cast<int>(ctx.clientConfig->getEdgeScrollSpeed()), 0, 2);
        },
        [](OptionContext& ctx, int idx, const std::string&) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setEdgeScrollSpeed(
                    static_cast<EdgeScrollSpeed>(std::clamp(idx, 0, 2)));
            }
        },
        {},
        [](const OptionContext& ctx) {
            return !ctx.clientConfig || ctx.clientConfig->getEdgeScrollMode() != EdgeScrollMode::Off;
        }
    });

    registerChoiceOption(ChoiceOptionBinding{
        "animation_speed",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>&) {
            if (!ctx.clientConfig) {
                return 0;
            }
            return std::clamp(static_cast<int>(ctx.clientConfig->getUnitAnimationSpeed()), 0, 2);
        },
        [](OptionContext& ctx, int idx, const std::string&) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setUnitAnimationSpeed(
                    static_cast<UnitAnimationSpeed>(std::clamp(idx, 0, 2)));
            }
        },
        {},
        {}
    });

    registerBoolOption(BooleanOptionBinding{
        "skip_intro",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) {
            return ctx.clientConfig ? ctx.clientConfig->isSkipOpeningCinematicEnabled() : false;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setSkipOpeningCinematicEnabled(val);
            }
        },
        {},
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "master_volume",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>&) {
            return ctx.clientConfig
                ? nearestPercentChoiceIndex(ctx.clientConfig->getMasterVolumePercent())
                : 4;
        },
        [](OptionContext& ctx, int, const std::string& choiceText) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setMasterVolumePercent(parsePercentChoice(choiceText, 100));
            }
        },
        [](OptionContext& ctx, int, const std::string&) {
            if (ctx.onAudioConfigChanged) {
                ctx.onAudioConfigChanged();
            }
        },
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "music_volume",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>&) {
            return ctx.clientConfig
                ? nearestPercentChoiceIndex(ctx.clientConfig->getMusicVolumePercent())
                : 3;
        },
        [](OptionContext& ctx, int, const std::string& choiceText) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setMusicVolumePercent(parsePercentChoice(choiceText, 75));
            }
        },
        [](OptionContext& ctx, int, const std::string&) {
            if (ctx.onAudioConfigChanged) {
                ctx.onAudioConfigChanged();
            }
        },
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "sfx_volume",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>&) {
            return ctx.clientConfig
                ? nearestPercentChoiceIndex(ctx.clientConfig->getSfxVolumePercent())
                : 3;
        },
        [](OptionContext& ctx, int, const std::string& choiceText) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setSfxVolumePercent(parsePercentChoice(choiceText, 75));
            }
        },
        [](OptionContext& ctx, int, const std::string&) {
            if (ctx.onAudioConfigChanged) {
                ctx.onAudioConfigChanged();
            }
        },
        {}
    });

    registerBoolOption(BooleanOptionBinding{
        "music_echo",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) {
            return ctx.clientConfig ? ctx.clientConfig->isMusicEchoEnabled() : true;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setMusicEchoEnabled(val);
            }
        },
        [](OptionContext& ctx, bool) {
            if (ctx.onAudioConfigChanged) {
                ctx.onAudioConfigChanged();
            }
        },
        {}
    });

    registerBoolOption(BooleanOptionBinding{
        "use_custom_soundfont",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) {
            return ctx.clientConfig ? ctx.clientConfig->isUseCustomSoundFontEnabled() : false;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setUseCustomSoundFontEnabled(val);
            }
        },
        [](OptionContext& ctx, bool) {
            if (ctx.onAudioConfigChanged) {
                ctx.onAudioConfigChanged();
            }
        },
        {}
    });

    registerTextOption(TextOptionBinding{
        "soundfont",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) -> std::string {
            return ctx.clientConfig ? ctx.clientConfig->getSoundFontPath() : "";
        },
        [](OptionContext& ctx, const std::string& val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setSoundFontPath(val);
            }
        },
        [](OptionContext& ctx, const std::string&) {
            if (ctx.onAudioConfigChanged) {
                ctx.onAudioConfigChanged();
            }
        },
        [](const OptionContext& ctx) {
            return ctx.clientConfig && ctx.clientConfig->isUseCustomSoundFontEnabled();
        },
        {{"SoundFont Files", {"sf2"}}}
    });

    registerTextOption(TextOptionBinding{
        "assets_path",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) -> std::string {
            if (!ctx.clientConfig) {
                return "";
            }
            const std::string& configured = ctx.clientConfig->getAssetsPath();
            return configured.empty() ? ctx.assetsPath : configured;
        },
        [](OptionContext& ctx, const std::string& val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setAssetsPath(val);
            }
        },
        {},
        {},
        {}
    });

    registerTextOption(TextOptionBinding{
        "saves_path",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) -> std::string {
            if (!ctx.vsvSavesPath.empty()) {
                return ctx.vsvSavesPath;
            }
            return ctx.clientConfig ? ctx.clientConfig->getEffectiveSavesDir() : "";
        },
        [](OptionContext& ctx, const std::string& val) {
            if (ctx.clientConfig) {
                if (val.empty() || val == ClientConfig::defaultSavesDir()) {
                    ctx.clientConfig->setSavesPath("");
                } else {
                    ctx.clientConfig->setSavesPath(val);
                }
            }
        },
        [](OptionContext& ctx, const std::string& val) {
            if (ctx.onSavesPathChanged) {
                ctx.onSavesPathChanged(
                    ctx.clientConfig ? ctx.clientConfig->getSavesPath() : val);
            }
        },
        {},
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "unit_move_speed_ms",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>& choices) {
            const int ms = ctx.clientConfig ? ctx.clientConfig->getUnitMoveSpeedMs() : 500;
            return nearestMillisecondsChoiceIndex(ms, choices);
        },
        [](OptionContext& ctx, int, const std::string& choiceText) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setUnitMoveSpeedMs(parseMillisecondsChoice(choiceText, 500));
            }
        },
        {},
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "unit_fast_move_speed_ms",
        OptionScope::GlobalConfig,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>& choices) {
            const int ms = ctx.clientConfig ? ctx.clientConfig->getUnitFastMoveSpeedMs() : 250;
            return nearestMillisecondsChoiceIndex(ms, choices);
        },
        [](OptionContext& ctx, int, const std::string& choiceText) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setUnitFastMoveSpeedMs(parseMillisecondsChoice(choiceText, 250));
            }
        },
        {},
        {}
    });

    registerBoolOption(BooleanOptionBinding{
        "enforce_classic_limits",
        OptionScope::CampaignSave,
        [](const OptionContext& ctx) {
            return ctx.gameState ? ctx.gameState->isEnforceClassicLimitsEnabled() : true;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.gameState) {
                ctx.gameState->setEnforceClassicLimitsEnabled(val);
            }
        },
        {},
        [](const OptionContext& ctx) {
            if (!ctx.gameState) {
                return true;
            }
            return ctx.gameState->getUnits().size() <= static_cast<size_t>(Colonize::MAX_UNITS) &&
                   ctx.gameState->getColonies().size() <= static_cast<size_t>(Colonize::MAX_COLONIES);
        }
    });

    registerBoolOption(BooleanOptionBinding{
        "allow_river_navigation",
        OptionScope::CampaignSave,
        [](const OptionContext& ctx) {
            return ctx.gameState ? ctx.gameState->isRiverNavigationAllowed() : false;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.gameState) {
                ctx.gameState->setRiverNavigationAllowed(val);
            }
        },
        {},
        {}
    });

    registerBoolOption(BooleanOptionBinding{
        "allow_abandon_fortified_colony",
        OptionScope::CampaignSave,
        [](const OptionContext& ctx) {
            return ctx.gameState ? ctx.gameState->isAbandonFortifiedColonyAllowed() : false;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.gameState) {
                ctx.gameState->setAbandonFortifiedColonyAllowed(val);
            }
        },
        {},
        {}
    });

    registerChoiceOption(ChoiceOptionBinding{
        "foreign_move_sight_radius",
        OptionScope::CampaignSave,
        {},
        [](const OptionContext& ctx, const std::vector<std::string>& choices) {
            const int radius = ctx.gameState ? ctx.gameState->getForeignMoveSightRadius() : 1;
            return nearestTilesChoiceIndex(radius, choices);
        },
        [](OptionContext& ctx, int, const std::string& choiceText) {
            if (ctx.gameState) {
                ctx.gameState->setForeignMoveSightRadius(parseTilesChoice(choiceText, 1));
            }
        },
        {},
        {}
    });

    registerBoolOption(BooleanOptionBinding{
        "smooth_zoom",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) {
            return ctx.clientConfig ? ctx.clientConfig->isSmoothMouseWheelZoomEnabled() : false;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setSmoothMouseWheelZoomEnabled(val);
            }
        },
        {},
        {}
    });

    registerBoolOption(BooleanOptionBinding{
        "windowed_subscreens",
        OptionScope::GlobalConfig,
        [](const OptionContext& ctx) {
            return ctx.clientConfig ? ctx.clientConfig->isWindowedSubScreensEnabled() : false;
        },
        [](OptionContext& ctx, bool val) {
            if (ctx.clientConfig) {
                ctx.clientConfig->setWindowedSubScreensEnabled(val);
            }
        },
        {},
        {}
    });
}

bool OptionRegistry::hasRegisteredOptions(const Dialog& dialog) const {
    for (const auto& opt : dialog.getOptions()) {
        if (!opt.id.empty() && hasOption(opt.id)) {
            return true;
        }
    }
    return false;
}

void OptionRegistry::loadDialogStates(Dialog& dialog, const OptionContext& ctx) const {
    auto& options = dialog.getOptions();
    for (size_t i = 0; i < options.size(); ++i) {
        auto& opt = options[i];
        if (const auto* binding = findOption(opt.id)) {
            if (binding->get) {
                opt.checked = binding->get(ctx);
            }
            continue;
        }
        if (const auto* choiceBinding = findChoiceOption(opt.id)) {
            if (choiceBinding->getChoices) {
                auto dynamicChoices = choiceBinding->getChoices(ctx);
                if (!dynamicChoices.empty()) {
                    opt.choices = std::move(dynamicChoices);
                }
            }
            if (!opt.choices.empty()) {
                const int idx = choiceBinding->getIndex
                    ? choiceBinding->getIndex(ctx, opt.choices)
                    : 0;
                opt.selectedChoiceIndex = std::clamp(
                    idx, 0, static_cast<int>(opt.choices.size()) - 1);
            } else {
                opt.selectedChoiceIndex = 0;
            }
            if (dialog.isDropdownOpen() &&
                dialog.getOpenDropdownIndex() == static_cast<int>(i)) {
                if (opt.choices.empty()) {
                    dialog.closeDropdown();
                } else {
                    dialog.setDropdownHighlightIndex(opt.selectedChoiceIndex);
                }
            }
            continue;
        }
        if (const auto* textBinding = findTextOption(opt.id)) {
            if (textBinding->get) {
                opt.inputText = textBinding->get(ctx);
            }
            if (!textBinding->fileFilters.empty()) {
                opt.fileFilters = textBinding->fileFilters;
            }
        }
    }
    refreshDialogEnabledStates(dialog, ctx);
}

void OptionRegistry::refreshDialogOption(Dialog& dialog,
                                           std::string_view optionId,
                                           const OptionContext& ctx) const {
    const int idx = dialog.findOptionIndexById(optionId);
    if (idx < 0) {
        return;
    }
    auto& options = dialog.getOptions();
    auto& opt = options[static_cast<size_t>(idx)];
    if (const auto* binding = findOption(opt.id)) {
        if (binding->get) {
            opt.checked = binding->get(ctx);
        }
    } else if (const auto* choiceBinding = findChoiceOption(opt.id)) {
        if (choiceBinding->getChoices) {
            auto dynamicChoices = choiceBinding->getChoices(ctx);
            if (!dynamicChoices.empty()) {
                opt.choices = std::move(dynamicChoices);
            }
        }
        if (!opt.choices.empty()) {
            const int choiceIdx = choiceBinding->getIndex
                ? choiceBinding->getIndex(ctx, opt.choices)
                : 0;
            opt.selectedChoiceIndex = std::clamp(
                choiceIdx, 0, static_cast<int>(opt.choices.size()) - 1);
        } else {
            opt.selectedChoiceIndex = 0;
        }
        if (dialog.isDropdownOpen() && dialog.getOpenDropdownIndex() == idx) {
            if (opt.choices.empty()) {
                dialog.closeDropdown();
            } else {
                dialog.setDropdownHighlightIndex(opt.selectedChoiceIndex);
            }
        }
    } else if (const auto* textBinding = findTextOption(opt.id)) {
        if (textBinding->get) {
            opt.inputText = textBinding->get(ctx);
        }
        if (!textBinding->fileFilters.empty()) {
            opt.fileFilters = textBinding->fileFilters;
        }
    }
    refreshDialogEnabledStates(dialog, ctx);
}

void OptionRegistry::refreshDialogEnabledStates(Dialog& dialog, const OptionContext& ctx) const {
    auto& options = dialog.getOptions();
    bool needSelectionAdvance = false;
    for (size_t i = 0; i < options.size(); ++i) {
        auto& opt = options[i];
        const bool wasEnabled = opt.enabled;
        bool enabled = opt.enabled;
        if (const auto* binding = findOption(opt.id)) {
            if (binding->scope == OptionScope::CampaignSave && ctx.gameState == nullptr) {
                enabled = false;
            } else if (binding->isEnabled) {
                enabled = binding->isEnabled(ctx);
            } else {
                enabled = true;
            }
        } else if (const auto* choiceBinding = findChoiceOption(opt.id)) {
            if (choiceBinding->scope == OptionScope::CampaignSave && ctx.gameState == nullptr) {
                enabled = false;
            } else if (choiceBinding->isEnabled) {
                enabled = choiceBinding->isEnabled(ctx);
            } else {
                enabled = true;
            }
        } else if (const auto* textBinding = findTextOption(opt.id)) {
            if (textBinding->scope == OptionScope::CampaignSave && ctx.gameState == nullptr) {
                enabled = false;
            } else if (textBinding->isEnabled) {
                enabled = textBinding->isEnabled(ctx);
            } else {
                enabled = true;
            }
        }
        opt.enabled = enabled;
        if (!wasEnabled && opt.enabled) {
            if (const auto* binding = findOption(opt.id)) {
                if (binding->get) {
                    opt.checked = binding->get(ctx);
                }
            } else if (const auto* choiceBinding = findChoiceOption(opt.id)) {
                if (choiceBinding->getChoices) {
                    auto dynamicChoices = choiceBinding->getChoices(ctx);
                    if (!dynamicChoices.empty()) {
                        opt.choices = std::move(dynamicChoices);
                    }
                }
                if (!opt.choices.empty()) {
                    const int choiceIdx = choiceBinding->getIndex
                        ? choiceBinding->getIndex(ctx, opt.choices)
                        : 0;
                    opt.selectedChoiceIndex = std::clamp(
                        choiceIdx, 0, static_cast<int>(opt.choices.size()) - 1);
                }
            } else if (const auto* textBinding = findTextOption(opt.id)) {
                if (textBinding->get) {
                    opt.inputText = textBinding->get(ctx);
                }
                if (!textBinding->fileFilters.empty()) {
                    opt.fileFilters = textBinding->fileFilters;
                }
            }
        }
        if (!opt.enabled && dialog.isDropdownOpen() &&
            dialog.getOpenDropdownIndex() == static_cast<int>(i)) {
            dialog.closeDropdown();
        }
        if (!opt.enabled && dialog.getSelectedIndex() == static_cast<int>(i)) {
            needSelectionAdvance = true;
        }
    }
    if (needSelectionAdvance) {
        dialog.selectNext();
    }
}

void OptionRegistry::saveDialogStates(const Dialog& dialog,
                                      OptionContext& ctx,
                                      bool* outGlobalConfigChanged) const {
    if (outGlobalConfigChanged) {
        *outGlobalConfigChanged = false;
    }
    for (size_t i = 0; i < dialog.getOptions().size(); ++i) {
        bool globalChanged = false;
        applyDialogOptionToggle(dialog, static_cast<int>(i), ctx, &globalChanged);
        if (globalChanged && outGlobalConfigChanged) {
            *outGlobalConfigChanged = true;
        }
    }
}

bool OptionRegistry::applyDialogOptionToggle(const Dialog& dialog,
                                             int optionIndex,
                                             OptionContext& ctx,
                                             bool* outGlobalConfigChanged) const {
    if (outGlobalConfigChanged) {
        *outGlobalConfigChanged = false;
    }
    if (optionIndex < 0 || optionIndex >= static_cast<int>(dialog.getOptions().size())) {
        return false;
    }
    const auto& opt = dialog.getOptions()[optionIndex];
    if (!opt.enabled) {
        return false;
    }

    if (const auto* binding = findOption(opt.id)) {
        if (!binding->set) {
            return false;
        }
        const bool prev = binding->get ? binding->get(ctx) : !opt.checked;
        const bool changed = (prev != opt.checked);
        if (changed) {
            binding->set(ctx, opt.checked);
            if (binding->scope == OptionScope::GlobalConfig && outGlobalConfigChanged) {
                *outGlobalConfigChanged = true;
            }
            if (binding->onChanged) {
                binding->onChanged(ctx, opt.checked);
            }
        }
        return true;
    }

    if (const auto* choiceBinding = findChoiceOption(opt.id)) {
        if (!choiceBinding->setIndex || opt.choices.empty()) {
            return false;
        }
        const int idx = std::clamp(
            opt.selectedChoiceIndex, 0, static_cast<int>(opt.choices.size()) - 1);
        const int prev = choiceBinding->getIndex
            ? choiceBinding->getIndex(ctx, opt.choices)
            : -1;
        const bool changed = (prev != idx);
        const std::string& choiceText = opt.choices[idx];
        if (changed) {
            choiceBinding->setIndex(ctx, idx, choiceText);
            if (choiceBinding->scope == OptionScope::GlobalConfig && outGlobalConfigChanged) {
                *outGlobalConfigChanged = true;
            }
            if (choiceBinding->onChanged) {
                choiceBinding->onChanged(ctx, idx, choiceText);
            }
        }
        return true;
    }

    if (const auto* textBinding = findTextOption(opt.id)) {
        if (!textBinding->set) {
            return false;
        }
        const std::string prev = textBinding->get ? textBinding->get(ctx) : std::string();
        const bool changed = (prev != opt.inputText);
        if (changed) {
            textBinding->set(ctx, opt.inputText);
            if (textBinding->scope == OptionScope::GlobalConfig && outGlobalConfigChanged) {
                *outGlobalConfigChanged = true;
            }
            if (textBinding->onChanged) {
                textBinding->onChanged(ctx, opt.inputText);
            }
        }
        return true;
    }

    return false;
}

} // namespace Viceroy
