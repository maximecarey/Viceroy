#pragma once

#include <string>
#include <string_view>
#include <vector>
#include <memory>
#include <optional>
#include <functional>
#include <unordered_map>
#include <SDL2/SDL.h>
#include "colonize/ColorCycle.h"
#include "colonize/TextParser.h"
#include "colonize/SaveGame.h"
#include "NativeFileDialog.h"

namespace Viceroy {

/**
 * Represents a dialog option that can be selected.
 */
struct DialogOption {
    std::string id;         // Symbolic identifier from @id=
    std::string action;     // Symbolic action from @action=
    std::string dialog;     // Target dialog name from @dialog=
    std::string text;       // Display text (may include hotkey markers)
    std::string rightText;  // Optional right-aligned text (e.g. yields, help)
    std::optional<SDL_Color> rightTextColor;
    std::string inputText;  // Current input text (for input field options)
    char hotkey = '\0';     // Hotkey character (from ~ marker)
    Colonize::OptionControlType controlType = Colonize::OptionControlType::Default;
    std::vector<std::string> choices;
    std::vector<NativeFileFilter> fileFilters;
    int selectedChoiceIndex = 0;
    bool checked = false;   // For checkbox dialogs
    bool enabled = true;    // Whether this option can be selected
    bool isInputField = false; // True if this option is an input field (all underscores)
    std::optional<Colonize::UnitData> unitIcon;
    bool isActiveUnit = false;
    int unitIndex = -1;

    bool isDropdown() const {
        return controlType == Colonize::OptionControlType::Dropdown;
    }

    bool isTypedInputControl() const {
        return controlType == Colonize::OptionControlType::Input ||
               controlType == Colonize::OptionControlType::DirectoryInput ||
               controlType == Colonize::OptionControlType::FileInput;
    }

    bool isDirectoryInput() const {
        return controlType == Colonize::OptionControlType::DirectoryInput;
    }

    bool isFileInput() const {
        return controlType == Colonize::OptionControlType::FileInput;
    }

    bool isBrowseableInput() const {
        return isDirectoryInput() || isFileInput();
    }

    bool isInputControl() const {
        return isTypedInputControl() || isInputField;
    }

    bool isCheckboxControl(bool dialogDefaultCheckbox) const {
        if (controlType == Colonize::OptionControlType::Dropdown ||
            isTypedInputControl()) {
            return false;
        }
        if (controlType == Colonize::OptionControlType::Checkbox) {
            return true;
        }
        return dialogDefaultCheckbox && !isInputField && !unitIcon.has_value();
    }

    std::string getSelectedChoice() const {
        if (selectedChoiceIndex >= 0 &&
            selectedChoiceIndex < static_cast<int>(choices.size())) {
            return choices[selectedChoiceIndex];
        }
        return "";
    }
};

/**
 * Result of a dialog interaction.
 */
struct DialogResult {
    int selectedOption = -1;              // 0-indexed option, -1 if cancelled
    std::vector<bool> checkboxStates;     // For checkbox dialogs
    std::string inputText;                // For dialogs with text input
    bool cancelled = false;
};

class Dialog;

/**
 * Authentic Colonization Advisor types corresponding to MSS0..MSS5 spritesheets.
 */
enum class AdvisorType {
    None = -1,
    Naval = 0,       // MSS0.SS (Admiral / Naval Advisor)
    Military = 1,    // MSS1.SS (General / Military Advisor)
    Economic = 2,    // MSS2.SS (Merchant / Trade / Foreign Advisor)
    Exploration = 3, // MSS3.SS (Frontiersman / Trapper / Exploration Advisor)
    Religious = 4,   // MSS4.SS (Minister / Priest / Religious Advisor)
    Colony = 5       // MSS5.SS (Colony / Domestic Advisor)
};

AdvisorType parseAdvisorType(std::string_view name);
AdvisorType getAdvisorTypeForDialog(const std::string& dialogName);
std::string getAdvisorAsset(AdvisorType type);
std::string getAdvisorAssetForDialog(const std::string& dialogName);

/**
 * Runtime dialog specification for creating dialogs without a backing text entry.
 */
struct DialogSpec {
    struct Option {
        std::string id;
        std::string action;
        std::string dialog;
        std::string text;
        std::string inputText;
        std::optional<char> hotkey;
        Colonize::OptionControlType controlType = Colonize::OptionControlType::Default;
        std::vector<std::string> choices;
        std::vector<NativeFileFilter> fileFilters;
        int selectedChoiceIndex = 0;
        bool checked = false;
        bool enabled = true;
        bool isInputField = false;
        std::optional<Colonize::UnitData> unitIcon;
        bool isActiveUnit = false;
        int unitIndex = -1;
        std::string rightText;
        std::optional<SDL_Color> rightTextColor;
    };

