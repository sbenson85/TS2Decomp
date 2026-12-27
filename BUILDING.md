# Building & Running TS2Decomp

This guide covers everything needed to build a playable **32-bit Windows** standalone executable of **TS2Decomp** and
run it against your legal copy of
[The Sims 2 Legacy Collection](https://store.steampowered.com/app/3314070/The_Sims_2_Legacy_Collection/).

> **Back up your saves first!**
> Before running TS2Decomp against your real save folder, make a backup copy of
> `Documents\EA Games\The Sims 2 Legacy`. While the engine is verified extensively at the function level, it has not
> yet seen decades of real-world playtesting.

---

## 1. Prerequisites

- **Windows 10 or Windows 11**
- **Visual Studio 2022** (or Build Tools for Visual Studio 2022) with the **Desktop development with C++** workload:
  - MSVC v143 x86/x64 build tools (specifically **32-bit x86** + **MASM / `ml.exe`**)
  - Windows 10/11 SDK
  - CMake tools for Windows + Ninja (or standalone CMake >= 3.25 and Ninja on `PATH`)
- **Python 3.10+** on `PATH` (for code generation and the dependency fetch helper; the build needs no packages)
- **Git** (clone the repository)
- **7-Zip** (`C:\Program Files\7-Zip\7z.exe` or on `PATH` — only needed once to unpack the DirectX 9 SDK libraries)
- A legal installation of **The Sims 2 Legacy Collection** (Steam)

---

## 2. Fetch Third-Party Dependencies

Almost every open-source library (`FreeType`, `Lua 5.0`, `zlib`, `libpng`, `libjpeg`, `Expat`, `OpenSSL`, `minimp3`,
`libspeex`, `Zydis`) is **fetched automatically by CMake `FetchContent`** at configure time using pinned URLs and
SHA-256 checksums, and linked statically into the executable.

The one external dependency fetched separately is Microsoft's **DirectX 9.0 SDK Update (Summer 2004)** static
libraries (`d3dx9.lib` and `DxErr9.lib`). Run the helper script once from the repository root:

```powershell
python tools/thirdparty_build.py --fetch-dxsdk
```

This downloads `dxsdk_sum2004.exe` from archive.org, verifies both its **SHA-1 hash** and **Microsoft Authenticode
signature**, and unpacks only `d3dx9.lib` and `DxErr9.lib` into `local/thirdparty/dxsdk-sum2004/`. Nothing is installed
system-wide.

---

## 3. Configure & Build

Open an **x86 Native Tools Command Prompt for VS 2022** (important: **x86 / 32-bit**, not x64!) in the repository
root, then configure and build the game. Use the **Ninja Multi-Config** generator (plain `Ninja` does not work):

```cmd
cmake -B build -G "Ninja Multi-Config"
cmake --build build --config Release --target TS2Decomp
```

The resulting executable is:

```text
build\Release\TS2Decomp.exe
```

`TS2Decomp.exe` is the game as a player runs it: a 32-bit large-address-aware (`/LARGEADDRESSAWARE`, 4 GB address space)
windowed program with ASLR, no console, no developer switches and no sandbox. None of `Sims2EP9.exe` is mapped or
referenced (the post-build check rejects any reference to the original image); the open-source libraries and `d3dx9.lib`
are linked statically, and the Steam DRM wrapper is not needed (its `steam_api.dll` calls are stubbed).

---

## 4. Runtime Files & Running the Game

TS2Decomp needs the game's original data files and `ijl15.dll` (the Intel JPEG library shipped alongside `Sims2EP9.exe`
in your legal installation's `EP9\TSBin\` directory).

### Playing — your own game copy and saves

> **`TS2Decomp.exe` uses your normal save folder, `Documents\EA Games\The Sims 2 Legacy`, just as the original does.
> Back that folder up before the first run.**

1. **Back up `Documents\EA Games\The Sims 2 Legacy`.**
2. Make a separate copy of your Sims 2 Legacy installation folder (don't modify the Steam install itself).
3. Copy `build\Release\TS2Decomp.exe` into `<copy>\EP9\TSBin\`, next to `ijl15.dll`.
4. Run it from there. It takes the game's own command-line switches, for example:
   - `-w`: windowed mode (recommended on multi-monitor or remote-desktop setups if fullscreen exits during startup)
   - `-nosound`: disable audio
   - `-l:<language>`: the language of a non-English installation, such as `-l:german` or `-l:french` (without it the
     game starts in English)
   - `-activeUserDataDir:<path>`: use another save folder instead, such as a copy of yours (a full path without spaces:
     the game splits its command line at spaces)

If it crashes, a message box names the report it wrote: `TS2Decomp-crash.log`, beside the exe (or in your temporary
folder when that one can't be written).

### Testing — a sandboxed instance (developers)

To try a build with a guarantee that neither your Steam installation nor your real `Documents\EA Games` folder is
touched, use `boot_window.exe`: the same standalone game with a console, developer controls and a sandbox that refuses
to run outside `local\`.

1. Build it: `cmake --build build --config Release --target boot_window`
2. Copy your Steam `The Sims 2 Legacy` folder into `local\game\`.
3. Make instance 1, a hardlinked copy of it under `local\game-1\` (add `-Language <language>` for another language):
   ```powershell
   powershell -NoProfile -File tools/instances.ps1 create -Count 1
   ```
4. Run via the sandboxed launcher (add `-Sound` to enable live audio; `-nosound` is the default):
   ```powershell
   powershell -NoProfile -File tools/boot_window.ps1 -Instance 1 -Sound
   ```
   This runs `boot_window.exe` inside `local\game-1\EP9\TSBin\` with `-activeUserDataDir` pointed at
   `local\userdata-1\` and verifies before and after the run that your real `Documents\EA Games` folder was untouched.

---

## 5. Optional Developer Targets

If you also want to run the differential test suite or original-binary verification tools:

- **Binary-independent golden regression suites** (no original binary or game files needed; 17 suites, ~1,000 cases /
  >12,300 checks across core, audio, mixer/video, world, sim, careers/social, lot sim, UI, CAS/scenegraph, persist/Lua,
  gfx/math, anim/effects, SimAntics/Edith, build/lot, network/RZ, and malformed-input fuzzing):
  ```powershell
  powershell -NoProfile -File tools/golden.ps1
  ```
- **Headless standalone proofs** (no original binary needed; run directly against game packages via
  `python tools/golden_suite.py`):
  ```cmd
  cmake --build build --config Release --target gmdc_decode render_object lot_geometry anim_eval lot_route hood_load ui_tree bhav_run lot_tick lua_run pixelformat_check
  ```
- **Differential tests (`difftest.exe`) and hooked host (`ts2host.exe`):** require **MSVC 14.40** (the v143 14.40
  x86 toolset, a separate component in the Visual Studio Installer), a `.venv` in the repository root
  (`python -m venv .venv`, then `.venv\Scripts\pip install -r requirements.txt`) and an unpacked copy of your own
  `Sims2EP9.exe` (1.18.0.187) under `local/` (see `target/` and `docs/verification.md`).
  ```powershell
  powershell -NoProfile -File tools/difftest.ps1
  ```

> **Note — Repo scripts never touch `Documents\EA Games`** (running `TS2Decomp.exe` yourself does, see above):
> All helper scripts in `tools/` (including `boot_window.ps1`, `game.ps1`, `scenario.ps1`, `gamectl.ps1`, `smoke.py`,
> and `-ResetUserData`) keep user data strictly under `local\userdata-N\` (for every instance, including Instance 0)
> and refuse to reset any folder outside `local\`. Because The Sims 2's `-activeUserDataDir:` switch cannot parse
> spaces, keep your repository checkout in a path without spaces if you use the `tools/` launchers.
