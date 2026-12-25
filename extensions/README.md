# Viceroy Text Asset Extensions (`*.EXT`)

Place companion overlay files here (`GAME.TXT.EXT`, `MENU.TXT.EXT`, `LABELS.TXT.EXT`, `NAMES.TXT.EXT`, `PEDIA.TXT.EXT`, `COLONY.TXT.EXT`, `TRIBE.TXT.EXT`, `WOODCUT.TXT.EXT`) to extend or override Colonization's original `.TXT` assets without modifying any files in `<assetsPath>`.

This directory is copied automatically into `build/extensions/` by CMake (`copy_extensions`), and includes the built-in `GAME -> Viceroy Options` menu entry ([MENU.TXT.EXT](MENU.TXT.EXT)), built-in UI label extensions ([LABELS.TXT.EXT](LABELS.TXT.EXT)), grouped `@VICEROYOPTIONS` hub ([GAME.TXT.EXT](GAME.TXT.EXT): Display & Scaling, Controls & Camera, Audio & SoundFont, Gameplay & Engine Caps, Paths & Assets), and `.VSV` save management prompts (`@VICEROY_SAVE_LABELS`, `@VICEROY_NEWSAVE`, `@VICEROY_OVERWRITESAVE`, `@VICEROY_DELETESAVE`) wired via `OptionRegistry` (`ClientConfig` and `.VSV` / `"VCRYEXT\0"` campaign saves).

## Load & Merge Precedence

1. **Mandatory Base Files:** `<assetsPath>/<FILE>.TXT`
2. **Built-in Extensions:** `extensions/<FILE>.TXT.EXT`
3. **Asset Sidecar Overlays:** `<assetsPath>/<FILE>.TXT.EXT`
4. **User / Scenario Overlays:** `--ext=<dir>/<FILE>.TXT.EXT` (repeatable; later directories win)

## Supported Directives

### Entry Merge Modes
- `@OVERRIDE` — Replace the matching base `@ENTRY` completely (preserving its position).
- `@INHERIT` — Keep the matching base `@ENTRY` and merge UI properties, lines, options, or table rows on top.
- *(New `@ENTRY`)* — Any `@NAME` absent from the base file is registered as a new entry.

### `@INHERIT` Positional Patch Directives
- `@append` *(default)* — Append subsequent items to the end.
- `@insert=<0-based-index>` — Insert subsequent items starting at index.
- `@before=<target>` — Insert before a matching item (`@id`, 0-based index, normalized plain text, or CSV col-0 key).
- `@after=<target>` — Insert after a matching item.
- `@replace=<target>` — Replace the single next matching item in place (preserving classic menu `baseOrdinal` when `@action=` / `@dialog=` are omitted).
- `@remove=<target>` — Remove a matching item.
- `@lines` / `@options` — Explicitly switch between body lines and options within `@INHERIT`.

### Menu & Messagebox (Dialog) Metadata Directives
- `@id=<name>` — Symbolic identifier for options (`Dialog::findOptionById`, `GameMenu::setItemEnabled`).
- `@action=<ActionIdOrCustomName>` — Built-in `Viceroy::ActionId` name (case-insensitive) or custom action registered via `GameScreen::registerCustomMenuAction`.
- `@dialog=<ENTRY_NAME>` — Open a `GAME.TXT` / `GAME.TXT.EXT` dialog entry directly on menu click or option activation.
- `@type=<default|checkbox|dropdown|input|dir|file>` — Control widget type for an option row (allows mixing checkboxes, drop-down selectors, text inputs, and native folder/file browser inputs with `"..."` buttons in a single messagebox).
- `@choices=<Item1|Item2|...>` — Pipe-delimited choice list for `@type=dropdown` options (can also be populated dynamically from `OptionRegistry`).
- `@advisor=<naval|military|economic|exploration|religious|colony|none>` — Assigns an authentic `MSS0.SS`–`MSS5.SS` advisor portrait to a dialog.
- `@portrait=<ASSET.SS|none>` — Sets a custom portrait sprite sheet (e.g. `MYR0.SS`) or clears the portrait (`none`).
- `@width=<px>`, `@x=<px>`, `@y=<px>`, `@default=<n|text>`, `@smallfont[=true|false]`, `@checkbox[=true|false]`.

Metadata tags `@id=...`, `@action=...`, `@dialog=...`, `@type=...`, `@choices=...` may appear either inline at the end of an option line or on preceding lines (use a preceding `@choices=...` line when choice labels contain spaces).

---

## Examples

For additional examples covering `@OVERRIDE`, `@remove=`, `@replace=` on `NAMES.TXT` CSV rows, `LABELS.TXT.EXT`, `COLONY.TXT.EXT`, `WOODCUT.TXT.EXT`, `--ext=<dir>` stacking, and C++ handler binding, see [docs/asset-and-save-extension-roadmap.md](../docs/asset-and-save-extension-roadmap.md#24-practical-examples-ext--c-binding).

### Adding a Menu Entry & Custom Top-Level Menu (`MENU.TXT.EXT`)

```text
@VIEW
@INHERIT
@after=Zoom Level #15 x 12
  ~Map Info... @id=map_info @dialog=MAPINFO_BOX

@GAME
@INHERIT
@before=Exit to DOS
  Viceroy ~About... @id=viceroy_about @dialog=VICEROY_ABOUT

@MODS
~MODS
  ~Trigger Custom Event @id=custom_evt @action=CustomEventHandler

@END
```

### Adding a Messagebox & Extending Checkboxes (`GAME.TXT.EXT`)

```text
@VICEROY_ABOUT
@width=230
@advisor=colony
^Viceroy Engine Extension Example
_
This dialog was added via GAME.TXT.EXT
without touching original DOS assets.

View ~Game Options @id=open_opts @action=OpenGameOptionsDialog
~Close @id=close

@MAPINFO_BOX
@width=200
@advisor=exploration
@smallfont
World inspection summary.

~OK

@GAMEOPTIONS
@INHERIT
@id=example_ext_toggle
Extended ~Example Toggle
UI ~Scale @id=ui_scale @type=dropdown @choices=Auto|1x|2x|3x|4x

@END
```
