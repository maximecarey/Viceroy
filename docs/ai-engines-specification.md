# Artificial Intelligence Engines Specification (European, Native & REF)

## Purpose

This document provides the complete, reverse-engineered specification of all **Artificial Intelligence (AI)** and **Diplomatic Interaction** algorithms used in the original 1994 MS-DOS `VICEROY.EXE` executable, together with the modular, personality-swappable C++23 architecture implemented in **Viceroy**.

Every formula, threshold, turn cadence, overlay routine, scenario, state transition, and user-facing message box (`GAME.TXT` key, advisor/chieftain portrait asset, placeholder bindings, option labels, and resulting `GameState` mutations) is inventoried below.

> [!NOTE]
> All static gameplay tables (leader traits in `NAMES.TXT @LEADERNAME`, unit stats and 8-bit AI flags in `NAMES.TXT @UNIT`, building costs and population prerequisites in `NAMES.TXT @BUILDING`, cargo economics in `NAMES.TXT @CARGO`, tribe profiles in `NAMES.TXT @TRIBES`, independent republic names in `NAMES.TXT @INDEPENDENT`, colony names in `COLONY.TXT`, and every dialog string in `GAME.TXT`) are loaded dynamically at runtime via `Colonize::GameData` — never hardcoded in C++ code.

---

## 1. Main Turn Execution Pipeline (`0x05756..0x05a49`)

In the MS-DOS engine, each game turn executes in a strict, deterministic order across all factions before the calendar advances:

```mermaid
flowchart TD
    Start(["Start Turn Loop"]) --> ResetDiplo["OVL15:00f8 Reset Per-Turn Diplomacy Flags"]
    ResetDiplo --> ResetMoves["Reset unit.moves = 0 for all units"]
    ResetMoves --> NativeTurn["OVL12:1b3a Native American AI Turn (all 8 tribes)"]
    NativeTurn --> UpdateClaims["Update Map Layer 2 Colony Territory Claims"]
    UpdateClaims --> NationLoop{"For nation = 0..3<br/>(England, France, Spain, Netherlands)"}
    NationLoop --> CheckControl{"PlayerControl?"}
    CheckControl -- "Withdrawn (2)" --> NextNation["Next nation"]
    CheckControl -- "Human (0)" --> EurIssuesH["OVL03:00f2 European & Colonial Issues"]
    EurIssuesH --> HumanTurn["Human Interactive Turn"]
    HumanTurn --> NextNation
    CheckControl -- "AI (1)" --> EurIssuesA["OVL03:00f2 European & Colonial Issues"]
    EurIssuesA --> EurAI["OVL13:6d16 EUR_AI_TURN (5-Stage Pipeline + 2-Pass Unit Loop)"]
    EurAI --> NextNation
    NextNation --> NationLoop
    NationLoop -- Done --> EndTick["OVL03:0442 Calendar Advance + Global Tick (FORTFIRE)"]
```

### Key Turn-Order Rules
1. **Natives Act First:** All 8 tribes (`tribeIdx = 0..7`, raw owner `4..11`) complete their growth, alarm updates, Tory war council checks, brave movement, raids, and village diplomatic approaches before any European power moves.
2. **Fixed European Order:** `0 = England`, `1 = France`, `2 = Spain`, `3 = Netherlands`. Withdrawn powers (`PlayerControl::Withdrawn = 2`, e.g., after War of the Spanish Succession) are skipped.
3. **Human Revolution War Replacement (`SaveGameHeader::kingRefNation`, offset `98`, formerly DOS `DS:0x538a`):** During the human Revolution, the withdrawn slot (or designated Crown slot) hosts the King's Royal Expeditionary Force (REF), which runs through `EUR_AI_TURN` with Revolution flags (`GameOptions` bit `0x01`) active.

---

## 2. Native American Tribal AI (`OVL 12` & `OVL 16`)

### 2.1 Village Lifecycle, Population Growth & Brave Spawning (`OVL12:0000`, `152e`, `1816`)

Each living village (`TribeData` in `tribes[0..tribeCount-1]`) executes the following rules each turn:

1. **Population Cap (`OVL12:0000`):**
   Let $L = \text{indianRel}[t].\text{level} \in [0, 3]$ (`Inca=3, Aztec=2, Arawak/Iroquois/Cherokee=1, Apache/Sioux/Tupi=0`) and let $\text{isCapital} = (\text{tribe.state.capital} \ne 0)$:
   $$P_{\max} = (2L + 3) + \begin{cases} L + 1, & \text{if } \text{isCapital} \\ 0, & \text{otherwise} \end{cases}$$
   *(Semi-Nomadic: $3$/$4$; Agrarian: $5$/$7$; Civilized: $7$/$10$; Advanced: $9$/$13$.)*

2. **Population & Brave Spawning (`OVL12:152e`):**
   - Each village maintains at most **1 living Brave** (`homeSettlementIdx == villageIdx`). `TribeData::state` bit `0` (`needsBrave`, `0x01`) tracks whether the village currently lacks a living brave (`1` = eligible to spawn replacement, `0` = already owns a brave; cleared upon spawn and set when its last brave is removed via `GameState::removeUnit`).
   - Brave replacement (`needsBrave == 1`) takes priority over population growth (`action = 1` overrides `action = 2` when `population < P_max`). If the village is at $P_{\max}$ **and** already owns a living brave (`action = 0`), growth accumulation stops completely.
   - Otherwise, each turn $\text{village.growthProgress} \leftarrow \text{village.growthProgress} + \text{village.population}$, and once $\text{village.growthProgress} \ge 20$:
     - Reset $\text{village.growthProgress} \leftarrow 0$.
     - **If `action == 2` ($\text{village.population} < P_{\max}$ and brave alive):** increment $\text{village.population}$.
     - **If `action == 1` (`needsBrave == 1`) and total active units $< \text{maxUnits}$:** spawn 1 new unit belonging to `owner = t + 4` with `homeSettlementIdx = villageIdx` and clear `state.needsBrave = 0`:
       - Start with `UnitType::Brave (19)`.
       - If $\text{indianRel}[t].\text{armedBraves} > 0$: upgrade type $+1$ (`ArmedBrave (20)`), and consume $1$ stockpile from `armedBraves` with probability $\frac{1}{\text{difficulty} + 1}$.
       - If $\text{tribeState}[t].\text{horsePool} \ge 50$: upgrade type $+2$ (`MountedBrave (21)` or `MountedWarrior (22)`), consuming $50$ horses from `horsePool`.
     - If an adjacent mission is active (`village.mission >= 0`), the mission convert accumulator increments toward convert generation (handled alongside `NativeSystem::processMissionConvertsTurn`).

3. **Mission Calming & Alarm Cooling Down:**
   - Natural decay reduces village alarm toward equilibrium each turn.
   - An active Christian mission (`village.mission = m \in [0, 3]`) reduces alarm against nation $m$ by base $C_{\text{base}} = 2$ (Regular Missionary) or $4$ (Jesuit Missionary):
     - $\times 2$ if $\text{isCapital}$.
     - $\times 2$ if nation $m$ has **Bartolomé de Las Casas** (`FoundingFatherId::BartolomeDeLasCasas = 24`).
     - $\div 2$ if nation $m$ has **Juan de Sepúlveda** (`FoundingFatherId::JuanDeSepulveda = 23`).

4. **Threat Escalation & $\pm 8$ Aggression Cascade (`OVL11:03fa` & `OVL12:152e`):**
   - Evaluates `NativeSystem::calculateVillageThreat(villageIdx)` for nearby European colonies, cleared/plowed land, and military units.
   - Village alarm (`alarmTowardNation[nation]`, synced directly with per-nation `TribeData::alarm[nation]`) escalates proportionally to nearby encroachment.
   - Changes in village alarm cascade at $1/8$ magnitude ($\pm 8$ steps) into tribe-wide `indianRel[t].aggr[nation].aggr` (`0..255`).
   - Tribal trade stockpiles (`indianRel[t].stock[0..15]`) decay each turn by $L + 1$ units toward equilibrium.

5. **Horse Herd Breeding (`OVL12:1816`):**
   - For each non-extinct tribe $t$ with `horseHerds > 0` and `villageCount > 0`:
     $$\text{horsePool} \leftarrow \min\big((\text{villageCount} + 25) \times 2,\ \text{horsePool} + \text{horseHerds}\big)$$
   - Tribes with mounted units breed horses exponentially until reaching the village herd ceiling.

### 2.2 Tory-Indian Revolution War Council (`OVL12:1816`)

During the human player's **War of Independence** (`state.isRevolution() == true`), every non-extinct, non-allied tribe checks once per turn whether it joins the Crown:

- **Trigger Condition:**
  - Either `hasGrudge == true`, OR ($\text{aggr}[\text{human}] \ge 25$ and $\text{rand}(1, 400) \le \text{aggr}[\text{human}]$).
  - Then rolls War Council success probability:
    $$P(\text{alliance}) = \frac{1}{2 \times (5 - \text{difficulty}) + 1}$$
    *(Discoverer $1/11$, Explorer $1/9$, Conquistador $1/7$, Governor $1/5$, Viceroy $1/3$.)*
