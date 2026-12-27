# Post-Vanilla Roadmap: Testing, Win64, Cross-Platform APIs, Fixes & Lua Modding

This document defines the architecture, branching strategy, verification pyramid, and phase order for evolving
**TS2Reimpl** *after* the pure-EA 32-bit Windows decompilation milestone (**`v1.0-vanilla`**) is complete.

It reflects the post-vanilla architecture refined by independent codebase-grounded reviews and measured against the
tree (`12,054` `static_assert`s, `2,265` `// ORIGINAL-BUG:` annotations, `20,634` `__fastcall` adapter lines, `152`
`<windows.h>` files, `34` `d3d9` files in `src/gz`, `5` `d3dx9` files, `56` pointer-ordered containers, `43` SSE
files, `12` standalone harnesses, and `86` `TS2-Extender` hook points).

---

## 0. Target Baseline (`v1.0-vanilla` — Future Milestone)

`v1.0-vanilla` is the pure decompilation proof point (not yet reached today; active endgame progress is tracked in
`notes/plan.md` and `tools/status.py`):

- **100% pure-EA decompilation** of `Sims2EP9.exe` (`837 / 837` COM factories wired, `0` image references in
  `boot_check` and `boot_window`, zero original binary mapped at runtime, full audio and both built-in video players
  working without `-nosound`).
- Only genuine third-party libraries (CRT/STL, Lua 5.0, zlib, libpng, libjpeg, Expat, OpenSSL, FreeType, minimp3,
  libspeex) and `~4.5 KB` of DRM/telemetry/crash-upload glue (`docs/contracts/`) are replaced.
- Full gameplay parity with the original 32-bit Windows Legacy Edition, including documented `// ORIGINAL-BUG:` quirks
  where reachable game states rely on them.

---

## 1. Branching, Build Axes & Oracle Retirement

**Topology: immutable `v1.0-vanilla` tag + long-running `vanilla` branch + linear milestone progression on `main` —
NOT long-lived diverging feature branches.** The `vanilla` branch starts at `v1.0-vanilla` and receives only pure-vanilla
parity fixes (`v1.0.1-vanilla`, etc.), while `main` starts at the same commit and advances through Phases 1–6. Long-lived
parallel branches for 64-bit, cross-platform APIs, or extensions would repeatedly conflict across shared engine headers.

### Separate Three Independent Axes (Do Not Conflate Them)

| Axis | Mechanism | Scope |
|---|---|---|
| **Original x86 object layout** | Build-time target macro `TS2_ORIGINAL_ABI_32` (`1` on Win32 MSVC ABI builds, `0` on x64 / non-MSVC-ABI) | Object sizes, field offsets, vtable layouts, MSVC STL layout pins |
| **Original-image verification oracle** | Dedicated `TS2_BUILD_ORACLE` / `ts2oracle32` target (only when `TS2_ORIGINAL_ABI_32 == 1`) | Hook tables, `__fastcall` adapters (`20,634` lines in `src/`), `kVTable` constants, `Construct()/Destruct()` pairs, MASM `gamebase.asm`/`origsyms.asm`, `difftest.exe`, `ts2host.exe` |
| **Gameplay compatibility & fixes** | Runtime config (`ts2reimpl.ini`: versioned presets `strict_vanilla` / `recommended` + per-fix toggles) | Gameplay quirks, presentation tweaks, QoL options — works identically on Win32, Win64, Linux, macOS |

### Phase Order Rationale (One Variable at a Time)

Win32, DirectSound, DirectShow, and D3D9 **all exist on Win64**. The real Win64 blockers are narrow (Summer 2004
`D3DX9`, `ijl15.dll`, `steam_api.dll`, inline asm/MASM, and implicit x87 FPU precision). Changing OS/audio/graphics APIs
*before* 64-bit would break `difftest` coverage on every touched function and vary two things at once. Instead:

