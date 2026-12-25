#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

#include "AssetManager.h"
#include "FontManager.h"
#include "NativeFileDialog.h"
#include "Screen.h"
#include "TestFixturePaths.h"
#include "colonize/GameData.h"
#include "colonize/SaveGame.h"
#include "colonize/TextParser.h"
#include "game/AssetSetup.h"
#include "game/ClientConfig.h"
#include "game/GameAction.h"
#include "game/GameState.h"
#include "models/Colony.h"
#include "game/OptionRegistry.h"
#include "game/SaveGameLoader.h"
#include "managers/SoundManager.h"
#include "rendering/AnimationCompositor.h"
#include "rendering/DialogRenderer.h"
#include "rendering/LabelManager.h"
#include "screens/HallOfFameScreen.h"
#include "screens/LoadGameScreen.h"
#include "screens/MainMenuScreen.h"
#include "screens/NewGameScreen.h"
#include "widgets/Dialog.h"
#include "widgets/GameMenu.h"
#include "widgets/MapCameraController.h"
#include "widgets/MapViewportWidget.h"
#include "widgets/SidePanelWidget.h"

namespace {

int gTestsRun = 0;
int gTestsPassed = 0;

struct TempDir {
  std::filesystem::path path;

  explicit TempDir(const std::string &name) {
    path =
        std::filesystem::temp_directory_path() / ("viceroy_ext_test_" + name);
    std::filesystem::remove_all(path);
    std::filesystem::create_directories(path);
  }

  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(path, ec);
  }

  void writeFile(const std::string &relPath, const std::string &content) const {
    const auto fullPath = path / relPath;
    std::filesystem::create_directories(fullPath.parent_path());
    std::ofstream out(fullPath, std::ios::binary);
    assert(out.is_open());
    out << content;
  }
};

class MockScreen : public Viceroy::Screen {
public:
  Viceroy::ScreenResult handleEvent(const SDL_Event &) override {
    return Viceroy::ScreenResult::Continue;
  }

  bool driveModal(const SDL_Event &ev, Viceroy::Dialog &dlg,
                  std::function<void()> onDismiss,
                  std::function<void(int)> onActivated) {
    return handleModalDialog(ev, dlg, std::move(onDismiss),
                             std::move(onActivated));
  }
};

template <typename Fn> void runTest(const char *name, Fn &&fn) {
  ++gTestsRun;
  try {
    fn();
    ++gTestsPassed;
    std::cout << "[PASS] " << name << "\n";
  } catch (const std::exception &e) {
    std::cerr << "[FAIL] " << name << ": " << e.what() << "\n";
  } catch (...) {
    std::cerr << "[FAIL] " << name << ": unknown exception\n";
  }
}

void test_override_and_new_entries() {
  Colonize::TextParser parser;
  auto base = parser.parse("@FIRST\n"
                           "First base line\n"
                           "@SECOND\n"
                           "@width=150\n"
                           "Second base line\n"
                           "@THIRD\n"
                           "Third base line\n"
                           "@END\n");

  auto overlay = parser.parse("@SECOND\n"
                              "@OVERRIDE\n"
                              "@width=220\n"
                              "@advisor=military\n"
                              "Replaced second line\n"
                              "@FOURTH\n"
                              "Brand new entry\n"
                              "@END\n");

  base.mergeFrom(overlay);

  const auto names = base.getEntryNames();
  assert(names.size() == 4);
  assert(names[0] == "FIRST");
  assert(names[1] == "SECOND");
  assert(names[2] == "THIRD");
  assert(names[3] == "FOURTH");

  const auto *second = base.getEntry("SECOND");
  assert(second != nullptr);
  assert(second->ui.width.has_value() && *second->ui.width == 220);
  assert(second->ui.advisor.has_value() && *second->ui.advisor == "military");
  assert(second->lines.size() == 1);
  assert(second->lines[0].getPlainText() == "Replaced second line");

  const auto *fourth = base.getEntry("FOURTH");
  assert(fourth != nullptr);
  assert(fourth->lines.size() == 1);
  assert(fourth->lines[0].getPlainText() == "Brand new entry");
}

void test_inherit_ui_lines_options_and_checkbox_shorthand() {
  Colonize::TextParser parser;
  auto base = parser.parse("@GAMEOPTIONS\n"
                           "@width=190\n"
                           "@checkbox\n"
                           "@smallfont\n"
                           "Set Game Options\n"
                           "@options\n"
                           "Show ~Indian Moves\n"
                           "Water Color C~ycling\n"
                           "@NOTICE\n"
                           "@width=160\n"
                           "Original line 1\n"
                           "@options\n"
                           "~OK\n"
                           "@END\n");

  auto overlay = parser.parse("@GAMEOPTIONS\n"
                              "@INHERIT\n"
                              "@width=230\n"
                              "@smallfont=false\n"
                              "@id=smooth_zoom\n"
                              "Smooth ~Zooming\n"
                              "Fullscreen ~Subscreens @id=fullscreen_sub\n"
                              "@NOTICE\n"
                              "@INHERIT\n"
                              "@advisor=colony\n"
                              "@lines\n"
                              "Appended line 2\n"
                              "@options\n"
                              "~Cancel @id=cancel\n"
                              "@END\n");

  base.mergeFrom(overlay);

  const auto *opts = base.getEntry("GAMEOPTIONS");
  assert(opts != nullptr);
  assert(opts->ui.width.has_value() && *opts->ui.width == 230);
  assert(opts->ui.checkbox == true);
  assert(opts->ui.smallFont == false);
  assert(opts->options.size() == 4);
  assert(opts->options[0].getPlainText() == "Show Indian Moves");
  assert(opts->options[1].getPlainText() == "Water Color Cycling");
  assert(opts->options[2].getPlainText() == "Smooth Zooming");
  assert(opts->options[2].id == "smooth_zoom");
  assert(opts->options[3].getPlainText() == "Fullscreen Subscreens");
  assert(opts->options[3].id == "fullscreen_sub");

  const auto *notice = base.getEntry("NOTICE");
  assert(notice != nullptr);
  assert(notice->ui.advisor.has_value() && *notice->ui.advisor == "colony");
  assert(notice->lines.size() == 2);
  assert(notice->lines[0].getPlainText() == "Original line 1");
  assert(notice->lines[1].getPlainText() == "Appended line 2");
  assert(notice->options.size() == 2);
  assert(notice->options[0].getPlainText() == "OK");
  assert(notice->options[1].getPlainText() == "Cancel");
  assert(notice->options[1].id == "cancel");
}

void test_inherit_positional_directives_and_csv_patching() {
  Colonize::TextParser parser;
  auto base =
      parser.parse("@MENU_SEC\n"
                   "~File\n"
                   "  ~Open\n"
                   "  ~Save\n"
                   "  ~Exit\n"
                   "@UNIT\n"
                   "Free Colonist, 0, 1, 0, 1, 0, 1, 1, 0, 0, 0, 01101100\n"
                   "Caravel,       3, 4, 0, 2, 2, 3, 4, 0, 0, 2, 00100011\n"
                   "Galleon,       5, 6, 0, 10, 6, 4, 8, 0, 0, 5, 00100011\n"
                   "@END\n");

  auto overlay =
      parser.parse("@MENU_SEC\n"
                   "@INHERIT\n"
                   "@before=Exit\n"
                   "  ~First Before Exit @id=b1\n"
                   "  ~Second Before Exit @id=b2\n"
                   "@after=Open\n"
                   "  ~Recent @id=recent\n"
                   "@insert=0\n"
                   "  ~New @id=new_item\n"
                   "@replace=Exit\n"
                   "  ~Quit Desktop\n"
                   "@remove=Save\n"
                   "@append\n"
                   "  ~End Item @id=end_item\n"
                   "@UNIT\n"
                   "@INHERIT\n"
                   "@replace=Caravel\n"
                   "Caravel,       3, 5, 0, 2, 3, 3, 4, 0, 0, 2, 00100011\n"
                   "@after=Galleon\n"
                   "Clipper,       6, 8, 0, 12, 6, 4, 9, 0, 0, 5, 00100011\n"
                   "@END\n");

  base.mergeFrom(overlay);

  const auto *sec = base.getEntry("MENU_SEC");
  assert(sec != nullptr);
  // Expected order: New, Open, Recent, First Before Exit, Second Before Exit,
  // Quit Desktop, End Item
  assert(sec->options.size() == 7);
  assert(sec->options[0].getPlainText() == "New");
  assert(!sec->options[0].baseOrdinal.has_value());
  assert(sec->options[1].getPlainText() == "Open");
  assert(sec->options[1].baseOrdinal.has_value() &&
         *sec->options[1].baseOrdinal == 0);
  assert(sec->options[2].getPlainText() == "Recent");
  assert(sec->options[3].getPlainText() == "First Before Exit");
  assert(sec->options[4].getPlainText() == "Second Before Exit");
  assert(sec->options[5].getPlainText() == "Quit Desktop");
  // Replaced Exit (which was ordinal 2) preserves baseOrdinal == 2
  assert(sec->options[5].baseOrdinal.has_value() &&
         *sec->options[5].baseOrdinal == 2);
  assert(sec->options[6].getPlainText() == "End Item");

  const auto *unit = base.getEntry("UNIT");
  assert(unit != nullptr);
  assert(unit->isTable);
  assert(unit->tableRows.size() == 4);
  assert(unit->tableRows[1][0] == "Caravel");
  assert(unit->tableRows[1][2] == "5");
  assert(unit->tableRows[1][5] == "3");
  assert(unit->tableRows[3][0] == "Clipper");
}

void test_inline_and_preceding_metadata_parsing() {
  Colonize::TextParser parser;
  auto tf = parser.parse(
      "@CUSTOM_MENU\n"
      "~Custom\n"
      "  {Run ~First} @id=first_id @action=OpenSaveGameDialog @dialog=IGNORED\n"
      "@id=second_id\n"
      "@dialog=MY_MSG\n"
      "  Open ~Second\n"
      "@END\n");

  const auto *entry = tf.getEntry("CUSTOM_MENU");
  assert(entry != nullptr);
  assert(entry->options.size() == 2);

  const auto &opt0 = entry->options[0];
  assert(opt0.indentLevel == 1);
  assert(opt0.getPlainText() == "Run First");
  assert(opt0.id == "first_id");
  assert(opt0.action == "OpenSaveGameDialog");
  assert(opt0.dialog == "IGNORED");
  assert(!opt0.text.spans.empty() && opt0.text.spans[0].emphasized);

  const auto &opt1 = entry->options[1];
  assert(opt1.indentLevel == 1);
  assert(opt1.getPlainText() == "Open Second");
  assert(opt1.id == "second_id");
  assert(opt1.dialog == "MY_MSG");
}

void test_multilayer_overlay_precedence() {
  TempDir dir("multilayer");
  dir.writeFile("base/GAME.TXT", "@HELLO\n"
                                 "Base text\n"
                                 "@options\n"
                                 "Base opt\n"
                                 "@END\n");
  dir.writeFile("builtin/GAME.TXT.EXT", "@HELLO\n"
                                        "@INHERIT\n"
                                        "@options\n"
                                        "Builtin opt @id=builtin_opt\n"
                                        "@END\n");
  dir.writeFile("base/GAME.TXT.EXT", "@HELLO\n"
                                     "@INHERIT\n"
                                     "@options\n"
                                     "Companion opt @id=comp_opt\n"
                                     "@END\n");
  dir.writeFile("user/GAME.TXT.EXT", "@HELLO\n"
                                     "@INHERIT\n"
                                     "@replace=builtin_opt\n"
                                     "User overridden builtin @id=builtin_opt\n"
                                     "@END\n");

  Colonize::TextParser parser;
  auto merged = parser.parseFileWithOverlays(
      (dir.path / "base/GAME.TXT").string(),
      {
          (dir.path / "builtin/GAME.TXT.EXT").string(),
          (dir.path / "base/GAME.TXT.EXT").string(),
          (dir.path / "user/GAME.TXT.EXT").string(),
      });

  const auto *entry = merged.getEntry("HELLO");
  assert(entry != nullptr);
  assert(entry->options.size() == 3);
  assert(entry->options[0].getPlainText() == "Base opt");
  assert(entry->options[1].getPlainText() == "User overridden builtin");
  assert(entry->options[2].getPlainText() == "Companion opt");
}

void test_gamedata_end_to_end_and_missing_base_failfast() {
  TempDir dir("gamedata");

  // Missing mandatory base files must fail fast
  Colonize::GameData emptyData;
  assert(!emptyData.load((dir.path / "assets").string()));

  // Populate minimal valid base text files
  dir.writeFile("assets/NAMES.TXT",
                "@SEASONS\nSpring\nAutumn\n"
                "@UNFORESTED\nPlains, 1, 0, 3, 4, 4, 0, 0, 2, 0, 0, 1, 0, 0\n"
                "@FORESTED\nConifer, 2, 2, 4, 3, 1, 0, 1, 0, 2, 3, 0, 0, 0\n"
                "@OTHER\nOcean, 1, 0, 2, 3, 0, 0, 0, 0, 0, 0, 0, 0, 3\n"
                "@RESOURCE\nWheat, 4\n"
                "@COUNTRY\nEngland, 12\n"
                "@NATIONALITY\nEnglish\n"
                "@NATIONABBREV\nEng.\n"
                "@HOMEPORT\nLondon\n"
                "@COLONYNAME\nNew England\n"
                "@INDEPENDENT\nUnited States\n"
                "@MISSION\nChurch of\n"
                "@LEADERNAME\nSmith, 0, 0, 0\n"
                "@DIFFICULTY\nDiscoverer\n"
                "@CLASS\nFree Colonist, 0\n"
                "@BUILDING\nStockade, 64, 0, 1, 3, 0\n"
                "@SCENARIO\nAMER2.MP, 10, 10, 11, 11, 12, 12, 13, 13\n"
                "@JOB\nFarmer, Expert Farmers, 1, 800\n"
                "@CARGO\nFood, 1, 2, 1, 5, 0, 10, 20, 1, 1\n"
                "@UNIT\nColonist, 0, 1, 0, 1, 0, 1, 1, 0, 0, 0, 01101100\n"
                "@ORDERS\nNo Orders, -\n"
                "@ACTIONS\nWait\n"
                "@VALUES\nLow\n"
                "@ATTITUDE\nPeaceful\n"
                "@ATTITUDINAL\nFriendly\n"
                "@LEVELS\nSemi-Nomadic, Camp, Camps\n"
                "@TRIBES\nIncas, Inca, Jewelled Relics, 3, 14\n"
                "@FOUNDING\nTrade\n"
                "@FATHERS\nAdam Smith, 0, 0, 5, 5\n"
                "@COLORS\n0, 1, 2, 3, 4, 5, 6, 7, 8\n"
                "@END\n");

  dir.writeFile("assets/GAME.TXT", "@DOS\nExit?\n\nYes\nNo\n@END\n");
  dir.writeFile("assets/LABELS.TXT", "@MISC\na\nan\nEnd of Turn\nNone\n@END\n");
  dir.writeFile("assets/MENU.TXT", "@GAME\n~GAME\n  Game Options\n@END\n");
  dir.writeFile("assets/PEDIA.TXT",
                "@FATHER0\nBio text\n{Effect text}\n@END\n");
  dir.writeFile(
      "assets/COLONY.TXT",
      "@ENGLISH\nJamestown,1607\nNewport\nRoanoke,1585\n@STOP\n@END\n");
  dir.writeFile("assets/TRIBE.TXT", "@INCA\n36,52\n@STOP\n@END\n");
  dir.writeFile("assets/WOODCUT.TXT",
                "@WOODCUT\nA NEW WORLD\nDISCOVERY OF THE NEW WORLD\n@END\n");

  // Overlays across builtin, companion, and user layers
  dir.writeFile(
      "builtin/COLONY.TXT.EXT",
      "@ENGLISH\n@INHERIT\n@after=Newport\nNew Plymouth\n@STOP\n@END\n");
  dir.writeFile("assets/WOODCUT.TXT.EXT",
                "@WOODCUT\n@INHERIT\n@replace=1\nBRAVE NEW WORLD\n@END\n");
  dir.writeFile("user/NAMES.TXT.EXT",
                "@BUILDING\n@INHERIT\n@replace=Stockade\nStockade, 80, 0, 1, "
                "3, 0\n@END\n");
  dir.writeFile("user/TRIBE.TXT.EXT", "@INCA\n@INHERIT\n40,60\n@END\n");
  dir.writeFile("user/PEDIA.TXT.EXT",
                "@FATHER0\n@OVERRIDE\nUpdated bio\n{Updated effect}\n@END\n");

  Colonize::ExtensionLoadOptions opts;
  opts.builtinOverlayDirs = {(dir.path / "builtin").string()};
  opts.loadCompanionExt = true;
  opts.userOverlayDirs = {(dir.path / "user").string()};

  Colonize::GameData gd;
  assert(gd.load((dir.path / "assets").string(), opts));

  // Verify COLONY.TXT historical ordering + overlay insertion
  const auto engColonies = gd.getColonyNames(Colonize::Nation::English);
  assert(engColonies.size() == 4);
  assert(engColonies[0] == "Jamestown");
  assert(engColonies[1] == "Newport");
  assert(engColonies[2] == "New Plymouth");
  assert(engColonies[3] == "Roanoke");

  // Verify NAMES.TXT.EXT patched building cost
  const auto *stockade = gd.getBuilding("Stockade");
  assert(stockade != nullptr && stockade->cost == 80);

  // Verify PEDIA.TXT.EXT updated Founding Father description/effect
  assert(!gd.getFoundingFathers().empty());
  assert(gd.getFoundingFathers()[0].description.find("Updated bio") !=
         std::string::npos);
  assert(gd.getFoundingFathers()[0].effect.find("Updated effect") !=
         std::string::npos);

  // Verify TRIBE.TXT.EXT added coordinates
  const auto &incaCoords = gd.getTribeDispersal(0);
  assert(incaCoords.size() == 2);
  assert(incaCoords[0].first == 36 && incaCoords[0].second == 52);
  assert(incaCoords[1].first == 40 && incaCoords[1].second == 60);

  // Verify WOODCUT.TXT.EXT override
  const auto *woodcut = gd.getWoodcutText().getEntry("WOODCUT");
  assert(woodcut != nullptr);
  assert(woodcut->lines.size() >= 2);
  assert(woodcut->lines[1].getPlainText() == "BRAVE NEW WORLD");

  // Verify LabelManager::loadFromFile merges companion LABELS.TXT.EXT
  dir.writeFile("assets/LABELS.TXT.EXT",
                "@MISC\n@INHERIT\nCustom Label\n@END\n");
  Viceroy::LabelManager lm;
  assert(lm.loadFromFile((dir.path / "assets/LABELS.TXT").string()));
  assert(lm.getMiscLabel(3) == "None");
  assert(lm.getMiscLabel(4) == "Custom Label");
}

void test_action_id_roundtrip() {
  for (int i = 0; i <= static_cast<int>(Viceroy::ActionId::EndTurn); ++i) {
    const auto id = static_cast<Viceroy::ActionId>(i);
    const auto name = Viceroy::actionIdName(id);
    assert(!name.empty());
    const auto parsed = Viceroy::actionIdFromName(name);
    assert(parsed.has_value() && *parsed == id);
  }

  const auto lower = Viceroy::actionIdFromName("opengameoptionsdialog");
  assert(lower.has_value() &&
         *lower == Viceroy::ActionId::OpenGameOptionsDialog);
  assert(!Viceroy::actionIdFromName("NonExistentAction").has_value());
}

