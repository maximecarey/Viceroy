# Colonization Music Soundtrack Reference

This document provides a comprehensive reference of all soundtrack pieces, cinematic themes, national anthems, and event fanfares in Sid Meier's Colonization (MicroProse, 1994).

Music sequences were arranged and programmed by **Ken Lagace**. They are stored in proprietary tokenized MIDI sequence bytecode within the General MIDI driver file **`GSOUND.COL`** (and `ASOUND.COL` for AdLib/Sound Blaster FM synthesis).

---

## 1. In-Game Jukebox Soundtracks (25 Selectable Tunes)

In the game, players can select any of these 25 tunes from the **Music** menu (`@PICKMUSIC`, `@PICKINDEPENDENCE`, `@PICKMILITARY`, `@PICKINDIAN` in `GAME.TXT`). `VICEROY.EXE` routine `0x23360` dispatches them to the audio driver using the track IDs below:

### General Tunes (12 Tracks)

| Track ID (Hex) | Track ID (Dec) | Track Name | Style / Character |
|:---:|:---:|:---|---|
| `0x20` | 32 | **Bird Song** | Gentle pastoral colonial folk tune |
| `0x21` | 33 | **Smoky Tune** | Appalachian folk fiddle style |
| `0x22` | 34 | **Cornwall** | Traditional English country folk |
| `0x23` | 35 | **Shady Grove** | Traditional bluegrass / American folk melody |
| `0x24` | 36 | **Fiddler's Dance** | Lively colonial square dance / reel |
| `0x25` | 37 | **Jine the Cavalry** | Civil war / American frontier cavalry march |
| `0x26` | 38 | **Joe Clark** | "Old Joe Clark" lively reel |
| `0x27` | 39 | **Little Fiddle** | Delicate colonial violin melody |
| `0x38` | 56 | **Bonny Morn** | Traditional Northumbrian pastoral tune |
| `0x39` | 57 | **Hornpipe** | Sea shanty / sailors hornpipe |
| `0x3a` | 58 | **Hole In The Wall** | English country dance melody (Purcell) |
| `0x3b` | 59 | **Nightingale** | Melodic colonial flute and harp tune |

### Independence Tunes (5 Tracks)

| Track ID (Hex) | Track ID (Dec) | Track Name | Style / Character |
|:---:|:---:|:---|---|
| `0x28` | 40 | **Love Forever** | Revolutionary War fife & drum melody |
| `0x29` | 41 | **York Fusiliers** | March of the Royal Welch / York Fusiliers |
| `0x2a` | 42 | **Washington Artillery March** | Triumphant Continental brass march |
| `0x2b` | 43 | **Road to Boston** | Traditional fife and drum battle tune |
| `0x2c` | 44 | **Independence Way** | Majestic colonial liberty anthem |

### Military Tunes (4 Tracks)

| Track ID (Hex) | Track ID (Dec) | Track Name | Style / Character |
|:---:|:---:|:---|---|
| `0x2d` | 45 | **The Reveille** | Morning military trumpet call & snare march |
| `0x2e` | 46 | **Successful Campaign** | Energetic post-battle victory march |
| `0x2f` | 47 | **Morelli's Lesson** | Classical military fife lesson |
| `0x30` | 48 | **To Arms** | Urgency muster call to colonial militia |

### Indian Tunes (4 Tracks)

| Track ID (Hex) | Track ID (Dec) | Track Name | Style / Character |
|:---:|:---:|:---|---|
| `0x31` | 49 | **Indian Victory** | Ceremonial Native American victory drums & flute |
| `0x32` | 50 | **Natives** | Ambient indigenous tribal flute & percussion |
| `0x33` | 51 | **Tenochtitlan** | Mesoamerican Aztec rhythmic melody |
| `0x34` | 52 | **Pizarro at Cuzco** | Incan panpipe & Andean rhythmic tune |

---

## 2. Cutscenes, Animations & Event Fanfares

These tracks are triggered during key game events and cinematic screens (`CALLF 1810:04c0` in `VICEROY.EXE`):

| Track ID (Hex) | Track ID (Dec) | Associated Screen / Event | Musical Description |
|:---:|:---:|:---|---|
| `0x3e` | 62 | `OpeningCinematicScreen` | **Opening Voyage Theme** (Caravel sailing across Atlantic) |
| `0x3f` | 63 | `WoodcutScreen` | **Woodcut / Discovery Fanfare** (Pacific Ocean, Fountain of Youth) |
| `0x54` | 84 | `KingAudienceScreen` | **King's Court Audience** (Baroque courtly chamber music) |
| `0x57` | 87 | `DeclarationSignatureScreen` | **Declaration of Independence Fanfare** |
| `0x4d` | 77 | `ClosingCelebrationScreen` | **Revolution Victory Celebration** |
| `0x58` | 88 | Continental Congress | **Founding Father Elected Fanfare** |
| `0x56` | 86 | Boston Tea Party (`TEAPARTY`) | **Boycott / Sons of Liberty Rebellion Stinger** |
| `0x02` / `0x52` | English Nation Actions | **English National Anthem ("God Save the King")** |
| `0x03` / `0x53` | French Nation Actions | **French National Anthem** |
| `0x04` / `0x55` | Spanish Nation Actions | **Spanish Royal March ("Marcha Real")** |
| `0x05` / `0x5b` | Dutch Nation Actions | **Dutch National Anthem ("Wilhelmus van Nassouwe")** |
| `0x5c` | 92 | Defeat / Colony Fall | **Defeat / Game Over Dirge** |

---

## 3. Driver Architecture & Data Layout in `GSOUND.COL`

`GSOUND.COL` is an MS-DOS MZ executable driver designed for MPU-401 General MIDI:

- **Dispatch Tables:**
  - `0x2a5c` (File `0x2c5c`): Base Table (Tracks `0x00`–`0x08`, 9 entries)
  - `0x2a6e` (File `0x2c6e`): SFX & Jukebox Table (Tracks `0x20`–`0x3f`, 32 entries)
  - `0x2ac4` (File `0x2cc4`): Event & Cinematic Table (Tracks `0x40`–`0x5c`, 29 entries)
- **Sequence Bytecode (`0x3520`..`0xb4a0`):**
  - Sequences are packed as streams of variable-length delta time delays, MIDI Note-On/Off byte pairs (pitch + duration), running status channels, control change tokens, and program change (instrument) selectors.
