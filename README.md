# Lines'98

This project aims to reconstruct a source code that is as close to the game [Lines'98](https://web.archive.org/web/20070703195234/http://sorcerersoft.com/lines98/index.htm) (v5.0, compiled 8 Feb 2004) made by [SORCERER Software](https://web.archive.org/web/20070703195234/http://sorcerersoft.com/index.htm) as possible with the help of AI.

## Project status

The game is fully decompiled, buildable & playable. However, due to the fact that it is being decompiled with LLM, accuracy is still unknown. Any help with evaluation & fixing is appreciated!

Further info from AI:

- **Source reconstruction (`src/`, `res/`)**: All 111 user functions (`0x401000`–`0x4091d0`) across 10 C++98 translation units (`main.cpp`, `game.cpp`, `render.cpp`, `skin.cpp`, `dialogs.cpp`, `config.cpp`, `leaders.cpp`, `savegame.cpp`, `language.cpp`, `sound.cpp`) and Win32 resource scripts (`res/lines98.rc`, `res/lines98.manifest`) are reconstructed directly from the original PE32 executable (`lines98.exe`, 102,400 bytes), preserving the original 2004 binary's behavior and quirks verbatim in the base source tree.
- **PE resource & format parity verification**:
  - **11/11** non-asset PE resources (`MENU_MMENU`, `ACCELERATOR_MMENU`, `MANIFEST_1`, and `DIALOG_1001`–`DIALOG_1008`) compile **100% byte-for-byte identical** to the original binary under Microsoft Visual C++ 6.0 `rc.exe`. *(Copyrighted original `ICON_12` and `CURSOR_123` resources are omitted; the game falls back to system `IDI_APPLICATION` and `IDC_HAND`.)*
  - **Bidirectional binary format compatibility** verified side-by-side against the original executable under Wine: HKLM/HKCU `SOFTWARE\SORCERER\Lines98` (`387`-byte `Data` blob, 9 subkeys, legacy `0x55f` upgrade, and `%WINDIR%\23118.tds`), 105-byte v5.0 & 100-byte legacy `.l98` save files, 62-byte `leaders.dat` records (6-bit/45-byte swapped codec with 24-bit checksum), `.skn` RAR skins (including `+mask.bmp` compositing and scaled bitmaps), `.ssf` sound sets, and `lang.txt` language packs (including the `russian.txt` `0x968`-byte special case).
  - **Gameplay parity** verified across Lines, Squares, Blocks, hidden SameGame gravity mode (`gameType >= 10`), Countdown mode, turn-timeout penalty timer, Step Back with exact Borland LCG RNG (`state * 0x15a4e35 + 1`) restoration, displaced-hint relocation, and empty-board auto-refill.
- **Verified toolchains**:
  - **Visual C++ 6.0 (`build_vc6.bat`, reference build)**: Produces a ~245 KB PE32 GUI executable with exact PE resource payloads (verified under Wine 11.23).
  - **MinGW-w64 (`Makefile` / `CMakeLists.txt`)**: Cross-compiles cleanly on Linux with `i686-w64-mingw32-g++` (GCC 16.2.0, zero warnings under `-Wall -Wextra`).
- **Optional bugfix patches (`patches/`)**:

| Patch | Purpose |
|---|---|
| `patches/0001-fix-squares-row-loop-scoring.patch` | Fixes the misplaced row-loop brace in Squares mode (`0x405d6e`) that re-counted marks and awarded phantom score/animations |
| `patches/0002-fix-newgame-countdown-radios.patch` | Prevents Cancel/Escape from mutating New Game settings and fixes broken `Coefficient` / `Start Time` radio assignments (`0x404550`–`0x40466f`) |
| `patches/0003-fix-samegame-two-ball-score.patch` | Clamps minimum destruction bonus to `1` so 2-ball SameGame clears award 2 points instead of 0 (`0x402da0`) |
| `patches/0004-fix-soundset-save-dialog.patch` | Uses `GetSaveFileNameA` with `OFN_OVERWRITEPROMPT` instead of `GetOpenFileNameA` when saving `.ssf` sound sets (`0x409060`) |
| `patches/0005-fix-l98-swapped-counters.patch` | Fixes swapped `loadCount` / `stepBackCount` bytes `[3]`/`[4]` in the `.l98` loader (`0x407010`; alters counter compatibility with the original `.exe`) |
| `patches/0006-fix-l98-save-elapsed-time.patch` | Writes live `GetElapsedSeconds()` instead of stale `g_memSave.elapsed` to `.l98` bytes `[22..23]` and adds `OFN_OVERWRITEPROMPT` (`0x406e50`, `0x408d10`) |
| `patches/0007-fix-swapped-score-digit-sizes.patch` | Fixes swapped `HScoreDigitSize` / `YScoreDigitSize` dimensions when loading and rendering `YSCORE` vs `HSCORE` (`0x4018a0`, `0x402ac0`; only affects custom asymmetric skins) |

See [docs/BUGFIX.md](docs/BUGFIX.md) for detailed explanations and `git apply` instructions.

- **Documented non-bug runtime refinements**:
  - `WaitScaled` (`0x4023c0`) sleeps with `Sleep(ms)` instead of spinning `GetTickCount()` at 100% CPU.
  - Pathfinding (`0x405eb0`–`0x4060a0`) uses $O(V)$ iterative BFS for exact shortest-path length and reachability instead of exponential recursive backtracking (up to 12,870 calls on an empty board).
  - `g_proUserId` (`0x4079c0`) zero-initializes its upper 3 bytes deterministically instead of reading 3 uninitialized stack bytes and validates `DecodeProCode`'s return value.
  - Modern OS/Wine safeguards: `HKCU` registry fallback when `HKLM` is unwritable, runtime `CreateAcceleratorTableA` so Wine preserves `Alt+F4`, restoring `g_baseDir` after file dialogs, and closing the `"Rar!"` probe handle in `LoadSkin`.

## Building

### Obtain original runtime assets

This repository contains reconstructed source code, resource definitions, and build scripts only—no copyrighted original skins, bitmaps, sounds, language files, help files, or third-party DLLs are included.

At runtime, `lines98.exe` expects the original data files in the same directory:
- `lines98.skn` (and any additional `.skn` archives)
- `lang.txt` (e.g., `english.txt` copied as `lang.txt`, plus optional `*.txt` language packs)
- `sound\*.wav` and `sound\*.ssf`
- `unrar.dll` (required to extract `.skn` RAR archives)
- `lines98.hlp` (optional, for WinHelp)

Check the SHA-256 hash of your original Lines'98 v5.0 installer or installed executable before unpacking assets:

| Artifact | File | Size | SHA-256 |
|---|---|---|---|
| Official v5.0 Wise Installer | `lines98.exe` | 1,980,505 B | `524cbd3b6e343ae42ee1cdcf22f2759e6c506d67395f459b662ab3f3677d3217` |
| Installed v5.0 Game Executable | `lines98.exe` | 102,400 B | `9cb9fc6a5f4971b61f8a80ac0f804380079eb3095ce9cf73473380244c1ddffa` |

Verify the hash first:

```cmd
:: Windows 7 / 10 / 11:
certutil -hashfile lines98.exe SHA256

:: Windows XP (stock XP lacks certutil; use Python):
C:\Python34\python.exe -c "import hashlib; print(hashlib.sha256(open('lines98.exe','rb').read()).hexdigest())"
```

```bash
# Linux / macOS:
sha256sum lines98.exe
```

### Gather dependencies

- **Compiler toolchain (pick one)**:
  - **Microsoft Visual C++ 6.0** (reference build via `build_vc6.bat`, using a standard VC6 install or portable tree such as [MSVC600](https://github.com/itsmattkc/MSVC600))
  - **MinGW-w64 (32-bit)** (`i686-w64-mingw32-g++` + `i686-w64-mingw32-windres`, via `Makefile` or `CMakeLists.txt`)
- **On Windows (optional)**: [Git for Windows](https://git-scm.com/downloads/win) (or [Git 2.10.0](https://github.com/git-for-windows/git/releases/tag/v2.10.0.windows.1) on Windows XP) / [GnuWin32 Patch](https://gnuwin32.sourceforge.net/packages/patch.htm) for applying optional patches, and [Python 3.4.4](https://www.python.org/ftp/python/3.4.4/) for SHA-256 verification on Windows XP.
- **On Linux (optional)**: `wine` (to run VC6 builds and play `lines98.exe`), `git` (for applying patches cleanly), and [REWise](https://codeberg.org/CYBERDEV/REWise) (to unpack the Wise installer without executing it).

### Setup & Build

Follow the platform-specific setup and build instructions:

- **Linux (MinGW-w64 cross-compile or Wine + Visual C++ 6.0)**: [docs/BUILD_WITH_WINE.md](docs/BUILD_WITH_WINE.md)
- **Windows / Windows VM (Visual C++ 6.0, MinGW-w64, or CMake)**: [docs/BUILD_WITH_WINDOWS_OR_VM.md](docs/BUILD_WITH_WINDOWS_OR_VM.md)
- **Optional bugfix patches**: [docs/BUGFIX.md](docs/BUGFIX.md)

## Contributing

To audit functions, inspect `.data` tables, or compare behavior against the original binary, unpack the Wise installer (`lines98.exe`, 1,980,505 bytes) with [REWise](https://codeberg.org/CYBERDEV/REWise) (or install it in a sandbox/VM) to extract the uncompressed 102,400-byte PE32 game binary (`9cb9fc6a5f4971b61f8a80ac0f804380079eb3095ce9cf73473380244c1ddffa`), ready to inspect in Ghidra, IDA, or Rizin.

### Source map

| Original address | Reconstruction |
|---|---|
| `0x401000`–`0x401240`, `0x4063c0`–`0x406c80`, `0x4079c0`–`0x408270` | `src/config.cpp` — registry (`387`-byte blob & `0x55f` upgrade), `%WINDIR%\23118.tds`, registration & Pro-code verification |
| `0x4012b0`–`0x401560`, `0x401750` | `src/render.cpp` — GDI offscreen renderer, `+mask.bmp` compositing, scaled sprite loader |
| `0x4015a0`–`0x401840`, `0x4018a0`, `0x4061b0`, `0x408e20` | `src/skin.cpp` — `.skn` RAR extraction (`unrar.dll`), cache cleanup, `skin.ini` parser, skin chooser |
| `0x402180`–`0x4021a0`, `0x408f00`, `0x409060` | `src/sound.cpp` — `PlaySoundA` wrapper, WAV & `.ssf` dialogs |
| `0x402240`, `0x403490`, `0x403ad0` | `src/main.cpp` — `WinMain`, `WndProc`, timers, menu setup, accelerators, cleanup |
| `0x401300`–`0x401340`, `0x402310`–`0x4033f0`, `0x4058d0`–`0x406170` | `src/game.cpp` — LCG RNG, board rules (Lines/Squares/Blocks/SameGame), BFS pathfinding, animations, turn timer, Step Back, EndGame |
| `0x404370`, `0x404ab0`, `0x405340`, `0x408280`–`0x408990` | `src/dialogs.cpp` — Name, Leaders, New Game, Confirm, Options, About, Reminder & Enter Code dialogs |
| `0x405740`–`0x4058b0`, `0x408a10` | `src/language.cpp` — `lang.txt` loader and language selector |
| `0x406260`, `0x4062f0`, `0x406e50`, `0x407010`, `0x408d10` | `src/savegame.cpp` — in-memory save/load (`Ctrl+S`/`Ctrl+L`) and `.l98` file save/load |
| `0x4073d0`–`0x4079b0`, `0x4091d0` | `src/leaders.cpp` — `leaders.dat` 6-bit/45-byte codec and high score table |

Set `LINES98_DEBUG=1` in the environment to append runtime diagnostics to `debug.log` in the working directory.

Issues, disassembly accuracy reports, and pull requests against `src/`, `res/`, `patches/`, or build scripts are very welcome. Keep original copyrighted assets (`*.skn`, `*.bmp`, `*.hlp`, `sound/`, `lang.txt`, `*.txt` language packs, `unrar.dll`) and built binaries out of commits.

## Credit

- Special thanks to [SORCERER Software](https://web.archive.org/web/20070703195234/http://sorcerersoft.com/index.htm) for creating [Lines'98](https://web.archive.org/web/20070703195234/http://sorcerersoft.com/lines98/index.htm).
- [REA (Reverse Engineer Anything)](https://github.com/morluto/rea) MCP server & reverse-engineering toolkit, which powered the binary analysis, PE resource inspection, and decompilation workflow throughout this project.
- [REWise](https://codeberg.org/CYBERDEV/REWise) for unpacking the original Wise installer cleanly without execution.
- [MSVC600](https://github.com/itsmattkc/MSVC600) for providing a portable Visual C++ 6.0 reference toolchain layout.