void test_gamemenu_extensions_and_layout() {
  Colonize::TextParser parser;
  auto base = parser.parse("@GAME\n"
                           "~GAME\n"
                           "  Game Options\n"
                           "  Colony Report Options\n"
                           "  Sound Options\n"
                           "  Pick Music\n"
                           "  Save Game\n"
                           "  Load Game\n"
                           "  DECLARE INDEPENDENCE\n"
                           "  Retire\n"
                           "  Exit to DOS\n"
                           "@PEDIA\n"
                           "~COLONIZOPEDIA\n"
                           "  Cargo Types\n"
                           "@END\n");

  auto overlay =
      parser.parse("@GAME\n"
                   "@INHERIT\n"
                   "@after=Sound Options\n"
                   "  ~Quick Save @id=quick_save @action=OpenSaveGameDialog\n"
                   "@before=Exit to DOS\n"
                   "  Viceroy ~About @id=about_item @dialog=ABOUT_BOX\n"
                   "  ~Custom Hook @id=custom_hook @action=MyCustomHandler\n"
                   "@MODS\n"
                   "~MODS\n"
                   "  ~Mod Panel @id=mod_panel @dialog=MOD_DIALOG\n"
                   "@END\n");

  base.mergeFrom(overlay);

  MockScreen screen;
  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);
  screen.setRenderer(renderer);

  Viceroy::GameMenu menu(screen);
  menu.initialize(base);

  const auto &sections = menu.getSections();
  assert(sections.size() == 3);
  assert(sections[0].name == "GAME");
  assert(sections[1].name == "PEDIA");
  assert(sections[2].name == "MODS");

  // Verify classic Exit to DOS kept its original ActionId despite earlier
  // insertions
  const auto &gameItems = sections[0].items;
  assert(gameItems.size() == 12);
  assert(gameItems[3].id == "quick_save");
  assert(gameItems[3].action == Viceroy::ActionId::OpenSaveGameDialog);
  assert(gameItems[9].id == "about_item");
  assert(gameItems[9].dialogName == "ABOUT_BOX");
  assert(gameItems[10].id == "custom_hook");
  assert(gameItems[10].customAction == "MyCustomHandler");
  assert(gameItems[11].label == "Exit to DOS");
  assert(gameItems[11].action == Viceroy::ActionId::OpenExitToDosDialog);

  // Trigger extended menu item by Alt+G -> hotkey 'a'
  SDL_Event openGame{};
  openGame.type = SDL_KEYDOWN;
  openGame.key.keysym.sym = SDLK_g;
  openGame.key.keysym.mod = KMOD_ALT;
  assert(menu.handleEvent(openGame).consumed);
  assert(menu.isOpen());

  SDL_Event pressA{};
  pressA.type = SDL_KEYDOWN;
  pressA.key.keysym.sym = SDLK_a;
  auto resA = menu.handleEvent(pressA);
  assert(resA.consumed);
  assert(resA.dialogName == "ABOUT_BOX");
  assert(resA.itemId == "about_item");
  assert(!menu.isOpen());

  // Disable item by ID and ensure hotkey no longer fires trigger
  assert(menu.setItemEnabled("custom_hook", false));
  assert(menu.handleEvent(openGame).consumed);
  SDL_Event pressC{};
  pressC.type = SDL_KEYDOWN;
  pressC.key.keysym.sym = SDLK_c;
  auto resC = menu.handleEvent(pressC);
  assert(resC.consumed);
  assert(resC.customAction.empty());
  assert(!resC.action.has_value());
  menu.close();

  // Open MODS (section after PEDIA) via Alt+M and verify render/layout doesn't
  // clip off-screen
  SDL_Event openMods{};
  openMods.type = SDL_KEYDOWN;
  openMods.key.keysym.sym = SDLK_m;
  openMods.key.keysym.mod = KMOD_ALT;
  assert(menu.handleEvent(openMods).consumed);
  assert(menu.isOpen());
  menu.render(renderer);

  // Press Enter on MODS item 0
  SDL_Event enter{};
  enter.type = SDL_KEYDOWN;
  enter.key.keysym.sym = SDLK_RETURN;
  auto resMod = menu.handleEvent(enter);
  assert(resMod.consumed);
  assert(resMod.dialogName == "MOD_DIALOG");
  assert(resMod.itemId == "mod_panel");

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

void test_dialog_extensions_and_id_binding() {
  Colonize::TextParser parser;
  auto base = parser.parse("@GAMEOPTIONS\n"
                           "@width=190\n"
                           "@checkbox\n"
                           "Set Game Options\n"
                           "@options\n"
                           "Show ~Indian Moves\n"
                           "Show ~Foreign Moves\n"
                           "Fast Piece ~Slide\n"
                           "~End of Turn\n"
                           "~Autosave\n"
                           "~Combat Analysis\n"
                           "Water Color C~ycling\n"
                           "~Tutorial Hints\n"
                           "@END\n");

  auto overlay =
      parser.parse("@GAMEOPTIONS\n"
                   "@INHERIT\n"
                   "@id=smooth_zoom\n"
                   "Smooth ~Zoom\n"
                   "@CUSTOM_ALERT\n"
                   "@width=220\n"
                   "@advisor=colony\n"
                   "@smallfont\n"
                   "Greetings, %STRING0!\n"
                   "@options\n"
                   "Open ~Next @id=open_next @dialog=SECOND_ALERT\n"
                   "Run ~Save @id=run_save @action=OpenSaveGameDialog\n"
                   "@SECOND_ALERT\n"
                   "@portrait=MYR0.SS\n"
                   "Second alert\n"
                   "@NO_PORTRAIT\n"
                   "@advisor=none\n"
                   "Plain box\n"
                   "@END\n");

  base.mergeFrom(overlay);

  Viceroy::DialogManager dm;
  dm.loadFromTextFile(base);

  auto optsDlg = dm.createDialog("GAMEOPTIONS");
  assert(optsDlg != nullptr);
  assert(optsDlg->isCheckbox());
  assert(optsDlg->getOptions().size() == 9);
  assert(optsDlg->findOptionIndexById("smooth_zoom") == 8);
  assert(optsDlg->setOptionCheckedById("smooth_zoom", true));
  assert(optsDlg->isOptionCheckedById("smooth_zoom"));
  // Classic option indices 0..7 unchanged
  assert(optsDlg->getOptions()[0].text == "Show ~Indian Moves");
  assert(optsDlg->getOptions()[7].text == "~Tutorial Hints");

  auto customDlg = dm.createDialog("CUSTOM_ALERT");
  assert(customDlg != nullptr);
  assert(customDlg->getPortraitAsset() == "MSS5.SS");
  assert(customDlg->useSmallFont());
  customDlg->setPlaceholder("%STRING0", "Governor");
  auto processed = customDlg->getProcessedLines();
  assert(processed.size() == 1);
  assert(processed[0].getPlainText() == "Greetings, Governor!");
  assert(customDlg->getOptions()[0].id == "open_next");
  assert(customDlg->getOptions()[0].dialog == "SECOND_ALERT");
  assert(customDlg->getOptions()[1].id == "run_save");
  assert(customDlg->getOptions()[1].action == "OpenSaveGameDialog");

  auto secondDlg = dm.createDialog("SECOND_ALERT");
  assert(secondDlg != nullptr);
  assert(secondDlg->getPortraitAsset() == "MYR0.SS");

  auto noPortraitDlg = dm.createDialog("NO_PORTRAIT");
  assert(noPortraitDlg != nullptr);
  assert(noPortraitDlg->getPortraitAsset().empty());
}

void test_real_assets_non_regression() {
  const std::string assetsDir = ViceroyTest::getAssetsDirString();
  if (assetsDir.empty() || !std::filesystem::exists(assetsDir + "GAME.TXT")) {
    return;
  }
  Colonize::GameData gd;
  assert(gd.load(assetsDir));
  assert(!gd.getUnits().empty());
  assert(!gd.getBuildings().empty());
  assert(gd.hasGameEntry("GAMEOPTIONS"));
  assert(gd.hasGameEntry("COLONYOPTIONS"));
  assert(gd.getMenu().hasEntry("GAME"));
  assert(gd.getMenu().hasEntry("PEDIA"));
}

void test_builtin_extensions_viceroy_options() {
  const std::string assetsDir = ViceroyTest::getAssetsDirString();
  if (assetsDir.empty() || !std::filesystem::exists(assetsDir + "GAME.TXT") ||
      !std::filesystem::exists("extensions/MENU.TXT.EXT") ||
      !std::filesystem::exists("extensions/GAME.TXT.EXT") ||
      !std::filesystem::exists("extensions/LABELS.TXT.EXT")) {
    return;
  }

  Colonize::ExtensionLoadOptions opts;
  opts.builtinOverlayDirs = {"extensions"};

  Colonize::GameData gd;
  assert(gd.load(assetsDir, opts));

  // Verify extensions/LABELS.TXT.EXT appends "Pacific" at @MISC[221],
  // "Waiting for your turn" at @MISC[222], and "(Press space to skip)" at @MISC[223]
  Viceroy::LabelManager lm;
  lm.loadFromTextFile(gd.getLabels());
  assert(lm.getMiscLabel(221) == "Pacific");
  assert(lm.getMiscLabel(222) == "Waiting for your turn");
  assert(lm.getMiscLabel(223) == "(Press space to skip)");
  assert(Viceroy::SidePanelWidget::getWaitingForTurnLabel(&lm, &gd) ==
         "Waiting for your turn");
  assert(Viceroy::SidePanelWidget::getPressSpaceToSkipLabel(&lm, &gd) ==
         "(Press space to skip)");

  MockScreen screen;
  Viceroy::GameMenu menu(screen);
  menu.initialize(gd.getMenu());

  const auto &sections = menu.getSections();
  assert(!sections.empty() && sections[0].name == "GAME");
  const auto &gameItems = sections[0].items;

  // Sound Options is index 2; Viceroy Options is inserted right after at index
  // 3
  assert(gameItems.size() == 10);
  assert(gameItems[2].label == "Sound Options");
  assert(gameItems[3].id == "viceroy_options");
  assert(gameItems[3].dialogName == "VICEROYOPTIONS");
  assert(gameItems[3].enabled);
  assert(gameItems[9].label == "Exit to DOS");
  assert(gameItems[9].action == Viceroy::ActionId::OpenExitToDosDialog);

  // Verify @BEGINMENU overlay inserts Viceroy Options directly above View Hall
  // of Fame
  Viceroy::DialogManager dm;
  dm.loadFromTextFile(gd.getGameText());
  auto beginMenuDlg = dm.createDialog("BEGINMENU");
  assert(beginMenuDlg != nullptr);
  assert(beginMenuDlg->getOptions().size() == 6);
  assert(beginMenuDlg->getOptions()[4].id == "viceroy_options");
  assert(beginMenuDlg->getOptions()[4].dialog == "VICEROYOPTIONS");
  assert(beginMenuDlg->findOptionIndexById("viceroy_options") == 4);
  assert(beginMenuDlg->getOptions()[5].text.find("Hall of Fame") !=
         std::string::npos);

  // Verify @VICEROYOPTIONS grouped hub and 5 category sub-dialogs
  auto hubDlg = dm.createDialog("VICEROYOPTIONS");
  assert(hubDlg != nullptr);
  assert(hubDlg->getOptions().size() == 5);
  assert(hubDlg->findOptionIndexById("menu_display") == 0);
  assert(hubDlg->getOptions()[0].dialog == "VICEROY_DISPLAY");
  assert(hubDlg->findOptionIndexById("menu_controls") == 1);
  assert(hubDlg->getOptions()[1].dialog == "VICEROY_CONTROLS");
  assert(hubDlg->findOptionIndexById("menu_audio") == 2);
  assert(hubDlg->getOptions()[2].dialog == "VICEROY_AUDIO");
  assert(hubDlg->findOptionIndexById("menu_gameplay") == 3);
  assert(hubDlg->getOptions()[3].dialog == "VICEROY_GAMEPLAY");
  assert(hubDlg->findOptionIndexById("menu_paths") == 4);
  assert(hubDlg->getOptions()[4].dialog == "VICEROY_PATHS");

  auto displayDlg = dm.createDialog("VICEROY_DISPLAY");
  assert(displayDlg != nullptr && displayDlg->isCheckbox() &&
         displayDlg->hasDropdownOptions());
  assert(displayDlg->findOptionIndexById("ui_scale") == 0);
  assert(displayDlg->findOptionIndexById("window_resolution") == 1);
  assert(displayDlg->findOptionIndexById("fullscreen") == 2);
  assert(displayDlg->findOptionIndexById("pixel_aspect") == 3);
  assert(displayDlg->findOptionIndexById("scaling_filter") == 4);
  assert(displayDlg->findOptionIndexById("vsync") == 5);
  assert(displayDlg->findOptionIndexById("windowed_subscreens") == 6);
  assert(displayDlg->getOptions()[3].isDropdown());
  assert(displayDlg->getOptions()[3].choices.size() == 2);

  auto controlsDlg = dm.createDialog("VICEROY_CONTROLS");
  assert(controlsDlg != nullptr && controlsDlg->isCheckbox() &&
         controlsDlg->hasDropdownOptions());
  assert(controlsDlg->findOptionIndexById("edge_scroll") == 0);
  assert(controlsDlg->findOptionIndexById("edge_scroll_speed") == 1);
  assert(controlsDlg->findOptionIndexById("animation_speed") == 2);
  assert(controlsDlg->findOptionIndexById("smooth_zoom") == 3);
  assert(controlsDlg->findOptionIndexById("skip_intro") == 4);

  auto audioDlg = dm.createDialog("VICEROY_AUDIO");
  assert(audioDlg != nullptr && audioDlg->isCheckbox() &&
         audioDlg->hasDropdownOptions() && audioDlg->hasTypedInputOptions());
  assert(audioDlg->findOptionIndexById("master_volume") == 0);
  assert(audioDlg->findOptionIndexById("music_volume") == 1);
  assert(audioDlg->findOptionIndexById("sfx_volume") == 2);
  assert(audioDlg->findOptionIndexById("music_echo") == 3);
  assert(audioDlg->findOptionIndexById("use_custom_soundfont") == 4);
  assert(audioDlg->findOptionIndexById("soundfont") == 5);
  assert(audioDlg->getOptions()[3].isCheckboxControl(audioDlg->isCheckbox()));
  assert(audioDlg->getOptions()[4].isCheckboxControl(audioDlg->isCheckbox()));
  assert(audioDlg->getOptions()[5].controlType ==
         Colonize::OptionControlType::FileInput);
  assert(!audioDlg->getOptions()[5].isCheckboxControl(audioDlg->isCheckbox()));

  auto gameplayDlg = dm.createDialog("VICEROY_GAMEPLAY");
  assert(gameplayDlg != nullptr && gameplayDlg->isCheckbox() &&
         gameplayDlg->hasDropdownOptions());
  assert(gameplayDlg->findOptionIndexById("enforce_classic_limits") == 0);
  assert(gameplayDlg->findOptionIndexById("allow_river_navigation") == 1);
  assert(gameplayDlg->findOptionIndexById("allow_abandon_fortified_colony") == 2);
  assert(gameplayDlg->findOptionIndexById("unit_move_speed_ms") == 3);
  assert(gameplayDlg->findOptionIndexById("unit_fast_move_speed_ms") == 4);
  assert(gameplayDlg->findOptionIndexById("foreign_move_sight_radius") == 5);
  assert(gameplayDlg->getOptions()[3].isDropdown());
  assert(gameplayDlg->getOptions()[4].isDropdown());
  assert(gameplayDlg->getOptions()[5].isDropdown());
  assert(gameplayDlg->findOptionById("max_units") == nullptr);
  assert(gameplayDlg->findOptionById("max_colonies") == nullptr);

  auto pathsDlg = dm.createDialog("VICEROY_PATHS");
  assert(pathsDlg != nullptr && !pathsDlg->isCheckbox() &&
         pathsDlg->hasTypedInputOptions());
  assert(pathsDlg->findOptionIndexById("assets_path") == 0);
  assert(pathsDlg->getOptions()[0].controlType ==
         Colonize::OptionControlType::DirectoryInput);
  assert(pathsDlg->findOptionIndexById("saves_path") == 1);
  assert(pathsDlg->getOptions()[1].controlType ==
         Colonize::OptionControlType::DirectoryInput);

  const auto *saveLabelsEntry = dm.getEntry("VICEROY_SAVE_LABELS");
  assert(saveLabelsEntry != nullptr && saveLabelsEntry->lines.size() == 3);
  assert(saveLabelsEntry->lines[0].getPlainText() == "New Viceroy Save...");
  assert(saveLabelsEntry->lines[1].getPlainText() == "[VSV]");
  assert(saveLabelsEntry->lines[2].getPlainText() == "[AUTO]");

  auto newSaveDlg = dm.createDialog("VICEROY_NEWSAVE");
  assert(newSaveDlg != nullptr && newSaveDlg->hasTypedInputOptions());
  assert(newSaveDlg->findOptionIndexById("save_name") == 0);
  assert(newSaveDlg->getOptions()[0].controlType ==
         Colonize::OptionControlType::Input);

  auto deleteSaveDlg = dm.createDialog("VICEROY_DELETESAVE");
  assert(deleteSaveDlg != nullptr && deleteSaveDlg->getOptions().size() == 2);
  assert(deleteSaveDlg->findOptionIndexById("cancel_delete") == 0);
  assert(deleteSaveDlg->findOptionIndexById("confirm_delete") == 1);

  auto overwriteSaveDlg = dm.createDialog("VICEROY_OVERWRITESAVE");
  assert(overwriteSaveDlg != nullptr &&
         overwriteSaveDlg->getOptions().size() == 2);
  assert(overwriteSaveDlg->findOptionIndexById("cancel_overwrite") == 0);
  assert(overwriteSaveDlg->findOptionIndexById("confirm_overwrite") == 1);
}

