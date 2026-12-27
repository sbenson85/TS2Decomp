# cTSWinSceneGraph: main 3D scene-graph window and indicators (verified, lanes 261129h & 261219ao)

`cTSWinSceneGraph` is the main viewport window that hosts the 3D scene graph, forwards input to the active tool and camera controller, drives edge-scrolling, manages the priority cursor stack, hosts 3D-anchored floating tooltips, and owns the live cost and dimensions indicator overlays.

## Class shape, registration and size

- **Size**: `0x1b8` bytes (8-byte aligned due to `cRZStopwatch` at `+0x190`).
- **Compile profile**: `/O1` (`src/ui/cTSWinSceneGraph.size.cpp`).
- **COM registration**: CLSID `0x854450ff`, IID `0x854450ee`, factory `0x5b9972` registered in `cTSUICOMDirector` (`src/rz/COMDirectorData.cpp`).
- **Creation / destruction xrefs**:
  - The three vtables (`0xdd89fc`, `0xdd8cb8`, `0xdd8d88`) are referenced **only** by ctor `0x5b7fff` (472 B) and dtor `0x5b8320` (313 B); there are no inlined constructors or destructors.
  - Only factory `0x5b9972` (67 B, cdecl `operator new(0x1b8)` + ctor, returns `static_cast<cITSWinSceneGraph *>(p)` = `p + 0xf8` or null) calls `0x5b7fff`.
  - Only `DeletingDestructor` `0x5b84c6` (34 B, `+0[170]`, `operator delete(this, 0x1b8)`) calls `0x5b8320`.
- **Standalone base**: derives from the real `cGZWin` (`src/gz/cGZWin.h`), `nGZEvent::cAbstractBehaviorTypeST<cITSWinSceneGraph, nTS::behavior_copies::CopyTraits<ts2_rva_10dc090, &nGZEvent::cAbstractBehaviorType::Registry>>`, and `cIGZMessageTarget2`.
- **Total undone code in `0x5b7c78..0x5bd835`**: **114 functions, 22,040 B (21.52 KB)** across `cTSWinSceneGraph`, `TooltipEntry`, `cTSSceneCostIndicator`, and `cTSSceneDimensionsIndicator` (47 functions / 10,354 B ran in reference play runs). Companion `cTSWinSceneGraphPIP` adds 15 functions / 1,494 B (mapped in `ts-win-pip.md`).
  - Outside the class (adjacent addresses, different callers): `0x5b7b88` (97 B), `0x5b7bf0` (11 B), `0x5bd836` (120 B), `0x5bd8ae` (167 B).
  - Unreferenced tiny stubs in range: `0x5b8217` (5 B, jmp to `std::list<TooltipEntry>::_Tidy`), `0x5b99b5` (6 B, `return 0x854450ff`).
  - Already `verified` in range: `cAbstractBehaviorTypeT` slots 2, 3, 5, 6, 8, 9, 14 and `GetEventManager` (`0x5bbe48`, `0x5ba6c0`, `0x5bc64e`, `0x5b989b`, `0x5b8af6`, `0x5b8c7b`, `0x5b861a`, `0x5b8b16`), `ColorFormatBits` (`0x5ba211`), `HTMLRect::Contains` (`0x5bbc56`), and folded `0x5bb9f1` (`cTSMainToolbar::IsBuildMode` / `cTSSceneCostIndicator::IsActive`).

## Three faces

| Offset | Size | Base / Interface | Vtable RVA | Slots | Notes |
|---|---|---|---|---|---|
| `+0x000` | `0xf8` | `cGZWin` | `0xdd89fc` | 174 (`0..173`) | Overrides 15 `cGZWin` slots + adds new slot 173 (`0x5bb92e`). |
| `+0x0f8` | `0x08` | `cAbstractBehaviorTypeST<cITSWinSceneGraph, ...>` | `0xdd8cb8` | 51 (`0..50`) | `+0xf8` vptr, `+0xfc` `mRefCount` (bit 31 = active). Slots `0..14` behavior base (`0xdd892c`), `15..49` `cITSWinSceneGraph`, `50` `-0xf8` adjustor thunk to deleting dtor. |
| `+0x100` | `0x04` | `cIGZMessageTarget2` | `0xdd8d88` | 4 (`0..3`) | Slots `0..2` `-0x100` adjustor thunks to `QI/AddRef/Release`; slot `3` `DoMessage` (`0x5b8de0`). |