    std::string name;
    std::string label;
    std::vector<std::string> lines;
    std::vector<Option> options;
    std::optional<int> width;
    std::optional<int> x;
    std::optional<int> y;
    std::optional<int> defaultOption; // 1-indexed, matches text parser semantics
    std::optional<std::string> defaultText;
    bool smallFont = false;
    bool checkbox = false;
    bool compactInputLayout = false;
    bool compactOptionSpacing = false;
    std::string portraitAsset;
    std::optional<Colonize::UnitData> headerUnitIcon;
    int headerUnitNation = 0;
    std::vector<int> sidebarIcons;
    std::unordered_map<std::string, std::string> placeholders;
    std::function<void(Dialog&, int)> optionActivatedCallback;
};

/**
 * Runtime state for a dialog instance.
 * Wraps a TextEntry from the parsed GAME.TXT and adds runtime state.
 */
class Dialog {
public:
    using OptionActivatedCallback = std::function<void(Dialog&, int)>;

    /**
     * Create a dialog from a parsed text entry.
     * @param entry The parsed text entry from TextParser.
     */
    explicit Dialog(const Colonize::TextEntry& entry);

    /**
     * Create a dialog from an in-memory specification.
     * @param spec Programmatic dialog specification.
     */
    explicit Dialog(const DialogSpec& spec);
    
    // Accessors
    const std::string& getName() const { return _name; }
    const std::string& getLabel() const { return _label; }
    
    // Content
    const std::vector<Colonize::FormattedText>& getLines() const { return _lines; }
    std::vector<Colonize::FormattedText> getProcessedLines() const;
    void addLine(const std::string& line) {
        Colonize::FormattedText ft;
        ft.spans.push_back(Colonize::TextSpan{line, false, '\0'});
        _lines.push_back(std::move(ft));
    }
    const std::vector<DialogOption>& getOptions() const { return _options; }
    std::vector<DialogOption>& getOptions() { return _options; }
    void setOptions(const std::vector<DialogOption>& options);
    void setOptions(std::vector<DialogOption>&& options);

    // Symbolic option lookup (@id=...)
    int findOptionIndexById(std::string_view id) const;
    DialogOption* findOptionById(std::string_view id);
    const DialogOption* findOptionById(std::string_view id) const;
    std::string_view getOptionId(int index) const;
    bool isOptionCheckedById(std::string_view id, bool defaultValue = false) const;
    bool setOptionCheckedById(std::string_view id, bool checked);
    int getOptionChoiceIndexById(std::string_view id, int defaultValue = -1) const;
    std::string getOptionChoiceValueById(std::string_view id, std::string_view defaultValue = "") const;
    bool setOptionChoiceIndexById(std::string_view id, int choiceIndex);
    bool setOptionChoiceValueById(std::string_view id, std::string_view choiceValue);
    bool setOptionChoicesById(std::string_view id, std::vector<std::string> choices, int selectedIndex = 0);
    
    // UI Properties
    std::optional<int> getWidth() const { return _width; }
    void setWidth(std::optional<int> width) { _width = width; }
    std::optional<int> getX() const { return _x; }
    void setX(std::optional<int> x) { _x = x; }
    std::optional<int> getY() const { return _y; }
    void setY(std::optional<int> y) { _y = y; }
    bool useSmallFont() const { return _smallFont; }
    void useSmallFont(bool value);
    bool isCheckbox() const { return _isCheckbox; }
    bool isCompactInputLayout() const { return _compactInputLayout; }
    void setCompactInputLayout(bool value) { _compactInputLayout = value; }
    bool useCompactOptionSpacing() const { return _compactOptionSpacing; }
    void setCompactOptionSpacing(bool value) { _compactOptionSpacing = value; }

