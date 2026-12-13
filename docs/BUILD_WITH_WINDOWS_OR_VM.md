# Building Lines'98 on Windows or a Windows VM

This guide covers building **Lines'98 v5.0** natively on Windows (Windows XP through Windows 10/11, or inside a Windows VM) using **Microsoft Visual C++ 6.0** (reference toolchain), **MinGW-w64**, or **CMake**.

---

## 1. Choose a Toolchain

### Option A: Microsoft Visual C++ 6.0 (Reference Build)

The original 2004 executable was built with Visual C++ 6.0. Building with VC6 produces a compact ~245 KB PE32 executable whose compiled PE resources (`MENU_MMENU`, `ACCELERATOR_MMENU`, `MANIFEST_1`, `DIALOG_1001`–`DIALOG_1008`) match the original binary **100% byte-for-byte**.

You can use either:
- A standard **Microsoft Visual C++ 6.0** installation (inside a Windows XP SP3 VM or compatible Windows environment), or
- A portable VC6 tree such as [MSVC600](https://github.com/itsmattkc/MSVC600) containing `VC98\Bin\VCVARS32.BAT` (works cleanly on both Windows XP and modern 64-bit Windows via WoW64).

### Option B: MinGW-w64 (32-bit) or CMake

If you prefer a modern toolchain on Windows 7/10/11:
- Install [MSYS2](https://www.msys2.org/) (`mingw-w64-i686-gcc` and `make`) or a standalone 32-bit **MinGW-w64** distribution.
- *(Optional)* Install [CMake](https://cmake.org/download/) 3.10+ to build using `CMakeLists.txt` with MinGW or modern MSVC.

---

## 2. Obtain Original Runtime Assets

Lines'98 loads its skins (`.skn`), language files (`lang.txt`), sounds (`sound\*.wav`, `*.ssf`), `unrar.dll`, and help files (`*.hlp`) from the same directory as `lines98.exe`. These copyrighted files are not included in this repository.

### Verify SHA-256 Hashes First

Stock Windows XP does not include `certutil.exe`; on XP you can install [**Python 3.4.4**](https://www.python.org/ftp/python/3.4.4/) (`python-3.4.4.msi`, the final official Python 3 installer for Windows XP, keeping the default `C:\Python34\python.exe` path) to verify hashes:

```cmd
:: Windows 7 / 10 / 11:
certutil -hashfile lines98.exe SHA256

:: Windows XP (Python 3.4.4):
C:\Python34\python.exe -c "import hashlib; print(hashlib.sha256(open('lines98.exe','rb').read()).hexdigest())"
```

Expected SHA-256 digests:
- Official v5.0 Wise Installer (`lines98.exe`, 1,980,505 bytes): `524cbd3b6e343ae42ee1cdcf22f2759e6c506d67395f459b662ab3f3677d3217`
- Installed v5.0 Game Executable (`lines98.exe`, 102,400 bytes): `9cb9fc6a5f4971b61f8a80ac0f804380079eb3095ce9cf73473380244c1ddffa`

### Prepare a Runtime Folder

1. Run the original `lines98.exe` Wise installer (or unpack it with [REWise](https://codeberg.org/CYBERDEV/REWise)) to a folder such as `C:\Games\Lines98`.
2. Verify the folder contains at least `lines98.skn`, `lang.txt`, `unrar.dll`, and `sound\*.wav` (plus `lines98.hlp` if you want WinHelp support).
3. Back up the original 102,400-byte `lines98.exe` (e.g., rename it to `lines98_orig.exe`) before dropping in your rebuilt executable.

---

## 3. Apply Optional Bugfix Patches

The base source tree reproduces the original 2004 binary **bug-for-bug** and builds with **zero patches**.

If you want to apply optional bugfixes (see [BUGFIX.md](BUGFIX.md) for details), install [Git for Windows](https://git-scm.com/downloads/win) (or the legacy [Git 2.10.0](https://github.com/git-for-windows/git/releases/tag/v2.10.0.windows.1) release on Windows XP), or standalone GNU `patch` via [GnuWin32 Patch](https://gnuwin32.sourceforge.net/packages/patch.htm):

```cmd
:: Recommended gameplay & UI fixes (preserves original .l98 counter compatibility):
git apply patches\0001-fix-squares-row-loop-scoring.patch ^
          patches\0002-fix-newgame-countdown-radios.patch ^
          patches\0003-fix-samegame-two-ball-score.patch ^
          patches\0004-fix-soundset-save-dialog.patch ^
          patches\0006-fix-l98-save-elapsed-time.patch ^
          patches\0007-fix-swapped-score-digit-sizes.patch

:: Or apply every patch (including 0005, which changes .l98 bytes [3]/[4] handling):
git apply patches\*.patch
```

*(Outside Git, GNU `patch -p1 < patches\<file>.patch` from [GnuWin32 Patch](https://gnuwin32.sourceforge.net/packages/patch.htm) or MSYS2 also works. Revert with `git apply -R patches\<file>.patch` or `patch -R -p1 < patches\<file>.patch`.)*

---

## 4. Build the Executable

### Option A: Visual C++ 6.0 (`build_vc6.bat`)

`build_vc6.bat` automatically looks for `..\MSVC600\VC98\Bin\VCVARS32.BAT`, or uses the `MSVC600` environment variable, or reuses an already-initialized VC6 Developer Command Prompt:

```cmd
cd /d C:\lines98-re

:: If ..\MSVC600 exists (or VCVARS32.BAT was already run in this shell):
build_vc6.bat

:: Or point MSVC600 at your VC6 directory:
set MSVC600=C:\MSVC600
build_vc6.bat
```

Output: `lines98.exe` (~245 KB) and intermediate files under `build\vc6\`.

### Option B: MinGW-w64 (32-bit)

From an **MSYS2 MINGW32** shell (or a 32-bit MinGW-w64 command prompt):

```bash
make CXX=g++ RC=windres
```

Output: statically linked `lines98.exe` with zero `-Wall -Wextra` warnings.

### Option C: CMake

```cmd
cmake -B build
cmake --build build --config Release
```

---

## 5. Run After Build

Copy the built `lines98.exe` into your runtime folder (`C:\Games\Lines98`) alongside `lines98.skn`, `lang.txt`, `unrar.dll`, `sound\`, and `lines98.hlp`, then double-click or launch `lines98.exe`.

### Runtime Notes

- **Registry permissions (UAC on Windows Vista–11)**: Like the original binary, Lines'98 reads/writes `HKEY_LOCAL_MACHINE\SOFTWARE\SORCERER\Lines98` first. On modern Windows without Administrator privileges, the reconstructed build falls back cleanly to `HKEY_CURRENT_USER\SOFTWARE\SORCERER\Lines98` so settings and AutoSave still persist without requiring elevation.
- **Icon & cursor fallbacks**: Copyrighted original `ICON_12` and `CURSOR_123` resources are omitted; the game falls back to the system `IDI_APPLICATION` icon and `IDC_HAND` hover cursor.
- **Diagnostic logging**: To capture a runtime trace to `debug.log` in the game folder:

  ```cmd
  set LINES98_DEBUG=1
  lines98.exe
  ```
