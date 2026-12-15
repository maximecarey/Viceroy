# GSOUND Music Driver Architecture & Sequence Specification

This document provides a comprehensive technical reference for the MicroProse **`GSOUND.COL`** audio driver used in *Sid Meier's Colonization* (1994), designed and composed by **Ken Lagace**.

It covers the driver's internal architecture, MZ file layout, exported API interface, voice memory contexts, bytecode opcode format, channel allocation dispatch, hardware PIT timer clocking, and the Standard MIDI File (SMF Type 1) reconstruction workflow implemented in Viceroy.

---

## 1. Driver Overview & File Format

`GSOUND.COL` is a 16-bit real-mode MS-DOS **MZ executable** driver loaded by the main game executable (`VICEROY.EXE`) into conventional memory. It acts as an autonomous General MIDI / Roland MPU-401 sequencer and synthesizer driver.

### 1.1 Header Structure

The file begins with a standard MS-DOS MZ header (32 paragraphs = 512 bytes, offset `0x0000`–`0x01FF`). The code image begins at file offset `0x0200` (`CS:0000`):

| File Offset | Memory Offset | Description |
|---|---|---|
| `0x0000` | Header | MZ Header (`4D 5A`, 17 relocations, 91 pages) |
| `0x0200` | `CS:0000` | Driver code segment (`CS`) |
| `0x0210` | `CS:0010` | Identification string: `"Coloniz GMID09-12-94NO"` |
| `0x2C6E` | `CS:2A6E` | Soundtrack track dispatch table (Tracks `0x20`–`0x3F`, 32 entries) |
| `0x2CB6` | `CS:2AB6` | Anthems & Special Cues dispatch table (Tracks `0x8020`–`0x8025`, 6 entries) |
| `0x2CC4` | `CS:2AC4` | SFX and driver stubs table (Tracks `0x40`–`0x5C`) |
| `0x3420` | `DS:0000` | Driver data segment (`DS_BASE_OFFSET`) & sequence bytecode |

```mermaid
flowchart TD
    MZ[MZ Header (0x0000 - 0x01FF)] --> Code[Driver Code Segment CS (0x0200 - 0x341F)]
    Code --> ID[Driver ID: 'Coloniz GMID09-12-94NO' (0x0210)]
    Code --> Dispatch[Function Dispatch Table (0x0226)]
    Code --> TrackTable[Track Dispatch Table (0x2C6E)]
    Code --> DS[Driver Data Segment DS (0x3420+)]
    DS --> VoiceCtx[Voice Context Buffers (0x8096, 0x80be...)]
    DS --> Bytecode[Sequence Bytecode Streams (0x0000 - 0x805E)]
```

---

## 2. Driver Export Interface

The host application (`VICEROY.EXE`) communicates with the driver via far calls to entry points specified in the driver header vector at `CS:0026`:

| Function Offset | Routine (CS) | Parameters | Purpose |
|---|---|---|---|
| `0x0232` | `0x1958` | `(cardType, port, irq)` | **Driver Initialization**: Configures MPU-401 UART mode (`0x330`), installs interrupt handling. |
| `0x0234` | `0x19BC` | `(trackId)` | **Play Track**: Decodes track ID, routes through track dispatch tables, resets voice contexts, and begins playback. |
| `0x0236` | `0x1A33` | *None* | **Sequencer Tick Update**: Called periodically by the game timer interrupt to advance durations and decode sequence bytecodes. |
| `0x0238` | `0x1A97` | *None* | **Stop / Reset**: Silences all active voices with All-Notes-Off (`0xB0 0x7B 0x00`) and clears channel states. |

### Host Invocation Workflow

