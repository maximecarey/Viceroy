# Sid Meier's Colonization (1994) — Complete Game Formulas & Engine Rules Reference

This document provides the definitive mathematical formulas, algorithms, threshold curves, and numerical rules required to faithfully re-implement the original *Colonization* (1994) game engine in **Viceroy**.

> [!IMPORTANT]
> **Data-Driven Implementation Policy:**
> While this reference document details the canonical engine formulas, all input coefficients (base terrain yields, building costs, unit movement and combat ratings, commodity pricing, leader traits) **must be queried dynamically at runtime from original game assets (`NAMES.TXT`, `GAME.TXT`, `PEDIA.TXT`) via [`Colonize::GameData`](../src/colonize/include/colonize/GameData.h)**. Never hardcode these values into C++ logic.
> For the actionable work breakdown and user stories, see [Gameplay Mechanics: Epics & User Stories](gameplay-mechanics-epics-stories.md).

---

## Table of Contents

1. [Turn & Calendar Mechanics](#1-turn--calendar-mechanics)
2. [Colony Food, Growth & Starvation](#2-colony-food-growth--starvation)
3. [Tile Resource Yields & Improvements](#3-tile-resource-yields--improvements)
4. [Manufacturing & Production Efficiency](#4-manufacturing--production-efficiency)
5. [Sons of Liberty (SoL) & Tory Sentiment](#5-sons-of-liberty-sol--tory-sentiment)
6. [Crosses, Religious Freedom & Immigration](#6-crosses-religious-freedom--immigration)
7. [Education & Specialty Training](#7-education--specialty-training)
8. [Continental Congress & Founding Fathers](#8-continental-congress--founding-fathers)
9. [European Economy, Pricing & Taxes](#9-european-economy-pricing--taxes)
10. [Unit Movement & Pathfinding Rules](#10-unit-movement--pathfinding-rules)
11. [Combat Resolution & Loss Hierarchy](#11-combat-resolution--loss-hierarchy)
12. [Native American Tribes, Alarm & Missions](#12-native-american-tribes-alarm--missions)
13. [War of Independence & Expeditionary Forces](#13-war-of-independence--expeditionary-forces)
14. [Final Victory Score & Rating](#14-final-victory-score--rating)
15. [Artificial Intelligence (AI) Formulas & Decision Engines](#15-artificial-intelligence-ai-formulas--decision-engines)
16. [Music & Audio Track Selection Algorithm](#16-music--audio-track-selection-algorithm)

---

## 1. Turn & Calendar Mechanics

The game starts in **1492** and advances according to a two-phase calendar system:

```
[Phase 1: 1492 – 1600] -> 1 year per turn (108 turns)
[Phase 2: 1600 – 1850] -> 2 turns per year (Spring and Autumn)
```

### Calendar Formula
Given turn number $T \ge 0$:
- If $T \le 108$:
  $$\text{Year} = 1492 + T$$
  $$\text{Season} = \text{Annual}$$
- If $T > 108$:
  $$\Delta = T - 108$$
  $$\text{Year} = 1600 + \left\lfloor \frac{\Delta - 1}{2} \right\rfloor$$
  $$\text{Season} = \begin{cases} \text{Spring}, & \text{if } \Delta \pmod 2 = 1 \\ \text{Autumn}, & \text{if } \Delta \pmod 2 = 0 \end{cases}$$

### End-Game Limits
- Normal Game Limit: **1800** (Turn 508)
- Hard Cutoff / Extension Limit: **1850** (Turn 608)

---

## 2. Colony Food, Growth & Starvation

Each colonist in a colony (working on tiles, inside buildings, or stationed as garrison inside the colony stockade) consumes food each turn.

### Food Consumption
$$\text{Food Required} = 2 \times \text{Colony Population}$$

### Net Food Balance
$$\Delta \text{Food} = \text{Total Food Produced} - \text{Food Required}$$

### Growth & Starvation Rules
1. **Growth:**
   - Food accumulates in the colony warehouse.
   - When $\text{Warehouse Food} \ge 200$:
     - A new colonist is generated (Free Colonist, or Indentured Servant / Petty Criminal depending on difficulty/modifiers).
     - Warehouse Food decreases by $200$: $\text{Food} \leftarrow \text{Food} - 200$.
2. **Starvation:**
   - If $\Delta \text{Food} < 0$ and $\text{Warehouse Food} < |\Delta \text{Food}|$:
     - A colonist is permanently lost due to famine (`STARVE1`, `STARVE2`).
     - Warehouse food resets to $0$.

---

## 3. Tile Resource Yields & Improvements

### Base Tile Output Formula
For raw materials gathered on an adjacent map tile (Food, Sugar, Tobacco, Cotton, Furs, Lumber, Ore, Silver):

$$\text{Tile Yield} = \left( \text{Base} + \text{River} + \text{Plow} \right) \times M_{\text{specialist}} + \text{Resource Bonus} + \text{SoL Bonus}$$

Where:
- **$\text{Base}$**: Base yield from terrain type table (`NAMES.TXT`).
- **$\text{River}$**: $+1$ or $+2$ depending on minor vs. major river.
- **$\text{Plow}$**: $+1$ if improved by Pioneer (Clearing forest transforms tile into unforested equivalent; Plowing unforested tile gives $+1$ Food/Cash crop).
- **$M_{\text{specialist}}$**:
  - Regular Colonist / Free Colonist = $1.0$
  - Expert Specialist (e.g., Expert Farmer, Master Sugar Planter) = $2.0$
  - Indentured Servant = $1.0$ (with $-1$ penalty on certain terrain if yield $> 1$)
  - Petty Criminal / Native Convert = $1.0$ (Convert $+1$ on raw agriculture/gathering)
- **$\text{Resource Bonus}$**: Bonus resource tile modifier (e.g., Prime Tobacco, Minerals, Silver deposit $+2$ to $+4$).
- **$\text{SoL Bonus}$**: Sons of Liberty bonus ($+1$ if $\ge 50\%$, $+2$ if $100\%$).

---

## 4. Manufacturing & Production Efficiency

Raw materials stored in the warehouse are converted into processed manufactured goods inside colony buildings:

| Raw Material | Factory Building | Manufactured Good | Expert Profession |
| :--- | :--- | :--- | :--- |
| Sugar | Rum Distillery $\to$ Rum Factory | Rum | Master Distiller |
| Tobacco | Tobacconist $\to$ Cigar Factory | Cigars | Master Tobacconist |
| Cotton | Weaver's House $\to$ Textile Mill | Cloth | Master Weaver |
| Furs | Fur Trader $\to$ Fur Factory | Coats | Master Fur Trader |
| Lumber | Carpenter's Shop $\to$ Lumber Mill | Hammers | Master Carpenter |
| Ore | Blacksmith $\to$ Iron Works | Tools | Master Blacksmith |
| Tools | Armory $\to$ Arsenal | Muskets | Master Gunsmith |

### Conversion Formula
Inside a manufacturing building with $N$ assigned workers:

$$\text{Raw Units Used} = \min(\text{Warehouse Raw Goods}, \text{Maximum Work Capacity})$$
$$\text{Output Produced} = \sum_{i=1}^{N} \left( \text{Base Building Rate} \times M_{\text{worker}, i} + \text{SoL Bonus} \right) \times M_{\text{Factory}}$$

Where:
- Building levels: Tier 1 (House/Shop) = Base 3; Tier 2 (Storehouse) = Base 6; Tier 3 (Factory) = $M_{\text{Factory}} = 1.5$ multiplier on total output.
- Expert craftsman doubles worker output ($M_{\text{worker}} = 2.0$).
- 1 Unit of Raw Good produces exactly 1 Unit of Finished Good (1:1 conversion ratio).

---

## 5. Sons of Liberty (SoL) & Tory Sentiment

Liberty Bells generate revolutionary sentiment across the colony.

### Bell Production Formula
$$\text{Bells per Turn} = \sum (\text{Statesmen Output} + \text{Town Hall Base}) \times M_{\text{Printing/Newspaper}} \times M_{\text{Jefferson}}$$

- Town Hall base = $1$ Bell (Free).
- Regular colonist = $+3$ Bells.
- Elder Statesman = $+6$ Bells (base $+3 \times 2$).
- Printing Press = $+50\%$ ($1.5\times$); Newspaper = $+100\%$ ($2.0\times$).
- Thomas Jefferson = $+50\%$ ($1.5\times$).

### Sons of Liberty Percentage
$$\text{SoL \%} = \min\left(100, \left\lfloor \frac{\text{Accumulated Liberty Bells}}{\text{Colony Population} \times K_{\text{diff}}} \times 100 \right\rfloor\right)$$

Where $K_{\text{diff}}$ difficulty divisor:
- Discoverer: $K = 20$
- Explorer: $K = 25$
- Conquistador: $K = 30$
- Governor: $K = 35$
- Viceroy: $K = 40$

### Effects of Rebel Sentiment
- **Rebel Majority ($\text{SoL} \ge 50\%$):** $+1$ to all colony production tiles and factory lines (`REBELMAJORITY`).
- **Rebel Unanimous ($\text{SoL} = 100\%$):** $+2$ to all colony production tiles and factory lines (`REBELUNANIMOUS`).
- **Tory Inefficiency Penalty:**
  If $\text{SoL} < 50\%$ in a colony with Population $> 3$:
  - Penalty of $-1$ production on resource squares for every 4 Royalist colonists.
  - Colonies with Population $> 10$ and $\text{SoL} < 20\%$ suffer $-2$ production penalty (`INEFFICIENT`).

---

## 6. Crosses, Religious Freedom & Immigration

### Cross Accumulation & Docks Queue
Crosses are produced in Churches and Cathedrals by Firebrand Preachers (Base $3 \times 2 = 6$ Crosses/turn; Cathedral doubles church base).

### Next Immigrant Cost Formula
The number of crosses required to produce the $N$-th European immigrant recruit on the docks:

$$\text{Crosses Required}(N) = C_{\text{base}} + (N - 1) \times C_{\text{step}}$$

Where:
- Standard: $C_{\text{base}} = 10$, $C_{\text{step}} = 10$ (i.e., 10, 20, 30, 40, 50...).
- **William Penn:** $+50\%$ Cross production across all colonies.
- **William Brewster:** Removes Petty Criminals and Indentured Servants from the dock recruitment queue, allowing player selection.

---

## 7. Education & Specialty Training

Colonies with educational institutions can train colonists into specialists by placing a student colonist and an expert instructor in the school.

### Graduation Turn Requirements

| Institution Tier | Building Name | Professions Trainable | Turns to Graduate |
| :--- | :--- | :--- | :--- |
| **Tier 1** | Schoolhouse | Basic (Farmer, Lumberjack, Miner, Fisherman) | **4 Turns** |
| **Tier 2** | College | Intermediate (Blacksmith, Carpenter, Gunsmith, Weaver, Distiller, Tobacconist, Soldier) | **6 Turns** |
| **Tier 3** | University | Advanced (Elder Statesman, Jesuit Missionary, Firebrand Preacher, Veteran Soldier) | **8 Turns** |

### Student Type Discounts
- **Indentured Servant:** Graduating trains them to **Free Colonist** in $\frac{1}{2}$ standard time (2 turns in Schoolhouse), or directly to the target profession in standard turns.
- **Petty Criminal:** First trains into **Indentured Servant** (2 turns), then into target profession.

---

## 8. Continental Congress & Founding Fathers

There are 25 Founding Fathers across 5 categories (Exploration, Trade, Military, Political, Religious).

### Founding Father Bell Requirement Curve
The total national Liberty Bells required to elect the $M$-th Founding Father ($M = 1, 2, \dots, 25$):

$$\text{Bells Required}(M) = B_0 + M \times (M - 1) \times \text{Scale}_{\text{diff}}$$

Standard difficulty progression table:
$$\text{Cost Sequence} = [20, 40, 80, 140, 220, 320, 440, 580, 740, 920, 1120, 1340, \dots]$$

### Key Numerical Effects of Selected Fathers
- **Peter Minuit:** Native land purchases cost $0$ gold.
- **Hernando de Soto:** Lost City Rumor exploration always yields positive outcomes; unit sight radius $+1$.
- **Henry Hudson:** Fur Trapper output $+100\%$.
- **Paul Revere:** When an unarmed colonist inside a fortified colony is attacked, if muskets exist in the warehouse, they automatically equip muskets to defend as a Soldier.
- **John Paul Jones:** Grants a free Frigate.
- **Benjamin Franklin:** Foreign European powers always accept peace proposals; native wars dampened.
- **Thomas Paine:** Generates national Liberty Bells equal to current tax rate each turn.
- **Simon Bolivar:** Increases Sons of Liberty sentiment across all colonies by $+20\%$.
- **George Washington:** Promotes non-veteran soldiers to Veteran Soldiers after winning combat without needing an academy.

---

## 9. European Economy, Pricing & Taxes

### Market Volume & Price Fluctuation
European commodity prices adjust dynamically based on net transaction volume:

$$\text{Price Adjustment Trigger}: \sum \text{Tons Traded} \ge V_{\text{threshold}}$$

- **Volume Threshold:** $V_{\text{threshold}} \approx 100 \times \text{Base Price} \times \text{Difficulty Scale}$.
- If net exported tons exceeds threshold $\to$ Price drops by $1$ gold (down to commodity price floor).
- If net imported tons exceeds threshold $\to$ Price rises by $1$ gold (up to commodity price ceiling).

### Price Caps & Floors

| Commodity | Starting Price (London) | Floor Price | Ceiling Price |
| :--- | :--- | :--- | :--- |
| Food / Grain | 1 | 1 | 4 |
| Sugar / Tobacco / Cotton / Furs | 3 – 5 | 1 | 12 |
| Rum / Cigars / Cloth / Coats | 8 – 12 | 2 | 22 |
| Silver | 18 – 20 | 1 | 24 |
| Ore | 3 – 4 | 1 | 10 |
| Tools | 2 – 3 | 1 | 12 |
| Muskets | 3 – 5 | 2 | 15 |
| Horses | 2 – 4 | 1 | 10 |
| Trade Goods | 2 – 3 | 1 | 6 |

### King's Tax Hike Algorithm
At periodic intervals (governed by turn count and gold in treasury):
1. The King demands a tax increase of $\Delta \text{Tax} \in [1\%, 8\%]$.
2. Player Choices:
   - **Accept:** Current tax rate increases: $\text{Tax Rate} \leftarrow \text{Tax Rate} + \Delta \text{Tax}$.
   - **Refuse (Boston Tea Party):** The King institutes a **Boycott** on a specific cargo type. The player cannot buy or sell that commodity in Europe until back-taxes are paid or *Jacob Fugger* is in Congress.

---

## 10. Unit Movement & Pathfinding Rules

### Movement Points (MP)
- Free Colonist / Foot Specialist: $1$ MP
- Pioneer: $1$ MP
- Scout / Dragoon (Mounted): $3$ MP (or $4$ MP with *Hernando de Soto*)
- Wagon Train: $2$ MP
- Caravel / Merchantman: $4$ – $6$ MP
- Privateer / Frigate / Man-O'-War: $6$ – $8$ MP

### Terrain MP Costs
- Plains, Prairie, Grassland, Savannah, Tundra, Desert: $1$ MP
- Forest (all variants): $2$ MP
- Hills: $2$ MP
- Mountains: $3$ MP
- Swamp, Marsh: $2$ MP
- Road: $\frac{1}{3}$ MP per tile (any unit can move 3 road tiles per 1 MP).
- River: Following river flow costs $\frac{1}{3}$ MP (same as road if *Magellan* or canoe).

---

## 11. Combat Resolution & Loss Hierarchy

### Combat Strength Calculation
$$\text{Effective Attack} = \text{Base Attack} \times \prod (1 + \text{Bonus}_{\text{att}})$$
$$\text{Effective Defense} = \text{Base Defense} \times \prod (1 + \text{Bonus}_{\text{def}})$$

### Modifiers

| Modifier | Condition | Value |
| :--- | :--- | :--- |
| **Veteran Status** | Veteran Soldier / Veteran Dragoon | $+50\%$ ($1.5\times$) |
| **Mounted Charge** | Dragoon attacking in open unforested terrain | $+50\%$ |
| **Artillery vs Colony** | Artillery attacking settlement / open ground | $+100\%$ |
| **Terrain Defense** | Forest / Hills / Mountains / Swamp | $+50\% / +100\% / +150\% / +50\%$ |
| **Fortifications** | Stockade / Fort / Fortress | $+100\% / +150\% / +200\%$ |
| **Artillery in Defense** | Artillery defending inside settlement/fort | $+100\%$ (negated if fortress breached) |
| **Ambush Bonus** | Indian brave attacking/defending in forest against European | $+100\%$ (negated if player has *George Washington*) |

### Outcome Probability
The probability that the Attacker defeats the Defender:

$$P(\text{Attacker Wins}) = \frac{\text{Effective Attack}}{\text{Effective Attack} + \text{Effective Defense}}$$

### Unit Loss & Demotion Cascade

```
[Veteran Dragoon] -> (Loss) -> [Veteran Soldier] (Horses lost)
[Veteran Soldier] -> (Loss) -> [Free Colonist / Specialist] (Muskets lost)
[Armed Colonist]  -> (Loss) -> [Unarmed Colonist]
[Unarmed Colonist]-> (Loss) -> [Captured as Prisoner / Slain]

[Artillery]       -> (Loss) -> [Damaged Artillery]
[Damaged Art.]    -> (Loss) -> [Destroyed]

[Naval Ship]      -> (Loss) -> [Damaged; sent to home European port for repairs]
[Privateer]       -> (Loss) -> [Sunk permanently]
```

---

## 12. Native American Tribes, Alarm & Missions

### Tribal Alarm & Tension Formula
$$\text{Tension} = \text{Base Aggression} + \frac{\text{Colony Population}}{\text{Distance to Village}} + \text{Armed Units Encroaching} - \text{Missionary Bonus}$$

- **Land Encroachment:** Founding a colony or plowing within 1 tile of an Indian village increases alarm by $+20$/turn.
- **Pocahontas:** Caps native alarm and reduces tension accumulation rate by $50\%$.
- **Jesuit Missionary:** Stationing an Expert Jesuit Missionary in a village converts natives into **Native Converts** with rate:
  $$P(\text{Convert per turn}) = \frac{\text{Bells Produced in Mother Colony}}{100} \times 1.5$$

---

## 13. War of Independence & Expeditionary Forces

### Declaration of Independence Requirements
- Overall National Sons of Liberty sentiment $\ge 50\%$ across all colonies.

### King's Royal Expeditionary Force (REF) Scaling
Throughout the game, for every $100$ Liberty Bells generated before the declaration:

$$\Delta \text{Royal Force} \propto \frac{\text{National Liberty Bells}}{K_{\text{King}}}$$

The King purchases reinforcements:
- **Royal Regulars** (Infantry, Strength 5)
- **Royal Cavalry** (Cavalry, Strength 7)
- **Royal Artillery** (Strength 5)
- **Men-O'-War** (Naval Strength 18)

### French / Foreign Intervention Force
Once Independence is declared, accumulating post-declaration Liberty Bells summons the French Intervention Force:

$$\text{Post-Declaration Bells Required} = 100 \times \text{Difficulty Multiplier}$$

- Unlocks French Army and French Navy assistance (Regulars, Dragoons, and Ships-of-the-line).

---

## 14. Final Victory Score & Rating

Upon defeating the King's Expeditionary Force, the player's final score is calculated:

### Score Formula
$$\text{Score} = \left( \text{Pop}_{\text{citizens}} \times 2 + \text{Treasury Bonus} + \text{SoL Bonus} + \text{KEF Defeated} - \text{Turn Penalty} \right) \times M_{\text{difficulty}}$$

Where:
- $\text{Pop}_{\text{citizens}}$: Total free citizens and specialists in independent colonies ($+2$ points each).
- $\text{Treasury Bonus}$: $+1$ point per $1,000$ gold.
- $\text{SoL Bonus}$: $+2$ points per $1\%$ final national Sons of Liberty sentiment.
- $\text{Turn Penalty}$: Points deducted for turns taken past 1776.
- $M_{\text{difficulty}}$:
  - Discoverer: $1.0\times$
  - Explorer: $1.25\times$
  - Conquistador: $1.5\times$
  - Governor: $1.75\times$
  - Viceroy: $2.0\times$

### Historical Rank Assignment
- $> 1000$ pts: **George Washington / Continental General**
- $800 - 999$ pts: **Thomas Jefferson**
- $600 - 799$ pts: **Benjamin Franklin**
- $400 - 599$ pts: **Alexander Hamilton**
- $200 - 399$ pts: **John Adams**
- $< 200$ pts: **Benedict Arnold**

---

## 15. Artificial Intelligence (AI) Formulas & Decision Engines

This section specifies the decision rules, scoring heuristics, and state machines governing both European AI competitors and Native American tribes.

---

### 15.1 European Leader Personalities & Base Traits

Each AI leader's baseline diplomatic and strategic behavior is parameterized by three fundamental personality values ($\in \{-1, 0, +1\}$):

| Nation | Leader | Aggressive ($A_{\text{lead}}$) | Expansionist ($E_{\text{lead}}$) | Militaristic ($M_{\text{lead}}$) | Strategic Focus |
| :--- | :--- | :---: | :---: | :---: | :--- |
| **England** | Sir Walter Raleigh | $+1$ | $-1$ | $0$ | Aggressive expansion, colonial border friction |
| **France** | Jacques Cartier | $0$ | $+1$ | $0$ | Native diplomacy, fur trade, territorial spread |
| **Spain** | Christopher Columbus | $+1$ | $0$ | $-1$ | Native conquest (Aztec/Inca gold), treasure transport |
| **Netherlands** | Michiel De Ruyter | $-1$ | $0$ | $+1$ | Merchant trade fleet, privateer raiding, strong defense |

---

### 15.2 AI Colony Site Evaluation Heuristic

When a European AI Pioneer or Colonist searches for a new settlement location, each prospective map tile $(x, y)$ is assigned a **Colony Site Score**:

$$\text{SiteScore}(x, y) = \text{CenterYield} + \sum_{k=1}^{8} \text{TileScore}(x_k, y_k) + B_{\text{port}} - P_{\text{neighbor}} - P_{\text{native}}$$

#### 1. Individual Tile Scoring
$$\text{TileScore} = 3.0 \times \text{FoodYield} + 2.0 \times \max(\text{Sugar}, \text{Tobacco}, \text{Cotton}, \text{Furs}) + 1.5 \times \text{OreYield} + 1.0 \times \text{LumberYield} + 2.5 \times \text{SilverYield}$$

#### 2. Strategic Modifiers
- **Coastal / Port Bonus ($B_{\text{port}}$):**
  - Coastal tile (adjacent to ocean / sea lane) $\to B_{\text{port}} = +25$.
  - Landlocked tile $\to B_{\text{port}} = 0$ (heavily deprioritized for initial colonies).
- **Proximity Penalty ($P_{\text{neighbor}}$):**
  - Distance $d \le 2$ tiles from existing friendly colony $\to P_{\text{neighbor}} = \infty$ (illegal/invalid).
  - Distance $d = 3$ tiles $\to P_{\text{neighbor}} = 15$.
  - Distance $d \in [4, 7]$ tiles $\to P_{\text{neighbor}} = 0$ (ideal spacing).
  - Distance $d > 10$ tiles $\to P_{\text{neighbor}} = (d - 10) \times 3$ (isolation penalty).
- **Native Settlement Penalty ($P_{\text{native}}$):**
  - Inside or adjacent to Indian Village $\to P_{\text{native}} = 30 \times (1 - E_{\text{lead}})$.

---

### 15.3 AI Colony Construction Priorities

The AI selects the next building to construct in a colony using a priority evaluation hierarchy:

1. **Survival & Access Tier:**
   - If Coastal and Colony has no **Docks** $\to$ Priority = $100$ (Construct Docks).
   - If Population $\ge 3$ and Colony has no **Stockade** $\to$ Priority = $90$ (Construct Stockade).
2. **Economic Processing Tier:**
   - If Warehouse raw material (e.g. Sugar) accumulates $\ge 40$ tons and respective workshop (Distillery) is missing $\to$ Priority = $80$.
   - If Warehouse total cargo $\ge 150$ tons and no **Warehouse Expansion** $\to$ Priority = $75$.
3. **Military & Liberty Tier:**
   - If Colony Population $\ge 4$ and at War $\to$ Priority = $70$ (Construct Armory / Fort).
   - If Turn Count $> 150$ and Colony has no **Town Hall / Newspaper** $\to$ Priority = $65$ (Construct Printing Press).
4. **Advanced Tier:**
   - If Population $\ge 8$ and no **Schoolhouse / College** $\to$ Priority = $50$.

---

### 15.4 AI Diplomatic Stance & War Decision Formula

Every 4 turns, each European AI evaluates its diplomatic relationship with every other power (Human and AI).

#### Tension / War Score Formula
$$\text{WarScore} = 25 \times A_{\text{lead}} + 30 \times \left(\frac{\text{AI Military Strength}}{\text{Target Military Strength}} - 1.0\right) + \text{Friction}_{\text{border}} + \text{Tension}_{\text{treaty}} - 40 \times \text{TreatyActive}$$

Where:
- **$\text{Friction}_{\text{border}}$**: $+10$ for each colony within 6 tiles of target's colonies.
- **$\text{Tension}_{\text{treaty}}$**: $+20$ if European Peace Treaty expired or European War event occurred in `GAME.TXT`.
- **$\text{TreatyActive}$**: $1$ if active peace treaty exists, $0$ otherwise.

#### Stance Transitions
- If $\text{WarScore} > 40$: AI breaks treaty and **Declares War**.
- If $15 < \text{WarScore} \le 40$: AI adopts **Hostile / Demanding Stance** (demands gold tribute or territorial concessions).
- If $-20 \le \text{WarScore} \le 15$: AI maintains **Peaceful Stance**.
- If $\text{WarScore} < -20$: AI is eager to sign an **Alliance / Peace Treaty**.

---

### 15.5 AI European Transatlantic Shipping State Machine

AI merchant and naval vessels operate under a deterministic mission state machine:

```
[In Port America] 
       │ (Cargo >= 50 tons OR Hold Full)
       ▼
[Sailing East (Atlantic)] ───(Transit Turns = 3)───► [In Europe Port]
                                                           │
                                                           │ (1. Sell Cargo)
                                                           │ (2. Buy Tools/Muskets/Horses)
                                                           │ (3. Load Recruits)
                                                           ▼
[Sailing West (America)] ◄───(Transit Turns = 3)─── [Leave Europe]
```

- **Cargo Priority for Loading in Europe:**
  1. Recruits on Docks (Specialists $\to$ Free Colonists $\to$ Servants).
  2. Tools (if colonial stockpiles $< 100$).
  3. Muskets & Horses (if militaristic focus or at war).
  4. Trade Goods (for native commerce).

---

### 15.6 Native American Tribal AI & Behavior

#### 1. Tribe Categories & Initial Dispersal

| Tribe Class | Tribes | Base Alarm ($A_0$) | Aggressiveness | Capital Gold | Skill Taught |
| :--- | :--- | :---: | :---: | :---: | :--- |
| **Nomadic / Woodland** | Apache, Sioux, Tupi | $30$ | High ($+1$) | $50 – 200$ | Scout, Trapper, Farmer |
| **Agrarian** | Arawak, Cherokee, Iroquois | $10$ | Medium ($0$) | $100 – 400$ | Planters (Sugar, Tobacco, Cotton) |
| **Advanced Empire** | Aztec, Inca | $20$ | High ($+1$) | $2000 – 8000$ | Master Miner, Silver Miner |

#### 2. Tribal Alarm Accumulation Formula
Each village maintains an individual alarm level $\in [0, 100]$:

$$\Delta \text{Alarm} = \frac{\text{Colony Pop}}{\max(1, \text{Distance})} + 5 \times N_{\text{Armed Units in Territory}} + 20 \times \text{PlowSacredLand} - 15 \times \text{ActiveMissionary} - 10 \times \text{PocahontasActive}$$

#### 3. Native Raid Decision
A village launches a war party/raid against a European settlement or unit if:

$$\text{RaidScore} = \text{Alarm} + 20 \times \text{Aggressiveness} - 15 \times \text{ColonyGarrisonStrength} > 60$$

- **Target Priority:**
  1. Unescorted Wagon Trains or Pioneers on rural tiles.
  2. Unfortified Colonies with Population $\le 3$.
  3. Fortified Colonies (only if $\text{Alarm} \ge 90$ or Empire status).

#### 4. Brave Upgrades & Weapon Acquisition
When a native village acquires weapons or horses through trade or raiding:
- $\text{Village Muskets} \ge 50 \to$ Spawns **Armed Brave** (Strength $2 \to 3$).
- $\text{Village Horses} \ge 50 \to$ Spawns **Mounted Brave** (Strength $2 \to 4$, Movement $1 \to 4$).
- Both Muskets $\ge 50$ and Horses $\ge 50 \to$ Spawns **Mounted & Armed Brave** (Strength $5$, Movement $4$).

---

### 15.7 AI Declaration of Independence Threshold

AI European nations evaluate declaring independence each turn starting in **1750** (Turn 308).

#### AI Independence Criteria
The AI declares independence if **all** of the following conditions are met:
1. $\text{Overall Sons of Liberty} \ge 60\%$.
2. $\text{Total Continental Units} \ge 0.75 \times \text{King's REF Unit Count}$.
3. $\text{Colonies with Stockade / Fort} \ge 70\%$.
4. Total Arsenal Muskets + Equipped Soldiers $\ge 2 \times \text{Total Colonies}$.

Upon declaration, all AI military units immediately convert into Continental Regulars and Continental Cavalry.

---

## 16. Music & Audio Track Selection Algorithm

The game engine manages background soundtrack playback, event stingers, and manual selection across four distinct thematic music categories.

---

### 16.1 Music Track Catalog & Thematic Categories

| Category | Track Name | Context / Mood |
| :--- | :--- | :--- |
| **Colonial / Exploration**<br>*(12 Tracks)* | 1. *"Bird Song"*<br>2. *"Smoky Tune"*<br>3. *"Cornwall"*<br>4. *"Shady Grove"*<br>5. *"Fiddler's Dance"*<br>6. *"Jine the Cavalry"*<br>7. *"Joe Clark"*<br>8. *"Little Fiddle"*<br>9. *"Hornpipe"*<br>10. *"Bonny Morn"*<br>11. *"Hole In The Wall"*<br>12. *"Nightingale"* | General exploration, peace, colony management, Atlantic navigation. |
| **Independence / Revolution**<br>*(5 Tracks)* | 1. *"Love Forever"*<br>2. *"York Fusiliers"*<br>3. *"Washington Artillery March"*<br>4. *"Road to Boston"*<br>5. *"Independence Way"* | Post-Declaration of Independence revolutionary gameplay, Continental Army mobilization. |
| **Military & Martial**<br>*(4 Tracks)* | 1. *"The Reveille"*<br>2. *"Successful Campaign"*<br>3. *"Morelli's Lesson"*<br>4. *"To Arms"* | Major combat engagement, colony siege, declaration of war, King's Expeditionary Force landing. |
| **Native American / Tribal**<br>*(4 Tracks)* | 1. *"Indian Victory"*<br>2. *"Natives"*<br>3. *"Tenochtitlan"*<br>4. *"Pizarro at Cuzco"* | Indian village entry, tribal diplomacy, Aztec/Inca city discoveries, native raid defense. |
| **Event Stingers / Fanfares**<br>*(One-Shot)* | - *Founding Father Elected*<br>- *Lost City / Fountain of Youth Found*<br>- *Declaration of Independence Fanfare*<br>- *Victory Anthem* (`CLOSING.TXT`)<br>- *Colonial Defeat / Suppression* | Immediate event cutscenes and woodcuts. |

---

### 16.2 Automatic Playlist Selection Algorithm

When `Background Music` is enabled in `Sound Options`, the engine automatically selects the next track based on the current game phase and contextual events.

```mermaid
flowchart TD
    Start([Song Finishes / Game State Change]) --> CheckOpt{Background Music Enabled?}
    CheckOpt -- No --> Stop[Silence]
    CheckOpt -- Yes --> CheckEvent{Event Music Active?}
    
    CheckEvent -- Yes (Stinger/Cutscene) --> PlayStinger[Play One-Shot Event Stinger]
    PlayStinger --> Resume[Return to Background Playlist]
    
    CheckEvent -- No --> CheckPhase{Is Independence Declared?}
    
    CheckPhase -- Yes --> PoolIndep[Active Pool = Independence Tunes (5 Tracks)]
    CheckPhase -- No --> CheckContext{Contextual Screen?}
    
    CheckContext -- Native Village / Diplomacy --> PoolNative[Active Pool = Indian Tunes (4 Tracks)]
    CheckContext -- Combat / Siege / War --> PoolMil[Active Pool = Military Tunes (4 Tracks)]
    CheckContext -- Standard Map / Colony --> PoolColonial[Active Pool = Colonial Tunes (12 Tracks)]
    
    PoolIndep --> SelectTrack[Select Random Track != Last K Played]
    PoolNative --> SelectTrack
    PoolMil --> SelectTrack
    PoolColonial --> SelectTrack
    
    SelectTrack --> Play[Invoke Sound Driver: PlayTrack(track_id)]
```

#### 1. Active Music Pool Resolution
$$\text{ActivePool} = \begin{cases} \text{IndependenceTunes}, & \text{if Independence is declared} \\ \text{IndianTunes}, & \text{if visiting Native Village / Indian diplomacy} \\ \text{MilitaryTunes}, & \text{if active Combat / Siege screen} \\ \text{ColonialTunes}, & \text{otherwise (Main Map / Colony / European Harbor)} \end{cases}$$

#### 2. Non-Repeating Shuffle (LRU Exclusion Filter)
To prevent immediate song repetition, the engine maintains a history ring buffer $\mathcal{H}$ of the last $K$ played tracks ($K = 3$ for Colonial pool, $K = 1$ for smaller pools):

$$\text{CandidateSet} = \{ t \in \text{ActivePool} \mid t \notin \mathcal{H} \}$$
$$\text{SelectedTrack} = \text{UniformRandomChoice}(\text{CandidateSet})$$
$$\mathcal{H} \leftarrow \text{Push}(\mathcal{H}, \text{SelectedTrack})$$

---

### 16.3 Event Music Interruption & Resumption

When an event occurs with `Event Music` enabled:
1. **Fade & Halt:** The current background track is halted or faded.
2. **Play Stinger:** The one-shot event fanfare (e.g. *Founding Father Fanfare* or *Fountain of Youth*) is played to completion.
3. **Playlist Transition:** Once the stinger finishes or the player dismisses the modal dialog:
   - If the game state transitioned (e.g. Declaration of Independence signed), the engine switches to the new pool (`IndependenceTunes`).
   - Otherwise, the background music engine triggers the next song in the active pool.

---

### 16.4 Manual Override (`PICKMUSIC`)

When the user selects a track directly from the **Pick Music** menu:
- The automatic playlist cycle is suspended.
- The sound driver is commanded: `PlayTrack(chosen_track_id)`.
- The chosen track loops continuously until:
  - The player selects a different song.
  - An event stinger interrupts it.
  - The player resets music in `Sound Options`.