- **Effects Upon Joining Tories:**
  1. Sets `joinedTories = true` (`IndianRelationsData::aiFlags` bit `0x20` / `kIndianAiFlagJoinedTories`).
  2. Sets `indianRel[t].aggr[human] = 255` (War) and `TribalAttitude::War`.
  3. Quadruples `armedBraves` (minimum $+4$) and grants $\ge 100$ `horsePool` ("Tories agree to provide Muskets and Horses").
  4. **Burns all human missions** inside that tribe's villages (`village.mission = -1`).
  5. Emits `@INDIANGRUDGE` (followed by `@INDIANBURN` if any human mission was burned).

### 2.3 Village Destruction & Tribe Extinction (`OVL12:00e0`)

When a village is destroyed in combat:
1. Destroys all Braves belonging to `homeVillage == destroyedIdx` and shifts higher `homeVillage` indices down by $1$.
2. Removes the `TribeData` entry and decrements `header.tribeCount`.
3. If remaining villages $R > 0$: tribe loses $\lfloor \text{horseHerds} / R \rfloor$ herds and $\lfloor \text{horsePool} / R \rfloor$ reserve horses (Note: exact divisor uses remaining+1 fraction when shifting pool).
4. **If remaining villages $= 0$ (last village destroyed):**
   - Marks tribe **Extinct** (`IndianRelationsData::aiFlags` bit `0x80` / `TribeAIState::extinctNotified = true`).
   - Emits **`@EXTINCT`** (`%STRING0 = tribeName`) with Exploration Advisor portrait (`MSS3.SS`).

### 2.4 Native Brave 9-Direction Utility Evaluator (`OVL12:021a`)

Each mobile Brave (`Brave=19`, `ArmedBrave=20`, `MountedBrave=21`, `MountedWarrior=22`) evaluates all **9 actions** (`dir 0..7` = 8 adjacent tiles, `dir 8` = remain stationary at current tile) starting from a base utility of **$200$**, modulated by `INativePersonality` (`adjustAlarmDelta()`, `getRaidAggressionScore()`):

| Evaluation Term | Condition | Score Delta |
|---|---|---|
| **Impassable / Friendly Block** | Off-map, sea tile, other-European city (if foreign-tribe logic forbids), non-adjacent water | Invalid (`-∞`) |
| **Calm Visit Opportunity (Colony)** | Adjacent/target European colony met & not hostile (`aggr < 75` and `alarm < 128`), and cooldown $\text{effTurn} - \text{lastVisitTurn} \ge 2 \cdot d_{\text{home}} + 5$ | $+100 + \lfloor\text{aggr}/2\rfloor$ (flags Visit bit `0x80`) |
| **Calm Visit Opportunity (Wagon)** | Adjacent European Wagon Train & peaceful cooldown satisfied | $+50 + \lfloor\text{aggr}/2\rfloor$ (flags Visit bit `0x80`) |
| **Approach Nearest Colony** | Nearest colony at octagonal distance $d < 12$ | $+(12 - d) \times 10$ when moving closer |
| **Hostile Colony Raid Bonus** | Colony owner is at war (`aggr >= 75` or `alarm >= 128` or War flag `0x02`) | +500 |
| **Aggression Target Scaling** | Target belongs to European nation with high aggression | +20 ($\text{aggr} \ge 75$), +10 ($\text{aggr} \ge 50$), plus $(\text{aggr} - 50)$ |
| **Vulnerable Target Bonuses** | Enemy unit is unarmed (+50), Wagon Train (+35), carrying cargo (+10 / +8), or low defense | Combined bonus |
| **Field Combat Ratio Adjustment** | Military combat target: $1.5 \times \text{braveAtk}$ vs $\text{targetDef}$ (Artillery defense $\div 8$) | $+(\text{expectedWinMargin})$ |
| **Self-Upgrade at Home Village** | Brave is at or steps onto its `homeVillage` (`dir == 8` or `tile == home`) while `armedBraves > 0` or `horsePool >= 25` | +20 (`dir == 8` executes immediate upgrade!) |
| **Anti-Stacking Penalty** | Friendly brave already occupies destination tile (`dir != 8`) | -40 |
| **Directional Momentum** | Same direction as previous turn (+4), $\pm 45^\circ$ (+3), reverse $180^\circ$ (-6) | +4 / +3 / -6 |
| **Road / River Bonus** | Tile has road or river | +4 |
| **Home Village Tether** | Distance from `homeVillage` $d > 2$ (halved if at war, halved if mounted, quartered if armed) | $-3 \times d_{\text{scaled}}$ |
| **Territory Respect** | Tile claimed by unmet European (+50 avoidance) or peaceful ($(\text{aggr}-50)/4$), or foreign tribe (-25) | Mixed |
| **Jitter** | Random tie-breaker each candidate | $+\text{rand}(1, 5)$ |

#### Brave Action Execution After Direction Selection
1. **Stay Put & Fortify / Self-Upgrade (`bestDir == 8`):**
   - If unit is already `Order::Fortify (5)` or `Order::Fortified (6)`, promotes to `6`, else `5`.
   - If standing on own tribe tile:
     - Upgrades with muskets if `armedBraves > 0` (decrements `armedBraves` with probability $\frac{1}{\text{difficulty} + 1}$).
     - Upgrades with horses if `horsePool >= 25` and unmounted (consumes `25` horses from `horsePool`).
2. **Long-Range Colony Patrol:** If no immediate action triggers and $(\text{effTurn} - \text{lastVisitTurn}) \ge \lfloor \text{village.pop} / 8 \rfloor + 4 d + 10$, sets destination to nearest colony and takes one step via pathfinding.
3. **Surprise Ambush Alert (`@INDIANSURPRISE`):** When an unprovoked or covert brave strikes/ambushes near a human colony (`bits & 0x08`), emits **`@INDIANSURPRISE`** (`%STRING0 = tribePlural`, `%STRING1 = colonyName`, `%STRING2 = tribeAdj`, Advisor `MSS1.SS`).
4. **Two-Step Peaceful Visit (`OVL15:0182`, `022e`, `0664`):**
   - First adjacent turn with Visit bit `0x80` sets `pendingVisit = true` (`unitFlags |= 0x08`) and records `lastVisitTurn`.
   - Next turn triggers the **Native Diplomatic Encounter** (Section 2.6).

### 2.5 Indian Raid on Colony (`OVL16:0eda`, `0x5bb5a..0x5c322`)

When a Brave attacks a colony (units stationed inside a colony tile are excluded from open-field unit targeting so attacks route through the colony raid handler via `findStrongestDefender`), if additional garrison defenders remain after one defender is defeated the raid stops without falling through to unguarded loot outcomes. Otherwise, if perimeter defenses are breached or absent, the raid resolves:

- **Home Village Alarm Reset, Ship Disembark & Raiding Party Removal:** Completing any raid consequence—including all unguarded `@RAIDNOTHING` branches (weak attack vs Stockade/Fort/Fortress, early-turn protection) and `@RAIDWREAK`—resets `homeVillage.alarm[targetNation] = 0` and immediately recomputes `AIBlackboard::tribes[tribeId].alarmTowardNation[targetNation]` across remaining living villages so subsequent braves from that village do not trigger follow-up raids on the same turn. Unguarded `@RAIDNOTHING` branches also wipe out (remove) the raiding brave. On `@RAIDSHIP`, any carried passengers are disembarked onto the colony tile (`unlinkUnitFromTransportChain`) and damaged ships route to the nearest friendly Drydock, skipping Europe relocation if Revolution is active.

```mermaid
flowchart TD
    Start(["Brave Raids Colony"]) --> DefRoll["Defense = 3 * fortLevel + 1<br/>AttackRoll = rand(0, 12) - 1 + (human ? diff - 2 : 0)"]
    DefRoll --> CheckWin{"AttackRoll >= Defense?"}
    CheckWin -- No --> Fail["@RAIDNOTHING (Raiding party wiped out)"]
    CheckWin -- Yes --> IsAI{"Colony owned by AI?"}
    IsAI -- Yes --> Wreak["@RAIDWREAK + steal cargo/burn"]
    IsAI -- No --> RollType["outcome = rand(1, 4)"]
    RollType -- "1: Stores" --> Stores["@RAIDSTORES<br/>Steal top warehouse cargo (horses/muskets arm tribe)"]
    RollType -- "2: Burn" --> BurnCheck{"Has Fort or (diff<=1 and turn<(2-diff)*40)?"}
    BurnCheck -- Yes --> Fail
    BurnCheck -- No --> Burn["@RAIDBURN<br/>Destroy highest-priority non-essential building"]
    RollType -- "3: Ship" --> ShipCheck{"Docked ship & no Fortress?"}
    ShipCheck -- Yes --> Ship["@RAIDSHIP<br/>Damage docked ship & send to repair port"]
    ShipCheck -- No --> Gold
    RollType -- "4: Gold" --> Gold["@RAIDGOLD<br/>Plunder rand(50, gold*pop/(totalPop+1)+10)<br/>(downgraded if Stockade present)"]
    Burn -- "No buildings left" --> Scalp["@RAIDSCALP<br/>Scalp/plunder settlement fallback"]
    Stores --> ResetAlarm["Reset homeVillage.alarm[targetNation] = 0"]
    Burn --> ResetAlarm
    Scalp --> ResetAlarm
    Ship --> ResetAlarm
    Gold --> ResetAlarm
    Fail --> ResetAlarm
    Wreak --> ResetAlarm
```