void test_client_config_roundtrip() {
  TempDir dir("client_config");
  const std::string cfgPath = (dir.path / "nested/viceroy.cfg").string();

  // Missing config file loads cleanly with defaults
  Viceroy::ClientConfig cfg;
  assert(cfg.load(cfgPath));
  assert(cfg.getUiScale() == 0);
  assert(!cfg.isFullscreen());
  assert(cfg.getWindowWidth() == 640);
  assert(cfg.getWindowHeight() == 400);
  assert(cfg.getPixelAspectMode() == Viceroy::PixelAspectMode::Square);
  assert(cfg.getScalingFilterMode() == Viceroy::ScalingFilterMode::Nearest);
  assert(cfg.isVSyncEnabled() == true);
  assert(cfg.getEdgeScrollMode() == Viceroy::EdgeScrollMode::Always);
  assert(cfg.getEdgeScrollSpeed() == Viceroy::EdgeScrollSpeed::Normal);
  assert(cfg.getUnitAnimationSpeed() == Viceroy::UnitAnimationSpeed::Classic);
  assert(cfg.isSkipOpeningCinematicEnabled() == false);
  assert(cfg.getMasterVolumePercent() == 100);
  assert(cfg.getMusicVolumePercent() == 75);
  assert(cfg.getSfxVolumePercent() == 75);
  assert(!cfg.isUseCustomSoundFontEnabled());
  assert(cfg.getSoundFontPath().empty());
  assert(cfg.getAssetsPath().empty());
  assert(cfg.getSavesPath().empty());
  assert(!cfg.getEffectiveSavesDir().empty());
  assert(cfg.getVsvAutosaveSlots() == 5);
  assert(!cfg.isSmoothMouseWheelZoomEnabled());
  assert(!cfg.isWindowedSubScreensEnabled());
  assert(!Viceroy::ClientConfig::defaultSavesDir().empty());

#ifndef _WIN32
  {
    const char *prevEnv = std::getenv("VICEROY_SAVES_PATH");
    const std::string savedEnv = prevEnv ? prevEnv : "";
    const std::string envSavesDir = (dir.path / "env_saves").string();
    setenv("VICEROY_SAVES_PATH", envSavesDir.c_str(), 1);
    assert(Viceroy::ClientConfig::defaultSavesDir() == envSavesDir);
    assert(cfg.getEffectiveSavesDir() == envSavesDir);
    if (prevEnv != nullptr) {
      setenv("VICEROY_SAVES_PATH", savedEnv.c_str(), 1);
    } else {
      unsetenv("VICEROY_SAVES_PATH");
    }
  }
#endif

#ifndef _WIN32
  {
    const char *prevAssetsEnv = std::getenv("VICEROY_ASSETS_PATH");
    const std::string savedAssetsEnv = prevAssetsEnv ? prevAssetsEnv : "";
    const char *prevCfgEnv = std::getenv("VICEROY_CONFIG_PATH");
    const std::string savedCfgEnv = prevCfgEnv ? prevCfgEnv : "";

    unsetenv("VICEROY_ASSETS_PATH");
    assert(cfg.resolveAssetsPath("", (dir.path / "no_default_assets").string())
               .empty());
    assert(!Viceroy::ClientConfig::defaultAssetsDir().empty());

    Viceroy::ClientConfig precCfg;
    precCfg.setAssetsPath("/cfg/colonization");
    assert(precCfg.resolveAssetsPath().empty() == false);
    assert(precCfg.resolveAssetsPath() == "/cfg/colonization");

    setenv("VICEROY_ASSETS_PATH", "/env/colonization", 1);
    assert(precCfg.resolveAssetsPath() == "/env/colonization");
    assert(precCfg.resolveAssetsPath("/cli/colonization") ==
           "/cli/colonization");
    assert(Viceroy::ClientConfig::loadDefaultAssetsPath() ==
           "/env/colonization");

    unsetenv("VICEROY_ASSETS_PATH");
    const std::string tempCfgPath =
        (dir.path / "default_assets_test.cfg").string();
    assert(precCfg.save(tempCfgPath));
    setenv("VICEROY_CONFIG_PATH", tempCfgPath.c_str(), 1);
    assert(Viceroy::ClientConfig::loadDefaultAssetsPath() ==
           "/cfg/colonization");

    if (prevCfgEnv != nullptr) {
      setenv("VICEROY_CONFIG_PATH", savedCfgEnv.c_str(), 1);
    } else {
      unsetenv("VICEROY_CONFIG_PATH");
    }
    if (prevAssetsEnv != nullptr) {
      setenv("VICEROY_ASSETS_PATH", savedAssetsEnv.c_str(), 1);
    } else {
      unsetenv("VICEROY_ASSETS_PATH");
    }
  }
#endif

  cfg.setUiScale(3);
  cfg.setFullscreen(true);
  cfg.setWindowSize(2560, 1080);
  cfg.setPixelAspectMode(Viceroy::PixelAspectMode::Crt4x3);
  cfg.setScalingFilterMode(Viceroy::ScalingFilterMode::Linear);
  cfg.setVSyncEnabled(false);
  cfg.setEdgeScrollMode(Viceroy::EdgeScrollMode::FullscreenOnly);
  cfg.setEdgeScrollSpeed(Viceroy::EdgeScrollSpeed::Fast);
  cfg.setUnitAnimationSpeed(Viceroy::UnitAnimationSpeed::Instant);
  cfg.setSkipOpeningCinematicEnabled(true);
  cfg.setMasterVolumePercent(50);
  cfg.setMusicVolumePercent(25);
  cfg.setSfxVolumePercent(100);
  cfg.setUseCustomSoundFontEnabled(true);
  cfg.setSoundFontPath("soundfonts/Custom.sf2");
  cfg.setAssetsPath("/tmp/viceroy_assets");
  cfg.setSavesPath("/tmp/viceroy_saves");
  cfg.setVsvAutosaveSlots(8);
  cfg.setSmoothMouseWheelZoomEnabled(true);
  cfg.setWindowedSubScreensEnabled(true);
  cfg.setCustomBool("custom_flag", true);
  cfg.setCustomString("theme_mode", "classic");
  assert(cfg.save());

  Viceroy::ClientConfig reloaded;
  assert(reloaded.load(cfgPath));
  assert(reloaded.getUiScale() == 3);
  assert(reloaded.isFullscreen() == true);
  assert(reloaded.getWindowWidth() == 2560);
  assert(reloaded.getWindowHeight() == 1080);
  assert(reloaded.getPixelAspectMode() == Viceroy::PixelAspectMode::Crt4x3);
  assert(reloaded.getScalingFilterMode() == Viceroy::ScalingFilterMode::Linear);
  assert(reloaded.isVSyncEnabled() == false);
  assert(reloaded.getEdgeScrollMode() ==
         Viceroy::EdgeScrollMode::FullscreenOnly);
  assert(reloaded.getEdgeScrollSpeed() == Viceroy::EdgeScrollSpeed::Fast);
  assert(reloaded.getUnitAnimationSpeed() ==
         Viceroy::UnitAnimationSpeed::Instant);
  assert(reloaded.isSkipOpeningCinematicEnabled() == true);
  assert(reloaded.getMasterVolumePercent() == 50);
  assert(reloaded.getMusicVolumePercent() == 25);
  assert(reloaded.getSfxVolumePercent() == 100);
  assert(reloaded.isUseCustomSoundFontEnabled() == true);
  assert(reloaded.getSoundFontPath() == "soundfonts/Custom.sf2");
  assert(reloaded.getAssetsPath() == "/tmp/viceroy_assets");
  assert(reloaded.getSavesPath() == "/tmp/viceroy_saves");
  assert(reloaded.getEffectiveSavesDir() == "/tmp/viceroy_saves");
  assert(reloaded.getVsvAutosaveSlots() == 8);
  reloaded.setVsvAutosaveSlots(99);
  assert(reloaded.getVsvAutosaveSlots() == 20);
  reloaded.setVsvAutosaveSlots(0);
  assert(reloaded.getVsvAutosaveSlots() == 1);
  assert(reloaded.isSmoothMouseWheelZoomEnabled());
  assert(reloaded.isWindowedSubScreensEnabled());
  assert(reloaded.getCustomBool("custom_flag") == true);
  assert(reloaded.getCustomString("theme_mode") == "classic");

  // Legacy config containing soundfont without use_custom_soundfont
  // auto-enables custom mode
  const std::string legacyPath = (dir.path / "legacy.cfg").string();
  dir.writeFile("legacy.cfg", "[audio]\nsoundfont = legacy.sf2\n");
  Viceroy::ClientConfig legacyCfg;
  assert(legacyCfg.load(legacyPath));
  assert(legacyCfg.getSoundFontPath() == "legacy.sf2");
  assert(legacyCfg.isUseCustomSoundFontEnabled() == true);
}

void test_savegame_extension_trailer_and_vanilla_parity() {
  TempDir dir("sav_ext");
  const std::string vanillaPath = (dir.path / "VANILLA.SAV").string();
  const std::string extSavPath = (dir.path / "EXTENDED.SAV").string();
  const std::string extVsvPath = (dir.path / "EXTENDED.VSV").string();

  // 1. Default extensions write ZERO trailer bytes (vanilla parity)
  auto defaultState = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Vanilla");
  assert(defaultState != nullptr);
  assert(!defaultState->hasNonDefaultExtensions());
  assert(defaultState->isClassicSavCompatible());
  assert(!defaultState->requiresNativeSaveFormat());
  auto vanillaSaveRes = Viceroy::saveGameToFile(*defaultState, vanillaPath);
  assert(vanillaSaveRes.status == Viceroy::SaveGameStatus::Success);

  Colonize::SaveGame rawVanilla;
  assert(rawVanilla.load(vanillaPath));
  assert(!rawVanilla.hasExtensionBlock());
  assert(!rawVanilla.isVsvFormat());
  assert(rawVanilla.getExtensions().enforceClassicLimits == true);

  auto loadedVanilla = Viceroy::loadSaveGameFromFile(vanillaPath);
  assert(loadedVanilla.status == Viceroy::LoadSaveGameStatus::Success);
  assert(loadedVanilla.gameState->isEnforceClassicLimitsEnabled() == true);
  assert(loadedVanilla.gameState->isRiverNavigationAllowed() == false);
  assert(loadedVanilla.gameState->isClassicSavCompatible());

  // 2. Non-classic state refuses .SAV routing in saveGameToFile and routes
  // cleanly to .VSV;
  //    explicit legacy "VCRYEXT\0" .SAV round-trip still works for
  //    compatibility.
  auto extState = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Explorer, Colonize::Nation::French, "Extended");
  assert(extState != nullptr);
  extState->setEnforceClassicLimitsEnabled(false);
  extState->setMaxUnits(500);
  extState->setMaxColonies(120);
  extState->setRiverNavigationAllowed(true);
  extState->setCustomBoolOption("experimental_rule", true);
  extState->setCustomIntOption("seed_bias", 42);
  assert(extState->isClassicSavIncompatible());
  assert(extState->requiresNativeSaveFormat());

  for (int i = 0; i < 310; ++i) {
    Colonize::UnitData u{};
    u.x = static_cast<uint8_t>(10 + (i % 30));
    u.y = static_cast<uint8_t>(10 + (i / 30));
    u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    u.owner = static_cast<uint8_t>(Colonize::Nation::French);
    u.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    u.homeSettlementIdx = -1;
    u.transportChain.prevUnitIdx = -1;
    u.transportChain.nextUnitIdx = -1;
    assert(extState->canCreateUnit());
    extState->addUnit(u);
  }
  assert(extState->getUnits().size() == 310);
  assert(extState->getClassicSavIncompatibleFlag());

  // saveGameToFile must block writing an incompatible state to .SAV
  auto blockedSavRes = Viceroy::saveGameToFile(*extState, extSavPath);
  assert(blockedSavRes.status == Viceroy::SaveGameStatus::Error);
  assert(!std::filesystem::exists(extSavPath));

  // saveGameToFile succeeds when routed to .VSV
  auto extVsvRes = Viceroy::saveGameToFile(*extState, extVsvPath);
  assert(extVsvRes.status == Viceroy::SaveGameStatus::Success);
  assert(std::filesystem::exists(extVsvPath));

  // Legacy "VCRYEXT\0" .SAV serialization/deserialization still works cleanly
  assert(extState->toSaveGame().saveSav(extSavPath));
  assert(std::filesystem::file_size(extSavPath) >
         std::filesystem::file_size(vanillaPath));

  Viceroy::SaveSlotSummary summary;
  assert(Viceroy::readSaveSlotSummary(extSavPath, summary));
  assert(summary.leaderName == "Extended");
  assert(!summary.isVsv());

  auto loadedExt = Viceroy::loadSaveGameFromFile(extSavPath);
  assert(loadedExt.status == Viceroy::LoadSaveGameStatus::Success);
  assert(loadedExt.gameState != nullptr);
  assert(loadedExt.gameState->getUnits().size() == 310);
  assert(loadedExt.gameState->isEnforceClassicLimitsEnabled() == false);
  assert(loadedExt.gameState->getMaxUnits() == 500);
  assert(loadedExt.gameState->getMaxColonies() == 120);
  assert(loadedExt.gameState->isRiverNavigationAllowed() == true);
  assert(loadedExt.gameState->getCustomBoolOption("experimental_rule") == true);
  assert(loadedExt.gameState->getCustomIntOption("seed_bias") == 42);
  assert(loadedExt.gameState->isClassicSavIncompatible());

  // 3. Corrupted payload byte must fail CRC32 validation
  std::ifstream in(extSavPath, std::ios::binary);
  std::vector<char> bytes((std::istreambuf_iterator<char>(in)),
                          std::istreambuf_iterator<char>());
  in.close();
  assert(!bytes.empty());
  bytes.back() ^= 0x55;
  const std::string corruptPath = (dir.path / "CORRUPT.SAV").string();
  {
    std::ofstream out(corruptPath, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
  }
  Colonize::SaveGame corruptSave;
  assert(!corruptSave.load(corruptPath));
  Viceroy::SaveSlotSummary corruptSummary;
  assert(!Viceroy::readSaveSlotSummary(corruptPath, corruptSummary));

  // 4. Explicit max_colonies=100 while enforce_classic_limits=false honors 100,
  // and units clamp at MAX_VSV_UNITS
  extState->setMaxColonies(100);
  extState->setMaxUnits(99999);
  assert(extState->getEffectiveMaxColonies() == 100);
  assert(extState->getEffectiveMaxUnits() == Colonize::MAX_VSV_UNITS);
}

