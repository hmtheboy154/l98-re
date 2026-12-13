# Optional Bugfix Patches for Lines 98 v5.0

The base source tree in this repository reproduces the shipped **Lines 98 v5.0**
Windows binary (`0x401000`–`0x4091d0`, compiled 8 Feb 2004) **bug-for-bug**,
preserving original quirks for exact historical and file-format fidelity.

Each bug discovered during reverse engineering of the original executable is
isolated into its own unified patch under [`patches/`](../patches/) so you can
inspect or apply them individually or all together.

## Applying patches

From the repository root:

```sh
# Apply a single patch
git apply patches/0001-fix-squares-row-loop-scoring.patch

# Apply all gameplay & UI bugfixes (recommended; preserves original .l98 format)
git apply patches/0001-fix-squares-row-loop-scoring.patch \
          patches/0002-fix-newgame-countdown-radios.patch \
          patches/0003-fix-samegame-two-ball-score.patch \
          patches/0004-fix-soundset-save-dialog.patch \
          patches/0006-fix-l98-save-elapsed-time.patch \
          patches/0007-fix-swapped-score-digit-sizes.patch

# Or apply every patch including the .l98 counter fix
git apply patches/*.patch
```

(Standard `patch -p1 < patches/<file>.patch` also works outside Git.)

To revert a patch:

```sh
git apply -R patches/<file>.patch
```

---

## Patch index

### `patches/0001-fix-squares-row-loop-scoring.patch`
- **Target**: `src/game.cpp` (`DetectAndClearLines`, original `0x405d06`–`0x405dd8`)
- **Original bug**: In **Squares** mode (`gameType == 1`), the original code
  had a misplaced closing brace placing `CountMarkedOnes()` and
  `AnimateDestruction(total - 3)` *inside* the `for (y = 0; y < 8; ++y)` loop
  without resetting `total` or clearing `g_mark`. Whenever a 2×2 square was
  matched on row `y`, subsequent iterations `y+1..7` re-counted the same marked
  cells, inflated `total` by `+4` per remaining row, and repeatedly triggered
  the destruction animation, sound, and phantom score awards (e.g., a single
  row-0 2×2 square scored 480 points across 8 animations instead of 4).
- **Fix**: Moves the mark count and `AnimateDestruction(total - 3)` outside the
  row-scanning loop so all rows are scanned cleanly before clearing once.
- **Compatibility**: Preserves registry, `.l98`, and `leaders.dat` formats.

### `patches/0002-fix-newgame-countdown-radios.patch`
- **Target**: `src/dialogs.cpp` (`NewGameDlgProc`, original `0x404370` at `0x404550`–`0x40466f`)
- **Original bug**: Three copy-paste/control-flow defects in **New Game Parameters**:
  1. Both `IDOK` (`1`) and `IDCANCEL` (`2`) ran the control-reading block, so
     clicking **Cancel** or pressing **Escape** still mutated game settings.
  2. All three `Coefficient` radio buttons (`IDC_NG_COEFF0..2`, IDs `501..503`)
     wrote constant `0` into `g_timeCoeff`.
  3. The `15` min radio check mistakenly queried control `0x65` (`IDC_NG_TYPE0`,
     the "Lines" radio button) instead of `0x259` (`IDC_NG_TIME0`), and all
     three start-time branches wrote constant `1` (30 min) into `g_startTimeIdx`,
     making 15-minute and 60-minute Countdown starts unreachable via the UI.
- **Fix**: Only updates settings on `IDOK`, discards edits on `IDCANCEL`, and
  stores the selected `0`/`1`/`2` radio indices for both groups.
- **Compatibility**: Preserves registry, `.l98`, and `leaders.dat` formats.
  *(Note: `g_timeCoeff` itself was never wired into scoring or countdown formulas
  in the original binary; it is only stored in config, saves, and leader records.)*

### `patches/0003-fix-samegame-two-ball-score.patch`
- **Target**: `src/game.cpp` (`AnimateDestruction`, original `0x402da0` / `0x403ad0`)
- **Original bug**: In the hidden **SameGame** gravity mode (`gameType >= 10`),
  clicking a connected group of `count > 1` balls calls
  `AnimateDestruction(count - 2)`. Because `AnimateDestruction` does not clamp
  `bonus`, clearing a 2-ball pair passes `bonus = 0` and awards `0` points.
