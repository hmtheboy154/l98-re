# Building Lines'98 on Linux (MinGW-w64 or Wine + Visual C++ 6.0)

This guide covers building **Lines'98 v5.0** on Linux either natively via **MinGW-w64** cross-compilation (fastest, no Wine required to build) or with the original **Microsoft Visual C++ 6.0** toolchain under **Wine** (reference build).

Verified on **Arch Linux** with **MinGW-w64 `i686-w64-mingw32-g++` (GCC 16.2.0)** and **Wine 11.23 (WoW64)**.

---

## 1. Prerequisites

Install on your Linux host:

- **For MinGW-w64 cross-compilation (Option A)**: `mingw-w64-gcc` (`i686-w64-mingw32-g++` and `i686-w64-mingw32-windres`), `make` (or `cmake`)
- **For Visual C++ 6.0 reference builds & running the game (Option B)**: `wine`
- `git` (for applying optional bugfix patches cleanly)
- *(Optional)* [REWise](https://codeberg.org/CYBERDEV/REWise) to extract runtime files from the original Wise installer without running it in Wine

---

## 2. Extract Original Runtime Assets

Lines'98 loads its skins, sounds, language files, and `unrar.dll` from disk next to `lines98.exe`. First verify the SHA-256 hash of your original v5.0 Wise installer (`lines98.exe`, 1,980,505 bytes):

```bash
sha256sum lines98.exe
# Expected: 524cbd3b6e343ae42ee1cdcf22f2759e6c506d67395f459b662ab3f3677d3217
```

Extract the installer into a separate runtime directory outside the Git working tree (e.g., `$HOME/lines98-runtime/`):

### Method A: Unpack with REWise (Recommended, Headless)

```bash
mkdir -p "$HOME/lines98-extracted"
rewise -x "$HOME/lines98-extracted" /path/to/lines98.exe
mv "$HOME/lines98-extracted/%MAINDIR%" "$HOME/lines98-runtime"
```

Ensure `english.txt` (or your chosen language file) is copied to `lang.txt` and `english.hlp` (optional) is copied to `lines98.hlp` inside `$HOME/lines98-runtime/`.
*(If you prefer to keep a backup of the original 102,400-byte binary—SHA-256 `9cb9fc6a5f4971b61f8a80ac0f804380079eb3095ce9cf73473380244c1ddffa`—rename `$HOME/lines98-runtime/lines98.exe` to `lines98_orig.exe` before copying in your rebuilt binary.)*

### Method B: Run the Original Installer in Wine

```bash
export WINEPREFIX="$HOME/.wine-lines98"
mkdir -p "$WINEPREFIX"
wineboot --init
wineserver -w
wine /path/to/lines98.exe
```

Then copy the installed game folder (`lines98.skn`, `*.skn`, `lang.txt`, `*.txt`, `sound/`, `unrar.dll`, `*.hlp`) to your test directory, or simply replace the installed `lines98.exe` (keep a backup of the original 102,400-byte binary, SHA-256 `9cb9fc6a5f4971b61f8a80ac0f804380079eb3095ce9cf73473380244c1ddffa`).

---

## 3. Apply Optional Bugfix Patches

The base source tree reproduces the original 2004 binary **bug-for-bug** and builds with **zero patches**.

To apply optional bugfixes before compiling (see [BUGFIX.md](BUGFIX.md) for details):

```bash
# Recommended gameplay & UI fixes (preserves original .l98 counter compatibility):
git apply patches/0001-fix-squares-row-loop-scoring.patch \
          patches/0002-fix-newgame-countdown-radios.patch \
          patches/0003-fix-samegame-two-ball-score.patch \
          patches/0004-fix-soundset-save-dialog.patch \
          patches/0006-fix-l98-save-elapsed-time.patch \
          patches/0007-fix-swapped-score-digit-sizes.patch

# Or apply every patch (including 0005, which changes .l98 bytes [3]/[4] handling):
git apply patches/*.patch
```

To revert patches cleanly later:

```bash
git apply -R patches/<file>.patch
```

---

## 4. Build the Executable

### Option A: MinGW-w64 Cross-Compile (Fastest, Native Linux)

```bash
make
# Output: lines98.exe (statically linked PE32 GUI executable, zero -Wall -Wextra warnings)
```

To clean build outputs:

```bash
make clean
```

*(You can also build with CMake using a 32-bit MinGW toolchain file via `CMakeLists.txt`.)*

### Option B: Microsoft Visual C++ 6.0 under Wine (Reference Build)

Building with Visual C++ 6.0 produces a compact ~245 KB PE32 executable whose compiled `MENU_MMENU`, `ACCELERATOR_MMENU`, `MANIFEST_1`, and `DIALOG_1001`–`DIALOG_1008` resource payloads match the original binary **100% byte-for-byte**.

1. Prepare a clean Wine prefix (on modern WoW64 Wine 11+, **do not** set `WINEARCH=win32`):

   ```bash
   export WINEPREFIX="$HOME/.wine-vc6"
   mkdir -p "$WINEPREFIX"
   wineboot --init
   wineserver -w
   ```

2. Obtain a Visual C++ 6.0 toolchain tree containing `VC98/Bin/VCVARS32.BAT` (for example, a portable [MSVC600](https://github.com/itsmattkc/MSVC600) tree placed at `../MSVC600` relative to the repository root, or pointed to via the `MSVC600` environment variable).
3. Run `build_vc6.bat` under Wine:

   ```bash
   # If ../MSVC600 exists next to the repository root:
   WINEPREFIX="$HOME/.wine-vc6" WINEDEBUG=-all wine cmd /c build_vc6.bat

   # Or with a custom Windows path to your VC6 tree:
   MSVC600='Z:\path\to\MSVC600' WINEPREFIX="$HOME/.wine-vc6" WINEDEBUG=-all wine cmd /c build_vc6.bat
   ```

   Output: `lines98.exe` (~245 KB) and intermediate objects in `build/vc6/`.

---

## 5. Running Under Wine

Copy the compiled `lines98.exe` into your runtime directory containing `lines98.skn`, `lang.txt`, `unrar.dll`, and `sound/`, then launch it from that directory:

```bash
cd "$HOME/lines98-runtime"
WINEPREFIX="$HOME/.wine-lines98" wine ./lines98.exe
```

### Runtime Notes

- **Non-Latin language packs**: When using a Cyrillic or other non-Western `lang.txt` (such as `russian.txt`), launch with a matching locale so ANSI dialog and menu text renders properly (e.g., `LC_ALL=ru_RU.UTF-8 wine ./lines98.exe`).
- **Registry persistence**: Settings and the in-memory `AutoSave` board are stored under `HKEY_LOCAL_MACHINE\SOFTWARE\SORCERER\Lines98` (falling back to `HKEY_CURRENT_USER\SOFTWARE\SORCERER\Lines98` if HKLM is not writable), and first-run/run-count tracking uses `C:\windows\23118.tds` inside the Wine prefix—matching the original binary.
- **Icon & cursor fallbacks**: Because copyrighted `ICON_12` and `CURSOR_123` resources are omitted from this repository, the window/About dialog use the system `IDI_APPLICATION` icon and URL hover uses `IDC_HAND`.
- **Diagnostic logging**: Set `LINES98_DEBUG=1` to write a runtime trace to `debug.log` in the working directory:

  ```bash
  LINES98_DEBUG=1 WINEPREFIX="$HOME/.wine-lines98" wine ./lines98.exe
  ```