1. **Phase 1 — Golden suite, portable engine library split & x64 compile ratchet** (`v1.1-golden`)
2. **Phase 2 — Minimal x64 unblockers on Win32** (verified by `difftest`: D3DX9, `ijl15`, asm, explicit FPU precision) (`v1.2-x64-ready`)
3. **Phase 3 — Win64 on unchanged Win32 / D3D9 / DirectSound APIs** (Win32 & Win64 of the same commit stay like-for-like oracles) (`v1.3-x64`)
4. **Phase 4 — Cross-platform APIs & ARM64/LP64** (`SDL3`, `miniaudio`, `IGfxBackend` → **OpenGL 3.3 / GLES 3.0**, case-sensitive FS) (`v1.4-portable`)
5. **Phase 5 — Tiered bug fixes & stability** (indexed in `db/original-bugs.jsonl`) (`v1.5-fixes`)
6. **Phase 6 — QoL features, native Lua modding API & hook-era de-scaffolding** (`v1.6-modding`)

### Oracle Retirement Policy

- **Retire `ts2host.exe`** from routine validation once unmapped scenarios (`boot_window_unmapped` + `tools/smoke.py
  --unmapped`) reproduce its input, trace, save, screenshot, and clean-shutdown coverage.
- **Keep `difftest.exe`** required on Win32 through Phase 3 while compatible engine code is changing.
- **Freeze `difftest`/`ts2host` on `main`** once Win64 matches Win32 across the full Phase 1 golden suite (and before
  Phase 5 Tier-1 fixes alter vanilla behaviour, unless gated behind `TS2_VANILLA_EXACT`); `v1.0-vanilla` / `vanilla-1.x`
  keeps the 32-bit oracle permanently buildable.

---

## 2. Phase 1 — Binary-Independent Golden Suite & Portable Engine Split (`v1.1-golden`)

**Goal:** make the portable engine a first-class CMake library and lock down a diagnostic, binary-independent
regression suite *while `Sims2EP9.exe` is still available as an oracle*.

### 2.1 Build & Oracle Separation

- Fix `CMakeLists.txt` (`CMakeLists.txt:21` currently hard-fails if `sizeof(void*) != 4`; `ts2core` links
  `tools/gamebase.asm`/`origsyms.asm` and strips archive members to fabricate `ts2core_noimage`).
- Make the portable engine library (`ts2engine`) the primary target; move hook-era `__fastcall` adapters, `kVTable`
  pairs, and MASM/original-image glue into `ts2oracle32` (built only when `TS2_BUILD_ORACLE=ON`). Verify `difftest`
  stays green mechanically through the split.
- Add a compile-only **x64 ratchet** (`clang-cl -fsyntax-only` / Win64 syntax check on a portable subset, plus Win32
  `clang-cl` build) from Phase 1 so UB and non-MSVC/x64 portability issues surface early while `difftest` still runs.
- Widen internal generic payload words (`cRZMessage2Standard::mData[4]`, `SetUserData`, `SendInputEvent`, list-box cell
  data) to a named `uintptr_t` alias in Phase 1 — byte-identical on Win32, verified directly by `difftest`!

### 2.2 Three-Tier Binary-Independent Regression Pyramid

**Rule:** Bank golden data from the **original game / verified oracle** wherever one exists (`bhav_run` and `ui_tree`
today check only self-consistency, not original equivalence; capture original-side simtraces, saves, shader bytecodes,
draw streams, and PCM from `ts2host` before retiring it!).