    // Portrait / Advisor Sprite Sheet
    static constexpr float kKingRingInitialDelaySec =
        240.0f / static_cast<float>(Colonize::ColorCycle::kDosTickRateHz);
    static constexpr float kKingRingFrameDurationSec =
        10.0f / static_cast<float>(Colonize::ColorCycle::kDosTickRateHz);
    static constexpr size_t kKingRingFrameCount = 8;

    static bool isKingPortraitAsset(std::string_view asset);
    static size_t computeKingRingFrame(float elapsedSec,
                                       size_t frameCount = kKingRingFrameCount);

    const std::string& getPortraitAsset() const { return _portraitAsset; }
    void setPortraitAsset(const std::string& asset) {
        if (_portraitAsset != asset) {
            _portraitAsset = asset;
            resetPortraitAnimation();
        }
    }
    AdvisorType getAdvisorType() const { return getAdvisorTypeForDialog(_name); }

    void updatePortraitAnimation(float deltaTime);
    void resetPortraitAnimation();
    bool hasExplicitPortraitAnimation() const { return _portraitAnimExplicit; }
    float getPortraitAnimationElapsed() const { return _portraitAnimElapsed; }
    size_t getPortraitOverlayFrame(size_t frameCount = kKingRingFrameCount) const;
    uint64_t getInstanceId() const { return _instanceId; }

    // Header Unit Icon
    const std::optional<Colonize::UnitData>& getHeaderUnitIcon() const { return _headerUnitIcon; }
    void setHeaderUnitIcon(const std::optional<Colonize::UnitData>& icon, int nation = 0) {
        _headerUnitIcon = icon;
        _headerUnitNation = nation;
    }
    int getHeaderUnitNation() const { return _headerUnitNation; }

    // Left sidebar icons (ICONS.SS sprite indices, rendered in a vertical column)
    const std::vector<int>& getSidebarIcons() const { return _sidebarIcons; }
    void setSidebarIcons(std::vector<int> icons) { _sidebarIcons = std::move(icons); }
    void addSidebarIcon(int spriteIndex) { _sidebarIcons.push_back(spriteIndex); }
    
    // Selection state
    int getSelectedIndex() const { return _selectedIndex; }
    void setSelectedIndex(int index);
    void selectNext();
    void selectPrevious();
    
    // Toggle checkbox state at current selection
    void toggleCurrentCheckbox();

    // Dropdown controls
    bool hasDropdownOptions() const;
    bool hasTypedInputOptions() const;
    bool hasFocusedTextInput() const;
    bool isDropdownOpen() const { return _openDropdownIndex >= 0; }
    int getOpenDropdownIndex() const { return _openDropdownIndex; }
    int getDropdownHighlightIndex() const { return _dropdownHighlightIndex; }
    void openDropdown(int optionIndex);
    void closeDropdown();
    void setDropdownHighlightIndex(int choiceIndex);
    void selectNextDropdownChoice();
    void selectPreviousDropdownChoice();
    bool commitDropdownChoice(int choiceIndex);
    bool cycleDropdownChoice(int optionIndex, int delta);
    
    // Vertical scrolling for long option lists (e.g. Save/Load lists)
    int getScrollOffset() const { return _scrollOffset; }
    int getLastVisibleOptionCount() const { return _lastVisibleOptionCount; }
    int resolveVisibleWindow(int visibleCount) const;
    void scrollOptions(int delta);
    void pageSelect(int direction);
    void selectFirst();
    void selectLast();
    // Check if a hotkey matches an option and select it
    bool handleHotkey(char key);

    // Activate the currently selected option or a specific option
    bool activateSelectedOption();
    bool activateOption(int index);

    // Option activation callback support
    void setOptionActivatedCallback(OptionActivatedCallback callback);
    const OptionActivatedCallback& getOptionActivatedCallback() const { return _optionActivatedCallback; }

    // Keep dialog open on option activation
    bool shouldKeepOpen() const { return _keepOpen; }
    void keepOpen(bool value = true) { _keepOpen = value; }
    
    // Get the current result
    DialogResult getResult() const;
    
    // Input text (for dialogs with text input fields)
    const std::string& getInputText() const { return _inputText; }
    void setInputText(const std::string& text) { _inputText = text; }
    void appendInputChar(char c);
    void backspaceInput();
    
