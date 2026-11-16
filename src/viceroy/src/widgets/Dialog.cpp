#include "Dialog.h"
#include <algorithm>
#include <cctype>
#include <iostream>

namespace Viceroy {

// ============================================================================
// Authentic Colonization Advisor Association Table
// ============================================================================

AdvisorType getAdvisorTypeForDialog(const std::string& dialogName) {
    if (dialogName.empty()) {
        return AdvisorType::None;
    }
    std::string key = dialogName;
    if (key.front() == '@') {
        key.erase(0, 1);
    }

    static const std::unordered_map<std::string, AdvisorType> kDialogAdvisorMap = {
        // 0: Religious Advisor (MSS0.SS - Minister / Priest)
        {"SAILHOME", AdvisorType::Religious},
        {"SHIPCOMBAT", AdvisorType::Religious},
        {"SHIPLAKE", AdvisorType::Religious},
        {"LANDFIRST", AdvisorType::Religious},
        {"SEACOLONY", AdvisorType::Religious},
        {"DISBANDSHIP", AdvisorType::Religious},
        {"ROUTELOOP", AdvisorType::Religious},
        {"REFIT", AdvisorType::Religious},
        {"SEIZURE", AdvisorType::Religious},
        {"SEIZURESEA", AdvisorType::Religious},
        {"CARGOCAPTURE", AdvisorType::Religious},
        {"SHIPDAMAGE", AdvisorType::Religious},
        {"SHIPSUNK", AdvisorType::Religious},
        {"SHIPRUN", AdvisorType::Religious},
        {"SHIPSLOW", AdvisorType::Religious},
        {"EVASIVE", AdvisorType::Religious},
        {"FORTFIRE", AdvisorType::Religious},
        {"TRADENONE", AdvisorType::Religious},
        {"VANISH", AdvisorType::Religious},
        {"TUTORIAL1", AdvisorType::Religious},
        {"TUTORIAL2", AdvisorType::Religious},
        {"TUTORIAL5", AdvisorType::Religious},
        {"TUTORIAL6", AdvisorType::Religious},
        {"TUTORIAL11", AdvisorType::Religious},

        // 1: Economic / Trade Advisor (MSS1.SS - Merchant / Trade Advisor)
        {"TEAPARTY", AdvisorType::Economic},
        {"INDEPENDENCE", AdvisorType::Economic},
        {"KINGBUY", AdvisorType::Economic},
        {"KINGMOBILIZE", AdvisorType::Economic},
        {"MOBILIZE", AdvisorType::Economic},
        {"MOBILIZE2", AdvisorType::Economic},
        {"CANTMOBILIZE", AdvisorType::Economic},
        {"MERCENARIES", AdvisorType::Economic},
        {"MERCS", AdvisorType::Economic},
        {"REBELUP", AdvisorType::Economic},
        {"REBELUP50", AdvisorType::Economic},
        {"REBELDOWN", AdvisorType::Economic},
        {"ALREADYREVOLUTION", AdvisorType::Economic},
        {"TOOTORY", AdvisorType::Economic},
        {"DECLARE", AdvisorType::Economic},
        {"CANNOTATTACK", AdvisorType::Economic},
        {"WHACKINDIANS", AdvisorType::Economic},
        {"HAVETREATY", AdvisorType::Economic},
        {"CANCELPEACE", AdvisorType::Economic},
        {"SNEAK", AdvisorType::Economic},
        {"AMBUSHHINT", AdvisorType::Economic},
        {"CONSIDER", AdvisorType::Economic},
        {"SEIZURELAND", AdvisorType::Economic},
        {"TORYUPRISING", AdvisorType::Economic},
        {"INVASION", AdvisorType::Economic},
        {"INTERVENE", AdvisorType::Economic},
        {"INTERVENTION", AdvisorType::Economic},
        {"FRIEND", AdvisorType::Economic},
        {"DEMOTE", AdvisorType::Economic},
        {"ARTILLERY", AdvisorType::Economic},
        {"ARTILLERY2", AdvisorType::Economic},
        {"LOOT", AdvisorType::Economic},
        {"LOOT2", AdvisorType::Economic},
        {"LOOTCAPTURE", AdvisorType::Economic},
        {"WAGONCAPTURE", AdvisorType::Economic},
        {"COLONISTCAPTURE", AdvisorType::Economic},
        {"COLONISTCAPTURE2", AdvisorType::Economic},
        {"INDIANBURN", AdvisorType::Economic},
        {"INDIANSURPRISE", AdvisorType::Economic},
        {"INDIANWARFARE", AdvisorType::Economic},
        {"INDIANLOSE", AdvisorType::Economic},
        {"INDIANSLAVES", AdvisorType::Economic},
        {"INDIANWINCOLONY", AdvisorType::Economic},
        {"INDIANBURNCOLONY", AdvisorType::Economic},
        {"CAPTURED", AdvisorType::Economic},
        {"CAPTURED3", AdvisorType::Economic},
        {"BURNED", AdvisorType::Economic},
        {"BURNED2", AdvisorType::Economic},
        {"EUROPEWIN", AdvisorType::Economic},
        {"EUROPELOSE", AdvisorType::Economic},
        {"HOWTOWIN", AdvisorType::Economic},
        {"VALOR", AdvisorType::Economic},
        {"VETERAN", AdvisorType::Economic},
        {"CONTINENTAL", AdvisorType::Economic},
        {"NOMAYORSDURINGREV", AdvisorType::Economic},
        {"NOCOLONIESEITHER", AdvisorType::Economic},
        {"FOREIGNNOTAVAIL", AdvisorType::Economic},
        {"TUTORIAL7", AdvisorType::Economic},
        {"TUTORIAL14", AdvisorType::Economic},

        // 2: Political / Immigration / Court Advisor (MSS2.SS - Court Advisor in Beret)
        {"RECRUIT", AdvisorType::Political},
        {"PURCHASE", AdvisorType::Political},
        {"SUCCESSION", AdvisorType::Political},
        {"DECLAREWAR", AdvisorType::Political},
        {"SIGNTREATY", AdvisorType::Political},
        {"CANCELTREATY", AdvisorType::Political},
        {"PRICEUP", AdvisorType::Political},
        {"PRICEDOWN", AdvisorType::Political},
        {"SOMEBOYCOTT", AdvisorType::Political},
        {"KISSUP", AdvisorType::Political},
        {"KISSSORRY", AdvisorType::Political},
        {"REALLYBUY", AdvisorType::Political},
        {"LOOTCASH", AdvisorType::Political},
        {"LOOTFOREIGN", AdvisorType::Political},
        {"CASHTREASURE", AdvisorType::Political},
        {"KINGGALLEON2", AdvisorType::Political},
        {"KINGGALLEON3", AdvisorType::Political},
        {"BURNED3", AdvisorType::Political},
        {"CAPTURED2", AdvisorType::Political},
        {"OTHERMIGHT", AdvisorType::Political},
        {"OTHERLESS", AdvisorType::Political},
        {"WHICHFREEDOM", AdvisorType::Political},
        {"FREEDOM", AdvisorType::Political},

        // 3: Exploration Advisor (MSS3.SS - Frontiersman / Trapper)
        {"LANDHO", AdvisorType::Exploration},
        {"LANDFALL", AdvisorType::Exploration},
        {"LANDFALL2", AdvisorType::Exploration},
        {"NOPLOW", AdvisorType::Exploration},
        {"NOROAD", AdvisorType::Exploration},
        {"NOPORT", AdvisorType::Exploration},
        {"TOOMOUNTAIN", AdvisorType::Exploration},
        {"TOONEARBUILD", AdvisorType::Exploration},
        {"USEDUPTOOLS", AdvisorType::Exploration},
        {"EXTINCT", AdvisorType::Exploration},
        {"KILLWAGONS", AdvisorType::Exploration},
        {"WELLSEASONED", AdvisorType::Exploration},
        {"SCOUTCOLONY", AdvisorType::Exploration},
        {"LOSTOURSCOUTS", AdvisorType::Exploration},
        {"LOSTTHEIRSCOUTS", AdvisorType::Exploration},
        {"SCREWED", AdvisorType::Exploration},
        {"RAIDWREAK", AdvisorType::Exploration},
        {"INDIANWINCOLONY2", AdvisorType::Exploration},
        {"INDIANBURNCOLONY2", AdvisorType::Exploration},
        {"LOSTCITY0", AdvisorType::Exploration},
        {"LOSTCITY1", AdvisorType::Exploration},
        {"LOSTCITY2", AdvisorType::Exploration},
        {"LOSTCITY3", AdvisorType::Exploration},
        {"LOSTCITY4", AdvisorType::Exploration},
        {"LOSTCITY5", AdvisorType::Exploration},
        {"LOSTCITY6", AdvisorType::Exploration},
        {"LOSTCITY7", AdvisorType::Exploration},
        {"LOSTCITY8", AdvisorType::Exploration},
        {"LOSTCITY9", AdvisorType::Exploration},
        {"BURIAL1", AdvisorType::Exploration},
        {"BURIAL2", AdvisorType::Exploration},
        {"BURIAL3", AdvisorType::Exploration},
        {"TUTORIAL3", AdvisorType::Exploration},
        {"TUTORIAL9", AdvisorType::Exploration},
        {"TUTORIAL10", AdvisorType::Exploration},
        {"TUTORIAL13", AdvisorType::Exploration},
        {"TUTNOLUMBER", AdvisorType::Exploration},
        {"TUTNOSPACES", AdvisorType::Exploration},

        // 4: Military Advisor (MSS4.SS - General / Armor)
        {"UNREST", AdvisorType::Military},
        {"DEADCONVERTS", AdvisorType::Military},
        {"HERESY0", AdvisorType::Military},
        {"HERESY1", AdvisorType::Military},
        {"NEWCOLONIST", AdvisorType::Military},
        {"TUTORIAL19", AdvisorType::Military},

        // 5: Indian Affairs Advisor (MSS5.SS - Indian Affairs Advisor)
        {"CLEARCUT", AdvisorType::IndianAffairs},
        {"WAREHOUSEFULL", AdvisorType::IndianAffairs},
        {"KEEPSTOCKADE", AdvisorType::IndianAffairs},
        {"LOBOTOMIZE", AdvisorType::IndianAffairs},
        {"BUYME0", AdvisorType::IndianAffairs},
        {"BUYME1", AdvisorType::IndianAffairs},
        {"RAIDSTORES", AdvisorType::IndianAffairs},
        {"RAIDBURN", AdvisorType::IndianAffairs},
        {"RAIDSHIP", AdvisorType::IndianAffairs},
        {"RAIDGOLD", AdvisorType::IndianAffairs},
        {"RAIDNOTHING", AdvisorType::IndianAffairs},
        {"TOONEAR", AdvisorType::IndianAffairs},
        {"NOTEACHER", AdvisorType::IndianAffairs},
        {"NEEDCOLLEGE", AdvisorType::IndianAffairs},
        {"NEEDUNIVERSITY", AdvisorType::IndianAffairs},
        {"FULL", AdvisorType::IndianAffairs},
        {"GRADUATE", AdvisorType::IndianAffairs},
        {"ASSEMBLY", AdvisorType::IndianAffairs},
        {"MEETINGHALL", AdvisorType::IndianAffairs},
        {"TOWNHALL", AdvisorType::IndianAffairs},
        {"SCHOOL1", AdvisorType::IndianAffairs},
        {"COLLEGE2", AdvisorType::IndianAffairs},
        {"TUTORIAL4", AdvisorType::IndianAffairs},
        {"TUTORIAL8", AdvisorType::IndianAffairs},
        {"TUTORIAL12", AdvisorType::IndianAffairs},
        {"TUTORIAL15", AdvisorType::IndianAffairs},
    };

    auto it = kDialogAdvisorMap.find(key);
    if (it != kDialogAdvisorMap.end()) {
        return it->second;
    }
    return AdvisorType::None;
}

std::string getAdvisorAsset(AdvisorType type) {
    switch (type) {
        case AdvisorType::Religious:     return "MSS0.SS";
        case AdvisorType::Economic:      return "MSS1.SS";
        case AdvisorType::Political:     return "MSS2.SS";
        case AdvisorType::Exploration:   return "MSS3.SS";
        case AdvisorType::Military:      return "MSS4.SS";
        case AdvisorType::IndianAffairs: return "MSS5.SS";
        default:                         return "";
    }
}

std::string getAdvisorAssetForDialog(const std::string& dialogName) {
    AdvisorType type = getAdvisorTypeForDialog(dialogName);
    return getAdvisorAsset(type);
}

// ============================================================================
// Dialog implementation
// ============================================================================

Dialog::Dialog(const Colonize::TextEntry& entry) {
    parseFromEntry(entry);
}

Dialog::Dialog(const DialogSpec& spec) {
    parseFromSpec(spec);
}

void Dialog::parseFromEntry(const Colonize::TextEntry& entry) {
    _name = entry.name;
    _label = entry.label;
    
    // Copy UI properties
    _width = entry.ui.width;
    _x = entry.ui.x;
    _y = entry.ui.y;
    _smallFont = entry.ui.smallFont;
    _isCheckbox = entry.ui.checkbox;
    
    // Automatic advisor portrait lookup from authentic game table
    _portraitAsset = getAdvisorAssetForDialog(_name);
    
    // Copy content lines
    _lines = entry.lines;
    
    // Parse options
    for (const auto& optText : entry.options) {
        DialogOption opt;
        opt.text = extractHotkeyText(optText.text.getFormattedText(), opt.hotkey);
        
        // Check if this is an input field (contains underscores or ends with :)
        if (optText.rawText.find("______") != std::string::npos ||
            optText.rawText == "Name:" ||
            (!optText.rawText.empty() && optText.rawText.back() == ':')) {
            _hasInputField = true;
            opt.isInputField = true;
        }
        
        _options.push_back(opt);
    }
    
    // Set default selection
    if (entry.ui.defaultOption.has_value()) {
        // Default is 1-indexed in the file
        _selectedIndex = entry.ui.defaultOption.value() - 1;
        if (_selectedIndex < 0) _selectedIndex = 0;
        if (_selectedIndex >= static_cast<int>(_options.size())) {
            _selectedIndex = static_cast<int>(_options.size()) - 1;
        }
    }
    
    // Ensure selected option is enabled
    if (_selectedIndex >= 0 && _selectedIndex < static_cast<int>(_options.size()) && !_options[_selectedIndex].enabled) {
        int firstEnabled = -1;
        for (size_t i = 0; i < _options.size(); ++i) {
            if (_options[i].enabled) {
                firstEnabled = static_cast<int>(i);
                break;
            }
        }
        _selectedIndex = firstEnabled;
    }
    
    // Set default input text if provided
    if (entry.ui.defaultText.has_value()) {
        _inputText = entry.ui.defaultText.value();
    }

    if (_name == "LEADERNAME" || _name == "COLONY" || _name == "RENAMECOLONY" || _name == "LANDHO" || _name == "HOWMUCH1" || _name == "HOWMUCH2") {
        _compactInputLayout = true;
        _hasInputField = true;
    }
}

void Dialog::parseFromSpec(const DialogSpec& spec) {
    _name = spec.name;
    _label = spec.label;
    _width = spec.width;
    _x = spec.x;
    _y = spec.y;
    _smallFont = spec.smallFont;
    _isCheckbox = spec.checkbox;
    _compactInputLayout = spec.compactInputLayout || (spec.name == "LEADERNAME") || (spec.name == "COLONY") || (spec.name == "RENAMECOLONY") || (spec.name == "LANDHO") || (spec.name == "HOWMUCH1") || (spec.name == "HOWMUCH2");
    _compactOptionSpacing = spec.compactOptionSpacing;
    _portraitAsset = spec.portraitAsset.empty() ? getAdvisorAssetForDialog(spec.name) : spec.portraitAsset;
    _headerUnitIcon = spec.headerUnitIcon;
    _headerUnitNation = spec.headerUnitNation;
    _placeholders = spec.placeholders;

    _lines.clear();
    _options.clear();
    _inputText.clear();
    _hasInputField = false;

    _lines.reserve(spec.lines.size());
    for (const auto& line : spec.lines) {
        _lines.push_back(Colonize::TextParser::parseFormattedLine(line));
    }

    _options.reserve(spec.options.size());
    for (const auto& optSpec : spec.options) {
        DialogOption opt;
        char parsedHotkey = '\0';
        opt.text = extractHotkeyText(optSpec.text, parsedHotkey);
        opt.rightText = optSpec.rightText;
        opt.rightTextColor = optSpec.rightTextColor;
        opt.inputText = optSpec.inputText;
        opt.checked = optSpec.checked;
        opt.enabled = optSpec.enabled;
        opt.isInputField = optSpec.isInputField || optSpec.text == "Name:" || (!optSpec.text.empty() && optSpec.text.back() == ':');
        if (opt.isInputField) {
            _hasInputField = true;
        }
        opt.hotkey = optSpec.hotkey.has_value() 
            ? static_cast<char>(std::tolower(static_cast<unsigned char>(*optSpec.hotkey))) 
            : parsedHotkey;

        opt.unitIcon = optSpec.unitIcon;
        opt.isActiveUnit = optSpec.isActiveUnit;
        opt.unitIndex = optSpec.unitIndex;

        if (opt.isInputField) {
            _hasInputField = true;
        }

        _options.push_back(std::move(opt));
    }

    for (const auto& [placeholder, value] : spec.placeholders) {
        setPlaceholder(placeholder, value);
    }

    if (spec.defaultOption.has_value()) {
        _selectedIndex = *spec.defaultOption - 1;
        if (_selectedIndex < 0) _selectedIndex = 0;
        if (_selectedIndex >= static_cast<int>(_options.size())) {
            _selectedIndex = static_cast<int>(_options.size()) - 1;
        }
    } else if (_options.empty()) {
        _selectedIndex = -1;
    } else {
        _selectedIndex = 0;
    }

    // Ensure selected option is enabled
    if (_selectedIndex >= 0 && _selectedIndex < static_cast<int>(_options.size()) && !_options[_selectedIndex].enabled) {
        int firstEnabled = -1;
        for (size_t i = 0; i < _options.size(); ++i) {
            if (_options[i].enabled) {
                firstEnabled = static_cast<int>(i);
                break;
            }
        }
        _selectedIndex = firstEnabled;
    }

    if (spec.defaultText.has_value()) {
        _inputText = *spec.defaultText;
    }

    if (spec.optionActivatedCallback) {
        _optionActivatedCallback = spec.optionActivatedCallback;
    }
}

std::string Dialog::extractHotkeyText(const std::string& text, char& hotkey) const {
    hotkey = '\0';
    std::string result;
    result.reserve(text.size());
    
    for (size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '~' && i + 1 < text.size()) {
            hotkey = static_cast<char>(std::tolower(static_cast<unsigned char>(text[i + 1])));
        }

        result += text[i];

        if (text[i] == '~' && i + 1 < text.size()) {
            ++i;
            result += text[i];
        }
    }
    