- **Tier A — Deterministic Headless Golden Harnesses (`standalone/` + `tools/golden_suite.py`):**
  - Store **per-item digests + numeric tolerance modes + structured first-divergence reports** (NOT single monolithic
    hashes — `147` files call CRT transcendentals that differ by 1 ULP across x86 UCRT, x64 UCRT, and glibc; also
    decide whether to vendor a deterministic `libm` for simulation-critical math).
  - Record full manifests (fixture IDs, asset hashes, config, RNG seeds/draws, clock, build profile). Enforce a
    `testweaken`-style re-baselining rule requiring a classified justification for any golden change.
  - Strengthen existing harnesses (`anim_eval`, `gmdc_decode`, `hood_load`, `lot_geometry`, `lot_route`, `lot_tick`,
    `lua_run`, `render_object`, `bhav_run`, `ui_tree`) to close blind spots:
    - `bhav_run`: execution coverage by primitive, branch outcome, yielding, nested calls, cancellation, object deletion.
    - `ui_tree`: replay input/focus/capture/modal nesting/drag-drop/text input/destruction-during-callbacks.
    - `render_object` → **`render_scene`**: multi-frame scenes, render-target switches, skinning, shadows, UI quads,
      device reset & resource eviction; record **render intent at the `cIGZGraphicSystem` boundary** above D3D9 so
      tests survive backend swaps!
    - `lua_run`: engine bindings, coroutines, userdata, GC, error handling, interpreter recreation.
  - Add missing headless harnesses:
    - **`sim_run`:** 500–2,000 ticks across 3–4 diverse lots (competing Sims, multi-object reservations, interrupted
      routing, motives, aging, lot transitions, save/reload continuation).
    - **`cas_build`:** Sim DNA, face archetypes, body/hair/clothing, composited textures, genetics across ages/species.
    - **`save_roundtrip`:** load, mutate, save, reload, and verify via `tools/lotcheck.py` (preserving its distinction
      between structural parity, decompressed payload equality, and package-byte equality) + verify loading back in the
      original game.
    - **`audio_render`:** offline HIT/ambience/mixer PCM + threading/queue/shutdown/underrun stress tests.
- **Tier B — Unmapped Full-Game Scenarios (`boot_window_unmapped` + `tools/smoke.py --unmapped`):**
  - Run `@tour-belladonna`, `@cas`, `@lot-save`, `@lot-simtrace`, and extended expansion-pack tours directly on
    `boot_window_unmapped` with deterministic seeds, comparing saves (`lotcheck.py`), typed simulation traces, and
    backbuffer screenshots (`framediff.py`). *(Self-hosted CI only — original assets never enter the repo.)*
- **Tier C — Pure C++ Unit, Concurrency & Failure-Injection Tests (`ts2unit`, public CI):**
  - Synthetic-fixture unit tests runnable on Win32, Win64, Linux, and macOS under **ASan + UBSan + TSan** (with
    per-marker ASan suppressions only where deliberate `ORIGINAL-BUG` reads remain in vanilla builds).
  - Virtual-clock concurrency tests for the `8` thread-creating files (`cRZStopwatch`, `cGZTimerService`, sound queue).
  - **Failure injection & malformed-input fuzzing:** OOM, short reads, disk-full saves, device loss/alt-tab,
    interrupted shutdown, repeated neighbourhood transitions, and malformed `.package`/CC inputs.

---

## 3. Phase 2 — Minimal Win64 Unblockers on Win32 (`v1.2-x64-ready`)

**Goal:** remove the narrow set of Win32-only dependencies while still on 32-bit Windows so every replacement is
verified against both `difftest.exe` and the Phase 1 golden suite.

1. **Replace Summer 2004 `D3DX9` (`5` files, `16` entry points in `src/game/d3dx9.h`):**
   - `cShaderProgramsDX.cpp` relies heavily on **`D3DXCompileShader`**, **`D3DXGatherFragments`**,
     **`D3DXCreateFragmentLinker`**, and **constant-table reflection** (not just math/surface helpers!).
   - First measure which entry points shipped shaders reach and **bank a complete `(source, defines, profile) →
     architecture-independent bytecode + reflection` corpus** from the 32-bit build.
   - Replace D3DX9 math, mesh optimization, mip/surface conversion, normal-map generation, and the shader
     compiler/fragment linker cleanly in C++, verified against the banked shader corpus and rendered scenes. Drops the
     2004 DirectX SDK dependency and `/SAFESEH:NO /NODEFAULTLIB:libc.lib`.
2. **Eliminate remaining Win32-only binaries & inline asm:**
   - Replace `ijl15.dll` with already-linked `libjpeg` (`ts2libjpeg`, decode-equivalence checked).
   - Remove remaining x86 inline asm / intrinsics (`__readfsdword`, `ctx.Eip`, `_mm_empty`) behind small helpers.
   - Define explicit standalone policy for `src/platform/SteamStub` (clean no-op / opt-in Steam SDK
     bridge for standalone exe distribution).