- `QueryInterface` (`0x5bbc7a`): returns `+0xf8` + `AddRef()` for `0x854450ee` (`cITSWinSceneGraph`); else delegates to `cAbstractBehaviorType::QueryInterface` (`0x1aa007`, handling `1`, `0x3b253dc7`, `0xfb859324` on `+0xf8`); else `cGZWin::QueryInterface` (`0x9325d8` on `+0`).
- `AddRef` (`0x5b84e8`) and `Release` (`0x5bbe91`) delegate to `BehaviorBase::AddRef()` (`0x1a9a25`) and `BehaviorBase::Release()` (`0x5bbe48`) on `+0xf8`.

## Data layout

### `cTSWinSceneGraph` (`0x1b8` bytes)

| Offset | Size | Type | Default (ctor `0x5b7fff`) | Meaning |
|---|---|---|---|---|
| `+0x000` | `0xf8` | `cGZWin` | `cGZWin::cGZWin` | Base window (`+0x04` `mWinMgr`, `+0x88` renderer, `+0xc8..+0xd4` area rect). |
| `+0x0f8` | `0x08` | `cAbstractBehaviorTypeST<...>` | `mRefCount = 0` | `cITSWinSceneGraph` face + refcount (`+0xfc`). |
| `+0x100` | `0x04` | `cIGZMessageTarget2` | vptr | Message target face. |
| `+0x104` | `0x04` | `cRZAutoRefCount<cIGZUnknown>` | `nullptr` | `mSGSystem` (`nTSSG::cTSSGSystem`). |
| `+0x108` | `0x08` | `std::set<uint32_t>` | 7 ids | `mMessageIds`: `{0x4cb3b26b, 0xccb3b274, 0x0cb3b285, 0x2cb3b586, 0xecb3b320}` (from `0x1017fb8`) plus `0xd6`, `0xad07f2ce`. |
| `+0x110` | `0x01` | `bool` | `false` | `mActivated` (+ 3 B unwritten pad). |
| `+0x114` | `0x04` | `float` | `0.0f` | `mEdgeScrollVelX`. |
| `+0x118` | `0x04` | `float` | `0.0f` | `mEdgeScrollVelY`. |
| `+0x11c` | `0x04` | `float` | `1.25f` | `mHorzEdgeScrollRate` (property `horzedgescrollrate`, msg `0xd796a1e`). |
| `+0x120` | `0x04` | `float` | `1.25f` | `mVertEdgeScrollRate` (property `vertedgescrollrate`, msg `0xd796a22`). |
| `+0x124` | `0x10` | `int32_t[4]` | set by `SetArea` | `mRequestedArea` (`left, top, right, bottom`). |
| `+0x134` | `0x01` | `bool` | unwritten | `mShowStatus` (cleared in `Activate`, set if `-showStatus` switch present). |
| `+0x135` | `0x01` | `bool` | `false` | `mEdgeScrollingActive` (ctor packs `+0x135..+0x138` as `0x00000100`). |
| `+0x136` | `0x01` | `bool` | `true` | `mEdgeScrollingEnabled` (property `edgeScrolling`, msg `0xbd68837`). |
| `+0x137` | `0x01` | `bool` | `false` | `mHoverPickIncludesWalls` (`SetHoverPickIncludesWalls`, `0x5bc8bb`). |
| `+0x138` | `0x01` | `bool` | `false` | `mWaitCursorPending` (`vf248_49`, cleared in `Draw`) (+ 3 B unwritten pad). |
| `+0x13c` | `0x08` | `std::map<int32_t, uint32_t>` | empty | `mCursorStack` (priority -> cursor id). |
| `+0x144` | `0x04` | `cRZAutoRefCount<cIGZUnknown>` | `nullptr` | `mRootSceneNode` (`vf248_35`). |
| `+0x148` | `0x04` | `cRZAutoRefCount<cIGZUnknown>` | `nullptr` | `mDebugAxesNode` (`cILightRefNode`, CLSID `0x253d2018` / IID `0x053d200a`). |
| `+0x14c` | `0x10` | `uint32_t[4]` | `{0,0,0,0}` | `mLastMouseMoveMsg` (saved on win message type `0xd`). |
| `+0x15c` | `0x04` | `uint32_t` | `0` | `mFrameCount`. |
| `+0x160` | `0x08` | `std::list<TooltipEntry>` | empty | `mTooltips` (56-byte element, 64-byte node). |
| `+0x168` | `0x04` | `cRZAutoRefCount<cIGZUnknown>` | `nullptr` | `mTooltipBgA` (resource `0x14416191`). |
| `+0x16c` | `0x04` | `cRZAutoRefCount<cIGZUnknown>` | `nullptr` | `mTooltipBgB` (resource `0x14416190`). |
| `+0x170` | `0x08` | `std::list<cRZAutoRefCount<cIGZUnknown>>` | empty | `mFloatingCosts` (counted refs to `cTSSceneCostIndicator`). |
| `+0x178` | `0x04` | `cRZAutoRefCount<cIGZUnknown>` | `nullptr` | `mCostIndicator` (`cTSSceneCostIndicator`, `0x30` B). |
| `+0x17c` | `0x04` | `cRZAutoRefCount<cIGZUnknown>` | `nullptr` | `mDimensionsIndicator` (`cTSSceneDimensionsIndicator`, `0x38` B). |
| `+0x180` | `0x04` | `uint32_t` | `0` | `mLastTickMs`. |
| `+0x184` | `0x01` | `bool` | `false` | `mUseFrozenCursor` (`vf248_47`) (+ 3 B unwritten pad). |
| `+0x188` | `0x04` | `int32_t` | unwritten | `mCursorX`. |
| `+0x18c` | `0x04` | `int32_t` | unwritten | `mCursorY`. |
| `+0x190` | `0x18` | `OwnedStopwatch` (`cRZStopwatch`) | mode 4 | `mStopwatch`. |
| `+0x1a8` | `0x01` | `bool` | `false` | `mHasKeyboardFocus` (+ 3 B unwritten pad). |
| `+0x1ac` | `0x04` | `cRZAutoRefCount<cIGZUnknown>` | `nullptr` | `mAcceleratorTable` (`SetAcceleratorTable`, `0x5bc8e5`). |
| `+0x1b0` | `0x04` | `uint32_t` | `0` | `mAcceleratorTableId` (+ 4 B tail pad to `0x1b8`). |