void test_vsv_native_save_format_and_dialogs() {
  TempDir dir("vsv_native");
  const std::string assetsDir = ViceroyTest::getAssetsDirString();
  std::string extDir;
  for (const auto *candidate : {"extensions", "../extensions",
                                "../../extensions", "build/extensions"}) {
    if (std::filesystem::exists(std::filesystem::path(candidate) /
                                "GAME.TXT.EXT")) {
      extDir = candidate;
      break;
    }
  }
  Colonize::GameData gd;
  Viceroy::LabelManager lm;
  if (!assetsDir.empty()) {
    Colonize::ExtensionLoadOptions opts;
    if (!extDir.empty()) {
      opts.builtinOverlayDirs = {extDir};
    }
    assert(gd.load(assetsDir, opts));
    assert(lm.loadFromFile(assetsDir + "/LABELS.TXT"));
  }

  // 1. Auto-latch incompatibility above MAX_UNITS (300) and MAX_COLONIES (100),
  //    widened 16-bit coordinates (>255), explicit EuropeTransitState (no
  //    228..247 aliasing), >127 colonies, and >227x255 map round-trip via .VSV
  auto state = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Governor, Colonize::Nation::Dutch, "NativeLeader");
  assert(state != nullptr);
  assert(!state->getClassicSavIncompatibleFlag());
  state->setEnforceClassicLimitsEnabled(false);
  assert(state->getEffectiveMaxColonies() == Colonize::MAX_VSV_COLONIES);
  assert(state->getEffectiveMaxUnits() == Colonize::MAX_VSV_UNITS);
  state->getMapData().resize(350, 300);

  for (int i = 0; i < 310; ++i) {
    Colonize::UnitData u{};
    u.setMapPosition(static_cast<uint16_t>(5 + (i % 40)),
                     static_cast<uint16_t>(5 + (i / 40)));
    u.type = static_cast<uint8_t>(Colonize::UnitType::Colonist);
    u.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    u.profession = static_cast<uint8_t>(Colonize::Profession::FreeColonist);
    u.homeSettlementIdx = -1;
    u.transportChain.prevUnitIdx = -1;
    u.transportChain.nextUnitIdx = -1;
    assert(state->addUnit(u) >= 0);
  }
  // Unit at (236, 236) on map must NOT alias EuropeTransitState::InEurope, plus
  // >255 map coords
  {
    Colonize::UnitData aliasTest{};
    aliasTest.setMapPosition(236, 236);
    aliasTest.type = static_cast<uint8_t>(Colonize::UnitType::Scout);
    aliasTest.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    aliasTest.homeSettlementIdx = -1;
    aliasTest.transportChain.prevUnitIdx = -1;
    aliasTest.transportChain.nextUnitIdx = -1;
    assert(!aliasTest.isInEuropeOrTransit());
    assert(aliasTest.getEuropeTransitState() ==
           Colonize::EuropeTransitState::None);
    assert(state->addUnit(aliasTest) == 310);

    Colonize::UnitData farUnit{};
    farUnit.setMapPosition(300, 280);
    farUnit.setGotoTarget(320, 290);
    farUnit.homeSettlementIdx = 300;
    farUnit.type = static_cast<uint8_t>(Colonize::UnitType::Soldier);
    farUnit.owner = static_cast<uint8_t>(Colonize::Nation::Dutch);
    farUnit.transportChain.prevUnitIdx = -1;
    farUnit.transportChain.nextUnitIdx = -1;
    assert(state->addUnit(farUnit) == 311);
  }
  for (int c = 0; c < 140; ++c) {
    Colonize::ColonyData col{};
    col.x = static_cast<uint16_t>((c == 139) ? 310 : (4 + (c % 45)));
    col.y = static_cast<uint16_t>((c == 139) ? 275 : (4 + (c / 45)));
    std::snprintf(col.name, sizeof(col.name), "Colony%03d", c);
    col.nation = static_cast<uint8_t>(Colonize::Nation::Dutch);
    col.population = 1;
    assert(state->addColony(col) >= 0);
  }
  {
    Colonize::TribeData farTribe{};
    farTribe.x = 295;
    farTribe.y = 265;
    farTribe.nation = 4;
    farTribe.population = 4;
    state->getTribes().push_back(farTribe);
    state->getHeader().tribeCount =
        static_cast<uint16_t>(state->getTribes().size());
    state->setLastSeaLane(Colonize::Nation::Dutch, 340, 270);
    state->getIndianRelations()[0].capitalX = 290;
    state->getIndianRelations()[0].capitalY = 260;

    auto &tr = state->getTradeRoutes()[0];
    std::snprintf(tr.name, sizeof(tr.name), "Grand Route");
    tr.type = 1;
    tr.entries = 2;
    tr.entry[0].destination = 139;
    tr.entry[1].destination = Colonize::TRADE_ROUTE_DEST_EUROPE;
    state->getHeader().tradeRouteCount = 1;
  }
  assert(state->getUnits().size() == 312);
  assert(state->getColonies().size() == 140);
  assert(state->getClassicSavIncompatibleFlag());
  assert(state->requiresNativeSaveFormat());
  // Packing into classic .SAV must refuse >255 coordinates and >127 colonies
  assert(
      !state->toSaveGame().saveSav((dir.path / "REFUSED_WIDE.SAV").string()));

  const auto assetsSaveDir = dir.path / "assets";
  std::filesystem::create_directories(assetsSaveDir);
  const auto userSavesDir =
      dir.path /
      "user_saves/nested"; // intentionally uncreated; saveVsv must auto-create
  const std::string vsvSlot0 = (userSavesDir / "COLONY00.VSV").string();
  const std::string vsvCustom = (userSavesDir / "CUSTOM_CAMPAIGN.VSV").string();
  const std::string savSlot0 = (assetsSaveDir / "COLONY00.SAV").string();

  auto vsvRes = Viceroy::saveGameToFile(*state, vsvSlot0, &gd, &lm);
  assert(vsvRes.status == Viceroy::SaveGameStatus::Success);
  assert(std::filesystem::exists(userSavesDir));
  assert(Viceroy::saveGameToFile(*state, vsvCustom, &gd, &lm).status ==
         Viceroy::SaveGameStatus::Success);
  assert(Viceroy::saveGameToFile(
             *state, (assetsSaveDir / "STRAY_IN_ASSETS.VSV").string(), &gd, &lm)
             .status == Viceroy::SaveGameStatus::Success);

  Viceroy::SaveSlotSummary vsvSummary;
  assert(Viceroy::readSaveSlotSummary(vsvSlot0, vsvSummary));
  assert(vsvSummary.isVsv());
  assert(vsvSummary.leaderName == "NativeLeader");

  auto reloadedVsv = Viceroy::loadSaveGameFromFile(vsvSlot0);
  assert(reloadedVsv.status == Viceroy::LoadSaveGameStatus::Success);
  assert(reloadedVsv.gameState != nullptr);
  assert(reloadedVsv.gameState->getMapWidth() == 350);
  assert(reloadedVsv.gameState->getMapHeight() == 300);
  assert(reloadedVsv.gameState->getUnits().size() == 312);
  assert(reloadedVsv.gameState->getColonies().size() == 140);
  assert(reloadedVsv.gameState->getUnit(310)->x == 236 &&
         reloadedVsv.gameState->getUnit(310)->y == 236);
  assert(!reloadedVsv.gameState->getUnit(310)->isInEuropeOrTransit());
  assert(reloadedVsv.gameState->getUnit(311)->x == 300 &&
         reloadedVsv.gameState->getUnit(311)->y == 280);
  assert(reloadedVsv.gameState->getUnit(311)->getGotoX() == 320 &&
         reloadedVsv.gameState->getUnit(311)->getGotoY() == 290);
  assert(reloadedVsv.gameState->getUnit(311)->homeSettlementIdx == 300);
  assert(std::string(reloadedVsv.gameState->getColony(139)->name) ==
         "Colony139");
  assert(reloadedVsv.gameState->getColony(139)->x == 310 &&
         reloadedVsv.gameState->getColony(139)->y == 275);
  assert(reloadedVsv.gameState->getTribes().back().x == 295 &&
         reloadedVsv.gameState->getTribes().back().y == 265);
  assert(reloadedVsv.gameState->getLastSeaLaneX(Colonize::Nation::Dutch) ==
         340);
  assert(reloadedVsv.gameState->getLastSeaLaneY(Colonize::Nation::Dutch) ==
         270);
  assert(reloadedVsv.gameState->getIndianRelations()[0].capitalX == 290);
  assert(reloadedVsv.gameState->getIndianRelations()[0].capitalY == 260);
  assert(reloadedVsv.gameState->getTradeRoutes()[0].entry[0].destination ==
         139);
  assert(reloadedVsv.gameState->getTradeRoutes()[0].entry[1].destination ==
         Colonize::TRADE_ROUTE_DEST_EUROPE);
  assert(reloadedVsv.gameState->getClassicSavIncompatibleFlag());
  assert(reloadedVsv.gameState->requiresNativeSaveFormat());

  // Sticky compatibility flag remains true even after disbanding units back
  // below 300
  while (reloadedVsv.gameState->getUnits().size() > 10) {
    reloadedVsv.gameState->removeUnit(
        static_cast<int>(reloadedVsv.gameState->getUnits().size()) - 1);
  }
  assert(reloadedVsv.gameState->getClassicSavIncompatibleFlag());
  assert(Viceroy::saveGameToFile(*reloadedVsv.gameState,
                                 (userSavesDir / "COLONY01.VSV").string(), &gd,
                                 &lm)
             .status == Viceroy::SaveGameStatus::Success);
  assert(Viceroy::saveGameToFile(*reloadedVsv.gameState,
                                 (userSavesDir / "AUTOSAVE_01.VSV").string(),
                                 &gd, &lm)
             .status == Viceroy::SaveGameStatus::Success);
  assert(Viceroy::saveGameToFile(
             *reloadedVsv.gameState,
             (userSavesDir / "AUTOSAVE_DECADE.VSV").string(), &gd, &lm)
             .status == Viceroy::SaveGameStatus::Success);
  assert(Viceroy::saveGameToFile(*reloadedVsv.gameState,
                                 (assetsSaveDir / "BLOCKED.SAV").string(), &gd,
                                 &lm)
             .status == Viceroy::SaveGameStatus::Error);

  // 2. Corrupted .VSV fails CRC32 check & filename helpers
  // sanitize/build/delete properly
  {
    std::ifstream in(vsvSlot0, std::ios::binary);
    std::vector<char> bytes((std::istreambuf_iterator<char>(in)),
                            std::istreambuf_iterator<char>());
    assert(bytes.size() > 32);
    bytes.back() ^= 0x3C;
    const std::string badVsv = (dir.path / "CORRUPT.VSV").string();
    std::ofstream out(badVsv, std::ios::binary);
    out.write(bytes.data(), static_cast<std::streamsize>(bytes.size()));
    out.close();

    Colonize::SaveGame badLoad;
    assert(!badLoad.load(badVsv));
    Viceroy::SaveSlotSummary badSummary;
    assert(!Viceroy::readSaveSlotSummary(badVsv, badSummary));
  }
  assert(Viceroy::sanitizeVsvSaveStem("  New / World: 1492! ") ==
         "New_World_1492");
  assert(Viceroy::sanitizeVsvSaveStem("MY_SAVE.vsv") == "MY_SAVE");
  assert(Viceroy::sanitizeVsvSaveStem("///").empty());
  assert(Viceroy::buildDefaultVsvSaveStem(*state) == "NativeLeader_1492");
  assert(Viceroy::buildVsvAutosaveFilename(*state, 5) == "AUTOSAVE_01.VSV");
  {
    auto turnState = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English,
        "TurnTester");
    assert(turnState != nullptr);
    turnState->getHeader().turn = 4;
    assert(Viceroy::buildVsvAutosaveFilename(*turnState, 5) ==
           "AUTOSAVE_05.VSV");
    turnState->getHeader().year = 1500;
    turnState->getHeader().autumn = 0;
    turnState->getHeader().turn = 8;
    assert(Viceroy::buildVsvAutosaveFilename(*turnState, 5) ==
           "AUTOSAVE_DECADE.VSV");
  }

  // 3. Enumeration separates assets (.SAV only) from user saves dir (.VSV only)
  auto classicState = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Discoverer, Colonize::Nation::English,
      "ClassicLeader");
  assert(classicState != nullptr);
  assert(Viceroy::saveGameToFile(*classicState, savSlot0, &gd, &lm).status ==
         Viceroy::SaveGameStatus::Success);

  // Pure classic campaign saved to .VSV must NOT falsely force native-only mode
  // on reload
  {
    const std::string classicVsvPath = (dir.path / "CLASSIC_PURE.VSV").string();
    assert(Viceroy::saveGameToFile(*classicState, classicVsvPath, &gd, &lm)
               .status == Viceroy::SaveGameStatus::Success);
    auto classicVsvReload = Viceroy::loadSaveGameFromFile(classicVsvPath);
    assert(classicVsvReload.status == Viceroy::LoadSaveGameStatus::Success);
    assert(classicVsvReload.gameState != nullptr);
    assert(!classicVsvReload.gameState->getClassicSavIncompatibleFlag());
    assert(!classicVsvReload.gameState->requiresNativeSaveFormat());
  }

  // Any non-vanilla option forces .VSV save format, and readSaveSlotSummary
  // validates classic-count "VCRYEXT\0" CRC
  {
    auto optState = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English,
        "OptLeader");
    assert(optState != nullptr);
    optState->setRiverNavigationAllowed(true);
    assert(optState->requiresNativeSaveFormat());
    assert(Viceroy::saveGameToFile(
               *optState, (dir.path / "BLOCKED_OPT.SAV").string(), &gd, &lm)
               .status == Viceroy::SaveGameStatus::Error);

    const std::string classicExtSav =
        (dir.path / "CLASSIC_WITH_EXT.SAV").string();
    assert(optState->toSaveGame().saveSav(classicExtSav));
    Viceroy::SaveSlotSummary okSummary;
    assert(Viceroy::readSaveSlotSummary(classicExtSav, okSummary));

    std::ifstream extIn(classicExtSav, std::ios::binary);
    std::vector<char> extBytes((std::istreambuf_iterator<char>(extIn)),
                               std::istreambuf_iterator<char>());
    assert(!extBytes.empty());
    extBytes.back() ^= 0x7A;
    const std::string corruptExtSav =
        (dir.path / "CORRUPT_CLASSIC_EXT.SAV").string();
    {
      std::ofstream extOut(corruptExtSav, std::ios::binary);
      extOut.write(extBytes.data(),
                   static_cast<std::streamsize>(extBytes.size()));
    }
    Viceroy::SaveSlotSummary badExtSummary;
    assert(!Viceroy::readSaveSlotSummary(corruptExtSav, badExtSummary));
  }

  // Empty vsvSavesPath must NOT scan .VSV files inside assetsSaveDir
  auto savOnlySlots =
      Viceroy::enumerateSaveSlots(assetsSaveDir.string(), &gd, &lm, "");
  assert(savOnlySlots.size() == 1);
  assert(!savOnlySlots[0].isVsv() &&
         savOnlySlots[0].filename == "COLONY00.SAV");

  auto loadSlots = Viceroy::enumerateSaveSlots(assetsSaveDir.string(), &gd, &lm,
                                               userSavesDir.string());
  // COLONY00.SAV first, then 3 manual .VSV saves, then 2 autosave .VSV saves
  // (stray .VSV in assets ignored)
  assert(loadSlots.size() == 6);
  assert(!loadSlots[0].isVsv() && loadSlots[0].filename == "COLONY00.SAV");
  for (size_t i = 1; i <= 3; ++i) {
    assert(loadSlots[i].isVsv() && !loadSlots[i].isAutosave);
  }
  for (size_t i = 4; i <= 5; ++i) {
    assert(loadSlots[i].isVsv() && loadSlots[i].isAutosave);
  }

  auto saveSlots = Viceroy::enumerateAllSaveSlots(
      assetsSaveDir.string(), &gd, &lm, /*includeNewVsvAction=*/true,
      userSavesDir.string());
  // 10 .SAV slots (0..9), New Viceroy Save... action (10), followed by 5 .VSV
  // files (11..15)
  assert(saveSlots.size() == 16);
  for (int i = 0; i < 10; ++i) {
    assert(!saveSlots[i].isVsv() && !saveSlots[i].isCreateNewVsv());
  }
  assert(saveSlots[10].isCreateNewVsv() && saveSlots[10].isVsv());
  for (size_t i = 11; i < saveSlots.size(); ++i) {
    assert(saveSlots[i].isVsv() && !saveSlots[i].isCreateNewVsv());
  }

  // Deleting must refuse .SAV files and succeed on .VSV files
  assert(!Viceroy::deleteVsvSaveFile(savSlot0));
  assert(std::filesystem::exists(savSlot0));
  const std::string deleteTargetPath =
      (userSavesDir / "TO_DELETE.VSV").string();
  assert(Viceroy::saveGameToFile(*state, deleteTargetPath, &gd, &lm).status ==
         Viceroy::SaveGameStatus::Success);
  assert(Viceroy::deleteVsvSaveFile(deleteTargetPath));
  assert(!std::filesystem::exists(deleteTargetPath));

  Viceroy::DialogManager dm;
  if (!assetsDir.empty()) {
    dm.loadFromTextFile(gd.getGameText());
  }

  // Save dialog when non-compatible: .SAV disabled, New Viceroy Save & .VSV
  // enabled underneath, default selection on idx 10
  auto saveDlgIncompat = Viceroy::createSaveGameDialog(dm, saveSlots, true);
  assert(saveDlgIncompat != nullptr);
  assert(saveDlgIncompat->getOptions().size() == 16);
  assert(!saveDlgIncompat->getOptions()[0].enabled);
  assert(!saveDlgIncompat->getOptions()[9].enabled);
  assert(saveDlgIncompat->getOptions()[10].enabled);
  assert(saveDlgIncompat->getOptions()[10].id == "new_vsv_save");
  assert(saveDlgIncompat->getOptions()[11].enabled);
  assert(saveDlgIncompat->getOptions()[11].rightText == "[VSV]");
  assert(saveDlgIncompat->getOptions()[14].rightText == "[AUTO]");
  assert(saveDlgIncompat->getSelectedIndex() == 10);

  // Save dialog when classic-compatible: .SAV enabled AND New Viceroy Save /
  // .VSV enabled underneath
  auto saveDlgCompat = Viceroy::createSaveGameDialog(dm, saveSlots, false);
  assert(saveDlgCompat != nullptr);
  assert(saveDlgCompat->getOptions()[0].enabled);
  assert(saveDlgCompat->getOptions()[10].enabled);
  assert(saveDlgCompat->getOptions()[11].enabled);
  assert(saveDlgCompat->getSelectedIndex() == 0);

  // Load dialog marks manual .VSV with [VSV] and autosaves with [AUTO]
  // underneath .SAV entries
  auto loadDlg = Viceroy::createLoadGameDialog(dm, loadSlots);
  assert(loadDlg != nullptr);
  assert(loadDlg->getOptions().size() == 6);
  assert(loadDlg->getOptions()[0].rightText.empty());
  assert(loadDlg->getOptions()[1].rightText == "[VSV]");
  assert(loadDlg->getOptions()[4].rightText == "[AUTO]");

  auto newVsvDlg = Viceroy::createNewVsvSaveDialog(dm, "Dutch_1492");
  assert(newVsvDlg != nullptr && newVsvDlg->hasTypedInputOptions());
  assert(newVsvDlg->getOptionInputTextById("save_name") == "Dutch_1492");

  auto delDlg = Viceroy::createDeleteSaveDialog(dm, saveSlots[11]);
  assert(delDlg != nullptr && delDlg->getOptions().size() == 2);

  // Case-insensitive overwrite collision detection & prompt
  auto existingMatch = Viceroy::findExistingVsvSavePath(userSavesDir.string(),
                                                        "custom_campaign");
  assert(existingMatch.has_value());
  assert(std::filesystem::path(*existingMatch).filename() ==
         "CUSTOM_CAMPAIGN.VSV");
  assert(!Viceroy::findExistingVsvSavePath(userSavesDir.string(),
                                           "BrandNewCampaign")
              .has_value());
  auto overwriteDlg =
      Viceroy::createOverwriteSaveDialog(dm, "CUSTOM_CAMPAIGN.VSV");
  assert(overwriteDlg != nullptr && overwriteDlg->getOptions().size() == 2);

  // 4. Vertical scrolling triggers when total save slots exceed 320x200 screen
  // height
  if (!assetsDir.empty()) {
    for (int extra = 0; extra < 20; ++extra) {
      char nameBuf[32];
      std::snprintf(nameBuf, sizeof(nameBuf), "EXTRA_%02d.VSV", extra);
      assert(Viceroy::saveGameToFile(*state, (userSavesDir / nameBuf).string(),
                                     &gd, &lm)
                 .status == Viceroy::SaveGameStatus::Success);
    }
    auto manySaveSlots = Viceroy::enumerateAllSaveSlots(
        assetsSaveDir.string(), &gd, &lm, /*includeNewVsvAction=*/true,
        userSavesDir.string());
    assert(manySaveSlots.size() == 36);
    auto tallSaveDlg = Viceroy::createSaveGameDialog(dm, manySaveSlots, true);
    assert(tallSaveDlg != nullptr);
    assert(tallSaveDlg->getSelectedIndex() == 10);

    SDL_Surface *surface =
        SDL_CreateRGBSurfaceWithFormat(0, 320, 200, 32, SDL_PIXELFORMAT_RGBA32);
    assert(surface != nullptr);
    SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
    assert(renderer != nullptr);

    auto fm = std::make_shared<Viceroy::FontManager>();
    fm->setAssetsPath(assetsDir);
    assert(fm->loadDefaultPalette());
    assert(fm->loadStandardFonts());

    Viceroy::DialogRenderer dr(renderer, 320, 200);
    dr.setFontManager(fm);
    dr.setPalette(fm->getPalette());

    dr.renderDialog(*tallSaveDlg);
    const auto *font =
        fm->getTinyFont() ? fm->getTinyFont() : fm->getNormalFont();
    assert(font != nullptr);
    const auto layout = dr.calculateDialogLayout(*tallSaveDlg, *font);
    assert(layout.isOptionListScrollable);
    assert(layout.dialogHeight <= 200);
    assert(tallSaveDlg->getLastVisibleOptionCount() > 0);
    assert(tallSaveDlg->getLastVisibleOptionCount() < 36);

    class ScrollModalScreen : public Viceroy::Screen {
    public:
      Viceroy::ScreenResult handleEvent(const SDL_Event &) override {
        return Viceroy::ScreenResult::Continue;
      }
    } modalScreen;
    modalScreen.setDialogRenderer(&dr);

    const int beforeScroll = tallSaveDlg->getScrollOffset();
    SDL_Event wheel{};
    wheel.type = SDL_MOUSEWHEEL;
    wheel.wheel.y = -1;
    assert(modalScreen.handleModalDialog(wheel, *tallSaveDlg));
    if (beforeScroll < 36 - tallSaveDlg->getLastVisibleOptionCount()) {
      assert(tallSaveDlg->getScrollOffset() == beforeScroll + 1);
    }

    // Clicking an Input option focuses it without invoking
    // activation/submission
    auto clickInputDlg = Viceroy::createNewVsvSaveDialog(dm, "ClickTest");
    assert(clickInputDlg != nullptr);
    clickInputDlg->setSelectedIndex(1); // confirm_save
    dr.renderDialog(*clickInputDlg);
    const auto *normFont = fm->getNormalFont();
    assert(normFont != nullptr);
    const auto inputLayout =
        dr.calculateDialogLayout(*clickInputDlg, *normFont);
    int clickX = -1;
    int clickY = -1;
    for (int y = inputLayout.dialogY;
         y < inputLayout.dialogY + inputLayout.dialogHeight && clickX < 0;
         y += 2) {
      for (int x = inputLayout.dialogX;
           x < inputLayout.dialogX + inputLayout.dialogWidth; x += 4) {
        if (dr.getOptionIndexAtPoint(*clickInputDlg, x, y) == 0) {
          clickX = x;
          clickY = y;
          break;
        }
      }
    }
    assert(clickX >= 0 && clickY >= 0);
    int activatedCount = 0;
    SDL_Event mouseDown{};
    mouseDown.type = SDL_MOUSEBUTTONDOWN;
    mouseDown.button.button = SDL_BUTTON_LEFT;
    mouseDown.button.x = clickX;
    mouseDown.button.y = clickY;
    assert(modalScreen.handleModalDialog(mouseDown, *clickInputDlg, {},
                                         [&](int) { ++activatedCount; }));
    SDL_Event mouseUp{};
    mouseUp.type = SDL_MOUSEBUTTONUP;
    mouseUp.button.button = SDL_BUTTON_LEFT;
    mouseUp.button.x = clickX;
    mouseUp.button.y = clickY;
    assert(modalScreen.handleModalDialog(mouseUp, *clickInputDlg, {},
                                         [&](int) { ++activatedCount; }));
    assert(activatedCount == 0);
    assert(clickInputDlg->getSelectedIndex() == 0);

    SDL_DestroyRenderer(renderer);
    SDL_FreeSurface(surface);
  }
}

