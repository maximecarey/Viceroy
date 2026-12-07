# Colonization Music Soundtrack Reference

This document provides a comprehensive reference of all **38 musical tracks** (25 jukebox tunes, 7 cutscene/event themes, and 6 national anthems/special cues) in Sid Meier's Colonization (MicroProse, 1994).

Music sequences were arranged and programmed by **Ken Lagace**. They are stored in proprietary tokenized MIDI sequence bytecode within the General MIDI driver file **`GSOUND.COL`** (and `ASOUND.COL` for AdLib/Sound Blaster FM synthesis).

---

## 1. In-Game Jukebox Soundtracks (25 Selectable Tunes)

In the game, players can select any of these 25 tunes from the **Music** menu (`@PICKMUSIC`, `@PICKINDEPENDENCE`, `@PICKMILITARY`, `@PICKINDIAN` in `GAME.TXT`). `VICEROY.EXE` routine `0x23360` dispatches them to the audio driver using the track IDs below:

### General Tunes (`@PICKMUSIC`, 12 Tracks + 3 Submenus)

| Dialog Option | Track ID (Hex) | Track ID (Dec) | Track Name | Style / Character |
|:---:|:---:|:---:|:---|---|
| `0` | `0x20` | 32 | **Bird Song** | Gentle pastoral colonial folk tune |
| `1` | `0x21` | 33 | **Smoky Tune** | Appalachian folk fiddle style |
| `2` | `0x22` | 34 | **Cornwall** | Traditional English country folk |
| `3` | `0x23` | 35 | **Shady Grove** | Traditional bluegrass / American folk melody |
| `4` | `0x24` | 36 | **Fiddler's Dance** | Lively colonial square dance / reel |
| `5` | `0x25` | 37 | **Jine the Cavalry** | Civil war / American frontier cavalry march |
| `6` | `0x26` | 38 | **Joe Clark** | "Old Joe Clark" lively reel |
| `7` | `0x27` | 39 | **Little Fiddle** | Delicate colonial violin melody |
| `8` | `0x39` | 57 | **Hornpipe** | Sea shanty / sailors hornpipe |
| `9` | `0x38` | 56 | **Bonny Morn** | Traditional Northumbrian pastoral tune |
| `10` | `0x3a` | 58 | **Hole In The Wall** | English country dance melody (Purcell) |
| `11` | `0x3b` | 59 | **Nightingale** | Melodic colonial flute and harp tune |
| `12` | — | — | *Submenu:* **Independence Tunes** | Opens `@PICKINDEPENDENCE` dialog |
| `13` | — | — | *Submenu:* **Military Tunes** | Opens `@PICKMILITARY` dialog |
| `14` | — | — | *Submenu:* **Indian Tunes** | Opens `@PICKINDIAN` dialog |

> [!NOTE]
> Options `8` and `9` map to non-contiguous track IDs: `Hornpipe` is `0x39` (57) and `Bonny Morn` is `0x38` (56), matching the exact jump table in `VICEROY.EXE` routine `0x23360`.

### Independence Tunes (`@PICKINDEPENDENCE`, 5 Tracks)

| Dialog Option | Track ID (Hex) | Track ID (Dec) | Track Name | Style / Character |
|:---:|:---:|:---:|:---|---|
| `0` | `0x28` | 40 | **Love Forever** | Revolutionary War fife & drum melody |
| `1` | `0x29` | 41 | **York Fusiliers** | March of the Royal Welch / York Fusiliers |
| `2` | `0x2a` | 42 | **Washington Artillery March** | Triumphant Continental brass march |
| `3` | `0x2b` | 43 | **Road to Boston** | Traditional fife and drum battle tune |
| `4` | `0x2c` | 44 | **Independence Way** | Majestic colonial liberty anthem |

### Military Tunes (`@PICKMILITARY`, 4 Tracks)

| Dialog Option | Track ID (Hex) | Track ID (Dec) | Track Name | Style / Character |
|:---:|:---:|:---:|:---|---|
| `0` | `0x2d` | 45 | **The Reveille** | Morning military trumpet call & snare march |
| `1` | `0x2e` | 46 | **Successful Campaign** | Energetic post-battle victory march |
| `2` | `0x2f` | 47 | **Morelli's Lesson** | Classical military fife lesson |
| `3` | `0x30` | 48 | **To Arms** | Urgency muster call to colonial militia |

### Indian Tunes (`@PICKINDIAN`, 4 Tracks)

| Dialog Option | Track ID (Hex) | Track ID (Dec) | Track Name | Style / Character |
|:---:|:---:|:---:|:---|---|
| `0` | `0x31` | 49 | **Indian Victory** | Ceremonial Native American victory drums & flute |
| `1` | `0x32` | 50 | **Natives** | Ambient indigenous tribal flute & percussion |
| `2` | `0x33` | 51 | **Tenochtitlan** | Mesoamerican Aztec rhythmic melody |
| `3` | `0x35` | 53 | **Pizarro at Cuzco** | Incan panpipe & Andean rhythmic tune |