Destructor `0x5b8320` destroys members in exact reverse declaration order.

### Companion structs / classes

- **`TooltipEntry` (`0x38` bytes, 8-byte aligned)**: `+0x00` `uint32_t mUnused00` (unwritten in ctor `0x5b7fc2`, copied in copy ctor `0x5b7f5f`), `+0x04` `float mWorldPos[3]`, `+0x10` `uint32_t mDurationMs`, `+0x14` 4 B pad, `+0x18` `OwnedStopwatch mStopwatch` (mode 4, `0x18` B), `+0x30` `cRZAutoRefCount<cIGZUnknown> mBubbleWin` (CLSID `0xc9b432d0`, IID `0xc9b432cf`), `+0x34` `cTSWinSceneGraph *mOwner`.
- **`cTSSceneCostIndicator` (`0x30` bytes, `cRZUnknown` base, vtable `0xdd88f4`)**: `+0x00` `cRZUnknown` (`0x08` B), `+0x08` unused/reserved, `+0x0c` `int32_t mAmount`, `+0x10` `int32_t mState` (`0` hidden, `1` active, `2` floating), `+0x14` `uint32_t mMode`, `+0x18` `float mTimeLeftMs` (`1500.0f` when floating), `+0x1c` `int32_t mStartX`, `+0x20` `int32_t mStartY`, `+0x24` `cRZAutoRefCount<cIGZUnknown> mBuffer`, `+0x28` `cRZAutoRefCount<cIGZUnknown> mWin` (CLSID `0x82fe68c4`, IID `0xc12cea13`), `+0x2c` `cTSWinSceneGraph *mOwner`.
- **`cTSSceneDimensionsIndicator` (`0x38` bytes, `cRZUnknown` base, vtable `0xdd8910`)**: `+0x00` `cRZUnknown` (`0x08` B), `+0x08` `int32_t mLengthMode` (`0` rect, `1` length), `+0x0c` `float mLength`, `+0x10` `uint32_t mDiagonal`, `+0x14` `int32_t mWidth`, `+0x18` `int32_t mHeight`, `+0x1c` `int32_t mState`, `+0x20` `uint32_t mColorMode`, `+0x24` `int32_t mUnidentified24` (unwritten), `+0x28` `int32_t mUnidentified28` (unwritten), `+0x2c` `cRZAutoRefCount<cIGZBuffer> mBuffer`, `+0x30` `cRZAutoRefCount<cIGZWinBitmap> mBitmapWin` (CLSID `0x82fe68c4`, IID `0xc12cea13`), `+0x34` `cTSWinSceneGraph *mOwner`.

