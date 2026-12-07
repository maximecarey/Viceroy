# VICEROY.EXE Disassembly & Reverse Engineering Notes

## 1. Overview & Binary Architecture

`VICEROY.EXE` is the primary 16-bit MS-DOS executable for *Sid Meier's Colonization* (1994, MicroProse). The disassembly contained in `VICEROY.EXE.txt` reveals the core binary layout and runtime characteristics:

- **Compiler & Toolchain:** Microsoft C/C++ 7.0 / Visual C++ 1.5 (Large memory model, 16-bit real mode `x86`).
- **Runtime Startup (CRT):** Segment `CODE_77:1d01` (lines 32749–41000) initializes standard C runtime, interrupts, memory allocation, and command-line arguments.
- **Overlay Manager:** Segment `CODE_96:20fe` (lines 44068–59935) implements Microsoft MOVE / MS-DOS Overlay manager. Functions across overlaid segments are invoked via dynamic FAR thunks (`9A 91 0D FE 20` -> `CALLF 20fe:0d91`).
- **Expanded/Extended Memory Manager:** Segment `CODE_100:274e` (lines 61751–63783) implements `RTVMEX P` (Real-Time Virtual Memory / EMS / XMS paging).
- **Primary Game Loop / State Machine:** Segment `CODE_101:2810` (lines 63789–71850) contains `FUN_2810_0000` (`main()`) and top-level game state dispatchers.
- **Data Segment:** Segment `CODE_106` & `DATA:2b4d` (lines 76926–120129) contains all initialized strings, lookup tables, unit/building definitions, game configurations, and BSS variables.

---

## 2. Key Segment Map

| Segment Name | Segment Base | Line Range in `VICEROY.EXE.txt` | Primary Role / Subsystem |
| :--- | :--- | :--- | :--- |
| `CODE_0` – `CODE_4` | `0x1000`–`0x1101` | 1 – 2,882 | Core engine math, random number generation, low-level screen primitives. |
| `CODE_5` – `CODE_13` | `0x112b`–`0x12fd` | 2,883 – 8,836 | Unit movement validation, pathfinding, terrain traversability, naval routes. |
| `CODE_14` – `CODE_18`| `0x130d`–`0x1415` | 8,837 – 13,895 | Map generation, tile layer rendering, river mechanics, fog of war bitmasks. |
| `CODE_19` – `CODE_22`| `0x156d`–`0x15d9` | 13,902 – 22,921 | Colony production, buildings, Sons of Liberty, combat resolution, trade & taxes. |
| `CODE_24` – `CODE_27`| `0x1970`–`0x1a0d` | 22,961 – 24,862 | Native American tribes, European AI diplomacy, peace treaties, village teaching. |
| `CODE_29` | `0x1a3c` | 24,953 – 26,185 | Mouse driver subsystem (`INT 33h`). |
| `CODE_33` | `0x1acb` | 26,441 – 26,496 | Keyboard input subsystem (`INT 16h`). |
| `CODE_75` | `0x1cf5` | 32,631 – 32,734 | Video mode management (VGA 320x200 256 colors mode `0x13` via `INT 10h`). |
| `CODE_77` | `0x1d01` | 32,749 – 41,000 | C Runtime Startup, DOS memory allocation (`INT 21h AH=48h`), entry vector. |
| `CODE_96` | `0x20fe` | 44,068 – 59,935 | Dynamic Overlay Manager dispatcher (`MOVE`). |
| `CODE_100` | `0x274e` | 61,751 – 63,783 | EMS / XMS Virtual Memory manager (`RTVMEX P`). |
| `CODE_101` | `0x2810` | 63,789 – 71,850 | `main()` function (`FUN_2810_0000`) and top-level screen dispatch loop. |
| `CODE_106` | `0x2b4d` | 76,926 – 82,254 | Read-only constants, game string literals, dialog tokens, asset paths. |
| `DATA` | `0x2b4d` | 82,255 – 120,129 | Global variables, active game session state, unit and colony memory arrays. |