void test_option_registry_dialog_sync() {
  Colonize::TextParser parser;
  auto textFile = parser.parse(
      "@VICEROYOPTIONS\n"
      "@width=230\n"
      "@checkbox\n"
      "Set Viceroy Options\n"
      "@options\n"
      "Enforce Classic ~Limits (300/100) @id=enforce_classic_limits\n"
      "Allow Naval ~River Navigation @id=allow_river_navigation\n"
      "Smooth Mouse-Wheel ~Zoom @id=smooth_zoom\n"
      "~Windowed Adviser/Colony Screens @id=windowed_subscreens\n"
      "@END\n");

  Viceroy::DialogManager dm;
  dm.loadFromTextFile(textFile);

  auto state = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Governor");
  Viceroy::ClientConfig cfg;
  TempDir dir("opt_reg");
  const std::string cfgPath = (dir.path / "viceroy.cfg").string();
  assert(cfg.load(cfgPath));

  Viceroy::OptionRegistry registry;
  registry.registerBuiltinViceroyOptions();

  Viceroy::OptionContext ctx;
  ctx.gameState = state.get();
  ctx.clientConfig = &cfg;
  auto dlg = dm.createDialog("VICEROYOPTIONS");
  assert(dlg != nullptr);
  assert(registry.hasRegisteredOptions(*dlg));

  // Initial hydration from state + config
  registry.loadDialogStates(*dlg, ctx);
  assert(dlg->isOptionCheckedById("enforce_classic_limits") == true);
  assert(dlg->isOptionCheckedById("allow_river_navigation") == false);
  assert(dlg->isOptionCheckedById("smooth_zoom") == false);
  assert(dlg->isOptionCheckedById("windowed_subscreens") == false);

  // Toggle only campaign options -> globalConfigChanged must remain false
  dlg->activateOption(0); // uncheck enforce_classic_limits
  dlg->activateOption(1); // check allow_river_navigation
  bool globalChanged = true;
  registry.saveDialogStates(*dlg, ctx, &globalChanged);
  assert(globalChanged == false);
  assert(state->isEnforceClassicLimitsEnabled() == false);
  assert(state->isRiverNavigationAllowed() == true);

  // Toggle global options -> globalConfigChanged must be true and persist to
  // ClientConfig
  dlg->activateOption(2); // check smooth_zoom
  dlg->activateOption(3); // check windowed_subscreens
  registry.saveDialogStates(*dlg, ctx, &globalChanged);
  assert(globalChanged == true);
  assert(cfg.isSmoothMouseWheelZoomEnabled() == true);
  assert(cfg.isWindowedSubScreensEnabled() == true);
  assert(cfg.save());

  Viceroy::ClientConfig reloadedCfg;
  assert(reloadedCfg.load(cfgPath));
  assert(reloadedCfg.isSmoothMouseWheelZoomEnabled() == true);
  assert(reloadedCfg.isWindowedSubScreensEnabled() == true);
}

void test_dropdown_ext_parsing_and_dialog_interaction() {
  Colonize::TextParser parser;
  auto tf = parser.parse(
      "@MIXEDOPT\n"
      "@width=250\n"
      "@checkbox\n"
      "Mixed Controls\n"
      "@options\n"
      "UI ~Scale @id=ui_scale @type=dropdown @choices=Auto|1x|2x|3x\n"
      "@id=quality\n"
      "@type=dropdown\n"
      "@choices=Low Speed|Balanced High|Ultra Wide\n"
      "Graphics ~Mode\n"
      "~Enable Hints @id=hints\n"
      "@END\n");

  Viceroy::DialogManager dm;
  dm.loadFromTextFile(tf);
  auto dlg = dm.createDialog("MIXEDOPT");
  assert(dlg != nullptr);
  assert(dlg->isCheckbox());
  assert(dlg->hasDropdownOptions());
  assert(dlg->getOptions().size() == 3);

  const auto &opt0 = dlg->getOptions()[0];
  assert(opt0.isDropdown());
  assert(!opt0.isCheckboxControl(dlg->isCheckbox()));
  assert(opt0.choices.size() == 4);
  assert(opt0.choices[0] == "Auto" && opt0.choices[3] == "3x");

  const auto &opt1 = dlg->getOptions()[1];
  assert(opt1.isDropdown());
  assert(opt1.choices.size() == 3);
  assert(opt1.choices[1] == "Balanced High");

  const auto &opt2 = dlg->getOptions()[2];
  assert(!opt2.isDropdown());
  assert(opt2.isCheckboxControl(dlg->isCheckbox()));

  // Keyboard & modal flow without dismissals when opening/closing dropdown
  MockScreen screen;
  int dismissedCount = 0;
  std::vector<int> activatedOptions;
  auto onDismiss = [&]() { ++dismissedCount; };
  auto onActivated = [&](int idx) { activatedOptions.push_back(idx); };

  auto sendKey = [&](SDL_Keycode sym) {
    SDL_Event ev{};
    ev.type = SDL_KEYDOWN;
    ev.key.keysym.sym = sym;
    screen.handleModalDialog(ev, *dlg, onDismiss, onActivated);
  };

  // Press Enter on dropdown 0 -> opens dropdown without firing
  // activation/dismiss
  assert(!dlg->isDropdownOpen());
  sendKey(SDLK_RETURN);
  assert(dlg->isDropdownOpen());
  assert(dlg->getOpenDropdownIndex() == 0);
  assert(activatedOptions.empty());
  assert(dismissedCount == 0);

  // Escape closes dropdown only, NOT parent dialog
  sendKey(SDLK_ESCAPE);
  assert(!dlg->isDropdownOpen());
  assert(dismissedCount == 0);

  // Reopen dropdown, Down x2, Enter commits choice 2 ("2x")
  sendKey(SDLK_RETURN);
  sendKey(SDLK_DOWN);
  sendKey(SDLK_DOWN);
  sendKey(SDLK_RETURN);
  assert(!dlg->isDropdownOpen());
  assert(dlg->getOptionChoiceIndexById("ui_scale") == 2);
  assert(dlg->getOptionChoiceValueById("ui_scale") == "2x");
  assert(activatedOptions.size() == 1 && activatedOptions[0] == 0);

  // Right arrow quick-cycles dropdown to "3x"
  sendKey(SDLK_RIGHT);
  assert(dlg->getOptionChoiceValueById("ui_scale") == "3x");
  assert(activatedOptions.size() == 2 && activatedOptions[1] == 0);

  // Checkbox option 2 still toggles checked state once via hotkey +
  // activateSelectedOption
  assert(dlg->activateOption(2));
  assert(dlg->isOptionCheckedById("hints") == true);
  assert(dlg->handleHotkey('e'));
  assert(dlg->activateSelectedOption());
  assert(dlg->isOptionCheckedById("hints") == false);
  assert(dismissedCount == 0);
}

void test_option_registry_display_choices_and_callbacks() {
  const std::string assetsDir = ViceroyTest::getAssetsDirString();
  assert(!assetsDir.empty());
  Colonize::ExtensionLoadOptions extOpts;
  extOpts.builtinOverlayDirs = {"extensions"};
  Colonize::GameData gd;
  assert(gd.load(assetsDir, extOpts));

  Viceroy::DialogManager dm;
  dm.loadFromTextFile(gd.getGameText());

  auto state = Viceroy::GameState::createNewGame(
      Colonize::Difficulty::Discoverer, Colonize::Nation::English, "Tester");
  Viceroy::ClientConfig cfg;
  TempDir dir("display_choices");
  const std::string cfgPath = (dir.path / "viceroy.cfg").string();
  dir.writeFile("fake_assets/GeneralUser.sf2", "sf2");
  assert(cfg.load(cfgPath));

  Viceroy::OptionRegistry registry;
  registry.registerBuiltinViceroyOptions();

  int displayChangedCount = 0;
  int audioChangedCount = 0;
  Viceroy::OptionContext ctx;
  ctx.gameState = state.get();
  ctx.clientConfig = &cfg;
  ctx.onDisplayConfigChanged = [&]() { ++displayChangedCount; };
  ctx.onAudioConfigChanged = [&]() { ++audioChangedCount; };
  ctx.assetsPath = (dir.path / "fake_assets").string();

  // 1. Display dialog
  auto dlg = dm.createDialog("VICEROY_DISPLAY");
  assert(dlg != nullptr);
  registry.loadDialogStates(*dlg, ctx);

  assert(dlg->getOptionChoiceValueById("ui_scale") == "Auto");
  assert(dlg->getOptionChoiceValueById("window_resolution") == "640x400");
  assert(dlg->isOptionCheckedById("fullscreen") == false);
  assert(dlg->getOptionChoiceValueById("pixel_aspect") == "Square (1:1)");
  assert(dlg->getOptionChoiceValueById("scaling_filter") == "Nearest");
  assert(dlg->isOptionCheckedById("vsync") == true);

  assert(dlg->setOptionChoiceValueById("ui_scale", "3x"));
  assert(dlg->setOptionChoiceValueById("window_resolution", "2560x1080"));
  assert(dlg->setOptionCheckedById("fullscreen", true));
  assert(dlg->setOptionChoiceValueById("pixel_aspect", "CRT (4:3)"));
  assert(dlg->setOptionChoiceValueById("scaling_filter", "Linear"));
  assert(dlg->setOptionCheckedById("vsync", false));

  bool globalChanged = false;
  registry.saveDialogStates(*dlg, ctx, &globalChanged);
  assert(globalChanged == true);
  assert(cfg.getUiScale() == 3);
  assert(cfg.getWindowWidth() == 2560);
  assert(cfg.getWindowHeight() == 1080);
  assert(cfg.isFullscreen() == true);
  assert(cfg.getPixelAspectMode() == Viceroy::PixelAspectMode::Crt4x3);
  assert(cfg.getScalingFilterMode() == Viceroy::ScalingFilterMode::Linear);
  assert(cfg.isVSyncEnabled() == false);
  assert(displayChangedCount == 6);

  // Live enabled-state sync: window_resolution disables under Fullscreen and
  // re-enables in Windowed mode
  assert(dlg->findOptionById("window_resolution")->enabled == true);
  registry.refreshDialogEnabledStates(*dlg, ctx);
  assert(dlg->findOptionById("window_resolution")->enabled == false);
  assert(dlg->setOptionCheckedById("fullscreen", false));
  registry.saveDialogStates(*dlg, ctx, &globalChanged);
  registry.refreshDialogEnabledStates(*dlg, ctx);
  assert(cfg.isFullscreen() == false);
  assert(dlg->findOptionById("window_resolution")->enabled == true);

  // Live window-size sync reflects current dragged dimensions immediately (even
  // while dropdown open)
  ctx.currentWindowWidth = 1350;
  ctx.currentWindowHeight = 820;
  registry.loadDialogStates(*dlg, ctx);
  assert(dlg->getOptionChoiceValueById("window_resolution") == "1350x820");

  const int resIdx = dlg->findOptionIndexById("window_resolution");
  assert(resIdx >= 0);
  dlg->openDropdown(resIdx);
  ctx.currentWindowWidth = 1720;
  ctx.currentWindowHeight = 720;
  registry.loadDialogStates(*dlg, ctx);
  assert(dlg->getOptionChoiceValueById("window_resolution") == "1720x720");
  assert(dlg->getDropdownHighlightIndex() ==
         dlg->getOptionChoiceIndexById("window_resolution"));
  const auto &resChoices = dlg->findOptionById("window_resolution")->choices;
  assert(std::find(resChoices.begin(), resChoices.end(), "1350x820") ==
         resChoices.end());
  dlg->closeDropdown();

  // 2. Controls dialog: EdgeScroll::Off disables edge_scroll_speed & uses
  // tiles/s choices
  assert(Viceroy::ClientConfig::edgeScrollSpeedToTilesPerSecond(
             Viceroy::EdgeScrollSpeed::Slow) == 3.0f);
  assert(Viceroy::ClientConfig::edgeScrollSpeedToTilesPerSecond(
             Viceroy::EdgeScrollSpeed::Normal) == 6.0f);
  assert(Viceroy::ClientConfig::edgeScrollSpeedToTilesPerSecond(
             Viceroy::EdgeScrollSpeed::Fast) == 12.0f);
  auto ctrlDlg = dm.createDialog("VICEROY_CONTROLS");
  assert(ctrlDlg != nullptr);
  registry.loadDialogStates(*ctrlDlg, ctx);
  assert(ctrlDlg->getOptionChoiceValueById("edge_scroll") == "Always");
  assert(ctrlDlg->getOptionChoiceValueById("edge_scroll_speed") == "6 tiles/s");
  const auto &speedChoices =
      ctrlDlg->findOptionById("edge_scroll_speed")->choices;
  assert((speedChoices ==
          std::vector<std::string>{"3 tiles/s", "6 tiles/s", "12 tiles/s"}));
  assert(ctrlDlg->findOptionById("edge_scroll_speed")->enabled == true);
  assert(ctrlDlg->setOptionChoiceValueById("edge_scroll_speed", "12 tiles/s"));
  assert(ctrlDlg->setOptionChoiceValueById("edge_scroll", "Off"));
  assert(ctrlDlg->setOptionChoiceValueById("animation_speed", "Instant"));
  assert(ctrlDlg->setOptionCheckedById("skip_intro", true));
  registry.saveDialogStates(*ctrlDlg, ctx, &globalChanged);
  registry.refreshDialogEnabledStates(*ctrlDlg, ctx);
  assert(cfg.getEdgeScrollSpeed() == Viceroy::EdgeScrollSpeed::Fast);
  assert(cfg.getEdgeScrollTilesPerSecond() == 12.0f);
  assert(cfg.getEdgeScrollMode() == Viceroy::EdgeScrollMode::Off);
  assert(ctrlDlg->findOptionById("edge_scroll_speed")->enabled == false);
  assert(cfg.getUnitAnimationSpeed() == Viceroy::UnitAnimationSpeed::Instant);
  assert(cfg.isSkipOpeningCinematicEnabled() == true);

  // 3. Audio dialog: volumes, Use Custom SoundFont checkbox gating & text input
  // path
  auto audioDlg = dm.createDialog("VICEROY_AUDIO");
  assert(audioDlg != nullptr);
  registry.loadDialogStates(*audioDlg, ctx);
  assert(audioDlg->getOptionChoiceValueById("master_volume") == "100%");
  assert(audioDlg->getOptionChoiceValueById("music_volume") == "75%");
  assert(audioDlg->isOptionCheckedById("music_echo") == true);
  assert(audioDlg->isOptionCheckedById("use_custom_soundfont") == false);
  assert(audioDlg->findOptionById("soundfont")->enabled == false);
  // Disabled text input refuses typed characters
  audioDlg->setSelectedIndex(audioDlg->findOptionIndexById("soundfont"));
  assert(!audioDlg->hasFocusedTextInput());
  audioDlg->appendInputChar('X');
  assert(audioDlg->getOptionInputTextById("soundfont").empty());

  assert(audioDlg->setOptionCheckedById("music_echo", false));
  assert(audioDlg->setOptionCheckedById("use_custom_soundfont", true));
  assert(audioDlg->setOptionChoiceValueById("music_volume", "25%"));
  registry.saveDialogStates(*audioDlg, ctx, &globalChanged);
  registry.refreshDialogEnabledStates(*audioDlg, ctx);
  assert(cfg.isMusicEchoEnabled() == false);
  assert(cfg.isUseCustomSoundFontEnabled() == true);
  assert(audioDlg->findOptionById("soundfont")->enabled == true);
  audioDlg->setSelectedIndex(audioDlg->findOptionIndexById("soundfont"));
  assert(audioDlg->hasFocusedTextInput());
  const std::string sfStr =
      (dir.path / "fake_assets" / "GeneralUser.sf2").string();
  for (char ch : sfStr) {
    audioDlg->appendInputChar(ch);
  }
  audioDlg->appendInputChar('!');
  audioDlg->backspaceInput();
  assert(audioDlg->getOptionInputTextById("soundfont") == sfStr);
  registry.saveDialogStates(*audioDlg, ctx, &globalChanged);
  assert(cfg.getMusicVolumePercent() == 25);
  assert(cfg.getSoundFontPath() == sfStr);
  assert(audioChangedCount == 4);

  // 3b. Paths & Assets dialog: no-op open/close preserves empty assets_path;
  // editing persists it
  {
    auto noopPathsDlg = dm.createDialog("VICEROY_PATHS");
    assert(noopPathsDlg != nullptr);
    registry.loadDialogStates(*noopPathsDlg, ctx);
    assert(noopPathsDlg->getOptionInputTextById("assets_path") ==
           ctx.assetsPath);
    registry.saveDialogStates(*noopPathsDlg, ctx, &globalChanged);
    assert(!globalChanged);
    assert(cfg.getAssetsPath().empty());
  }
  auto pathsDlg = dm.createDialog("VICEROY_PATHS");
  assert(pathsDlg != nullptr);
  registry.loadDialogStates(*pathsDlg, ctx);
  assert(pathsDlg->getOptionInputTextById("assets_path") == ctx.assetsPath);
  assert(pathsDlg->setOptionInputTextById("assets_path", "/custom/col/assets"));
  registry.saveDialogStates(*pathsDlg, ctx, &globalChanged);
  assert(globalChanged);
  assert(cfg.getAssetsPath() == "/custom/col/assets");

  // 4. Gameplay dialog: enforce_classic_limits toggles 300/100 vs 16384/4096
  // directly
  auto gpDlg = dm.createDialog("VICEROY_GAMEPLAY");
  assert(gpDlg != nullptr);
  registry.loadDialogStates(*gpDlg, ctx);
  assert(gpDlg->isOptionCheckedById("enforce_classic_limits") == true);
  assert(gpDlg->isOptionCheckedById("allow_abandon_fortified_colony") == false);
  assert(state->isAbandonFortifiedColonyAllowed() == false);
  assert(gpDlg->getOptionChoiceValueById("unit_move_speed_ms") == "500 ms");
  assert(gpDlg->getOptionChoiceValueById("unit_fast_move_speed_ms") == "250 ms");
  assert(gpDlg->getOptionChoiceValueById("foreign_move_sight_radius") == "1 tile");
  assert(state->getForeignMoveSightRadius() == 1);
  assert(state->getEffectiveMaxUnits() == Colonize::MAX_UNITS);
  assert(state->getEffectiveMaxColonies() == Colonize::MAX_COLONIES);

  // Verify fortified colony abandonment option toggles stockade floor and abandonment
  {
    auto fortState = Viceroy::GameState::createNewGame(
        Colonize::Difficulty::Discoverer, Colonize::Nation::English, "FortTester");
    Viceroy::OptionContext fortCtx = ctx;
    fortCtx.gameState = fortState.get();

    Colonize::ColonyData fortCol{};
    std::snprintf(fortCol.name, sizeof(fortCol.name), "FortTest");
    fortCol.x = 15;
    fortCol.y = 15;
    fortCol.nation = 0;
    fortCol.population = 2;
    fortCol.buildings.stockade = 1; // Stockade
    fortCol.occupation[0] = 19;
    fortCol.occupation[1] = 19;
    fortCol.profession[0] = 19;
    fortCol.profession[1] = 19;
    fortState->getColonies().push_back(fortCol);
    const int fortIdx = static_cast<int>(fortState->getColonies().size()) - 1;

    // Default OFF: blocked
    assert(!Viceroy::Colony::canRemoveColonistToBarrier(
        fortState->getColonies()[fortIdx], fortState->isAbandonFortifiedColonyAllowed()));
    assert(!Viceroy::Colony::removeColonistToMap(fortState->getColonies()[fortIdx], *fortState, 1));
    assert(!Viceroy::Colony::abandonColony(fortIdx, *fortState, 0));

    // Toggle ON via Gameplay dialog: colonists can leave down to 0 and destroy the colony
    assert(gpDlg->setOptionCheckedById("allow_abandon_fortified_colony", true));
    registry.saveDialogStates(*gpDlg, fortCtx, &globalChanged);
    assert(fortState->isAbandonFortifiedColonyAllowed() == true);
    assert(Viceroy::Colony::canRemoveColonistToBarrier(
        fortState->getColonies()[fortIdx], fortState->isAbandonFortifiedColonyAllowed()));
    assert(Viceroy::Colony::removeColonistToMap(fortState->getColonies()[fortIdx], *fortState, 1));
    assert(fortState->getColonies()[fortIdx].population == 1);
    assert(Viceroy::Colony::abandonColony(fortIdx, *fortState, 0));
    assert(static_cast<int>(fortState->getColonies().size()) == fortIdx);

    // Reset back to default OFF
    assert(gpDlg->setOptionCheckedById("allow_abandon_fortified_colony", false));
    registry.saveDialogStates(*gpDlg, fortCtx, &globalChanged);
    assert(fortState->isAbandonFortifiedColonyAllowed() == false);
  }

  assert(gpDlg->setOptionChoiceValueById("unit_move_speed_ms", "300 ms"));
  assert(gpDlg->setOptionChoiceValueById("unit_fast_move_speed_ms", "100 ms"));
  assert(gpDlg->setOptionChoiceValueById("foreign_move_sight_radius", "4 tiles"));
  assert(gpDlg->setOptionCheckedById("enforce_classic_limits", false));
  registry.saveDialogStates(*gpDlg, ctx, &globalChanged);
  assert(globalChanged);
  assert(cfg.getUnitMoveSpeedMs() == 300);
  assert(cfg.getUnitFastMoveSpeedMs() == 100);
  assert(state->getForeignMoveSightRadius() == 4);

  assert(gpDlg->setOptionChoiceValueById("foreign_move_sight_radius", "1 tile"));
  registry.saveDialogStates(*gpDlg, ctx, &globalChanged);
  assert(state->getForeignMoveSightRadius() == 1);
  assert(state->getMaxUnits() == Colonize::MAX_VSV_UNITS);
  assert(state->getMaxColonies() == Colonize::MAX_VSV_COLONIES);
  assert(state->getEffectiveMaxUnits() == Colonize::MAX_VSV_UNITS);
  assert(state->getEffectiveMaxColonies() == Colonize::MAX_VSV_COLONIES);
  assert(state->canCreateUnit(Colonize::MAX_VSV_UNITS - 1));
  assert(state->canCreateColony());

  assert(gpDlg->setOptionCheckedById("enforce_classic_limits", true));
  registry.saveDialogStates(*gpDlg, ctx, &globalChanged);
  assert(state->getEffectiveMaxUnits() == Colonize::MAX_UNITS);
  assert(state->getEffectiveMaxColonies() == Colonize::MAX_COLONIES);

  assert(cfg.save());
  Viceroy::ClientConfig reloaded;
  assert(reloaded.load(cfgPath));
  assert(reloaded.getUiScale() == 3);
  assert(reloaded.getWindowWidth() == 2560);
  assert(reloaded.getWindowHeight() == 1080);
  assert(reloaded.isFullscreen() == false);
  assert(reloaded.getPixelAspectMode() == Viceroy::PixelAspectMode::Crt4x3);
  assert(reloaded.getEdgeScrollMode() == Viceroy::EdgeScrollMode::Off);
  assert(reloaded.getMusicVolumePercent() == 25);
  assert(reloaded.isMusicEchoEnabled() == false);
  assert(reloaded.isUseCustomSoundFontEnabled() == true);
  assert(reloaded.getAssetsPath() == "/custom/col/assets");
  assert(reloaded.getUnitMoveSpeedMs() == 300);
  assert(reloaded.getUnitFastMoveSpeedMs() == 100);
}