### 2.6 Native Diplomatic Encounters (`OVL15:0182`, `022e`, `0664`)

1. **First Contact Encounter (`@INDIANWELCOME` / `@INDIANBOW` / `@INDIANTREATY`):**
   - Triggered the first time the human player meets each tribe (`meeting[nation].met & 0x20` transitions `0 -> 1`, whether discovered by a moving human ground unit or an approaching brave, and even after the one-time `MeetingTheNatives` woodcut has already been displayed). Sets the Met bit `0x20` and clamps initial tribal aggression to $\le 20$.
   - Shows `@INDIANWELCOME` (`%STRING0 = tribeAdj`, `%NUMBER0 = capitalPop`, `%STRING1 = capitalLabel`, Portrait `IND%dA%d.SS`):
     - **Option 0 (`Yes`):** Establishes peaceful contact (`aggr = max(0, aggr - 10)`). Emits **`@INDIANPEACE`** (`%STRING0 = tribePlural`, `%STRING1 = nationAdj`), and if $\text{aggr} < 25$ also emits **`@INDIANCOME`** (`%STRING0 = tribeAdj`).
     - **Option 1 (`No`):** Adds **`+100`** aggression (War state) and emits **`@INDIANSHUN`** (`%STRING0 = tribePlural`).

2. **Brave Visit to Adjacent Colony or Wagon (`@INDIANBEGFOOD`, `@INDIANGIVEFOOD`, `@INDIANGIVESTUFF`, `@INDIANCITY`, `@INDIANSCONVERT`, `@INDIANCOMMENT`, `@INDIANWAGONS`):**

| Condition | Dialog Key | Portrait | Placeholders | Interactive Options & Effects |
|---|---|---|---|---|
| **Adjacent Wagon Train + high aggr/grudge** | `@INDIANWAGONS` | `IND%dA%d.SS` | `%STRING0 = nationAdj`, `%STRING1 = tribeAdj`, `%NUMBER0 = qty`, `%STRING2 = cargoName` | Opt 0 *"Hand them over"*: loses hold to tribe & calms; Opt 1 *"Circle the wagons"*: combat / $+50$ alarm. |
| **Colony Food $< 20$ & peaceful** | `@INDIANGIVEFOOD` | `IND%dA%d.SS` | `%STRING0 = tribePlural`, `%NUMBER0 = addedFood` (`25`) | Info only: colony receives `+25` Food gift. |
| **Colony Food $> 80$ & tribe needy** | `@INDIANBEGFOOD` | `IND%dA%d.SS` | `%STRING0 = tribePlural`, `%STRING1 = colonyName`, `%NUMBER0 = askAmt` (`20`), `%NUMBER1 = colFood` | Opt 0 *"Refuse"*: $+10$ alarm (`>= 65` switches to Angry); Opt 1 *"Share food"*: transfers `20` Food and calms `alarm[targetNation]` by $-15$. |
| **Peaceful surplus at village** | `@INDIANGIVESTUFF` | `IND%dA%d.SS` | `%STRING0 = tribeAdj`, `%STRING1 = colonyName`, `%NUMBER0 = amount`, `%STRING2 = cargoName` | Selects from top-3 village surplus cargos (no Silver if `techLevel < 2`), adds gift to colony warehouse. |
| **Active Mission Convert** | `@INDIANSCONVERT` | `IND%dA%d.SS` | `%STRING0 = colonyName` | Roll chance $\frac{(\text{techLevel} + 2) \times (\text{jesuit} ? 2 : 1)}{16}$; spawns an `IndianConvert` colonist at colony. |
| **Moderate colony encroachment + uneasy** | `@INDIANCITY` | `IND%dA%d.SS` | `%STRING0 = nationAdj`, `%STRING1 = tribeAdj`, `%NUMBER0 = askAmt`, `%STRING2 = cargoName`, `%STRING3 = colonyName` | Opt 0 *"Man the stockade"*: escalates `alarm[targetNation]` & $+25$ aggr; Opt 1 *"Hand them over"*: transfers warehouse cargo (if Horses/Muskets, immediately upgrades tribe & brave!). |
| **Land overuse warning ($\text{aggr} \in [25, 49]$)** | `@INDIANCOMMENT` | `IND%dA%d.SS` | `%STRING0 = tribePlural`, `%STRING1 = colonyPlural` | Warning that colonial expansion is overusing hunting/forest lands. |

---

## 3. European AI Engine (`OVL 13`, `OVL 14`, `OVL 15`, `OVL 03`, `OVL 04`, `OVL 06`)

### 3.1 `EUR_AI_TURN` 5-Stage Pipeline (`OVL13:6d16` & `ClassicEuropeanController`)

In original MS-DOS `OVL13:6d16`, each AI-controlled European nation runs: Logistics -> Governor -> Congress -> Blackboard/Diplomacy -> Unit Tactics. In Viceroy (`ClassicEuropeanController::executeNationTurn`), the C++ 5-stage sequence executes as:
1. **Stage 1 — Colonial Interior Management (`governor_->governColony`, `OVL14:035e`):** Run the **AI Colony Governor** on every colony owned by the nation, track shortages (Food, Lumber, Tools, Trade), and record export colonies into the pickup queue.
2. **Stage 2 — Continental Congress Nomination & Election (`evaluateFoundingFatherElection`):** When `nextFoundingFather == -1`, nominate the highest-weighted eligible Founding Father for the current century (`weight1500` / `weight1600` / `weight1700` modified by personality traits), and elect when threshold is reached.
3. **Stage 3 — Europe Economy & Fleet Logistics (`logistics_->manageEuropeAndSubsidies`, `OVL13:5c8c`):** Collect royal subsidy, procure warships/transports/artillery, recruit & arm units in Europe (`passageCost = 80 + recruitCount * 20`, rotating `recruit[2]` with `FreeColonist`), sell imported cargo, and dispatch Europe ships westward.
4. **Stage 4 — Strategic Blackboard, Goal Matching & 2-Pass Unit Decision Engine (`tactics_->executeContinentalTactics`, `OVL13:09de`, `AI1..AI19`):** Compute continent postures, populate `AIGoal` targets, execute the 2-pass unit loop with the `> 20` step runaway guard:
   - **Pass 0:** Heavy/logistics/transport units first (`UnitType::WagonTrain (12)`, `Treasure (10)`, `Artillery (11)`, and Ships `13..18`).
   - **Pass 1:** Land colonists, scouts, pioneers, missionaries, soldiers, dragoons, regulars, cavalry.
5. **Stage 5 — Turn Diplomacy Evaluation (`diplomacy_->evaluateTurnDiplomacy`, `OVL15`):** Evaluate bilateral AI-vs-AI diplomacy, border posture, and AI Independence checks (`OVL03:1e64`).

---

### 3.2 Strategic Blackboard & Goal Matching (`OVL13:0000..03a4`, `09de`)

1. **Data Structures:**
   - **Blackboard Goal & Posture State (`NationAIState::goals`, `NationAIState::continents`):** Tracks per-turn `AIGoal` targets (`AIGoalType`, `continentId`, `targetX`, `targetY`, `targetEntityIdx`, `priority`, `assignedUnitIdx`, `desiredAIOrder`) alongside per-continent `ContinentSummary` postures (`Uncontested`, `Peaceful`, `Cautious`, `Defensive`, `Aggressive`, `REFInvasion`).

2. **Goal Types & `NAMES.TXT @UNIT` 8-Bit Role Flag Bitmask Matching:**
   At `0x4dd8d`, DOS checks `(1 << goalType) & unitInfo.aiFlags`:

   | `goalType` | Purpose | Matching `@UNIT` Capability Flag |
   | :---: | :--- | :--- |
   | `0` | **Naval Patrol / Blockade Reserve** | `isNaval` (ships) |
   | `1` | **Naval Cargo / Colony Shuttle** | `canTransport` (Caravel, Merchantman, Galleon — requires ship transport tag `0x04`) |
   | `2` | **Military Escort** | `canEscort` |
   | `3` | **Colony Garrison Defense** | `canDefend` |
   | `4` | **Offensive Attack / Siege Target** | `canAttack` |
   | `5` | **Explore Uncharted / Rumors** | `canExplore` |
   | `6` | **Settle / Found Colony Site** | `canSettle` |
   | `7` | **Amphibious Invasion / Navy War** | `canInvade` (`Caravel`, `Frigate`, `Man-O-War` — requires invasion tag `0x08`) |

   **Assignment Cost:** Unit chooses goal maximizing $\text{priority}$ while minimizing $\frac{\text{distance} \times (\text{existingLoad} + 1)}{\text{priority} + 1}$ (ensuring a goal's current assignees don't exceed $\frac{3}{2} \times \text{priority}$ relative to target demand).