### The `cGZWin` base (`0xf8` bytes, vtable `0xe52f54`, 173 slots; lanes 261203f, 261203h, 261203j)

The full member layout is in `src/gz/cGZWin.h`, with offset asserts, and Ghidra's struct `cGZWin` matches it.
The class is not virtual yet: its slot bodies are non-virtual members that call their own window through
`Win()`. Every hookable slot body is verified:
- Layers 0 and 1 (66 bodies) are tested in `tests/gz_win_layer01.cpp`.
- Layers 2–11 (48 bodies, including helper `0x933c9e` UpdateBufferArea) are tested in `tests/gz_win_layers211.cpp`.
- The final slots 70 PlaceRelativeTo, 71 IsAlignedWith, 72 GetAlignment, 113 SetActiveChain, 136 DrawWindow and
  137 DrawBuffer, with their helpers (the `WinDrawState` draw queue `0x930121`/`0x9301dc`/`0x930e20`/`0x93285b`,
  the fade helpers `0x933184`/`0x933806`/`0x9339e8`/`0x933e31`, and `0x9333ca`, `0x9335b5`, `0x933a37`,
  `0x933f60`), are tested in `tests/gz_win_final.cpp` (lane 261203j).
  The three test files share `tests/gz_win_fixture.h`.
- The draw queue is a `std::vector` on `GZServiceAllocator`: the original's growth allocates from the cached
  allocator service (`0x10c95d4`, slot 3, via `0x933464`) and frees through `0x1bf84e`. Tests put a fake service
  in that cache.

The bodies live in `src/gz/cGZWinSlots.size.cpp`, except slot 138 DrawTreeInto, which is speed-built in
`src/gz/cGZWinSlots.cpp`. `cGZWinBtn`, `cGZWinScrollbar2` and `cGZWinText` call them directly.

These slots are not hooked:
- Bodies under 5 bytes: 26, 57, 59, 89 and 100.
- `shared_vf` bodies: 51, 52, 54, 79, 81, 92 and 160.
- Thunks: 7, 19 and 20. Their targets `0x9334c2` and `0x93369f` are ours.

Left for the real-class lane: slot 170 (mapped), the constructor `0x92ff2a` and the destructor `0x930094`, which are
still the original's. They wait for cGZWin to become a polymorphic class, which is the next lane. SetActiveChain
creates our `cGZFadeTmpWin` (`src/gz/cGZFadeTmpWin.h`: constructor `0x92fda9`, OnTick slot 164 `0x930f46`; vtable
`0xe5320c`, lane 261204x). Hand-backs: `notes/feedback/261203f.md`,
`notes/feedback/261203h.md`, `notes/feedback/261203j.md`.