```mermaid
sequenceDiagram
    participant Game as VICEROY.EXE
    participant PIT as 8253 PIT Timer 0
    participant Driver as GSOUND.COL

    Game->>Driver: Call 0x1958 (Init MPU-401 Port 0x330)
    Game->>PIT: Set Divisor 1960 (608.76 Hz)
    Game->>Driver: Call 0x19BC (Play Track 0x30 "To Arms")
    loop Every 10 PIT Interrupts (60.88 Hz)
        PIT->>Game: INT 08h
        Game->>Driver: Call 0x1A33 (Sequencer Tick)
        Driver->>Driver: Decrement voice durations
        Driver->>MPU401: Send MIDI NoteOn/NoteOff/CC events
    end
    Game->>Driver: Call 0x1A97 (Stop Music)
```

---

## 3. Memory Layout & Voice Context Structure

The sequencer manages up to 9 concurrent polyphonic voices simultaneously. Each voice maintains a 40-byte (`0x28`-byte) context structure in the driver's data segment (`DS_BASE_OFFSET = 0x3420`):

| Voice Index | Structure Address | Default Channel | Typical Role |
|:---:|:---:|:---:|---|
| 0 | `0x8096` | 1 | Melodic Lead / Fife / Flute |
| 1 | `0x80E6` | 2 | Harmony 1 / Violin |
| 2 | `0x810E` | 3 | Harmony 2 / Viola |
| 3 | `0x8136` | 4 | Accompaniment / Bass / Cello |
| 4 | `0x815E` | 5 | Countermelody |
| 5 | `0x8186` | 6 | Additional polyphonic voice |
| 6 | `0x81AE` | 7 | Secondary instrument |
| 7 | `0x81D6` | 8 | Secondary instrument |
| **8** | `0x80BE` | **9** | **Percussion / GM Drum Kit (Snare, Bass Drum)** |

### Voice Context Field Layout

Each voice structure contains runtime state:

```
Offset  Size  Field Description
+0x00   Byte  Active Flag (0 = Inactive, 1 = Active voice)
+0x05   Byte  Current Program Change (MIDI Instrument)
+0x06   Byte  Current Velocity (0 - 127)
+0x09   Byte  Current Duration Counter (decremented each 60.88 Hz tick)
+0x0F   Byte  Stereo Pan Position (0 = Left, 64 = Center, 127 = Right)
+0x10   Byte  Channel Volume (MIDI Controller 7, 0 - 127)
+0x11   Byte  Pitch Bend Value (0 - 127, Center = 64)
+0x14   Word  Note duration accumulator
+0x16   Word  Instruction Pointer (IP relative to DS:0000)
+0x18   Word  Outer Loop Start IP (set by 0xFF 0x00 and updated on loop exit)
+0x1A   Word  Inner Loop Start IP (set by 0xFE 0x00 and updated on loop exit)
+0x1C   Word  Outer Loop Counter (decremented on 0xFF count)
+0x1E   Word  Inner Loop Counter (decremented on 0xFE count)
+0x20   Word  Transposition Offset
```

---

## 4. Sequence Bytecode Opcode Specification

Sequence bytecodes are stored as compact token streams starting from `0x0000` relative to `DS_BASE_OFFSET` (`0x3420` in file).

### 4.1 Note & Duration Tokens (`0x00`–`0x7F`)

- **Standard Note**: Two bytes: `[pitch] [duration]`
  - `pitch > 0`: Emits MIDI Note-On (`0x90 | ch, pitch, velocity`), schedules Note-Off (`0x80 | ch, pitch, 0`) after `duration` ticks.
  - `pitch == 0`: Rest for `duration` ticks.
  - `pitch == 0 && duration == 0`: **End of Voice Stream** (voice becomes inactive).

### 4.2 Polyphonic Chords (`0xED`) & Dynamic Sequence Patching (`0xEA`–`0xEC`)

- **Polyphonic Chord (`0xED`)**: `[0xED] [count] [pitch_1] ... [pitch_count] [duration]`
  - Emits simultaneous Note-On events for all listed pitches (applying active voice transposition).
  - Advances the timeline by `duration` ticks.
- **Random Table Patch (`0xEC`)**: `[0xEC] [count] [byte_0] ... [byte_{count-1}] [dstOffset]`
  - Selects one entry at random from the `count` candidate bytes and patches mutable DS sequence memory at `(ip + 2) + dstOffset + count + 1`, then advances `IP` by `count + 3`. (Not a chord.)