- **Fix**: Clamps `bonus` to at least `1` inside `AnimateDestruction`, awarding
  2 points for a 2-ball SameGame clear while leaving Lines, Squares, and Blocks
  untouched (their minimum bonuses are already `>= 1`).
- **Compatibility**: Preserves registry, `.l98`, and `leaders.dat` formats.

### `patches/0004-fix-soundset-save-dialog.patch`
- **Target**: `src/sound.cpp` (`ChooseSoundSetFile`, original `0x409060`)
- **Original bug**: Saving a Sound Set (`.ssf`) in **Game Options** calls
  `GetOpenFileNameA` instead of `GetSaveFileNameA` (only swapping the window
  title and clearing `OFN_FILEMUSTEXIST`), causing Windows to display an "Open"
  confirm button and skip overwrite confirmation.
- **Fix**: Uses `GetSaveFileNameA` with `OFN_OVERWRITEPROMPT` when `save == true`.
- **Compatibility**: Preserves `.ssf` file format and all other binary formats.

### `patches/0005-fix-l98-swapped-counters.patch`
- **Target**: `src/savegame.cpp` (`LoadGameFromFile`, original `0x407010` vs `0x406e50`)
- **Original bug**: `SaveGameToFile` (`0x406e50`) writes `g_loadCount` to byte
  `[3]` and `g_stepBackCount` to byte `[4]` of the 105-byte `.l98` file, while
  `LoadGameFromFile` (`0x407010`) reads byte `[3]` into `g_stepBackCount` and
  byte `[4]` into `g_loadCount`, swapping the two counters on every save/load
  round-trip (which affects the leaderboard disqualification check).
- **Fix**: Reads byte `[3]` into `g_loadCount` and byte `[4]` into
  `g_stepBackCount`, matching the write order in `SaveGameToFile`.
- **Compatibility warning**: Changes `.l98` bytes `[3]` and `[4]` handling
  relative to the original 2004 executable. Omit this patch if strict
  counter interoperability with the original `.exe` is required.

### `patches/0006-fix-l98-save-elapsed-time.patch`
- **Target**: `src/savegame.cpp` (`SaveGameToFile` `0x406e50`, `ChooseSaveLoadPath` `0x408d10`)
- **Original bug**:
  1. `SaveGameToFile` (`0x406e50`) writes `DAT_0041e28c` (`g_memSave.elapsed`,
     only updated by in-memory `Ctrl+S` at `0x406260`) directly to `.l98` bytes
     `[22..23]` instead of calling `GetElapsedSeconds()` (`0x402340`). Unless
     the player pressed `Ctrl+S` first, saving to a `.l98` file writes `00:00:00`
     (or a stale `Ctrl+S` time) for the elapsed clock.
  2. `ChooseSaveLoadPath` (`0x408d10`) uses `Flags = 0x804`
     (`OFN_PATHMUSTEXIST | OFN_HIDEREADONLY`) when saving a `.l98` file without
     `OFN_OVERWRITEPROMPT`.
- **Fix**: Calls `GetElapsedSeconds()` when writing `.l98` bytes `[22..23]` and
  adds `OFN_OVERWRITEPROMPT` to the Save Game dialog.
- **Compatibility**: Preserves the 105-byte `.l98` binary layout (loads cleanly
  in both the original 2004 executable and the reconstructed build).

### `patches/0007-fix-swapped-score-digit-sizes.patch`
- **Target**: `src/render.cpp` (`LoadSkinBitmaps` `0x4018a0`, `DrawScore`/`DrawHighScore` `0x402ac0`)
- **Original bug**: `LoadSkin` (`0x4018a0`) reads `HScoreDigitSize` into
  `DAT_00414344`/`DAT_00414340` and `YScoreDigitSize` into
  `DAT_0041433c`/`DAT_00414338`, but then loads `YSCORE` with `HScoreDigitSize`
  and `HSCORE` with `YScoreDigitSize`, and `0x402ac0` uses the same swapped
  dimensions when drawing Your Score and High Score. Because all 12 shipped
  skins use identical sizes for both, this bug only surfaces on custom skins
  where `HScoreDigitSize != YScoreDigitSize`.
- **Fix**: Uses `yscoreW`/`yscoreH` for `YSCORE` (`DrawScore`) and
  `hscoreW`/`hscoreH` for `HSCORE` (`DrawHighScore`).
- **Compatibility**: Preserves all binary formats and renders all 12 shipped
  skins identically.
