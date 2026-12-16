# Colonization Audio Reference: COLDIG.BIN and Driver Disassembly

This document describes the digitized audio format, reverse-engineered driver architecture, and verified sound effects mapping for *Sid Meier's Colonization* (MicroProse, 1994).

---

## 1. Overview of COLDIG.BIN

- **Filename:** `COLDIG.BIN`
- **Filesize:** `993,755 bytes`
- **Audio Format:** Raw 8-bit unsigned PCM (`AUDIO_U8`), mono, headerless.
- **Centerline / Silence:** `0x80` (128) / `0x7F` (127).
- **Structure:** Exactly 35 contiguous sound effects (IDs `0` through `34`) spanning all 993,755 bytes without gaps.

In the original DOS release, sound drivers (`ASOUND.COL`, `GSOUND.COL`, `RSOUND.COL`, `PSOUND.COL`) detect EMS memory (`EMMXXXX0` via `INT 67h`) and page `COLDIG.BIN` into conventional or expanded memory to stream PCM samples to the Sound Blaster DAC.

---

## 2. Driver Index Table (35 Sound Effects)

All four `.COL` sound drivers embed an identical 35-entry table (each entry being 8 bytes: 32-bit offset and 32-bit length).

- **Sounds 0–4 (19,050 Hz):** Distance-attenuated war drum hits (~0.25s each).
- **Sounds 5–34 (11,025 Hz):** Combat sounds, native attacks, naval battles, colony events, and ambient effects.

| ID (0-idx) | Viewer # (1-idx) | Constant (`Colonize::SoundId`) | Offset | Length (bytes) | Sample Rate | Duration | Description / In-Game Trigger |
| :---: | :---: | :--- | :---: | :---: | :---: | :---: | :--- |
| `0` | `01` | `WarDrumLoudest` | `0` | 4,960 | 19,050 Hz | 0.26s | War drum beat (loudest / point-blank) |
| `1` | `02` | `WarDrumClose` | 4,960 | 4,952 | 19,050 Hz | 0.26s | War drum beat (close distance, -2 dB) |
| `2` | `03` | `WarDrumMedium` | 9,912 | 4,833 | 19,050 Hz | 0.25s | War drum beat (medium distance, -5 dB) |
| `3` | `04` | `WarDrumFar` | 14,745 | 4,683 | 19,050 Hz | 0.25s | War drum beat (far distance, -8 dB) |
| `4` | `05` | `WarDrumDistant` | 19,428 | 4,718 | 19,050 Hz | 0.25s | War drum beat (distant echo, -12 dB) |
| `5` | `06` | `NativeAttackDragoon` | 24,146 | 46,745 | 11,025 Hz | 4.24s | Native attack war cry (vs Dragoon / Cavalry, paired with sfx 14) |
| `6` | `07` | `NativeAttackRaid` | 70,891 | 39,737 | 11,025 Hz | 3.60s | Native attack war cry (Raid / Village assault) |
| `7` | `08` | `NativeAttackCavalry` | 110,628 | 51,364 | 11,025 Hz | 4.66s | Native attack war cry (vs Scout / Cavalry movement, paired with sfx 8) |
| `8` | `09` | `CavalryGallop` | 161,992 | 61,684 | 11,025 Hz | 5.59s | Horse steps / cavalry charge movement |
| `9` | `10` | `GoodsBoycottTeaParty` | 223,676 | 45,999 | 11,025 Hz | 4.17s | Boston Tea Party / Boycott protest (cargo dumped in sea with crowd cheers) |
| `10` | `11` | `NavalCombat` | 269,675 | 42,299 | 11,025 Hz | 3.84s | Naval battle (cannons firing and swords clashing) |
| `11` | `12` | `NativeAttackAmbush` | 311,974 | 39,737 | 11,025 Hz | 3.60s | Native ambush war cry (paired with musket fire 32) |
| `12` | `13` | `WagonTrain` | 351,711 | 38,912 | 11,025 Hz | 3.53s | Wagon train / creaking wagon wheels |
| `13` | `14` | `ColonyFounded` | 390,623 | 60,739 | 11,025 Hz | 5.51s | Colony founded / established fanfare |
| `14` | `15` | `DragoonAttackGunfire`| 451,362 | 61,684 | 11,025 Hz | 5.59s | Dragoon / cavalry attack with gunfire |
| `15` | `16` | `SonsOfLibertyCheering`| 513,046 | 57,327 | 11,025 Hz | 5.20s | People cheering and clapping (Sons of Liberty 50%/100% sentiment) |
| `16` | `17` | `ShipSinking` | 570,373 | 46,480 | 11,025 Hz | 4.22s | Ship sinking / bubbling water (`SHIPSUNK` event) |
| `17` | `18` | `GunfireRicochetLand` | 616,853 | 12,040 | 11,025 Hz | 1.09s | Gunfire missing target / bullet ricochet (land combat miss) |
| `18` | `19` | `CannonballWaterSplash`| 628,893 | 12,545 | 11,025 Hz | 1.14s | Cannonball splashing into ocean (naval combat miss) |
| `19` | `20` | `ColonyBurning` | 641,438 | 59,707 | 11,025 Hz | 5.42s | Fire / colony or native village burning down (`INDIANBURN` event) |
| `20` | `21` | `UnitPerishing` | 701,145 | 22,418 | 11,025 Hz | 2.03s | Unit perishing / casualty death cry (unit destroyed) |
| `21` | `22` | `WeaponReload` | 723,563 | 8,557 | 11,025 Hz | 0.78s | Musket reload / arming colonist into soldier or dragoon |
| `22` | `23` | `MusketVolley` | 732,120 | 42,496 | 11,025 Hz | 3.85s | Multiple gunfire / infantry musket volley attack |
| `23` | `24` | `SmallCannonClose` | 774,616 | 5,894 | 11,025 Hz | 0.53s | Field artillery / small cannon blast (close) |
| `24` | `25` | `SmallCannonDistant` | 780,510 | 7,941 | 11,025 Hz | 0.72s | Field artillery / small cannon blast (distant) |
| `25` | `26` | `HeavyCannonClose` | 788,451 | 20,992 | 11,025 Hz | 1.90s | Heavy fortress / coastal cannon blast (close) |
| `26` | `27` | `HeavyCannonDistant` | 809,443 | 34,623 | 11,025 Hz | 3.14s | Heavy fortress / coastal cannon blast (distant) |
| `27` | `28` | `ArtilleryBombardment`| 844,066 | 19,299 | 11,025 Hz | 1.75s | Artillery bombardment (cannon fire with marching steps) |
| `28` | `29` | `ShipDamaged` | 863,365 | 30,207 | 11,025 Hz | 2.74s | Cannon blast when ship damaged (needs drydock repairs, `SHIPDAMAGE`) |
| `29` | `30` | `ShipEvades` | 893,572 | 11,071 | 11,025 Hz | 1.00s | Cannon blast when ship successfully evades attack (`EVASIVE`) |
| `30` | `31` | `NavalCannonBlast` | 904,643 | 13,629 | 11,025 Hz | 1.24s | Fort / naval duel cannon blast |
| `31` | `32` | `MusketShot1` | 918,272 | 5,455 | 11,025 Hz | 0.49s | Musket single shot attack 1 |
| `32` | `33` | `MusketShot2` | 923,727 | 9,407 | 11,025 Hz | 0.85s | Musket single shot attack 2 |
| `33` | `34` | `ColonyCaptured` | 933,134 | 36,299 | 11,025 Hz | 3.29s | Settlement stormed and captured (`CAPTURED` event) |
| `34` | `35` | `ColonyDestroyed` | 969,433 | 24,322 | 11,025 Hz | 2.21s | Settlement razed to the ground (`BURNED` event) |