3. **Make FPU precision explicit per-thread state (critical hidden coupling!):**
   - `62` files depend on `x87::Rounded()` (`src/misc/X87.cpp:16`, inline asm reading the x87 control word), which
     today only enters 24-bit mode as a side effect of D3D9 device creation (`FpuPrecision.cpp` has the same issue).
   - On x64 or non-D3D9 backends that side effect disappears silently, shifting animation and world math to 53-bit!
   - Replace hardware control-word inspection with explicit per-thread precision state and explicit single/double
     rounding where simulation/routing/animation determinism depends on it.

---

## 4. Phase 3 — Win64 on Unchanged Win32 / D3D9 / DirectSound APIs (`v1.3-x64`)

**Goal:** achieve a clean, passing Win64 build while keeping Win32/D3D9/DirectSound unchanged so Win32 and Win64 of the
same commit remain like-for-like oracles (same draw calls, same saves, same audio).

### 4.1 Three-Way `static_assert` Split (No `#ifdef` Soup in Class Bodies)

Of `12,054` `static_assert`s in `src/` (`8,482` `offsetof`, `3,442` `sizeof`), roughly `442` pin MSVC STL internals
(`sizeof(std::string) == 0x18`, `std::_Tree_node<…>`) that fail on `libstdc++`/`libc++` even at 32-bit. Use three
explicit macros (scripted migration defaulting layout pins to ABI32, with wire structs and invariants promoted by hand):

- `TS2_ABI32_ASSERT(...)` — active only when `TS2_ORIGINAL_ABI_32 == 1` (in-memory x86 object layouts).
- `TS2_MSVC_STL_ASSERT(...)` — active only on 32-bit MSVC STL builds (MSVC container layout pins).
- Plain `static_assert(...)` — **always active on every platform/architecture** (on-disk DBPF/OBJD/BHAV/GMDC/ANIM/save
  wire structs and architecture-independent invariants).

### 4.2 Ranked Codebase 64-Bit Hazards (Dedicated Workstreams)

1. **P0 — Silent `uintptr_t → uint32_t` narrowing & pointer-array stride 4:**
   - `db/ptrword-waivers.jsonl` (`80` rows / `92` sites: `71` `abi`, `14` `id_log`, `7` `quirk`) plus `161`
     `reinterpret_cast<uintptr_t>` sites (e.g., `cGZWinMgrW32` modal keys & window words, `cTSWinProcBadgeGrid`,
     `cTSHoverProxyFilter`, `cRZMessage2Standard::mData[4]`).
   - **`cRZVariant.size.cpp:639,761`** copies and compares pointer arrays with hardcoded stride `4` (and 32-bit pointer
     text parsing) — separate pointer operations cleanly from 32-bit integer serialization.
   - Keep `cRZMessage2NetStandard`'s `Uint32` network wire format fixed.
2. **P0 — `GeneralAllocator` (`1,177` lines, 16-byte chunks / 4-byte links / `CRITICAL_SECTION == 0x18`):**
   - Do **not** hand-port dlmalloc to 64-bit; route `RZMemory` on non-ABI32 builds directly to the system allocator
     under a clean contract (after auditing pointer-ordered containers below!).
3. **P0 — `cGZLua5Internals.h` + `src/gz/lua50/ts2_luauser.h`:**
   - `ts2_luauser.h` defines `LUA_USERSTATE int` while `UserStateOf(state)[-1]` stashes a thread pointer, and
     `cGZLua5Internals.h` hand-mirrors `TString`/`TObject`/`lua_State`/`GlobalState` offsets.
   - Replace hand-mirrored layouts with real `ts2lua50` headers and pointer-sized `LUA_USERSTATE` (`uintptr_t` /
     `void*`); validate Lua 5.0 serialized chunk compatibility separately.
4. **P1 — Address-derived identities & `56` pointer-ordered containers:**
   - Replace truncated `this`/`void*` IDs (`cVideoBroadcastReceiver`, `cLotImposterManager`, `cTSSoundEffect`, rug
     names, `cCurvedPoolGeometryNode`) with deterministic monotonic/generation counters.
   - Audit all `56` pointer-keyed `std::set`/`std::map` containers (`cISceneNode*`, `cMaterialManager::mPending`,
     `cGZWinMgrW32::mTimerWindows`, `cGZAny`) and classify as lookup-only vs order-observable (stabilizing iteration
     order where gameplay/saves observe it).
   - Audit the `~30` `QueryInterface` sites using manual `this ± offset` math and verify COM identity/refcounting on
     each factory (`cGraphicSystemDX.cpp:171` uncounted face, etc.).