---

### 3.3 Colony Expansion Desire & `AI5` Site Evaluation Heuristic (`OVL13:03ce..0653`, `OVL13:20e8 AI5`)

#### 1. Empire Colony Expansion Desire (`OVL13:03ce`)
Returns $D_{\text{empire}} \in [0, 8]$:
- If total colonies on map $\ge 48$: $D_{\text{empire}} = 0$ (hard AI map cap).
- If AI has $< 1$ colony: $D_{\text{empire}} = 8$ (urgent).
- Else compute target based on total population $P_{\text{tot}}$, colony count $C$, free units $U_{\text{free}}$, and leader's `expansionist` trait $E \in \{-1, 0, +1\}$:
  $$D_{\text{base}} = \frac{P_{\text{tot}} - C}{4 - E}$$
  Smoothed halfway toward $U_{\text{free}} / 2$ (using average step toward $\lfloor U_{\text{free}}/2 \rfloor$).
- **Perfectionist Size Check:** Ideal average colony pop threshold $T_{\text{pop}} = 7 - 3E$ (Raleigh $-1 \Rightarrow 10$, Cartier $+1 \Rightarrow 4$, Columbus/De Ruyter $0 \Rightarrow 7$). If existing average colony size $< T_{\text{pop}}$, reduce desire by $(T_{\text{pop}} - \text{avgPop}) \times C$ and clamp to $\ge 0$.

#### 2. Per-Continent Expansion Desire (`OVL13:0490`)
- Ideal capacity $K_{\text{cont}} = \lfloor \text{continentLandTiles} / 12 \rfloor$.
- $+1$ if $K_{\text{cont}} > \text{totalEurColoniesOnContinent}$, $-1$ if $<$, $+2$ if total equals capacity, $+4$ if own nation currently has $0$ colonies on that continent.

#### 3. Unit Founding Readiness Modifier (`OVL13:052a`)
- Starts from distance to nearest own colony ($\lfloor d/5 \rfloor - 1$, or $2$ if same continent has none).
- Type modifiers: `Pioneer (+2)`, `Soldier (-2)`, `Dragoon (-3)`, `Colonist (-2)`, non-Colonist specialist (`-2`), Indentured Servant / Petty Criminal / Indian Convert (`-20` — discouraged from wasting specialties unless stranded).
- Adds $\lfloor (\text{turn} - \text{lastFoundedTurn}) / 16 \rfloor$ if continent needs expansion; clamped $\le 0$ until threshold reached (`>= 0`).

#### 4. `AI5` Colony Site Evaluation (`0x4e8d6..0x4ede8`)
Scans candidate settle radius around the Colonist/Pioneer:
1. **Hard Exclusions:**
   - Must be on same continent, passable land, **not** Mountains (`terrain == 0x1b`), **not** already containing a tribe or colony, and **no colony within octagonal distance $\le 2$** (`TOONEAR`).
   - During Revolution (`hdr.gameOptions & 0x01`), cannot found new colonies (`@NOCOLONIESEITHER`).
2. **Yield & Geographic Score:**
   - Base tile value + $3\times3$ surrounding terrain/river/prime-resource yield sum (using `NAMES.TXT` terrain weights).
   - **Coastal Port Bonus:** $+16$ (center/coastal access to ocean) for trade and ship reachability.
   - **Spacing Bonus:** $+ \text{distToNearestOwnColony}$ (and $-20$ if rival European colony is within range).
3. **Native Territory Penalty & Land Purchase:**
   - If within an Indian claim radius, deducts penalty scaled by village population, distance $(4/2/1\times)$, $\times 2$ if capital, $\div 2$ if **Peter Minuit** (`FoundingFatherId::PeterMinuit = 2`), $\div 2$ if **France** (`nation == 1`), $\div 4$ if **Spain** (`nation == 2`).
   - Upon founding, AI deducts land compensation from its treasury (if peaceful and lacking Peter Minuit) so native relations reflect fair purchase vs. encroachment.

---

### 3.4 AI Colony Governor (`OVL14:0000..035e`)

For every AI colony on each turn, the Governor executes three steps:

1. **Citizen Placement & Rebalancing:**
   - Ensure net food balance $\ge 0$ (prioritizing Expert Farmers / Fishermen / top Food tiles).
   - Assign Lumberjacks and Carpenters to maximize hammers whenever an active building/project is in progress.
   - Assign Ore Miners / Blacksmiths when tools $< 50$ or building/project requires Tools (`toolsRequired > 0`).
   - Assign remaining citizens to highest net-value cash crop + matching factory (`Rum`, `Cigars`, `Cloth`, `Coats`, `Silver`), then Elder Statesmen / Firebrand Preachers (Liberty Bells & Crosses).

2. **22-Step Recursive Prerequisite Building Priority Queue (`OVL14:0214` & `0x55818..0x55f01`):**
   If a requested target building has an unbuilt prerequisite tier or missing minimum population check, `tryBuildProject(id)` recursively substitutes the missing prerequisite first:

   | Priority Step | Project / Building ID (`NAMES.TXT`) | Conditions |
   | :---: | :--- | :--- |
   | 1 | **Docks (`6`)** | Coastal colony (`isCoastal == true`) and missing Docks |
   | 2 | **Stockade (`0`)** | Colony pop $\ge 3$ and no Stockade |
   | 3 | **Stable (`17`)** | Horses $\ge 2$ and no Stable |
   | 4 | **Warehouse (`15`) / Warehouse Expansion (`16`)** | Any cargo stock near cap and expansion missing |
   | 5 | **Custom House (`18`)** | Pop $\ge 4$ / Peter Stuyvesant / high export surplus |
   | 6 | **Schoolhouse (`12`)** | Pop $\ge 4$ and no Schoolhouse |
   | 7 | **Armory (`3`)** | Pop $\ge 1$ and no Armory |
   | 8 | **Church (`37`)** | Pop $\ge 3$ and no Church |
   | 9 | **Lumber Mill (`36`)** | Pop $\ge 3$, forest lumber available, Carpenter Shop built |
   | 10 | **Fort (`1`)** | Pop $\ge 3$ (or threatened/at war) and has Stockade |
   | 11 | **Blacksmith's Shop (`40`)** | Ore stockpile / Blacksmith present |
   | 12 | **Newspaper (`20`)** *(prereq: Printing Press `19`)* | Pop $\ge 4$ (built Printing Press at pop $\ge 1$) |
   | 13 | **College (`13`)** | Pop $\ge 8$ and has Schoolhouse |
   | 14 | **University (`14`)** | Pop $\ge 10$ and has College |
   | 15 | **Fortress (`2`)** | Pop $\ge 8$ and has Fort |
   | 16 | **Shipyard (`8`)** *(prereq: Drydock `7`)* | Coastal, Pop $\ge 8$ (Drydock at Pop $\ge 4$) |
   | 17 | **Artillery (`UNIT:11`)** | Armory built and local garrison need $> 0$ |
   | 18 | **Cash-Crop / Coat / Iron Factories** (`21..23, 24..26, 27..29, 32..34, 41`) | Highest raw surplus commodity's house $\to$ shop $\to$ factory |
   | 19 | **Cathedral (`38`)** | Pop $\ge 16$ / high church priority |
   | 20 | **Magazine (`4`) / Arsenal (`5`)** | Pop $\ge 8$ and Armory built |

3. **Local Garrison Need, Rush Buying & In-Colony Equipping (`0x55b66..0x55f01`):**
   - Computes desired defense strength from threatened continent posture and turns remaining; if hammers incomplete and colony under imminent threat (and gold sufficient), rush-buys fortifications or Artillery.
   - Uses colony warehouse Muskets (`cargo 15 >= 50`) and Horses (`cargo 8 >= 50`) to arm Colonists into **Soldiers** / **Dragoons** and **Pioneers** when local Tools $\ge 100$.

---

### 3.5 European AI Home Port & Fleet Procurement (`OVL13:5c8c`)

1. **Annual Royal AI Subsidy (`0x51c37..0x51c9b`):**
   - Let $c = \text{ownColonies}$. If $\text{turn} < 20$, $s = 0$; else $s = \lfloor (\text{year} - 1500) / 50 \rfloor + c$.
   - If $\text{year} \ge 1700$ (`0x6a4`), $s \leftarrow 2s$.
   - Multiply by `difficulty` ($0..4$): $\times 1.5$ on Governor ($3$), $\times 2.0$ on Viceroy ($4$), then multiply final amount by $4$:
     $$\Delta \text{Gold}_{\text{subsidy}} = \left\lfloor s \times \text{diffFactor} \right\rfloor \times 4$$