void test_ultrawide_display_metrics_and_overworld_layout() {
  // 1. DisplayMetrics check across classic, widescreen, and ultra-wide
  const auto m640 =
      Viceroy::ScreenManager::computeDisplayMetrics(640, 400, 640, 400, 0);
  assert(std::abs(m640.uiScale - 2.0f) < 0.001f);
  assert(m640.fixedViewport.x == 0 && m640.fixedViewport.y == 0);
  assert(m640.fixedViewport.w == 640 && m640.fixedViewport.h == 400);

  const auto mUltrawide =
      Viceroy::ScreenManager::computeDisplayMetrics(2560, 1080, 2560, 1080, 0);
  assert(std::abs(mUltrawide.uiScale - 3.0f) < 0.001f);
  assert(std::abs(mUltrawide.fitScale - 5.4f) < 0.001f);
  assert(mUltrawide.fixedViewport.h == 1080);
  assert(mUltrawide.fixedViewport.w == 1728);
  assert(mUltrawide.fixedViewport.x == (2560 - 1728) / 2);

  const auto mUltrawideForced2x =
      Viceroy::ScreenManager::computeDisplayMetrics(2560, 1080, 2560, 1080, 2);
  assert(std::abs(mUltrawideForced2x.uiScale - 2.0f) < 0.001f);

  const auto mCrt1080 = Viceroy::ScreenManager::computeDisplayMetrics(
      1920, 1080, 1920, 1080, 0, true);
  // 1080 / (200 * 1.2) = 4.5 -> fixedViewport = 1440 x 1080 (exact 4:3)
  assert(std::abs(mCrt1080.fitScale - 4.5f) < 0.001f);
  assert(std::abs(mCrt1080.fitScaleY - 5.4f) < 0.001f);
  assert(mCrt1080.fixedViewport.w == 1440 && mCrt1080.fixedViewport.h == 1080);
  assert(std::abs(mCrt1080.uiScaleY - (mCrt1080.uiScale * 1.2f)) < 0.001f);

  // 2. Responsive FullWindow screen vs Fixed 320x200 screen via ScreenManager
  class ResponsiveTestScreen : public Viceroy::Screen {
  public:
    Viceroy::ScreenResult handleEvent(const SDL_Event &) override {
      return Viceroy::ScreenResult::Continue;
    }
    bool isResponsiveFullWindow() const override { return true; }
  };

  SDL_Surface *surface =
      SDL_CreateRGBSurfaceWithFormat(0, 2560, 1080, 32, SDL_PIXELFORMAT_RGBA32);
  assert(surface != nullptr);
  SDL_Renderer *renderer = SDL_CreateSoftwareRenderer(surface);
  assert(renderer != nullptr);

  Viceroy::ClientConfig cfg;
  cfg.setUiScale(0); // Auto -> 3.0f at 2560x1080

  Viceroy::ScreenManager sm;
  sm.setRenderer(renderer);
  sm.setClientConfig(&cfg);
  sm.refreshDisplayMetrics();

  auto fixedScreen = std::make_unique<MockScreen>();
  auto *fixedPtr = fixedScreen.get();
  sm.pushScreen(std::move(fixedScreen));
  sm.applyPendingTransitions();
  assert(std::abs(fixedPtr->getScaleX() - 5.4f) < 0.001f);
  assert(std::abs(fixedPtr->getScaleY() - 5.4f) < 0.001f);
  int fixedW = 0, fixedH = 0;
  fixedPtr->getScreenSize(fixedW, fixedH);
  assert(fixedW == 1728 && fixedH == 1080);

  auto responsiveScreen = std::make_unique<ResponsiveTestScreen>();
  auto *respPtr = responsiveScreen.get();
  sm.replaceScreen(std::move(responsiveScreen));
  sm.applyPendingTransitions();
  assert(std::abs(respPtr->getScaleX() - 3.0f) < 0.001f);
  assert(std::abs(respPtr->getScaleY() - 3.0f) < 0.001f);
  int respW = 0, respH = 0;
  respPtr->getScreenSize(respW, respH);
  assert(respW == 2560 && respH == 1080);

  // 3. GameMenu right-anchors PEDIA cleanly on 2560x1080
  auto fontManager = std::make_shared<Viceroy::FontManager>();
  fontManager->setAssetsPath(ViceroyTest::getAssetsDirString());
  assert(fontManager->loadDefaultPalette());
  assert(fontManager->loadStandardFonts());
  respPtr->setFontManager(fontManager);
  respPtr->setPalette(fontManager->getPalette());
  sm.setFontManager(fontManager);
  sm.setPalette(fontManager->getPalette());

  Colonize::TextParser parser;
  auto menuTf = parser.parse("@GAME\n~Game\n $~Exit\n"
                             "@VIEW\n~View\n $~Zoom In\n"
                             "@PEDIA\n~COLONIZOPEDIA\n $~Cargo\n"
                             "@END\n");
  Viceroy::GameMenu menu(*respPtr);
  menu.initialize(menuTf);
  menu.render(renderer);

  // 4. Ultra-wide MapCameraController & MapViewportWidget square-tile geometry
  Viceroy::MapCameraController cam;
  cam.setViewportMetrics(2560, 1080, 3.0f);
  const SDL_Rect camVp = cam.getViewportRect(2560, 1080, 3.0f);
  // sidePanelW = 80 * 3 = 240 -> vpW = 2320; menuBarH = 7 * 3 = 21 -> vpH =
  // 1059
  assert(camVp.x == 0 && camVp.y == 21);
  assert(camVp.w == 2320 && camVp.h == 1059);
  // Square 48x48 tiles -> 2320 / 48 = 48.3333 visible tiles wide (vs
  // classic 15.0)
  assert(std::abs(cam.getVisibleTilesW(0) - (2320.0f / 48.0f)) < 0.01f);
  assert(std::abs(cam.getVisibleTilesH(0) - (1059.0f / 48.0f)) < 0.01f);

  int pickedTileX = -1, pickedTileY = -1;
  // Pixel (48 * 40 + 10, 21 + 48 * 5 + 10) must map accurately to tile (40, 5)
  assert(cam.screenPointToMapTile(48 * 40 + 10, 21 + 48 * 5 + 10, pickedTileX,
                                  pickedTileY, 0, 2560, 1080, 58, 72));
  assert(pickedTileX == 40 && pickedTileY == 5);
  // Inside SidePanel x >= 2320 must not hit-test as map tile
  assert(!cam.screenPointToMapTile(2400, 100, pickedTileX, pickedTileY, 0, 2560,
                                   1080, 58, 72));

  // Auto-scroll speed is measured in tiles/sec at zoom 0 and scales cleanly
  // with zoom level
  cam.centerOnTile(30, 35, 0, 58, 72);
  cam.setMouseInWindow(true);
  cam.setMouseScreenPos(2559, 500); // Right edge
  const float startXZoom0 = cam.getScrollTileX();
  cam.updateAutoScroll(0.5f, 0, 2560, 1080, 58, 72, 6.0f);
  assert(std::abs((cam.getScrollTileX() - startXZoom0) - 3.0f) < 0.001f);

  cam.centerOnTile(150, 150, 2, 400, 400);
  cam.setMouseScreenPos(2559, 500);
  const float startXZoom2 = cam.getScrollTileX();
  cam.updateAutoScroll(0.5f, 2, 2560, 1080, 400, 400, 6.0f);
  assert(std::abs((cam.getScrollTileX() - startXZoom2) - 12.0f) < 0.001f);

  // Continuous smooth fractional zoom preserves the anchor world coordinate
  // under the cursor
  cam.centerOnTileFloat(150, 150, 0.0f, 400, 400);
  const int zoomAnchorX = 1160;
  const int zoomAnchorY = 540;
  const SDL_Rect zVp = cam.getViewportRect(2560, 1080, 3.0f);
  const float preWorldX =
      cam.getScrollTileX() +
      ((zoomAnchorX - zVp.x) / 3.0f) / cam.getNativeTileSizeFloat(0.0f);
  const float preWorldY =
      cam.getScrollTileY() +
      ((zoomAnchorY - zVp.y) / 3.0f) / cam.getNativeTileSizeFloat(0.0f);
  cam.changeZoomLevelFloat(0.0f, 0.75f, zoomAnchorX, zoomAnchorY, 2560, 1080,
                           400, 400);
  const float postWorldX =
      cam.getScrollTileX() +
      ((zoomAnchorX - zVp.x) / 3.0f) / cam.getNativeTileSizeFloat(0.75f);
  const float postWorldY =
      cam.getScrollTileY() +
      ((zoomAnchorY - zVp.y) / 3.0f) / cam.getNativeTileSizeFloat(0.75f);
  assert(std::abs(postWorldX - preWorldX) < 0.01f);
  assert(std::abs(postWorldY - preWorldY) < 0.01f);

  // Windowed sub-screen presentation on top of a responsive base screen
  {
    class SubWindowTestScreen : public Viceroy::Screen {
    public:
      Viceroy::ScreenResult handleEvent(const SDL_Event &) override {
        return Viceroy::ScreenResult::Continue;
      }
      bool supportsWindowedSubScreen() const override { return true; }
    };
    SDL_Surface *wSurf = SDL_CreateRGBSurfaceWithFormat(0, 1280, 800, 32,
                                                        SDL_PIXELFORMAT_RGBA32);
    assert(wSurf != nullptr);
    SDL_Renderer *wRend = SDL_CreateSoftwareRenderer(wSurf);
    assert(wRend != nullptr);
    Viceroy::ClientConfig wCfg;
    wCfg.setUiScale(2);
    wCfg.setWindowedSubScreensEnabled(false);
    Viceroy::ScreenManager wSm;
    wSm.setRenderer(wRend);
    wSm.setClientConfig(&wCfg);
    wSm.setPalette(fontManager->getPalette());
    wSm.refreshDisplayMetrics();

    wSm.pushScreen(std::make_unique<ResponsiveTestScreen>());
    auto sub = std::make_unique<SubWindowTestScreen>();
    auto *subPtr = sub.get();
    wSm.pushScreen(std::move(sub));
    wSm.applyPendingTransitions();

    // Off -> fullscreen centered 1280x800
    assert(!wSm.isScreenWindowed(*subPtr));
    SDL_Rect fsVp = wSm.getViewportForScreen(*subPtr);
    assert(fsVp.w == 1280 && fsVp.h == 800);

    // On -> floating 640x400 (320*2 x 200*2) positioned below menu bar (y >=
    // 14)
    wCfg.setWindowedSubScreensEnabled(true);
    wSm.refreshDisplayMetrics();
    assert(wSm.isScreenWindowed(*subPtr));
    SDL_Rect winVp = wSm.getViewportForScreen(*subPtr);
    assert(winVp.w == 640 && winVp.h == 400);
    assert(winVp.x == 320 && winVp.y >= 14);
    assert(std::abs(subPtr->getScaleX() - 2.0f) < 0.001f);
    assert(std::abs(subPtr->getScaleY() - 2.0f) < 0.001f);
    wSm.render(wRend);

    // Non-responsive base (e.g. MainMenuScreen -> HallOfFameScreen) stays
    // fullscreen centered
    Viceroy::ScreenManager titleSm;
    titleSm.setRenderer(wRend);
    titleSm.setClientConfig(&wCfg);
    titleSm.setPalette(fontManager->getPalette());
    titleSm.pushScreen(std::make_unique<MockScreen>());
    auto hof = std::make_unique<SubWindowTestScreen>();
    auto *hofPtr = hof.get();
    titleSm.pushScreen(std::move(hof));
    titleSm.applyPendingTransitions();
    assert(!titleSm.isScreenWindowed(*hofPtr));
    SDL_Rect hofVp = titleSm.getViewportForScreen(*hofPtr);
    assert(hofVp.w == 1280 && hofVp.h == 800);

    // AnimationCompositor::render fills only active viewport without wiping
    // background outside it
    SDL_RenderSetViewport(wRend, nullptr);
    SDL_SetRenderDrawColor(wRend, 200, 100, 50, 255);
    SDL_RenderClear(wRend);
    Viceroy::AssetManager testAssets;
    testAssets.initialize(wRend, ViceroyTest::getAssetsDirString());
    testAssets.setDefaultPalette(fontManager->getPalette());
    Viceroy::AnimationCompositor compositor;
    const SDL_Rect innerVp{320, 200, 640, 400};
    SDL_RenderSetViewport(wRend, &innerVp);
    compositor.render(wRend, testAssets, innerVp.w, innerVp.h);
    SDL_RenderSetViewport(wRend, nullptr);
    uint32_t outerPx = 0;
    const SDL_Rect probe{10, 10, 1, 1};
    assert(SDL_RenderReadPixels(wRend, &probe, wSurf->format->format, &outerPx,
                                sizeof(outerPx)) == 0);
    uint8_t r = 0, g = 0, b = 0, a = 0;
    SDL_GetRGBA(outerPx, wSurf->format, &r, &g, &b, &a);
    assert(r == 200 && g == 100 && b == 50);

    SDL_DestroyRenderer(wRend);
    SDL_FreeSurface(wSurf);
  }

  // 5. DialogRenderer uniform scale & open dropdown hit-testing at 2560x1080
  Viceroy::DialogRenderer dr(renderer, 2560, 1080);
  dr.setViewportSize(2560, 1080, 3.0f);
  dr.setFontManager(fontManager);
  dr.setPalette(fontManager->getPalette());
  assert(std::abs(dr.getScaleX() - 3.0f) < 0.001f);
  assert(std::abs(dr.getScaleY() - 3.0f) < 0.001f);

  Viceroy::DialogSpec spec;
  spec.name = "ULTRAWIDEDROP";
  spec.width = 250;
  spec.checkbox = true;
  spec.lines = {"Ultra-Wide Test"};
  {
    Viceroy::DialogSpec::Option opt;
    opt.id = "ui_scale";
    opt.text = "UI Scale";
    opt.controlType = Colonize::OptionControlType::Dropdown;
    opt.choices = {"Auto", "1x", "2x", "3x"};
    spec.options.push_back(opt);
  }
  {
    Viceroy::DialogSpec::Option opt;
    opt.id = "fullscreen";
    opt.text = "Fullscreen";
    spec.options.push_back(opt);
  }
  Viceroy::Dialog dropDlg(spec);
  dropDlg.openDropdown(0);
  dr.renderDialog(dropDlg);

  const auto *font = fontManager->getNormalFont();
  assert(font != nullptr);
  const auto dLayout = dr.calculateDialogLayout(dropDlg, *font);
  // Uniform centered X inside 2560px width
  assert(dLayout.dialogX > 700 && dLayout.dialogX + dLayout.dialogWidth < 1900);
  assert(
      dr.isPointInDialog(dropDlg, dLayout.dialogX + 10, dLayout.dialogY + 10));

  // Render mixed checkbox + dropdown + @type=input dialog (VICEROY_AUDIO)
  {
    Colonize::ExtensionLoadOptions extOpts;
    extOpts.builtinOverlayDirs = {"extensions"};
    Colonize::GameData gd;
    assert(gd.load(ViceroyTest::getAssetsDirString(), extOpts));
    Viceroy::DialogManager dm2;
    dm2.loadFromTextFile(gd.getGameText());
    auto audioRenderDlg = dm2.createDialog("VICEROY_AUDIO");
    assert(audioRenderDlg != nullptr);
    audioRenderDlg->setOptionCheckedById("use_custom_soundfont", true);
    audioRenderDlg->setOptionInputTextById(
        "soundfont", "/path/to/very/long/soundfonts/GeneralUser_GS.sf2");
    audioRenderDlg->setSelectedIndex(
        audioRenderDlg->findOptionIndexById("soundfont"));
    dr.renderDialog(*audioRenderDlg);
    auto pathsRenderDlg = dm2.createDialog("VICEROY_PATHS");
    assert(pathsRenderDlg != nullptr);
    pathsRenderDlg->setOptionInputTextById("assets_path",
                                           "/path/to/colonization");
    dr.renderDialog(*pathsRenderDlg);

    // Unique hotkeys across built-in Viceroy option dialogs + hotkey focusing
    // input suppresses trailing SDL_TEXTINPUT
    auto hubCheck = dm2.createDialog("VICEROYOPTIONS");
    assert(hubCheck->handleHotkey('p') &&
           hubCheck->getSelectedIndex() ==
               hubCheck->findOptionIndexById("menu_paths"));
    auto dispCheck = dm2.createDialog("VICEROY_DISPLAY");
    assert(dispCheck->handleHotkey('i') &&
           dispCheck->getSelectedIndex() ==
               dispCheck->findOptionIndexById("scaling_filter"));
    auto ctrlCheck = dm2.createDialog("VICEROY_CONTROLS");
    assert(ctrlCheck->handleHotkey('o') &&
           ctrlCheck->getSelectedIndex() ==
               ctrlCheck->findOptionIndexById("skip_intro"));

    // TextParser inline @choices= with spaces, explicit @type=default, blank
    // lines in @lines, and @remove= under @lines
    Colonize::TextParser advParser;
    auto baseTf = advParser.parse("@SAMPLE\n"
                                  "Line Zero\n"
                                  "Line One\n"
                                  "@options\n"
                                  "Keep Opt\n");
    auto overlayTf =
        advParser.parse("@SAMPLE\n"
                        "@INHERIT\n"
                        "@lines\n"
                        "@remove=0\n"
                        "Added Line\n"
                        "\n"
                        "Line After Blank\n"
                        "@options\n"
                        "@type=dropdown\n"
                        "Plain Opt @type=default @id=plain_opt\n"
                        "Edge ~Scrolling @id=edge_sc @type=dropdown "
                        "@choices=Always|Fullscreen Only|Off\n");
    baseTf.mergeFrom(overlayTf);
    const auto *mergedSample = baseTf.getEntry("SAMPLE");
    assert(mergedSample != nullptr);
    assert(mergedSample->lines.size() == 3);
    assert(mergedSample->lines[0].getPlainText() == "Line One");
    assert(mergedSample->lines[2].getPlainText() == "Line After Blank");
    assert(mergedSample->options.size() == 3);
    assert(mergedSample->options[1].id == "plain_opt");
    assert(mergedSample->options[1].controlType ==
           Colonize::OptionControlType::Default);
    assert(mergedSample->options[2].id == "edge_sc");
    assert(mergedSample->options[2].getPlainText() == "Edge Scrolling");
    assert((mergedSample->options[2].choices ==
            std::vector<std::string>{"Always", "Fullscreen Only", "Off"}));

    // Hotkey focusing @type=input suppresses trailing SDL_TEXTINPUT char
    class ModalKeyTestScreen : public Viceroy::Screen {
    public:
      Viceroy::ScreenResult handleEvent(const SDL_Event &) override {
        return Viceroy::ScreenResult::Continue;
      }
    } modalScreen;
    audioRenderDlg->setSelectedIndex(0);
    SDL_Event keyEv{};
    keyEv.type = SDL_KEYDOWN;
    keyEv.key.keysym.sym = SDLK_f;
    assert(modalScreen.handleModalDialog(keyEv, *audioRenderDlg));
    assert(audioRenderDlg->getSelectedIndex() ==
           audioRenderDlg->findOptionIndexById("soundfont"));
    audioRenderDlg->setOptionInputTextById("soundfont", "");
    SDL_Event txtEv{};
    txtEv.type = SDL_TEXTINPUT;
    std::snprintf(txtEv.text.text, sizeof(txtEv.text.text), "f");
    assert(modalScreen.handleModalDialog(txtEv, *audioRenderDlg));
    assert(audioRenderDlg->getOptionInputTextById("soundfont").empty());
    std::snprintf(txtEv.text.text, sizeof(txtEv.text.text), "a");
    assert(modalScreen.handleModalDialog(txtEv, *audioRenderDlg));
    assert(audioRenderDlg->getOptionInputTextById("soundfont") == "a");
  }

  SDL_DestroyRenderer(renderer);
  SDL_FreeSurface(surface);
}

