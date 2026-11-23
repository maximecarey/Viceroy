# Agent Guidelines & Project Rules

## Session Initialization & Reference Reading Policy
- **Mandatory Session Onboarding**: At the beginning of every session, **always read the core documentation and reference files first** (`docs/index.md`, `docs/architecture-overview.md`, `docs/game-formulas.md`, `docs/game-state.md`, `docs/gameplay-mechanics-epics-stories.md`) to understand the current architecture, domain models, and engine rules before writing or modifying code.
- **Official Game Manual (`docs/Colonization.pdf`)**: Use the local `docs/Colonization.pdf` (Technical Supplement pp. 1–5, Official Instruction Manual pp. 6–131, and Player Aid Reference Cards pp. 132–135) as the authoritative reference for gameplay rules, UI workflows, and keyboard controls. Note: `docs/Colonization.pdf` is local-only (gitignored for copyright reasons) and must **never** be committed or listed in tracked `docs/` files.
- **Live Ground-Truth Verification via DOSBox-X MCP (`assets/VICEROY.EXE`)**: Whenever verifying visual rendering, UI layouts, sprite offsets, colors, or gameplay behavior, use the DOSBox-X MCP server (`/Users/maxime/Projects/Viceroy/scratch/bin/dosbox-x-mcp-server`, `scratch/dosbox_mcp.py`, and `/Applications/dosbox-x.app/Contents/MacOS/dosbox-x -conf scratch/dosbox-test.conf`) to launch the original `assets/VICEROY.EXE` executable and perform live 320x200 ground-truth comparisons (`dosbox_mcp_port`, `dosbox_ping`, `debug_break`, `debug_snapshot`, `debug_exec`, `debug_run`).

## Documentation vs. Temporary Artifacts Policy
- **docs/ Directory Sanctity**: The `docs/` folder is reserved strictly for permanent technical documentation, architecture specifications, engine rules, data references, and roadmaps.
- **Temporary Artifacts & Walkthroughs**: `walkthrough.md` files, progress summaries, scratch notes, and temporary images/screenshots generated for walkthroughs, validation, or manual testing **must always be stored in a temporary folder** (such as the agent artifact directory `<appDataDir>/brain/<conversation-id>/` or `scratch/`), **never inside the `docs/` folder**.
- **Image Format**: All generated images, screenshots, test captures, and visual comparisons for walkthroughs and artifacts **must always be in PNG format** (`.png`), never BMP (`.bmp`), for VS Code markdown preview compatibility.

## Palette Colors Policy
- **Palette-Driven Rendering**: All colors used across the user interface, widgets, dialogs, borders, text, map tiles, and entity rendering **must always be taken directly from the 256-color game palette** (`VICEROY.PAL`, `PaletteConstants.h`, `PaletteIndex`, `Screen::getColor(PaletteIndex)`, and `ScreenManager` global palette).
- **No Hardcoded Colors**: Never hardcode arbitrary ad-hoc RGB/RGBA values (such as `SDL_Color{...}`) in UI, widget, or rendering code when a corresponding palette index exists in `PaletteIndex` or `VICEROY.PAL`.
- **Text Color Mappings**: UI colors defined in `NAMES.TXT @COLORS` must be mapped to palette indices via `PaletteConstants.h`.

## Data-Driven Architecture & Zero Hardcoding Policy
- **Game Parameter Queries**: All game numerical constants, tile yields, movement costs, combat attributes, building construction costs, tool requirements, population prerequisites, cargo economic parameters (prices, drift floors/ceilings, burden, volatility), and leader traits **must be loaded dynamically from the original game assets** (`NAMES.TXT`, `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, `PEDIA.TXT`, `COLONY.TXT`, `TRIBE.TXT`) via `Colonize::GameData` and `Colonize::TextParser`.
- **No Hardcoded Gameplay Values**: Never hardcode gameplay attributes, production costs, specialist bonuses, or limits in C++ source files when they are specified in the game resource files.
- **No Hardcoded Text Strings**: All user-facing strings, button labels, dialog prompts, Chieftain speeches, King messages, warning banners, report headers, menu paths, and Colonizopedia articles **must be retrieved dynamically from `GAME.TXT`, `LABELS.TXT`, `MENU.TXT`, or `PEDIA.TXT`**. Never hardcode user-facing strings or menu paths in code.

## Documentation Integrity & Living Specifications
- **Synchronized Documentation**: Whenever project rules, architectural guidelines, game mechanics, or data flows are defined or modified, all relevant technical documents under `docs/` (`docs/architecture-overview.md`, `docs/dev-guide.md`, `docs/game-formulas.md`, `docs/game-state.md`, `docs/gameplay-mechanics-epics-stories.md`, `docs/README.md`, `docs/index.md`) **must be updated immediately** to maintain complete consistency across the codebase.

## Token Efficiency & File Editing Policy ("Token Maxxing")
- **Default to Targeted IDE Edits (`edit_file` / `write_file` Append)**: For normal, localized code and documentation modifications, use `edit_file` (or `write_file` with `Append: true` when adding to the end of a file, or `write_file` for brand-new files) so open editor buffers stay synchronized without consuming extra tokens.
- **Never Overwrite Large Existing Files via `write_file`**: Never use `write_file` with `Overwrite: true` on large existing files when a targeted `edit_file` or `Append: true` can apply the change, avoiding emitting the entire file in output tokens.
- **Bypass In-Editor Tools for High-Token Bulk / Mechanical Edits**: Whenever an edit would consume significantly more tokens via `edit_file` or `write_file` (e.g., cross-file symbol renames, bulk repetitive pattern replacements, reformatting large tables, or transforming hundreds of lines), **do not use the in-editor tools (`edit_file` / `write_file`)**—use a concise shell command or Python one-liner via `run_command` instead to minimize token usage.