## Vtable slot tables

### Face `+0x000`: `cGZWin` overrides and added slot (`0xdd89fc`, 174 slots)

All other slots `0..172` inherit from `cGZWin`.

| Slot | RVA | Size | Ran | Lane | Role |
|---|---|---|---|---|---|
| 0 | `0x5bbc7a` | 77 B | yes | TS-WIN-1 | `QueryInterface` |
| 1 | `0x5b84e8` | 11 B | yes | TS-WIN-1 | `AddRef` |
| 2 | `0x5bbe91` | 11 B | yes | TS-WIN-1 | `Release` |
| 3 | `0x5b8c9b` | 325 B | yes | TS-WIN-1 | `DoWinMessage` (records mouse-move `0xd`, forwards to active tool & camera controller, handles focus `0x13`/`0x14` and keys `5`/`6` bubble to parent) |
| 4 | `0x5bac11` | 839 B | yes | TS-WIN-1 | `Activate` (`-showStatus`, binds `mSGSystem`/`mRootSceneNode`, registers msg ids & scroll properties, loads tooltip bgs, creates cost & dimensions indicators, starts stopwatch) |
| 5 | `0x5bcf5f` | 473 B | yes | TS-WIN-1 | `Teardown` (clears cursor stack, indicators, floating costs, tooltip bgs, unregisters msg ids & properties, detaches debug axes, resets UI service, releases refs) |
| 64 | `0x5bc6e7` | 218 B | yes | TS-WIN-1 | `SetArea` (records `mRequestedArea`, fits to screen rect if different, updates camera viewport) |
| 101 | `0x5b9c09` | 1530 B | yes | TS-WIN-2 | `Draw` (runs `vf173`, syncs bg color & area, `EdgeScroll`, tick tool, renders scenegraph / prerender pass, broadcasts frame 0/3 messages, clears `mWaitCursorPending`) |
| 120 | `0x5bc888` | 51 B | yes | TS-WIN-1 | `SetF4Bytes` (calls `cGZWin::SetBackgroundColor`, notifies camera controller slot 29) |
| 151 | `0x5b99bb` | 59 B | no | TS-WIN-1 | `OnKeyEscape` (if `key == 0x1b` and flag `0x1000`, posts win msg `0xf, this, 0x75bcd15`) |
| 162 | `0x5b99f6` | 162 B | no | TS-WIN-1 | `OnMouseEnter` (shows active cost indicator if state 1, sends message `0xcc8d4a23`) |
| 163 | `0x5b9a98` | 162 B | no | TS-WIN-1 | `OnMouseExit` (hides active cost indicator if state 1, sends message `0xcc8d4a29`) |
| 164 | `0x5b9b3a` | 207 B | yes | TS-WIN-1 | `OnTick` (computes clamped `dt <= 0.1f`, ticks/expires `mTooltips`, ticks floating costs & dimensions indicator) |
| 170 | `0x5b84c6` | 34 B | yes | TS-WIN-1 | `DeletingDestructor` |
| 171 | `0x5bd7ab` | 139 B | no | TS-WIN-1 | `IsPointInEdgeMargin` (tests outside `mRequestedArea` and inside parent area inset by 4 or 16 px) |
| 173 | `0x5bb92e` | 195 B | yes | TS-WIN-3 | `UpdateHoverPick` (new slot on `cTSWinSceneGraph`; picks under cursor on lot mode and updates hover target) |

### Face `+0x0f8`: `cITSWinSceneGraph` (`0xdd8cb8`, 51 slots)

