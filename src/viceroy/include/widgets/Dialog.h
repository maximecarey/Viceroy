#pragma once

#include <string>
#include <vector>
#include <memory>
#include <optional>
#include <functional>
#include <unordered_map>
#include <SDL2/SDL.h>
#include "colonize/TextParser.h"
#include "colonize/SaveGame.h"

namespace Viceroy {

/**
 * Represents a dialog option that can be selected.
 */
struct DialogOption {
    std::string text;       // Display text (may include hotkey markers)
    std::string rightText;  // Optional right-aligned text (e.g. yields, help)
    std::optional<SDL_Color> rightTextColor;
    std::string inputText;  // Current input text (for input field options)
    char hotkey = '\0';     // Hotkey character (from ~ marker)
    bool checked = false;   // For checkbox dialogs
    bool enabled = true;    // Whether this option can be selected
    bool isInputField = false; // True if this option is an input field (all underscores)
    std::optional<Colonize::UnitData> unitIcon;
    bool isActiveUnit = false;
    int unitIndex = -1;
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

AdvisorType getAdvisorTypeForDialog(const std::string& dialogName);
std::string getAdvisorAsset(AdvisorType type);
std::string getAdvisorAssetForDialog(const std::string& dialogName);

/**
 * Runtime dialog specification for creating dialogs without a backing text entry.
 */
struct DialogSpec {
    struct Option {
        std::string text;
        std::string inputText;
        std::optional<char> hotkey;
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
    const std::string& getPortraitAsset() const { return _portraitAsset; }
    void setPortraitAsset(const std::string& asset) { _portraitAsset = asset; }
    AdvisorType getAdvisorType() const { return getAdvisorTypeForDialog(_name); }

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
    
    // Check if dialog has input field (looks for underscores in options)
    bool hasInputField() const { return _hasInputField; }
    
    // Format text with placeholder values
    void setPlaceholder(const std::string& placeholder, const std::string& value);
    
private:
    void parseFromEntry(const Colonize::TextEntry& entry);
    void parseFromSpec(const DialogSpec& spec);
    std::string extractHotkeyText(const std::string& text, char& hotkey) const;
    std::string applyPlaceholders(const std::string& text) const;
    
    std::string _name;
    std::string _label;
    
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
    std::optional<Colonize::UnitData> _headerUnitIcon;
    int _headerUnitNation = 0;
    std::vector<int> _sidebarIcons;
    
    // Runtime state
    int _selectedIndex = 0;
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
     * Load dialogs from a file path.
     * @param path Path to the text file.
     * @return True if loaded successfully.
     */
    bool loadFromFile(const std::string& path);
    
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