    // Check if dialog has input field (looks for underscores in options or @type=input)
    bool hasInputField() const { return _hasInputField; }
    std::string getOptionInputTextById(std::string_view id,
                                       std::string_view defaultValue = "") const;
    bool setOptionInputTextById(std::string_view id, const std::string& value);
    
    // Format text with placeholder values
    void setPlaceholder(const std::string& placeholder, const std::string& value);
    
private:
    void parseFromEntry(const Colonize::TextEntry& entry);
    void parseFromSpec(const DialogSpec& spec);
    std::string extractHotkeyText(const std::string& text, char& hotkey) const;
    std::string applyPlaceholders(const std::string& text) const;
    
    std::string _name;
    std::string _label;
    uint64_t _instanceId = 0;
    
    // Content
    std::vector<Colonize::FormattedText> _lines;
    std::vector<DialogOption> _options;
    
    // UI Properties
    std::optional<int> _width;
    std::optional<int> _x;
    std::optional<int> _y;
    bool _smallFont = false;
    bool _isCheckbox = false;
    bool _compactInputLayout = false;
    bool _compactOptionSpacing = false;
    std::string _portraitAsset;
    float _portraitAnimElapsed = 0.0f;
    bool _portraitAnimExplicit = false;
    std::optional<Colonize::UnitData> _headerUnitIcon;
    int _headerUnitNation = 0;
    std::vector<int> _sidebarIcons;
    
    // Runtime state
    int _selectedIndex = 0;
    int _openDropdownIndex = -1;
    int _dropdownHighlightIndex = -1;
    mutable int _scrollOffset = 0;
    mutable int _lastVisibleOptionCount = 0;
    mutable bool _ensureSelectionVisiblePending = true;
    std::string _inputText;
    bool _hasInputField = false;
    
    // Placeholder substitutions
    std::unordered_map<std::string, std::string> _placeholders;

    // Runtime callback for option activation
    OptionActivatedCallback _optionActivatedCallback;
    bool _keepOpen = false;
};

/**
 * Manages dialog resources and provides dialog instances.
 */
class DialogManager {
public:
    DialogManager() = default;

    using OptionActivatedCallback = Dialog::OptionActivatedCallback;
    
    /**
     * Load dialogs from a text file (typically GAME.TXT).
     * @param textFile The parsed text file.
     */
    void loadFromTextFile(const Colonize::TextFile& textFile);
    
    /**
     * Load dialogs from a file path (merging companion .EXT if present).
     * @param path Path to the text file.
     * @return True if loaded successfully.
     */
    bool loadFromFile(const std::string& path);

    /**
     * Merge an already-parsed overlay TextFile into existing dialogs.
     */
    void mergeFromTextFile(const Colonize::TextFile& overlay);

    /**
     * Parse an overlay file from disk and merge it into existing dialogs.
     */
    bool mergeFromFile(const std::string& path);
    
    /**
     * Create a dialog instance by name.
     * @param name The dialog entry name (without @).
     * @return A new Dialog instance, or nullptr if not found.
     */
    std::unique_ptr<Dialog> createDialog(const std::string& name) const;

    /**
     * Create a dialog instance from a programmatic specification.
     * @param spec In-memory dialog specification.
     */
    std::unique_ptr<Dialog> createDialog(const DialogSpec& spec) const;

    /**
     * Register a callback that is automatically attached to dialogs created by name.
     * @param name The dialog entry name.
     * @param callback The callback invoked when an option is activated.
     */
    void registerOptionActivatedCallback(const std::string& name, OptionActivatedCallback callback);
    
    /**
     * Check if a dialog exists.
     * @param name The dialog entry name.
     * @return True if the dialog exists.
     */
    bool hasDialog(const std::string& name) const;
    
    /**
     * Get raw TextEntry for an entry name.
     */
    const Colonize::TextEntry* getEntry(const std::string& name) const {
        return _textFile.getEntry(name);
    }

    /**
     * Get all available dialog names.
     */
    std::vector<std::string> getDialogNames() const;

private:
    Colonize::TextFile _textFile;
    std::unordered_map<std::string, OptionActivatedCallback> _optionActivatedCallbacks;
};

} // namespace Viceroy