| Slot | RVA | Size | Ran | Status / Lane | Role |
|---|---|---|---|---|---|
| 0 | `0x5bbcd2` | 11 B | yes | TS-WIN-1 | `QueryInterface` (`-0xf8` thunk) |
| 1 | `0x5b84fe` | 11 B | no | TS-WIN-1 | `AddRef` (`-0xf8` thunk) |
| 2 | `0x5bbea7` | 11 B | yes | TS-WIN-1 | `Release` (`-0xf8` thunk) |
| 3..12, 14 | various | — | yes | `verified` (base) | `cAbstractBehaviorTypeST` (`OnEvent`, `OnQuery`, `NotifyListeners`, `AskListeners`, `Connect`, `Disconnect`, `IsActive`, `GetEventCount`, `GetEventAttribute`; slots 7/10 are `0x377e0` `ret 0xc`) |
| 13 | `0x5b8510` | 266 B | no | TS-WIN-1 (in template) | `cAbstractBehaviorTypeST::GetEventIds` (already implemented by `cAbstractBehaviorTypeST`) |
| 15 | `0x5b8509` | 7 B | yes | TS-WIN-1 (`shared_vf`) | `AsIGZWin` (`return static_cast<cGZWin *>(this)`; override only, do not hook) |
| 16 | `0x5bcbcb` | 568 B | no | TS-WIN-3 | `DrawDebugPickingRay` |
| 17 | `0x5ba203` | 14 B | yes | TS-WIN-1 | `SetCursor(cursorId)` -> `SetCursorAtPriority(cursorId, 0)` |
| 18 | `0x5bc7e9` | 159 B | yes | TS-WIN-1 | `SetCursorAtPriority(cursorId, priority)` |
| 19 | `0x5bc8bb` | 10 B | no | TS-WIN-1 | `SetHoverPickIncludesWalls(bool)` |
| 20 | `0x5b8b60` | 31 B | yes | TS-WIN-1 | `GetCursorAtPriority(priority)` |
| 21 | `0x5bb9f9` | 540 B | yes | TS-WIN-3 | `ScreenToWorldRay` |
| 22 | `0x5bd6b6` | 103 B | no | TS-WIN-3 | `WorldToScreen` |
| 23 | `0x5bb117` | 853 B | no | TS-WIN-3 | `PickObject` |
| 24 | `0x5b8a24` | 210 B | no | TS-WIN-3 | `PickPoint` |
| 25 | `0x5ba590` | 44 B | no | TS-WIN-3 | `PickFloorOrTerrain` -> `PickFloorHelper` (`0x5ba299`) |
| 26 | `0x5ba5bc` | 54 B | no | TS-WIN-3 | `PickFloorAtLevel` -> `PickFloorHelper` (`0x5ba299`) |
| 27 | `0x5b87af` | 629 B | no | TS-WIN-3 | `PickCeiling` |
| 28 | `0x5bd694` | 34 B | no | TS-WIN-3 | `PickWall` -> `PickWallHelper` (`0x5bd467`) |
| 29 | `0x5b978a` | 28 B | no | TS-WIN-3 | `PickFence` -> `PickFenceHelper` (`0x5b9665`) |
| 30 | `0x5b8777` | 28 B | no | TS-WIN-3 | `PickAwning` -> `PickAwningHelper` (`0x5b8652`) |
| 31 | `0x5b97a6` | 245 B | no | TS-WIN-3 | `PickFloorOrCeiling` |
| 32 | `0x5ba6a4` | 28 B | no | TS-WIN-3 | `PickSurfaceOrWall` -> `PickSurfaceOrWallHelper` (`0x5ba5f2`) |
| 33 | `0x5bb5a6` | 904 B | no | TS-WIN-3 | `PickElement` (6-way tournament: floor/ceiling/wall/object/fence/awning) |
| 34 | `0x5bc306` | 840 B | no | TS-WIN-3 | `PickRoof` |
| 35 | `0x169f60` | 4 B | yes | `verified` (`shared_vf`) | `GetRootSceneNode` (`return mRootSceneNode`; override only, do not hook) |
| 36 | `0x5bcb37` | 148 B | no | TS-WIN-1 | `AddTooltip` |
| 37 | `0x5ba6ff` | 45 B | yes | TS-WIN-1 | `RemoveAllTooltips` |
| 38 | `0x5bca0f` | 11 B | no | TS-WIN-2 | `ShowCostIndicator` |
| 39 | `0x5ba74d` | 11 B | no | TS-WIN-2 | `HideCostIndicator` |
| 40 | `0x5bcb1d` | 26 B | no | TS-WIN-2 | `ShowLengthDimensions` |
| 41 | `0x5bcb0e` | 15 B | no | TS-WIN-2 | `ShowRectDimensions` |
| 42 | `0x5ba775` | 11 B | no | TS-WIN-2 | `HideDimensionsIndicator` |
| 43 | `0x5bce4c` | 70 B | no | TS-WIN-2 | `FloatCostAtScreenPos` |
| 44 | `0x5bce03` | 73 B | no | TS-WIN-2 | `FloatCostAtWorldPos` |
| 45 | `0x5bce92` | 92 B | no | TS-WIN-2 | `FloatCostAtCursor` |
| 46 | `0x5bc8e5` | 168 B | yes | TS-WIN-1 | `SetToolCursor` |
| 47 | `0x5b9965` | 13 B | yes | TS-WIN-1 (`shared_vf`) | `SetUseFrozenCursor` (override only, do not hook) |
| 48 | `0x5ba251` | 72 B | yes | TS-WIN-1 | `GetCursorPos` |
| 49 | `0x5bc8d7` | 14 B | yes | TS-WIN-1 | `SetWaitCursor` |
| 50 | `0x5b845e` | 11 B | yes | TS-WIN-1 | `DeletingDestructor` (`-0xf8` thunk to `0x5b84c6`) |