    return result;
}

void Dialog::setSelectedIndex(int index) {
    if (_options.empty() || index < 0 || index >= static_cast<int>(_options.size())) {
        _selectedIndex = -1;
        return;
    }
    if (!_options[index].enabled) {
        return;
    }
    _selectedIndex = index;
}

void Dialog::selectNext() {
    if (_options.empty()) {
        return;
    }
    
    int size = static_cast<int>(_options.size());
    int cur = (_selectedIndex < 0) ? -1 : _selectedIndex;
    for (int step = 1; step <= size; ++step) {
        int idx = (cur + step) % size;
        if (_options[idx].enabled) {
            setSelectedIndex(idx);
            return;
        }
    }
}

void Dialog::selectPrevious() {
    if (_options.empty()) {
        return;
    }
    
    int size = static_cast<int>(_options.size());
    int cur = (_selectedIndex < 0) ? size : _selectedIndex;
    for (int step = 1; step <= size; ++step) {
        int idx = (cur - step + size) % size;
        if (_options[idx].enabled) {
            setSelectedIndex(idx);
            return;
        }
    }
}

void Dialog::setOptions(const std::vector<DialogOption>& options) {
    _options = options;
    _selectedIndex = 0;
}

void Dialog::setOptions(std::vector<DialogOption>&& options) {
    _options = std::move(options);
    _selectedIndex = 0;
}