5. **P1 — Cross-architecture saves & VRAM budgeting:**
   - Audit raw struct I/O (`cTSBodyPartDataFactory.cpp:62,232`, `cIndexedMeshBuilder.cpp:1120,1221`,
     `cEdithObjectDefinition.cpp:140`, `cGZDBSegmentPackedFile.cpp:406`), uninitialized-byte writes (`43` bug notes +
     `XOBJ 0x173`), and `cDeviceResourceManagerDX.cpp:262` (unsigned VRAM budget subtraction — 64-bit cures 2 GB/4 GB
     VA exhaustion, not VRAM accounting bugs!).
   - **Exit gate:** `32 → 64 → 32` and `64 → 32 → 64` load → mutate → save → reload → continued simulation tests pass
     via `tools/lotcheck.py` AND load cleanly in the original 32-bit game; Win64 matches Win32 on the Phase 1 golden
     suite (with explicit x87-vs-SSE2 tolerances only for visuals, exact gameplay decisions).

---

## 5. Phase 4 — Cross-Platform APIs, OpenGL/GLES3 Backend & ARM64/LP64 (`v1.4-portable`)

**Goal:** run natively on Windows (x64), Linux (x64/ARM64), macOS (Apple Silicon ARM64), and position cleanly for
experimental targets like **WebGL 2 (Emscripten)**.

1. **OS, Filesystem, Threading & Windowing (bottom-up from `src/rz/`):**
   - `<windows.h>` is concentrated in `src/rz` (`41`), `src/gz` (`24`), and `src/app` (`20`) plus import slots/owned
     statics. Start bottom-up with `src/rz/` (files, threads, mutexes, timers, atomics) using C++20 (`<thread>`,
     `<mutex>`, `<atomic>`, `<chrono>`, `<filesystem>`), then replace Win32 windowing/input/cursor/clipboard/display
     modes with **SDL3** inside `src/platform/`.
   - **Resource-resolution & filesystem contract (capture BEFORE migrating):** case-insensitive lookup on
     case-sensitive filesystems, `\` vs `/` path normalization, `_MBCS` code-page handling, `MAX_PATH` removal,
     package load precedence, duplicate-resource rules, and install-dir discovery without Windows Registry.
2. **Audio & Video Seams:**
   - **Audio:** isolate output device beneath EA's `iSND` / `cGZSndEaRenderer` behind `src/platform/AudioDevice.h`
     backed by **`miniaudio`** (MIT-0: WASAPI / CoreAudio / ALSA / Pulse / PipeWire / WebAudio).
   - **Video:** keep portable C++ `cGZMadCowPlayer` (`.mad`); isolate `.avi` playback (`cGZVideoDecoderDshow`) behind
     `src/platform/VideoDecoder.h` (DirectShow on Windows; optional portable decoder elsewhere).
3. **Graphics (`IGfxBackend` → OpenGL 3.3 / GLES 3.0 as First Portable Backend):**
   - Keep D3D9 (`34` files in `src/gz`, `1` in `src/sg`) as the Windows reference oracle (and DXVK/D3D9On12 path).
   - Extract a thin `IGfxBackend` beneath `cIGZGraphicSystem` / `cShaderProgramsDX` separating resource lifetime,
     pipeline state, shader translation, draw submission, and presentation.
   - Implement **OpenGL 3.3 Core / GLES 3.0** as the first native cross-platform backend:
     - Close mental model to D3D9 (~1–2k LOC vs 10k+ for raw Vulkan).
     - Maps nearly 1:1 to **WebGL 2** (Emscripten), Linux, Android, SBCs, Windows, and macOS (native GL 4.1 or
       **ANGLE → Metal**).
     - Bake D3D9 → GL quirks into `IGfxBackend` from day one: clip-space Z (`[0, 1]` → `[-1, 1]` in vertex-shader
       epilogue), RTT Y-orientation (thumbnails/mirrors/shadows), D3D9 `-0.5` pixel-center offset, and translating the
       fixed-function fallback into a small portable uber-shader.
     - Emit portable shaders (GLSL ES 3.00 / clean IR) from our Phase 2 shader/fragment compiler so adding a future
       Vulkan/Metal/WebGPU backend stays straightforward.
4. **ARM64 & LP64 Portability:**
   - Audit `43` SSE-intrinsic files (portable SIMD / NEON / scalar fallback), `long` (64-bit on LP64 vs 32-bit in D3D
     signatures), `wchar_t` (4 bytes on Linux/macOS vs game's 16-bit UTF-16 strings — use `char16_t` explicitly),
     unsigned `char` on ARM Linux, and pass `-ffp-contract=off` on Clang/GCC to prevent FMA drift.
5. **Third-Party Library Upgrades (after goldens exist, with decode-equivalence checks):**
   - Upgrade `zlib 1.1.3`, `libpng 1.0.5`, `libjpeg 6a`, and `Expat 1.2` to modern maintained releases; retire dead
     Exchange/HTTP/OpenSSL 0.9.7d paths (or replace TLS if any online feature is revived); preserve **`Lua 5.0`**
     semantics exactly for shipped scripts and mods.

---

## 6. Phase 5 — Tiered Bug Fixes & Stability (`v1.5-fixes`)

We have **`2,265` `// ORIGINAL-BUG:`** annotations across `src/` (roughly `~507` unchecked nulls, `~71` leaks, `~57`
thread/lock issues, `~23` buffer overruns, `~43` uninitialized writes).

