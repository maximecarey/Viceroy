# Gameplay Mechanics Implementation: Epics & User Stories Roadmap

This document provides a comprehensive inventory, architectural blueprint, and work breakdown structure (Epics and User Stories) to transition **Viceroy** from a visual presentation prototype to a fully interactive, feature-complete reimplementation of *Sid Meier's Colonization* (MicroProse, 1994).

This specification is directly verified against the original **Colonization Instruction Manual**, **Technical Supplement**, and **Player Aid Reference Cards** (MicroProse, 1994).

---

## 1. Executive Summary & Current State Inventory

### 1.1 What Has Been Implemented (The Visual & Engine Foundation)

The Viceroy engine has achieved high visual and architectural fidelity across foundational systems:

- **Asset Decoding & Resource Parsers (`libcolonize`):**
  - Little-endian binary parsers for DOS archives (`MadsPack`), compressed graphics (`RleDecoder`, `SpriteSheet`, `Picture`), bitmap fonts (`Font`), text dictionaries (`TextParser`), terrain maps (`Map`), digital PCM sound (`Coldig`), and Ken Lagace's multi-voice MIDI sequence driver (`Gsound`).
- **World Map Rendering & Autotiling:**
  - 16-state bitmask autotiling, shoreline corner stitching, river transitions, dithered terrain blending, physical overlay sprites (`PHYS0.SS`), Indian village icons, and unit blink cycles.
  - Multi-level zoom system (15×12 up to 120×96), coordinate conversions, mini-map panning, and click-and-drag navigation.
- **Colony View Layout & Visuals (`ColonyScreen`):**
  - Authentic 320×200 layout with top status bar, 6 fallback static settlement lot layouts (`0..5`: Isabella, Recife, Trois-Rivières, Vlissingen, New Amsterdam, Roanoke) plus the DOS 15-slot PRNG layout generator driven by `TailData::colonyLayoutSeed` (`PARCH.SS`, `BUILDING.SS`, `BDARK.SS`), surrounding lands 3×3 mini-map (`WOODTILE.SS`), middle section (`COLONY.PIK`, rebel sentiment gauge, harbor pier docks, cargo bins, military unit roster), and warehouse inventory bar.
  - Pixel-perfect DOS alignment: Top status bar text at $y=0$, warehouse inventory Exit button label at $(306, 179)$ from `LABELS.TXT @MISC 210`, 14×13 mode switcher buttons with sunken/raised drop shadows in `StockBlue` and `InactiveBorder` (palette index 57), 2-row resource output zone (`y = 135` raw, `y = 164..165` lumber/hammers), Town Hall belfry bell positioning and produced Liberty Bells (individual icons up to 3, compacted badge when $>3$, never disappearing when statesman is assigned), Carpenter's Shop hammer production icons (individual icons up to 3 at $x=12, 19, 26, y=80$, compacted badge with white `FontType::Tiny` count when $>3$), mini-map multi-pass rendering with stockade overlay and centered iron ore, food production row with deficit visualization (Red X from `ICONS.SS` Sprite 55 overlaying food icons for missing sustenance), and authentic always-on number mode (`'N'` hotkey toggling numbers across all resource counters).
  - Fortifications & Multi-tier Buildings: Cumulative bitmask decoding (`0`=None, `1`=Stockade, `3`=Fort, `7`=Fortress), correctly mapping colonies such as Bahia (`stockade = 3` $\to$ Fort) and Isabella (`stockade = 7` $\to$ Fortress).
  - Interactive selection and focus target cycling for colonists, stationed sentries, harbor ships, and inventory bins.
- **User Interface & Shell:**
  - Complete drop-down menu bar (`GameMenu`) driven by `MENU.TXT` and hotkeys.
  - Modal dialog renderer (`DialogRenderer`) supporting radio lists, input text boxes, and buttons.
  - Multi-phase New Game creation flow (`NewGameScreen`), save slot browser (`LoadGameScreen`), all 10 interactive adviser report screens (`F1`–`F10`), and interactive Colonizopedia (`ColonizopediaScreen`).
- **Data & Audio Subsystems:**
  - Comprehensive Game State representation (`GameState`) mirroring the binary save format (`SaveGame.h`).
  - Cross-platform sound effects mixer (`SoundManager`) and multi-voice MIDI soundtrack player with soundfont support.
- **World Map Unit Movement, Exploration & Action Engine (Epic 1 — `[COMPLETED]`):**
  - Sub-points movement system ($1\text{ MP} = 3\text{ sub-points}$), road/river $\frac{1}{3}\text{ MP}$ discounts, guaranteed 1-step rule, 8-directional A* pathfinding, and drag-move multi-turn `GoTo` orders (`MovementSystem`).
  - Smooth MS-DOS PIT timer-derived movement animation ($0.500\text{s}$ standard, $0.250\text{s}$ fast piece slide, $0.200\text{s}$ inter-step pause).
  - Fog of War sight radius evaluation, one-way biome edge blending onto `PHYS0.SS` shroud tiles, and New World landfall woodcut / `@LANDHO` naming (`FogOfWarSystem`).
  - Unit command states (`Sentry`, `Fortify` $\to$ `Fortified`, `Wait`, `Disband`), Pioneer terrain improvements (Road, Plow, Clear Forest + 20 lumber delivery), transport boarding/disembarkation, and `UnitSelectionDialog` (`UnitActionSystem`).
  - Lost City Rumor mathematical determination and risk/reward resolution (`@LOSTCITY1..9`, `@SCREWED`, `@BURIAL1..3`, `@LOSTCITY0` Fountain of Youth 8-recruit wave, `MSS3.SS` advisor portrait, and *Hernando de Soto* protection in `ExplorationSystem`).
- **Colony Management, Economy & Turn Lifecycle (Epic 2 & Epic 9 — `[COMPLETED]`):**
  - Colony founding flow (`B`) with coastal (`@NOPORT`), native land (`@INDIANLAND`), and sequential `COLONY.TXT` naming (`UnitActionSystem`).
  - Interactive citizen drag-and-drop assignment across outdoor tiles, indoor workshops, harbor docks, fence gate sentry posts, and warehouse equipment bins, plus stockade minimum population floor (`@KEEPSTOCKADE`) and colony abandonment (`@ABANDON`) (`Colony`, `ColonyScreen`).
  - Data-driven outdoor resource harvesting, indoor workshop manufacturing, building/unit construction queues, rush-buying (`@BUYME0`/`@BUYME1`), food consumption/growth/starvation, Sons of Liberty bonuses and Tory inefficiency penalties, church crosses, Schoolhouse/College/University specialty training, and warehouse carrier cargo drag-and-drop transfer with warehouse capacity warnings (`@WAREHOUSEFULL`) (`Colony`, `ColonyScreen`, `TurnSystem`).
  - Two-phase calendar progression (1492–1600 annual, 1600–1850 seasonal), sequential turn-start alert queues, and `WoodcutScreen` overlays (`TurnSystem`).
- **European Commerce & Transatlantic Transit (Epic 3 — `[COMPLETED]`):**
  - Fully interactive `EuropeScreen` matching `EUROPE.PIK` composition: Top info bar (home port, nation gold, tax rate, net trading summary), 3 transit/harbor boxes ("Bound for America", "Expected Soon", and Harbor Port with 6 cargo hold slots), quayside docks with waiting immigrants, 16 commodity trading bays ($x: 0..303, y: 179..199$) with bid/ask prices and boycott flags, Exit button ($x: 304..320, y: 180..200$), and action shortcuts (`R`, `P`, `T`, `E`/`ESC`).
  - Atlantic sea voyages and transatlantic state machine (`BoundForEurope`, `BoundForAmerica`, `ExpectedSoonInAmerica`, `InPort`, `Docks`) using MicroProse coordinate-space encoding ($x \ge 228$), mid-voyage reversal between "Expected Soon" and "Bound for America", high sea lane confirmation prompt (`@SAILHOME`), Europe departure confirmation (`@SAILAWAY`), and return to the ship's High Seas departure square.
  - Dynamic commodity trading and price fluctuations: bid/ask pricing, tax deductions, volume accumulation in `TradeData`, price drop/rise thresholds down to floors and up to ceilings, and Dutch market stability trait.
  - Royal tax hikes and Boston Tea Party boycotts: periodic King tax demands (`@KINGTAX`), player choices to kiss pinky ring or hold a Tea Party boycott (`@TEAPARTY`), cargo dumped into sea at colonial harbor, parliamentary boycott flags, and boycott resolution via back-taxes (`@KISSUP`) or *Jakob Fugger* in Continental Congress.
  - Immigrant recruitment, specialist university training (`@KINGRECRUIT`), shipyard purchases (`@PURCHASE`), dock colonist orders (`@EUROPEARM`), and escalating artillery costs.
- **Continental Congress & Founding Fathers System (Epic 4 — `[COMPLETED]`):**
  - National liberty bell accumulation from colony turn ticks into `libertyBellsTotal` and `libertyBellsLastTurn`.
  - Ground-truth reverse-engineered election threshold formulas (`VICEROY.EXE:0x3c0b6`) factoring difficulty, prior father count, 50-year century milestones, and post-declaration threshold.
  - Founding father nomination dialogs (`@WHICHFREEDOM`) and election announcements (`@FREEDOM`) associated with the Political Advisor.
  - Full passive and immediate traits implemented across all 25 Founding Fathers (Fugger boycott clearance, John Paul Jones frigate gift, Las Casas native convert assimilation, Coronado colony visibility, Hudson fur yield, Stuyvesant Custom House unlock, Bolivar SoL boost, Magellan naval MP bonus, Paine tax bells, La Salle stockade, etc.).
  - Interactive `CongressScreen` (`F3` hotkey / menu) with ground-truth Z-index compositing (`VICEROY.EXE:0x1eafa`) over `CCBKGD.PIK`.