void Dialog::toggleCurrentCheckbox() {
    if (!_isCheckbox || _options.empty()) return;
    if (_selectedIndex >= 0 && _selectedIndex < static_cast<int>(_options.size())) {
        _options[_selectedIndex].checked = !_options[_selectedIndex].checked;
    }
}

bool Dialog::handleHotkey(char key) {
    char lowerKey = static_cast<char>(std::tolower(static_cast<unsigned char>(key)));
    
    for (size_t i = 0; i < _options.size(); ++i) {
        if (_options[i].enabled && _options[i].hotkey == lowerKey) {
            _selectedIndex = static_cast<int>(i);
            if (_isCheckbox) {
                toggleCurrentCheckbox();
            }
            return true;
        }
    }
    return false;
}

bool Dialog::activateSelectedOption() {
    return activateOption(_selectedIndex);
}

bool Dialog::activateOption(int index) {
    if (index < 0 || index >= static_cast<int>(_options.size())) {
        return false;
    }

    if (!_options[index].enabled) {
        return false;
    }

    setSelectedIndex(index);

    if (_isCheckbox) {
        toggleCurrentCheckbox();
    }

    _keepOpen = false;

    if (_optionActivatedCallback) {
        _optionActivatedCallback(*this, _selectedIndex);
    }

    return true;
}