- **Random Range Patch (`0xEB`)**: `[0xEB] [min] [max] [dstOffset]`
  - Generates a random byte in `[min, max]` and patches mutable DS sequence memory at `(ip + 3) + dstOffset + 1`.
- **Indexed Table Patch (`0xEA`)**: `[0xEA] [varIdx] [count] [byte_0] ... [byte_{count-1}] [dstOffset]`
  - Indexes the byte table using shared VM variable `var[varIdx]` and writes the selected byte into `(ip + 3) + dstOffset + count + 1`.

### 4.3 MIDI Control & Expression Opcodes

| Opcode | Parameters | Function | MIDI Translation |
|---|---|---|---|
| `0xF0` | `[pan]` | **Set Stereo Pan** | Controller 10 (`0xB0 | ch, 10, pan`) |
| `0xF1` | `[vol]` | **Set Channel Volume** | Controller 7 (`0xB0 | ch, 7, vol`) |
| `0xF2` | `[bend]` | **Set Pitch Bend** | Pitch Bend (`0xE0 | ch, 0, bend & 0x7F`) |
| `0xF4` | `[vel]` | **Set Velocity** | Updates voice default velocity for subsequent notes |
| `0xF8` | `[prog]` | **Program Change** | Program Change (`0xC0 | ch, prog`) |
| `0xC1` | `[chor]` | **Set Chorus Level** | Controller 93 (`0xB0 | ch, 93, chor`) |
| `0xC2` | `[rev]` | **Set Reverb Level** | Controller 91 (`0xB0 | ch, 91, rev`) |
| `0xEE` | `[semi]` | **Key Transpose** | Signed semitone transpose added to subsequent note pitches |
| `0xBB` | `[range]` | **Pitch Bend Sensitivity** | RPN 0,0 Data Entry MSB (`CC 101=0, CC 100=0, CC 6=range, CC 38=0`) |

> [!IMPORTANT]
> **Opcode `0xF1` is Channel Volume, NOT Tempo:**
> In early reverse-engineering attempts, opcode `0xF1` was mistaken for a Set Tempo event. Disassembly of CS:`0x04AB` proves that it pushes `AX = 7` and calls `0x0329`, sending MIDI CC 7 (Volume). Decoding it as tempo caused tracks to crawl at 19–25 BPM whenever quiet sections occurred.

### 4.4 Flow Control & Looping Opcodes

| Opcode | Parameters | Description |
|---|---|---|
| `0xFA` | `[target:word16]` | **Call Subroutine**: Saves return address (`IP + 3`) in voice slot `[+0x22]` and jumps to `target`. |
| `0xF9` | *None* | **Return Subroutine**: Jumps to saved return address and clears `[+0x22]`. |
| `0xFF` | `[count:byte]` | **Outer Loop**: If `count == 0`, marks loop start (`loopStartIp[0] = IP + 2`). If `count > 0`, loops `count` times. On final loop exit, updates `loopStartIp[0] = IP + 2` to cleanly support sequential loops. |
| `0xFE` | `[count:byte]` | **Inner Loop**: If `count == 0`, marks loop start for both inner (`loopStartIp[1]`) and outer (`loopStartIp[0]`). On every loop-back as well as on exit, updates **both** `loopStartIp[1]` and `loopStartIp[0] = loopStartIp[1]` (`CS:035a`–`0x0382`). |
| `0xFB` | `[target:word16]` | **Unconditional Jump**: Jumps to `target` (used both for skipping ahead and for harmony voices jumping to a shared melody stream). Offline export halts a voice only when an `(ip, cnt0, cnt1, retAddr, loopStart0, loopStart1, transpose, vars[0..255])` VM state repeats. |
| `0xFC` | `[target:word16]` | **Loop Restart Jump**: Jumps to `target` and resets `IP = loopStartIp[0] = loopStartIp[1] = target` (`CS:03bc`), guarded by the same VM loop-repeat check as `0xFB` during offline export. |
| `0xC5`–`0xD4` | `[vA] [arg2] [target:word16]` | **Conditional Jump / Call**: Compares shared VM byte variables (`DS:0x5C[vA]`, `==`, `!=`, `<`, `>`) against an immediate byte (`0xD1`–`0xD4` jump, `0xC9`–`0xCC` call) or `var[arg2]` (`0xCD`–`0xD0` jump, `0xC5`–`0xC8` call). Used across voices to synchronize first/second endings (e.g. *Hornpipe*). |
| `0xD5`–`0xE9` | *1 or 2 args* | **Shared VM Arithmetic & Assignment**: `0xE9` (`var[a]=imm`), `0xE8` (`var[a]=var[b]`), `0xE7` (patch sequence byte from `var[a]`), `0xE6`/`0xE5` (`var[a]++`/`--`), and `0xD5`–`0xE4` binary ops (`+`, `-`, `*`, `/`, `%`, `&`, `|`, `^` with imm or `var[b]`). |
| `0xC4` | `[stub:word16]` | **Driver Code Stub Call**: Invokes track-specific native 16-bit helper (`0x2E02` duration toggle in *Cornwall*, `0x2C66` pitch swap in *Joe Clark*). |
| `0xFD` | *None* | **End of Track**: Explicit track termination. |