- **Native American Tribes, Diplomacy, Trade & Missions (Epic 5 — `[COMPLETED]`):**
  - Homeland territory squares, village tiers (`Camps`, `Villages`, `Cities`), capital stars (`ICONS.SS:17`), and authentic surrounding lands totem poles (`ICONS.SS:108`) driven by same-continent octagonal village claim radius (`1/2/3` by tribe tech level), met-tribe visibility (`0x20`), European claim bit (`Layer 1 & 0x10`), and Peter Minuit waivers (`NativeSystem`, `ColonySurroundingsWidget`, `SettlementRenderer`).
  - Data-driven village alarm evaluation (`calculateVillageThreat`, `calculateVillageAlarm`), tension accumulation (`IndianRelationsData::tensionAccumulator` & `aggr`), exclamation markers (1–3 green/cyan/yellow/red exclams with bright/dark tones), and rival European threat coloring.
  - Scout chieftain meetings (`@CHIEFHOWDY`, `@CHIEFGUIDES`, `@CHIEFAREA` shroud revelation across the continent, `@CHIEFGIFT`, `@CHIEFBORED`, `@CHIEFKILL`).
  - "Live Among the Natives" specialty education system (`@LEARNSTAY`), petty criminal rejection (`@LEARNCRIMINAL`), master specialist handling (`@LEARNMASTER`), and single-use village skill exhaustion (`@LEARNALREADY`).
  - Jesuit missionary system: mission establishment, inline black-boxed cross markers, heresy trials and martyrdom (`@HERESY0`/`@HERESY1`), inciting Indian war parties against European rivals (`@INDIANWARPATH`, `@INDIANWARPATH2`), and 8-turn loss-of-faith convert countdown (`@DEADCONVERTS`).
  - Tribal trade bartering & haggling (`@TRADE0`, `@TRADE1`), Consecutive Trade Rule commodity boycott (`@BADCARGO`), brave weapon militarization (muskets/horses), and Jan de Witt foreign colonial trade.
  - Treasure caravan transport (6 cargo holds, 1 MP, Galleon transport, King's galleon offer with 50% commission vs Hernan Cortes free transport).
- **Combat Resolution, Military Warfare & Naval Engagements (Epic 6 — `[COMPLETED]`):**
  - Full combat odds evaluation, unit base attack/defense queries from `NAMES.TXT`, terrain defense bonuses (Forest $+50\%$, Hills $+100\%$, Mountains $+150\%$), stockade/fort/fortress fortification bonuses ($+100\%/+150\%/+200\%$), mounted cavalry open-ground charge ($+50\%$), and artillery bombardment.
  - Probabilistic battle resolution, unit loss cascade hierarchy (Dragoon $\to$ Soldier $\to$ Colonist $\to$ Captured, Artillery $\to$ Damaged $\to$ Destroyed, Ship $\to$ Damaged to port, Privateer $\to$ Sunk).
  - George Washington $100\%$ guaranteed battlefield veteran promotion.
  - Colony sieges, capturing settlements, plundering gold, and Paul Revere minuteman defense from warehouse muskets ($\ge 50$).
  - Indian village conquest, Aztec/Inca spoils, and Hernan Cortes $+50\%$ treasure bonus.
  - Coastal Fort and Fortress automatic bombardment of passing enemy ships.
  - Naval warfare, warship patrol zones, and Privateer commerce raiding without war declaration.
  - Mercenary combined arms packages offered to wealthy players ($\ge 5000$ gold).
- **Declaration of Independence & The Revolutionary War (Epic 7 — `[COMPLETED]`):**
  - Sons of Liberty prerequisites ($\ge 50\%$; `@TOOTORY` check, `@DECLARE` confirmation, `@ALREADYREVOLUTION`).
  - Declaration of Independence signature ceremony (`DeclarationSignatureScreen`) rendering `DECOIND.PIK`, animated calligraphic cursive player signature from `DEC-UPP*.SS` and `DEC-LOW*.SS`, and signature flourish squiggle (`DEC-SQIG.SS`).
  - Post-declaration sentiment surge, dock closures, European docks and high-seas vessel/unit seizures (`@SEIZURELAND`, `@SEIZURESEA`), and wilderness ambush advice (`@AMBUSHHINT`).
  - King's Royal Expeditionary Force (REF) baseline initialization by difficulty and dynamic pre-revolution scaling (+1 unit per 100 liberty bells via `@KINGBUY`).
  - Popular Support ($+\text{SoL}\%$) and Tory Support ($+(100-\text{SoL})\%$) combat modifiers, $+50\%$ REF Bombardment bonus, $+50\%$ Allied Bombardment bonus, and Continental promotions (`ContinentalArmy` unit type 9, `ContinentalCavalry` unit type 7 with $+50\%$ wilderness ambush bonus). Defeated Tory Regulars permanently eliminated; Tory Cavalry demotes to Tory Regular.
  - Custom House automated export during revolution with 0% royal tax (bypasses European port blockade and boycotts; `TurnSystem.cpp`).
  - French Foreign Intervention Alliance summoned at $100 \times (\text{difficulty} + 1)$ post-declaration bells (`@CONSIDER`, `@INTERVENTION`, `@INTERVENE`, spawning 2 Men-O'-War, 2 Continental Army, 2 Continental Cavalry).
  - Victory and defeat evaluators (`@WINNING`, `@LOSING1`..`@LOSING3`, `@WARN1`..`@WARN3`), `ClosingCelebrationScreen`, official scoring formula with difficulty multipliers, and 24-rank historical epitaph mapping from `@SCORE` (`@EXPLOITS`, `@SCORED`).
- **Artificial Intelligence (AI) Engines (`Viceroy::AI` — Epic 8 — `[COMPLETED]`):**
  - Modular MS-DOS-faithful European and Native AI controllers (`ClassicEuropeanController`, `ClassicNativeController`, `AITurnManager`), swappable personality profiles (`AIPersonalityRegistry`), `OVL13` site evaluation and European logistics (`ClassicSiteEvaluator`, `ClassicEuropeLogistics`), `OVL14` 22-step colony governor (`ClassicColonyGovernor`), `AI1..AI19` unit tactics (`ClassicUnitTactics`), and `OVL12`/`OVL16` European & Native diplomacy (`ClassicDiplomacyStrategy`).
- **In-Game Reports, Advisers & Colonizopedia (Epic 10 — `[COMPLETED]`):**
  - Full suite of 10 interactive in-game advisers (`F1` through `F10`):
    - `F1` Terrain Information (`TerrainInfoScreen`): Tile yields, movement costs, ambush bonuses, improvement potential, deep-linking to Colonizopedia.
    - `F2` Religious Adviser (`ReligiousAdviserScreen`): Cross accumulation, European immigrant progress bar, docks recruit queue, and colony church/preacher census with click-to-zoom.
    - `F3` Continental Congress (`CongressScreen`): Multi-screen assembly chamber, liberty bell tracking, candidate presentation, and Founding Father compositing.
    - `F4` Labor Adviser (`LaborAdviserScreen`): Full empire-wide colonist census across 26 professions over `REPORT4.PIK` with 3-column layout, zoom-to-location dialog, and direct colony/map navigation.
    - `F5` Economic Adviser (`EconomicAdviserScreen`): 16 commodities, trade volumes, prices, net yields, boycotted goods, building upkeep, and treasury balances.
    - `F6` Colony Adviser (`ColonyAdviserScreen`): Tabulated overview of colonies, populations, food balances, construction projects, turns remaining, and SoL percentages with click-to-zoom.
    - `F7` Naval Adviser (`NavalAdviserScreen`): Fleet enumeration, locations (colonies, high seas with voyage turns, European port), destinations, and cargo holds summary. Deep-links to unit or opens Europe screen.
    - `F8` Foreign Affairs Adviser (`ForeignAffairsScreen`): Rival European nations, portraits, peace/war status, colonies, population, and military strength (disclosed via Jan de Witt).
    - `F9` Indian Adviser (`IndianAdviserScreen`): 8 native tribes, chieftain portraits, alarm levels, settlements discovered, active missions, and skills taught.
    - `F10` Colonization Score (`ScoreScreen`): Breakdown across population, congress, gold, rebel sentiment, and historical epitaph title with rank badges (`SCORE01.SS`..`SCORE24.SS`).
  - Interactive Colonizopedia (`ColonizopediaScreen`): Full in-game reference covering Cargo, Units, Terrain, Skills, Buildings, Founding Fathers, Miscellaneous Concepts, and a sorted Complete index from `PEDIA.TXT` and `MENU.TXT @PEDIA`, featuring 2-column paginated icon-card topic lists with sunken wooden bevel buttons (`(More)` / `(Exit)` from `LABELS.TXT`) and DOS-authentic `WOODPANL.PIK` article pages (`PediaGold` two-line tiny header and multi-line `{...}` emphasis, `TextGreen` body text, Cargo production chain rows with profession icons and 1+6 resource icons, and Unit showcases displaying all unframed icon variations plus single-line `Combat`/`Moves`/`Cargo Holds` stats from `NAMES.TXT` and `LABELS.TXT` directly above the unit title), returning directly to the caller on Escape or `(Exit)`.
- **Trade Routes, Automated Logistics & Custom House (Epic 11 — `[COMPLETED]`):**
  - 12-route / 4-stop / 6-cargo CRUD (`TradeRouteSystem`, `EditTradeRouteScreen`), land/sea BFS reachability checks, autonomous Wagon Train and merchant ship execution, manual mapboard load/unload/dump (`L`/`U`/`O`), and Custom House automated European exports.
- **1:1 DOS Playthrough Parity, Persistence, Settings & Polish (Epic 12 — `[COMPLETED]`):**
  - Save/load state parity across all 10 `COLONY00.SAV`–`COLONY09.SAV` slots, optional classic 300-unit / 100-colony limits, contextual `GSOUND.COL` `MusicScheduler` + `SoundManager` options sync, Royal Audience integration (`KingAudienceScreen`), retirement & 210-byte `HALLFAME.DAT` (`HallOfFame` / `HallOfFameScreen`, `RankScreen`), Silver mine depletion, Brewster immigration choice, overworld menu/cheat (`CUP`) completeness, tutorial hints (`@TUTORIAL1..19`), and `ColonyReportOptions` gating.
- **Display Scaling, Smooth Zoom & Sub-Screen Windowing (Epic 13 — `[COMPLETED]`):**
  - Centralized `DisplayMetrics` and ultra-wide responsive overworld (`ui_scale`, `window_resolution`, `fullscreen`), zoom-modulated edge scroll + smooth mouse-wheel zooming (`smooth_zoom`), and floating palette-framed windowed sub-screens (`windowed_subscreens`).
- **Non-Destructive Asset & Savegame Extension Framework (Epic 14 — `[COMPLETED]`):**
  - Companion `*.EXT` asset overlays (`@OVERRIDE` / `@INHERIT`, Story 14.1), global `ClientConfig` + `"VCRYEXT\0"` `.SAV` extensions + `OptionRegistry` & `@VICEROYOPTIONS` (Story 14.2), and unlimited named `.VSV` user saves & rotating `.VSV` autosaves stored in the user saves folder (Story 14.3).

### 1.2 What Requires Implementation (Remaining Gameplay Roadmap)

All 12 Core Version 1.0 Epics (**Epics 1–12**) and Post-1.0 **Epics 13–14** are completed. Only Post-1.0 **Epic 15** remains:

1. **Large Worlds, Custom Terrain Generators & AI Personality Setup (Epic 15 — Post-1.0):** Completing large-world support beyond the classic `227×255` MS-DOS coordinate limit (`TailData` dynamic scaling & chunked GPU textures, Story 15.1) alongside interactive World Size, Terrain Generator, and AI Personality selectors in `CustomizeSubScreen` (Story 15.2).

---

## 2. Target Architecture for Gameplay Mechanisms

To ensure performance, deterministic simulation, and testability, gameplay mechanisms are organized into clear domain layers:

```mermaid
flowchart TD
    subgraph UI ["Presentation & Input Layer"]
        GS[GameScreen / MapViewport]
        CS[ColonyScreen / Widgets]
        ES[EuropeScreen]
        Adv[Adviser Screens]
        DM[DialogManager / Menus]
    end

    subgraph Actions ["Action & Command Dispatcher"]
        ActionRouter[GameAction / Command System]
    end

    subgraph Simulation ["Domain Simulation Engine"]
        MoveSys[Movement & Pathfinding System]
        EconSys[Colony Economic & Production Engine]
        EuroSys[Europe Market & Transit Engine]
        CombatSys[Combat Resolution Engine]
        DiploSys[Diplomacy & Tribal Alarm Engine]
        CongSys[Continental Congress Engine]
        AISys[AI Decision & Execution Engine]
        TurnSys[Turn Lifecycle Orchestrator]
    end

    subgraph State ["Data & Persistence Layer"]
        GameState[Viceroy::GameState]
        GameData[Colonize::GameData - Text Tables]
        SaveGame[SaveGame Serializer / Parser]
    end

    UI --> ActionRouter
    ActionRouter --> Simulation
    Simulation --> State
    State -.-> UI
```

- **Pure Simulation Domain:** Economic calculations, combat odds, AI site evaluation, and calendar progression reside in standalone services operating directly on `GameState`.
- **Command / Reducer Pattern:** UI screens emit typed actions (`GameAction`), validated and applied to `GameState`, with event notifications dispatched for UI animations and dialog prompts.
- **Headless Testability:** All formulas and algorithms (matching [game-formulas.md](game-formulas.md)) can be verified in headless unit tests (`tests/`).

---

## 3. Reference Tables, Asset Mappings & Data-Driven Policy

> [!IMPORTANT]
> ### Data-Driven Engine Architecture & Zero Hardcoding Policy
> **The tables and charts in this section are extracted from the original game manual and player aid cards strictly for validation, reference, and unit testing assertion baselines.**
>
> In accordance with Viceroy's architecture:
> 1. **Zero Hardcoded Game Parameters:** No yields, movement costs, combat ratings, building costs, tool requirements, population prerequisites, cargo price drifts, or leader traits may be hardcoded into C++ source files.
> 2. **Zero Hardcoded Strings:** No dialog prompts, event descriptions, menu titles, button labels, nation names, or encyclopedic text may be hardcoded.
> 3. **Asset-Driven Queries:** All gameplay parameters and text strings **MUST be loaded dynamically from the original game assets** via [`Colonize::GameData`](../src/colonize/include/colonize/GameData.h) and [`Colonize::TextParser`](../src/colonize/include/colonize/TextParser.h).

### Data Source Mapping Matrix

| Game System | Parameter / Data | Source Asset | Runtime Accessor in `GameData` |
|:---|:---|:---|:---|
| **Terrain & Agriculture** | Movement costs, defense bonus, improvement cost, base yields (Farmer, Sugar, Tobacco, Cotton, Fur, Lumber, Ore, Silver, Fisherman) | `NAMES.TXT` (`@UNFORESTED`, `@FORESTED`, `@OTHER`) | `getUnforestedTerrain()`, `getForestedTerrain()`, `getOtherTerrain()`, `getTerrain(name)` |
| **Resources** | Special resource bonus values (Minerals, Silver, Game, etc.) | `NAMES.TXT` (`@RESOURCE`) | `getResources()` |
| **Buildings** | Hammer cost, tools required, size tier, minimum population, gold upkeep | `NAMES.TXT` (`@BUILDING`) | `getBuildings()`, `getBuilding(name)` |
| **Units** | Movement points, attack, defense, cargo hold capacity, hammer cost, tools/guns required, hull strength, AI role flags | `NAMES.TXT` (`@UNIT`) | `getUnits()`, `getUnit(name)`, `getUnitByIndex(idx)` |
| **Professions & Skills** | Profession name, expert title, education student level (1-3), Europe recruitment cost | `NAMES.TXT` (`@PROFESSION`) | `getProfessions()`, `getProfession(name)` |
| **Commodity Economics** | Starting price range, floor price, ceiling price, ask/bid burden, price rise/fall thresholds, turn attrition, volatility | `NAMES.TXT` (`@CARGO`) | `getCargos()`, `getCargo(name)`, `getCargoByIndex(idx)` |
| **Nations & Sovereignty** | Country name, nationality, home port, colony name, independent nation title, mission prefix, palette color index | `NAMES.TXT` (`@COUNTRY`, `@NATIONALITY`, `@HOMEPORT`, etc.) | `getCountries()`, `getCountryByIndex(idx)` |
| **Leader Personalities** | Aggressive, expansionist, and militaristic traits ($-1, 0, +1$) | `NAMES.TXT` (`@LEADERNAME`) | `getLeaders()` |
| **Indian Tribes** | Plural name, singular name, treasure type, tech level, color index, settlement civ level (Camp, Village, City) | `NAMES.TXT` (`@TRIBE`, `@CIVLEVEL`), `TRIBE.TXT` | `getTribes()`, `getCivLevels()` |
| **Founding Fathers** | Father names, categories, historical appearance weights | `NAMES.TXT` (`@FOUNDINGFATHERS`) | `getFoundingFathers()`, `getFoundingFatherCategories()` |
| **Difficulty Levels** | Difficulty tier names and settings | `NAMES.TXT` (`@DIFFICULTY`) | `getDifficultyLevels()`, `getDifficultyLevel(idx)` |
| **Dialogs & Events** | Game prompts, Chieftain speeches, King messages, famine warnings, event dialogs | `GAME.TXT` | `getGameEntry(name)`, `hasGameEntry(name)` |
| **UI Labels & Buttons** | Short status strings, button labels, UI text | `LABELS.TXT` | `getLabelEntry(name)`, `getLabelSectionLines(name)` |
| **Menu Structure** | Menu hierarchy, section titles, item names, hotkeys | `MENU.TXT` | `getMenu()` |
| **Encyclopedia** | Colonizopedia articles, biographies, concept explanations | `PEDIA.TXT` | `getPedia()` |
| **Colony Naming** | Default historical settlement names and founding dates | `COLONY.TXT` | Loaded via `TextParser` |
| **Woodcut Scenes** | Historical milestone headers, titles, and event texts | `WOODCUT.TXT` | Loaded via `TextParser` |

---

### 3.1 Combat Strengths Chart (Validation Baseline)

| Unit | Attack | Defense | Special Notes |
|:---|:---:|:---:|:---|
| **Treasure Train** | 0 | 0 | Cannot attack; requires 6 ship holds |
| **Wagon Train** | 1 | 1 | Cannot attack; carries cargo only |
| **Any Unarmed Colonist** | 1 | 1 | Free colonist, criminal, servant, specialist |
| **Seasoned Scout** | 1 | 1 | Mounted colonist; explores rumors and contacts chiefs |
| **Brave** (Native) | 1 | 1 | Native foot warrior |
| **Armed Brave** (Native) | 2 | 2 | Armed with European muskets |
| **Mounted Brave** (Native) | 2 | 2 | Mounted on European horses |
| **Mounted Warrior** (Native) | 3 | 3 | Armed with muskets and mounted on horses |
| **Soldier** | 2 | 2 | Colonist armed with 50 muskets |
| **Dragoon** | 3 | 3 | Colonist with 50 muskets + 50 horses |
| **Veteran Soldier** | 3 | 3 | Base strength $+50\%$ |
| **Veteran Dragoon** | 4.5 | 4.5 | Base strength $+50\%$ |
| **Continental Regular** | 4 | 4 | Upgraded colonial infantry during Revolution |
| **Continental Cavalry** | 5 | 5 | Upgraded colonial cavalry during Revolution |
| **Regular** (King's Army) | 5 | 5 | Royal Expeditionary Force infantry |
| **Cavalry** (King's Army) | 6 | 6 | Royal Expeditionary Force cavalry |
| **Artillery** | 7 | 5 | Severe penalty outside fortifications; $+75\%$ defense vs Indian raids in forts; damaged on defeat |
| **Damaged Artillery** | 5 | 3 | Reduced battery; destroyed/captured on next defeat |

### 3.2 Naval Units Chart (Validation Baseline)

| Ship | Movement | Armed | Combat Strength | Cargo Holds | Notes |
|:---|:---:|:---:|:---:|:---:|:---|
| **Caravel** | 4 MP | No | 2 | 2 | Standard starting exploration ship (English, French, Spanish) |
| **Merchantman** | 5 MP | No | 6 | 4 | Dutch starting ship; high merchant capacity |
| **Galleon** | 6 MP | No | 10 | 6 | High capacity; required for 6-hold Treasure Trains |
| **Privateer** | 8 MP | Yes | 8 | 2 | Flies pirate flag; raids without declaring war |
| **Frigate** | 6 MP | Yes | 16 | 4 | Heavy warship; granted free by John Paul Jones |
| **Man-O'-War** | 5 MP | Yes | 24 | 6 | Royal Navy capital ship & French Intervention fleet |

### 3.3 Fortification Chart (Validation Baseline)

| Fortification | Defense Bonus | Population Requirement | Cost | Special Features |
|:---|:---:|:---:|:---:|:---|
| **Fortified Unit** | $+50\%$ | N/A | 1 turn order | Dug-in field position (`F`) |
| **Stockade** | $+100\%$ | Pop 3 | 64H, 0T | **Population cannot drop below 3 once built** |
| **Fort** | $+150\%$ | Pop 3 | 120H, 100T | Controls adjacent sea squares; fires on passing ships |
| **Fortress** | $+200\%$ | Pop 8 | 320H, 200T | Stone embrasures; maximum coastal battery bombardment |

*Note: Artillery defending inside any fortified colony receives an additional $+75\%$ defense bonus against Indian raids.*

### 3.4 Building Construction Requirements (Validation Baseline)

| Building | Hammers | Tools | Pop Req | Prerequisite / Effect |
|:---|:---:|:---:|:---:|:---|
| **Town Hall** | 0 | 0 | 1 | Built automatically; produces Liberty Bells |
| **Carpenter's Shop** | 0 | 0 | 1 | Built automatically; converts lumber to hammers |
| **Lumber Mill** | 52 | 0 | 3 | Doubles hammer output |
| **Blacksmith's House** | 0 | 0 | 1 | Built automatically; converts ore to tools |
| **Blacksmith's Shop** | 64 | 20 | 1 | Increases tool production capacity |
| **Iron Works** | 240 | 100 | 8 | **Requires Adam Smith**; factory-level tool output |
| **Stockade** | 64 | 0 | 3 | $+100\%$ defense; locks minimum population to 3 |
| **Fort** | 120 | 100 | 3 | $+150\%$ defense; coastal zone of control |
| **Fortress** | 320 | 200 | 8 | $+200\%$ defense; maximum coastal artillery fire |
| **Tobacconist's House** | 0 | 0 | 1 | Built automatically; converts tobacco to cigars |
| **Tobacconist's Shop** | 64 | 20 | 1 | Increases cigar production |
| **Cigar Factory** | 160 | 100 | 8 | **Requires Adam Smith**; $+50\%$ factory multiplier |
| **Weaver's House** | 0 | 0 | 1 | Built automatically; converts cotton to cloth |
| **Weaver's Shop** | 64 | 20 | 1 | Increases cloth production |
| **Textile Mill** | 160 | 100 | 8 | **Requires Adam Smith**; $+50\%$ factory multiplier |
| **Rum Distiller's House** | 0 | 0 | 1 | Built automatically; converts sugar to rum |
| **Rum Distillery** | 64 | 20 | 1 | Increases rum production |
| **Rum Factory** | 160 | 100 | 8 | **Requires Adam Smith**; $+50\%$ factory multiplier |
| **Fur Trader's House** | 0 | 0 | 1 | Built automatically; converts furs to coats |
| **Fur Trading Post** | 56 | 20 | 1 | Increases coat production |
| **Fur Factory** | 160 | 100 | 6 | **Requires Adam Smith**; $+50\%$ factory multiplier |
| **Armory** | 52 | 0 | 1 | Forges muskets from tools; carpenters build artillery |
| **Magazine** | 120 | 50 | 8 | Doubles musket production |
| **Arsenal** | 240 | 100 | 8 | **Requires Adam Smith**; halves tool requirement for muskets |
| **Dock** | 52 | 0 | 1 | Enables ocean/lake fishing tiles in area view |
| **Drydock** | 80 | 50 | 4 | Enables local repair of damaged ships |
| **Shipyard** | 240 | 100 | 8 | Allows carpenters to construct ships |
| **Schoolhouse** | 64 | 0 | 4 | Teaches basic skills with faculty of 1 |
| **College** | 160 | 50 | 8 | Teaches intermediate skills with faculty of 2 |
| **University** | 200 | 100 | 10 | Teaches advanced skills with faculty of 3 |
| **Warehouse** | 80 | 0 | 1 | Increases storage capacity from 100 to 200 tons |
| **Warehouse Expansion** | 80 | 20 | 1 | Increases storage capacity from 200 to 300 tons |
| **Stables** | 64 | 0 | 1 | Increases horse breeding rate |
| **Church** | 64 | 0 | 3 | Increases cross output; ordains missionaries |
| **Cathedral** | 176 | 100 | 16 | Doubles church cross output |
| **Printing Press** | 52 | 20 | 1 | $+50\%$ Liberty Bell production |
| **Newspaper** | 120 | 50 | 4 | $+100\%$ Liberty Bell production |
| **Custom House** | 160 | 50 | 1 | **Requires Peter Stuyvesant**; auto-exports cargo to Europe |

### 3.5 Skills & Education Tiers (Validation Baseline)

| Specialist Profession | Yield / Conversion | Work Location | Min School | Learn from Indians |
|:---|:---|:---|:---:|:---:|
| **Expert Farmer** | Food | Plains, Savannah, Prairie, Grassland | Schoolhouse | Yes |
| **Expert Fisherman** | Food | Ocean / Lake (requires Dock) | Schoolhouse | Yes |
| **Expert Fur Trapper** | Furs | Forested terrain (except Swamp) | Schoolhouse | Yes |
| **Expert Silver Miner** | Silver | Mountains | Schoolhouse | Yes |
| **Expert Lumberjack** | Lumber | Forested terrain | Schoolhouse | No |
| **Expert Ore Miner** | Ore | Hills, Mountains, Swamp, Marsh | Schoolhouse | No |
| **Master Sugar Planter** | Sugar Cane | Savannah, Marsh, Swamp | College | Yes |
| **Master Cotton Planter** | Cotton | Plains, Grassland, Prairie, Desert | College | Yes |
| **Master Tobacco Planter**| Tobacco | Plains, Grassland, Prairie, Savannah | College | Yes |
| **Master Carpenter** | Lumber $\to$ Hammers | Carpenter's Shop / Lumber Mill | Schoolhouse | No |
| **Master Distiller** | Sugar $\to$ Rum | Distiller's House / Distillery / Factory| College | No |
| **Master Weaver** | Cotton $\to$ Cloth | Weaver's House / Shop / Textile Mill | College | No |
| **Master Tobacconist** | Tobacco $\to$ Cigars | Tobacconist's House / Shop / Factory | College | No |
| **Master Fur Trader** | Furs $\to$ Coats | Fur Trader's House / Post / Factory | College | No |
| **Master Blacksmith** | Ore $\to$ Tools | Blacksmith's House / Shop / Ironworks| College | No |
| **Master Gunsmith** | Tools $\to$ Muskets | Armory / Magazine / Arsenal | College | No |
| **Elder Statesman** | Liberty Bells | Town Hall | University | No |
| **Firebrand Preacher** | Crosses | Church / Cathedral | University | No |
| **Hardy Pioneer** | Roads, Plow, Clear | Map wilderness (double speed) | Schoolhouse | No |
| **Seasoned Scout** | Exploration, Vision | Mounted in wilderness | Schoolhouse | Yes |
| **Veteran Soldier** | $+50\%$ Combat Strength | Field militia / garrison | College | No |
| **Jesuit Missionary** | Missions, Denouncements| Indian villages | University | No |

---

## 4. Epics & User Stories Breakdown

---

### Epic 1: World Map Unit Movement, Exploration & Action System `[COMPLETED]`

**Objective:** Implement authentic turn-based unit navigation, movement point mechanics, fog-of-war exploration, unit command states, terrain improvements, and transport loading.

> [!NOTE]
> **Implementation Status: 100% COMPLETE & VERIFIED**
> - Core engine domain services implemented in [`MovementSystem`](../src/viceroy/include/game/MovementSystem.h), [`FogOfWarSystem`](../src/viceroy/include/game/FogOfWarSystem.h), [`UnitActionSystem`](../src/viceroy/include/game/UnitActionSystem.h), and [`ExplorationSystem`](../src/viceroy/include/game/ExplorationSystem.h).
> - Fully verified by automated unit test suite [`tests/test_movement_system.cpp`](../tests/test_movement_system.cpp) (100% pass rate).
> - Verified against authentic DOS Colonization ground truth via DOSBox-X MCP bridge.

#### Stories

##### Story 1.1: Unit Movement Points & Terrain Cost Engine `[COMPLETED]`
- **As a** Player,
- **I want** units to consume movement points (MP) based on terrain types, rivers, and roads according to classic Colonization rules,
- **So that** movement tactical decisions and pioneer road networks function accurately.
- **Acceptance Criteria:**
  - **Data-Driven Unit Attributes:** Base movement allowances, attack, and defense are queried dynamically from `NAMES.TXT @UNIT` via [`GameData::getUnits()`](../src/colonize/include/colonize/GameData.h#L352) rather than hardcoded.
  - **Data-Driven Terrain Costs:** Terrain movement costs and defensive modifiers are queried from `NAMES.TXT` (`@UNFORESTED`, `@FORESTED`, `@OTHER`) via [`GameData::getTerrain()`](../src/colonize/include/colonize/GameData.h#L320).
  - Roads reduce movement cost to $\frac{1}{3}$ MP per tile (3 road moves per 1 MP).
  - Rivers function like roads for units moving along the flow.
  - Units can always move at least one tile if they possess $> 0$ remaining MP at the start of the step.
  - Unit movement state reset at the beginning of each turn.

##### Story 1.2: Pathfinding & Multi-Turn Movement Orders `[COMPLETED]`
- **As a** Player,
- **I want** to issue drag move orders with automatic pathfinding for land and naval units,
- **So that** units can navigate complex coastlines and continents over single or multiple turns.
- **Acceptance Criteria:**
  - Grid-based A* algorithm supporting separate land and naval capability (`canTraverse`), forbidding land units on water (except boarding transports) and naval units on land (except friendly coastal colonies adjacent to water).
  - Drag-move interaction: holding down left click on the map viewport when a unit is active arms drag movement; after 150 ms hold or $\ge 4$ px movement, cursor changes to the second sprite of `CURSOR.SS` (`hot_x = 0, hot_y = 0`).
  - Releasing left click on a reachable destination emits a multi-turn GoTo order (`kOrderGoTo`, target stored in bytes 9 and 10 of `UnitData` via `getGotoX()`/`getGotoY()`).
  - Immediate execution: if reachable destination can be reached in the current turn and movement points remain, unit reaches target and remains active with remaining movement points (`order` cleared to `kOrderNone`).
  - Multi-turn execution: if destination cannot be reached within the turn, all remaining movement points for the turn are spent, and on each subsequent turn `GameScreen::processNextAutoMoveUnit` centers the camera on the unit and animates it tile-by-tile along its path (`UnitMoveAnimation`) until its MP are exhausted or it reaches its target (while headless `UnitActionSystem::advanceTurnUnits` retains synchronous execution by default).
  - If destination is unreachable (e.g. land unit targeting water/unconnected land, or naval unit targeting land/inland colony), order is not emitted.
  - Path cancels if obstructed by foreign units or unexpected obstacles, resetting order to `kOrderNone`.

##### Story 1.3: Fog of War, Sight Radius & Tile Exploration `[COMPLETED]`
- **As a** Player,
- **I want** moving units to reveal unexplored shroud and update tile visibility bits,
- **So that** exploring the New World progressively unveils geography, tribes, and resources.
- **Acceptance Criteria:**
  - Standard units reveal a 1-tile radius ($3\times3$ grid); Seasoned Scouts or units under Hernando de Soto reveal a 2-tile radius ($5\times5$ grid).
  - Explored status persisted into Layer 3 upper nibble bitmask (`0x10 << playerNation`).
  - Hidden terrain mask dynamically updated in `MapViewportWidget` and `MiniMapWidget`.
  - Shroud rendered via sprite 148 (1-indexed 149) of `PHYS0.SS` (`PhysMisc::FogOfWar`), with one-way biome edge blending using `PHYS0.SS` dither masks (`PhysSpecial::BlendNorth`..`BlendWest`) so adjacent visible biomes blend onto shroud edges while visible tiles remain un-obscured.
  - Sighting a coastal land tile for the first time triggers the "DISCOVERY OF THE NEW WORLD" milestone woodcut event (`WDCUT01.SS`, `WoodcutEvent::DiscoveryOfNewWorld`).
  - Dismissing the woodcut triggers the `@LANDHO` dialog with the exploration advisor (`MSS3.SS`) centered on top, pre-populating the name input field with `@default` (`"America"`). The confirmed name is saved into `PlayerData::country` (`_players[nation].country`) and `EventFlags::discoveryOfTheNewWorld` is set to 1.

##### Story 1.4: Unit Command States (Fortify, Sentry, Wait, Skip, Disband) `[COMPLETED]`
- **As a** Player,
- **I want** to issue stationary orders to active units (`F` Fortify, `S` Sentry, `W` Wait, `Space` Skip Movement / No Orders, `Shift-D` Disband),
- **So that** garrison units defend settlements, sleeping units wake on enemy approach, and unit turn cycling is smooth.
- **Acceptance Criteria:**
  - **Fortify (`F`):** Unit transitions to fortifying (1 turn preparation) then fortified ($+50\%$ defense bonus). Defense icon displayed on unit tile.
  - **Sentry (`S`):** Unit enters sentry mode, skipped in active unit cycling until an enemy unit moves within sight radius.
  - **Wait (`W`):** Temporarily skips unit to the back of the current turn's active unit queue without consuming movement points (`UnitActionSystem::waitActiveUnit`, `ActionId::WaitForNextUnit`), returning focus to it after other movable units act.
  - **Skip Movement / No Orders (`Space`):** Keeps order at `kOrderNone`, exhausts remaining movement sub-points for the current turn (`UnitActionSystem::skipUnit` / `skipActiveUnit`, `ActionId::NoOrders`), and cycles focus to the next movable unit without returning to the skipped unit until next turn.
  - **Disband (`Shift-D`):** Prompts confirmation dialog `SUREDISBAND` and removes unit cleanly from `GameState` while preserving transport chain integrity.
  - **Automatic Next-Unit Focus:** Once an order (Fortify, Sentry, Skip, Disband) is assigned, the game immediately cycles focus to the next movable unit in the nation's unit list and centers the map viewport camera on it.

##### Story 1.5: Pioneer Terrain Improvements (Road, Clear Forest, Plow) `[COMPLETED]`
- **As a** Player,
- **I want** Pioneers to expend tools to build roads, clear forests, and plow fields,
- **So that** I can optimize colony tile resource yields and overland transit speeds.
- **Acceptance Criteria:**
  - Pioneer orders: Build Road (`R`), Plow Field (`P`), Clear Forest (`P`).
  - **Terrain Restrictions:**
    - **Clear Forest (`P`):** Can **only** be performed on forested land tiles (`(layer 0 & 0x08) != 0` and not water/arctic). Attempting to clear non-forested, ocean, or arctic tiles is rejected.
    - **Plow Field (`P`):** Can **only** be performed on non-forested, unplowed arable land tiles. Plowing is strictly prohibited on Arctic tiles (rows 0 and 71) and Mountain tiles (`0xA0` / `0x80`). Cannot plow water or forested tiles directly (forest must be cleared first).
  - **Automatic Next-Unit Focus:** Once a pioneer improvement order (Road, Plow, Clear Forest) is assigned, active unit focus automatically transitions to the next movable unit in the list and centers the viewport camera on it.
  - Work turn requirements enforced: Road = 3 turns; Plowing = 5 turns; Clearing forest = 8 turns (Hardy Pioneer performs work at double speed).
  - Clearing forest converts forest tile to plains/prairie/grassland base and yields 20 lumber delivered to the nearest friendly colony. **Cleared land may never be re-forested**.
  - 20 tools deducted from pioneer unit upon completing work; pioneer reverts to free colonist when tool pool reaches 0.

##### Story 1.6: Transport Chains & Field Loading/Unloading `[COMPLETED]`
- **As a** Player,
- **I want** land units and wagons to board and disembark from ships on coastal tiles or ocean lanes,
- **So that** expeditionary parties can land on beaches and transfer cargo in the field.
- **Acceptance Criteria:**
  - Moving a land unit onto an ocean tile occupied by a friendly transport loads the unit into the ship's passenger hold (1 hold for colonist or artillery; 6 holds for Treasure Train).
  - **Passenger Transit with Ship:** When a ship moves across tiles, all units contained within it move with the ship to the new destination coordinates. Their accumulated movement points (`unit->moves`) are **not reduced**, allowing them to retain their turn action potential when reaching coastlines.
  - **Disembarking:** Disembarking onto an adjacent land tile consumes all remaining movement points for that turn.
  - **Transport Chain Integrity:** Doubly-linked chain maintained (`nextUnitIdx`, `prevUnitIdx` in `UnitData`), supporting insertion, multi-passenger transit, and clean unlinking on disembark; `holdsOccupied` tracks active compacted commodity bays (`0..holdsOccupied-1`) while total holds combine commodities plus passenger capacities (`MovementSystem::getTotalUsedHolds`).
  - Carried units inside transports are rendered inside cargo and not as standalone map stack pieces, unless the carried unit is active. When any unit is active (including a passenger aboard a boat), no other units are drawn on the tile; only the active unit flashes on and off against the terrain.
  - **Tile Multi-Unit Selection Dialog:** Clicking on a map cell with multiple player units (including carrier transports and sentry units aboard) pops up a unit selection dialog with 16x16 tile-sized icons, order badges, dynamic name format `{Country} {Unit type} ({Colonist profession})`, and a 1-pixel white border around the active unit icon. Clicking on a unit that has an active order (e.g. Sentry, Fortify, Plow, Road, GoTo) clears the order to none ('-'), refreshes its movement points, and keeps the message box open. Clicking on a unit without an active order activates it and closes the message box. Single-unit tiles activate directly without showing a dialog.
  - **Passenger Turn Cycling & Auto-Sentry:** Units aboard a boat whose orders are cleared participate in turn cycling (`focusNextMovableUnit`). At the end of the turn, any passenger aboard a boat without orders is automatically put into sentry.
  - **Colony Entry Awakening:** When a boat enters a colony tile, all sentry units aboard automatically lose their orders and are refreshed with full moves to be played in the turn.
  - **Orders Restrictions at Sea:** The only order permitted for a unit on a boat at sea is Sentry.
  - **Boat-to-Boat Transfer:** A unit can move directly from one boat to another adjacent friendly boat with available cargo capacity.
  - **Coastal Landfall Prompt & Passenger Activation:** Moving a ship carrying units towards a coastal land tile (via directional input or GoTo order) navigates the vessel to the adjacent water tile and triggers the landfall prompt featuring the Exploration Advisor portrait (`MSS3.SS`):
    - **Landfall Eligibility & Exceptions:** Landfalls can only be made on coastal land tiles (`hasShore`). Landfalls **cannot** be made onto foreign colonies or Indian settlements.
    - `@LANDFALL` ("Shall we make landfall, Your Excellency, and leave the ships behind?"): Displayed when target tile has no river, or river navigation is enabled.
    - `@LANDFALL2` ("Our ships cannot navigate up this river, Excellency.  Shall we make landfall and leave the ships behind?"): Displayed when target tile contains a river and river navigation is disabled.
    - Option 0 ("Stay With Ships"): Cancels landfall; the transport remains on the adjacent water tile.
    - Option 1 ("Make Landfall"): Clears sentry order (`order = kOrderNone`) for all passenger units aboard, activates the first passenger unit, and immediately moves it ashore onto the target land tile. When the active passenger finishes its turn (disembarking ashore) or waits/skips, subsequent passengers are sequentially activated via `focusNextMovableUnit`.
  - **River Navigation Flag:** Configurable flag (`GameState::isRiverNavigationAllowed()`, default `false`) controlling naval river transit (TODO: future gameplay options).
  - Wagon trains and ships cannot board other carriers.

##### Story 1.7: Lost City Rumors, Burial Grounds & Fountain of Youth `[COMPLETED]`
- **As a** Player,
- **I want** units exploring special ruin tiles (`PHYS0.SS` Lost City sprites) to encounter randomized historical discoveries presented by the Exploration Advisor,
- **So that** exploration offers authentic risk/reward opportunities with faithful dialogue, portrait presentation, and audio cues.
- **Acceptance Criteria:**
  - Moving onto a Lost City Rumor tile resolves one outcome with full `GAME.TXT` dialogue specifications:
    1. `@LOSTCITY1` (**Fountain of Youth**): Triggers `WoodcutScreen(WoodcutEvent::FountainOfYouth)` (first time) and fanfare track 55 / `0x37`. European docks swell with immigrants, triggering an interactive recruitment wave of **8 free colonists** via `@LOSTCITY0` ("Which of the following individuals shall we recruit?"). The player selects from the 3 active recruit pool slots (`recruit[0..2]`); the chosen colonist is placed on European docks (`EuropeTransitState::Docks`) with the Sentry order (`order = 1`) for 0 gold (without incrementing the `recruitCount` price escalation penalty), the chosen slot is refilled with a freshly rolled colonist, and the other two slots remain in place. Refills roll authentic probabilities (20% Petty Criminal, 25% Indentured Servant, 30% Free Colonist, 25% Specialists; with William Brewster, Criminals and Servants are excluded and roll 55% Free Colonist, 45% Specialists).
    2. `@LOSTCITY2` (**Seven Cities of Cibola**): Massive treasure cache ($1,000$–$5,000$ gold) formatted into `%NUMBER1$`; creates a loaded Treasure Train unit on the tile (sound track 60 / `0x3c`).
    3. `@LOSTCITY3` (**Ruins of Lost Civilization**): Modest ancient treasure ($100$–$500$ gold) formatted into `%NUMBER0$`; deposited directly into national treasury.
    4. `@LOSTCITY4` (**Indian Burial Mounds**): Prompts two choices: Option 0 "Let us search for treasure!" (massively escalates Indian alarm, then chains to burial resolution) vs. Option 1 "Stay clear of those!" (nothing happens; sound track 51 / `0x33`).
    5. `@LOSTCITY5` (**Unit Vanished**): Exploring unit disappears without a trace; unit is permanently removed from the game state.
    6. `@LOSTCITY6` (**Nothing But Rumors**): False lead; unit survives unharmed with zero treasure found.
    7. `@LOSTCITY7` (**Friendly Chief Gift**): Friendly native chief gifts trinkets and beads ($50$–$200$ gold formatted into `%NUMBER0$`).
    8. `@LOSTCITY8` (**Holy Shrines Trespass**): Unit loots sacred shrines ($100$–$300$ gold into treasury), slightly increasing local tribal alarm.
    9. `@LOSTCITY9` (**Colony Survivors**): Discovers desperate survivors from a failed former colony; spawns a new free Colonist unit.
    10. `@SCREWED` (**Sacred Burial Ambush**): Unit trespasses on sacred tribal burial grounds (`%STRING0` = nearest tribe name) without a choice; immediately escalates Indian alarm and destroys the exploring unit without any `@BURIAL1..3` follow-up (sound track 51 / `0x33`).
  - **Burial Ground Follow-Up Dialogs:**
    - `@BURIAL1`: The mounds are cold and empty; no treasure found.
    - `@BURIAL2`: Funerary trinkets found ($100$–$500$ gold into treasury) formatted into `%NUMBER0$`.
    - `@BURIAL3`: Incredible treasure found ($1,000$–$3,000$ gold) formatted into `%NUMBER1$`; spawns a Treasure Train unit on the tile.
  - **Advisor Presentation & DOS Positioning Math:**
    - Exploration advisor portrait ($149\times95$) loaded dynamically from `MSS3.SS` (the authentic fur trapper figure in buckskins holding a musket horizontally across his body and shielding his eyes, embedded with its own dedicated color palette).
    - Positioned and layered according to authentic DOS Colonization layout math (`VICEROY.EXE` `0x6D1AE`–`0x6D320`): dialog frame is rendered first, and the portrait sprite is rendered on top overlapping the dialog frame.
    - Layout metadata is read dynamically from asset headers (MadsPack Item 0 / `animHeader` words 7–9: `overlapY`, `alignment`, `overlapX`):
      - **Naval Advisor (`MSS0.SS`, $75\times91$):** Left-aligned (`alignment = 0`), horizontal overlap $71\text{px}$, vertical overlap $20\text{px}$ on top of dialog box.
      - **Military Advisor (`MSS1.SS`, $72\times139$):** Right-aligned (`alignment = 2`), horizontal overlap $55\text{px}$, vertical overlap $62\text{px}$ on top of dialog box.
      - **Foreign Advisor (`MSS2.SS`, $122\times84$):** Centered (`alignment = 1`), horizontal overlap $0\text{px}$, vertical overlap $6\text{px}$ on top of dialog box.
      - **Exploration Advisor (`MSS3.SS`, $149\times95$):** Centered (`alignment = 1`), horizontal overlap $0\text{px}$, vertical overlap $8\text{px}$ on top of dialog box.
      - **Religious Advisor (`MSS4.SS`, $93\times59$):** Centered (`alignment = 1`), horizontal overlap $0\text{px}$, vertical overlap $7\text{px}$ on top of dialog box.
      - **Colony Advisor (`MSS5.SS`, $60\times68$):** Centered (`alignment = 1`), horizontal overlap $0\text{px}$, vertical overlap $6\text{px}$ on top of dialog box.
      - **Mayors (`MYR0.SS`..`MYR3.SS`):** English Mayor (`MYR0.SS`, $96\times93$) is right-aligned (`alignment = 2`, `overlapX = 87`, `overlapY = 36`); French, Spanish, and Dutch Mayors are centered (`alignment = 1`, vertical overlaps $7\text{px}$, $13\text{px}$, and $12\text{px}$).
  - **Hernando de Soto Protection:**
    - With *Hernando de Soto* in Continental Congress, negative outcomes (`@LOSTCITY4`, `@LOSTCITY5`, `@LOSTCITY8`, `@SCREWED`) are strictly eliminated, ensuring exploration always yields positive rewards.
  - **Rumor Clearing:**
    - Upon exploration, Layer 2 nibble is updated with the explorer's nation index, permanently removing the rumor sprite from the map viewport and mini-map.

##### Story 1.8: Smooth Unit Movement & Animation Pacing `[COMPLETED]`
- **As a** Player,
- **I want** units to translate smoothly from tile to tile with authentic pacing pauses,
- **So that** map movement feels fluid, visually clear, and matches original DOS Colonization timing.
- **Acceptance Criteria:**
  - **Standard Translation Duration:** Active unit translates smoothly from current tile to adjacent destination tile over half a second ($0.500\text{s} = 500\text{ms}$, derived from 16 pixel strides at 32.85ms per step across 608.77 Hz PIT timer).
  - **Fast Piece Slide Option:** When the game option "Fast piece slide" is enabled in `GameState` (derived from `@GAMEOPTIONS` in `GAME.TXT`), translation duration accelerates to a quarter of a second ($0.250\text{s} = 250\text{ms}$).
  - **Inter-Step Pause Duration:** Upon completing translation into a tile, the unit pauses for $200\text{ms}$ ($0.200\text{s}$, derived from 120 PIT ticks = $197.12\text{ms}$) before continuing multi-tile moves or concluding movement.
  - **Centralized Constants:** All animation pacing constants are defined in [`MovementAnimationConstants.h`](../src/viceroy/include/game/MovementAnimationConstants.h) (`kUnitMoveTranslationDurationSec`, `kUnitMoveFastTranslationDurationSec`, `kUnitMoveStepPauseDurationSec`, and millisecond counterparts) for straightforward tuning.
  - **Subpixel Viewport Rendering:** Unit position during translation is rendered at interpolated subpixel floating-point coordinates via `MapViewportWidget::setAnimatingUnit(unitIdx, tileX, tileY)` without flickering, blinking, or ghost duplicates on departure/arrival tiles.
  - **Execution Timing:** Fog of war reveals, movement point deductions, and rumor interactions occur synchronously upon reaching the destination tile before entering the inter-step pause.

---

### Epic 2: Colony Management & Economic Simulation `[COMPLETED]`

**Objective:** Implement colony founding, interactive citizen drag-and-drop job assignment, resource harvesting, building manufacturing pipelines, construction queues, education, population growth, and warehouse logistics.

> [!NOTE]
> **Implementation Status: 100% COMPLETE & VERIFIED**
> - Core engine domain services and models implemented in [`Colony`](../src/viceroy/include/models/Colony.h), [`TurnSystem`](../src/viceroy/include/game/TurnSystem.h), [`ColonyScreen`](../src/viceroy/include/screens/ColonyScreen.h), and [`ColonySurroundingsWidget`](../src/viceroy/src/widgets/colony/ColonySurroundingsWidget.cpp).
> - Fully verified by automated unit test suites [`tests/test_colony_founding.cpp`](../tests/test_colony_founding.cpp) and [`tests/test_turn_system.cpp`](../tests/test_turn_system.cpp) (100% pass rate).

#### Stories

##### Story 2.1: Colony Founding Flow `[COMPLETED]`
- **As a** Player,
- **I want** a Pioneer or Colonist on an eligible land tile to found a colony (`B`),
- **So that** I can establish new settlements.
- **Acceptance Criteria:**
  - Tile eligibility validated: Must be land, not ocean, and not mountains. Must be $\ge 2$ tiles from existing colonies.
  - Inland tiles without ocean access display `@NOPORT` confirmation prompt before founding.
  - If tile is owned by Native American tribe, display native land negotiation dialog (`@INDIANLAND`): pay gold compensation or seize land (increasing tribal tension). If *Peter Minuit* is in Congress, land is always free.
  - Prompt colony name dialog (`@COLONY`) with input field pre-filled with the next available name from `COLONY.TXT` in sequential file order for the player's nation, skipping any name already in active use.
  - Founding colonist consumed; any equipped gear (tools, muskets, horses) deposited into the newly created colony warehouse; new `ColonyData` record generated; default starting buildings initialized (Town Hall, Carpenter's Shop, Blacksmith's House); colony icon placed on map; and first colony milestone triggers `WoodcutEvent::BuildingAColony`.
  - **Founding Citizen Auto-Assignment**: The colonist consumed to found the colony is automatically assigned to a productive role in the colony:
    - Specialist indoor professions (e.g. Elder Statesman, Master Carpenter, Master Blacksmith, Master Weaver, Master Tobacconist, Master Distiller, Master Fur Trader, Master Gunsmith, Firebrand Preacher) are automatically stationed in their matching workshop or Town Hall.
    - Outdoor specialists or general colonists evaluate all 8 surrounding outdoor tiles via data-driven yield formulas, scoring specialist resource yields first and food second, and auto-assigning worker 0 to the optimal outdoor tile (falling back to Town Hall/Carpentry/Grass if tiles are unavailable).
  - Configurable engine limits: Colony limit defaults to the authentic 100-colony ceiling (`_maxColonies = 100`) with `@TOOMANYCOLONIES` warning dialog, managed via a runtime configurable variable flag to support extended limit customization (per Story 12.2).

##### Story 2.2: Interactive Citizen Allocation & Drag-and-Drop Job Assignment `[COMPLETED]`
- **As a** Player,
- **I want** to click or drag colonists between outdoor tiles, indoor buildings, harbor docks, the fortification barrier, and military sentry posts in `ColonyScreen`,
- **So that** I can dynamically reassign colony labor or remove colonists back to the map.
- **Acceptance Criteria:**
  - Colonists selectable from middle section grass roster, surrounding lands 3×3 mini-map (8 outdoor tiles), settlement lot buildings (16 indoor workshops), and gate opening sentry post.
  - Clicking on a colonist selects them. Clicking on an indoor worker in front of a building or at the gate opening selects that worker without triggering movement.
  - Reassigning a colonist to an indoor building is performed strictly via dragging and dropping them onto the building, preventing accidental assignment on click. Up to 3 colonists can work in a building simultaneously.
  - **Removing Colonists to Barrier & Colony Abandonment**:
    - Dragging and dropping a colonist to the fortification barrier/fence removes them from the colony, converting them into an active map unit on the colony tile outside. Clicking on or near the fence while a colonist is selected never triggers removal.
    - **Stockade Restriction**: If the colony has a stockade, fort, or fortress built, population cannot voluntarily be reduced below 3. Moving a colonist to the barrier when population $\le 3$ is blocked, prompting `@KEEPSTOCKADE` warning dialog ("We cannot voluntarily reduce below {three} the population of a colony that has a stockade, fort, or fortress.").
    - **Colony Abandonment Prompt (`@ABANDON`)**: If the colonist count would reach 0 (population is 1) and there is no stockade, fort, or fortress, a message box with the Puritan Colony Advisor portrait (`MSS5.SS`) is prompted: *"Shall we indeed {abandon} our %STRING0 colony, Your Excellency, forfeiting all of our hard work here?"*
      - Selecting *"Yes, it is God's will."* dismantles the colony, spawns the last colonist on the map tile outside, clears tile layer 2 colony ownership claim, and exits `ColonyScreen` back to the main map.
      - Selecting *"Never! That would be folly."* cancels the operation, returning the colonist to their previous assignment.
  - **Stationed Units at the Fence & Colony Workforce Integration**:
    - Units stationed at the fence gate opening and listed in Tab 1 ("Units Present") represent map units (`GameState::getUnits()`) located on that colony tile outside the colony workforce (and not aboard docked transports). In authentic DOS Colonization, there cannot be any citizens inside `colony.population` with an unassigned/idle task; every internal citizen must be working an outdoor tile or an indoor workshop. Stationed gate units include armed military units (Soldier, Dragoon, Cavalry, Artillery) as well as regular or specialist colonists (Free Colonist, Indentured Servant, Indian Convert, Petty Criminal, Scout, Pioneer, Missionary, Expert Miner, etc.). Up to 4 humanoid units appear side-by-side at the gate with authentic 11-pixel spacing across all fortification tiers (wooden fence, stockade, fort, fortress).
    - Clicking on any unit stationed at the fence gate or in the middle section selects that unit without triggering movement or dialogue. If multiple units are stationed at the gate, clicking directly on a specific sentry selects and drags that unit.
    - Dragging a stationed unit from the fence gate or Tab 1 onto an indoor building or outdoor mini-map tile integrates that unit into the colony's workforce (`Colony::addUnitToColony`):
      - Equipment is dismounted/disarmed into the colony warehouse stock (Soldiers return 50 muskets, Dragoons return 50 muskets and 50 horses, Scouts return 50 horses, Pioneers return 100 tools).
      - The colonist retains their profession specialization and is assigned directly to the target building or tile, consuming the world map unit. Stationed outside units dropped onto the middle section or gate remain stationed outside without joining the colony workforce without a job.
    - **Freeing Colonists to Map Orders**: Dragging and dropping an internal citizen to the fence barrier or middle section frees them from the colony:
      - `colony.population` is decremented and internal citizen slots (`tiles`, `occupation`, `profession`, `schoolSlots`) are updated.
      - The citizen becomes an active free map unit (`UnitType::Colonist` with `moves = 1`, `order = 0`, and their profession specialization preserved) on the colony tile outside.
      - The game state's active unit index is updated to this newly freed unit.
      - Upon exiting `ColonyScreen`, the freed unit is immediately selected on the main world map and can be given movement, fortify, sentry, or road/plow orders.
      - If the colony has a stockade, fort, or fortress and population $\le 3$, removing a citizen is blocked by `@KEEPSTOCKADE`, leaving the colonist at their current job.
    - **Disarming Outside Units**: Disarming an outside military unit (via Tab 1 Disarm or dragging equipment to warehouse) refunds equipment to warehouse stock and converts the unit in place to an unarmed `UnitType::Colonist` on the world map (`moves = 1`, `order = 0`) at the gate sentry post, without altering `colony.population`.
  - **Indian Land Tile Assignment & Negotiation Flow (`@INDIANLAND`)**:
    - When moving or dragging a colonist or stationed outside unit onto an outdoor tile claimed by a Native American tribe (nearest same-continent met village within octagonal claim radius `1/2/3`, with `Layer 1 & 0x10 == 0`):
      - **Founding Father Exemption**: If *Peter Minuit* (Father 2) or *Paul Revere* (Father 12) has joined the Continental Congress, Indian tribes demand no payment; no dialog is triggered, and the colonist is moved directly without cost or tension.
      - **`@INDIANLAND` Message Box**: Displayed before the colonist moves. Uses the specific tribe chieftain portrait asset (`IND{tribeNation}A{alarmLevel}.SS`, where $\text{alarmLevel} = \text{clamp}(\text{aggr} / 25, 0, 3)$) and dynamic placeholders (`%STRING0` = tribe singular name, `%NUMBER1` = compensation gold).
      - **Option 0 ("Very well, we shall respect your wishes.")**: Drag-and-drop is canceled. The colonist remains at their original location/job and is not moved.
      - **Option 1 ("We offer you {%NUMBER1$} for this land.")**:
        - If player treasury gold $\ge \text{compensation}$: Gold is deducted, layer 2 Indian claim is cleared to the colony nation, the colonist is assigned to the tile, and the dialog is replaced by the follow-up `@INDIANBRIBE` Indian message box ("Very well, we withdraw our objection.").
        - If player treasury gold $< \text{compensation}$: The move is canceled (colonist remains at origin), and the treasury advisor message box `@NOTENOUGH` is displayed with Economic/Treasury Advisor portrait `MSS2.SS` and current treasury gold in `%NUMBER0`.
      - **Option 2 ("You are mistaken; this is OUR land now!")**: Layer 2 claim is cleared to the colony nation, the colonist is moved to the tile, and the tribe's aggression toward the colony's nation is increased (+20, capped at 100).
  - Jobs menu shows two values: current location output / maximum possible output in any colony tile!
  - "Clear Specialty" option converts specialist into free colonist for re-education.

##### Story 2.3: Outdoor Resource Gathering & Tile Yield Calculation `[COMPLETED]`
- **As a** Player,
- **I want** outdoor tile workers to harvest Food, Sugar, Tobacco, Cotton, Furs, Lumber, Ore, and Silver according to exact data loaded from game assets,
- **So that** colony resource production is mathematically faithful to the original game with zero hardcoding.
- **Acceptance Criteria:**
  - **Data-Driven Tile Production:** Base tile yields for each profession and terrain type (Farmer, Sugar Planter, Tobacco Planter, Cotton Planter, Fur Trapper, Lumberjack, Ore Miner, Silver Miner, Fisherman) are queried dynamically from `NAMES.TXT` (`@UNFORESTED`, `@FORESTED`, `@OTHER`) via [`GameData::getTerrain()`](../src/colonize/include/colonize/GameData.h#L320) and [`GameData::getUnforestedTerrain()`](../src/colonize/include/colonize/GameData.h#L316).
  - **Data-Driven Professional Bonuses:** Specialist multipliers ($2.0\times$), student education tiers, and servant/criminal penalties are driven by [`GameData::getProfessions()`](../src/colonize/include/colonize/GameData.h#L342) (`NAMES.TXT @PROFESSION`) and `PEDIA.TXT`.
  - **Data-Driven Resource Bonuses:** Prime resource bonus values (Minerals, Silver, Game, etc.) are loaded from `NAMES.TXT @RESOURCE` via [`GameData::getResources()`](../src/colonize/include/colonize/GameData.h#L326).
  - River and plowing improvement bonuses applied per rules in `GAME.TXT` and `PEDIA.TXT`.
  - Center colony tile (Town Commons) auto-harvests food and primary secondary crop from terrain base data without requiring an assigned citizen.
  - Water tiles only workable if colony possesses a Dock (or expert fisherman).

##### Story 2.4: Indoor Manufacturing Pipelines & Building Productions `[COMPLETED]`
- **As a** Player,
- **I want** raw materials to be converted into finished manufactured goods inside colony workshops each turn using building parameters and rules from game assets,
- **So that** my colony can produce Rum, Cigars, Cloth, Coats, Hammers, Tools, and Muskets without hardcoded logic.
- **Acceptance Criteria:**
  - **Data-Driven Building Productions:** Workshop capacities, upgrade tiers, hammer costs, and tool requirements are queried directly from `NAMES.TXT @BUILDING` via [`GameData::getBuildings()`](../src/colonize/include/colonize/GameData.h#L338).
  - **Data-Driven Commodity Definitions:** Conversion commodities (Sugar $\to$ Rum, Tobacco $\to$ Cigars, Cotton $\to$ Cloth, Furs $\to$ Coats, Lumber $\to$ Hammers, Ore $\to$ Tools, Tools $\to$ Muskets) and tradeability flags are queried from `NAMES.TXT @CARGO` via [`GameData::getCargos()`](../src/colonize/include/colonize/GameData.h#L347).
  - Conversion ratios: 1 unit of raw material yields 1 unit of finished good up to warehouse raw availability.
  - Building production tiers: Tier 1 (Shop/House: base capacity 3); Tier 2 (Storehouse/Business: base capacity 6); Tier 3 (Factory: $+50\%$ multiplier, **Requires Adam Smith**).
  - Master craftsmen double base worker output ($2.0\times$ from profession data).
  - Sons of Liberty production bonuses ($+1$ majority, $+2$ unanimous) and Tory inefficiency penalties applied using exact message templates and thresholds from `GAME.TXT` (`@REBELMAJORITY`, `@REBELUNANIMOUS`, `@INEFFICIENT`, `@EFFICIENT`).
  - Finished goods added to warehouse bins; raw materials deducted.

##### Story 2.5: Building Construction Projects & Rush Buying `[COMPLETED]`
- **As a** Player,
- **I want** to select the current construction project in a colony and accumulate hammers and tools until completion,
- **So that** I can upgrade buildings and construct ships, wagons, and artillery.
- **Acceptance Criteria:**
  - **Build Queue Selection Dialog Menu Style:**
    - Title: `Select An Item To Build` (from `LABELS.TXT @CTITLE` index 4).
    - Rendered using small font (`FONTTINY.FF` / `FONTSMAL.FF`, 6px height) matching classic DOS layout with dialog width 194.
    - Option 0 is `(No Production)` (`@CTITLE` index 5), project index 255.
    - Project names rendered in UPPERCASE (`ARMORY`, `DOCKS`, `WAREHOUSE`, `PRINTING PRESS`, `WAGON TRAIN`, etc.).
    - Right-aligned cost text: `(<cost> Hammers)` or `(<cost> Hammers) (<tools> Tools)`.
    - **Pagination & Footer:**
      - If total projects $\le 16$, all items appear on a single page with gold `(F1 for Help)` on right in footer.
      - If total projects $> 16$, paginates across pages with `(More)` on left on page 0 and `(Previous)` on page 1, replacing dialog content on click.
    - The item corresponding to current `buildingInProduction` is highlighted by default (or option 0 if no production).
  - **Lower-Right Panel & Tab Ordering (`x: 206..320, y: 128..178`):**
    - **Tab Buttons on Far Right (`x: 304..319`):**
      - **Button 1 (Top, `y = 132`, View Mode 0):** Resource Output Tab (`LABELS.TXT @CMISC` index 0: `Harvest / Resources`). Shows net surplus production commodity icons with no `BUY` or `CHANGE` buttons. Default mode upon opening Colony screen.
      - **Button 2 (Middle, `y = 149`, View Mode 1):** Military Units Present Tab (`LABELS.TXT @CMISC` index 1: `Units Present`). Shows garrisoned military units with orders and nation color badges.
      - **Button 3 (Bottom, `y = 166`, View Mode 2):** Building Construction Tab (`LABELS.TXT @CMISC` index 2: `Make`).
    - **Construction Panel Presentation (View Mode 2):**
      - Displayed in the bottom-right section (`x: 206..303, y: 128..178`) with two inset 3D buttons: `BUY` on left (`x: 216..232, y: 138..146`, width 17, height 9) and `CHANGE` on right (`x: 270..298, y: 138..146`, width 29, height 9) with `LightBlue` top/left shadow borders and `White` bottom/right highlight borders.
      - Project name displayed centered horizontally at `x = 256, y = 132` in `PaletteIndex::LightBlue` with tiny font (`FontType::Tiny`) directly on the sky panel background (without any inverted/dark background rectangle), showing `(No Production)` if `buildingInProduction == 255`.
      - Clicking `CHANGE` (or the project name) displays the DOS build queue selection dialog.
      - Clicking `BUY` checks player treasury gold against total rush buy cost:
      - If insufficient gold: displays dialog `@BUYME0` informing player of completion cost and current treasury.
      - If sufficient gold: displays selection dialog `@BUYME1` with options `Never mind.` (0) and `Complete it.` (1, default).
      - Placeholders: `%STRING0` (building name), `%$NUMBER0` / `%NUMBER0$` (completion cost in gold), `%$NUMBER1` / `%NUMBER1$` (current treasury).
    - **Rush Completion Mechanics:**
      - Rush cost: $(2 \times \text{missing hammers}) + (\text{European Tool Price} \times \text{missing tools})$.
      - If "Complete it." is selected: treasury is debited, colony hammers are filled up to the project's requirement, and any missing tools are purchased at the nation's European trading price and added to the colony's warehouse tool stock.
      - The project is **not completed immediately**; it finishes naturally on the **next turn** through standard `TurnSystem::advanceTurn` processing, just as if finished by the lumberyard process, triggering the `@BUILT` alert.
    - **Hammer Accumulation & Progress Display (View Mode 2):**
      - Each turn, hammers produced by Carpenter's Shop / Lumber Mill accumulate into `colony.hammers`.
      - Hammers are rendered using sprite 54 in `ICONS.SS` (0-indexed).
      - Displayed across up to 3 horizontal rows ($y = 149, 155, 161$, starting at $x = 212$, available width 88px).
      - Spacing between hammers is calculated dynamically based on total hammers required: $\text{spacing} = \operatorname{clamp}((88.0 - \text{spriteW}) / (N - 1), 1.0, \text{spriteW})$, stacking from left to right down to 1 pixel visible per hammer.
    - **Tool Requirements Indicator:**
      - If the selected project requires tools, displays `(Requires <count> Tools)` centered horizontally at $x = 256, y = 170$ in `FontType::Tiny`.
      - "Requires" is retrieved dynamically from `LABELS.TXT @MISC` index 43; cargo name "Tools" from `GameData`.
      - Color: light gray (`PaletteIndex::LightGray`, index 7) if colony tool stock $\ge$ required, white (`PaletteIndex::White`) if insufficient.
    - **Turn-Start Construction Alerts & Navigation:**
      - **Missing Tools Alert:** When a building is ready (hammers $\ge$ cost) but missing tools, displays `@NEEDTOOLS0` (if 0 tools available) or `@NEEDTOOLS` (if some tools available). Placeholders: `%STRING1` (building name), `%STRING0` (colony name), `%NUMBER0` (missing tools needed), `%NUMBER1` (current tools available).
      - **Duplicate Building Alert:** If at the beginning of a turn a building is completed but the colony has already built one, displays `@ALREADYHAVE` (placeholders: `%STRING0` colony name, `%STRING1` building name).
      - **Colony Construction Tab Deep-Link:** Dismissing or clicking on any of `@NEEDTOOLS0`, `@NEEDTOOLS`, or `@ALREADYHAVE` immediately opens `ColonyScreen` focused on that colony with the construction tab open (`_activeViewMode == 2`).
    - **Indoor Colonist Workplace Representation:**
      - Colonists assigned to indoor buildings (Town Hall, Carpenter's Shop, Blacksmith, Armory, Weaver, Tobacconist, Distiller, Fur Trader, Church, Schoolhouse, Docks) appear standing directly in front of that building with authentic sprite drop-shadows.
      - In layout 0, a colonist assigned to Carpenter's Shop stands at $x = 59, y = 109$.
      - Indoor workers can be clicked directly to select them (green stroked bounding box) and dragged to other workplaces.
  - Buildings requiring tools deduct tools from warehouse upon reaching hammer requirement.
  - Completed building updates `ColonyData::buildings` bitmask and unlocks next tier.

##### Story 2.6: Population Growth, Warehouse Capacity & Starvation `[COMPLETED]`
- **As a** Player,
- **I want** colony food consumption, growth, and starvation to be calculated each turn,
- **So that** colony demographics evolve authentically.
- **Acceptance Criteria:**
  - Food consumption: $2 \times \text{Colony Population}$ per turn.
  - Surplus food accumulates in warehouse up to 199. When food reaches 200, 200 food is consumed, a new Free Colonist unit is spawned at the colony coordinate (stationed outside at the fence gate), a `@NEWCOLONIST` alert with Religious Advisor portrait (`MSS4.SS`) is displayed, and dismissing it automatically opens the colony view with the new colonist preselected at the gate ready for assignment.
  - If food deficit occurs and warehouse food is depleted, display `STARVE1`/`STARVE2` famine alert and permanently lose one colonist.
  - Warehouse capacity limits: 100 tons (basic), 200 tons (Warehouse), 300 tons (Warehouse Expansion). Surplus cargo beyond capacity rots unless Custom House is present. Food (Cargo 0) is explicitly exempt from warehouse capacity spoilage (accumulating up to 200 for population growth). Non-food commodities exceeding capacity are clamped to capacity at turn start, triggering `@SPOIL1` (no warehouse or warehouse level 1) or `@SPOIL3` (warehouse expansion present).

##### Story 2.7: Sons of Liberty (SoL %) & Tory Inefficiency `[COMPLETED]`
- **As a** Player,
- **I want** Liberty Bells to increase Sons of Liberty percentage and apply production bonuses or Tory penalties,
- **So that** revolutionary sentiment directly drives economic productivity and independence readiness.
- **Acceptance Criteria:**
  - Bell generation: Town Hall base 1 + Statesmen output ($3$ regular, $6$ Elder Statesman) $\times$ Printing Press ($1.5\times$) / Newspaper ($2.0\times$) $\times$ Thomas Jefferson ($1.5\times$).
  - SoL formula (`VICEROY.EXE:0x2D8C6..0x2D9CB`): $\text{rebelDividend} = 0$, $\text{rebelDivisor} = 100$ at founding; $\pm 100$ to `rebelDivisor` on colonist add/remove; per-turn $\frac{1}{64}$ EMA decay adding $2 \times \text{Population}$ to `rebelDivisor` and effective bells (with $\lfloor \text{preSoL\%} / -20 \rfloor$ drift when $\text{Bells} < \text{Population}$) to `rebelDividend`, with $\text{SoL \%} = \min(100, \lfloor \frac{\text{rebelDividend} \times 100}{\text{rebelDivisor}} \rfloor)$.
  - **Rebel Majority ($\ge 50\%$):** $+1$ output bonus on all production tiles and workshops (announcement dialog loaded from `GAME.TXT @REBELMAJORITY` and `@REBELUP`).
  - **Rebel Unanimous ($100\%$):** $+2$ output bonus and education speedup (announcement dialog loaded from `GAME.TXT @REBELUNANIMOUS`).
  - **Tory Inefficiency Penalty:** If number of Tories reaches critical threshold (from 10 at Discoverer to 6 at Viceroy), apply $-1$ penalty to all production in that colony (warning dialog loaded from `GAME.TXT @INEFFICIENT`, removal from `@EFFICIENT`).
  - Map display population label color: White ($< 50\%$), Green ($\ge 50\%$), Blue ($100\%$).

##### Story 2.8: Religion, Churches & Cross Accumulation `[COMPLETED]`
- **As a** Player,
- **I want** Preachers in Churches and Cathedrals to produce Crosses that accumulate toward European immigrant recruitment,
- **So that** religious freedom attracts immigrants to the docks.
- **Acceptance Criteria:**
  - Cross production: Base 1 from Church + Preacher ($3$ regular, $6$ Firebrand Preacher); Cathedral doubles output.
  - Crosses added each turn to national cross pool `NationData::crosses`.
  - *William Penn* adds $+50\%$ cross production bonus across all colonies.

##### Story 2.9: Education & Specialty Training in Schools `[COMPLETED]`
- **As a** Player,
- **I want** to place colonists and expert instructors in Schoolhouses, Colleges, and Universities to train new specialists,
- **So that** I can create master craftsmen and statesmen internally.
- **Acceptance Criteria:**
  - Institutional tiers & faculty: Schoolhouse (Pop 4, faculty 1, basic skills); College (Pop 8, faculty 2, intermediate skills); University (Pop 10, faculty 3, advanced skills).
  - Student placed in school slot alongside expert instructor; turn counter decrements each turn.
  - Indentured Servants graduate to Free Colonist in 2 turns; Petty Criminals graduate to Indentured Servant in 2 turns.
  - Free colonists graduate to teacher's specialty in 4 turns (basic), 6 turns (intermediate), or 8 turns (advanced).

##### Story 2.10: Equipping, Arming & Changing Professions `[COMPLETED]`
- **As a** Player,
- **I want** to equip colonists with muskets, horses, or tools from the colony warehouse,
- **So that** I can create Soldiers, Dragoons, and Pioneers on demand or strip their equipment.
- **Acceptance Criteria:**
  - Arming colonist: Consumes 50 muskets from warehouse $\to$ converts to Soldier.
  - Mounting soldier: Consumes 50 horses from warehouse $\to$ converts to Dragoon.
  - Equipping pioneer: Consumes 20 to 100 tools from warehouse $\to$ converts to Pioneer.
  - Disarming or dismounting units returns muskets/horses/tools back to colony warehouse bins (units are disarmed exclusively when moved into a colony job).
  - Stockade restriction: **Once a colony builds a stockade, population may never be reduced below 3**.
  - **Moving Colonist to Barrier / Gate Profession Dialog:** Moving a colonist from the workforce onto the barrier/stockade/gate area displays the authentic profession dialog:
    - **Title Format:** `Select a Profession for <ExpertPluralTitle> (<CurrentOccupationName>):` (e.g., `Select a Profession for Free Colonists (Carpenter):`, dynamically populated from `NAMES.TXT @JOB` and `LABELS.TXT @CTITLE` line 8).
    - **Option 0 (Current Occupation):** e.g., `Carpenter`. Selected by default; if chosen, the colonist stays in the colony at their current assignment.
    - **Option 1 (`Colonist`):** Dynamically from `NAMES.TXT @JOB` line 19. Releases the colonist from the colony to the map at the gate as an active unarmed map unit (`UnitType::Colonist`), initializing unlinked transport chain pointers (`nextUnitIdx = -1, prevUnitIdx = -1`) so they immediately appear stationed at the stockade/barrier opening.
    - **Option 2 (`Pioneer`):** Dynamically from `NAMES.TXT @JOB` line 20. Displays `(<toolAmount> Tools)` on the right (multiples of 20 up to 100 tools). Enabled if colony tools stock $\ge 20$, consuming up to 100 tools; disabled and grayed out (`PaletteIndex::TextDisabled`) showing `(100 Tools)` if stock $< 20$.
    - **Option 3 (`Soldier`):** Dynamically from `NAMES.TXT @JOB` line 21. Displays `(50 Muskets)` on the right. Enabled if muskets stock $\ge 50$, consuming 50 muskets; disabled and grayed out if $< 50$.
    - **Option 4 (`Scout`):** Dynamically from `NAMES.TXT @JOB` line 22. Displays `(50 Horses)` on the right. Enabled if horses stock $\ge 50$, consuming 50 horses; disabled and grayed out if $< 50$.
    - **Option 5 (`Dragoon`):** Dynamically from `NAMES.TXT @JOB` line 23. Displays `(50 Muskets) (50 Horses)` on the right. Enabled if both muskets $\ge 50$ and horses $\ge 50$, consuming 50 muskets and 50 horses; disabled and grayed out if insufficient.
    - **Missionary (`NAMES.TXT @JOB` line 24):** Shown when the settlement has a Church or Cathedral (`colony.buildings.church >= 1`) and the colonist is not an Indian Convert, ordaining the colonist as an outside `Missionary` unit (`Colony::blessMissionary`).
    - **Footer (`(More)` + `(F1 for Help)`):** Displays `(More)` with gold `(F1 for Help)` on the right; activating `(More)` switches back to the in-colony profession selection dialog (`SELECT_PROFESSION`).
    - **Stockade Restriction & Abandon:** If population $\le 3$ with a stockade, `promptKeepStockadeDialog` prevents moving to the barrier. If population is 1 without a stockade, choosing any map option prompts `promptAbandonColonyDialog`.
  - **Outside Unit Profession Selection Dialog (`SELECT_OUTSIDE_PROFESSION`):** Clicking on an outside humanoid unit stationed at the barrier/gate opening (`FocusTarget::SettlementSentry`) opens `ColonyScreen::openOutsideUnitProfessionDialog()` (never `@COLONYUNIT`, which is reserved for the `Units Present` tab):
    - Displays outside professions (`Colonist`, `Pioneer`, `Soldier`, `Scout`, `Dragoon`, `Missionary`) with the unit's current outside profession highlighted by default, plus a `(More)` + gold `(F1 for Help)` footer row at the end to cycle into the in-colony profession list (`openSelectProfessionDialogForOutsideUnit`) and assign the outside unit directly into an outdoor tile or indoor building (returning any held gear to warehouse stock).
    - Evaluates net available warehouse equipment (`warehouse stock + equipment currently held by the clicked unit`) via `Colony::canChangeOutsideUnitProfession()` / `Colony::changeOutsideUnitProfession()`, returning old gear (`Muskets`, `Horses`, `Tools`) to the warehouse and drawing the new profession's gear while preserving innate specialist `profession`, `ContinentalArmy`/`ContinentalCavalry` upgrade status, and blocking non-Colonist roles for Indian Converts or Missionary without a Church/Cathedral.
  - **Stationed Outside Units at Fortification / Gate Opening:**
    - Any colonist or humanoid military unit on the colony's world map tile (`unit.x == colony.x && unit.y == colony.y && unit.owner == colony.nation`, not aboard a docked transport) who is not assigned to the colony workforce appears rendered in front of the barrier/stockade/fort/fortress opening in the settlement lot view (`ColonyLotWidget`).
    - **No Artificial Cap & Dynamic Spacing:** All stationed outside units are rendered across the fortification opening using [`ColonyScreen::getGateUnitPosition()`](../src/viceroy/include/screens/ColonyScreen.h), dynamically stepping horizontally so every unit is visible and clickable without being clipped or hidden.
    - **Grass Area Population Integrity:** The bottom-left grass area strictly represents the settlement's internal working population (`colony.population`) and rebel/loyalist sentiment; outside units stationed on the tile never appear on the grass.
    - **Gate Unit Dragging & Reassignment:** Dragging an outside unit (Free Colonist, Veteran Soldier, Pioneer, etc.) from the barrier onto an indoor building or mini-map outdoor tile adds them to the colony workforce ([`Colony::addUnitToColony`](../src/viceroy/src/models/Colony.cpp)), disarming armed units back into warehouse stock, and assigns them to the job. Dropping onto a docked transport boards the vessel ([`MovementSystem::boardUnitOntoShip`](../src/viceroy/src/game/MovementSystem.cpp)).
  - **Colonist Profession Selection Dialog:** Clicking on a colonist inside a colony (on the grass, on a surrounding mini-map tile, or in an indoor workshop) displays the authentic profession selection menu:
    - Lists outdoor professions with right-aligned `X/Y CargoName` ($X$: current tile yield, $Y$: max yield across all 8 surrounding tiles).
    - Lists built indoor workshop/building occupations with `<capacity> <CargoName>` (only built buildings show in the list).
    - If a raw resource job is selected and the colonist is already on a map tile, the colonist stays on that tile and switches production.
    - If an indoor building job is selected, the colonist unassigns from their tile and moves into the building.
    - If a raw resource job is selected and the colonist was not on a tile, they move to the best available unworked tile (highest $Y$).
    - **Small Font Size & Layout:** Uses small font (`FONTTINY.FF` / `FONTSMAL.FF`, 6px height) matching classic DOS dialog specs.
    - **Pagination & `(More)` Cycling:**
      - Each page lists up to 16 in-colony jobs followed by an interactive `(More)` option with gold `(F1 for Help)` on the right (`LABELS.TXT @CTITLE` 6 & `@LABELS` 204).
      - Activating `(More)` when more in-colony jobs remain opens the next in-colony page; activating `(More)` on the final in-colony page cycles to the out-of-colony profession selection dialog (`SELECT_BARRIER_PROFESSION` for internal citizens or `SELECT_OUTSIDE_PROFESSION` for gate units), whose `(More)` option cycles back to page 0 of `SELECT_PROFESSION`.

##### Story 2.11: Warehouse Commodity Loading, Hold Capacity & Unloading `[COMPLETED]`
- **As a** Player,
- **I want** to drag commodities from the colony warehouse bottom bar onto docked ships or wagon trains,
- **So that** I can load goods for transport, trade, or transfer between settlements.
- **Acceptance Criteria:**
  - **Drag Source:** Clicking down on any of the 16 warehouse bins (`x: 0..303, y: 179..199`) with non-zero stock initiates dragging with the resource sprite rendered beneath the cursor.
  - **Drop Target:** Dropping over the harbor dock area (`x: 120..205, y: 128..178`), a docked ship/wagon sprite, or an individual pier cargo bay slot targets the carrier.
  - **Hold Allocation & Capacity Rules:**
    - The carrier capacity is loaded dynamically (Wagon Train: 2, Caravel: 2, Merchantman: 4, Galleon: 6, Privateer: 2, Frigate: 4, Man-O-War: 6).
    - Contained passenger units occupy 1 hold each (Treasure occupies 6 holds).
    - If the carrier already contains a partial hold with the same commodity (`< 100` units), the hold is topped up first.
    - If no partial hold exists and available holds remain, a new empty cargo hold is allocated.
    - Transferred quantity is between 1 and 100 units (`std::min(colonyStock, remainingHoldCapacity)`).
    - Colony stock is debited synchronously in `GameState`, and the carrier's `cargoItem`, `cargoHold`, and commodity-only `holdsOccupied` are compacted and updated synchronously (passengers tracked via `transportChain`).
  - **Cargo Unloading:** Clicking on an occupied cargo hold on the pier or dragging it back to the warehouse unloads the commodity into the colony stock and frees the hold.
  - **Warehouse Capacity Warning on Unload (`@WAREHOUSEFULL`):**
    - When unloading cargo from a carrier hold into the colony, if the commodity is not food (`item != 0`) and would cause colony stock to exceed current warehouse capacity (`stock + amount > capacity`), an advisory confirmation dialog (`@WAREHOUSEFULL`) is displayed with Colony Advisor portrait (`MSS5.SS`).
    - Placeholders populated: `%STRING0` (colony name), `%STRING1` (cargo name), `%NUMBER0` (current stock), `%NUMBER1` (warehouse capacity), and `%NUMBER2` (amount to unload).
    - **Option 0:** *"Never mind."* cancels the unload, leaving the cargo intact in the carrier hold.
    - **Option 1:** *"Unload the %STRING1 anyway."* unloads into the warehouse despite exceeding capacity.
    - Food (`item == 0`) is explicitly exempt from warehouse capacity warnings and unloads directly without triggering confirmation.

##### Story 2.12: Stationed Unit & Docked Ship Orders Menus (`@COLONYUNIT`) `[COMPLETED]`
- **As a** Player,
- **I want** to click on stationed units inside the `Units Present` tab (second tab in the lower-right panel) or docked ships/carriers at the pier,
- **So that** I can change orders, toggle sentry/fortify status, reorder units, or board vessels directly from the colony screen.
- **Acceptance Criteria:**
  - **Stationed Military Units (`@UNITOPTIONS`):**
    - Options: *Move to front*, *Clear orders*, *Sentry / Board ship*, *Fortify*, *No changes*.
    - Reorders the active unit to the front of the garrison stack, clears orders (`order = 0`), sentries the unit (`order = 1`), fortifies the unit (`order = 2`), or cancels without changes.
  - **Docked Ships & Wagon Trains (`@SHIPOPTIONS`):**
    - Options: *Move to front*, *Clear orders*, *Sentry*, *Anchor in harbor ("Fortify")*, *Unload all cargo*, *No changes*.
    - Allows cycling the active docked transport, putting ships in sentry mode, anchoring them (`order = 5`), or batch-unloading all cargo into the warehouse.

##### Story 2.13: Custom House Automated Export Configuration (`@CUSTOM`) `[COMPLETED]`
- **As a** Player,
- **I want** to click on the Custom House building in the settlement lot view,
- **So that** I can toggle automated European export schedules for each commodity.
- **Acceptance Criteria:**
  - Settlement lot hit-test detects clicks on the Custom House sprite (Sprite 18, 23x27) at `layout.customHouse`.
  - Newly founded colonies initialize `col.customHouse` to `Colonize::CUSTOM_HOUSE_DEFAULT_MASK` (`0x1ED6`). `[DONE - UnitActionSystem::executeFoundColony]`
  - Displays persistent dialog `@CUSTOM` (`@checkbox`, `@smallfont`, `compactOptionSpacing = true`, `keepOpen(true)`) populated with all 16 commodity types loaded dynamically from `Colonize::GameData` so multiple commodities can be toggled in one session. `[DONE - ColonyScreen::promptCustomHouseDialog]`
  - Current export states are reflected as checkboxes based on the colony's 16-bit `customHouse` bitmask flags, and checked commodities (when within warehouse capacity) render in `PaletteIndex::SelectionGreen` on the bottom warehouse bar. `[DONE - ColonyWarehouseWidget::render]`
  - Toggling items updates the bitmask flags synchronously in `ColonyData.customHouse`. `[DONE - ColonyScreen::promptCustomHouseDialog]`

##### Story 2.14: Colony Renaming Workflow (`@RENAMECOLONY`) `[COMPLETED]`
- **As a** Player,
- **I want** to click on the colony title in the top status bar,
- **So that** I can rename the settlement at any time.
- **Acceptance Criteria:**
  - Clicking within the top bar title area (`vx in 25..295, vy in 0..14`) activates dialog `@RENAMECOLONY`.
  - Input field is prepopulated with the settlement's current name.
  - Confirmed input trims leading and trailing whitespace and writes the updated name into `colony.name`.

##### Story 2.15: Keyboard Shortcuts & Partial Cargo Loading (`@HOWMUCH1`/`@HOWMUCH2`) `[COMPLETED]`
- **As a** Player,
- **I want** to use official Colonization keyboard shortcuts and specify custom commodity amounts,
- **So that** I can manage colony views and transport cargo efficiently.
- **Acceptance Criteria:**
  - `M`: Toggle view mode (cycles Tab 0 -> Tab 1 -> Tab 2 -> Tab 0).
  - `L`: Load most valuable cargo into the selected docked carrier (prioritized by European price via `GameState::getEuroPrice`, excluding defense goods Horses, Tools, and Muskets).
  - `U`: Unload all cargo from the selected docked carrier into the colony warehouse.
  - `[=]`: Load all of the selected warehouse cargo bin (up to 100 tons) into the docked carrier.
  - `[+]` / `[Shift+=]`: Open `@HOWMUCH1` partial loading dialog (`How much %STRING0 should be loaded onto %STRING1 (0-%NUMBER0).`), allowing the player to enter a custom amount.
  - `[-]`: Unload all cargo from the selected carrier hold into the warehouse.
  - `[_]` / `[Shift+-]`: Open `@HOWMUCH2` partial unloading dialog (`How much %STRING0 should be unloaded from %STRING1 to %STRING2 (0-%NUMBER0).`), allowing the player to enter a custom amount.

---

### Epic 3: European Port, Global Economy & Maritime Commerce `[COMPLETED]`

**Objective:** Implement the fully interactive European harbor screen (`EuropeScreen`), Atlantic sea voyage transit, dynamic commodity pricing, King's taxation and boycotts, immigrant recruitment, and shipyard purchases.

#### Stories

##### Story 3.1: Interactive Europe Screen Layout & Navigation `[COMPLETED]`
- **As a** Player,
- **I want** a dedicated, authentic `EuropeScreen` displaying the European home port (London, Amsterdam, La Rochelle, or Seville),
- **So that** I can conduct overseas trade, recruit colonists, and manage transatlantic shipping.
- **Acceptance Criteria & Implementation Status:**
  - Layout includes: `[DONE - EuropeScreen::render]`
    1. Transaction monitor in the top bar (default header shows port, nation, date, tax rate, and gold; buying/selling/error events temporarily display `@CMESSAGE` banners for $3.5\,\text{s}$ in `TopBarMessageGold` / `TopBarMessageRed`).
    2. Transit boxes ("Expected Soon", "Bound for New World") rendering each ship along with its passengers and loaded cargo hold icons right next to the ship.
    3. Port quayside with docked ships and 6 wooden cargo hold boxes rendering `< 100` tons with grayed icons (`38 + cargo`) and `100` tons with normal icons (`22 + cargo`), without overlaid digit badges.
    4. Immigrants waiting on the docks queue (3 recruit slots).
    5. Commodity trading depot showing 16 cargo bins with bid (sell) and ask (buy) prices.
    6. Action buttons: Recruit (`R`), Purchase (`P`), Train (`T`), Exit (`ESC`/`E`).

##### Story 3.2: Atlantic Sea Voyages & Port Departure `[COMPLETED]`
- **As a** Player,
- **I want** ships sailing into the East or West high sea lanes to travel between America and Europe across turns,
- **So that** maritime transit time is an authentic strategic constraint.
- **Acceptance Criteria & Implementation Status:**
  - Sailing into high sea lane tiles (Sea Lane tiles in Map Layer 0, paired with coarse naval connectivity in `TailData::seaCoarseConnectivity`) prompts confirmation: "Sail to Europe?". `[DONE - MovementSystem / GameScreen]`
  - Ship status set to `InTransitToEurope` (1–4 turns depending on ship speed, navigators, and east vs west departure edge; west edge takes longer unless *Magellan* in Congress). First human arrival in Europe with commodity cargo (`ExpectedSoonInEurope -> InPort`) triggers the "Cargo from the New World" woodcut (`WDCUT09.SS`), and each non-Trade-Route human arrival emits `TurnAlertKind::ShipArrivedEurope` to open `EuropeScreen` focused on that ship on the arrival turn. `[DONE - MovementSystem, TurnSystem, GameScreen]`
  - **Reversing direction:** Player can drag ship between "Expected Soon" and "Bound for New World" boxes to reverse voyage mid-transit! `[DONE - EuropeScreen]`
  - Departing Europe confirms via `@SAILAWAY` (blocked by `@EUROPENOTLEAVE` during War of Independence), sets ship status to `BoundForAmerica`, boards sentry dock units (`order == 1`), and re-enters the America map over multiple turns (`BoundForAmerica` → `ExpectedSoonInAmerica` → arrival) at the ship's High Seas departure coordinates (`gotoX/Y` or `NationData::lastSeaLaneX/Y`, resolved via `MovementSystem::findHighSeasArrivalTile` if blocked by enemy ships). `[DONE - EuropeScreen, MovementSystem, TurnSystem]`

##### Story 3.3: Commodity Trading & Dynamic Price Fluctuation `[COMPLETED]`
- **As a** Player,
- **I want** to buy and sell cargo in Europe with prices that fluctuate dynamically based on transaction volume,
- **So that** market flooded goods experience falling prices and scarce goods rise in value.
- **Acceptance Criteria & Implementation Status:**
  - Drag cargo between docked ship holds and European warehouse bins to execute transactions. `[DONE - EuropeScreen]`
  - Shift-drag opens dialog to type exact numeric quantity (1–100). `[DONE - EuropeScreen]`
  - Traded volume tracked persistently per cargo type across save games in `SaveGameHeader::europeMarketVolume[16]` (Cargo 1 Sugar through Cargo 15 Muskets). `[DONE - GameState / EuropeScreen]`
  - When exported volume exceeds threshold $V_{\text{threshold}}$, commodity price drops by 1 gold down to floor price. `[DONE - EuropeScreen]`
  - When imported volume exceeds threshold, commodity price rises by 1 gold up to ceiling price. `[DONE - EuropeScreen]`
  - Dutch economy trait: Dutch prices in Amsterdam fluctuate significantly less than other nations. `[DONE - EuropeScreen]`

##### Story 3.4: Royal Tax Hikes & Boston Tea Party Boycotts `[COMPLETED]`
- **As a** Player,
- **I want** the King to periodically demand tax increases with the option to accept or boycott commodities,
- **So that** crown relations and economic freedom reflect historical colonial tensions.
- **Acceptance Criteria & Implementation Status:**
  - Tax hike prompt triggered based on treasury wealth and turn intervals: King demands $+1\%$ to $+8\%$ tax increase. `[DONE - TurnSystem]`
  - **Accept:** Current tax rate increases; tax percentage deducted from all future sales in Europe. `[DONE - TurnSystem, EuropeScreen]`
  - **Refuse (Tea Party):** The King imposes a boycott on a selected commodity. Boycotted commodity cannot be bought or sold in Europe until back-taxes are paid or *Jakob Fugger* is elected to Congress. `[DONE - TurnSystem, EuropeScreen, CongressSystem]`
  - Boycott flag stored in `GameState::isCargoBoycotted(cargo)`. `[DONE - GameState]`

##### Story 3.5: Dock Immigrant Orders & Cross Milestones `[COMPLETED]`
- **As a** Player,
- **I want** accumulated crosses to spawn new immigrants on the European docks and have full control over immigrant orders on the docks,
- **So that** I can supply my colonies with a steady stream of European settlers.
- **Acceptance Criteria & Implementation Status:**
  - Cross threshold curve (`TurnSystem::calculateCrossesNeeded`, `VICEROY.EXE:0x35BD0`): $\min(4000, 8 + 2 \times (\text{ColonyPop} + \text{ActiveUnits}))$ scaled by $(8 - D)/8$ for AI and $2/3$ for England, plus $+2$ base crosses/turn (or $-2 \times \text{dockCount}$ crowding penalty once unboarded immigrants wait on the docks). Reaching the threshold resets crosses to `0`, spawns the immigrant on `EuropeTransitState::Docks`, and notifies the human player with `@UNREST` (or `@RECRUITCHOOSE` under William Brewster). `[DONE - TurnSystem, GameScreen]`
  - Immigrants on docks start on sentry duty (`S`), automatically boarding outgoing ships. `[DONE - EuropeScreen]`
  - Immigrant orders menu: "Don't get on next ship", "Get on next ship", "Move to front of docks", "Equip with muskets / horses / tools", "Bless as missionary". `[DONE - EuropeScreen]`
  - Player can spend gold to recruit an immigrant from recruitment pool immediately. `[DONE - EuropeScreen]`
  - With *William Brewster* in Congress, player selects which specialist fills the next dock slot, and criminals/servants no longer appear. `[DONE - EuropeScreen]`

##### Story 3.6: Royal University Training & Shipyard Purchases `[COMPLETED]`
- **As a** Player,
- **I want** to hire specific specialists from the Royal University and purchase ships and artillery,
- **So that** I can reinforce my military and merchant marine.
- **Acceptance Criteria & Implementation Status:**
  - Train button (`T`): Select specific specialist from Royal University; costs escalate with repeat hires. `[DONE - EuropeScreen]`
  - Purchase button (`P`): Buy Caravel, Merchantman, Galleon, Privateer, Frigate, or Artillery at market prices. Items are listed with `None` as the first option followed by Artillery, Caravel, Merchantman, Privateer, Galleon, and Frigate in base-price order. `[DONE - EuropeScreen]`
  - Purchased ships placed in European harbor basin (`InPort`); purchased artillery placed on docks. `[DONE - EuropeScreen]`
  - Recruited colonists, purchased artillery, trained colonists, and natural cross immigrants all arrive on the European docks with the Sentry order (`order = 1` / `kOrderSentry`) by default. `[DONE - EuropeScreen]`

---

### Epic 4: Continental Congress & Founding Fathers System `[COMPLETED]`

**Objective:** Implement national liberty bell pooling, candidate election thresholds, election dialogs, and the passive traits/abilities of all 25 historical Founding Fathers.

#### Stories

##### Story 4.1: Continental Congress Liberty Bell Accumulation & Election Curve `[COMPLETED]`
- **As a** Player,
- **I want** all liberty bells produced across my colonies to pool nationally and trigger Founding Father elections at mathematical milestones,
- **So that** political progression unlocks historical leaders over time.
- **Acceptance Criteria:**
  - National bells tracked in `NationData::libertyBellsTotal` and `NationData::libertyBellsLastTurn`.
  - Ground-truth election cost formula reverse-engineered from `VICEROY.EXE:0x3c0b6`:
    - Human: $S = (D + 3) \times 16$; AI: $S = (14 - D) \times 8$.
    - Year milestones: $+50\%$ to scale at 1600, 1650, 1700, 1750.
    - Required bells: $\text{Bells Required} = (C + 1) \times S + 1$ (where $C$ is current father count).
    - First Founding Father discount: $\lfloor \text{Required} / 2 \rfloor$.
  - Reaching cost threshold triggers the Continental Congress nomination alert (`TurnAlertKind::FoundingFatherNomination`).

##### Story 4.2: Founding Father Nomination Dialog `[COMPLETED]`
- **As a** Player,
- **I want** to choose between candidate Founding Fathers from different categories when an election occurs,
- **So that** I can tailor my colonial strategy (Exploration, Trade, Military, Political, Religious).
- **Acceptance Criteria:**
  - Election dialog presents up to 5 eligible candidate fathers (one from each of the 5 categories: Trade, Exploration, Military, Political, Religious), filtering out already elected or rival-owned fathers.
  - Candidate weights dynamically evaluated per historical era from `GAME.TXT` (`weight1500`, `weight1600`, `weight1700`).
  - Interactive `@WHICHFREEDOM` modal dialog rendered with Political Advisor portrait, dynamic text loading, and option callbacks.
  - Interactive `@FREEDOM` election announcement dialog dispatched upon reaching bell requirement with `%STRING0` (Father name) and `%STRING1` (Nation name) token replacement.
  - Selecting father assigns ownership in `GameState::setFoundingFatherOwner(fatherId, nation)` and triggers `CongressSystem::electFather`.

##### Story 4.3: Implementation of Exploration & Trade Fathers `[COMPLETED]`
- **As a** Player,
- **I want** Exploration and Trade Founding Fathers to apply their specific passive rules to gameplay,
- **So that** their strategic bonuses impact my economy and map exploration.
- **Acceptance Criteria:**
  - **Peter Minuit:** Native land purchases cost 0 gold (integrated in `UnitActionSystem`).
  - **Hernando de Soto:** Lost city rumors always positive; all units sight radius increases to 2 squares (`ExplorationSystem`, `FogOfWarSystem`).
  - **Ferdinand Magellan:** Ship movement points $+1$ ($+3$ sub-points in `MovementSystem`); transatlantic travel time reduced.
  - **Francisco de Coronado:** All colonies on map exposed, including surrounding area (`FogOfWarSystem::revealTile`).
  - **Henry Hudson:** Expert Fur Trapper yield $+100\%$ ($4\times$ base yield in `Colony::calculatePotentialWorkedTileYield`).
  - **Jakob Fugger:** Erases memory of boycotts; back-taxes forgiven (`boycottBitmap = 0` in `CongressSystem::electFather`).
  - **Peter Stuyvesant:** Enables construction of Custom Houses (`Colony::getAvailableConstructionProjects`).
  - **Adam Smith:** Enables construction of factory-level buildings (`requiresAdamSmith` check).
  - **Jan de Witt:** Enables trade with foreign colonies (mapped to Stories 5.6 & 8.4).
  - **Sieur de La Salle:** All new/growing colonies automatically receive a stockade when population reaches 3 (`TurnSystem::advanceTurn`).

##### Story 4.4: Implementation of Military, Political & Religious Fathers `[COMPLETED]`
- **As a** Player,
- **I want** Military, Political, and Religious Founding Fathers to apply their rules,
- **So that** defense, ideology, and immigration mechanics receive historical advantages.
- **Acceptance Criteria:**
  - **Hernan Cortes:** Conquered native settlements always yield treasure $+50\%$ and royal galleons transport them free (mapped to Story 5.7).
  - **Francis Drake:** Increases combat strength of all privateers by $+50\%$ (mapped to Stories 6.1 & 6.4).
  - **John Paul Jones:** Immediately grants a free Frigate placed at colonial port or in Europe port basin (`CongressSystem::electFather`).
  - **Paul Revere:** Unarmed colonists inside attacked colonies automatically equip muskets from warehouse as minutemen (mapped to Story 6.3).
  - **George Washington:** Every non-veteran soldier or dragoon who wins combat is upgraded in status (mapped to Story 6.2).
  - **Simon Bolivar:** Increases Sons of Liberty sentiment across all colonies by $+20\%$ (`Colony::calculateColonySolPct`).
  - **Benjamin Franklin:** King's European Wars have no effect on New World; negotiation costs decreased; Europeans offer peace (mapped to Story 8.4).
  - **Thomas Jefferson:** Increases statesman Liberty Bell production by $+50\%$ (`Colony::calculateBellProduction`).
  - **Thomas Paine:** Generates national Liberty Bells equal to current tax rate each turn (`TurnSystem::advanceTurn`).
  - **Pocahontas:** All tensions reduced to content; alarm generated half as fast (mapped to Story 5.2).
  - **Father Jean de Brebeuf:** All missionaries function as experts; native unrest cannot kill missionaries (mapped to Story 5.5).
  - **William Brewster:** Player chooses dock immigrants; removes criminals/servants from dock queue (`EuropeScreen`).
  - **Bartolome de Las Casas:** All currently existing Indian converts in colonies instantly assimilate into free colonists (`CongressSystem::electFather`).
  - **William Penn:** Cross production increased by $+50\%$ across all colonies (`Colony::calculateCrossProduction`).
  - **Juan de Sepulveda:** Increases chance that subjugated Indians convert (mapped to Story 5.5).

##### Story 4.5: Continental Congress Status Screen (`CongressScreen`) `[COMPLETED]`
- **As a** Player,
- **I want** an interactive Congress status sequence showing national activities followed by the assembled Congress chamber,
- **So that** I can review my political progress, expeditionary threat, and political cabinet at any time.
- **Acceptance Criteria:**
  - **Screen 1 (`REPORT3.PIK` - Continental Congress Activities):**
    - Rendered using authentic `FONTTINY.FF` (`FontType::Tiny`) with mixed-case text support.
    - Title: `"CONTINENTAL CONGRESS ACTIVITIES"` centered in Light Beige (`PaletteIndex::LightBeige`, 144) at $x = 160, y = 5$.
    - Next session candidate name in Bright Yellow (`PaletteIndex::BrightYellow`, 146) at $x = 4, y = 24$ with Liberty Bell compacted progress row (`ICONS.SS:62`) and black count badge (`drawResourceIcons`).
    - National Rebel Sentiment % vs Tory Sentiment % in Bright Yellow at $x = 4, y = 58$ with 15 sentiment icons (Flag `ICONS.SS:123` / Crown `ICONS.SS:124`) at $y = 68$.
    - Royal Expeditionary Force nationality composition title in Bright Yellow at $x = 4, y = 90$ with unit sprites and black count badges (`drawResourceIcons` for Regulars: 125, Cavalry: 126, Artillery: 9, Man-O-War: 127). Seamless column layout ($140$, $57$, $67$, $46$) with Bresenham smooth icon interpolation avoiding gaps.
    - Listing of elected Founding Fathers, wrapped and spaced in Light Beige at $x = 4, y = 134$.
    - Red outlined `"OK"` button at bottom right ($x: 286, y: 184$) in Bright Yellow text.
  - **Screen 2 (`CCBKGD.PIK` - Assembly Chamber):**
    - Clicking anywhere or pressing any key on Screen 1 transitions immediately to the Congress room.
    - Composites all elected Founding Fathers in authentic reverse-engineered Z-index order (`VICEROY.EXE:0x1eafa`) over `CCBKGD.PIK`.
    - Clean chamber rendering matching ground truth; any keypress or click returns to previous screen (`PopScreen`).
  - Accessible via `F3` hotkey and `REPORTS/F3 Continental Congress` menu item.

---

### Epic 5: Native American Tribes, Diplomacy, Trade & Missions `[COMPLETED]`

**Objective:** Implement Indian settlements, scout chieftain meetings, skill education in native villages, Jesuit missions, trade bartering, tribal alarm/tension mechanics, raids, and treasure caravan transport.

> [!NOTE] Implementation Status `[COMPLETED]`
> Native diplomacy, tribal attitude, alarm and exclam threat evaluation, missions, heresy trials, trade bartering, consecutive trade rules, skill education, chieftain audiences, shroud revelation, tribute demand, inciting war parties, and treasure caravan transport are fully implemented in [`NativeSystem.h`](../src/viceroy/include/game/NativeSystem.h) / [`NativeSystem.cpp`](../src/viceroy/src/game/NativeSystem.cpp), [`MovementSystem.cpp`](../src/viceroy/src/game/MovementSystem.cpp), [`GameScreenDialogs.cpp`](../src/viceroy/src/screens/GameScreenDialogs.cpp), [`SettlementRenderer.cpp`](../src/viceroy/src/rendering/SettlementRenderer.cpp), [`ColonySurroundingsWidget.cpp`](../src/viceroy/src/widgets/colony/ColonySurroundingsWidget.cpp), and [`TurnSystem.cpp`](../src/viceroy/src/game/TurnSystem.cpp). Verified via dedicated unit test suite [`native_tests`](../tests/test_native_system.cpp) (11 tests, 100% passing) and integration tests in `movement_tests`.

#### Stories

##### Story 5.1: Indian Village Territory, Capitals & Totem Poles `[COMPLETED]`
- **As a** Player,
- **I want** Indian settlements (camps, villages, cities) to define native homeland territories with totem poles,
- **So that** indigenous sovereignty is visually and mechanically represented.
- **Acceptance Criteria & Implementation Status:**
  - Settlement tiers & sprites (`ICONS.SS`): Camps (Apache, Sioux, Tupi -> Sprite `10` with tribal tent accents; home radius 1); Villages/Longhouses (Arawak, Iroquois, Cherokee -> Sprite `11` with tribal roof/wall accents; home radius 1); Cities (Aztec Pyramid -> Sprite `12`, Inca Stone City -> Sprite `13`; home radius 2). `[DONE - EntityRenderer::getIndianVillageSpriteIndex]`
  - Tribal Capitals: Marked with a golden star (`ICONS.SS:17` rendered at `(dstX + 2, dstY)` behind exclamation marks and mission cross); better defended, larger treasures, superior trade goods. `[DONE - EntityRenderer::renderIndianVillage]`
  - Homeland territory squares marked by **totem poles** (`ICONS.SS:108` at `(px + 8, py + 4)`) in the colony 3×3 surroundings view on unworked, non-water, explored tiles claimed by the nearest living same-continent Native American village within octagonal claim radius (`1` for Semi-Nomadic/Agrarian, `2` for Civilized, `3` for Advanced). `[DONE - ColonySurroundingsWidget::render & NativeSystem]`
  - Totem poles are suppressed when the colony nation possesses Peter Minuit (`FoundingFatherId::PeterMinuit`), when `Layer 1 & 0x10` is set (European-claimed/purchased land), when the tribe has not been met (`meeting & 0x20 == 0`), or when occupied/worked by another settlement, matching MS-DOS `VICEROY.EXE` ground truth (`0x26479..0x264af`, `0x0a846..0x0a97b`). `[DONE - ColonySurroundingsWidget::render & NativeSystem]`
  - Improving or working totem pole squares without buying incurs tribal anger. `[DONE - Colony / TurnSystem]`

##### Story 5.2: Village Alarm & Exclam Markers `[COMPLETED]`
- **As a** Player,
- **I want** native settlement alarm to be indicated by exclamation points ("Exclams") that change color as tension rises,
- **So that** I can gauge indigenous mood before conflict erupts.
- **Acceptance Criteria & Implementation Status:**
  - $3 \times 7$ black-outlined exclamation marks centered on the village starting at `(dstX + 8, dstY + 4)` (1–3 marks driven by `NativeSystem::calculateVillageThreat`, stepping $+2\text{px}$ per mark), using bright vs dark (`fgIdx - 8`) tones across Green (`10`/`2`), Cyan (`11`/`3`), Yellow (`14`/`6`), and Red (`12`/`4`). `[DONE - SettlementRenderer::renderIndianVillage & SidePanelWidget]`
  - Global tribal tension and aggression accumulated across turns in `IndianRelationsData::tensionAccumulator[4]` (offset `54`, $\pm 8$ steps shift `aggr`) and `IndianRelationsData::aggr[4]` (offset `70`) for the 8 canonical tribes in `NAMES.TXT @TRIBES` (`Inca`, `Aztec`, `Arawak`, `Iroquois`, `Cherokee`, `Apache`, `Sioux`, `Tupi`). `[DONE - NativeSystem::updateAlarmTurn & ClassicNativeController]`
  - Content/low threat renders dark green (`2`) or bright green (`10`); elevated tension shifts through cyan, yellow, and hostile red (will attack on sight). `[DONE - NativeSystem::getExclamColor]`
  - If a village is threatened primarily by a rival European power instead of the player, its exclamation outline/background is drawn in that European nation's color. `[DONE - NativeSystem::getRivalAlarmNation & SettlementRenderer]`
  - Factors increasing alarm: population density, building density, nearby weapons/soldiers, foreign missionaries. `[DONE - NativeSystem::calculateVillageAlarm]`
  - **Pocahontas Founding Father Trait:**
    - Electing Pocahontas immediately resets all native village alarm levels back to `Content` / `Peaceful` (pale green). `[DONE - NativeSystem::applyPocahontas]`
    - Alarm generated from colonial encroachment, nearby armed units, and forest clearing increases at half the normal rate ($-50\%$). `[DONE - NativeSystem::calculateVillageAlarm]`

##### Story 5.3: Scout Emissaries & Chieftain Audiences `[COMPLETED]`
- **As a** Player,
- **I want** Scouts entering Indian villages to speak with Chiefs,
- **So that** I can discover trade demands, skills taught, receive tales of nearby lands, or peace gifts.
- **Acceptance Criteria & Implementation Status:**
  - Scout entering village selects "Ask to Speak with Chief". `[DONE - NativeSystem::getAvailableActions & GameScreenDialogs]`
  - Chief reveals: which goods the village will buy, and what skill they teach young Europeans (`@CHIEFHOWDY`, etc.). `[DONE - NativeSystem::resolveChiefAudience]`
  - Chief may offer: "Tales of nearby lands" (revealing large areas of map shroud across continent) or peace gifts of gold/beads (`@CHIEFAREA`, `@CHIEFGIFT`, `@CHIEFGUIDES`). `[DONE - NativeSystem::resolveChiefAudience]`
  - If tribe is angry, chance that the scout is killed upon entering village (`@CHIEFKILL`). `[DONE - NativeSystem::resolveChiefAudience]`

##### Story 5.4: Skill Learning in Indian Villages `[COMPLETED]`
- **As a** Player,
- **I want** Free Colonists and Indentured Servants to live among the natives to learn skills,
- **So that** I can obtain expert gatherers and planters.
- **Acceptance Criteria & Implementation Status:**
  - Colonist entering village selects "Live Among the Natives" (`@LEARNSTAY`). `[DONE - NativeSystem::getAvailableActions & GameScreenDialogs]`
  - Criminals are refused by the natives (`@LEARNCRIMINAL`). `[DONE - NativeSystem::checkSkillLearning]`
  - Free Colonist or Indentured Servant converts to the village's specialty skill. `[DONE - NativeSystem::executeLearnSkill]`
  - Village skill exhausts after teaching (cannot teach additional colonists) (`@LEARNALREADY`). `[DONE - NativeSystem::checkSkillLearning & executeLearnSkill]`

##### Story 5.5: Jesuit Missionary System & Heresy Trials `[COMPLETED]`
- **As a** Player,
- **I want** Missionaries to establish missions in native settlements, denounce foreign missions, and incite tribes,
- **So that** I can use religious diplomacy on the frontier.
- **Acceptance Criteria & Implementation Status:**
  - Establishing mission places an inline $5 \times 6$ black-boxed cross immediately to the right of any exclamation marks at `(dstX + curX, dstY + 5)` (`mission & 0x0F` nation color, bright when Jesuit bit `0x10` is set and dark `colorIdx - 8` otherwise). Reduces alarm. `[DONE - NativeSystem::establishMission & SettlementRenderer]`
  - **Denouncing as Heresy:** If village contains a rival European mission, missionary can denounce heresy $\to$ native council decides $\to$ one missionary burned at the stake! `[DONE - NativeSystem::resolveHeresyTrial]`
  - **Inciting Indians:** Missionary can pay gold to incite tribe to attack rival European colonies (price depends on mission count and tribal attitude) (`@INDIANWARPATH`, `@INDIANWARPATH2`, `@INDIANWARFARE`). `[DONE - NativeSystem::calculateInciteBribePrice & executeInciteIndians]`
  - **Loss of Faith:** Native converts must be put to work in a colony within 8 turns of conversion, or they lose faith and return to their tribe (`@DEADCONVERTS`). `[DONE - NativeSystem::processMissionConvertsTurn & TurnSystem]`
  - **Father Jean de Brebeuf Founding Father Trait:**
    - With Father Jean de Brebeuf in Continental Congress, all missionaries function with expert Jesuit Missionary efficiency regardless of whether the colonist unit possesses expert status. `[DONE - NativeSystem::establishMission & resolveHeresyTrial]`
    - Heresy trials initiated by the player's missionaries are guaranteed not to result in martyrdom, and native settlements never burn player missions. `[DONE - NativeSystem::resolveHeresyTrial]`
  - **Juan de Sepulveda Founding Father Trait:**
    - With Juan de Sepulveda in Continental Congress, the probability of obtaining Indian Converts from established missions, tribal visits, and skirmishes is doubled ($+100\%$). `[DONE - NativeSystem::processMissionConvertsTurn]`

##### Story 5.6: Tribal Trade Bartering & Consecutive Trade Rule `[COMPLETED]`
- **As a** Player,
- **I want** Wagon Trains and Merchant Ships to trade goods directly with Indian villages,
- **So that** I can sell trade goods and acquire furs and silver.
- **Acceptance Criteria & Implementation Status:**
  - Bringing wagon/ship into village initiates trading: haggle, accept gold, or make cargo a gift (to assuage anger) (`@TRADE0`, `@TRADE1`). `[DONE - NativeSystem::evaluateTradeOffer & executeTrade]`
  - **Adjacent Stationing Rule:** Trading units stay on the adjacent tile from which the move originated (`fromX, fromY`), consuming their movement points without occupying the settlement tile. Pathfinding never paths through intermediate Indian villages. `[DONE - MovementSystem::executeMove & MovementSystem::findPath]`
  - **Native Leader Dialog Layout:** Indian Chief portraits (`IND%dA%d.SS`, full-body figures) render anchored to the left of the screen (`x = 10`), while the speech dialog box sits to the right (`dialogX = portraitX + pw - 9`) vertically centered, matching MS-DOS ground truth. `[DONE - DialogRenderer::calculateDialogLayout]`
  - Natives offer 3 goods/commodities to sell back to the player. `[DONE - NativeSystem::getGoodsForSale & calculateBuyPrice & executeBuy]`
  - **Consecutive Trade Rule:** Indians refuse to buy the same commodity twice in a row (`@BADCARGO`), with the sole exception of muskets (which they almost always accept). `%STRING0` dynamically receives the offered commodity name (`cargoName`), and `%STRING1..3` receive alternate demands. `[DONE - NativeSystem::evaluateTradeOffer & GameScreenDialogs]`
  - Trading muskets or horses upgrades braves to Armed Braves or Mounted Warriors. `[DONE - NativeSystem::executeTrade]`
  - Ship trade restrictions: Indians will not trade with ships unless introduced by land units first, and will not trade with ships if yellow/restless. `[DONE - NativeSystem::evaluateTradeOffer]`
  - **Jan de Witt Founding Father Trait:**
    - With Jan de Witt in Continental Congress, player merchant vessels and wagon trains are permitted to conduct direct trade with foreign European colonies. `[DONE - NativeSystem::evaluateTradeOffer]`
    - Foreign colonial markets buy and sell goods at local price indices; foreign trade transactions do not trigger diplomatic protest. `[DONE - NativeSystem::evaluateTradeOffer]`

##### Story 5.7: Treasure Caravans & Inca / Aztec Gold Transport `[COMPLETED]`
- **As a** Player,
- **I want** conquered Inca and Aztec cities to yield Treasure Caravans that require naval transport to Europe,
- **So that** mineral riches can enrich the mother country.
- **Acceptance Criteria & Implementation Status:**
  - Conquering high-tier Indian cities and Lost City Rumor burials yield a Treasure unit ($5,000$–$20,000$ gold). `[DONE - ExplorationSystem & MovementSystem]`
  - Treasure unit moves slowly (1 MP) and must be loaded into a Galleon (requires 6 cargo holds). `[DONE - MovementSystem::canBoardTransport & boardTransport]`
  - If parked in a coastal colony, King offers to send a Royal Galleon to transport treasure for a $50\%$ commission fee (`@KINGGALLEON2`). `[DONE - GameScreen::promptKingGalleonTreasureDialog]`
  - **Hernan Cortes Founding Father Trait:**
    - Conquering any native settlement (camps, villages, cities) is guaranteed to yield a Treasure Caravan, and the gold value is increased by $+50\%$. `[DONE - ExplorationSystem & GameScreenDialogs]`
    - The King provides free galleon naval transport directly to Europe for all Treasure Caravans without deducting the $50\%$ royal commission fee (`@KINGGALLEON3`). `[DONE - GameScreen::promptKingGalleonTreasureDialog]`

---

### Epic 6: Combat Resolution, Military Warfare & Naval Engagements `[COMPLETED]`

**Objective:** Implement combat odds calculation, terrain/fortification modifiers, probabilistic battle resolution, unit loss and demotion hierarchies, colony sieges, and privateer naval engagements.

#### Stories

##### Story 6.1: Combat Strength Calculation & Modifiers `[COMPLETED]`
- **As a** Player,
- **I want** combat odds to incorporate unit types, veteran status, terrain defense, stockades, mounted charges, and artillery bonuses,
- **So that** battles resolve with tactical depth matching the original rulebook.
- **Acceptance Criteria:**
  - **Data-Driven Base Stats:** Base unit attack strengths, defense ratings, and terrain defensive bonuses are queried dynamically from `NAMES.TXT` (`@UNIT`, `@UNFORESTED`, `@FORESTED`, `@OTHER`) via [`GameData::getUnits()`](../src/colonize/include/colonize/GameData.h#L352) and [`GameData::getTerrain()`](../src/colonize/include/colonize/GameData.h#L320). `[DONE - CombatSystem::getBaseAttack, getBaseDefense]`
  - Attacker receives $+50\%$ surprise attack bonus in open wilderness. `[DONE - CombatSystem::calculateCombatOdds]`
  - Terrain defense bonuses: Forest $+50\%$, Hills $+100\%$, Mountains $+150\%$. `[DONE - CombatSystem::calculateCombatOdds]`
  - Fortifications: Stockade $+100\%$, Fort $+150\%$, Fortress $+200\%$. `[DONE - CombatSystem::calculateCombatOdds]`
  - Artillery: Severe penalties outside fortifications (-75%); $+100\%$ attack/defense bonus inside fortifications; $+75\%$ defense bonus inside fortified colonies against Indian raids (Manual p. 132). `[DONE - CombatSystem::calculateCombatOdds]`
  - Native Ambush Bonus: Natives receive terrain defense bonus attacking or defending in mountains, hills, forests against non-scout Europeans. `[DONE - CombatSystem::calculateCombatOdds]`
  - Colonial Forces Ambush Bonus: Colonial forces receive ambush bonus against King's regulars in countryside. `[DONE - CombatSystem::calculateCombatOdds]`
  - Fatigue Penalty: Attacking with $< 1$ MP reduces effective attack strength proportionally; triggers authentic `@HALF` ("Your Excellency, these men are tired...") confirmation dialog when Combat Analysis option is disabled. `[DONE - GameScreenDialogs]`
  - Combat Analysis option displays odds breakdown before confirming attack (dialog strings from `LABELS.TXT` lines 90–105). `[DONE - GameScreen::promptCombatAnalysisDialog]`
    - **Combat Analysis Graphical Dialog Specification (Ground-Truth Reverse-Engineered):**
      - **Geometry & Alignment:** Centered on 320x200 canvas with width $W = 214\text{px}$ ($X = 53$); height scales dynamically with modifier count: $H = 22 + 18 + (\max(\text{atkMods}, \text{defMods}) \times 16) + 10$ ($H = 66, Y = 67$ for 1 modifier).
      - **Frame & Texture:** Rendered using `WindowFrameRenderer::drawFramedBox` with `WOODTILE.SS` background texture and 4px drop shadow (`WindowFrameRenderer::drawShadow`).
      - **Header:** Centered title string `COMBAT ANALYSIS` (`LABELS.TXT` line 90) rendered in `PaletteIndex::TextGreen` (index 66) at $Y = \text{dialogY} + 6$.
      - **Attacker Column (Left):**
        - Unit sprite with nation badge rendered at $X = \text{dialogX} + 6, Y = \text{dialogY} + 22$ via `UnitRenderer::renderVirtual`.
        - Unit type name in `TextGreen` at $X = \text{dialogX} + 24, Y = \text{dialogY} + 26$.
        - Right-aligned base attack stat in `PaletteIndex::GoldEmphasis` (index 80) at $X = \text{dialogX} + 82, Y = \text{dialogY} + 26$.
        - Attacker modifier rows: text label in `TextGreen` at $X = \text{dialogX} + 24$, signed percentage (e.g. `+50%`) right-aligned in `GoldEmphasis` at $X = \text{dialogX} + 82$.
      - **Defender Column (Right):**
        - Unit sprite with nation badge rendered at $X = \text{dialogX} + 108, Y = \text{dialogY} + 22$.
        - Unit type name in `TextGreen` at $X = \text{dialogX} + 126, Y = \text{dialogY} + 26$.
        - Right-aligned base defense stat in `GoldEmphasis` at $X = \text{dialogX} + 186, Y = \text{dialogY} + 26$.
        - Defender modifier rows: 16x16 thumbnail visual icon at $X = \text{dialogX} + 108$ for `Terrain` (composite tile thumbnail rendered via `TileRenderer::renderTile`) and `Colony`/`Fortified` (`BUILDING.SS` sprite index 8 for Stockade, 9 for Fort, 10 for Fortress). Text label in `TextGreen` at $X = \text{dialogX} + 126$, signed percentage right-aligned in `GoldEmphasis` at $X = \text{dialogX} + 186$.
      - **Palette Colors Only:** Strictly palette-driven via `VICEROY.PAL` / `PaletteConstants.h` (`TextGreen`, `GoldEmphasis`, `Black`, `BrownHighlight`).
      - **User Controls:** Left-Click, Enter, Space, or 'A' confirms attack; Right-Click or Escape cancels combat engagement.
  - **Francis Drake Founding Father Trait:**
    - With Francis Drake in Continental Congress, all Privateer units receive a permanent $+50\%$ combat strength bonus (attack and defense increased from 8 to 12). `[DONE - CombatSystem::calculateCombatOdds]`

##### Story 6.2: Probabilistic Battle Resolution & Loss Cascade Hierarchy `[COMPLETED]`
- **As a** Player,
- **I want** combat outcomes to resolve probabilistically and defeated units to follow the authentic loss hierarchy,
- **So that** military units degrade realistically through attrition.
- **Acceptance Criteria:**
  - Outcome probability: $P(\text{Attacker Wins}) = \frac{\text{Effective Attack}}{\text{Effective Attack} + \text{Effective Defense}}$. `[DONE - CombatSystem::resolveCombat]`
  - **Loss Hierarchy:**
    - Dragoon $\to$ loses horses $\to$ Soldier. `[DONE - CombatSystem::resolveCombat]`
    - Soldier $\to$ loses muskets $\to$ unarmed Colonist. `[DONE - CombatSystem::resolveCombat]`
    - Unarmed colonist $\to$ captured as prisoner or slain. `[DONE - CombatSystem::resolveCombat]`
    - Artillery $\to$ Damaged Artillery $\to$ destroyed/captured. `[DONE - CombatSystem::resolveCombat]`
    - Ship $\to$ damaged and placed in nearest drydock (home country port or colonial drydock with `docks >= 2`). `[DONE - CombatSystem::resolveCombat]`
    - Privateer $\to$ sunk permanently. `[DONE - CombatSystem::resolveCombat]`
    - Wagon Train $\to$ captured by European victor (`@WAGONCAPTURE`) or plundered/destroyed by Indian war party (`@LOOTWAGONS`). `[DONE - CombatSystem::resolveCombat]`
    - Treasure Train $\to$ captured/plundered by victor (`@LOOTCAPTURE`). `[DONE - CombatSystem::resolveCombat]`
  - Battle consumes all remaining moves; unit cannot move further in that turn. `[DONE - CombatSystem::resolveCombat]`
  - **George Washington Founding Father Trait:**
    - With George Washington in Continental Congress, any non-veteran Soldier or Dragoon that wins a combat engagement is guaranteed ($100\%$ probability) to be promoted to Veteran Soldier or Veteran Dragoon without needing an academy or normal random chance. `[DONE - CombatSystem::resolveCombat]`

##### Story 6.3: Colony Sieges & Capturing Settlements `[COMPLETED]`
- **As a** Player,
- **I want** colonies attacked by enemy armies or Indian war parties to defend with their stationed garrison and militia,
- **So that** settlements can be defended or conquered.
- **Acceptance Criteria:**
  - Strongest defender automatically selected to absorb attack. `[DONE - CombatSystem::findStrongestDefender]`
  - Coastal forts and fortresses open fire upon enemy ships moving through adjacent sea squares! `[DONE - CombatSystem::checkCoastalFortBombardment, MovementSystem::executeMove & GameScreen move animation]`
    - Coastal Forts (stockade = 2, intrinsic base 8) and Fortresses (stockade = 3, intrinsic base 12) automatically bombard hostile naval vessels entering adjacent tiles ($\Delta x, \Delta y \in \{-1, 0, 1\}$).
    - Stationed artillery units inside the settlement boost battery strength (+4 for Fort, +6 for Fortress per non-damaged Artillery).
    - Entering fort's zone of patrol halts progress and expends all remaining movement points.
    - Authentic audio and dialog sequence: `@SHIPDAMAGE` / `@SHIPSUNK` on battery victory; `@FORTFIRE` on survival.
  - If all military defenders and colonists are defeated, colony is captured intact (`[DONE - CombatSystem::resolveColonyCapture]`):
    - Conquering unit marches into the settlement tile (`attacker->x = col.x`, `attacker->y = col.y`).
    - All warehouse commodities (`col.stock[16]`) remain intact and are claimed by the victor.
    - All colonists and workers (`col.population`, `col.occupation`, `col.profession`, `col.tiles`) swear allegiance to the conqueror and continue working in their roles.
    - Stationed friendly non-combat land units (such as Wagon Trains and loaded cargo) switch allegiance to the conqueror (`u->owner = conquerorNation`).
    - Plunders a proportional population share of the victim nation's treasury according to the ground-truth formula reverse-engineered from `VICEROY.EXE` (`0x5da20`–`0x5dab0`):
      $$\text{Plundered Gold} = \left\lfloor \frac{\text{Victim Treasury} \times \text{Captured Colony Population}}{\text{Victim Total Empire Population}} \right\rfloor$$
    - Displays authentic `@CAPTURED` dialog: `{%STRING0} march into {%STRING2}!  {%NUMBER0$} plundered!`.
  - **Native Raids & Colony Burning Policy (`@INDIANBURNCOLONY` & `@INDIANSURPRISE`):** `[DONE - CombatSystem::resolveCombat]`
    - Native American tribes never take ownership of European settlements.
    - If native braves defeat the last defender of a colony with population $\le 1$, the settlement is burned to the ground (`@INDIANBURNCOLONY`), removed from the map, surrounding territory cleared, and `ColonyBurning` sound effect played.
    - If colony population $> 1$, the settlement is raided (`@INDIANSURPRISE`), population is reduced by 1 colonist, and the colony remains under European control.
  - **Paul Revere Founding Father Trait:**
    - If a colony containing no armed military defenders is attacked, and at least 50 muskets are present in the colony's warehouse stock, an unarmed colonist inside the settlement automatically equips 50 muskets to defend as a Soldier (minuteman) during the combat engagement. `[DONE - CombatSystem::findStrongestDefender]`

##### Story 6.4: Naval Warfare & Privateer Commerce Raiding `[COMPLETED]`
- **As a** Player,
- **I want** warships to intercept enemy shipping on the high seas and Privateers to raid commerce without declaring war,
- **So that** naval warfare and merchant protection are viable strategies.
- **Acceptance Criteria:**
  - Armed ships possess a 1-square "zone of patrol" that slows or stops passing foreign vessels. `[DONE - CombatSystem::isBlockedByPatrolZone]`
  - Number in foreign ship orders box displays how many cargo holds currently contain cargo! `[DONE - MovementSystem & EntityRenderer]`
  - Privateers fly pirate flags; can attack and plunder foreign merchant ships without triggering diplomatic war. `[DONE - CombatSystem::canAttackWithoutWar & checkCombatIntent]`
    - Privateers maintain complete anonymity: sponsoring nation is never mentioned in `@CARGOCAPTURE`, `@SHIPSUNK`, `@SHIPDAMAGE`, `@FORTFIRE`, side panel titles, or map badges. `[DONE]`
  - Defeating a merchant ship plunders cargo into the victor's holds. `[DONE - CombatSystem::plunderShipCargo, transferSeizedCargo & GameScreen::promptPickCargoDialog]`
    - If target vessel carries more cargo than available empty holds on victorious human warship, modal `@PICKACARGO` ("Which cargo shall we capture?") allows player to pick which goods to seize.
    - If empty space $\ge$ cargo count or victor is AI, cargo is seized automatically (AI prioritizes highest value cargo).
    - Authentic `@CARGOCAPTURE` dialog (`{%STRING0} cargo of {%NUMBER0 %STRING1} captured by {%STRING2 %STRING3}!`) and `NavalCombat` sound effect.

##### Story 6.5: Mercenary Combined Arms Forces `[COMPLETED]`
- **As a** Player,
- **I want** foreign powers to offer mercenary forces when my treasury grows large (~5000 gold),
- **So that** I can buy veteran reinforcements in times of crisis.
- **Acceptance Criteria:**
  - When treasury reaches ~5000 gold, foreign envoy offers combined-arms mercenary package (veteran dragoons, soldiers, artillery) for a lump sum. `[DONE - CombatSystem::isEligibleForMercenaries, getMercenaryOffer]`
  - Periodically prompted during turn advance via authentic `@MERCENARIES` dialog with options to decline or pay the lump sum. `[DONE - TurnSystem::advanceTurn & GameScreen]`
  - Upon purchase, troops are delivered directly to the European docks and `@MERCS` confirms arrival. `[DONE - CombatSystem::executeMercenaryPurchase & GameScreen]`
  - Player can buy entire package or decline; cannot purchase piecemeal. `[DONE - CombatSystem::executeMercenaryPurchase]`

---

### Epic 7: Declaration of Independence & The Revolutionary War `[COMPLETED]`

**Objective:** Implement Sons of Liberty prerequisites for independence, the Declaration of Independence ceremony, King's Royal Expeditionary Force (REF) scaling and amphibious invasion, French intervention, victory/defeat scoring, and final celebration cinematics.

> [!NOTE]
> **Implementation Status: 100% COMPLETE & VERIFIED**
> - Core engine domain services, models, and screens implemented in [`GameState`](../src/viceroy/include/game/GameState.h), [`TurnSystem`](../src/viceroy/include/game/TurnSystem.h), [`CombatSystem`](../src/viceroy/include/game/CombatSystem.h), [`DeclarationSignatureScreen`](../src/viceroy/include/screens/DeclarationSignatureScreen.h), [`ClosingCelebrationScreen`](../src/viceroy/include/screens/ClosingCelebrationScreen.h), and [`GameScreenDialogs`](../src/viceroy/src/screens/GameScreenDialogs.cpp).
> - Fully verified by automated test suite [`tests/test_revolution_system.cpp`](../tests/test_revolution_system.cpp) (100% pass rate across all 8 sub-suites).

#### Stories

##### Story 7.1: Declaration of Independence & Continental Army Muster `[COMPLETED]`
- **As a** Player,
- **I want** to declare independence once overall Sons of Liberty sentiment reaches $\ge 50\%$,
- **So that** I can trigger the climactic War of Independence.
- **Acceptance Criteria:**
  - Sons of Liberty prerequisite check: Enabled when nationwide population-weighted SoL $\ge 50\%$ (`@DECLARE` confirmation); blocked if $< 50\%$ with `@TOOTORY` ("The Continental Congress has considered your proposal for a Declaration of Independence, but has rejected it..."). If already declared, prompts `@ALREADYREVOLUTION`. `[DONE - GameScreenDialogs]`
  - Triggers [`DeclarationSignatureScreen`](../src/viceroy/include/screens/DeclarationSignatureScreen.h) rendering `DECOIND.PIK`, animated calligraphic cursive player signature from `DEC-UPP*.SS` and `DEC-LOW*.SS` using palette index 255 transparent masking and coordinate ascent, followed by the signature flourish squiggle underline (`DEC-SQIG.SS`). `[DONE - DeclarationSignatureScreen]`
  - Upon signing:
    - Post-declaration sentiment surge, European home port closure, and transatlantic transit cut off. `[DONE - GameState & GameScreen]`
    - Units and ships on European docks or the high seas are seized by royal authorities with authentic dialogs (`@SEIZURELAND`, `@SEIZURESEA`). `[DONE - GameScreenDialogs]`
    - Wilderness tactical advice alert presented (`@AMBUSHHINT`). `[DONE - GameScreenDialogs]`
  - **Continental Army Muster:**
    - Veteran Soldiers and Dragoons muster into Continental Army (`ContinentalArmy` unit type 9) and Continental Cavalry (`ContinentalCavalry` unit type 7) based on local colony SoL % (Colonies $< 50\%$ SoL produce 0 muster troops; colonies $90\%-100\%$ muster all). `[DONE - CombatSystem & GameState]`

##### Story 7.2: King's Royal Expeditionary Force (REF) Scaling & Composition `[COMPLETED]`
- **As a** Player,
- **I want** the King's Royal Expeditionary Force to have scaled dynamically based on pre-revolution liberty bell production,
- **So that** greater political agitation produces a proportionally formidable royal invasion force.
- **Acceptance Criteria:**
  - Baseline REF force initialized per difficulty in `initializeNewGameHeader`:
    - Discoverer (0): 15 Regulars, 5 Cavalry, 2 Artillery, 2 Men-O'-War
    - Explorer (1): 17 Regulars, 6 Cavalry, 3 Artillery, 2 Men-O'-War
    - Conquistador (2): 21 Regulars, 9 Cavalry, 4 Artillery, 3 Men-O'-War
    - Governor (3): 25 Regulars, 11 Cavalry, 5 Artillery, 4 Men-O'-War
    - Viceroy (4): 31 Regulars, 14 Cavalry, 7 Artillery, 4 Men-O'-War `[DONE - GameState::initializeNewGameHeader]`
  - Pre-revolution liberty bell scaling: King buys +1 REF unit every 100 bells generated nationwide (`TurnSystem::advanceTurn`), queuing `@KINGBUY` alert. `[DONE - TurnSystem::advanceTurn]`
  - **Amphibious Invasion Landing Waves (`@INVASION`):** During revolution, King lands troops from `expeditionaryForce[4]` onto coastal landing sites near rebel colonies, disembarking Men-O'-War on coastal water and Regulars, Cavalry, Artillery on land with authentic `@INVASION` alert. `[DONE - TurnSystem::advanceTurn & GameScreen]`
  - Composition tracked dynamically in `GameState::getExpeditionaryForce()`. `[DONE - GameState]`

##### Story 7.3: Revolutionary Combat & Popular Support Bonus `[COMPLETED]`
- **As a** Player,
- **I want** revolutionary combat to reflect local Sons of Liberty popularity,
- **So that** rebel strongholds are easier to defend and harder for the King to hold.
- **Acceptance Criteria:**
  - **Royal vs. Rebel Unit Identification:** `isToryUnit` distinguishes King's regular troops, cavalry, artillery, and warships from continental/rebel forces sharing the European nation index. `[DONE - CombatSystem::isToryUnit]`
  - **Tory Uprisings (`@TORYUPRISING`):** Rebel colonies with low SoL ($\le 70\%$, high Tory presence) experience periodic uprisings where Parliament arms Tory Militia outside the settlement. `[DONE - TurnSystem::advanceTurn & GameScreen]`
  - **Combat Modifiers:**
    - When a colony is attacked or defended, rebel forces receive a **Popular Support bonus** equal to $+(\text{colony SoL \%})\%$; King's forces receive a **Tory Support bonus** equal to $+(\text{colony Tory \%})\%$. `[DONE - CombatSystem::calculateCombatOdds]`
    - King's forces receive a $+50\%$ **REF Bombardment bonus** when assaulting colonies. `[DONE - CombatSystem::calculateCombatOdds]`
    - Allied French forces receive a $+50\%$ **Allied Bombardment bonus** against Tory-occupied colonies. `[DONE - CombatSystem::calculateCombatOdds]`
  - **Promotions & Combat Loss Hierarchy:**
    - Victorious Veteran Soldiers harden into `ContinentalArmy` (UnitType 9, Strength 4, $+50\%$ terrain ambush bonus in forest/hills/mountains); Victorious Veteran Dragoons harden into `ContinentalCavalry` (UnitType 7, Strength 5, $+50\%$ terrain ambush bonus) with authentic `@CONTINENTAL` dialog. Non-veterans promote with George Washington or battle experience to Veteran with `@VETERAN`. `[DONE - CombatSystem::resolveCombat]`
    - Defeated Tory Regulars are annihilated/eliminated permanently (reducing the King's force count). Defeated Tory Cavalry demotes to Tory Regular. `[DONE - CombatSystem::resolveCombat]`
  - In colonies occupied by the King's troops, liberty bells increase Tory sentiment instead of rebel sentiment. `[DONE - TurnSystem::advanceTurn]`

##### Story 7.4: Trade During Rebellion & Smuggling `[COMPLETED]`
- **As a** Player,
- **I want** Custom Houses to maintain trade with foreign ports during the Revolution,
- **So that** I can fund the war effort.
- **Acceptance Criteria:**
  - Custom Houses execute automated turn exports in `TurnSystem::advanceTurn` for selected commodities in `col.customHouse` bitmask (`stock >= 100`, exports `stock - 50` retaining 50 tons) at European bid price `max(0, euroPrice - 1)`, bypassing parliamentary boycotts. `[DONE - TurnSystem::advanceTurn]`
  - During the War of Independence, Custom House sales incur **0% Royal tax** (`Net = Gross`). `[DONE - TurnSystem::advanceTurn]`
  - Direct colonial trade with foreign European colonies remains possible (with Jan de Witt). `[DONE - CombatSystem & TradeSystem]`

##### Story 7.5: French Foreign Intervention Alliance `[COMPLETED]`
- **As a** Player,
- **I want** to summon the French Expeditionary Force by accumulating post-declaration liberty bells,
- **So that** foreign allies aid in expelling the King's army.
- **Acceptance Criteria:**
  - Post-declaration bells threshold: $100 \times (\text{difficulty} + 1)$ accumulated in `GameState::getPostDeclarationBells()`. `[DONE - GameState & TurnSystem]`
  - Alert `@CONSIDER` queued when reaching 75% of requirement. `[DONE - TurnSystem::advanceTurn]`
  - Reaching milestone triggers `@INTERVENTION` followed by `@INTERVENE`, pushes `WoodcutScreen(WoodcutEvent::ForeignIntervention)`, and spawns French naval fleet (2 Men-O'-War, 2 Continental Army, 2 Continental Cavalry) at primary coastal port. `[DONE - TurnSystem::advanceTurn & GameScreenDialogs]`
  - Grants French allied bombardment bonus against Tory colonies. `[DONE - CombatSystem::calculateCombatOdds]`
  - **Bells produced after foreign intervention score +1 point each at end of game!** `[DONE - GameState::calculateFinalScore]`

##### Story 7.6: Victory, Defeat & Scoring Formula `[COMPLETED]`
- **As a** Player,
- **I want** victory or defeat to be evaluated accurately according to the manual's conditions,
- **So that** the endgame resolves decisively.
- **Acceptance Criteria:**
  - **Winning Condition:** Evaluated in `TurnSystem::advanceTurn`: 0 occupied colonies AND 0 REF ground units remaining in the New World. Triggers `@WINNING`, pushes [`ClosingCelebrationScreen`](../src/viceroy/include/screens/ClosingCelebrationScreen.h), displays `@EXPLOITS` (rating percentage and historical epitaph title from `@SCORE`), followed by `@SCORED` choice. `[DONE - TurnSystem::advanceTurn & GameScreenDialogs]`
  - **Losing Conditions:**
    1. REF controls all coastal ports (`@LOSING1`);
    2. REF controls all colonies (`@LOSING2`);
    3. REF controls colonies containing $\ge 90\%$ total population (`@LOSING3`). Preceded by warning alerts `@WARN1`..`@WARN3`. `[DONE - TurnSystem::advanceTurn & GameScreenDialogs]`
  - **Score Formula (`GameState::calculateFinalScore`):**
    - $+1$ per petty criminal or indentured servant.
    - $+2$ per free colonist.
    - $+4$ per specialist or master colonist.
    - $+5$ per Founding Father in Congress.
    - $+1$ per 1,000 gold in treasury.
    - $+1$ per point of nationwide rebel sentiment %.
    - **Indian Destruction Penalty:** $-( \text{difficulty} + 1)$ for each native settlement destroyed!
    - **Revolution Bonus:** Double score ($\times 2.0$) upon achieving independence.
    - **Post-Intervention Bells:** $+1$ point each.
    - **Early declaration bonus:** $+2$ points per year declared before 1780.
    - **Difficulty Multiplier:** Discoverer $1.0\times$, Explorer $1.25\times$, Conquistador $1.5\times$, Governor $1.75\times$, Viceroy $2.0\times$. `[DONE - GameState::calculateFinalScore]`
  - **Historical Rank Assignment (`GameState::calculateEpitaphRank`):** Maps score to the 24 historical ranks in `@SCORE` (from George Washington down to Benedict Arnold). `[DONE - GameState::calculateEpitaphRank]`

---

### Epic 8: Artificial Intelligence (AI) Engines (European & Native) `[COMPLETED]`

**Objective:** Implement MS-DOS-faithful, modular autonomous decision engines, colony site evaluation heuristics, 22-step building priority queues, Europe/naval logistics, swappable leader/tribal personalities, REF amphibious invasion, diplomatic stance evaluators, and native tribal AI with complete user-facing dialog integration (`src/viceroy/include/game/ai/`, `src/viceroy/src/game/ai/`, see [AI Engines & Diplomacy Specification](ai-engines-specification.md)).

#### Stories

##### Story 8.1: AI Turn Manager & Turn Sequence `[COMPLETED]`
- **As a** Developer,
- **I want** turns to sequence according to the manual's exact order,
- **So that** player and AI turns resolve faithfully.
- **Acceptance Criteria:**
  - **Turn Order:** Natives execute first (`executeNativeTurn`), followed by active AI European powers in slot order (`0..3`: England, France, Spain, Netherlands via `executeEuropeanTurn`), and the King's Royal Expeditionary Force (`executeREFTurn` during Revolution). `[DONE - AITurnManager & ClassicEuropeanController]`
  - Within each European AI turn, executes the 5-stage pipeline: Europe economy & fleet logistics $\to$ Colony Governor (`ClassicColonyGovernor`) $\to$ Continental Congress nomination $\to$ Strategic Blackboard & AI-vs-AI diplomacy (`AIBlackboard` & `ClassicDiplomacyStrategy`) $\to$ two-pass `AI1..AI19` unit execution (`ClassicUnitTactics`, with `> 20` step loop guard). `[DONE - ClassicEuropeanController & ClassicUnitTactics]`

##### Story 8.2: European AI Colony Site Evaluation & Settlement Expansion `[COMPLETED]`
- **As a** Developer,
- **I want** AI Pioneers and Colonists to evaluate map tiles using the MS-DOS site evaluation heuristic and found colonies,
- **So that** rival European empires expand across the map intelligently.
- **Acceptance Criteria:**
  - Excludes water tiles, Mountains, occupied villages/colonies, and tiles within colony spacing bounds (`>= 2` from European colonies / `personality.getProfile().colonySpacingMin`, `> 1` from Native villages). `[DONE - ClassicSiteEvaluator::evaluateColonySite]`
  - Scores center and $3\times 3$ yields (`Colony::calculateCenterTileYield` and `calculatePotentialWorkedTileYield` from `GameData` weights for Food, Fish, cash crops, Lumber/Ore, and prime resources), adds early coastal port bias (`+45` when lacking a coastal port), and applies leader personality adjustments. `[DONE - ClassicSiteEvaluator::findBestColonySite]`
  - Reconciles Indian land claims upon founding (including Peter Minuit waiver checks). `[DONE - ClassicSiteEvaluator & ClassicUnitTactics]`

##### Story 8.3: European AI Colony Construction & Production Priorities `[COMPLETED]`
- **As a** Developer,
- **I want** AI colonies to manage citizens, construct buildings, and equip defenders according to classic Colonization priorities,
- **So that** computer settlements grow economically and militarily.
- **Acceptance Criteria:**
  - Rebalances citizens each turn (`reassignCitizens`) to sustain net Food $\ge 0$, match indoor specialists, supply Lumber/Tools for active construction, maximize cash crop + factory output, and generate Liberty Bells/Crosses. `[DONE - ClassicColonyGovernor::reassignCitizens]`
  - Evaluates the 22-step DOS construction priority chain (`selectNextBuildingProject`) weighted by personality (`getBuildingPriorityWeight`), covering fortifications (`Stockade`/`Fort`/`Fortress`), `Carpenter's Shop`/`Lumber Mill`, `Docks`/`Drydock`/`Shipyard`, `Armory`/`Magazine`/`Arsenal`, `Warehouse`, `Stables`, workshops/factories, `Custom House`, `Printing Press`/`Newspaper`, education (`Schoolhouse`/`College`/`University`), `Church`/`Cathedral`, and field units (`WagonTrain`/`Artillery`/Ships). `[DONE - ClassicColonyGovernor::selectNextBuildingProject]`
  - Executes threat-aware rush-buying (`considerRushBuy`) and in-colony musket/horse/tool equipping (`considerLocalEquipping`) without stealing human unit focus. `[DONE - ClassicColonyGovernor]`

##### Story 8.4: European AI Diplomatic Stance & War Decisions `[COMPLETED]`
- **As a** Developer,
- **I want** European AI leaders to evaluate diplomatic relationships, war willingness, and interactive audiences using leader traits and Founding Fathers,
- **So that** alliances and colonial wars evolve dynamically.
- **Acceptance Criteria:**
  - Evaluates military power ratio willingness (`isWillingToFight`) from active combat units (`info->canAttack`), existing wars, leader `aggressive` trait ($A_{\text{lead}} \in \{-1, 0, +1\}$), and personality war threshold offset, running periodic AI-vs-AI diplomacy (`@SIGNTREATY`, `@CANCELPEACE`, `@DECLAREWAR`) every 3 turns. `[DONE - ClassicDiplomacyStrategy::sumNationStrength & evaluateInterAITick]`
  - Executes full human audience state machine (`@HELLOFIRST`/`@HELLOAHOY`/`@HELLOUSA`, sequential grievances `@APOSTATES`/`@HEATHEN`/`@PIRACY`/`@SIEGES`/`@TRIBUTE`/`@WANTSTUFF`, treaty/peace offers, troop withdrawal demands, `@GIFTS` extortion, and mercenary alliances `@SMITEINDIANS`/`@SMITEEUROPE`) plus Scout foreign colony infiltration & capture (`@SCOUTCOLONY`, `@LOSTOURSCOUTS`). `[DONE - ClassicDiplomacyStrategy]`
  - **Benjamin Franklin Founding Father Trait:** Suppresses hostile tribute/siege/piracy demands (`hasFoundingFather(..., BenjaminFranklin)`), prevents King's European Wars (`@KINGWAR`) from forcing New World conflict, halves treaty cooldowns and mercenary costs, and ensures foreign powers accept peace negotiations. `[DONE - ClassicDiplomacyStrategy]`

##### Story 8.5: Native American Tribal Behavior & Raiding State Machine `[COMPLETED]`
- **As a** Developer,
- **I want** Indian tribes to track European encroachment and dispatch war parties when alarm peaks,
- **So that** indigenous nations respond logically to colonial expansion.
- **Acceptance Criteria:**
  - Drives per-village alarm calculation (`calculateVillageAlarm`), mission calming (`Las Casas` / `Sepulveda`), threat escalation ($\pm 8$ cascade into `IndianRelationsData::aggr`), tribal horse breeding (`horsePool`), and brave spawning/mounting/arming (`Brave` $\to$ `ArmedBrave` $\to$ `MountedBrave` $\to$ `MountedWarrior`). `[DONE - ClassicNativeController & NativeSystem]`
  - Evaluates the 9-direction Brave utility table (`dir 0..7` movement + `dir 8` fortify/self-upgrade), peaceful colony/wagon visits (`@INDIANGIVEFOOD`, `@INDIANBEGFOOD`, `@INDIANGIVESTUFF`, `@INDIANSCONVERT`, `@INDIANCOMMENT`, `@INDIANWAGONS`), and hostile raids (`@RAIDNOTHING`, `@RAIDSTORES`, `@RAIDBURN`, `@RAIDSHIP`, `@RAIDGOLD`, `@RAIDSCALP`, `@RAIDWREAK`, `@INDIANSURPRISE`). `[DONE - ClassicNativeController]`
  - Implements Tory-Indian War Council during Revolution (`@INDIANGRUDGE`, `@INDIANBURN`), Chieftain first-contact/audiences, and last-village extinction notifications (`@EXTINCT`). `[DONE - ClassicNativeController]`

---

### Epic 9: Game Turn Lifecycle, Event Engine & Cutscenes `[COMPLETED]`

**Objective:** Implement the turn progression pipeline, season toggling, calendar progression, event flag management, woodcut cinematic screens (`WoodcutScreen`), and turn-start notification dialogs.

**Implemented Components:**
- [`TurnSystem`](../src/viceroy/include/game/TurnSystem.h) (`src/viceroy/src/game/TurnSystem.cpp`): Stateless engine executing calendar progression, colony production deltas, building completions, food growth, starvation, cargo spoilage, woodcut milestones, and game over limit evaluations.
- [`WoodcutScreen`](../src/viceroy/include/screens/WoodcutScreen.h) (`src/viceroy/src/screens/WoodcutScreen.cpp`): Modal overlay screen displaying `WOODFRAM.SS` 274×170 decorative wooden frame directly over the overworld map, 192×115 woodcut illustrations (`WDCUT01.SS`–`WDCUT13.SS`) seated in the frame cutout, dynamic titles from `WOODCUT.TXT` `@WOODCUT`, narrative headers, and audio fanfare sequences.
- [`GameScreen`](../src/viceroy/include/screens/GameScreen.h): Turn alert queueing, sequential turn-start tile-by-tile animations for human `GoTo` and `Trade Route` units (`processNextAutoMoveUnit`), auto camera centering on affected colonies/moving units, Spacebar `No Orders` skip (`UnitActionSystem::skipUnit`) vs. `W` Wait (`ActionId::WaitForNextUnit`), auto end-turn when `GameOptions::endOfTurn` is OFF and movable units were present, and flashing `"End of Turn"` right-sidebar pause (`LABELS.TXT @MISC` index `2`) when `GameOptions::endOfTurn` is ON or a turn begins with zero movable units (advanced via `Space`, `Enter` when not on a friendly colony, or clicking the sidebar info area).
- [`turn_tests`](../tests/test_turn_system.cpp): Comprehensive suite verifying 1492–1600 annual turns, 1600+ seasonal turns, colony growth/starvation alerts, woodcut milestone triggers, Spacebar skip vs. `W` Wait, `End of Turn` option pausing/advancing, and auto-end-turn cycling.

#### Stories

##### Story 9.1: Turn Lifecycle Orchestrator & Calendar Engine `[COMPLETED]`
- **As a** Player,
- **I want** the game calendar to progress turns smoothly through the 1492–1600 annual phase and 1600–1850 seasonal phase,
- **So that** historical time progresses correctly.
- **Acceptance Criteria & Implementation Status:**
  - Phase 1 (1492–1600): 1 turn = 1 year (108 turns, `autumn = 0`). `[DONE - TurnSystem::advanceCalendar]`
  - Phase 2 (1600–1850): 2 turns per year (Spring $\to$ Autumn; year advances when transitioning Autumn $\to$ Spring). `[DONE - TurnSystem::advanceCalendar]`
  - Normal cutoff: 1800 (turn 508); Extension limit during revolution: 1850 (turn 608). `[DONE - TurnSystem::isGameOver]`
  - Automated turn termination & `End of Turn` option (`GameOptions::endOfTurn`): When `endOfTurn` is OFF (`0`, default) and the player had at least one movable unit during the turn, turns auto-end after the last movable unit exhausts its moves or receives an order/skip. When `endOfTurn` is ON (`1`), or when a turn starts with zero movable units, `GameScreen` pauses (`activeUnit = -1`, `_awaitingEndOfTurn = true`) and flashes `"End of Turn"` (`LABELS.TXT @MISC` index `2`) in `SidePanelWidget` (`PaletteIndex::White` / `PaletteIndex::Black` synchronized with `isSelectionBlinkVisible()`); pressing `Space`, pressing `Enter` (when the selected tile does not contain a friendly colony), or clicking the sidebar info area below the minimap advances to the next turn. `[DONE - GameScreen::focusNextMovableUnit & SidePanelWidget]`
  - Keyboard shortcut: Overworld shortcut key `"e"` / `"E"` opens the Europe screen (`~European Status` from `MENU.TXT`). `[DONE - GameScreen::handleEvent SDLK_e -> ActionId::OpenEuropeScreen]`

##### Story 9.2: Turn-Start Notification & Alert Queue `[COMPLETED]`
- **As a** Player,
- **I want** important colony events and global news presented in a turn-start modal dialog queue,
- **So that** I am immediately informed of critical economic and military developments.
- **Acceptance Criteria & Implementation Status:**
  - Sequential alerts for: building completion (`@BUILT`), immigrant arrivals (`@NEWCOLONIST`), warehouse capacity exceeded/cargo spoilage (`@SPOIL1`), starvation (`@STARVE1`), vanished colonies (`@VANISH`), and pioneer forest clearing (`@CLEARCUT`). `[DONE - TurnSystem::advanceTurn]`
  - Sequential modal alert presentation with placeholder interpolation (`%STRING0`, `%STRING1`, `%NUMBER0`). `[DONE - GameScreen::processNextTurnAlert]`
  - Centering map viewport on affected colony or unit coordinates upon alert activation. `[DONE - GameScreen::processNextTurnAlert]`

##### Story 9.3: Woodcut Event Engine (`WoodcutScreen`) `[COMPLETED]`
- **As a** Player,
- **I want** historical milestones to display the classic full-screen woodcut illustrations with authentic descriptions,
- **So that** major achievements feel momentous.
- **Acceptance Criteria & Implementation Status:**
  - Woodcut events supported from `WOODCUT.TXT` / `WOODCUT.SS`: First Colony (`BuildingAColony`), Fountain of Youth (`FountainOfYouth`), Pacific Ocean (`PacificOcean`), Meeting Natives (`MeetingTheNatives`), Meeting Europeans (`MeetingFellowEuropeans`), Aztec/Inca Discovery. `[DONE - WoodcutScreen]`
  - Rendered as a modal overlay on the overworld map via `ScreenManager` and `Screen::isOverlay()`, displaying the `WOODFRAM.SS` 274x170 decorative wooden frame with drop shadow, woodcut illustration (`WDCUT01.SS` through `WDCUT13.SS`) seated in the frame cutout at $(40, 24)$, dynamic 3-slice golden brass nameplate plaque (`NAMEPLAT.SS`) positioned on the lower wooden border at $(160 - W/2, 162)$, uppercase event title engraved using authentic Roman font `FONT-NP.FF` (`FontType::NoPalette`), and milestone fanfare MIDI via `SoundManager`. `[DONE - WoodcutScreen::render & onEnter]`
  - Pacific Ocean discovery milestone (`WoodcutEvent::PacificOcean`) triggers strictly once for the human player (`PlayerControl::Human`, `actingNation == humanNation`) when a human unit reveals or stands adjacent to a Pacific water tile via `TurnSystem::checkMapExploreMilestonesWithContacts` / `TurnSystem::isPacificOceanTile` (checking authentic MS-DOS Layer 1 bit `0x20`, with a western-edge contiguity fallback that excludes eastern-half all-water rows and Atlantic sea lanes), never during AI turns or end-of-turn map scans. `[DONE - TurnSystem::isPacificOceanTile]`

---

### Epic 10: In-Game Reports, Advisers & Colonizopedia `[COMPLETED]`

**Objective:** Implement the full suite of 10 interactive adviser screens (`F1` through `F10`) and the hyperlinked Colonizopedia encyclopedia system.

#### Stories

##### Story 10.1: Full Suite of 10 Interactive Adviser Screens `[COMPLETED]`
- **As a** Player,
- **I want** interactive reports for all 10 in-game advisers,
- **So that** I have full strategic oversight of my colonial empire.
- **Acceptance Criteria & Implementation Details:**
  - **Asset-Driven Text & Headers:** All report titles, table column headers, status labels, and button prompts are loaded dynamically from `LABELS.TXT`, `GAME.TXT`, and `NAMES.TXT` via [`GameData::getLabels()`](../src/colonize/include/colonize/GameData.h#L387) and [`GameData::getGameText()`](../src/colonize/include/colonize/GameData.h#L386) with zero hardcoded string literals. `[DONE - Screen::getLabel]`
  - **F1 Terrain Information (`TerrainInfoScreen`):** Acts as the Colonizopedia page for the current selected tile / unit tile over `WOODPANL.PIK`: tile preview box at $(16, 32, 54, 54)$, harvest yields by profession (Farmer, Planters, Fur Trapper, Lumberjack, Ore Miner with $+1/+2/+3$ river/road/plow bonuses and $\times 2$ expert multipliers), movement cost, defense or ambush bonus percentage, uppercase terrain name, historical description from `PEDIA.TXT`, and transformation/clearing notes. Deep-links directly to Colonizopedia Terrain article via `F1`. `[DONE - TerrainInfoScreen]`
  - **F2 Religious Adviser (`ReligiousAdviserScreen`):** Over `REPORT2.PIK`: displays total crosses generated across the player's empire as an authentic row of Cross icons (`ICONS.SS` sprite 56) across the upper region, national cross accumulation, religious status, and OK button at $\{286, 184, 30, 14\}$ with click-to-zoom navigation callback. `[DONE - ReligiousAdviserScreen]`
  - **F3 Continental Congress `[COMPLETED]`:** Multi-screen report and assembly chamber over `REPORT3.PIK` and `CCBKGD.PIK`, candidate options, liberty bell progress, rebel/tory sentiment, and Founding Father Z-index compositing. (Implemented in Story 4.5 via `CongressScreen`, bound to `F3` hotkey and `REPORTS/F3 Continental Congress` menu action). `[DONE - CongressScreen]`
  - **F4 Labor Adviser `[COMPLETED]`:** Full census of all player colonists across 26 professions over `REPORT4.PIK`:
    - Authentic 3-column layout ($105\text{px}$ separation: $x = 14, 119, 224$), $18\text{px}$ row height from $y = 26 \dots 170$.
    - Text titles in `BrightYellow` (146), count numbers centered below in `LightBeige` (144), citizen sprites via `EntityRenderer::getCitizenSpriteIndex(prof)`.
    - Zero hardcoded text: Title `LABOR ADVISER REPORT` (`LABELS.TXT @MISC 49`), `(Click on item to zoom)` (`@MISC 56`), `OK` (`@MISC 46`), and profession titles from `NAMES.TXT @JOB expertTitle`.
    - Interactive zoom-to-location dialog displaying colonist locations (`In Colonies`, `On Mapboard`, `Off Mapboard (Europe)`) with deep-link navigation to open the colony or focus the world map unit.
    - Bound to `F4` hotkey and `REPORTS/F4 Labor Adviser` menu item. `[DONE - LaborAdviserScreen]`
  - **F5 Economic Adviser (`EconomicAdviserScreen`):** Authentic 2-page system over `REPORT5.PIK` with red grid lines (`PaletteIndex::DarkRed` 117):
    - *Page 1 (European Trade):* 16 commodity rows listing Tons, Gold, Bid Price, and Ask Price. Boycotted goods are highlighted in `DeficitRed`.
    - *Page 2 (Cargo in Port):* Colony warehouse inventory matrix with colonies as rows and 16 commodity icons (`ICONS.SS` 22..37) as column headers. Clicking or pressing Space/Arrow keys toggles pages. `[DONE - EconomicAdviserScreen]`
  - **F6 Colony Adviser (`ColonyAdviserScreen`):** Authentic 2-page system over `REPORT6.PIK`:
    - *Page 1 (Military Garrisons):* Stationed military units (Soldiers, Dragoons, Artillery, Cavalry) with national flags and 'F' fortification letters beside each colony name, population count, and colony tier sprite (`ICONS.SS` 0..3).
    - *Page 2 (Sons of Liberty):* Rebel sentiment flag (`ICONS.SS` 130), SoL %, Press/Newspaper name, liberty bells per turn with bell icon (`ICONS.SS` 62), and assigned Town Hall citizen worker sprites. Click-to-zoom opens the target colony. `[DONE - ColonyAdviserScreen]`
  - **F7 Naval Adviser (`NavalAdviserScreen`):** Over `REPORT7.PIK` with 7-ship pagination and red grid lines (`PaletteIndex::DarkRed`): Ship column (national flag + ship icon + name), Cargo column (side-by-side cargo hold sprites), Location coordinates/colony/port, and Destination. Click-to-zoom centers unit or opens Europe. `[DONE - NavalAdviserScreen]`
  - **F8 Foreign Affairs Adviser (`ForeignAffairsScreen`):** Over `REPORT8.PIK`: 4 European nation blocks separated by dark red grid lines displaying explorer/leader name, colonies, average colony population, total population, military power score, naval power score, merchant marine count, foreign diplomatic relations (Peace/War), and Rebel/Tory colonist breakdown. `[DONE - ForeignAffairsScreen]`
  - **F9 Indian Adviser (`IndianAdviserScreen`):** Over `REPORT1.PIK`: 8 native tribes with authentic chieftain mood face sprites (`ICONS.SS` 113–117), settlement counts with type names (Cities, Villages, Camps), active missions count, horse herds (and muskets), and right-aligned tech levels (Civilized, Agrarian, Semi-Nomadic). `[DONE - IndianAdviserScreen]`
  - **F10 Colonization Score (`ScoreScreen`):** Authentic in-game score report over `WOODPAN2.PIK`:
    - Header: Discoverer/leader, nationality, season, and year.
    - Citizens: Point bonus and dense horizontal sequence of citizen sprites (`ICONS.SS` 81..107) for every colonist in all player colonies and land units.
    - Continental Congress: Point bonus and 4-column layout of Founding Fathers in green text.
    - Treasury, Rebel Sentiment, Total Score breakdown, and bottom score progress bar inside a recessed track. `[DONE - ScoreScreen]`

##### Story 10.2: Interactive Colonizopedia `[COMPLETED]`
- **As a** Player,
- **I want** a fully browsable in-game Colonizopedia covering Terrain, Units, Professions, Buildings, Cargo, and Founding Fathers,
- **So that** I can reference complete game mechanics at any time.
- **Acceptance Criteria & Implementation Details:**
  - **Parsed directly from `PEDIA.TXT`:** Text formatting parser extracts sections (`@TERRAIN*`, `@UNIT*`, `@JOB*`, `@BUILDING*`, `@CARGO*`, `@FATHER*`, `@CONCEPT*`) with font styles and tags. `[DONE - GameData::getPedia]`
  - **Interactive 3-Mode Architecture (`ColonizopediaScreen`):**
    - *Main Categories:* 7 categories from `@PEDIA` (Cargo, Units, Terrain, Skills, Buildings, Founding Fathers, Concepts) rendered over `PEDIA.PIK`.
    - *Topic List:* Paginated 12-topic grid with category icons, title strings from game data, and Next/Previous navigation.
    - *Article Viewer:* Top header banner, left-hand illustrative sprite (`ICONS.SS`, `BUILDING.SS`, `TERRAIN.SS`, or `CC-*.SS`), parsed word-wrapped text with special game rules, formulas, and escape back-stacking to previous level. `[DONE - ColonizopediaScreen]`
  - **Deep-Linking Support:** Constructible with category and topic index for context-sensitive help from other screens (e.g. F1 key on TerrainInfoScreen). `[DONE - ColonizopediaScreen constructor]`

---

### Epic 11: Trade Routes, Automated Logistics & Caravans `[COMPLETED]`

**Objective:** Implement the trade route configuration system, automated wagon train and ship trade orders, Custom House automated selling, and mapboard transport logistics.

#### Stories

##### Story 11.1: Trade Route Configuration Dialogs & Automated Execution `[COMPLETED]`
- **As a** Player,
- **I want** to create, edit, and assign automated trade routes for Wagon Trains and Merchant Ships,
- **So that** I can automate domestic supply lines.
- **Acceptance Criteria:**
  - Up to 12 national trade routes (`MAX_TRADE_ROUTES`) with land (`type = 0`) vs sea (`type = 1`), up to 4 stops (including `TRADE_ROUTE_DEST_EUROPE = 999`), up to 6 unload cargoes, and up to 6 load cargoes per stop (`SaveGame.h`, `TradeRouteSystem`). `[DONE - TradeRouteSystem]`
  - `TRADE` menu Creation (`@TRADEMANY`, `@TRADESTART`, `@TRADETYPE`, `@TRADENAME`, `@TRADENAMES`), Edit (`@TRADENONE`, `@TRADESELECT`), and Deletion (`@TRADEDELETE`, `@SUREDELETE`) workflows, launching the 320×200 interactive `EditTradeRouteScreen` (`PaletteIndex::TradeRouteBg`, `LABELS.TXT @ROUTE`, `@CARGOUNLOAD`, `@CARGOLOAD`, paginated destinations). `[DONE - GameScreenDialogs & EditTradeRouteScreen]`
  - `ORDERS -> Begin Trade Route` (`T` -> `@TRADENONE`/`@TRADENONE2`/`@TRADESELECT` -> `@SAILPORT`/`@TRAVELPLACE`) assigns transport units via `UnitData` profession nibbles (`kOrderTradeRoute`), displaying `"Trade Route (N)"` in `SidePanelWidget` and `"N (Destination)"` in `NavalAdviserScreen`. `[DONE - GameScreenDialogs, SidePanelWidget & NavalAdviserScreen]`
  - Automated execution in `TradeRouteSystem::advanceTradeRouteUnits` handles inland Wagon Train pathfinding, partial-hold top-ups, coastal Europe voyages preserving `kOrderTradeRoute` across transatlantic transit, European boycott skipping (*Jakob Fugger* exempt), `@ROUTELOOP` single-port cancellation, `@EUROPENOTLEAVE` Revolution block, and colony-removal cleanup (`TradeRouteSystem::onColonyRemoved`). `[DONE - TradeRouteSystem & TurnSystem]`
  - Full Logistics Pass: Wagon Train colony cap (`@NOMOREWAGONS`), warehouse cargo-ready reports (`@CARGOREADY0..2` gated by `reportNewCargosAvailable`), multi-commodity spoilage alerts (`@SPOIL1..4`), Europe Sell-All boycott summary (`@SOMEBOYCOTT` in `EuropeScreen::sellAllCargo`), `@OVERBOARD` (`O`), and mapboard `L` / `U` (`autoLoadBestCargoAtColony` / `findBestHoldToUnloadAtColony` with `@WAREHOUSEFULL` guard). `[DONE - TurnSystem, EuropeScreen & GameScreenDialogs]`

##### Story 11.2: Custom House Automated Sales `[COMPLETED]`
- **As a** Player,
- **I want** colonies with a Custom House to automatically export surplus cargo to Europe without requiring transport ships,
- **So that** late-game manufacturing generates steady treasury income.
- **Acceptance Criteria:**
  - Requires *Peter Stuyvesant* to construct (`Colony::getAvailableConstructionProjects`). `[DONE - Colony]`
  - Colony founding initializes `col.customHouse = CUSTOM_HOUSE_DEFAULT_MASK` (`0x1ED6`), and `@CUSTOM` (`compactOptionSpacing = true`, `keepOpen(true)`) configures all 16 commodity toggles while `ColonyWarehouseWidget` renders checked commodities in `PaletteIndex::SelectionGreen`. `[DONE - UnitActionSystem, ColonyScreen & ColonyWarehouseWidget]`
  - Runs **before** turn spoilage in `TurnSystem::advanceTurn`: when checked commodity stock $\ge 100$ tons, exports $\text{stock} - 50$ (always retaining $50$ tons) at European bid price $\max(0, \text{euroPrice} - 1)$ minus Royal tax ($0\%$ tax during Revolution), **bypassing** parliamentary boycotts, updating `trade.gold` and market drift (`200` / `400` Dutch), and queueing top-bar status banner notifications (`@MISC`/`@CMESSAGE`). `[DONE - TurnSystem & GameScreen]`
  - Unchecked commodities exceeding warehouse capacity continue to spoil via `@SPOIL1..4` even when a Custom House is built. `[DONE - TurnSystem::advanceTurn]`

---

### Epic 12: 1:1 DOS Playthrough Parity, Persistence, Settings & Polish `[COMPLETED]`

**Objective:** Complete all remaining 1:1 MS-DOS *Colonization* campaign, endgame, Royal Audience, menu/command, option-enforcement, persistence, woodcut, combat animation, and audio integration requirements so a full campaign can be played cleanly from 1492 to victory, defeat, or retirement.

#### Stories

##### Story 12.1: Complete Save/Load State Integrity, Save Slot UI & Dynamic Map Sizing `[COMPLETED]`
- **As a** Developer and Player,
- **I want** all dynamic gameplay states (including dynamic map dimensions `mapSizeX x mapSizeY`, authentic `holdsOccupied` / overloaded `cargoHold[2..5]`, `GameOptions` Revolution flags, and `TailData`/`StuffData`) to serialize and deserialize with 100% byte-for-byte identity on unmodified MS-DOS `.SAV` files and full `@SAVEGAME`/`@SAVEGOOD`/`@SAVEERROR` slot dialogs,
- **So that** DOS and Viceroy campaigns can be saved, resumed, and scaled to larger maps with zero data corruption.
- **Acceptance Criteria:**
  - 10 save slots (`COLONY00.SAV`–`COLONY09.SAV`) enumerated for both Load and Save dialogs (`LABELS.TXT @MISC` `"None"` for empty slots; `@SAVEGAME`, `@SAVEGOOD`, `@SAVEERROR` from `GAME.TXT`), with `GameState::refreshDosSummaryTables()` invoked only when `_dosStatsDirty == true`. `[DONE - SaveGameLoader & GameScreenDialogs]`
  - Byte-for-byte identical DOS `.SAV` round-trip verified across real `COLONY00.SAV`–`COLONY09.SAV` assets, plus `120x150` dynamic map save/load/viewport verification in `tests/`. `[DONE - SaveGame, GameState & test_save_game_loader]`

##### Story 12.2: Optional Classic Limits Enforcement (`@TOOMANYUNITS` / `@TOOMANYCOLONIES`) & Hardcoded Engine Flag `[COMPLETED]`
- **As a** Player,
- **I want** classic DOS limits (300 units, 100 colonies) to be optionally enforced via an engine configuration flag,
- **So that** I can either play with authentic DOS caps or allow expanded campaigns without modifying base `GAME.TXT` before Epic 14's extension framework.
- **Acceptance Criteria:**
  - Classic DOS limits (300 units and 100 colonies via `GameState::getMaxUnits()` and `GameState::getMaxColonies()`) are enforced across all human and AI creation paths (`EuropeScreen` recruit/train/purchase, colony food growth, equipping colonists outside a colony, Wagon/Artillery/Ship construction, mercenary purchases, and colony founding, presenting `@TOOMANYUNITS` / `@TOOMANYCOLONIES`) **only when** the classic-limits enforcement flag is enabled; when disabled, unit and colony counts are unlimited. `[DONE - GameState::canCreateUnit / canCreateColony]`
  - For 1.0, the classic-limits enforcement toggle is controlled via a hardcoded engine/state flag (`GameState::_enforceClassicLimits = true`) rather than altering base `GAME.TXT`. `[DONE]`
  - Interactive Game Options UI exposure (`GAME.TXT.EXT`) and magic-tagged `.SAV` persistence for this option are deferred to Post-1.0 Epic 14 (Stories 14.1–14.2).

##### Story 12.3: Complete Audio Cues (`COLDIG.BIN`), Contextual Music Scheduler (`GSOUND.COL`) & Sound Options Sync `[COMPLETED]`
- **As a** Player,
- **I want** gameplay events to trigger all corresponding digitized sound effects, contextual background music tracks, and live sound option toggles,
- **So that** the audiovisual atmosphere matches the classic DOS experience.
- **Acceptance Criteria:**
  - Sync `GameState` `SoundOptions` (`isBackgroundMusicEnabled()`, `isEventMusicEnabled()`, `isSoundEffectsEnabled()`) to `SoundManager` on load, option toggle, and playback so muting/unmuting takes immediate effect. `[DONE - SoundManager::syncFromGameState]`
  - Implement the authentic DOS contextual background music scheduler (`docs/game-formulas.md` Section 16) across overworld exploration, Indian contact, naval voyages, and revolutionary war phases (`GSOUND.COL`). `[DONE - MusicScheduler]`
  - Trigger all remaining `COLDIG.BIN` sound effects across gameplay: colony founding, building completion, trade/gold transactions, pioneer work, church/immigration events, native/diplomatic cues, and `ClosingCelebrationScreen` firework explosions. `[DONE - SoundManager & Screens]`

##### Story 12.4: Campaign Endgame, Revolution Defeat Fixes, Retirement & Hall of Fame `[COMPLETED]`
- **As a** Player,
- **I want** Revolution defeat, total elimination, 1800/1850 time-limit retirement, manual `Retire`, and the Hall of Fame to resolve cleanly,
- **So that** every campaign ends with accurate win/loss evaluation, final scoring, and persistent records.
- **Acceptance Criteria:**
  - Fix `TurnSystem::advanceTurn` Revolution defeat logic:
    - Track REF-occupied colonies via `col.nation == kingRefNation` and `UnitActionSystem::isRefOccupiedColony`, counting them toward `totalHumanColonies` so losing all colonies triggers `@LOSING2`. `[DONE]`
    - Count only REF-occupied colonies (`kingRefNation`) rather than all non-human European AI nations (`col.nation != humanNation && col.nation < 4`) for `@LOSING3` ($\ge 90\%$ population). `[DONE]`
    - Check persistent coastal port bit `Colony::kColonyFlagCoastalPort` (`0x40`, set in `foundColony`), live coastal sea access (`UnitActionSystem::isCoastalTile`), and `docks`/`customHouse` flags when evaluating `humanControlledPorts` for `@LOSING1` and `@WARN1`. `[DONE]`
  - Handle `RevolutionDefeat*` (`@LOSING1..3`) and pre-revolution total elimination (`@LOSENOCOLONIES` when `year >= 1600 && humanColonies == 0`) in `GameScreen` to present the 3-screen DOS endgame sequence (`ScoreScreen` -> `RankScreen` -> `HallOfFameScreen`) and return to `MainMenuScreen`. `[DONE]`
  - Implement calendar milestone and retirement dialogs: 1600 season change notice (`@TIMECHANGE`), approaching retirement warnings (`@SOONRETIRING0`, `@SOONRETIRING1`), and 1800 / 1850 mandatory retirement (`@RETIRING`, `@RETIRING2`), presenting `ScoreScreen` -> `RankScreen` -> `HallOfFameScreen` followed by `@SCORED` (`"That's all."` / `"Keep playing anyway."`) with persisted `GameState::isRetirementScored()` gating so continuing past 1800/1850 does not re-trigger retirement. `[DONE]`
  - Wire `GAME -> Retire` (`onRetireDialogActivated`) to execute retirement, compute score/rating/rank (`ScoreScreen` -> `RankScreen` -> `HallOfFameScreen`), prompt `@SCORED`, and return to `MainMenuScreen`. `[DONE]`
  - Implement exact DOS 42-byte `HALLFAME.DAT` persistence (`ratingPercent` sort key, `rankIndex`), `RankScreen` (`SCORE01..24.SS`), and `HallOfFameScreen` (`WOODPANL.PIK`). `[DONE]`

##### Story 12.5: Remaining 1:1 DOS Gameplay Mechanics & Royal Audience Integration `[COMPLETED]`
- **As a** Player,
- **I want** all remaining DOS gameplay interactions—Europe Treasure cash-in, Native village purchasing, silver depletion, William Brewster immigration selection, and Royal Audience events—to work end-to-end,
- **So that** no mid-game economic or diplomatic mechanic is missing or bypassed.
- **Acceptance Criteria:**
  - **Treasure Liquidation in Europe:** When a `UnitType::Treasure` unit arrives in Europe aboard a player-owned Galleon (`TurnSystem::advanceTurn`), liquidate its value (`profession * 100` gold minus royal tax), remove the unit, and queue `@LOOTCASH`. `[DONE]`
  - **Native Village Buying & Multi-Hold Trade UI:** Wire `NativeSystem::getGoodsForSale()` and `NativeSystem::executeBuy()` into `GameScreenDialogs` (`@BUYWHICH`, `@BUY0`, `@BUY1`), prompt `@TRADEWHICH` when selling from a carrier holding multiple cargo types, and implement `VillageAction::AttackVillage`. `[DONE]`
  - **Silver Mine Depletion (`@DEPLETION`):** Implement silver mine depletion in `TurnSystem` (`depleteSilverMine`) setting `layer1 |= 0x04` and emitting `@DEPLETION`. `[DONE]`
  - **William Brewster Immigration Choice (`@RECRUITCHOOSE`):** When cross accumulation triggers dock immigration while *William Brewster* is in Congress, prompt the human player to choose among the 3 dock candidates instead of auto-spawning slot `0`. `[DONE]`
  - **King's Audience Screen & Royal Events:** Route royal tax hikes (`@KINGTAX`, `@TAXOPTIONS`, `@TEAPARTY`) through `KingAudienceScreen` (palette-driven `DialogRenderer`, throne room animation, `MusicTrack::KingAudience`) removing hardcoded dialog strings from `GameScreen.cpp`, and wire Crown/European events (`@KINGWAR`, `@KINGWIFE`, `@KINGNAVACT`, `@KINGSTAMPACT`, `@KINGFUND`, `@KINGLOWER`, `@KINGRAISE`, `@KINGFRIGATE`, `@KINGMERCY`, `@KINGVICTORY`). `[DONE]`

##### Story 12.6: Remaining Overworld Menu Commands, View Pieces Mode & Cheat Menu (`CUP`) `[COMPLETED]`
- **As a** Player,
- **I want** every menu command and shortcut in `MENU.TXT` to perform its authentic DOS action,
- **So that** keyboard/menu navigation and debugging tools have zero dead ends or stub screens.
- **Acceptance Criteria:**
  - **`VIEW -> View Pieces` (`V`):** Implement classic free-cursor inspection mode (`viewMode`), allowing arrow/numpad cursor panning across the map without moving the active unit, inspecting tiles/units, and activating units under the cursor. `[DONE]`
  - **`VIEW -> Find Colony` (`@FINDCITY` / `@NOCITY`):** Wire `onFindColonyDialogActivated` to locate matching colonies and center the map viewport on the target colony. `[DONE]`
  - **`ORDERS -> Go to Port` (`@SAILPORT`) & `ORDERS -> Go to Place` (`@TRAVELPLACE`):** Wire destination selection callbacks to issue `kOrderGoTo` orders. For ships using `Go to Port`, Europe (`TRADE_ROUTE_DEST_EUROPE`) is listed first above coastal colonies; selecting Europe routes via `MovementSystem::findBestSeaLaneForEurope` to the reachable high-sea tile minimizing total travel turns (map sailing turns + transatlantic transit turns, accounting for the Pacific +2-turn malus until *Ferdinand Magellan* joins the Continental Congress), and ships ordered to Europe (`UnitData::isGoToEurope()`) depart directly upon reaching high seas without triggering `@SAILHOME`. `[DONE]`
  - **`ORDERS -> Pillage`, `ORDERS -> Join Colony (B)` & `ORDERS -> Activate unit`:** Implement tile improvement pillaging in `UnitActionSystem` (`canPillage` / `executePillage`) and handle `ActionId::Pillage`, `ActionId::JoinColony`, and `ActionId::ActivateUnitAtSelection` in `GameScreen::reduce`. `[DONE]`
  - **Cheat Menu (`CUP`):** Replace all 10 remaining `StubScreen` handlers (`Create Unit`, `Debug Info Flags`, `Set Human Player`, `Kill Indians`, `Advance Revolution Status`, `Sound Test`, `Memory Check`, `Show Strategy`, `Show Colony Sites`, `Test Routine`) with functional interactive dialogs (`GameScreen::openCheatToolsMenu`). `[DONE]`

##### Story 12.7: Autosave, Tutorial Hints & Colony Report Options Enforcement `[COMPLETED]`
- **As a** Player,
- **I want** every toggle in Game Options and Colony Report Options to actively control autosaving, tutorial hints, colony overlays, and turn reports,
- **So that** user settings behave identically to the original DOS game.
- **Acceptance Criteria:**
  - **`GameOptions::autosave`:** Execute automatic DOS-authentic saving in `GameScreen::endTurn()` when enabled: `COLONY08.SAV` every decade (`year % 10 == 0 && !autumn && turn > 2`) and `COLONY09.SAV` on all other turns. `[DONE]`
  - **`GameOptions::tutorialHints`:** Trigger `@TUTORIAL1..19` contextual one-time advisor hints gated by `GameState::isTutorialShown` / `setTutorialShown` (`tut1..tut3`) when enabled. `[DONE]`
  - **`ColonyReportOptions`:** Wire all 9 remaining flags: `labelsOnBuildings` and `labelsOnCargoAndTerrain` overlays in `ColonyLotWidget`/`ColonyWarehouseWidget`/`ColonySurroundingsWidget`, and turn-alert gating for `reportWhenColonistsTrained`, `reportFoodShortages`, `reportRawMaterialsShortages` (`@LUMBER`..`@TOOLS`), `reportToolsNeededForProduction`, `reportInefficientGovernment`, `reportSonsOfLibertyMembership` (`@SONSUP`, `@SONSDOWN`), and `reportRebelMajorities` (`@TORYMINORITY`, `@TORYMAJORITY`). `[DONE]`

##### Story 12.8: Remaining Woodcut Triggers & On-Map Combat Animations `[COMPLETED]`
- **As a** Player,
- **I want** all 13 historical woodcuts to fire on their triggering milestones and battles to show on-map combat animations,
- **So that** major events and warfare carry full visual feedback.
- **Acceptance Criteria:**
  - Wire the 7 unpushed `WoodcutScreen` triggers (`TheAztecEmpire`, `TheIncaNation`, `EnteringIndianVillage`, `CargoFromNewWorld`, `ColonyBurning`, `ColonyDestroyed`, `IndianRaid`) alongside their `EventFlags` tracking so all 13 woodcuts fire in gameplay. `[DONE]`
  - Add DOS-authentic on-map combat lunge/flash animations (`GameScreen::startCombatAnimation`) using palette colors in `GameScreen` / `MapViewportWidget` during battle resolution. `[DONE]`

---

### Epic 13 (Post-1.0): Centralized Display Scaling, Smooth Map Zoom & Sub-Screen Windowing

**Objective:** Decouple UI scaling from map zoom, unify pixel-multiplier math across screens and widgets, add aspect-corrected smooth mouse-wheel zooming on the world map, and support floating windowed in-game sub-screens. See [display-scaling-and-zoom-roadmap.md](display-scaling-and-zoom-roadmap.md).

#### Stories

##### Story 13.1: Centralized Pixel Multiplier & Independent UI Scaling `[COMPLETED]`
- **As a** Player,
- **I want** a single centralized display scaling configuration that controls UI pixel multipliers independently from the world-map zoom and screen aspect ratio,
- **So that** the HUD, menus, dialogs, and right-edge sidebar render cleanly without stretching across arbitrary window sizes (including ultra-wide resolutions).
- **Acceptance Criteria:**
  - Single authoritative `DisplayMetrics` owned by `ScreenManager` and exposed via `Screen`, replacing scattered `/ 320.0f` and `/ 200.0f` calculations across `Screen.cpp`, `DialogRenderer.cpp`, `MapViewportWidget.cpp`, `MapCameraController.cpp`, and self-letterboxed screens, while framing fixed `320x200` screens cleanly with centered `SDL_RenderSetViewport` and mouse coordinate translation. `[DONE - ScreenManager & Screen]`
  - Right-edge-anchored full-height `SidePanelWidget` paired with right-anchored `GameMenu` (`COLONIZOPEDIA`), square-tile dynamic `MapViewportWidget` / `MapCameraController` client bounds `[0, sidePanel.screenX) x [menuBarBottom, screenH)`, and live-applied `UI Scale`, `Window Resolution`, and `Fullscreen` controls in `@VICEROYOPTIONS`. `[DONE - GameMenu, SidePanelWidget, MapViewportWidget, OptionRegistry]`

##### Story 13.2: Aspect-Corrected Max Zoom & Smooth Mouse-Wheel Map Zooming `[COMPLETED]`
- **As a** Player,
- **I want** smooth mouse-wheel zooming on the overworld map with classic DOS-equivalent blockiness at maximum zoom-in and aspect-corrected tiles across zoom-out levels,
- **So that** I can inspect local terrain with crisp retro pixels or smoothly pan out for strategic oversight without losing classic `View` menu zoom presets.
- **Acceptance Criteria:**
  - Maximum zoom-in matches classic `320x200` DOS density uniformly aspect-corrected to the output resolution with nearest-neighbor pixel crispness and zero anisotropic stretching. `[DONE - MapCameraController & ScreenManager]`
  - Mouse wheel smoothly adjusts continuous floating-point zoom anchored to the world tile under the cursor when `smooth_zoom` is enabled, updating `MiniMapWidget`'s viewport box dynamically. `[DONE - MapCameraController & MapViewportWidget]`
  - Classic `View` menu zoom presets (`15 x 12`, `30 x 24`, `60 x 48`, `120 x 96`) and `Z` / `X` hotkeys snap to canonical tile densities and persist the nearest discrete `zoomLevel` (`0..3`) in `GameState`. `[DONE - MapViewportWidget & GameScreen]`

##### Story 13.3: Fullscreen vs. Windowed (Floating Overlay) In-Game Sub-Screens `[COMPLETED]`
- **As a** Player,
- **I want** a setting to toggle between fullscreen and floating-window presentation for screens opened during active gameplay (Colony view, Europe screen, Adviser reports, Colonizopedia, Score screen),
- **So that** I can inspect colonies and reports inside a UI-scaled floating window over the live map or fill the entire display.
- **Acceptance Criteria:**
  - Fullscreen mode scales the `320x200` sub-screen uniformly with aspect-correct framing. `[DONE - ScreenManager]`
  - Windowed mode renders supported in-game sub-screens (`supportsWindowedSubScreen()`) centered over the live `GameScreen` map at `320 * uiScale` $\times$ `200 * uiScale` (clamped below the menu bar) framed with `VICEROY.PAL` palette borders (`BrownBorder`, `BrownHighlight`) and drop shadow (`Black`). `[DONE - ScreenManager & Screen]`
  - Shared `Screen` viewport and mouse coordinate transform ensures all sub-screens and child dialogs route rendering and mouse input accurately in both modes. `[DONE - ScreenManager & DialogRenderer]`

---

### Epic 14 (Post-1.0): Non-Destructive Asset & Savegame Extension Framework `[COMPLETED]`

**Objective:** Allow Viceroy to override or extend original Colonization text assets without modifying original game files, persist extended campaign options safely using identifiable save containers, and expand save management beyond the classic 10-slot limit with separated user `.VSV` saves. See [asset-and-save-extension-roadmap.md](asset-and-save-extension-roadmap.md).

#### Stories

##### Story 14.1: Companion Text Asset Overlays (`*.EXT` with `@OVERRIDE` / `@INHERIT`) `[COMPLETED]`
- **As a** Developer,
- **I want** `TextParser` and `GameData` to load companion extension files (e.g., `GAME.TXT.EXT`, `MENU.TXT.EXT`, `LABELS.TXT.EXT`, `NAMES.TXT.EXT`, `PEDIA.TXT.EXT`, `COLONY.TXT.EXT`, `TRIBE.TXT.EXT`, `WOODCUT.TXT.EXT`) using `@OVERRIDE` and `@INHERIT` directives,
- **So that** Viceroy can add new UI options, menus, messageboxes, labels, and tables without altering original DOS asset files.
- **Acceptance Criteria:**
  - Base game assets remain unmodified on disk; `.EXT` layers (`extensions/*.TXT.EXT` $\to$ `<assetsPath>/*.TXT.EXT` $\to$ `--ext=<dir>/*.TXT.EXT`) merge seamlessly after mandatory base loads. `[DONE - TextParser & GameData::ExtensionLoadOptions]`
  - `@OVERRIDE` replaces a matching base `@ENTRY` in place; `@INHERIT` preserves and augments the base entry (including positional `@append`/`@insert=`/`@before=`/`@after=`/`@replace=`/`@remove=` and CSV row patching); unmatched entries register cleanly via `TextFile::addEntry`. `[DONE - TextParser & TextFile::mergeFrom]`
  - Classic positional option/menu indices remain stable (`TextOption::baseOrdinal`) alongside extended options cleanly bound via `@id=`, `@action=`, `@dialog=`, `@advisor=`, and `@portrait=` across `GameAction`, `GameMenu`, `Dialog`/`DialogManager`, and `GameScreen`. `[DONE - GameMenu, Dialog, GameAction, GameScreen & extension_tests]`

##### Story 14.2: Magic-Tagged Savegame Extension Storage & Config Split `[COMPLETED]`
- **As a** Developer,
- **I want** a clear split between local UI/display preferences and magic-tagged per-campaign savegame extensions inside `.SAV` files,
- **So that** extended gameplay flags persist reliably across saves without breaking vanilla `.SAV` compatibility.
- **Acceptance Criteria:**
  - Global machine preferences (`ui_scale`, `fullscreen`, `window_width`/`window_height`, `pixel_aspect`, `scaling_filter`, `vsync`, `edge_scroll`, `edge_scroll_speed`, `animation_speed`, `skip_intro`, `master_volume`, `music_volume`, `sfx_volume`, `music_echo`, `use_custom_soundfont`, `soundfont`, `assets_path`, `smooth_zoom`, `windowed_subscreens`) persist in local configuration (`ClientConfig`, `viceroy.cfg` / `--config=<path>`) outside `.SAV` and apply cleanly at startup and live via `ScreenManager::applyDisplayConfig()` and `SoundManager::syncFromClientConfig()`. `[DONE - ClientConfig, ScreenManager & SoundManager]`
  - Extended campaign options (`enforce_classic_limits`, `max_units`, `max_colonies`, `allow_river_navigation`, custom bool/int keys) persist in `.SAV` using a CRC32-verified `"VCRYEXT\0"` TLV trailer appended after `TradeRouteData[12]` only when non-default (`SaveExtensions`), preserving byte-identical vanilla `.SAV` output. `[DONE - SaveGame & GameState]`
  - Built-in `extensions/MENU.TXT.EXT` and `extensions/GAME.TXT.EXT` (copied via CMake `copy_extensions`) add `Viceroy Options` to both `MENU.TXT @GAME` and `GAME.TXT @BEGINMENU` (`MainMenuScreen`, disabling campaign-only `Gameplay & Caps...` and `OptionScope::CampaignSave` bindings when `gameState == nullptr`) and open a grouped `@VICEROYOPTIONS` hub (`@VICEROY_DISPLAY`, `@VICEROY_CONTROLS`, `@VICEROY_AUDIO`, `@VICEROY_GAMEPLAY`, `@VICEROY_PATHS`) mixing dropdown selectors (`@type=dropdown`, `@choices=`), checkboxes, and inline text-input fields (`@type=input`) bound declaratively via `OptionRegistry` (`@id=`). `[DONE - OptionRegistry, Dialog, DialogRenderer, MainMenuScreen, GameScreen & extensions/]`
  - Vanilla `.SAV` files lacking the extension magic tag load cleanly with default rules. `[DONE - SaveGame & extension_tests]`

##### Story 14.3: Unlimited / Paginated Save Slots (Beyond Classic 10-Slot Limit) `[COMPLETED]`
- **As a** Player,
- **I want** to create, name, browse, delete, and overwrite more than 10 campaign saves in my user saves folder,
- **So that** I am not restricted to the classic `COLONY00.SAV`–`COLONY09.SAV` 10-slot cap while keeping the MS-DOS Colonization game directory untouched by Viceroy `.VSV` saves.
- **Acceptance Criteria:**
  - Upgrade the Load and Save dialogs (`GameScreenDialogs`, `LoadGameScreen`, `SaveSlotEnumerator`, `SaveGameLoader`, and `extensions/GAME.TXT.EXT`) to support scrollable save lists beyond the 10 `COLONY00.SAV`–`COLONY09.SAV` slots, custom named `.VSV` creation (`New Viceroy Save...` -> `@VICEROY_NEWSAVE` with `sanitizeVsvSaveStem` / `buildDefaultVsvSaveStem`), overwrite confirmation (`@VICEROY_OVERWRITESAVE`), `.VSV` deletion via `Delete`/`Backspace` (`@VICEROY_DELETESAVE`, refusing `.SAV`), and rotating `.VSV` autosaves (`AUTOSAVE_01..NN.VSV` via `[saves] autosave_slots` default `5`, plus `AUTOSAVE_DECADE.VSV`). `[DONE]`
  - Store all `.VSV` manual and autosave files exclusively in the platform user saves directory (`ClientConfig::defaultSavesDir()`, configurable via `[paths] saves_path` in `@VICEROY_PATHS`, `VICEROY_SAVES_PATH`, or `--saves=<dir>`), while continuing to discover, display, and overwrite classic `COLONY00.SAV`–`COLONY09.SAV` slots inside `<assetsPath>` when compatible. `[DONE]`

---

### Epic 15 (Post-1.0): Large Worlds, Custom Terrain Generators & AI Personality Setup

**Objective:** Unlock grand worlds larger than classic `227×255` maps (`TailData` dynamic scaling and chunked GPU map rendering on top of the `.VSV` native save format) and expose interactive New Game customization selectors for world dimensions, terrain generators, and AI personalities in `CustomizeSubScreen`. See [asset-and-save-extension-roadmap.md](asset-and-save-extension-roadmap.md).

#### Stories

##### Story 15.1: Native Viceroy Save Format & Large Maps Beyond `227×255` `[IN PROGRESS - Post-1.0]`
- **As a** Player,
- **I want** to generate, play, and save worlds larger than the classic `227×255` limit,
- **So that** Viceroy can support grand continental campaigns that exceed the original MS-DOS binary representation.
- **Design Constraint (Classic DOS `.SAV` Compatibility Break):**
  - Worlds exceeding `227×255` cannot fit inside the MS-DOS `.SAV` binary layout without breaking binary compatibility with `VICEROY.EXE` because:
    - Packed entity and navigation coordinates (`UnitData::x`/`y`, `gotoX`/`gotoY`, `ColonyData::x`/`y`, `TribeData::x`/`y`, `IndianRelationsData::capitalX`/`capitalY`) are `uint8_t` (`0..255`).
    - `UnitData::x` values `228..247` are overloaded as `EuropeTransitState` sentinels, capping classic width at `MAX_MAP_WIDTH = 227`.
    - `TailData` coarse connectivity matrices (`seaCoarseConnectivity[15][18]`, `landCoarseConnectivity[15][18]`), `StuffData` `uint8_t` summary counters, and `int8_t` `homeSettlementIdx` assume classic DOS bounds.
    - Single-texture `MapViewportWidget` / `MapViewer` master textures (`mapW * 16 × mapH * 16`) exceed common GPU `max_texture_width`/`max_texture_height` (`4096 px`) once either dimension passes `256` tiles.
- **Acceptance Criteria:**
  - Define a versioned Viceroy native save format (with a distinct magic header/extension, `.VSV`) using `uint16_t` map dimensions and entity coordinates, an explicit `EuropeTransitState` field instead of `x >= 228` sentinels, dynamically sized coarse connectivity/continent tables, and widened entity indices/counts (`uint16_t` / `uint32_t`).
  - Preserve full MS-DOS `.SAV` round-trip compatibility for classic campaigns while automatically flagging non-compatible `GameState` instances (`isClassicSavIncompatible()` / `requiresNativeSaveFormat()`), routing manual and autosaves to `.VSV` (`"VCRYVSV\0"` with widened `uint16_t` coordinates, explicit `europeTransitEncoded`, `int16_t homeSettlementIdx`, `TRADE_ROUTE_DEST_EUROPE = 0xFFFF`, `MAX_VSV_UNITS = 16384`, `MAX_VSV_COLONIES = 4096`, `MAX_VSV_MAP_WIDTH/HEIGHT = 4096`), and listing `.VSV` saves underneath `.SAV` slots in scrollable Save/Load dialogs (`SaveSlotEnumerator`, `SaveGameLoader`, `LoadGameScreen`). `[IN PROGRESS - .VSV Container, Widened Coordinates & Save/Load UI Routing Done; Dynamic TailTables & Chunked Textures Remaining]`
  - Upgrade `MapViewportWidget` and `MapViewer` from a single monolithic master texture to chunked/tiled GPU texture caching so worlds larger than `256×256` render smoothly within hardware texture limits.

##### Story 15.2: World Size, Terrain Generator & AI Personality Selectors (`CustomizeSubScreen`) `[PLANNED - Post-1.0]`
- **As a** Player,
- **I want** interactive controls in the New Game customization screen (`CustomizeSubScreen`) to select world size presets/dimensions, choose a terrain/map generator (with generator-specific options), and pick an AI personality profile,
- **So that** I can tailor world geography, terrain generation algorithms, and AI opponent behavior directly from the UI without editing code or configs.
- **Acceptance Criteria:**
  - **World Size Selector:** Extend `CustomizeSubScreen` (`NewGameScreen`) with controls for world dimensions (`MapGenParams::{width, height}`, from classic `58×72` through `<= 227×255` and native `.VSV` large-world dimensions).
  - **Terrain Generator Selector:** Allow choosing among registered terrain/map generators (`MapGeneratorRegistry::listDescriptors()`, populating `MapGenParams::generatorId`) and render generator-specific parameters (`MapGenParams::extraParams`) dynamically using `MapGeneratorDescriptor` capability flags (`supportsCustomSize`, `supportsCustomization`).
  - **AI Personality Selector:** Allow selecting European and/or Native AI personality profiles registered in `AIPersonalityRegistry` (`listEuropeanIds()` / `listNativeIds()`, e.g., Classic vs. alternate personalities), wiring the selected profile(s) into `AITurnManager` at game setup and persisting them per campaign via `SaveExtensions` across `.SAV` / `.VSV` save/load.
  - **Data-Driven UI Labels:** Provide all new labels, selector names, and tooltips through `*.EXT` companion text asset entries (Story 14.1) without altering base DOS asset files or hardcoding strings.

---

## 5. Implementation Phasing & Roadmap Schedule

| Phase | Epic(s) | Scope | Status |
| :--- | :--- | :--- | :---: |
| **Phase 1: Core Field Loop** | Epic 1 | Unit Movement & MP Rules, A* Pathfinding, Fog of War, Unit Orders, Pioneer Improvements, Transport Chains, Lost City Rumors, Smooth Animation | **Completed** |
| **Phase 2: Colony Economics & Turn Lifecycle** | Epic 2, Epic 9 | Colony Founding, Interactive Citizen Drag-and-Drop, Outdoor Harvesting, Indoor Manufacturing, Construction & Rush Buy, Growth/Starvation, SoL/Tory Sentiment, Churches, Education, Calendar & Turn Alerts, Woodcut Events | **Completed** |
| **Phase 3: Transatlantic Commerce** | Epic 3 | Interactive `EuropeScreen`, Atlantic Sea Voyages, Commodity Market Fluctuation, Royal Tax Hikes & Boycotts, Dock Recruitment & Shipyard Purchases | **Completed** |
| **Phase 4: Continental Congress** | Epic 4 | National Liberty Bell Accumulation, Election Threshold Engine, Candidate Selection Dialogs, 25 Founding Father Traits, Interactive `CongressScreen` | **Completed** |
| **Phase 5: Frontier & Diplomacy** | Epic 5 | Native Villages, Totem Poles, Alarm Exclams, Scout Chieftain Audiences, Native Skill Learning, Jesuit Missions, Tribal Bartering, Consecutive Trade Rule & Heresy Trials | **Completed** |
| **Phase 6: Warfare & Naval Engagements** | Epic 6 | Combat Odds & Modifiers, Battle Resolution & Demotion Cascade, Colony Sieges, Privateer Raiding | **Completed** |
| **Phase 7: Revolution & Independence** | Epic 7 | Declaration of Independence, Animated Cursive Signature, Continental Army Muster, King's REF Scaling & Invasion, French Intervention, Victory/Defeat Scoring | **Completed** |
| **Phase 8: AI Simulation** | Epic 8 | AI Turn Sequence, European Colony Site Heuristics, Construction Priorities, Diplomatic War Decisions, Native Tribal Raiding State Machine | **Completed** |
| **Phase 9: Advisers, Trade Routes & 1:1 DOS Parity** | Epic 10, Epic 11, Epic 12 | 10 Interactive Adviser Screens (`F1`–`F10`), Colonizopedia (`PEDIA.TXT`), Automated Trade Routes, Custom House Auto-Sales, 1:1 DOS Playthrough Parity (Endgame/Hall of Fame, Royal Audience, Remaining Mechanics, Commands & Options, Woodcuts, Combat Animations, Save/Load & Audio Polish) | **Completed** |
| **Post-1.0: Display, Zoom & Sub-Screen Windowing** | Epic 13 | Centralized `DisplayMetrics` & Ultra-Wide Responsive Overworld (`ui_scale`, `window_resolution`, `fullscreen`, Story 13.1), Aspect-Corrected Smooth Mouse-Wheel Zooming (`smooth_zoom`, Story 13.2), Fullscreen vs. Floating Windowed In-Game Sub-Screens (`windowed_subscreens`, Story 13.3) | **Completed** |
| **Post-1.0: Asset & Savegame Extension Framework** | Epic 14 | Non-Destructive `*.EXT` Asset Overlays (`@OVERRIDE` / `@INHERIT`, Story 14.1 Done), Global `ClientConfig` + `"VCRYEXT\0"` `.SAV` Extensions + `OptionRegistry` & `@VICEROYOPTIONS` (Story 14.2 Done), and Unlimited Named `.VSV` User Saves & Rotating `.VSV` Autosaves (Story 14.3 Done) | **Completed** |
| **Post-1.0: Large Worlds, Terrain Generators & AI Personalities** | Epic 15 | Large Maps (`> 227×255`) with Dynamic `TailData` Connectivity & Chunked GPU Textures (Story 15.1), and `CustomizeSubScreen` World-Size, Terrain Generator & AI Personality Selectors (Story 15.2) | **In Progress (15.1 In Progress)** |

---

## 6. File References & Cross-Documentation Links

- **Mathematical Formulas & Engine Rules:** [game-formulas.md](game-formulas.md)
- **Runtime Game State & Save Mapping:** [game-state.md](game-state.md)
- **Text Constants & Data Dictionary:** [game-data-reference.md](game-data-reference.md)
- **Architecture & Module Decompositions:** [architecture-overview.md](architecture-overview.md)
- **Display Scaling, Smooth Zoom & Sub-Screen Windowing (Post-1.0):** [display-scaling-and-zoom-roadmap.md](display-scaling-and-zoom-roadmap.md)
- **Non-Destructive Asset & Savegame Extension Framework (Post-1.0):** [asset-and-save-extension-roadmap.md](asset-and-save-extension-roadmap.md)
- **Development & Build Guidelines:** [dev-guide.md](dev-guide.md)
- **Terrain Rendering Specification:** [terrain-rendering-spec.md](terrain-rendering-spec.md)
- **Audio Driver Internals:** [gsound-driver-architecture.md](gsound-driver-architecture.md)