2. **Fleet Composition & Minimum Treasury Thresholds (`0x51d2f..0x520be`):**
   - Evaluates average rival European naval power (`0x51d4d`): `warships * 4 + merchantShips`.
   - Buys warships (**Frigates (`17`)** if lagging enemy warships; **Privateers (`16`)** when lagging raiding strength and gold $\ge 1000$ after turn `100` — boosted by **De Ruyter**) and merchant ships (**Galleons (`15`)** when carrying heavy cargo and gold $\ge 2000$ after turn `200`, otherwise **Merchantman (`14`)** or **Caravel (`13`)** when colony has no ships).
   - Buys **Artillery (`11`)** at turn $> 40$ if under-defended and cost $\le (10 - \text{difficulty}) \times 100$ allows.

3. **Europe Dock Recruitment & Arming (`0x52284..0x52a54`):**
   - For waiting Colonists in Europe (`EuropeTransitState::InEurope`):
     - Equips **Soldiers (`1`)** (`50` Muskets from European Arsenal reserve `europeMusketsReserve`, or purchased) if colonies/threats need garrisoning.
     - Equips **Dragoons (`4`)** (`50` Horses from European Stable reserve `europeHorsesReserve`, or purchased).
     - Equips **Pioneers (`2`)** (`100` Tools) when pioneer count $<$ total colonies.
     - Assigns **Missionaries (`3`)** every 7 turns after turn `50` when un-missioned tribes exist nearby.
   - Replaces recruited dock slot `recruit[2]` with `FreeColonist` in `ClassicEuropeLogistics` (classic DOS rolls `ExplorationSystem::rollRecruitProfession`).

4. **Europe Cargo Unloading, Reserve Pool & Outbound Dispatch (`0x52a55..0x52c8e`):**
   - Ships arriving in Europe sell cash crops/processed goods at European market prices (`TradeRouteSystem::applyMarketVolumeDrift`), **except**:
     - Cargo type `Muskets (15)`: unloaded into **European Arsenal Reserve Pool** (`europeMusketsReserve += ceil(qty / 50)`) rather than sold.
     - Cargo type `Horses (8)`: unloaded into **European Stable Reserve Pool** (`europeHorsesReserve += qty`).
   - Ships load waiting Dock colonists/soldiers (matching `canInvade` vs `canTransport` rules) and outbound cargo (Tools/Muskets/Trade Goods), then sail west toward the AI's primary colonial port or `lastSeaLane` (`EuropeTransitState::BoundForAmerica`).

---

### 3.6 European AI 19-Phase Unit Decision Engine (`OVL13:20e8`, `AI1..AI19`)

Every active European AI unit executes phases `AI1` through `AI19` in sequence until an action consumes its turn or finishes:

| Phase | Name / Focus | Exact Decision & State Transition Logic |
| :---: | :--- | :--- |
| **`AI1`** (`0x10`) | **Garrison / Urgent Defense** | Assigns defenders to threatened/under-defended colonies; fortifies (`kOrderFortify`) once on the target colony tile. |
| **`AI2`** (`0x11`) | **Active Colony Garrison / Militia** | Routine colony garrison duty keeping defensive presence in settled towns. |
| **`AI3`** (`0x12`) | **Distant Exploration / Rumors** | Scouts (`5`) seek adjacent/nearby unvisited Lost City Rumors and unexplored tiles. |
| **`AI4`** (`0x13`) | **Pioneering (Roads / Plow / Clear)** | Pioneers (`2`) with tools navigate to workable colony tiles and issue road (`kOrderBuildRoad`) or clear/plow (`kOrderClearPlow`) work without resetting multi-turn `turnsWorked`. |
| **`AI5`** (`0x14`) | **Settler / Establish Colony** | Colonists/Pioneers evaluate site score heuristic (`AI5`); when ready and on optimal peak site, call `UnitActionSystem::executeFoundColony`. |
| **`AI6`** (`0x15`) | **Strategic Reserve / Perimeter Guard** | Idle armed field units held ready around friendly settlements. |
| **`AI7`** (`0x16`) | **Coastal Garrison / Fortification** | Assigned to coastal colony perimeter defense (`AIBlackboard.h`). |
| **`AI8`** (`0x17`) | **Caravel / Merchantman Freight** | Transport ships (`Caravel`, `Merchantman`) pick up export cargo at colonies or deliver passengers. |
| **`AI9`** (`0x18`) | **Galleon Freight & Damage Retreat** | Damaged ships retreat toward friendly Drydock/Shipyard or Europe; healthy freighters run treasure/heavy export pickups. |
| **`AI10`** (`0x19`) | **Troopship Military Expedition** | Military sea-transport designation (`AIBlackboard.h`). |
| **`AI11`** (`0x1A`) | **Colonist Ferrier** | Colonial passenger transport designation (`AIBlackboard.h`). |
| **`AI12`** (`0x1B`) | **Warship Escort / Patrol** | Warships (`Frigate`, `ManOWar`) patrol waters and attack declared enemy vessels. |
| **`AI13`** (`0x1C`) | **Privateer / Raider** | Privateers (`16`) raid non-friendly/rival commerce shipping without formal war declaration. |
| **`AI14`** (`0x1D`) | **Offensive Field Army / Siege** | Military land units pursue `AttackColony` / `AttackUnit` goals and resolve combat against at-war targets. |
| **`AI15`** (`0x1E`) | **Amphibious Assault / REF Landing** | King's REF forces (`ManOWar`, `ToryRegular`, `ToryCavalry`, `Artillery`) driven by `executeREFInvasion`: transports land Tories near human coastal ports and assault rebel colonies. |
| **`AI16`** (`0x1F`) | **Jesuit / Firebrand Missionary** | Missionaries (`3`) path to un-missioned Native villages and call `NativeSystem::establishMission`. |
| **`AI17`** (`0x20`) | **Overland Wagon Train Hauling** | `WagonTrain (12)` transfers inland colony surpluses to coastal port warehouses. |
| **`AI18`** (`0x21`) | **High-Seas Return / Atlantic Crossing** | Ships filled to cargo capacity or marked for export sail to nearest `SeaLane` and invoke `MovementSystem::sendShipToEurope`. |
| **`AI19`** (`0x22`) | **Idle / Holding Position** | Damaged units parked for repair (`L240`) or default idle standby state (`AIBlackboard.h`). |

> [!NOTE]
> **Implementation Note (`ClassicUnitTactics`):** Actively executes `AI1`–`AI6`, `AI8`–`AI9`, and `AI12`–`AI19` directly; `kOrderAI7` (Coastal Garrison), `kOrderAI10` (Troopship), and `kOrderAI11` (Colonist Ferrier) exist as blackboard order constants whose units are handled via the general garrison (`AI1`/`AI2`) and transport (`AI8`/`AI9`) routines. Similarly, Sections 2–5 include full MS-DOS `OVL12`–`OVL16` reference formulas alongside the core implemented `Viceroy::AI` strategies.
---

### 3.7 Royal Expeditionary Force (REF) & Tory / Intervention Mechanics (`OVL 06`, `OVL 13`)

1. **REF Activation & Turn Execution:**
   - Upon human Declaration of Independence (`state.isRevolution() == true`), the withdrawn nation slot (`SaveGameHeader::kingRefNation`, formerly `hdr[0x538a]`) directs REF units (`UnitType::ToryRegular=6`, `ToryCavalry=8`, `Artillery=11`, `ManOWar=18`).
   - **Seizure on Declaration (`@SEIZURELAND`, `@SEIZURESEA`, `0x3c746`):** All human ships and land colonists currently in Europe or on the High Seas are seized immediately.
   - **Tory Uprising (`@TORYUPRISING`, `0x3c8da`):** Disgruntled Tory militias (`ToryRegular`/`ToryCavalry`) rise near colonies where Sons of Liberty $\le 70\%$.
   - **REF Invasion Waves (`@INVASION`, `0x3cbb6`):** Deploys Man-O-Wars loaded with Regulars, Cavalry, and Artillery from `header.expeditionaryForce[0..3]`. `executeREFInvasion` (`AI15`) directs REF Man-O-Wars to land forces on unblocked coastal tiles adjacent to human port colonies and assaults weakly defended rebel settlements first (prioritizing coastal ports to cut off overseas trade/defeat conditions `@LOSING1`, `@LOSING2`, `@LOSING3`).
   - **Ambush Hint (`@AMBUSHHINT`):** Reminds human player that colonial regulars receive terrain ambush bonuses when defending/attacking Crown forces outside colonies.
   - **Foreign Intervention (`@CONSIDER`, `@INTERVENE`, `@INTERVENTION`, `@FRIEND`, `0x3d30e..0x3d7b0`):** Once post-declaration bells reach $75\%$ of `interventionThreshold`, prompts `@CONSIDER`; at threshold, allies intervene (`@INTERVENTION` + donated naval/ground force `@INTERVENE`) targeting REF Man-O-Wars and assisting colonial siege relief.