---

## 3. Sound System Architecture

### 3.1 The `.COL` Driver Files
The `.COL` files (`ASOUND.COL`, `GSOUND.COL`, `PSOUND.COL`, `RSOUND.COL`) are **relocatable 16-bit DOS executables (MZ format)** authored by MicroProse audio programmer Ken Lagace.

```
+-------------------------------------------------------------+
|                     Sound Driver Binary                     |
+-------------------------------------------------------------+
| [0x0000 - 0x001F] MZ Executable Header (Relocation count)   |
| [0x0020 - 0x020F] Relocation Table (Offset/Segment fixups)  |
| [0x0210 - 0x0227] Driver ASCII Identification Signature     |
| [0x0228 - 0x025F] Far Jump / Vector Dispatch Table (API)    |
| [0x0260 - EOF   ] Driver Code, MIDI/FM Sequence & Timers    |
+-------------------------------------------------------------+
```

| File | Internal ID Signature | Hardware Target & Technology |
| :--- | :--- | :--- |
| `assets/ASOUND.COL` | `ColonizatonA09-14-94NO` | AdLib / Sound Blaster OPL2 / OPL3 FM Synthesizer |
| `assets/GSOUND.COL` | `Coloniz GMID09-12-94NO` | General MIDI / MPU-401 (Roland Sound Canvas, etc.) |
| `assets/PSOUND.COL` | `ColonizatonP 9-13-94NO` | Standard PC Speaker (1-bit pulse-width modulation) |
| `assets/RSOUND.COL` | `RLND Colniz 09/13/94NO` | Roland MT-32 / CM-32L / LAPC-1 Multi-Timbral Module |

### 3.2 Loading & Binding Workflow
1. **Filename Template Resolution:**
   In segment `2b4d` (line 80541), the string `"#SOUND.COL"` is defined.
   `VICEROY.EXE` checks `CONFIG.COL` or startup flags:
   - `'A'` -> `ASOUND.COL`
   - `'G'` -> `GSOUND.COL`
   - `'P'` -> `PSOUND.COL`
   - `'R'` -> `RSOUND.COL`
2. **Dynamic In-Memory Relocation:**
   `VICEROY.EXE` reads the MZ header, allocates a segment via DOS `INT 21h AH=48h`, copies the code payload, and applies the segment base address to all relocation offsets (14 relocations for AdLib, 17 for GMIDI).
3. **Driver API Dispatch Table:**
   Immediately following the driver's signature string (offset `+0x18`), the driver exposes its jump table:
   - `InitDriver(word base_port, word irq, word dma)`
   - `ShutdownDriver()`
   - `PlayMusicTrack(word track_id)`
   - `StopMusicTrack()`
   - `PlaySoundEffect(word sfx_id)`
   - `StopSoundEffect()`
   - `SetMasterVolume(word volume)`
   - `PollDriver()` / Timer ISR hook (hooks `INT 08h` or `INT 1Ch` for MIDI playback)

---

## 4. Main Game Logic Subsystems