- **Give every fixable bug a stable ID** in **`db/original-bugs.jsonl`** (`id`, `rva`/`file`, `class`, `tier`,
  `reachability`, `save_impact`) and gate runtime fixes through one uniform idiom: `fixes::Enabled(Fix::X)`.
- **Classify strictly by memory safety, observable behaviour, and persistent save impact:**
  1. **Tier 1 — Always-on memory safety & crash fixes:** out-of-bounds overruns, use-after-free, thread/lock races
     (e.g., sound timer thread `cGZSndSys::DoMessage` race), resource/handle leaks, crashes on unreachable/corrupt
     inputs (excluded from `TS2_VANILLA_EXACT` builds only if the 32-bit oracle is still active). Note: `quirk` bugs
     that read pointer bits as data (like `cTSParticleEffectDescriptor`) have observable values and are NOT silently
     changed under Tier 1!
  2. **Tier 2 — Opt-out engine fixes (`recommended` ON, `strict_vanilla` OFF):** verified simulation/corruption bugs
     with reproducers (e.g., locate and confirm the actual First-Born Syndrome RNG site before promising a fix —
     `cTSGeneticsManager.cpp:285` already seeds from a timer when available — plus shadow-box / VRAM-budget fixes and
     dangling-reference guards).
  3. **Tier 3 — Gameplay-quirk fixes (default OFF, opt-in per toggle):** quirks players or `.package`/BHAV mods may
     rely on (e.g., `cTSInteraction.cpp:856` returning the last examined interaction on lookup failure).
- **Save-safety rule:** **never silently repair or mutate player saves.** Any save-corruption fixer must offer
  read-only validation, a preview of proposed repairs, automatic backup, and explicit user opt-in.
- Every Tier 2/3 fix ships with tests verifying *both* `toggle=off` (vanilla parity) and `toggle=on` (fixed).

---

## 7. Phase 6 — QoL Features, Native Lua Modding API & De-Scaffolding (`v1.6-modding`)

*(Decision: **NO C plugin ABI.** The Sims 2 community uses `.package`/BHAV/`.ui`/`.ini` mods and Lua 5.0 scripts via
`TS2-Extender`; C++ `.asi` DLLs only existed because modders lacked source code and had to binary-patch `Sims2EP9.exe`.
Skipping a native C plugin ABI avoids premature ABI/layout lock-in and keeps mods 100% portable across Windows, Linux,
macOS, ARM64, and WebGL 2 — anyone wanting native C++ changes can contribute to or fork the MIT codebase directly.)*