---

## 3. Disassembly Findings: Driver Event Routines

Reverse-engineering of `GSOUND.COL` (dispatch routine at file offset `0x32c4`–`0x3420` and dispatch table at `0x2ce2`):

1. **Paired Distance Sounds:**
   - **War Drums (0–4):** 5-stage distance attenuation (identical source waveform mathematically scaled by ~1.25x / 2 dB per stage).
   - **Small Cannon (23 & 24):** Close blast (0.53s) vs distant rumble (0.72s).
   - **Heavy Cannon (25 & 26):** Close fort gun blast (1.90s) vs distant artillery roar (3.14s).

2. **Missed Attacks (Land vs Naval):**
   - **Sound 17 (`GunfireRicochetLand`):** Fired in land combat when a musket shot misses (ricochet sound).
   - **Sound 18 (`CannonballWaterSplash`):** Fired in naval combat when a cannonball misses a ship and splashes into the ocean (broadband transient decaying into liquid disturbance).

3. **Combined Audio/MIDI Events in `GSOUND.COL`:**
   - `0x33bf`: Native Attack 1 (sfx 5) + Dragoon Gunfire (sfx 14) + Battle MIDI (`0x800a`).
   - `0x33d8`: Native Attack 3 (sfx 7) + Cavalry Gallop (sfx 8) + Battle MIDI (`0x800a`).
   - `0x32d4`: Native Ambush (sfx 11) + Musket Shot 2 (sfx 32) + Combat MIDI (`0x7ef0`).
   - `0x32e6`: Musket Volley (sfx 22) + Musket Shot 1 (sfx 31) + Battle sting (`0x7ed4`).
   - `0x331c`: Boycott/Tea Party (sfx 9) + Cheering fanfare (`0x7f3c`).
   - `0x3358`: Ship Sinking (sfx 16) + Naval defeat theme (`0x7e32`).
   - `0x336a`: Unit Perishing (sfx 20) + Death theme (`0x7e54`).
   - `0x337c`: Ship Damaged (sfx 28) + Naval damage sting (`0x7fac`).
   - `0x338e`: Colony Destroyed (sfx 34) + Destruction theme (`0x7fea`).
   - `0x33ac`: Colony Sacked/Captured (sfx 33) + Sacking theme (`0x803c`).

---

## 4. Usage in libcolonize

```cpp
#include <colonize/Coldig.h>
#include <colonize/SoundId.h>

Colonize::Coldig coldig("/path/to/colonization/COLDIG.BIN");

// Access by index (0..34)
const auto& sfx = coldig.getSound(0);

// Access by strongly typed enum
const auto& cannon = coldig.getSound(Colonize::SoundId::HeavyCannonClose);

// Export to standard WAV file
coldig.exportWav(25, "cannon.wav");
```