void test_main_menu_viceroy_options_and_campaign_disable() {
  const std::string assetsDir = ViceroyTest::getAssetsDirString();
  if (assetsDir.empty() || !std::filesystem::exists(assetsDir + "GAME.TXT") ||
      !std::filesystem::exists("extensions/GAME.TXT.EXT")) {
    return;
  }

  TempDir dir("main_menu_opts");
  const std::string cfgPath = (dir.path / "viceroy.cfg").string();

  Colonize::GameData gd;
  Colonize::ExtensionLoadOptions extOpts;
  extOpts.builtinOverlayDirs = {"extensions"};
  assert(gd.load(assetsDir, extOpts));

  Viceroy::DialogManager dm;
  dm.loadFromTextFile(gd.getGameText());

  Viceroy::ClientConfig cfg;
  cfg.setFilePath(cfgPath);
  cfg.setMasterVolumePercent(0); // Silent during automated test execution
  assert(cfg.save());

  Viceroy::OptionRegistry registry;
  registry.registerBuiltinViceroyOptions();

  // 1. CampaignSave options are disabled automatically when gameState ==
  // nullptr
  {
    auto gpDlg = dm.createDialog("VICEROY_GAMEPLAY");
    assert(gpDlg != nullptr);
    Viceroy::OptionContext nullCtx;
    nullCtx.gameState = nullptr;
    nullCtx.clientConfig = &cfg;
    registry.loadDialogStates(*gpDlg, nullCtx);
    assert(gpDlg->findOptionById("enforce_classic_limits")->enabled == false);
    assert(gpDlg->findOptionById("allow_river_navigation")->enabled == false);
  }

  // 2. MainMenuScreen opens @VICEROYOPTIONS -> @VICEROY_AUDIO, saves
  // music_echo,
  //    syncs live to SoundManager, and Escape unwinds without exiting.
  Viceroy::SoundManager soundManager;
  soundManager.setMasterVolume(0.0f);

  Viceroy::ScreenManager screenManager;
  screenManager.setDialogManager(&dm);
  screenManager.setSoundManager(&soundManager);
  screenManager.setClientConfig(&cfg);
  screenManager.setOptionRegistry(&registry);
  screenManager.setGameData(std::make_shared<Colonize::GameData>(gd));

  auto menuPtr = std::make_unique<Viceroy::MainMenuScreen>();
  Viceroy::MainMenuScreen *menuScreen = menuPtr.get();
  screenManager.pushScreen(std::move(menuPtr));
  screenManager.applyPendingTransitions();

  auto sendKey = [&](SDL_Keycode sym) {
    SDL_Event ev{};
    ev.type = SDL_KEYDOWN;
    ev.key.keysym.sym = sym;
    return screenManager.handleEvent(ev);
  };

  assert(menuScreen->getActiveOptionsDialog() == nullptr);

  // Hotkey 'o' -> opens @VICEROYOPTIONS with menu_gameplay disabled
  assert(sendKey(SDLK_o) == Viceroy::ScreenResult::Continue);
  assert(menuScreen->getActiveOptionsDialog() != nullptr);
  assert(menuScreen->getActiveOptionsDialog()->getName() == "VICEROYOPTIONS");
  assert(menuScreen->getActiveOptionsDialog()
             ->findOptionById("menu_gameplay")
             ->enabled == false);
  assert(menuScreen->getActiveOptionsDialog()
             ->findOptionById("menu_audio")
             ->enabled == true);

  // Hotkey 'a' -> opens @VICEROY_AUDIO
  assert(sendKey(SDLK_a) == Viceroy::ScreenResult::Continue);
  assert(menuScreen->getActiveOptionsDialog() != nullptr);
  assert(menuScreen->getActiveOptionsDialog()->getName() == "VICEROY_AUDIO");
  assert(menuScreen->getActiveOptionsDialog()->isOptionCheckedById(
             "music_echo") == true);

  // Hotkey 'e' -> toggles Music ~Echo off, persists viceroy.cfg & syncs
  // SoundManager
  assert(sendKey(SDLK_e) == Viceroy::ScreenResult::Continue);
  assert(menuScreen->getActiveOptionsDialog()->isOptionCheckedById(
             "music_echo") == false);
  assert(cfg.isMusicEchoEnabled() == false);
  assert(soundManager.isMusicEchoEnabled() == false);

  Viceroy::ClientConfig reloaded;
  assert(reloaded.load(cfgPath));
  assert(reloaded.isMusicEchoEnabled() == false);

  // Escape from @VICEROY_AUDIO returns to @VICEROYOPTIONS
  assert(sendKey(SDLK_ESCAPE) == Viceroy::ScreenResult::Continue);
  assert(menuScreen->getActiveOptionsDialog() != nullptr);
  assert(menuScreen->getActiveOptionsDialog()->getName() == "VICEROYOPTIONS");

  // Escape from @VICEROYOPTIONS returns to MainMenu (@BEGINMENU) without
  // exiting
  assert(sendKey(SDLK_ESCAPE) == Viceroy::ScreenResult::Continue);
  assert(menuScreen->getActiveOptionsDialog() == nullptr);
  assert(screenManager.hasScreens());

  // View Hall of Fame (shifted to index 5, right below Viceroy Options at index
  // 4)
  assert(sendKey(SDLK_DOWN) == Viceroy::ScreenResult::Continue);
  assert(sendKey(SDLK_RETURN) == Viceroy::ScreenResult::Continue);
  assert(dynamic_cast<Viceroy::HallOfFameScreen *>(
             screenManager.getCurrentScreen()) != nullptr);
  assert(sendKey(SDLK_ESCAPE) == Viceroy::ScreenResult::Continue);
  assert(screenManager.getCurrentScreen() == menuScreen);

  // 3. Responsive full-window UI scaling & aspect-preserving cover background
  assert(menuScreen->isResponsiveFullWindow());
  {
    const SDL_Rect fit16x10 =
        Viceroy::MainMenuScreen::computeCoverBackgroundRect(640, 400, 320, 200,
                                                            1.0f);
    assert(fit16x10.x == 0 && fit16x10.y == 0 && fit16x10.w == 640 &&
           fit16x10.h == 400);

    const SDL_Rect wideCover =
        Viceroy::MainMenuScreen::computeCoverBackgroundRect(1407, 706, 320, 200,
                                                            1.0f);
    assert(wideCover.x == 0 && wideCover.w == 1407 && wideCover.h == 879 &&
           wideCover.y == -86);

    const SDL_Rect tallCover =
        Viceroy::MainMenuScreen::computeCoverBackgroundRect(800, 800, 320, 200,
                                                            1.0f);
    assert(tallCover.y == 0 && tallCover.h == 800 && tallCover.w == 1280 &&
           tallCover.x == -240);

    const SDL_Rect crtCover =
        Viceroy::MainMenuScreen::computeCoverBackgroundRect(1280, 800, 320, 200,
                                                            1.2f);
    assert(crtCover.x == 0 && crtCover.w == 1280 && crtCover.h == 960 &&
           crtCover.y == -80);

    SDL_Surface *mmSurf = SDL_CreateRGBSurfaceWithFormat(
        0, 1407, 706, 32, SDL_PIXELFORMAT_RGBA32);
    assert(mmSurf != nullptr);
    SDL_Renderer *mmRend = SDL_CreateSoftwareRenderer(mmSurf);
    assert(mmRend != nullptr);

    auto fontManager = std::make_shared<Viceroy::FontManager>();
    fontManager->setAssetsPath(assetsDir);
    assert(fontManager->loadDefaultPalette());
    assert(fontManager->loadStandardFonts());

    Viceroy::AssetManager mmAssets;
    mmAssets.initialize(mmRend, assetsDir);
    mmAssets.setDefaultPalette(fontManager->getPalette());

    Viceroy::DialogRenderer mmDialogRend(mmRend, 1407, 706);
    mmDialogRend.setPalette(fontManager->getPalette());
    mmDialogRend.setFontManager(fontManager);
    mmDialogRend.setAssetManager(&mmAssets);

    Viceroy::LabelManager mmLabels;
    mmLabels.loadFromTextFile(gd.getLabels());

    Viceroy::ClientConfig mmCfg;
    mmCfg.setUiScale(2);

    Viceroy::ScreenManager mmSm;
    mmSm.setRenderer(mmRend);
    mmSm.setDialogManager(&dm);
    mmSm.setDialogRenderer(&mmDialogRend);
    mmSm.setLabelManager(&mmLabels);
    mmSm.setAssetManager(&mmAssets);
    mmSm.setSoundManager(&soundManager);
    mmSm.setFontManager(fontManager);
    mmSm.setPalette(fontManager->getPalette());
    mmSm.setClientConfig(&mmCfg);
    mmSm.setOptionRegistry(&registry);
    mmSm.setGameData(std::make_shared<Colonize::GameData>(gd));
    mmSm.refreshDisplayMetrics();

    auto mmPtr = std::make_unique<Viceroy::MainMenuScreen>();
    Viceroy::MainMenuScreen *mmScreen = mmPtr.get();
    mmSm.pushScreen(std::move(mmPtr));
    mmSm.applyPendingTransitions();

    const SDL_Rect vp = mmSm.getViewportForScreen(*mmScreen);
    assert(vp.x == 0 && vp.y == 0 && vp.w == 1407 && vp.h == 706);
    assert(std::abs(mmSm.getScaleXForScreen(*mmScreen) - 2.0f) < 0.001f);
    mmSm.render(mmRend);

    mmCfg.setUiScale(1);
    mmSm.applyDisplayConfig();
    assert(std::abs(mmSm.getScaleXForScreen(*mmScreen) - 1.0f) < 0.001f);
    mmSm.render(mmRend);

    // 4. NewGameScreen and LoadGameScreen respect windowed_subscreens over
    // MainMenuScreen
    mmCfg.setUiScale(2);
    mmCfg.setWindowedSubScreensEnabled(false);
    mmSm.applyDisplayConfig();

    auto ngPtr = std::make_unique<Viceroy::NewGameScreen>(
        Viceroy::NewGameType::NewWorld);
    Viceroy::NewGameScreen *ngScreen = ngPtr.get();
    mmSm.pushScreen(std::move(ngPtr));
    mmSm.applyPendingTransitions();
    assert(ngScreen->supportsWindowedSubScreen());
    assert(ngScreen->getCurrentSubScreen() != nullptr);
    assert(ngScreen->getCurrentSubScreen()->supportsWindowedSubScreen());
    assert(!mmSm.isScreenWindowed(*ngScreen));
    const SDL_Rect ngFullVp = mmSm.getViewportForScreen(*ngScreen);
    assert(ngFullVp.w == 1130 && ngFullVp.h == 706);

    mmCfg.setWindowedSubScreensEnabled(true);
    mmSm.applyDisplayConfig();
    assert(mmSm.isScreenWindowed(*ngScreen));
    const SDL_Rect ngWinVp = mmSm.getViewportForScreen(*ngScreen);
    assert(ngWinVp.w == 640 && ngWinVp.h == 400);
    assert(std::abs(mmSm.getScaleXForScreen(*ngScreen) - 2.0f) < 0.001f);
    assert(std::abs(ngScreen->getCurrentSubScreen()->getScaleX() - 2.0f) <
           0.001f);
    mmSm.render(mmRend);

    mmSm.popScreen();
    mmSm.applyPendingTransitions();
    assert(mmSm.getCurrentScreen() == mmScreen);

    mmCfg.setWindowedSubScreensEnabled(false);
    mmSm.applyDisplayConfig();
    auto lgPtr = std::make_unique<Viceroy::LoadGameScreen>();
    Viceroy::LoadGameScreen *lgScreen = lgPtr.get();
    mmSm.pushScreen(std::move(lgPtr));
    mmSm.applyPendingTransitions();
    assert(lgScreen->supportsWindowedSubScreen());
    assert(!mmSm.isScreenWindowed(*lgScreen));
    assert(mmSm.getViewportForScreen(*lgScreen).w == 1130);

    mmCfg.setWindowedSubScreensEnabled(true);
    mmSm.applyDisplayConfig();
    assert(mmSm.isScreenWindowed(*lgScreen));
    const SDL_Rect lgWinVp = mmSm.getViewportForScreen(*lgScreen);
    assert(lgWinVp.w == 640 && lgWinVp.h == 400);
    assert(std::abs(mmSm.getScaleXForScreen(*lgScreen) - 2.0f) < 0.001f);
    mmSm.render(mmRend);

    mmSm.popScreen();
    mmSm.applyPendingTransitions();
    assert(mmSm.getCurrentScreen() == mmScreen);

    SDL_DestroyRenderer(mmRend);
    SDL_FreeSurface(mmSurf);
  }
}