void Dialog::useSmallFont(bool value) {
    this->_smallFont = value;
}

void Dialog::setOptionActivatedCallback(OptionActivatedCallback callback) {
    _optionActivatedCallback = std::move(callback);
}

DialogResult Dialog::getResult() const {
    DialogResult result;
    result.selectedOption = _selectedIndex;
    result.inputText = _inputText;
    
    if (_isCheckbox) {
        for (const auto& opt : _options) {
            result.checkboxStates.push_back(opt.checked);
        }
    }
    
    return result;
}

void Dialog::appendInputChar(char c) {
    if (_hasInputField && std::isprint(static_cast<unsigned char>(c))) {
        _inputText += c;
    }
}

void Dialog::backspaceInput() {
    if (_hasInputField && !_inputText.empty()) {
        _inputText.pop_back();
    }
}

void Dialog::setPlaceholder(const std::string& placeholder, const std::string& value) {
    _placeholders[placeholder] = value;

    // Also update any options containing this placeholder or braced variant
    const std::vector<std::string> patterns = {
        "{" + placeholder + "$}",
        "{" + placeholder + "}",
        placeholder + "$",
        placeholder
    };

    for (auto& opt : _options) {
        for (const auto& pattern : patterns) {
            size_t pos = 0;
            while ((pos = opt.text.find(pattern, pos)) != std::string::npos) {
                opt.text.replace(pos, pattern.length(), value);
                pos += value.length();
            }
        }
    }
}