---

## 4. European Diplomacy & Macro-Historical Events (`OVL 03`, `OVL 04`, `OVL 06`, `OVL 15`)

### 4.1 Power Ratio & War Willingness Evaluator (`OVL15:10ec`)

Before initiating war against target European nation $B$ (`ourNation = A`):
- **Hard Blocks (`willingness = false`):**
  - Target $B$ is independent (`nationFlags & kNationFlagIndependent`) during early checks, OR `turn < 40`, OR (Target $B$ is human and has **Benjamin Franklin** `father 19`).
  - Also considers King's forced-war flag (`relFlags & 0x10`).
- **Military Power Ratio Threshold:**
  Let $P_A, P_B$ be military strengths, $W_A$ = count of existing wars fought by $A$, and $A_{\text{lead}} \in \{-1, 0, +1\}$ = leader's `aggressive` trait:
  $$\text{WillingToFight}(A \to B) \iff \frac{P_A \times 4}{\max(1, P_B)} \ge W_A + 4 - A_{\text{lead}} + \Delta_{\text{personality}}$$
  *(Notice higher `aggressive` ($+1$) lowers the required power ratio from $4:1$ to $3:1$, while De Ruyter ($-1$) demands $5:1$!)*

### 4.2 AI-vs-AI Diplomacy Tick (`OVL15:13b0`)

Every 3 turns, each distinct AI pair $(A, B)$ with `(A + B + turn) % 3 == 0` (when both are active Europeans `control == 1` and neither is the REF slot):
- If both have met (`0x20`), have no treaty (`!(0x40)`), and not at war: evaluates Peace Treaty probability $\to$ signs Peace (`setPeaceTreaty`), emits **`@SIGNTREATY`** (`%STRING0 = nationA_adj`, `%STRING1 = nationB_adj`, Advisor `MSS2.SS`).
- If active Peace Treaty (`0x40`) and `WillingToFight(A -> B)` triggers with high border friction/power edge: cancels treaty (`clearPeaceTreaty`), emits **`@CANCELPEACE`**, or escalates directly to War (`setWar`) emitting **`@DECLAREWAR`** (`%STRING0`, `%STRING1`, Advisor `MSS2.SS`).

### 4.3 European Diplomacy Audience State Machine (`OVL15:153e`)

Triggered when human meets a rival colony/unit or opens an audience via Foreign Affairs / Scout Meet Mayor:

```mermaid
stateDiagram-v2
    [*] --> GraceOrFranklinCheck
    GraceOrFranklinCheck --> Greeting: Always
    note right of GraceOrFranklinCheck
        If Benjamin Franklin owned: zero hostile demand, boost peace.
        Early grace: turn < (10 - difficulty) * 10 unless grudge flag!
    end note

    Greeting --> SequentialDemands: "@HELLOFIRST / @HELLOAHOY / @HELLOMEEK / @HELLOMANLY / @HELLOUSA"
    SequentialDemands --> CheckApostates: "Human allied with AI's enemy?"
    CheckApostates --> CheckHeathen: "@APOSTATES / @APOSTATESUSA"
    CheckHeathen --> CheckPiracy: "@HEATHEN / @HEATHENUSA (AI at war with tribe)"
    CheckPiracy --> CheckSieges: "@PIRACY / @PIRACYUSA (human Privateers nearby)"
    CheckSieges --> CheckTribute: "@SIEGES / @SIEGESUSA (human troops outside AI colonies)"
    CheckTribute --> CheckGoods: "@TRIBUTE / @TRIBUTEUSA (gold demand, halved by Franklin)"
    CheckGoods --> TreatyCheck: "@WANTSTUFF / @WANTSTUFFUSA (cargo reparations)"

    TreatyCheck --> DemarcationOffer: "Not yet at peace & willing (@WORTHY)"
    TreatyCheck --> RejectProvoke: "Hostile & refuses peace (@PROVOKE / @RID / @RIDUSA)"
    TreatyCheck --> PeaceMenu: "Peace Treaty already active"

    DemarcationOffer --> PeaceMenu: "Yes -> Sign Peace Treaty (@PEACEMEEK / @PEACEMANLY / @PEACEUSA)"
    DemarcationOffer --> MeekBribeOffer: "No & AI weaker/meek (@GIVECASH)"
    DemarcationOffer --> DeclareWar: "No & AI strong (@WARMEEK / @WARMANLY)"
    MeekBribeOffer --> PeaceMenu: "Accept Gold Bribe -> Sign Peace"
    MeekBribeOffer --> DeclareWar: "Refuse Bribe -> War"

    PeaceMenu --> Done: "Opt 0: Go in peace"
    PeaceMenu --> DemandWithdrawal: "Opt 1: Withdraw troops (@NOTHINGWITHDRAW / @WITHDRAW / @NOTWITHDRAW / @MAYBEWITHDRAW)"
    PeaceMenu --> ThreatenAI: "Opt 2: Threaten (@GIFTS / @PROVOKE / @THREATS)"
    PeaceMenu --> SuggestAlliance: "Opt 3: @MILITARY -> Pick Target"

    SuggestAlliance --> NoContact: "AI hasn't met target (@NOCONTACT)"
    SuggestAlliance --> AlreadyAtWar: "AI already at war (@ALREADYSMITE)"
    SuggestAlliance --> BribePrompt: "@SMITEINDIANS / @SMITEEUROPE (%NUMBER0$ cost)"
    BribePrompt --> InsufficientFunds: "Gold < cost (@UNFORTUNATE)"
    BribePrompt --> ExecuteAlliance: "Pay -> @MERCENARY + AI declares war on target!"
```

#### Exact Audience Formulas (`OVL15:153e`, `3947..4200`)
- **Dialog Dialect Selection:** Whenever the AI nation has achieved independence (`NationData::nationFlags & Colonize::kNationFlagIndependent`), all prompts automatically switch to the `*USA` suffix variants (`@HELLOUSA`, `@APOSTATESUSA`, `@HEATHENUSA`, `@PIRACYUSA`, `@SIEGESUSA`, `@TRIBUTEUSA`, `@WANTSTUFFUSA`, `@RIDUSA`, `@PEACEUSA`) using `@INDEPENDENT` names!
- **Treaty Cooldown on Signature/Break (`0x597fc..0x5983f`):**
  $$\text{cooldownTurns} = \begin{cases} 6 - \text{difficulty}, & \text{with Benjamin Franklin} \\ 2 \times (6 - \text{difficulty}), & \text{without Benjamin Franklin} \end{cases}$$
- **Alliance Mercenary Cost (`@SMITEINDIANS` / `@SMITEEUROPE`, `0x595ec..0x597e4`):**
  $$\text{BribeGold} = 50 \times \text{clamp}\!\left(\left\lfloor \frac{\text{factor} \times \text{treasuryRatio}}{50} \right\rfloor,\ 10,\ 200\right)$$
  (Yields **$500$–$10,000\$$**, **halved** if human owns Benjamin Franklin `father 19`.) Upon payment, sets war against the target nation, sets grudge bit `0x02`, awards treasury to the hired ally, and shows **`@MERCENARY`**.

---

### 4.4 Naval Patrol, Scout Foreign Colony & Foreign Colony Trade (`OVL15:317e`)

1. **Naval Patrol Interception (`@SHIPRUN`, `@SHIPSLOW`, `OVL15:317e`):**
   - When a moving ship steps near a hostile foreign warship's 1-tile patrol zone (`CombatSystem::isBlockedByPatrolZone`):
     - If evasive/outpaced: **`@SHIPRUN`** (Naval Advisor `MSS0.SS`, ship evades).
     - If intercepted / slowed: **`@SHIPSLOW`** (`%STRING0 = foreignNation`, `%NUMBER0` speed cost).

2. **Scout Entering Foreign Colony (`@SCOUTCOLONY`, `0x59b80..0x5a119`):**
   When a Scout (`5`) moves onto an un-allied or peaceful rival European colony:
   - Presents **`@SCOUTCOLONY`** (`%STRING0 = colonyName`, Advisor `MSS3.SS`) with 4 options:
     - **Option 0 (`Meet With Mayor`):** Blocked during War of Independence (`@NOMAYORSDURINGREV`, `MSS1.SS`). Otherwise opens European Diplomacy Audience (`initiateAudience`).
     - **Option 1 (`Infiltrate Colony`):** Computes capture threshold:
       $$T_{\text{capture}} = (\text{fortLevel} + 6) \times \begin{cases} 1, & \text{if } \text{profession} == \text{SeasonedScout (22)} \\ 2, & \text{otherwise} \end{cases}$$
       Rolls $r = \text{rand}(1, 36)$:
       - **If $r \le T_{\text{capture}}$ (Captured):** Removes scout unit! Human loses scout and sees **`@LOSTOURSCOUTS`** (`%STRING0 = enemyNation`, `%STRING1 = colonyName`, `MSS3.SS`). Target AI (or defending human against AI scout) gains $50$ Horses into colony stock and sees **`@LOSTTHEIRSCOUTS`**.
       - **Else (Success):** Updates `ColonyData::seenPopulation[humanNation]` and `seenFortLevel[humanNation]`, reveals the $3\times 3$ Fog of War around the colony, consumes the scout's movement points (`moves = 255`), and clears `lastOutcomeDialog` without emitting a separate spy modal.
     - **Option 2 (`Attack Colony`):** Blocked during War of Independence (`@NOWARSDURINGREV`); otherwise triggers combat/treaty confirmation (`@HAVETREATY`).
     - **Option 3 (`Nothing`):** Cancels action.