---

## 5. Voice Dispatch & Channel Allocation

When starting a track via `0x19BC`, the driver routine parses the track definition in `CS:2A6E` (file offset `0x2C6E`).

### 5.1 Dispatch Routines

- **Melodic Dynamic Allocation (`0x16CD`)**:
  Iterates through free voices `0..5` and dynamically assigns them channels `1..6`.
- **Dedicated Percussion / Drum Channel (`0x17E0`)**:
  Loads `DX = 9` and points to context `0x80BE`. When messages are sent, `DX` is OR'd with `0xB0` / `0x90`, targeting **General MIDI Channel 9** (`0x99` Note-On). On General MIDI synths, Channel 9 (10 in 1-based indexing) triggers the drum kit where pitch 38 is Acoustic Snare and pitch 40 is Electric Snare.
- **Fixed Melodic Channels (`0x17E8`..`0x1820`)**:
  Assigns fixed channels 8 down to 1 (`0x17E8` = Ch 8, `0x17F0` = Ch 7, ..., `0x1820` = Ch 1). Used by multi-timbral tracks like *Opening Voyage* (`0x34`).

### 5.2 Complete Track Channel Map

| Track ID | Track Name | Voices & Assigned MIDI Channels |
|:---:|:---|---|
| `0x20` | **Bird Song** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x21` | **Smoky Tune** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4 |
| `0x22` | **Cornwall** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4 |
| `0x23` | **Shady Grove** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, Voice 5: Ch 6 |
| `0x24` | **Fiddler's Dance** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x25` | **Jine the Cavalry** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x26` | **Joe Clark** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, Voice 5: Ch 6 |
| `0x27` | **Little Fiddle** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4 |
| `0x28` | **Love Forever** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, **Voice 5: Ch 9 (Drums)** |
| `0x29` | **York Fusiliers** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, **Voice 4: Ch 9 (Drums)** |
| `0x2A` | **Washington Artillery March** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, **Voice 5: Ch 9 (Drums)** |
| `0x2B` | **Road to Boston** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, **Voice 5: Ch 9 (Drums)** |
| `0x2C` | **Independence Way** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, **Voice 5: Ch 9 (Drums)** |
| `0x2D` | **The Reveille** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, **Voice 5: Ch 9 (Drums)** |
| `0x2E` | **Successful Campaign** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, **Voice 4: Ch 9 (Drums)** |
| `0x2F` | **Morelli's Lesson** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, **Voice 4: Ch 9 (Drums)** |
| `0x30` | **To Arms** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, **Voice 4: Ch 9 (Drums)** |
| `0x31` | **Indian Victory** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, **Voice 4: Ch 9 (Drums)** |
| `0x32` | **Natives** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x33` | **Tenochtitlan** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x34` | **Opening Voyage** | Voices 0–7: Ch 1, Ch 2, Ch 3, Ch 4, Ch 5, Ch 6, Ch 7, Ch 8 (8-voice polyphony) |
| `0x35` | **Pizarro at Cuzco** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x36` | **The Friar and the Nun** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x37` | **Fountain of Youth** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, Voice 5: Ch 6 |
| `0x38` | **Bonny Morn** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, Voice 5: Ch 6 |
| `0x39` | **Hornpipe** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4 |
| `0x3A` | **Hole in the Wall** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x3B` | **Nightingale** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3 |
| `0x3C` | **Holy City Chime** | Voice 0: Ch 1 |
| `0x3D` | **Victory Celebration** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5, **Voice 5: Ch 9 (Drums)** |
| `0x3E` | **King's Audience** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4, Voice 4: Ch 5 |
| `0x3F` | **English Anthem** | Voice 0: Ch 1 (Solo French horn fanfare) |
| `0x8020` | **English National Anthem** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4 ("God Save the King") |
| `0x8021` | **French Anthem** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4 ("La Marseillaise") |
| `0x8022` | **Spanish Anthem** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4 ("Marcha Real") |
| `0x8023` | **Dutch Anthem** | Voice 0: Ch 1, Voice 1: Ch 2, Voice 2: Ch 3, Voice 3: Ch 4 ("Wilhelmus van Nassouwe") |
| `0x8024` | **Church Hymn** | Voice 0: Ch 1, Voice 1: Ch 2 (Sacred pipe organ chorale) |
| `0x8025` | **Defeat / Loss** | Voice 0: Ch 1, Voice 1: Ch 2 (Solemn string adagio) |

