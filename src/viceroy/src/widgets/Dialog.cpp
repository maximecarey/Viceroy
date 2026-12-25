#include "Dialog.h"
#include <algorithm>
#include <atomic>
#include <cctype>
#include <iostream>
#include <unordered_set>

namespace Viceroy {

// ============================================================================
// Authentic Colonization Advisor Association Table
// ============================================================================

AdvisorType getAdvisorTypeForDialog(const std::string &dialogName) {
  if (dialogName.empty()) {
    return AdvisorType::None;
  }
  std::string key = dialogName;
  if (key.front() == '@') {
    key.erase(0, 1);
  }

    static const std::unordered_map<std::string, AdvisorType> kDialogAdvisorMap = {
        // 0: Naval Advisor (MSS0.SS - Admiral / Maritime Operations)
        {"SAILHOME", AdvisorType::Naval},
        {"SAILAWAY", AdvisorType::Naval},
        {"SHIPCOMBAT", AdvisorType::Naval},
        {"SHIPLAKE", AdvisorType::Naval},
        {"LANDFIRST", AdvisorType::Naval},
        {"SEACOLONY", AdvisorType::Naval},
        {"DISBANDSHIP", AdvisorType::Naval},
        {"ROUTELOOP", AdvisorType::Naval},
        {"REFIT", AdvisorType::Naval},
        {"SEIZURE", AdvisorType::Naval},
        {"SEIZURESEA", AdvisorType::Naval},
        {"CARGOCAPTURE", AdvisorType::Naval},
        {"SHIPDAMAGE", AdvisorType::Naval},
        {"SHIPSUNK", AdvisorType::Naval},
        {"SHIPRUN", AdvisorType::Naval},
        {"SHIPSLOW", AdvisorType::Naval},
        {"EVASIVE", AdvisorType::Naval},
        {"FORTFIRE", AdvisorType::Naval},
        {"TRADENONE", AdvisorType::Naval},
        {"TRADENONE2", AdvisorType::Naval},
        {"OVERBOARD", AdvisorType::Naval},
        {"TUTORIAL1", AdvisorType::Naval},
        {"TUTORIAL2", AdvisorType::Naval},
        {"TUTORIAL5", AdvisorType::Naval},
        {"TUTORIAL6", AdvisorType::Naval},
        {"TUTORIAL11", AdvisorType::Naval},

        // 1: Military Advisor (MSS1.SS - General / Warfare & Revolution)
        {"TEAPARTY", AdvisorType::Military},
        {"INDEPENDENCE", AdvisorType::Military},
        {"KINGBUY", AdvisorType::Military},
        {"KINGMOBILIZE", AdvisorType::Military},
        {"MOBILIZE", AdvisorType::Military},
        {"MOBILIZE2", AdvisorType::Military},
        {"CANTMOBILIZE", AdvisorType::Military},
        {"MERCENARIES", AdvisorType::Military},
        {"MERCS", AdvisorType::Military},
        {"REBELUP", AdvisorType::Military},
        {"REBELUP50", AdvisorType::Military},
        {"REBELDOWN", AdvisorType::Military},
        {"REBELMAJORITY", AdvisorType::Military},
        {"REBELUNANIMOUS", AdvisorType::Military},
        {"ALREADYREVOLUTION", AdvisorType::Military},
        {"TOOTORY", AdvisorType::Military},
        {"DECLARE", AdvisorType::Military},
        {"CANNOTATTACK", AdvisorType::Military},
        {"WHACKINDIANS", AdvisorType::Military},
        {"HAVETREATY", AdvisorType::Military},
        {"CANCELPEACE", AdvisorType::Economic},
        {"SNEAK", AdvisorType::Military},
        {"AMBUSHHINT", AdvisorType::Military},
        {"CONSIDER", AdvisorType::Military},
        {"SEIZURELAND", AdvisorType::Military},
        {"TORYUPRISING", AdvisorType::Military},
        {"INVASION", AdvisorType::Military},
        {"INTERVENE", AdvisorType::Military},
        {"INTERVENTION", AdvisorType::Military},
        {"FRIEND", AdvisorType::Military},
        {"DEMOTE", AdvisorType::Military},
        {"ARTILLERY", AdvisorType::Military},
        {"ARTILLERY2", AdvisorType::Military},
        {"LOOT", AdvisorType::Military},
        {"LOOT2", AdvisorType::Military},
        {"LOOTCAPTURE", AdvisorType::Military},
        {"WAGONCAPTURE", AdvisorType::Military},
        {"COLONISTCAPTURE", AdvisorType::Military},
        {"COLONISTCAPTURE2", AdvisorType::Military},
        {"INDIANSURPRISE", AdvisorType::Military},
        {"INDIANWARFARE", AdvisorType::Military},
        {"INDIANLOSE", AdvisorType::Military},
        {"INDIANSLAVES", AdvisorType::Military},
        {"INDIANWINCOLONY", AdvisorType::Military},
        {"INDIANBURNCOLONY", AdvisorType::Military},
        {"CAPTURED", AdvisorType::Military},
        {"CAPTURED3", AdvisorType::Military},
        {"BURNED", AdvisorType::Military},
        {"BURNED2", AdvisorType::Military},
        {"EUROPEWIN", AdvisorType::Military},
        {"EUROPELOSE", AdvisorType::Military},
        {"HOWTOWIN", AdvisorType::Military},
        {"VALOR", AdvisorType::Military},
        {"VETERAN", AdvisorType::Military},
        {"CONTINENTAL", AdvisorType::Military},
        {"NOMAYORSDURINGREV", AdvisorType::Military},
        {"NOWARSDURINGREV", AdvisorType::Military},
        {"NOCOLONIESEITHER", AdvisorType::Military},
        {"FOREIGNNOTAVAIL", AdvisorType::Military},
        {"TUTORIAL7", AdvisorType::Military},
        {"TUTORIAL14", AdvisorType::Military},

        // 2: Economic / Trade / Court Advisor (MSS2.SS - Merchant in Beret)
        {"RECRUIT", AdvisorType::Economic},
        {"PURCHASE", AdvisorType::Economic},
        {"SUCCESSION", AdvisorType::Economic},
        {"DECLAREWAR", AdvisorType::Economic},
        {"SIGNTREATY", AdvisorType::Economic},
        {"CANCELTREATY", AdvisorType::Economic},
        {"PRICEUP", AdvisorType::Economic},
        {"PRICEDOWN", AdvisorType::Economic},
        {"SOMEBOYCOTT", AdvisorType::Economic},
        {"KISSUP", AdvisorType::Economic},
        {"KISSSORRY", AdvisorType::Economic},
        {"REALLYBUY", AdvisorType::Economic},
        {"LOOTCASH", AdvisorType::Economic},
        {"LOOTFOREIGN", AdvisorType::Economic},
        {"CASHTREASURE", AdvisorType::Economic},
        {"KINGGALLEON2", AdvisorType::Economic},
        {"KINGGALLEON3", AdvisorType::Economic},
        {"BURNED3", AdvisorType::Economic},
        {"CAPTURED2", AdvisorType::Economic},
        {"OTHERMIGHT", AdvisorType::Economic},
        {"OTHERLESS", AdvisorType::Economic},
        {"WHICHFREEDOM", AdvisorType::Economic},
        {"FREEDOM", AdvisorType::Economic},
        {"EUROPENOTLEAVE", AdvisorType::Economic},
        {"TRAINPROFESSION", AdvisorType::Economic},
        {"TRAININDENTURED", AdvisorType::Economic},
        {"TRAINCRIMINAL", AdvisorType::Economic},
        {"NOTENOUGH", AdvisorType::Economic},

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
        {"KILLWAGONS", AdvisorType::Exploration},
        {"WELLSEASONED", AdvisorType::Exploration},
        {"SCOUTCOLONY", AdvisorType::Exploration},
        {"LOSTOURSCOUTS", AdvisorType::Exploration},
        {"LOSTTHEIRSCOUTS", AdvisorType::Exploration},
        {"SCREWED", AdvisorType::Exploration},
        {"INDIANWINCOLONY2", AdvisorType::Exploration},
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
        {"TUTNOLUMBER", AdvisorType::Exploration},
        {"TUTNOSPACES", AdvisorType::Exploration},

        // 4: Religious Advisor (MSS4.SS - Minister / Priest)
        {"UNREST", AdvisorType::Religious},
        {"DEADCONVERTS", AdvisorType::Religious},
        {"HERESY0", AdvisorType::Religious},
        {"HERESY1", AdvisorType::Religious},
        {"MISSION0", AdvisorType::Religious},
        {"MISSION1", AdvisorType::Religious},
        {"MISSION2", AdvisorType::Religious},
        {"MISSION3", AdvisorType::Religious},
        {"NEWCOLONIST", AdvisorType::Religious},
        {"TUTORIAL19", AdvisorType::Religious},

        // 5: Colony / Domestic Advisor (MSS5.SS - Colony & Production Alerts)
        {"BUILT", AdvisorType::Colony},
        {"ALREADYHAVE", AdvisorType::Colony},
        {"NEEDTOOLS", AdvisorType::Colony},
        {"NEEDTOOLS0", AdvisorType::Colony},
        {"NOMOREWAREHOUSE", AdvisorType::Colony},
        {"NOMOREWAGONS", AdvisorType::Colony},
        {"SPOIL1", AdvisorType::Colony},
        {"SPOIL2", AdvisorType::Colony},
        {"SPOIL3", AdvisorType::Colony},
        {"SPOIL4", AdvisorType::Colony},
        {"CARGOREADY0", AdvisorType::Colony},
        {"CARGOREADY1", AdvisorType::Colony},
        {"CARGOREADY2", AdvisorType::Colony},
        {"VANISH", AdvisorType::Colony},
        {"STARVE1", AdvisorType::Colony},
        {"STARVE2", AdvisorType::Colony},
        {"FOODLOW", AdvisorType::Colony},
        {"FOOD1", AdvisorType::Colony},
        {"FOOD2", AdvisorType::Colony},
        {"INEFFICIENT", AdvisorType::Colony},
        {"EFFICIENT", AdvisorType::Colony},
        {"ABANDON", AdvisorType::Colony},
        {"CLEARCUT", AdvisorType::Colony},
        {"WAREHOUSEFULL", AdvisorType::Colony},
        {"KEEPSTOCKADE", AdvisorType::Colony},
        {"LOBOTOMIZE", AdvisorType::Colony},
        {"BUYME0", AdvisorType::Colony},
        {"BUYME1", AdvisorType::Colony},
        {"TOONEAR", AdvisorType::Colony},
        {"NOTEACHER", AdvisorType::Colony},
        {"NEEDCOLLEGE", AdvisorType::Colony},
        {"NEEDUNIVERSITY", AdvisorType::Colony},
        {"FULL", AdvisorType::Colony},
        {"GRADUATE", AdvisorType::Colony},
        {"ASSEMBLY", AdvisorType::Colony},
        {"MEETINGHALL", AdvisorType::Colony},
        {"TOWNHALL", AdvisorType::Colony},
        {"SCHOOL1", AdvisorType::Colony},
        {"COLLEGE2", AdvisorType::Colony},
        {"TUTORIAL4", AdvisorType::Colony},
        {"TUTORIAL8", AdvisorType::Colony},
        {"TUTORIAL12", AdvisorType::Colony},
        {"TUTORIAL15", AdvisorType::Colony},

        // Epic 8: AI Diplomacy, Raids, Macro Events & Foreign Visitors
        {"HELLOFIRST", AdvisorType::Economic},
        {"HELLOAHOY", AdvisorType::Economic},
        {"HELLOMANLY", AdvisorType::Economic},
        {"HELLOMEEK", AdvisorType::Economic},
        {"HELLOUSA", AdvisorType::Economic},
        {"PEACEMANLY", AdvisorType::Economic},
        {"PEACEMEEK", AdvisorType::Economic},
        {"PEACEUSA", AdvisorType::Economic},
        {"OLDPEACEMANLY", AdvisorType::Economic},
        {"OLDPEACEMEEK", AdvisorType::Economic},
        {"WARMANLY", AdvisorType::Economic},
        {"WARMEEK", AdvisorType::Economic},
        {"TRIBUTE", AdvisorType::Economic},
        {"TRIBUTEUSA", AdvisorType::Economic},
        {"APOSTATES", AdvisorType::Economic},
        {"APOSTATESUSA", AdvisorType::Economic},
        {"HEATHEN", AdvisorType::Economic},
        {"HEATHENUSA", AdvisorType::Economic},
        {"PIRACY", AdvisorType::Economic},
        {"PIRACYUSA", AdvisorType::Economic},
        {"SIEGES", AdvisorType::Economic},
        {"SIEGESUSA", AdvisorType::Economic},
        {"WANTSTUFF", AdvisorType::Economic},
        {"WANTSTUFFUSA", AdvisorType::Economic},
        {"WORTHY", AdvisorType::Economic},
        {"GIVECASH", AdvisorType::Economic},
        {"WITHDRAW", AdvisorType::Economic},
        {"NOTWITHDRAW", AdvisorType::Economic},
        {"MAYBEWITHDRAW", AdvisorType::Economic},
        {"NOTHINGWITHDRAW", AdvisorType::Economic},
        {"GIFTS", AdvisorType::Economic},
        {"THREATS", AdvisorType::Economic},
        {"MILITARY", AdvisorType::Economic},
        {"NOCONTACT", AdvisorType::Economic},
        {"ALREADYSMITE", AdvisorType::Economic},
        {"SMITEINDIANS", AdvisorType::Economic},
        {"SMITEEUROPE", AdvisorType::Economic},
        {"UNFORTUNATE", AdvisorType::Economic},
        {"TRADEATWAR", AdvisorType::Economic},
        {"TRADEMERCANTILISM", AdvisorType::Economic},
        {"TRADENOCARGO", AdvisorType::Economic},
        {"TRADENOWANT", AdvisorType::Economic},
        {"TRADEWITH", AdvisorType::Economic},
        {"INDIANCITY", AdvisorType::Exploration},
        {"INDIANWAGONS", AdvisorType::Exploration},
        {"OTHERGRANTED", AdvisorType::Economic},
        {"RAIDBURN", AdvisorType::Military},
        {"RAIDGOLD", AdvisorType::Military},
        {"RAIDNOTHING", AdvisorType::Military},
        {"RAIDSCALP", AdvisorType::Military},
        {"RAIDSHIP", AdvisorType::Military},
        {"RAIDSTORES", AdvisorType::Military},
        {"RAIDWREAK", AdvisorType::Military},
        {"INDIANGRUDGE", AdvisorType::Military},
        {"INDIANBURNCOLONY2", AdvisorType::Military},
        {"EXTINCT", AdvisorType::Military},
        {"INDIANBURN", AdvisorType::Religious},
        {"INDIANGIVEFOOD", AdvisorType::Exploration},
        {"INDIANGIVESTUFF", AdvisorType::Exploration},
        {"INDIANBEGFOOD", AdvisorType::Exploration},
        {"INDIANPEACE", AdvisorType::Exploration},
        {"INDIANWAR", AdvisorType::Exploration},
        {"INDIANHELLO1", AdvisorType::Exploration},
        {"INDIANHELLO2", AdvisorType::Exploration},
        {"INDIANWELCOME", AdvisorType::Exploration},
    };

  auto it = kDialogAdvisorMap.find(key);
  if (it != kDialogAdvisorMap.end()) {
    return it->second;
  }
  return AdvisorType::None;
}

namespace {

std::string toLowerAscii(std::string_view input) {
  std::string out(input);
  for (char &ch : out) {
    ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
  }
  return out;
}

} // namespace

AdvisorType parseAdvisorType(std::string_view name) {
  const std::string lower = toLowerAscii(name);
  if (lower == "naval" || lower == "0") {
    return AdvisorType::Naval;
  }
  if (lower == "military" || lower == "1") {
    return AdvisorType::Military;
  }
  if (lower == "economic" || lower == "trade" || lower == "2") {
    return AdvisorType::Economic;
  }
  if (lower == "exploration" || lower == "3") {
    return AdvisorType::Exploration;
  }
  if (lower == "religious" || lower == "4") {
    return AdvisorType::Religious;
  }
  if (lower == "colony" || lower == "domestic" || lower == "5") {
    return AdvisorType::Colony;
  }
  if (lower == "none" || lower == "-1") {
    return AdvisorType::None;
  }
  return AdvisorType::None;
}

std::string getAdvisorAsset(AdvisorType type) {
    switch (type) {
        case AdvisorType::Naval:       return "MSS0.SS";
        case AdvisorType::Military:    return "MSS1.SS";
        case AdvisorType::Economic:    return "MSS2.SS";
        case AdvisorType::Exploration: return "MSS3.SS";
        case AdvisorType::Religious:   return "MSS4.SS";
        case AdvisorType::Colony:      return "MSS5.SS";
        default:                       return "";
    }
}

std::string getAdvisorAssetForDialog(const std::string &dialogName) {
  if (!dialogName.empty()) {
    std::string key = dialogName;
    if (key.front() == '@') {
      key.erase(0, 1);
    }
    static const std::unordered_set<std::string> kKingAudienceDialogs = {
        "KINGTAX",    "KINGWIFE",    "KINGWAR",     "KINGNAVACT",
        "KINGSTAMPACT", "KINGVICTORY", "KINGMERCY", "KINGFUND",
        "KINGFRIGATE", "KINGRAISE",  "KINGLOWER",   "KINGNOTHING",
        "KINGNEWWAR",
    };
    if (kKingAudienceDialogs.count(key) > 0) {
      return "KING.SS";
    }
  }
  AdvisorType type = getAdvisorTypeForDialog(dialogName);
  return getAdvisorAsset(type);
}

bool Dialog::isKingPortraitAsset(std::string_view asset) {
  return toLowerAscii(asset) == "king.ss";
}

size_t Dialog::computeKingRingFrame(float elapsedSec, size_t frameCount) {
  if (frameCount <= 1 || elapsedSec < kKingRingInitialDelaySec) {
    return 0;
  }
  const float animTime = elapsedSec - kKingRingInitialDelaySec;
  const size_t frame =
      1 + static_cast<size_t>(animTime / kKingRingFrameDurationSec);
  return std::min(frame, frameCount - 1);
}

void Dialog::updatePortraitAnimation(float deltaTime) {
  _portraitAnimExplicit = true;
  if (deltaTime > 0.0f) {
    _portraitAnimElapsed += deltaTime;
  }
}

void Dialog::resetPortraitAnimation() {
  _portraitAnimElapsed = 0.0f;
  _portraitAnimExplicit = false;
}

size_t Dialog::getPortraitOverlayFrame(size_t frameCount) const {
  return computeKingRingFrame(_portraitAnimElapsed, frameCount);
}

namespace {

uint64_t nextDialogInstanceId() {
  static std::atomic<uint64_t> counter{1};
  return counter.fetch_add(1, std::memory_order_relaxed);
}

} // namespace

// ============================================================================
// Dialog implementation
// ============================================================================

Dialog::Dialog(const Colonize::TextEntry &entry)
    : _instanceId(nextDialogInstanceId()) {
  parseFromEntry(entry);
}

Dialog::Dialog(const DialogSpec &spec)
    : _instanceId(nextDialogInstanceId()) {
  parseFromSpec(spec);
}

void Dialog::parseFromEntry(const Colonize::TextEntry &entry) {
  _name = entry.name;
  _label = entry.label;

  // Copy UI properties
  _width = entry.ui.width;
  _x = entry.ui.x;
  _y = entry.ui.y;
  _smallFont = entry.ui.smallFont;
  _isCheckbox = entry.ui.checkbox;

  // Portrait resolution: explicit @portrait > @advisor > classic table
  if (entry.ui.portrait.has_value()) {
    if (toLowerAscii(*entry.ui.portrait) == "none") {
      _portraitAsset.clear();
    } else {
      _portraitAsset = *entry.ui.portrait;
    }
  } else if (entry.ui.advisor.has_value()) {
    _portraitAsset = getAdvisorAsset(parseAdvisorType(*entry.ui.advisor));
  } else {
    _portraitAsset = getAdvisorAssetForDialog(_name);
  }

  // Copy content lines
  _lines = entry.lines;

  // Parse options
  for (const auto &optText : entry.options) {
    DialogOption opt;
    opt.id = optText.id;
    opt.action = optText.action;
    opt.dialog = optText.dialog;
    opt.controlType = optText.controlType;
    opt.choices = optText.choices;
    opt.selectedChoiceIndex = 0;
    opt.text = extractHotkeyText(optText.text.getFormattedText(), opt.hotkey);

    // Check if this is an input field (@type=input|dir|file, underscores, or ends with :)
    if (opt.isTypedInputControl() ||
        optText.rawText.find("______") != std::string::npos ||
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
    if (_selectedIndex < 0)
      _selectedIndex = 0;
    if (_selectedIndex >= static_cast<int>(_options.size())) {
      _selectedIndex = static_cast<int>(_options.size()) - 1;
    }
  }

  // Ensure selected option is enabled
  if (_selectedIndex >= 0 &&
      _selectedIndex < static_cast<int>(_options.size()) &&
      !_options[_selectedIndex].enabled) {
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

  if (_name == "LEADERNAME" || _name == "COLONY" || _name == "RENAMECOLONY" ||
      _name == "LANDHO" || _name == "HOWMUCH1" || _name == "HOWMUCH2") {
    _compactInputLayout = true;
    _hasInputField = true;
  }
}

void Dialog::parseFromSpec(const DialogSpec &spec) {
  _name = spec.name;
  _label = spec.label;
  _width = spec.width;
  _x = spec.x;
  _y = spec.y;
  _smallFont = spec.smallFont;
  _isCheckbox = spec.checkbox;
  _compactInputLayout =
      spec.compactInputLayout || (spec.name == "LEADERNAME") ||
      (spec.name == "COLONY") || (spec.name == "RENAMECOLONY") ||
      (spec.name == "LANDHO") || (spec.name == "HOWMUCH1") ||
      (spec.name == "HOWMUCH2");
  _compactOptionSpacing = spec.compactOptionSpacing;
  _portraitAsset = spec.portraitAsset.empty()
                       ? getAdvisorAssetForDialog(spec.name)
                       : spec.portraitAsset;
  _headerUnitIcon = spec.headerUnitIcon;
  _headerUnitNation = spec.headerUnitNation;
  _sidebarIcons = spec.sidebarIcons;
  _placeholders = spec.placeholders;

  _lines.clear();
  _options.clear();
  _inputText.clear();
  _hasInputField = false;

  _lines.reserve(spec.lines.size());
  for (const auto &line : spec.lines) {
    _lines.push_back(Colonize::TextParser::parseFormattedLine(line));
  }

  _options.reserve(spec.options.size());
  for (const auto &optSpec : spec.options) {
    DialogOption opt;
    opt.id = optSpec.id;
    opt.action = optSpec.action;
    opt.dialog = optSpec.dialog;
    char parsedHotkey = '\0';
    opt.text = extractHotkeyText(optSpec.text, parsedHotkey);
    opt.rightText = optSpec.rightText;
    opt.rightTextColor = optSpec.rightTextColor;
    opt.inputText = optSpec.inputText;
    opt.controlType = optSpec.controlType;
    opt.choices = optSpec.choices;
    opt.fileFilters = optSpec.fileFilters;
    opt.selectedChoiceIndex = opt.choices.empty()
        ? 0
        : std::clamp(optSpec.selectedChoiceIndex, 0, static_cast<int>(opt.choices.size()) - 1);
    opt.checked = optSpec.checked;
    opt.enabled = optSpec.enabled;
    opt.isInputField = opt.isTypedInputControl() ||
                       optSpec.isInputField || optSpec.text == "Name:" ||
                       (!optSpec.text.empty() && optSpec.text.back() == ':');
    if (opt.isInputField) {
      _hasInputField = true;
    }
    opt.hotkey = optSpec.hotkey.has_value()
                     ? static_cast<char>(std::tolower(
                           static_cast<unsigned char>(*optSpec.hotkey)))
                     : parsedHotkey;

    opt.unitIcon = optSpec.unitIcon;
    opt.isActiveUnit = optSpec.isActiveUnit;
    opt.unitIndex = optSpec.unitIndex;

    if (opt.isInputField) {
      _hasInputField = true;
    }

    _options.push_back(std::move(opt));
  }

  for (const auto &[placeholder, value] : spec.placeholders) {
    setPlaceholder(placeholder, value);
  }

  if (spec.defaultOption.has_value()) {
    _selectedIndex = *spec.defaultOption - 1;
    if (_selectedIndex < 0)
      _selectedIndex = 0;
    if (_selectedIndex >= static_cast<int>(_options.size())) {
      _selectedIndex = static_cast<int>(_options.size()) - 1;
    }
  } else if (_options.empty()) {
    _selectedIndex = -1;
  } else {
    _selectedIndex = 0;
  }

  // Ensure selected option is enabled
  if (_selectedIndex >= 0 &&
      _selectedIndex < static_cast<int>(_options.size()) &&
      !_options[_selectedIndex].enabled) {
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

std::string Dialog::extractHotkeyText(const std::string &text,
                                      char &hotkey) const {
  hotkey = '\0';
  std::string result;
  result.reserve(text.size());

  for (size_t i = 0; i < text.size(); ++i) {
    if (text[i] == '~' && i + 1 < text.size()) {
      hotkey = static_cast<char>(
          std::tolower(static_cast<unsigned char>(text[i + 1])));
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
  if (_options.empty() || index < 0 ||
      index >= static_cast<int>(_options.size())) {
    _selectedIndex = -1;
    closeDropdown();
    return;
  }
  if (!_options[index].enabled) {
    return;
  }
  if (_openDropdownIndex >= 0 && _openDropdownIndex != index) {
    closeDropdown();
  }
  _selectedIndex = index;
  _ensureSelectionVisiblePending = true;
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

void Dialog::setOptions(const std::vector<DialogOption> &options) {
  _options = options;
  _scrollOffset = 0;
  _ensureSelectionVisiblePending = true;
  _selectedIndex = -1;
  for (size_t i = 0; i < _options.size(); ++i) {
    if (_options[i].enabled) {
      _selectedIndex = static_cast<int>(i);
      break;
    }
  }
  closeDropdown();
}

void Dialog::setOptions(std::vector<DialogOption> &&options) {
  _options = std::move(options);
  _scrollOffset = 0;
  _ensureSelectionVisiblePending = true;
  _selectedIndex = -1;
  for (size_t i = 0; i < _options.size(); ++i) {
    if (_options[i].enabled) {
      _selectedIndex = static_cast<int>(i);
      break;
    }
  }
  closeDropdown();
}

int Dialog::resolveVisibleWindow(int visibleCount) const {
  const int total = static_cast<int>(_options.size());
  if (total <= 0) {
    _scrollOffset = 0;
    _lastVisibleOptionCount = 0;
    _ensureSelectionVisiblePending = false;
    return 0;
  }
  if (visibleCount <= 0 || visibleCount >= total) {
    _scrollOffset = 0;
    _lastVisibleOptionCount = total;
    _ensureSelectionVisiblePending = false;
    return 0;
  }

  const int maxScroll = total - visibleCount;
  _scrollOffset = std::clamp(_scrollOffset, 0, maxScroll);
  if (_ensureSelectionVisiblePending && _selectedIndex >= 0) {
    if (_selectedIndex < _scrollOffset) {
      _scrollOffset = _selectedIndex;
    } else if (_selectedIndex >= _scrollOffset + visibleCount) {
      _scrollOffset = _selectedIndex - visibleCount + 1;
    }
    _scrollOffset = std::clamp(_scrollOffset, 0, maxScroll);
    _ensureSelectionVisiblePending = false;
  }
  _lastVisibleOptionCount = visibleCount;
  return _scrollOffset;
}

void Dialog::scrollOptions(int delta) {
  const int total = static_cast<int>(_options.size());
  const int visible = (_lastVisibleOptionCount > 0) ? _lastVisibleOptionCount : total;
  const int maxScroll = std::max(0, total - visible);
  _scrollOffset = std::clamp(_scrollOffset + delta, 0, maxScroll);
  _ensureSelectionVisiblePending = false;
}

void Dialog::pageSelect(int direction) {
  if (_options.empty() || direction == 0) {
    return;
  }
  const int total = static_cast<int>(_options.size());
  const int step = std::max(1, (_lastVisibleOptionCount > 1) ? (_lastVisibleOptionCount - 1) : 5);
  const int cur = (_selectedIndex >= 0) ? _selectedIndex : ((direction > 0) ? 0 : total - 1);
  const int target = std::clamp(cur + ((direction > 0) ? step : -step), 0, total - 1);

  if (direction > 0) {
    for (int i = target; i < total; ++i) {
      if (_options[i].enabled) {
        setSelectedIndex(i);
        return;
      }
    }
    for (int i = target - 1; i > cur; --i) {
      if (_options[i].enabled) {
        setSelectedIndex(i);
        return;
      }
    }
  } else {
    for (int i = target; i >= 0; --i) {
      if (_options[i].enabled) {
        setSelectedIndex(i);
        return;
      }
    }
    for (int i = target + 1; i < cur; ++i) {
      if (_options[i].enabled) {
        setSelectedIndex(i);
        return;
      }
    }
  }
}

void Dialog::selectFirst() {
  for (int i = 0; i < static_cast<int>(_options.size()); ++i) {
    if (_options[i].enabled) {
      setSelectedIndex(i);
      return;
    }
  }
}

void Dialog::selectLast() {
  for (int i = static_cast<int>(_options.size()) - 1; i >= 0; --i) {
    if (_options[i].enabled) {
      setSelectedIndex(i);
      return;
    }
  }
}

int Dialog::findOptionIndexById(std::string_view id) const {
  if (id.empty()) {
    return -1;
  }
  for (size_t i = 0; i < _options.size(); ++i) {
    if (_options[i].id == id) {
      return static_cast<int>(i);
    }
  }
  return -1;
}

DialogOption *Dialog::findOptionById(std::string_view id) {
  const int idx = findOptionIndexById(id);
  return (idx >= 0) ? &_options[idx] : nullptr;
}

const DialogOption *Dialog::findOptionById(std::string_view id) const {
  const int idx = findOptionIndexById(id);
  return (idx >= 0) ? &_options[idx] : nullptr;
}

std::string_view Dialog::getOptionId(int index) const {
  if (index < 0 || index >= static_cast<int>(_options.size())) {
    return {};
  }
  return _options[index].id;
}

bool Dialog::isOptionCheckedById(std::string_view id, bool defaultValue) const {
  if (const auto *opt = findOptionById(id)) {
    return opt->checked;
  }
  return defaultValue;
}

bool Dialog::setOptionCheckedById(std::string_view id, bool checked) {
  if (auto *opt = findOptionById(id)) {
    opt->checked = checked;
    return true;
  }
  return false;
}

int Dialog::getOptionChoiceIndexById(std::string_view id, int defaultValue) const {
  if (const auto *opt = findOptionById(id)) {
    return opt->selectedChoiceIndex;
  }
  return defaultValue;
}

std::string Dialog::getOptionChoiceValueById(std::string_view id,
                                             std::string_view defaultValue) const {
  if (const auto *opt = findOptionById(id)) {
    if (opt->selectedChoiceIndex >= 0 &&
        opt->selectedChoiceIndex < static_cast<int>(opt->choices.size())) {
      return opt->choices[opt->selectedChoiceIndex];
    }
  }
  return std::string(defaultValue);
}

bool Dialog::setOptionChoiceIndexById(std::string_view id, int choiceIndex) {
  auto *opt = findOptionById(id);
  if (!opt || opt->choices.empty()) {
    return false;
  }
  opt->selectedChoiceIndex = std::clamp(
      choiceIndex, 0, static_cast<int>(opt->choices.size()) - 1);
  return true;
}

bool Dialog::setOptionChoiceValueById(std::string_view id,
                                      std::string_view choiceValue) {
  auto *opt = findOptionById(id);
  if (!opt || opt->choices.empty()) {
    return false;
  }
  for (size_t i = 0; i < opt->choices.size(); ++i) {
    if (opt->choices[i] == choiceValue) {
      opt->selectedChoiceIndex = static_cast<int>(i);
      return true;
    }
  }
  return false;
}

bool Dialog::setOptionChoicesById(std::string_view id,
                                  std::vector<std::string> choices,
                                  int selectedIndex) {
  auto *opt = findOptionById(id);
  if (!opt) {
    return false;
  }
  opt->choices = std::move(choices);
  opt->selectedChoiceIndex = opt->choices.empty()
      ? 0
      : std::clamp(selectedIndex, 0, static_cast<int>(opt->choices.size()) - 1);
  if (_openDropdownIndex >= 0 &&
      _openDropdownIndex < static_cast<int>(_options.size()) &&
      &_options[_openDropdownIndex] == opt) {
    if (opt->choices.empty()) {
      closeDropdown();
    } else {
      _dropdownHighlightIndex = opt->selectedChoiceIndex;
    }
  }
  return true;
}

void Dialog::toggleCurrentCheckbox() {
  if (_options.empty())
    return;
  if (_selectedIndex >= 0 &&
      _selectedIndex < static_cast<int>(_options.size()) &&
      _options[_selectedIndex].isCheckboxControl(_isCheckbox)) {
    _options[_selectedIndex].checked = !_options[_selectedIndex].checked;
  }
}

bool Dialog::hasDropdownOptions() const {
  for (const auto &opt : _options) {
    if (opt.isDropdown()) {
      return true;
    }
  }
  return false;
}

bool Dialog::hasTypedInputOptions() const {
  for (const auto &opt : _options) {
    if (opt.isTypedInputControl()) {
      return true;
    }
  }
  return false;
}

bool Dialog::hasFocusedTextInput() const {
  if (_selectedIndex >= 0 &&
      _selectedIndex < static_cast<int>(_options.size())) {
    const auto &sel = _options[_selectedIndex];
    if (sel.enabled && sel.isInputControl()) {
      return true;
    }
    if (hasTypedInputOptions()) {
      return false;
    }
  }
  return _hasInputField && !hasTypedInputOptions();
}

std::string Dialog::getOptionInputTextById(std::string_view id,
                                           std::string_view defaultValue) const {
  if (const auto *opt = findOptionById(id)) {
    return opt->inputText;
  }
  return std::string(defaultValue);
}

bool Dialog::setOptionInputTextById(std::string_view id,
                                    const std::string &value) {
  if (auto *opt = findOptionById(id)) {
    opt->inputText = value;
    opt->isInputField = true;
    _hasInputField = true;
    return true;
  }
  return false;
}

void Dialog::openDropdown(int optionIndex) {
  if (optionIndex < 0 || optionIndex >= static_cast<int>(_options.size())) {
    return;
  }
  const auto &opt = _options[optionIndex];
  if (!opt.enabled || !opt.isDropdown() || opt.choices.empty()) {
    return;
  }
  _selectedIndex = optionIndex;
  _openDropdownIndex = optionIndex;
  _dropdownHighlightIndex = std::clamp(
      opt.selectedChoiceIndex, 0, static_cast<int>(opt.choices.size()) - 1);
}

void Dialog::closeDropdown() {
  _openDropdownIndex = -1;
  _dropdownHighlightIndex = -1;
}

void Dialog::setDropdownHighlightIndex(int choiceIndex) {
  if (!isDropdownOpen() || _openDropdownIndex >= static_cast<int>(_options.size())) {
    return;
  }
  const auto &choices = _options[_openDropdownIndex].choices;
  if (choiceIndex < 0 || choiceIndex >= static_cast<int>(choices.size())) {
    return;
  }
  _dropdownHighlightIndex = choiceIndex;
}

void Dialog::selectNextDropdownChoice() {
  if (!isDropdownOpen() || _openDropdownIndex >= static_cast<int>(_options.size())) {
    return;
  }
  const auto &choices = _options[_openDropdownIndex].choices;
  if (choices.empty()) {
    return;
  }
  const int count = static_cast<int>(choices.size());
  _dropdownHighlightIndex = (_dropdownHighlightIndex < 0)
      ? 0
      : (_dropdownHighlightIndex + 1) % count;
}

void Dialog::selectPreviousDropdownChoice() {
  if (!isDropdownOpen() || _openDropdownIndex >= static_cast<int>(_options.size())) {
    return;
  }
  const auto &choices = _options[_openDropdownIndex].choices;
  if (choices.empty()) {
    return;
  }
  const int count = static_cast<int>(choices.size());
  _dropdownHighlightIndex = (_dropdownHighlightIndex <= 0)
      ? (count - 1)
      : (_dropdownHighlightIndex - 1);
}

bool Dialog::commitDropdownChoice(int choiceIndex) {
  if (!isDropdownOpen() || _openDropdownIndex >= static_cast<int>(_options.size())) {
    return false;
  }
  const int optIndex = _openDropdownIndex;
  auto &opt = _options[optIndex];
  if (!opt.enabled || !opt.isDropdown() || opt.choices.empty()) {
    closeDropdown();
    return false;
  }
  if (choiceIndex < 0 || choiceIndex >= static_cast<int>(opt.choices.size())) {
    return false;
  }
  opt.selectedChoiceIndex = choiceIndex;
  closeDropdown();
  _keepOpen = false;
  if (auto callback = _optionActivatedCallback) {
    callback(*this, optIndex);
  }
  return true;
}

bool Dialog::cycleDropdownChoice(int optionIndex, int delta) {
  if (optionIndex < 0 || optionIndex >= static_cast<int>(_options.size()) || delta == 0) {
    return false;
  }
  auto &opt = _options[optionIndex];
  if (!opt.enabled || !opt.isDropdown() || opt.choices.empty()) {
    return false;
  }
  const int count = static_cast<int>(opt.choices.size());
  const int cur = std::clamp(opt.selectedChoiceIndex, 0, count - 1);
  const int next = std::clamp(cur + delta, 0, count - 1);
  if (next == cur) {
    return false;
  }
  opt.selectedChoiceIndex = next;
  if (_openDropdownIndex == optionIndex) {
    _dropdownHighlightIndex = next;
  }
  _keepOpen = false;
  if (auto callback = _optionActivatedCallback) {
    callback(*this, optionIndex);
  }
  return true;
}

bool Dialog::handleHotkey(char key) {
  char lowerKey =
      static_cast<char>(std::tolower(static_cast<unsigned char>(key)));

  for (size_t i = 0; i < _options.size(); ++i) {
    if (_options[i].enabled && _options[i].hotkey == lowerKey) {
      setSelectedIndex(static_cast<int>(i));
      return true;
    }
  }
  return false;
}

bool Dialog::activateSelectedOption() { return activateOption(_selectedIndex); }

bool Dialog::activateOption(int index) {
  if (index < 0 || index >= static_cast<int>(_options.size())) {
    return false;
  }

  if (!_options[index].enabled) {
    return false;
  }

  if (_options[index].isDropdown()) {
    if (isDropdownOpen() && _openDropdownIndex == index) {
      closeDropdown();
    } else {
      openDropdown(index);
    }
    return true;
  }

  setSelectedIndex(index);

  if (_options[index].isCheckboxControl(_isCheckbox)) {
    toggleCurrentCheckbox();
  }

  _keepOpen = false;

  if (auto callback = _optionActivatedCallback) {
    callback(*this, _selectedIndex);
  }

  return true;
}

void Dialog::useSmallFont(bool value) { this->_smallFont = value; }

void Dialog::setOptionActivatedCallback(OptionActivatedCallback callback) {
  _optionActivatedCallback = std::move(callback);
}

DialogResult Dialog::getResult() const {
  DialogResult result;
  result.selectedOption = _selectedIndex;
  result.inputText = _inputText;

  if (_isCheckbox) {
    for (const auto &opt : _options) {
      result.checkboxStates.push_back(opt.checked);
    }
  }

  return result;
}

void Dialog::appendInputChar(char c) {
  if (!std::isprint(static_cast<unsigned char>(c))) {
    return;
  }
  if (_selectedIndex >= 0 &&
      _selectedIndex < static_cast<int>(_options.size()) &&
      _options[_selectedIndex].isTypedInputControl()) {
    if (_options[_selectedIndex].enabled) {
      _options[_selectedIndex].inputText += c;
    }
    return;
  }
  if (_hasInputField) {
    _inputText += c;
  }
}

void Dialog::backspaceInput() {
  if (_selectedIndex >= 0 &&
      _selectedIndex < static_cast<int>(_options.size()) &&
      _options[_selectedIndex].isTypedInputControl()) {
    if (_options[_selectedIndex].enabled &&
        !_options[_selectedIndex].inputText.empty()) {
      _options[_selectedIndex].inputText.pop_back();
    }
    return;
  }
  if (_hasInputField && !_inputText.empty()) {
    _inputText.pop_back();
  }
}

void Dialog::setPlaceholder(const std::string &placeholder,
                            const std::string &value) {
  _placeholders[placeholder] = value;

  // Also update any options containing this placeholder or braced variant
  const std::vector<std::string> patterns = {"{" + placeholder + "$}",
                                             "{" + placeholder + "}",
                                             placeholder + "$", placeholder};
  const bool endsWithDigit = !placeholder.empty() &&
                             std::isdigit(static_cast<unsigned char>(placeholder.back()));

  for (auto &opt : _options) {
    for (size_t patIdx = 0; patIdx < patterns.size(); ++patIdx) {
      const auto &pattern = patterns[patIdx];
      const bool checkDigitBoundary = endsWithDigit && (patIdx == 3);
      size_t pos = 0;
      while ((pos = opt.text.find(pattern, pos)) != std::string::npos) {
        if (checkDigitBoundary && pos + pattern.length() < opt.text.size() &&
            std::isdigit(static_cast<unsigned char>(opt.text[pos + pattern.length()]))) {
          pos += pattern.length();
          continue;
        }
        opt.text.replace(pos, pattern.length(), value);
        pos += value.length();
      }
    }
  }
}

std::string Dialog::applyPlaceholders(const std::string &text) const {
  std::string result = text;
  if (!_placeholders.empty()) {
    std::vector<std::pair<std::string, std::string>> sortedPlaceholders(
        _placeholders.begin(), _placeholders.end());
    std::sort(sortedPlaceholders.begin(), sortedPlaceholders.end(),
              [](const auto &a, const auto &b) {
                return a.first.size() > b.first.size();
              });

    for (const auto &[placeholder, value] : sortedPlaceholders) {
      const std::vector<std::string> patterns = {"{" + placeholder + "$}",
                                                 "{" + placeholder + "}",
                                                 placeholder + "$", placeholder};
      const bool endsWithDigit = !placeholder.empty() &&
                                 std::isdigit(static_cast<unsigned char>(placeholder.back()));
      for (size_t patIdx = 0; patIdx < patterns.size(); ++patIdx) {
        const auto &pattern = patterns[patIdx];
        const bool checkDigitBoundary = endsWithDigit && (patIdx == 3);
        size_t pos = 0;
        while ((pos = result.find(pattern, pos)) != std::string::npos) {
          if (checkDigitBoundary && pos + pattern.length() < result.size() &&
              std::isdigit(static_cast<unsigned char>(result[pos + pattern.length()]))) {
            pos += pattern.length();
            continue;
          }
          result.replace(pos, pattern.length(), value);
          pos += value.length();
        }
      }
    }
  }

  // Collapse escaped DOS literal '%%' sequences to '%' (e.g. 100%% -> 100%)
  size_t dblPct = 0;
  while ((dblPct = result.find("%%", dblPct)) != std::string::npos) {
    result.replace(dblPct, 2, "%");
    ++dblPct;
  }

  if (!_placeholders.empty()) {
    // Clean up consecutive spaces or leading space inside bracketed phrases if
    // placeholder was empty
    size_t dblSpace = 0;
    while ((dblSpace = result.find("  ")) != std::string::npos) {
      result.replace(dblSpace, 2, " ");
    }
    if (result.rfind(" ", 0) == 0 && !text.empty() && text[0] != ' ') {
      result.erase(0, 1);
    }
  }

  return result;
}

std::vector<Colonize::FormattedText> Dialog::getProcessedLines() const {
  if (_placeholders.empty()) {
    bool hasEscapedPercent = false;
    for (const auto &line : _lines) {
      for (const auto &span : line.spans) {
        if (span.text.find("%%") != std::string::npos) {
          hasEscapedPercent = true;
          break;
        }
      }
      if (hasEscapedPercent) {
        break;
      }
    }
    if (!hasEscapedPercent) {
      return _lines;
    }
  }

  std::vector<Colonize::FormattedText> processed;
  processed.reserve(_lines.size());

  for (const auto &line : _lines) {
    Colonize::FormattedText processedLine;
    processedLine.centered = line.centered;
    processedLine.underscore = line.underscore;
    processedLine.newParagraph = line.newParagraph;

    for (const auto &span : line.spans) {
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

void DialogManager::loadFromTextFile(const Colonize::TextFile &textFile) {
  _textFile = textFile;
}

bool DialogManager::loadFromFile(const std::string &path) {
  Colonize::TextParser parser;
  _textFile = parser.parseFileWithCompanionExt(path);
  return !_textFile.getEntries().empty();
}

void DialogManager::mergeFromTextFile(const Colonize::TextFile &overlay) {
  _textFile.mergeFrom(overlay);
}

bool DialogManager::mergeFromFile(const std::string &path) {
  Colonize::TextParser parser;
  Colonize::TextFile overlay = parser.parseFile(path);
  if (overlay.getEntries().empty()) {
    return false;
  }
  _textFile.mergeFrom(overlay);
  return true;
}

std::unique_ptr<Dialog>
DialogManager::createDialog(const std::string &name) const {
  const auto *entry = _textFile.getEntry(name);
  if (!entry) {
    std::cerr << "Dialog entry '" << name << "' not found in text file."
              << std::endl;
    return nullptr;
  }

  auto dialog = std::make_unique<Dialog>(*entry);
  auto callbackIt = _optionActivatedCallbacks.find(name);
  if (callbackIt != _optionActivatedCallbacks.end()) {
    dialog->setOptionActivatedCallback(callbackIt->second);
  }

  return dialog;
}

std::unique_ptr<Dialog>
DialogManager::createDialog(const DialogSpec &spec) const {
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

void DialogManager::registerOptionActivatedCallback(
    const std::string &name, OptionActivatedCallback callback) {
  if (callback) {
    _optionActivatedCallbacks[name] = std::move(callback);
  } else {
    _optionActivatedCallbacks.erase(name);
  }
}

bool DialogManager::hasDialog(const std::string &name) const {
  return _textFile.hasEntry(name);
}

std::vector<std::string> DialogManager::getDialogNames() const {
  return _textFile.getEntryNames();
}

} // namespace Viceroy