3. **Ship / Wagon Foreign Colony Trade (`0x5a11c..0x5a572`):**
   When a human merchant Ship (`13..15`, or any foreign trader) or Wagon Train (`12`) enters a foreign European colony:
   - If at war or unmet (`!(flags & 0x40)`): **`@TRADEATWAR`** (blocked).
   - If human does **not** own **Jan de Witt** (`FoundingFatherId::JanDeWitt = 4`): **`@TRADEMERCANTILISM`** (`%STRING0 = homeKingTitle`, Advisor `MSS2.SS`, trade forbidden).
   - If carrier has `holdsOccupied == 0`: **`@TRADENOCARGO`**.
   - Else evaluates offered cargo hold value against destination colony's nation prices (halved if tension bit `0x02`, slight tax/markup variance by difficulty). Searches destination colony's non-boycotted warehouse stocks ($\le 100$ tons) for a profitable barter return goods match:
     - No desired match found $\to$ **`@TRADENOWANT`** (`%NUMBER0 = offeredAmt`, `%STRING0 = offeredCargo`).
     - Match found $\to$ **`@TRADEWITH`** (`%NUMBER0 = returnAmt`, `%STRING0 = returnCargo`, `%NUMBER1 = offeredAmt`, `%STRING1 = offeredCargo`, `%NUMBER2 = cashAlt`):
       - **Option 0:** Barter goods directly.
       - **Option 1:** Receive `%NUMBER2$` gold directly from foreign treasury.
       - **Option 2:** Decline trade.

---

### 4.5 Macro-Historical AI Events (`OVL 04`, `OVL 06`, `OVL 03`)

1. **King's European Wars (`@KINGNEWWAR`, `OVL04:5896`, `0x35cb6..0x35f6d`):**
   - Applies to human nation (`control == 0`) when **not** owning **Benjamin Franklin** (`father 19`).
   - Earliest turn check: $(\text{difficulty} + 2) \times \text{turn} \ge 800$.
   - Selects a non-independent, already-met AI European rival with peace treaty (`0x40`) and no active war where rival holds comparable/stronger colonies.
   - Roll threshold: `rand(0, (warCount + 2)*2 - peaceCount) * 20` vs `difficulty`.
   - **Effects:**
     - Royal grant gold $= \min((5 - \text{diff}) \times 500,\ (\text{diff} + 1) \times 100 + 25 \times \max(0, \text{rivalPop} - \text{ourPop}))$.
     - Royal Veteran Soldiers placed on Europe docks $= \min(6 - \text{diff},\ 1 + \max(0, \text{rivalPop} - \text{ourPop}) / 8)$.
     - Breaks Peace Treaty (`clear 0x40`), sets forced King's War bit (`0x10`), records turn in `nationRelation[target]`.
     - Displays **`@KINGNEWWAR`** (`%STRING0 = GREATLEADER`, `%STRING1 = playerName`, `%STRING2 = targetNation`, `%NUMBER0 = gold`, `%NUMBER1 = vetCount`).

2. **Royal Tax & Imperial Event Decrees (`OVL04:0x35f6e..0x361d6`):**
   - Periodic royal decree interval shrinking by year and higher difficulty (`18 -> 15 -> 12 -> 9`, minus `2 * max(0, diff - 2)`), skipped if tax $> 85\%$.
   - Rolls weighted score $\text{roll} \in \text{rand}(1, 1000) + \text{adjust}(\text{gold}/100, \text{turn}/30, \text{pop}, \text{tax})$:
     - $< 100$: **`@KINGVICTORY`** — lowers tax by $2..5\%$.
     - $< 650$ (and wife ordinal $< 30$): **`@KINGWIFE`** — raises tax by $+1\%$ (increments royal wife ordinal).
     - $< 950$: **`@KINGWAR`** — raises tax by $+2\%$.
     - $< 1100$: **`@KINGNAVACT`** — raises tax by $3..4\%$.
     - $\ge 1100$: **`@KINGSTAMPACT`** — raises tax by $5..8\%$.