> [!NOTE]
> Entries in driver table `0x40`–`0x5C` (CS:`0x2AC4`) are SFX and driver stubs (e.g., routines that simply execute `or ah, ah; ret`). They are not music sequences and are intentionally excluded from the music sequencer.

---

## 6. Hardware PIT Timing & Sequencer Clocking

In the original DOS game, note durations are not stored in arbitrary musical divisions; they are counts of hardware timer interrupts.

### 6.1 Timer Configuration in `VICEROY.EXE`

Disassembly of `VICEROY.EXE` at file offset `0xC68F` and interrupt handler at `0xC4D0` reveals the complete timer clocking chain:
1. `MOV AL, 36h; OUT 43h, AL`: Programs Intel 8253 Programmable Interval Timer (PIT) Channel 0 in Mode 3 (square wave).
2. `PUSH 07A8h; CALL FAR [13F4:000E]`: Sets the PIT divisor to `0x07A8` (1960 decimal).
3. The base PIT input clock is:
   $$\text{PIT Frequency} = \frac{1\,193\,181.666}{1960} \approx 608.766\text{ Hz}$$
4. Inside the `INT 08h` interrupt handler (`VICEROY.EXE` offset `0xC4D0`), the handler first tests bit 0 of the interrupt counter:
   ```assembly
   CS:000A  ADD WORD PTR [929C], 1
   CS:0010  ADC WORD PTR [929E], 0
   CS:0015  TEST WORD PTR [929C], 1
   CS:001B  JZ  003B                ; Only continue on even interrupts!
   CS:001D  JMP 002C                ; On odd interrupts, send EOI and IRET immediately
   ```
   This divides the interrupt rate by **2** ($608.766 / 2 = 304.383\text{ Hz}$).
5. On even interrupts, a secondary software down-counter at `[0x0364]` decrements and triggers the music sequencer tick callback (`CALL FAR [1036:0061]`) when it reaches 0, reloading with **5**:
   $$\text{Sequencer Tick Rate} = \frac{608.766}{2 \times 5} = \frac{608.766}{10} \approx \mathbf{60.8766\text{ Hz}}$$
   $$\text{Tick Duration} = \frac{1}{60.8766} \approx 16{,}426.66\text{ microseconds (16.427 ms)}$$