### 4.1 Turn Processing & Game Loop (`CODE_101:2810`)
- **Main Cycle:**
  1. Process human player active unit stack.
  2. If all player units have moved / ended turns -> advance to AI European powers (English, French, Spanish, Dutch).
  3. Process Native American tribes (village AI, raiding parties, missionary status).
  4. Process Colony turn updates (food consumption, production, Sons of Liberty rebel sentiment, building construction, training/education timers).
  5. Process European harbor & Atlantic shipping (ships in transit, immigration queue, price fluctuations).
  6. Royal intervention checks (tax increases, Boston Tea Party opportunity, King's Expeditionary Force buildup).
  7. Advance game year / season (1492–1600: 1 turn/year; 1600+: 2 turns/year: Spring/Autumn).

### 4.2 Colony Production & Sons of Liberty Math (`CODE_22:15d9`)
- **Rebel Sentiment Formula:**
  $$\text{Rebel \%} = \frac{\text{Accumulated Liberty Bells}}{\text{Total Colony Population} \times K_{\text{difficulty}}}$$
  - $\ge 50\%$ Sons of Liberty: grants $+1$ production bonus to all resource generation.
  - $100\%$ Sons of Liberty: grants $+2$ production bonus to all resource generation.
  - Low sentiment in large colonies causes Tory penalties (production inefficiency).
- **Education Mechanics:**
  - Schoolhouse -> basic professions (Farmers, Fishermen, Lumberjacks, Miners).
  - College -> intermediate professions (Carpenters, Blacksmiths, Gunsmiths, Soldiers).
  - University -> advanced professions (Elder Statesmen, Jesuit Missionaries, Firebrands).

### 4.3 Units, Cargo & Combat (`CODE_5` – `CODE_13`, `CODE_22`)
- **Unit Data Model:**
  - Colonist Base Type (Criminal, Indentured Servant, Free Colonist, Specialist).
  - Equipment Slot (None, Tools -> Pioneer, Horses -> Scout, Muskets -> Soldier, Horses + Muskets -> Dragoon).
  - Cargo Slots (Ships carry 2–6 holds of 100 units each; Wagon Trains carry 2 holds).
- **Combat Resolution:**
  - Base combat strength modified by:
    - Terrain Defense Multiplier (Forest $+50\%$, Hills $+100\%$, Mountains $+150\%$).
    - Settlement Fortifications (Stockade $+100\%$, Fort $+150\%$, Fortress $+200\%$).
    - Veteran status ($+50\%$).
    - Continental Cavalry vs. Royal Regulars modifiers.

### 4.4 Continental Congress & Independence War (`CODE_22`, `CODE_106`)
- **Founding Fathers:**
  - Categorized into: Exploration, Trade, Military, Political, Religious.
  - Chosen through accumulated national Liberty Bells.
- **Declaration of Independence:**
  - Requires $\ge 50\%$ overall Sons of Liberty sentiment across all colonies.
  - Freezes European trade with the Mother Country.
  - Prompts naming the new nation and constitution principles.
  - Activates the King's Expeditionary Force (Royal Regulars, Royal Cavalry, Royal Artillery, and Men-O'-War).
  - Enables foreign aid intervention (French Navy / Army assistance once sufficient Liberty Bells are generated post-declaration).

---

## 5. Configuration & State Serialization

- **`CONFIG.COL` File Format:**
  - Stores user sound card selection, graphic driver mode, difficulty level, customized gameplay rules, and player name defaults.
- **Save Game `.SAV` Structure:**
  - Fixed-layout binary dump of world map dimensions, terrain layer grids, per-player nation structs, colony list array, and active unit linked lists.

---

## 6. Disassembly & Implementation Status Notes

*(All four historical deep-dive areas below have now been reverse-engineered and implemented in `libcolonize` / `Viceroy`, with mathematical rules documented in [`docs/game-formulas.md`](game-formulas.md) and [`docs/ai-engines-specification.md`](ai-engines-specification.md):)*

1. **Turn Engine (`CODE_101:2810` / `FUN_2810_0000`):** Implemented in `TurnSystem` (`src/viceroy/src/game/TurnSystem.cpp`) and documented in `docs/game-formulas.md`.
2. **Colony Tick Function (`CODE_22:15d9`):** Implemented in `Colony` (`src/viceroy/src/models/Colony.cpp`) and documented in `docs/game-formulas.md`.
3. **Native AI Attitude Function (`CODE_24:1970`):** Implemented in `NativeSystem` and `ClassicNativeController` (`src/viceroy/src/game/ai/ClassicNativeController.cpp`) and documented in `docs/ai-engines-specification.md`.
4. **Modern Audio Bridge in Viceroy (`libcolonize`):** Implemented across `Gsound.cpp` (`GSOUND.COL` 38-track MIDI driver), `Coldig.cpp` (`COLDIG.BIN` 35 SFX), `SoundManager.cpp`, and `MusicScheduler.cpp`.