void test_asset_setup_validation_and_copy() {
  TempDir dir("asset_setup");

  // 1. Copyable extension filter (required + optional vs DOS runtime junk)
  for (const char *ext :
       {".ss", ".SS", ".pik", ".ff", ".pal", ".mp", ".mov", ".txt", ".dat",
        ".bin", ".col", ".sav", ".sf2", ".ext"}) {
    assert(Viceroy::isCopyableAssetExtension(ext));
  }
  for (const char *ext :
       {".exe", ".EXE", ".ovl", ".bat", ".com", ".drv", ".doc", ".hlp", ""}) {
    assert(!Viceroy::isCopyableAssetExtension(ext));
  }

  // 2. Empty / incomplete folder fails validation with missing files list
  const auto emptyVal = Viceroy::validateAssetsDirectory(dir.path / "missing");
  assert(!emptyVal.valid);
  assert(emptyVal.missingRequiredFiles.size() == 9);

  dir.writeFile("partial/VICEROY.PAL", "pal");
  const auto partialVal =
      Viceroy::validateAssetsDirectory(dir.path / "partial");
  assert(!partialVal.valid);
  assert(partialVal.missingRequiredFiles.size() == 8);

  // 3. Lowercase source files inside GOG/Steam MPS/COLONIZE subfolder resolve
  // and copy cleanly
  const std::string srcSub = "gog_root/MPS/COLONIZE/";
  dir.writeFile(srcSub + "viceroy.pal", "pal");
  dir.writeFile(srcSub + "fontintr.ff", "ff1");
  dir.writeFile(srcSub + "fontsmal.ff", "ff2");
  dir.writeFile(srcSub + "names.txt", "names");
  dir.writeFile(srcSub + "game.txt", "game");
  dir.writeFile(srcSub + "labels.txt", "labels");
  dir.writeFile(srcSub + "menu.txt", "menu");
  dir.writeFile(srcSub + "icons.ss", "ss");
  dir.writeFile(srcSub + "openmenu.pik", "pik");
  dir.writeFile(srcSub + "amer2.mp", "mp");
  dir.writeFile(srcSub + "intro.mov", "mov");
  dir.writeFile(srcSub + "cycle.dat", "dat");
  dir.writeFile(srcSub + "coldig.bin", "bin");
  dir.writeFile(srcSub + "gsound.col", "col");
  dir.writeFile(srcSub + "colony00.sav", "sav");
  dir.writeFile(srcSub + "SoundFont.SF2", "sf2");
  dir.writeFile(srcSub + "game.txt.ext", "ext");
  // Non-game DOS runtime files that must NOT be copied
  dir.writeFile(srcSub + "VICEROY.EXE", "exe");
  dir.writeFile(srcSub + "MPS.OVL", "ovl");
  dir.writeFile(srcSub + "INSTALL.BAT", "bat");
  dir.writeFile(srcSub + "README.DOC", "doc");

  const auto resolvedVal =
      Viceroy::resolveSourceAssetsDirectory(dir.path / "gog_root");
  assert(resolvedVal.valid);
  assert(resolvedVal.resolvedDir ==
         (dir.path / "gog_root" / "MPS" / "COLONIZE"));
  assert(resolvedVal.missingRequiredFiles.empty());

  const auto destDir = dir.path / "user_assets";
  const auto copyRes =
      Viceroy::copyRequiredAssets(dir.path / "gog_root", destDir);
  assert(copyRes.success);
  assert(copyRes.filesCopied == 17);
  assert(std::filesystem::exists(destDir / "VICEROY.PAL"));
  assert(std::filesystem::exists(destDir / "FONTINTR.FF"));
  assert(std::filesystem::exists(destDir / "FONTSMAL.FF"));
  assert(std::filesystem::exists(destDir / "NAMES.TXT"));
  assert(std::filesystem::exists(destDir / "GAME.TXT"));
  assert(std::filesystem::exists(destDir / "LABELS.TXT"));
  assert(std::filesystem::exists(destDir / "MENU.TXT"));
  assert(std::filesystem::exists(destDir / "COLDIG.BIN"));
  assert(std::filesystem::exists(destDir / "GSOUND.COL"));
  assert(std::filesystem::exists(destDir / "COLONY00.SAV"));
  assert(std::filesystem::exists(destDir / "GAME.TXT.EXT"));
  assert(std::filesystem::exists(destDir / "soundfont.sf2"));
  assert(!std::filesystem::exists(destDir / "VICEROY.EXE"));
  assert(!std::filesystem::exists(destDir / "MPS.OVL"));
  assert(!std::filesystem::exists(destDir / "INSTALL.BAT"));
  assert(!std::filesystem::exists(destDir / "README.DOC"));

  // Arbitrary nested subfolder naming/casing resolves automatically via BFS
  const std::string customSub = "cdrom_root/Data/Viceroy/";
  dir.writeFile(customSub + "Viceroy.Pal", "pal");
  dir.writeFile(customSub + "FontIntr.Ff", "ff1");
  dir.writeFile(customSub + "FontSmal.Ff", "ff2");
  dir.writeFile(customSub + "Names.Txt", "names");
  dir.writeFile(customSub + "Game.Txt", "game");
  dir.writeFile(customSub + "Labels.Txt", "labels");
  dir.writeFile(customSub + "Menu.Txt", "menu");
  // Missing COLDIG.BIN / GSOUND.COL must fail validation (audio files are required)
  assert(!Viceroy::resolveSourceAssetsDirectory(dir.path / "cdrom_root").valid);
  dir.writeFile(customSub + "Coldig.Bin", "bin");
  dir.writeFile(customSub + "Gsound.Col", "col");
  const auto customVal =
      Viceroy::resolveSourceAssetsDirectory(dir.path / "cdrom_root");
  assert(customVal.valid);
  assert(customVal.resolvedDir == (dir.path / "cdrom_root" / "Data" / "Viceroy"));
  const auto customDest = dir.path / "custom_user_assets";
  const auto customCopy =
      Viceroy::copyRequiredAssets(dir.path / "cdrom_root", customDest);
  assert(customCopy.success);
  assert(customCopy.filesCopied == 9);
  assert(Viceroy::validateAssetsDirectory(customDest).valid);

  // Steam libraryfolders.vdf parsing + macOS Boxer Steam bundle auto-detection
  const auto steamPrimary = dir.path / "fake_steam";
  const auto steamSecondary = dir.path / "fake_steam_lib2";
  const std::string boxerRel =
      "fake_steam_lib2/steamapps/common/Sid Meier's Colonization/"
      "Sid Meier's Colonization.app/Contents/Resources/"
      "Sid_Meier's_Colonization.boxer/C.harddisk/MPS/COLONIZE/";
  dir.writeFile(boxerRel + "VICEROY.PAL", "pal");
  dir.writeFile(boxerRel + "FONTINTR.FF", "ff1");
  dir.writeFile(boxerRel + "FONTSMAL.FF", "ff2");
  dir.writeFile(boxerRel + "NAMES.TXT", "names");
  dir.writeFile(boxerRel + "GAME.TXT", "game");
  dir.writeFile(boxerRel + "LABELS.TXT", "labels");
  dir.writeFile(boxerRel + "MENU.TXT", "menu");
  dir.writeFile(boxerRel + "COLDIG.BIN", "bin");
  dir.writeFile(boxerRel + "GSOUND.COL", "col");

  std::string escapedSec = steamSecondary.string();
  for (size_t pos = 0; (pos = escapedSec.find('\\', pos)) != std::string::npos;
       pos += 2) {
    escapedSec.replace(pos, 1, "\\\\");
  }
  dir.writeFile(
      "fake_steam/steamapps/libraryfolders.vdf",
      "\"libraryfolders\"\n"
      "{\n"
      "    \"0\"\n"
      "    {\n"
      "        \"path\"\t\t\"" + steamPrimary.string() + "\"\n"
      "    }\n"
      "    \"1\"\n"
      "    {\n"
      "        \"path\"\t\t\"" + escapedSec + "\"\n"
      "    }\n"
      "}\n");

  const auto parsedLibs = Viceroy::parseSteamLibraryFoldersVdf(
      steamPrimary / "steamapps" / "libraryfolders.vdf");
  assert(parsedLibs.size() == 2);
  assert(parsedLibs[1] == steamSecondary);

  const auto detectedSteam =
      Viceroy::detectInstalledAssetsDirectory({steamPrimary});
  assert(detectedSteam.has_value());
  assert(*detectedSteam ==
         (steamSecondary / "steamapps" / "common" / "Sid Meier's Colonization" /
          "Sid Meier's Colonization.app" / "Contents" / "Resources" /
          "Sid_Meier's_Colonization.boxer" / "C.harddisk" / "MPS" / "COLONIZE"));

  // Self-copy is a safe 0-file no-op
  const auto selfCopy = Viceroy::copyRequiredAssets(destDir, destDir);
  assert(selfCopy.success);
  assert(selfCopy.filesCopied == 0);

  // 4. ClientConfig 4-level fallback resolves valid defaultDirOverride
  // automatically
#ifndef _WIN32
  {
    const char *prevAssetsEnv = std::getenv("VICEROY_ASSETS_PATH");
    const std::string savedAssetsEnv = prevAssetsEnv ? prevAssetsEnv : "";
    unsetenv("VICEROY_ASSETS_PATH");

    Viceroy::ClientConfig emptyCfg;
    assert(emptyCfg.resolveAssetsPath("", (dir.path / "partial").string())
               .empty());
    assert(emptyCfg.resolveAssetsPath("", destDir.string()) ==
           destDir.string());

    emptyCfg.setAssetsPath("/explicit/cfg/path");
    assert(emptyCfg.resolveAssetsPath("", destDir.string()) ==
           "/explicit/cfg/path");

    setenv("VICEROY_ASSETS_PATH", "/explicit/env/path", 1);
    assert(emptyCfg.resolveAssetsPath("", destDir.string()) ==
           "/explicit/env/path");
    assert(emptyCfg.resolveAssetsPath("/explicit/cli/path", destDir.string()) ==
           "/explicit/cli/path");

    if (prevAssetsEnv != nullptr) {
      setenv("VICEROY_ASSETS_PATH", savedAssetsEnv.c_str(), 1);
    } else {
      unsetenv("VICEROY_ASSETS_PATH");
    }
  }
#endif
}

void test_browseable_path_inputs_and_native_dialog_helper() {
  // 1. TextParser parses @type=dir, @type=directory, and @type=file
  Colonize::TextParser parser;
  const auto parsed = parser.parse(
      "@CUSTOM_PATHS\n"
      "@width=280\n"
      "Path Settings\n"
      "@options\n"
      "Assets ~Directory: @id=assets_path @type=dir\n"
      "Viceroy ~Saves Dir: @id=saves_path @type=directory\n"
      "Sound~Font Path: @id=soundfont @type=file\n"
      "@END\n");
  assert(parsed.hasEntry("CUSTOM_PATHS"));
  const auto *entry = parsed.getEntry("CUSTOM_PATHS");
  assert(entry != nullptr);
  assert(entry->options.size() == 3);
  assert(entry->options[0].controlType == Colonize::OptionControlType::DirectoryInput);
  assert(entry->options[1].controlType == Colonize::OptionControlType::DirectoryInput);
  assert(entry->options[2].controlType == Colonize::OptionControlType::FileInput);

  // 2. Dialog predicates & built-in extensions/GAME.TXT.EXT
  assert(std::filesystem::exists("extensions/GAME.TXT.EXT"));
  const auto extFile = parser.parseFile("extensions/GAME.TXT.EXT");
  assert(extFile.hasEntry("VICEROY_PATHS"));
  assert(extFile.hasEntry("VICEROY_AUDIO"));

  const auto *pathsEntry = extFile.getEntry("VICEROY_PATHS");
  assert(pathsEntry != nullptr);
  Viceroy::Dialog pathsDlg(*pathsEntry);
  assert(pathsDlg.hasTypedInputOptions());
  assert(pathsDlg.getOptions()[0].isDirectoryInput());
  assert(pathsDlg.getOptions()[0].isBrowseableInput());
  assert(pathsDlg.getOptions()[0].isTypedInputControl());
  assert(pathsDlg.getOptions()[0].isInputField);
  assert(pathsDlg.getOptions()[1].isDirectoryInput());

  const auto *audioEntry = extFile.getEntry("VICEROY_AUDIO");
  assert(audioEntry != nullptr);
  Viceroy::Dialog audioDlg(*audioEntry);
  assert(audioDlg.hasTypedInputOptions());
  const auto *sfOpt = audioDlg.findOptionById("soundfont");
  assert(sfOpt != nullptr);
  assert(sfOpt->isFileInput());
  assert(sfOpt->isBrowseableInput());
  assert(sfOpt->isTypedInputControl());

  // 3. OptionRegistry populates .sf2 filter & Screen Ctrl+O triggers NativeFileDialog
  struct PickerResetGuard {
    ~PickerResetGuard() {
      Viceroy::setDirectoryPickerOverrideForTesting({});
      Viceroy::setFilePickerOverrideForTesting({});
    }
  } guard;

  std::string lastDirPrompt;
  std::string lastDirInitial;
  Viceroy::setDirectoryPickerOverrideForTesting(
      [&](const std::string &prompt,
          const std::string &initialDir) -> std::optional<std::string> {
        lastDirPrompt = prompt;
        lastDirInitial = initialDir;
        return std::string("/picked/colonization/dir");
      });

  std::string lastFilePrompt;
  std::vector<Viceroy::NativeFileFilter> lastFileFilters;
  Viceroy::setFilePickerOverrideForTesting(
      [&](const std::string &prompt, const std::string &,
          const std::vector<Viceroy::NativeFileFilter> &filters)
          -> std::optional<std::string> {
        lastFilePrompt = prompt;
        lastFileFilters = filters;
        return std::string("/picked/soundfonts/SC55.sf2");
      });

  Viceroy::ClientConfig cfg;
  cfg.setAssetsPath("/initial/assets");
  cfg.setUseCustomSoundFontEnabled(true);
  Viceroy::OptionRegistry reg;
  reg.registerBuiltinViceroyOptions();
  Viceroy::OptionContext ctx{};
  ctx.clientConfig = &cfg;

  reg.loadDialogStates(pathsDlg, ctx);
  reg.loadDialogStates(audioDlg, ctx);
  assert(pathsDlg.getOptionInputTextById("assets_path") == "/initial/assets");
  assert(audioDlg.findOptionById("soundfont")->fileFilters.size() == 1);
  assert(audioDlg.findOptionById("soundfont")->fileFilters[0].extensions ==
         std::vector<std::string>{"sf2"});

  MockScreen screen;
  int activatedIdx = -1;
  pathsDlg.setSelectedIndex(0);
  SDL_Event ctrlO{};
  ctrlO.type = SDL_KEYDOWN;
  ctrlO.key.keysym.sym = SDLK_o;
  ctrlO.key.keysym.mod = KMOD_CTRL;
  assert(screen.driveModal(ctrlO, pathsDlg, {}, [&](int idx) {
    activatedIdx = idx;
    reg.saveDialogStates(pathsDlg, ctx);
  }));
  assert(activatedIdx == 0);
  assert(lastDirPrompt == "Select Assets Directory");
  assert(lastDirInitial == "/initial/assets");
  assert(pathsDlg.getOptionInputTextById("assets_path") == "/picked/colonization/dir");
  assert(cfg.getAssetsPath() == "/picked/colonization/dir");

  const int sfIdx = audioDlg.findOptionIndexById("soundfont");
  assert(sfIdx >= 0);
  audioDlg.setSelectedIndex(sfIdx);
  activatedIdx = -1;
  assert(screen.driveModal(ctrlO, audioDlg, {}, [&](int idx) {
    activatedIdx = idx;
    reg.saveDialogStates(audioDlg, ctx);
  }));
  assert(activatedIdx == sfIdx);
  assert(lastFilePrompt == "Select SoundFont Path");
  assert(lastFileFilters.size() == 1 && lastFileFilters[0].extensions[0] == "sf2");
  assert(cfg.getSoundFontPath() == "/picked/soundfonts/SC55.sf2");

  // 4. Optional DialogRenderer hit-testing check when real fonts are configured
  const std::string assetsDir = ViceroyTest::getAssetsDirString();
  if (!assetsDir.empty()) {
    SDL_Surface *surf =
        SDL_CreateRGBSurfaceWithFormat(0, 640, 400, 32, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *rend = SDL_CreateSoftwareRenderer(surf);
    auto fm = std::make_shared<Viceroy::FontManager>();
    fm->setAssetsPath(assetsDir);
    if (fm->loadDefaultPalette() && fm->loadStandardFonts()) {
      Viceroy::DialogRenderer dr(rend, 640, 400);
      dr.setPalette(fm->getPalette());
      dr.setFontManager(fm);
      dr.renderDialog(pathsDlg);

      const auto &font = fm->getNormalFont() ? *fm->getNormalFont() : *fm->getSmallFont();
      (void)font;
      // Scan across rendered dialog area for the browse button of option 0
      int foundX = -1;
      int foundY = -1;
      for (int y = 0; y < 400 && foundX < 0; y += 2) {
        for (int x = 0; x < 640; x += 2) {
          if (dr.getInputBrowseButtonOptionAtPoint(pathsDlg, x, y) == 0) {
            foundX = x;
            foundY = y;
            break;
          }
        }
      }
      assert(foundX >= 0 && foundY >= 0);

      screen.setDialogRenderer(&dr);
      Viceroy::setDirectoryPickerOverrideForTesting(
          [](const std::string &, const std::string &) {
            return std::optional<std::string>("/clicked/browse/assets");
          });
      SDL_Event md{};
      md.type = SDL_MOUSEBUTTONDOWN;
      md.button.button = SDL_BUTTON_LEFT;
      md.button.x = foundX;
      md.button.y = foundY;
      SDL_Event mu{};
      mu.type = SDL_MOUSEBUTTONUP;
      mu.button.button = SDL_BUTTON_LEFT;
      mu.button.x = foundX;
      mu.button.y = foundY;
      activatedIdx = -1;
      screen.driveModal(md, pathsDlg, {}, {});
      screen.driveModal(mu, pathsDlg, {}, [&](int idx) {
        activatedIdx = idx;
        reg.saveDialogStates(pathsDlg, ctx);
      });
      assert(activatedIdx == 0);
      assert(cfg.getAssetsPath() == "/clicked/browse/assets");
    }
    SDL_DestroyRenderer(rend);
    SDL_FreeSurface(surf);
  }
}

} // namespace

int main() {
  runTest("test_override_and_new_entries", test_override_and_new_entries);
  runTest("test_inherit_ui_lines_options_and_checkbox_shorthand",
          test_inherit_ui_lines_options_and_checkbox_shorthand);
  runTest("test_inherit_positional_directives_and_csv_patching",
          test_inherit_positional_directives_and_csv_patching);
  runTest("test_inline_and_preceding_metadata_parsing",
          test_inline_and_preceding_metadata_parsing);
  runTest("test_multilayer_overlay_precedence",
          test_multilayer_overlay_precedence);
  runTest("test_gamedata_end_to_end_and_missing_base_failfast",
          test_gamedata_end_to_end_and_missing_base_failfast);
  runTest("test_action_id_roundtrip", test_action_id_roundtrip);
  runTest("test_gamemenu_extensions_and_layout",
          test_gamemenu_extensions_and_layout);
  runTest("test_dialog_extensions_and_id_binding",
          test_dialog_extensions_and_id_binding);
  runTest("test_real_assets_non_regression", test_real_assets_non_regression);
  runTest("test_builtin_extensions_viceroy_options",
          test_builtin_extensions_viceroy_options);
  runTest("test_client_config_roundtrip", test_client_config_roundtrip);
  runTest("test_asset_setup_validation_and_copy",
          test_asset_setup_validation_and_copy);
  runTest("test_browseable_path_inputs_and_native_dialog_helper",
          test_browseable_path_inputs_and_native_dialog_helper);
  runTest("test_savegame_extension_trailer_and_vanilla_parity",
          test_savegame_extension_trailer_and_vanilla_parity);
  runTest("test_vsv_native_save_format_and_dialogs",
          test_vsv_native_save_format_and_dialogs);
  runTest("test_option_registry_dialog_sync", test_option_registry_dialog_sync);
  runTest("test_dropdown_ext_parsing_and_dialog_interaction",
          test_dropdown_ext_parsing_and_dialog_interaction);
  runTest("test_option_registry_display_choices_and_callbacks",
          test_option_registry_display_choices_and_callbacks);
  runTest("test_ultrawide_display_metrics_and_overworld_layout",
          test_ultrawide_display_metrics_and_overworld_layout);
  runTest("test_main_menu_viceroy_options_and_campaign_disable",
          test_main_menu_viceroy_options_and_campaign_disable);

  std::cout << "\nExtension Framework Test Summary: " << gTestsPassed << " / "
            << gTestsRun << " tests passed.\n";
  return (gTestsPassed == gTestsRun) ? 0 : 1;
}
