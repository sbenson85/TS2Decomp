# TS2Decomp

A non-matching C++ decompilation of the game engine for **The Sims 2** (`Sims2EP9.exe`, Steam Legacy Collection
1.18.0.187).

**This is an unofficial fan project. It is not affiliated with, endorsed or supported by Electronic Arts or Maxis.**
The Sims is a trademark of Electronic Arts. The MIT licence here covers only the contributors' own work: it grants no
rights to the game, its assets, or the third-party libraries ([THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)).

It is not a formal clean-room reimplementation: the source was written from analysis of the original executable. No
decompiler output, executable bytes or game assets are committed.

**This repository contains only the decompiled engine source code, extracted structural facts, documentation, and
tooling — it does not contain any game assets, executable bytes, or decompiler output.** To play, you need your own
legal copy of [The Sims 2 Legacy Collection](https://store.steampowered.com/app/3314070/The_Sims_2_Legacy_Collection/).

> **Back up your saves before running!**
> While running against your real Sims 2 data is the goal, this decompilation has been heavily tested at the
> function-comparison level rather than across decades of real-world play. Please back up your
> `Documents\EA Games\The Sims 2 Legacy` folder first (or run with `-activeUserDataDir:` pointed at a separate folder;
> see [BUILDING.md](BUILDING.md)). A non-English installation needs `-l:<language>`, such as `-l:german`.

## Current Status

- **Decompilation complete (32-bit Windows):** The EA-authored game engine is decompiled into readable, original-shaped
  C++ and builds into a standalone executable (`v1.0-vanilla` tag / `vanilla` branch) that runs menus, neighbourhoods,
  lots, Live/Buy/Build modes, saving, Create-a-Sim, audio, and video without mapping `Sims2EP9.exe`. Only third-party
  libraries (CRT/STL, Lua 5.0, FreeType, zlib, libpng, libjpeg, Expat, OpenSSL, minimp3, libspeex) and a few kilobytes
  of DRM/telemetry/crash-upload glue (`docs/contracts/`) are replaced.
- **Heavily verified per function:** ~19,000 automated differential tests compare our C++ directly against the original
  executable, backed by mutation checks, 17 binary-independent standalone regression suites (`standalone/tests/`),
  10 headless standalone asset proofs (`tools/golden_suite.py`), and automated in-game scenarios.
- **Lightly playtested:** Real-world gameplay across every expansion pack, neighbourhood, and edge case has only seen
  light testing so far, so expect bugs and rough edges.

## Future Plans

The **`v1.0-vanilla`** tag and **`vanilla`** branch stay faithful to the original 32-bit Windows game. On **`main`**,
work moves forward in phases ([docs/post-vanilla.md](docs/post-vanilla.md)):

1. **Binary-independent regression suite:** Lock in golden saves, simulation traces, headless subsystem digests, and
   unmapped full-game scenarios so correctness no longer depends on the original 32-bit executable.
2. **Drop Win32-only legacy dependencies:** Replace the Summer 2004 DirectX 9 SDK (`d3dx9`), `ijl15.dll`, and remaining
   x86-specific helpers.
3. **64-bit support:** Native Win64 builds while preserving save compatibility with the original 32-bit game.
4. **Cross-platform ports:** Portable OS, audio, and graphics backends (SDL3, `miniaudio`, OpenGL 3.3 / GLES 3.0) for
   Linux, macOS (including ARM64), and beyond.
5. **Opt-in bug fixes & limit lifts:** Configurable fixes for original engine bugs and classic limits via
   `ts2reimpl.ini` (with a `strict_vanilla` preset to keep original behaviour).
6. **Native Lua 5.0 modding API:** Built-in script hooks and registries alongside full compatibility with existing
   `.package`, BHAV, and `.ui` mods.

## Building & Running

See **[BUILDING.md](BUILDING.md)** for prerequisites, fetching the DirectX 9 SDK libraries, CMake build steps, and
instructions for running safely against your copy of *The Sims 2 Legacy Collection*.

## Repository Layout

- `src/`: Decompiled C++ engine source organized by subsystem (`app/`, `audio/`, `cas/`, `compgeom/`, `font/`, `game/`,
  `gz/`, `misc/`, `numerics/`, `platform/`, `rz/`, `sg/`, `simantics/`, `std/`, `ts/`, `ui/`, `world/`).
- `standalone/`: Standalone executables — the game (`ts2decomp.cpp`, built as `TS2Decomp.exe`; `boot_window.cpp` is its
  sandboxed developer twin), 17 binary-independent golden regression suites (`standalone/tests/`, run via
  `tools/golden.ps1`), and headless subsystem proofs
  (`anim_eval`, `bhav_run`, `gmdc_decode`, `hood_load`, `lot_geometry`, `lot_route`, `lot_tick`, `lua_run`,
  `pixelformat_check`, `render_object`, `ui_tree`).
- `docs/`: Architecture and reverse-engineering documentation — start with `docs/subsystems.md`,
  `docs/subsystems/persistence.md`, `docs/save-diff.md`, `docs/startup-map.md`, `docs/verification.md`,
  `docs/contracts/`, and `docs/post-vanilla.md`.
- `db/`: Extracted binary facts (JSON Lines) and per-function verification status (`db/status/`).
- `tests/`, `harness/`, `host/`, `record/`: Differential test suite, test harness, original-binary hook host
  (`ts2host.exe`), and record/replay tracer used to verify equivalence against `Sims2EP9.exe`.
- `tools/`: Python and PowerShell build, inspection, package-diffing, and scenario-testing utilities.
- `target/`: Pinned target binary metadata (`Sims2EP9.exe` 1.18.0.187, MSVC 14.40). RVAs throughout `db/` and `docs/`
  refer to this build; Ultimate Collection addresses differ.

## Credits & Acknowledgements

This project was built on the shoulders of two decades of Sims 2 reverse-engineering and modding knowledge. The
community projects below were **referenced for file formats, class/slot names, and behavioural facts only — no code
was copied or paraphrased**:

- **[LazyDuchess](https://github.com/LazyDuchess)** — [OpenTS2](https://github.com/LazyDuchess/OpenTS2),
  [TS2-Extender](https://github.com/LazyDuchess/TS2-Extender), and
  [Sims2RPC](https://github.com/LazyDuchess/Sims2RPC.com)
- **[OmniBlade](https://github.com/OmniBlade)** — [LasMarionetas](https://github.com/OmniBlade/LasMarionetas)
- **[spockthewok](https://github.com/spockthewok)** — [TS2BetaFloors](https://github.com/spockthewok/TS2BetaFloors),
  [TS2MemCapRemover](https://github.com/spockthewok/TS2MemCapRemover),
  [TS2MiniMods](https://github.com/spockthewok/TS2MiniMods),
  [TS2ObjectLimitFix](https://github.com/spockthewok/TS2ObjectLimitFix),
  [TS2ReflectiveWater](https://github.com/spockthewok/TS2ReflectiveWater), and
  [TS2VisibleHoodFX](https://github.com/spockthewok/TS2VisibleHoodFX)
- **[bartlomiejduda](https://github.com/bartlomiejduda)** —
  [EA-Graphics-Manager](https://github.com/bartlomiejduda/EA-Graphics-Manager) (EA FSH/Gimex graphics formats)
- **[morluto](https://github.com/morluto)** — [rea](https://github.com/morluto/rea) (EA audio/HIT formats)
- **SimPE, Mod The Sims, and the Sims 2 Modding Wiki community** for years of DBPF, RCOL, SimAntics/BHAV, and
  neighbourhood/lot format documentation.
- **The National Security Agency (NSA)** — for open-sourcing [Ghidra](https://ghidra-sre.org/), without which mapping
  ~11 MB of C++ would have been vastly more painful. Thanks, guys!
- **Open-source libraries** statically built into the engine: FreeType, Lua 5.0, zlib, libpng, libjpeg, Expat, OpenSSL,
  minimp3 and libspeex. The record/replay
  tracer (not the engine) also uses Zydis. Licences: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

Written with heavy AI assistance (Claude & Gemini), directed, reviewed, and tested by a human collaborator.

## License

MIT — see [LICENSE](LICENSE).