1. **Built-in QoL, Modern Presentation & Configurable Limit Lifts (`ts2reimpl.ini`):**
   - Borderless windowed mode, arbitrary resolutions & aspect-ratio / ultrawide UI scaling, MSAA / smooth edges,
     lot-impostor & lighting quality, clean skip-intro toggle (no binary patch), fast loading, smooth camera /
     edge-scroll, crash diagnostics & debug console.
   - Configurable classic engine limit lifts (larger / custom lot sizes, higher Sim/household/object caps, apartment
     & subhood limits — all off by default in `strict_vanilla`).
   - Mid-function `db/community-hooks.jsonl` patch sites (`RTAspectRatioCheck`, `LegacyCalculateUIScale`, intro movie
     push) become clean built-in config options rather than mod hooks.
2. **Native Lua 5.0 Extension API (clean-room MIT behavioural successor to `TS2-Extender`):**
   - Keep Lua 5.0's C API / runtime semantics intact, and expose three clean, stable primitives using **opaque,
     generation-checked IDs** (object ID, neighbour ID, GUID, window ID — **NEVER** raw `cIGZ*` vtable pointers,
     internal STL containers, or engine allocator ownership!):
     - **Lifecycle events:** interpreter init/teardown, neighbourhood enter/leave, lot load/unload, simulation tick
       boundaries, `OncePerFrameUpdate`.
     - **Deterministic filters:** clothing/outfit visibility, `cTSString` / UI-script load hooks, `cEMVoxModifier`,
       resource overrides.
     - **Registries & queued commands:** custom cheat commands, Lua globals/modules, pie-menu interaction
       contributions (`AppendInteractionsForMenu` / `AddCheatInteraction`), and validated commands queued for defined
       simulation boundaries.
   - Define callback ordering, handle invalidation, error isolation, thread affinity, and teardown contracts up front,
     plus an optional versioned mod-data channel in saves.
   - **Prove the API in-tree first:** build our own Phase 6 QoL extensions as clients of the API.
   - Maintain a **published, tested compatibility matrix** (`.package` CC, BHAV mods, `.ui` overrides, `.ini` /
     `Graphics Rules.sgr`, `TS2-Extender` Lua scripts) rather than an untested blanket "100%" claim.
3. **Hook-Era De-Scaffolding & Performance Baseline:**
   - Once the 32-bit oracle is frozen/retired, progressively remove hook-era artifacts (`.size.cpp` splits, RVA
     constants, `Construct()`/`Destruct()` pairs) in service of long-term readability, tracked against a recorded
     performance & memory baseline.

---

## 8. Measurable Phase Exit Gates

| Phase | Tag | Required Exit Gate |
|---|---|---|
| **0** | `v1.0-vanilla` | `837/837` COM factories, `0` `boot_window` image refs, full-sound + video unmapped boot/tours/lot-save PASS. |
| **1** | `v1.1-golden` | `ts2engine` + `ts2oracle32` split green under `difftest`; Tiers A/B/C golden suite banked from oracle & passing with failure injection + mutation checks; `clang-cl` x64 syntax ratchet live. |
| **2** | `v1.2-x64-ready` | Zero `D3DX9` / `ijl15.dll` / inline-asm deps; shader corpus 100% matched; explicit per-thread FPU precision passing `difftest` + golden suite. |
| **3** | `v1.3-x64` | Win64 builds & passes full golden suite; `32→64→32` and `64→32→64` save round-trips match `lotcheck.py` and load in original game; ASan/UBSan clean. |
| **4** | `v1.4-portable` | Native Linux/macOS (x64 + ARM64) builds pass Tier A/C + rendered OpenGL 3.3 / GLES 3.0 golden checks; `miniaudio` + `SDL3` + FS contract verified. |
| **5** | `v1.5-fixes` | `db/original-bugs.jsonl` indexed; every Tier 2/3 toggle tested both ON and OFF; `strict_vanilla` matches `v1.0-vanilla` goldens. |
| **6** | `v1.6-modding` | QoL presets + Lua 5.0 extension API shipped & proven in-tree; compatibility matrix published; performance baseline green. |