3. **War of the Spanish Succession (`OVL06:0d3c`, `0x3c46c..0x3c745`):**
   - Triggered when colonial development reaches post-early-era Succession milestone (`2+` active AI powers, when European succession war resolves):
   - Scores every active AI nation:
     $$\text{SuccessionScore}(n) = 3 \times \text{militaryStrength}[n] + 2 \times \text{colonyCount}[n] + \text{totalPopulation}[n]$$
   - Weakest AI cedes **all** colonies (resetting rebel sentiment dividend/divisor), **all** on-map units, **all** active Indian village missions (`tribe.mission`), and FoW / territory reveals to Strongest AI.
   - Weakest AI marked `PlayerControl::Withdrawn (2)` and its nation index is stored in `SaveGameHeader::kingRefNation` (formerly DOS `hdr[0x538a]`, reserved for the King's REF during Revolution).
   - Emits **`@SUCCESSION`** (`%STRING0 = loserCountry`, `%STRING1 = loserHomeColonyName`, `%STRING2 = winnerNationality`, `%STRING3 = loserNationality`, Advisor `MSS2.SS`).

4. **AI Rival Independence (`OVL03:1e64`, `0x2f608..0x2f831`):**
   - Evaluated each turn for every non-withdrawn, non-independent AI European nation (`!(nation.nationFlags & Colonize::kNationFlagIndependent)`):
   - Computes AI supporter count:
     $$\text{aiRebels} = \min\!\left(100,\ \left\lfloor \frac{\text{totalPop} \times \text{aiRebelPct}}{100} \right\rfloor\right)$$
     and required independence threshold:
     $$\text{requiredRebels} = (8 - \text{difficulty}) \times 10 \quad (\text{Discoverer } 80 \dots \text{Viceroy } 40)$$
   - **If $\text{aiRebels} \ge \text{requiredRebels}$:**
     - Sets Independent Republic flag `nation.nationFlags |= Colonize::kNationFlagIndependent`.
     - Renames `player.country` dynamically from `NAMES.TXT @INDEPENDENT` (`United States of America`, `Republic of Quebec`, `Republic of Mexico`, `Republic of Surinam`).
     - Signs Peace with all European powers (clears hostility).
     - Emits **`@OTHERGRANTED`** (`%STRING0 = oldCountry`, `%STRING1 = oldColonyName`, `%STRING2 = leaderName`, `%STRING3 = newIndependentName`).
   - **If $\text{aiRebels} \ge \text{requiredRebels} - 20$ and rising above last alert:** Emits **`@OTHERMIGHT`** (`%NUMBER0 = aiRebels`, `%NUMBER1 = totalPop`, `%NUMBER2 = requiredRebels`, Advisor `MSS2.SS`).
   - **If $\text{aiRebels}$ drops $> 5$ below last reported count:** Emits **`@OTHERLESS`**.

---

## 5. Complete Message Box & User Interaction Inventory

Every AI/Diplomatic prompt triggered by the engine maps cleanly to a `GAME.TXT` section key, advisor/native portrait asset, placeholder bindings, and interactive choice handler:

| Category | `GAME.TXT` Key(s) | Portrait / Advisor | Primary Placeholders | Options / Outcome |
|---|---|---|---|---|
| **Native Contact** | `INDIANWELCOME` | `IND%dA%d.SS` | `S0` tribe, `N0` pop, `S1` level | `Yes` $\to$ `INDIANPEACE` + `INDIANCOME`; `No` $\to$ `+100` aggr + `INDIANSHUN` |
| **Native Beg Food** | `INDIANBEGFOOD` | `IND%dA%d.SS` | `S0` tribe, `S1` colony, `N0` ask (`20`), `N1` have | `Refuse` $\to$ `+10` alarm; `Share` $\to$ `-15` alarm & transfer `20` food |
| **Native Gift** | `INDIANGIVEFOOD`, `INDIANGIVESTUFF` | `IND%dA%d.SS` | `S0` tribe, `S1` colony, `N0` amt (`25`), `S2` cargo | Info: `+25` food gift when stock `< 20` or surplus cargo added |
| **Native Demand** | `INDIANCITY`, `INDIANWAGONS` | `IND%dA%d.SS` | `S0` nation, `S1` tribe, `N0` amt, `S2` cargo, `S3` colony | `Pay` $\to$ cool alarm (arms brave on Muskets/Horses); `Refuse` $\to$ max alarm / combat |
| **Native Convert / Warn / Grudge / Extinct** | `INDIANSCONVERT`, `INDIANCOMMENT`, `INDIANSURPRISE`, `INDIANGRUDGE`, `INDIANBURN`, `EXTINCT` | `IND%dA%d.SS` / `MSS1.SS` / `MSS3.SS` | `S0..S2` tribe/colony/nation | Convert spawned, surprise alert, Tory alliance war, or tribe eliminated |
| **Indian Colony Raid** | `RAIDNOTHING`, `RAIDSTORES`, `RAIDBURN`, `RAIDSCALP`, `RAIDSHIP`, `RAIDGOLD`, `RAIDWREAK` | `MSS5.SS` / `MSS3.SS` | `S0` tribe, `S1` colony, `S2` cargo/bldg/ship, `S3` aiNation, `N0` gold | Stores/Gold/Ship raid, building burn (`RAIDSCALP` fallback if none), or repulsed |
| **Euro Greeting** | `HELLOFIRST`, `HELLOAHOY`, `HELLOMEEK`, `HELLOMANLY`, `HELLOUSA` | `MYR%d.SS` | `S0` player, `S1` colonyName, `S2` leader, `S3` deed | Advances to Audience Demand queue |
| **Euro Demands** | `APOSTATES`/`USA`, `HEATHEN`/`USA`, `PIRACY`/`USA`, `SIEGES`/`USA`, `TRIBUTE`/`USA`, `WANTSTUFF`/`USA`, `PROVOKE`, `RID`/`USA` | `MYR%d.SS` | `S0..S3`, `N0` gold/qty | Refusal raises tension/breaks peace; Compliance pays/withdraws/allies |
| **Euro Treaty & Peace** | `WORTHY`, `GIVECASH`, `WARMEEK`, `WARMANLY`, `PEACEMEEK`, `PEACEMANLY`, `OLDPEACEMEEK`, `OLDPEACEMANLY`, `PEACEUSA` | `MYR%d.SS` | `S0..S3`, `N0` bribeGold | Sign/reject partition, take bribe, or enter 4-option Peace Menu |
| **Euro Peace Actions** | `WITHDRAW`, `NOTWITHDRAW`, `MAYBEWITHDRAW`, `NOTHINGWITHDRAW`, `GIFTS`, `THREATS`, `MILITARY`, `NOCONTACT`, `ALREADYSMITE`, `SMITEINDIANS`, `SMITEEUROPE`, `UNFORTUNATE`, `MERCENARY` | `MYR%d.SS` | `S0..S1`, `N0` bribe/gift gold | Troop pullback, tribute extortion, or hiring AI mercenary war (`500..10000` gold) |
| **AI-vs-AI & Capture** | `SIGNTREATY`, `CANCELPEACE`, `DECLAREWAR`, `LOOTFOREIGN` | `MSS2.SS` | `S0` nationA, `S1` nationB, `N0` gold | Broadcasts diplomatic shift or captured Treasure gold |
| **Patrol & Scout** | `SHIPRUN`, `SHIPSLOW`, `SCOUTCOLONY`, `NOMAYORSDURINGREV`, `LOSTOURSCOUTS`, `LOSTTHEIRSCOUTS` | `MSS0.SS` / `MSS3.SS` | `S0` colony/nation, `S1` colony, `N0` horses (`50`) | Evade/slow ship, Mayor audience, Spy infiltration (`1..36`), or Capture |
| **Foreign Trade** | `TRADEATWAR`, `TRADEMERCANTILISM`, `TRADENOCARGO`, `TRADENOWANT`, `TRADEWITH` | `MSS2.SS` / `MYR%d.SS` | `S0/N0` buy, `S1/N1` sell, `N2` cash | Barter cargo, take gold, or decline |
| **King & Macro Events** | `KINGNEWWAR`, `KINGVICTORY`, `KINGWIFE`, `KINGWAR`, `KINGNAVACT`, `KINGSTAMPACT`, `SUCCESSION`, `OTHERMIGHT`, `OTHERLESS`, `OTHERGRANTED` | `MSS2.SS` / `KING.SS` | `S0..S3`, `N0..N2` | Royal forced war + vets, tax decree, Succession cession, AI republic birth |

---

## 6. Modular C++ Architecture (`Viceroy::AI`)

To support runtime swapping and fine-tuning of AI personalities and decision heuristics without modifying core engine flows, Epic 8 separates responsibilities cleanly under `src/viceroy/include/game/ai/` and `src/viceroy/src/game/ai/`:

| Design Pattern | Classes / Interfaces | Extensibility Role |
|---|---|---|
| **Strategy + Profile + Builder + Registry** | `IEuropeanPersonality`, `INativePersonality`, `EuropeanPersonalityProfile`, `NativePersonalityProfile`, `EuropeanPersonalityBuilder`, `NativePersonalityBuilder`, `AIPersonalityRegistry` | Encapsulates every trait and scalar weight; provides stock `ClassicEuropeanPersonality` (from `NAMES.TXT @LEADERNAME`), `ClassicNativePersonality` (from `@TRIBES`), 11 registered presets (`classic`, `classic_english`, `classic_french`, `classic_spanish`, `classic_dutch`, `peaceful_builder`, `hyper_aggressive`, `colonial_merchant`, `classic_native`, `peaceful_native`, `hostile_native`), and virtual scoring/alarm override hooks (`adjustSiteScore`, `getBuildingPriorityWeight`, `getWarDispositionModifier`, `adjustAlarmDelta`, `getRaidAggressionScore`). |
| **Sub-Strategy Interfaces** | `ISiteEvaluator`, `IColonyGovernor`, `IEuropeLogisticsStrategy`, `IUnitTacticsStrategy`, `IEuropeanDiplomacyStrategy`, `INativeDiplomacyStrategy`, `INativeTribeController`, `IEuropeanNationController` | Every major AI domain (`ClassicSiteEvaluator`, `ClassicColonyGovernor`, `ClassicEuropeLogistics`, `ClassicUnitTactics`, `ClassicDiplomacyStrategy`, `ClassicNativeController`, `ClassicEuropeanController` executing the 5-stage `EUR_AI_TURN` pipeline) implements an abstract interface receiving `AIContext` (`GameState`, `GameData`, `AIBlackboard`, `IAIRandomSource`, `IAIEventSink`) and can be replaced or mocked in tests. |
| **Blackboard** | `AIBlackboard`, `NationAIState`, `TribeAIState`, `AIGoal`, `ContinentSummary`, `ContinentPosture` | Tracks per-continent postures (`Uncontested`, `Peaceful`, `Cautious`, `Defensive`, `Aggressive`, `REFInvasion`), `AIGoal` targets, European reserves, 4-nation village alarms, and bilateral diplomatic state/cooldowns without altering binary `SaveGame` structs. |
| **Observer / Collector** | `IAIEventSink`, `CollectingAIEventSink`, `AIDiplomacyPrompt`, `AIMoveEvent`, `AITurnReport` | Decouples AI simulation from SDL/UI completely. `AIMoveEvent` records pre/post snapshots, combat flags, and `visibleToHuman` computed via `AITurnManager::isForeignMoveVisibleToPlayer` (`VICEROY.EXE` `0x03f15a..0x03f2aa`, `0x007156`, `0x006ec0`: requires Cheat → Reveal Map, Chebyshev distance $\le 1$ from either move endpoint to a human colony or on-map non-REF human unit, or distance $\le$ `GameState::getForeignMoveSightRadius()` (`foreign_move_sight_radius`, default `1 tile`) when explored—Layer 3 permanent map exploration alone does not make distant moves visible—with `showIndianMoves`/`showForeignMoves` gating non-combat moves and combat always shown). `AIDiplomacyPrompt::afterMoveIndex` interleaves prompts at the exact move where they occurred during `GameScreen` sequential faction playback (`Native 0..7` $\to$ `European 0..3` $\to$ `REF` $\to$ `MacroEvents`), recentering via a 2-tile viewport margin (`0970:02f0`) and sliding only visible moves, while `AIDiplomacyPrompt::dismissOptionIndex` identifies the safe ESC/dismissal option (`SIEGESUSA`, `SCOUTCOLONY`, `TRADEWITH`). |
| **Dependency Injection (RNG)** | `IAIRandomSource`, `StdRandomSource`, `DeterministicRandomSource` | Enables 100% reproducible unit tests and exact probability branch assertions alongside live non-deterministic play. |
| **Facade** | `AITurnManager` | Single orchestrator coordinating Native Turn, European Nations `0..3`, Macro-Events, and interactive diplomacy entry/resolution points (`TurnSystem::advanceTurn(..., &aiManager)`). |