> [!NOTE]
> In `VICEROY.EXE` routine `0x233F0` (`@PICKINDIAN` handler), the game checks if the selected option index is > 2; if so, it increments the index before adding `0x31` (`cmp ax, 2; jle LAB; inc ax; LAB: add ax, 0x31`). Hence, option 3 dispatches to `4 + 0x31 = 0x35` (**Pizarro at Cuzco**). Track `0x34` is skipped by the menu because it is reserved for the Opening Voyage intro theme!

---

## 2. Cutscenes, Animations & Event Themes (0x34, 0x36, 0x37, 0x3C..0x3F)

These tracks complete the continuous 32-track soundtrack block (`0x20`–`0x3F`) in `GSOUND.COL`. They are triggered during key game events, discoveries, and standalone executables:

| Track ID (Hex) | Track ID (Dec) | Associated Executable / Screen / Event | Musical Description |
|:---:|:---:|:---|---|
| `0x34` | 52 | `OPENING.EXE` (`0x01BD8`) / `OpeningCinematicScreen` | **Opening Voyage Theme** (8-voice polyphonic orchestral transatlantic voyage) |
| `0x36` | 54 | `VICEROY.EXE` | **The Friar and the Nun** (Traditional 17th-century Playford country dance) |
| `0x37` | 55 | `VICEROY.EXE` (`0x6153D` `LOSTCITY` rumor 1) | **The Fountain of Youth** (Playford country dance discovery stinger) |
| `0x3c` | 60 | `VICEROY.EXE` (`0x61556` `LOSTCITY` rumor 2) | **Holy City Chime** (Sacred burial mounds / ambient holy bells) |
| `0x3d` | 61 | `CLOSING.EXE` (`0x01043`) / `ClosingCelebrationScreen` | **Victory Celebration** (Triumphant 6-voice Revolution victory parade) |
| `0x3e` | 62 | `VICEROY.EXE` (`0x34400` `TAXOPTIONS`, `KINGTAX`) | **King's Audience** (Royal audience with the Crown King) |
| `0x3f` | 63 | `VICEROY.EXE` | **English Anthem Fanfare** (Solo French horn fanfare of "God Save the King") |

---

## 3. European National Anthems & Special Cues (0x8020..0x8025)

The full 4-voice polyphonic national anthems and religious/loss cues are routed through driver table `0x8020`–`0x8025` (CS:`0x2AB6`). In `VICEROY.EXE` routine `0x57D53`, the game plays the European national anthem by loading `AX = 0x8020 + nationIndex`:

| Track ID (Hex) | Track ID (Dec) | Associated Nation / Event | Musical Description |
|:---:|:---:|:---|---|
| `0x8020` | 32800 | English Colonizers (`nationIndex = 0`) | **English National Anthem** ("God Save the King", full 4-voice arrangement) |
| `0x8021` | 32801 | French Colonizers (`nationIndex = 1`) | **French National Anthem** ("La Marseillaise", full 4-voice arrangement) |
| `0x8022` | 32802 | Spanish Colonizers (`nationIndex = 2`) | **Spanish National Anthem** ("Marcha Real", full 4-voice arrangement) |
| `0x8023` | 32803 | Dutch Colonizers (`nationIndex = 3`) | **Dutch National Anthem** ("Wilhelmus van Nassouwe", full 4-voice arrangement) |
| `0x8024` | 32804 | Church / Cathedral Crossings | **Church Hymn** (Sacred pipe organ chorale) |
| `0x8025` | 32805 | Defeat / Colony Destruction | **Defeat Loss Dirge** (Solemn string adagio) |

> [!IMPORTANT]
> **What about tracks `0x40`–`0x5C`?**
> In `GSOUND.COL`, table `0x40`–`0x5C` (CS:`0x2AC4`) contains sound effects and driver stubs (e.g. `0x4D`, `0x52`, `0x53`, `0x54`, `0x58` all call CS:`0x30C1`, which is literally `or ah, ah; ret`). These are not musical compositions and have been pruned from the music jukebox player.

---

## 4. Driver Architecture & Data Layout in `GSOUND.COL`

`GSOUND.COL` is an MS-DOS MZ executable driver designed for MPU-401 General MIDI:

- **Dispatch Tables:**
  - `0x2a5c` (File `0x2c5c`): Base Table (Tracks `0x00`–`0x08`, 9 entries)
  - `0x2a6e` (File `0x2c6e`): Continuous Soundtrack Table (Tracks `0x20`–`0x3f`, 32 musical entries)
  - `0x2ab6` (File `0x2cb6`): Anthems & Cues Table (Tracks `0x8020`–`0x8025`, 6 musical entries)
  - `0x2ac4` (File `0x2cc4`): SFX and Driver Stubs Table (Tracks `0x40`–`0x5c`)
- **Sequence Bytecode (`0x3520`..`0xb4a0`):**
  - Sequences are packed as streams of `[pitch][duration]` tick pairs (at the hardware `60.88 Hz` tick rate), chords (`0xEC`/`0xED`), subroutines/loops, control change tokens (`0xF0`/`0xF1`/`0xC1`/`0xC2`/`0xF2`), velocity (`0xF4`), and program change (`0xF8`) selectors, which `Gsound::createStandardMidi()` translates into SMF Type 1 VLQ delta-times.

For the in-depth technical analysis, opcode specification, voice context structures, and hardware PIT timing calculations, see **[GSOUND Driver Architecture & Sequence Specification](gsound-driver-architecture.md)**.