### 6.2 Standard MIDI File (SMF) Tempo Calculation

Standard MIDI Files specify resolution via **Ticks Per Quarter Note (TPQN)**:
$$\text{Division} = 72\text{ TPQN}$$

To reconstruct the exact real-world playback speed:
$$\text{Microseconds Per Quarter Note (USPQN)} = \text{Division} \times \text{Tick Duration} = 72 \times 16{,}426.66 \approx \mathbf{1{,}182{,}720\text{ }\mu\text{s}}$$

This corresponds to an initial nominal tempo of:
$$\text{Nominal BPM} = \frac{60{,}000{,}000}{1{,}182{,}720} \approx \mathbf{50.73\text{ BPM}}$$

With this authentic rate:
- In `ToArms`, the snare rolls (4 ticks between strokes) play at $4 \times 16.427\text{ ms} \approx 65.7\text{ ms}$ per stroke (~15 strokes/sec), matching authentic martial snare drumming. Notes with duration 44 ticks last $44 \times 16.427\text{ ms} \approx 722.8\text{ ms}$ ($83\text{ BPM}$ in 2/4 cut-time march meter), resulting in the historical ~50-second full track duration.
- In `Cornwall`, 5,952 ticks play in $5{,}952 \times 16.427\text{ ms} \approx 97\text{ seconds}$ (~1 minute 35 seconds, matching the DOS recording).
- In `Fiddler's Dance`, 3,836 ticks play in $3{,}836 \times 16.427\text{ ms} \approx 63\text{ seconds}$ (~1 minute 5 seconds, matching the DOS recording).
- In `Bonny Morn`, 10,692 ticks play in $10{,}692 \times 16.427\text{ ms} \approx 175\text{ seconds}$ (~2 minutes 45 seconds, matching the DOS recording).

---

## 7. SMF Type 1 Reconstruction Workflow

The `Colonize::Gsound` decoder reconstructs fully compliant Standard MIDI Files (Type 1 multi-track):

```mermaid
flowchart TD
    Raw[GSOUND.COL Bytecode Stream] --> Parse[Gsound::decodeTrack (Multi-Voice Tick VM)]
    Parse --> Events[Timed MIDI Events: NoteOn, NoteOff, CC, ProgramChange]
    Events --> Sort[Stable Sort: Delta Tick & Priority]
    Sort --> TrackChunk[MTrk Track Chunk + VLQ Deltas]
    TrackChunk --> Assembler[Gsound::createStandardMidi]
    Assembler --> MThd[MThd Header: Format 1, N Tracks, 72 TPQN]
    Assembler --> Out[.mid Standard MIDI File / AudioToolbox Stream]
```

1. **Header Generation**:
   - `MThd` chunk with `format = 1`, `numTracks = voiceCount`, `division = 72`.
2. **Track 0 Initialization**:
   - Emits Meta Event `0xFF 0x51 0x03 0x12 0x0C 0x00` (Set Tempo to 1,182,720 µs/qn).
3. **Tick-Stepped Multi-Voice Decoding**:
   - All voices execute concurrently in lockstep tick-by-tick (`Gsound::decodeTrack`) with shared VM variables (`var[0..255]`) and mutable DS bytecode memory so cross-voice conditional jumps, random/indexed patches, and shared stream jumps stay synchronized.
   - Emits explicit MIDI channel status bytes for Note-On, Note-Off, CC 7 (Volume), CC 10 (Pan), Pitch Bend, Pitch Bend Sensitivity (RPN 0,0), CC 91 (Reverb), CC 93 (Chorus), and Program Changes.
   - Loop counters evaluate with `0xFE` resetting both `loopStartIp[0]` and `loopStartIp[1]` and `0xFF` resetting `loopStartIp[0]` upon exit.
4. **Variable Length Quantity (VLQ)**:
   - Delta times encoded according to the MIDI 1.0 specification.
5. **End of Track**:
   - Each track chunk is sealed with `0x00 0xFF 0x2F 0x00` (End of Track meta-event).