### Face `+0x100`: `cIGZMessageTarget2` (`0xdd8d88`, 4 slots)

| Slot | RVA | Size | Ran | Lane | Role |
|---|---|---|---|---|---|
| 0 | `0x5bbcc7` | 11 B | no | TS-WIN-1 | `QueryInterface` (`-0x100` thunk) |
| 1 | `0x5b84f3` | 11 B | yes | TS-WIN-1 | `AddRef` (`-0x100` thunk) |
| 2 | `0x5bbe9c` | 11 B | yes | TS-WIN-1 | `Release` (`-0x100` thunk) |
| 3 | `0x5b8de0` | 1093 B | yes | TS-WIN-1 | `DoMessage` (handles `0x2cb3b586`/`0x0cb3b285` debug light toggle, `0xd6` floating cost, `0xbd68837`/`0xd796a1e`/`0xd796a22` scroll props, `0x4cb3b26b` demo effect, `0xad07f2ce` focus tick, `0xccb3b274` relay `0xeb425393`, `0xecb3b320` service toggle) |

## Three-lane split

### Lane TS-WIN-1 (first family — implemented in lane 261129h)
- **Scope**: Standalone-shape `cTSWinSceneGraph` class core, lifecycle, messages, input, cursor stack, view setup, and 3D floating tooltips.
- **Functions & bytes**: **50 functions, 6,832 B (6.67 KB)** (30 RAN / 4,836 B):
  - Core & faces: `0x5b9972` Create (67 B), `0x5b7fff` ctor (472 B), `0x5b8320` dtor (313 B), `0x5b84c6` DeletingDestructor (34 B), `0x5b845e` thunk (11 B), `0x5b8210`/`0x5b8469`/`0x5b7e58` behavior base dtor/deldtor/ctor (54 B), `0x5bbc7a`/`0x5bbcd2`/`0x5bbcc7` QI (99 B), `0x5b84e8`/`0x5b84fe`/`0x5b84f3` AddRef (33 B), `0x5bbe91`/`0x5bbea7`/`0x5bbe9c` Release (33 B), `0x5b8510` `GetEventIds` (266 B, already in `cAbstractBehaviorTypeST`).
  - `+0` slots: `0x5b8c9b` DoWinMessage (325 B), `0x5bac11` Activate (839 B), `0x5bcf5f` Teardown (473 B), `0x5bc6e7` SetArea (218 B), `0x5bc888` SetF4Bytes (51 B), `0x5b99bb` vf151 (59 B), `0x5b99f6` vf162 (162 B), `0x5b9a98` vf163 (162 B), `0x5b9b3a` OnTick (207 B), `0x5bd7ab` vf171 (139 B).
  - `+256` slot & helper: `0x5b8de0` DoMessage (1,093 B), `0x5b7e8d` service query helper (37 B).
  - `+248` slots: `0x5b8509` AsIGZWin (7 B, shared_vf), `0x5ba203` SetCursor (14 B), `0x5bc7e9` SetCursorAtPriority (159 B), `0x5bc8bb` SetSuppressToolForwarding (10 B), `0x5b8b60` GetCursorAtPriority (31 B), `0x5bcb37` AddTooltip (148 B), `0x5ba6ff` RemoveAllTooltips (45 B), `0x5bc8e5` SetToolCursor (168 B), `0x5b9965` SetUseFrozenCursor (13 B, shared_vf), `0x5ba251` GetCursorPos (72 B), `0x5bc8d7` SetWaitCursor (14 B).
  - `TooltipEntry` & teardown helpers: `0x5b7c78` (69 B), `0x5b7f5f` (99 B), `0x5b7fc2` (60 B), `0x5b82d6` (69 B), `0x5b9651` (20 B), `0x5baa68` (425 B), `0x5bcf2a` (53 B), `0x5bd3d2` (149 B), `0x5bceee` `cTSSceneCostIndicator::Detach` (60 B, called by `Teardown`).