std::string Dialog::applyPlaceholders(const std::string& text) const {
    if (_placeholders.empty()) {
        return text;
    }
    
    std::string result = text;
    for (const auto& [placeholder, value] : _placeholders) {
        const std::vector<std::string> patterns = {
            "{" + placeholder + "$}",
            "{" + placeholder + "}",
            placeholder + "$",
            placeholder
        };
        for (const auto& pattern : patterns) {
            size_t pos = 0;
            while ((pos = result.find(pattern, pos)) != std::string::npos) {
                result.replace(pos, pattern.length(), value);
                pos += value.length();
            }
        }
    }

    // Clean up consecutive spaces or leading space inside bracketed phrases if placeholder was empty
    size_t dblSpace = 0;
    while ((dblSpace = result.find("  ")) != std::string::npos) {
        result.replace(dblSpace, 2, " ");
    }
    if (result.rfind(" ", 0) == 0 && !text.empty() && text[0] != ' ') {
        result.erase(0, 1);
    }

    return result;
}

std::vector<Colonize::FormattedText> Dialog::getProcessedLines() const {
    if (_placeholders.empty()) {
        return _lines;
    }
    
    std::vector<Colonize::FormattedText> processed;
    processed.reserve(_lines.size());
    
    for (const auto& line : _lines) {
        Colonize::FormattedText processedLine;
        processedLine.centered = line.centered;
        processedLine.underscore = line.underscore;
        processedLine.newParagraph = line.newParagraph;
        
        for (const auto& span : line.spans) {
            Colonize::TextSpan processedSpan;
            processedSpan.text = applyPlaceholders(span.text);
            processedSpan.emphasized = span.emphasized;
            processedLine.spans.push_back(processedSpan);
        }
        
        processed.push_back(processedLine);
    }
    
    return processed;
}