- **Why first**: Cleanest dependency profile; sets up the full standalone-shape class (`cGZWin` + `cAbstractBehaviorTypeST` + `cIGZMessageTarget2`) and hooks `Create` / `ctor` while forwarding Lane 2 and Lane 3 slots through `OriginalFunction`.
- **Open callees outside class**:
  - `cGZWin` base: `0x92ff2a` (`cGZWin::Construct`), `0x930094` (`cGZWin::Destroy`), `0x930c91` (`cGZWin::DoMessage`), `0x932914` (`cGZWin::SetArea`).
  - UI resource loaders: `0x74376f` (264 B, load cursor), `0x743877` (182 B, load UI resource).
  - Tiny leaves (inlineable or forwarded): `0x2144da` (43 B, rect equality), `0x20dd4a` (37 B, `ScopedRef::AcquireUIServiceManagerRef`, ours), `0x1cbb62` (37 B, query `cITSCommonSystem`).
  - Lane 2/3 intra-class/indicator callees (forwarded until those lanes land): `0x5b7ecf`/`0x5ba780` (cost indicator ctor/init), `0x5b7f14`/`0x5ba8f4` (dimensions indicator ctor/init), `0x5bc98d`/`0x5ba6ed` (cost indicator show/hide), `0x5bbcdd`/`0x5bbd93` (floating cost add), `0x5bd298`/`0x5bd3c4` (tick cost/dimensions indicators), plus Lane 2/3 own vtable slots.

### Lane TS-WIN-2 & TS-WIN-3 (completed in lane 261219ao)
- **Implementation**: `src/ui/cTSWinSceneGraphSlots.size.cpp` (all remaining `cTSWinSceneGraph` slots & internal picking/indicator helpers, standalone-shape `cTSSceneCostIndicator` & `cTSSceneDimensionsIndicator`, `FindTileObjectAtPoint` `0x5bb46c`, `LoadAcceleratorResource` `0x74376f`, `UIMakeMoneyString` `0x743c47`, `SetSimoleonCurrencySymbol` `0x743483`) and `src/sg/SGUtilitiesMesh.cpp` (`nGZSceneGraph::MakeSegmentBoxMesh` `0xaefdf0`).
- **Closure**: 0 `original_calls` and 0 `shape.py --no-cache` findings across `cTSWinSceneGraph.{h,size.cpp}` and `cTSWinSceneGraphSlots.size.cpp` (`scenegraph` 535/535 files clean). Tests in `tests/ui_win_scene_graph.cpp`, `tests/ui_win_scene_graph_slots.cpp`, and `tests/sg_utilities_mesh.cpp`.