// ============================================================================
// DialogManager implementation
// ============================================================================

void DialogManager::loadFromTextFile(const Colonize::TextFile& textFile) {
    _textFile = textFile;
}

bool DialogManager::loadFromFile(const std::string& path) {
    Colonize::TextParser parser;
    _textFile = parser.parseFile(path);
    return !_textFile.getEntries().empty();
}

std::unique_ptr<Dialog> DialogManager::createDialog(const std::string& name) const {
    const auto* entry = _textFile.getEntry(name);
    if (!entry) {
        std::cerr << "Dialog entry '" << name << "' not found in text file." << std::endl;
        return nullptr;
    }

    auto dialog = std::make_unique<Dialog>(*entry);
    auto callbackIt = _optionActivatedCallbacks.find(name);
    if (callbackIt != _optionActivatedCallbacks.end()) {
        dialog->setOptionActivatedCallback(callbackIt->second);
    }

    return dialog;
}

std::unique_ptr<Dialog> DialogManager::createDialog(const DialogSpec& spec) const {
    auto dialog = std::make_unique<Dialog>(spec);

    if (spec.optionActivatedCallback) {
        dialog->setOptionActivatedCallback(spec.optionActivatedCallback);
        return dialog;
    }

    if (!spec.name.empty()) {
        auto callbackIt = _optionActivatedCallbacks.find(spec.name);
        if (callbackIt != _optionActivatedCallbacks.end()) {
            dialog->setOptionActivatedCallback(callbackIt->second);
        }
    }

    return dialog;
}

void DialogManager::registerOptionActivatedCallback(const std::string& name,
                                                   OptionActivatedCallback callback) {
    if (callback) {
        _optionActivatedCallbacks[name] = std::move(callback);
    } else {
        _optionActivatedCallbacks.erase(name);
    }
}

bool DialogManager::hasDialog(const std::string& name) const {
    return _textFile.hasEntry(name);
}

std::vector<std::string> DialogManager::getDialogNames() const {
    return _textFile.getEntryNames();
}

} // namespace Viceroy
