# ui-game: first hub classes, small services and shape cleanups

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on one of the classes named in a heading, or when a note cites one of these lanes.

## U1a status (lane 261219at, 2026-12-19)

Done as real C++: `cTSUIPropertyTable`, `cTSWinProcBaseUIDialog`, `cTSWinProcBaseObjectDialog`, `cTSWinProcUCPSubPanel`,
`cTSUCPState` (plus the RTTI-only intermediate `cTSWinProcBaseDialog`), fixture F1 in `tests/ui_world_fx.h`, tests in
`tests/ui_game_hub_bases.cpp`. `cTSMainToolbar` now builds the real `cTSUCPState`. Open for U1b: `cTSWinProcGrid`,
`cTSWinProcPopup`, `cTSWinProcCustomerPopup`. Residual: 2 shape.py ptrword findings from `ServiceCallWithHeld`'s
`uint32_t` parameters (src/rz/MiscHelpersA.*).

## `ParseFontStyleDefinition` & `GetCachedFontSysService` (lane 261221z, 2026-12-21)

Reimplemented `GetCachedFontSysService` (`0x9c59ad`, 44 B) and `ParseFontStyleDefinition` (`0xb824b0`, 5,533 B) in
`src/ui/cTSUIServiceManager.size.cpp` (declared in `src/ui/cTSUIServiceManager.h`, hooked in
`src/hook/tables/cTSUIServiceManager.cpp`). Deleted the duplicate unhooked `GetCachedFontSys()` copy in
`src/ui/cTSWinAnimationRecorder.size.cpp` and switched `cTSWinAnimationRecorder::Activate` to call
`GetCachedFontSysService()`. Switched `cTSUIServiceManager::AddFontStyleEntry` (`0x73fafc`) off
`OriginalFunction<..., 0xb824b0>()` to call `ParseFontStyleDefinition(...)` directly, removing `#include "game/original.h"`
and bringing `src/ui/cTSUIServiceManager.size.cpp` and `src/ui/cTSWinAnimationRecorder.size.cpp` to **0 `shape.py`
findings** (1,693 lines) and **0 `auditlint.py --diff main --fail` findings**. Removed the game-side `CodePatch` on
`0xb824b0` in `tests/ts_ui_service_manager_setup.cpp` so `UIServiceMgr_FontAliasesAndStyle` and
`UIServiceMgr_LoadFontStyles` run our real parser on both sides, and added `tests/ui_parse_font_style.cpp`
(`FontStyle_GetCachedFontSys`, `FontStyle_ParseKeywordsAndEdges`, `FontStyle_Randomized` 200 seeds, with
`AllocationCounter` checked in `RunOne` and owned-static accessors `GlobalFrameworkFace()`,
`cTSWinAnimationRecorder::CachedFontSys()`, and `CachedServiceObjectB()`). Moved `TS2_OWNED_STATIC(void *, 10f51b0);`
from `src/rz/MiscHelpersB.size.cpp` to `src/rz/MiscHelpersB.h` (already defined in `standalone/owned_statics.cpp`).
Selective line coverage (`build/cov_261221z.log`): 418 lines with code, 6 missed (only the 6 `Adapters::*` forwarder
lines). Mutants (`build/m261221z_rev2.log`, plan rev 2): 42 mutants, 41 killed, 1 equivalent (`ParseFontStyle_eqpos_ge0`).

## `cTSTutorialParser` and `cTSAlbumLoader` (lane 261221aq, 2026-12-21)

Implemented two Layer 1 standalone-shape classes with real compiler-generated vtables, `original_calls: []`,
`0` `shape.py` findings, and `0` `auditlint.py --diff main --fail` findings:

- **`cTSTutorialParser`** (`src/ui/cTSTutorialParser.{h,cpp}`, `src/hook/tables/cTSTutorialParser.cpp`,
  `db/status/cTSTutorialParser.jsonl`): `0x1d0` B across `0xe01d54`+0, `0xe01d84`+448, `0xe01d94`+456
  (deriving from `nGZCommandParser::cBaseParser`), plus `cTSTutorialEpisodeInfo` (`0xa4` B, `0xe032d4`+0,
  `0xe032f0`+8) and all 10 `gzcmd::cCommandT`-derived tutorial commands registered by `Initialise`
  (`0x7c9b64 -> 0x7c9b6c`). Hooking constructor `0x7c93b0` puts all 27 tracked RVAs in effect (`slotaudit`:
  0 unaccounted).
- **`cTSAlbumLoader`** (`src/ui/cTSAlbumLoader.{h,cpp}`, `src/hook/tables/cTSAlbumLoader.cpp`,
  `db/status/cTSAlbumLoader.jsonl`): `0x2c` B across all 6 `cIGZExpat*Handler` faces (`0xdf8ab8`+0 ..
  `0xdf8b44`+20), plus `cTSAlbumEntryLoader` (`0x40` B), `Load` (`0x760b1d`),
  `nTSUI::cAlbumManager::LoadAlbumById` (`0x60aaac`), and `nTSUI::FormatAlbumFilename` (`0x60a674`).
  Hooking constructor `0x760001` plus both non-deleting destructors (`0x760163`, `0x7600ce`, breaking the
  dtor/deleting-dtor vtable cycles) along with `0x760b1d`, `0x60aaac`, and `0x60a674` puts all 17 tracked
  RVAs in effect cleanly (`6` hooked, `11` `in_effect: "callers"` with trap
  `Hooks.cTSAlbumLoader_Construct=1&Hooks.cTSAlbumLoader_Destruct=1`).
  Note: `+8` is `cIGZExpatDefaultHandler::Default` (`0x7602e8`, `ret 8`), not `Comment`; and
  `nTSUI::cIAlbum::KeywordList` uses `GZServiceAllocator<cRZAutoRefCount<cRZString>>` (verified from
  `0x217dd1` using `0x10c95d4`). Folded `shared_vf_*` bodies are not hooked.

Selective line coverage (`build/cov_261221aq.log`): `cTSTutorialParser.cpp` 192 lines with code, 4 missed
(3 adapter forwarder lines, 1 OOM throw); `cTSAlbumLoader.cpp` 235 lines with code, 7 missed (all adapter
forwarder lines — 100% non-adapter line coverage). Tests live in `tests/ui_tutorial_parser_album_loader.cpp`
(including `REGISTER_VT_PAIRS` for all 17 faces).

## `cTSUICollegeSupport` and `cTSTutorialManager` (lane 261225v, 2026-12-25)

Two services of the UI service manager, whole classes in `src/ui/cTSUICollegeSupport.*` and `src/ui/cTSTutorialManager.*`; their factories
(`0x722549`, `0x7232a2`) are the only hooks.

- **`cTSUICollegeSupport`** (0x1c bytes): the college majors by id (1 to 11) and by GUID. Nothing is read before the first question, and again at each
  question while there is none. Majors and courses are data objects of the object module, told apart by attribute `0x3b` (`0x61` a major, `0x20` a
  course); a course's constants `0x1056` hold in number 2 a bit per major. The later of two majors with one id or GUID wins.
- **`cTSTutorialManager`** (0xa8 bytes): the episodes, the arrow, the text panel and what a tutorial's trees do to windows (UI Text primitives).
  - *Episodes* come from `EpisodeDefinitions.txt` (application option `0x0cd9e045`) through `cTSTutorialParser`. The parser keeps its episodes from file to
    file, and the manager takes all of them after each, so with two files the first one's would be listed twice.
  - *State* of an episode (its slots 3 and 13): 0 not started, 2 complete, 4 locked (one before it is not complete). It is global `0x1a` of the simulator
    saved in the lot `<neighbourhood>_<lot>`; the lot `CAS!` has none, there it is whether the tutorial neighbourhood has exactly one family with an id
    from 1 to `0x7cff` (negative ones count too) not called "Sims".
  - *Start* sends the lot request `0x2bea2063` with "neighbourhood;lot"; the neighbourhood left is kept for the options panel (slot 19).
  - *Arrow*: above and to the right of the window, to the left within `0x40` of the screen's right edge, below within `0x40` of its top (unsigned compares).
    It is a parabola of 25 pixels in 1.3 seconds, moved at each tick.
  - *Listeners*: `cTSEdithWinEventListener` hangs on the window a button notifies and turns the press into message `0x8d86bf62` (object id, tree id), which
    the manager answers by calling the tree.
  - `// ORIGINAL-BUG:` `0x723807` leaves the wait cursor on when there are no episodes.
- **Interface:** `src/ui/cITSTutorialManager.h` is the settled one. The generated view's names for slots 8 to 12 are first guesses ("visible" and
  "enabled" the wrong way round; `FocusWindow` presses a button).
- **Tests:** `tests/ui_college_support.cpp`; `tests/ui_tutorial_manager.cpp` with its world in `ui_tutorial_manager_fixture.h`. One scenario is played on an
  object of each side's factory and the logs are compared. The dialogs and the parser are real, only their windows and files are stood in for.

## `AcquireAudioMusicManager` (`0x2365be`) & UI/tool shape cleanup (lane 261221au, 2026-12-21)

- Implemented and hooked `AcquireAudioMusicManager` (`0x2365be`, 37 B, `original_calls: []`,
  `cIGZFrameWork::GetSystemService(0x4bb90be0, 0xabb90bdb, &holder->mObject)`) in `src/rz/ServiceGetters.{h,cpp}` and
  `src/hook/tables/ServiceGetters.cpp`, with `ServiceGetter_2365be` in `tests/service_getters.cpp`. Switched all 6
  `OriginalFunction` call sites (`cTSWinProcOptionsPanel`, `cTSWinProcOptionsPanelCredits`,
  `cTSWinProcOptionsPanelSound`) and cleared `0x2365be` from their `db/status/*.jsonl` `original_calls` and test
  stand-ins (`shape::StandIn`).
- Drove `tools/shape.py` to **0 findings** across all 4 target files:
  - `src/ts/cTSNHoodUserToolBase.cpp` (3 -> 0): renamed `cITSMainToolbar::Flag128` / `mFlag128` (`0x61fc17`,
    `+0x128`, set by message `0xdf` at `0x61d002`) to `IsLotTerrainEditEnabled` /
    `mLotTerrainEditEnabled` across `src/ui/cTSMainToolbar.{h,size.cpp,Slots.size.cpp}`,
    `src/ts/cTSNHoodUserToolBase.cpp`, and implementing test fakes.
  - `src/ui/cTSUINotificationQueue.h` (1 -> 0): removed `mPad32 = 0` placeholder (preserving exact `+0x34` alignment
    and `0xa0` size asserts).
  - `src/ui/cTSToolTipManager.size.cpp` (1 -> 0) and `src/ui/cTSWinProcOptionsPanel.size.cpp` `LoadUIScript` `ptrword`:
    added unambiguous `LoadUIScriptForObject` inline wrapper in `src/gz/LoadUIScript.h`.
  - `src/ui/cTSWinProcOptionsPanel.size.cpp` (12 -> 0): removed `VTableOf` and all raw vtable-index helper free
    functions; switched to `cITSMainToolbar::UCPState` / `MarkModified` / `HelpText` / `ShowDialog`, `cITSUCPState`,
    `ifaces::cITSNeighborhoodInfo::MatchesName`, `ifaces::cITSLotInfo::GetLotNumber`, direct `cITSFamily *` pointer
    comparison, and local `padslots::PadAfter` typed views for `cITSGameStateController` slots 24/25
    (`HasPendingSaveTransition`, `CanResetNeighborhood`), `cITSTutorialManager` slot 19 (`GetPendingQuitObject`),
    `cITSUIDialogManager` slot 20 (`CreateModalProgressDialog`), and `cTSWinProcModalProgressDialog` slot 4
    (`ShowModal`). Also fixed `cTSWinProcOptionsPanel::OnButtonClick` (`kBtnSave`) and `FakeToolbar` in
    `tests/ui_win_proc_options_c.cpp` to match the real disassembly (`0x64a445..0x64a45e`):
    `toolbar->ShowDialog(&prompt, toolbar->HelpText(), 3, 0, 0)` (slot 45 takes 0 args, slot 82 takes 5 args). Also
    fixed the matching slots 45/82 call shape bug in `cTSWinProcOptionsPanelPerformance::ApplyChanges`
    (`0x64b472..0x64b488`) and its local override in `tests/ui_win_proc_options_c.cpp`.
    Coordinator-approved 1-line rename in `standalone/lot_geometry_standins.h:567` (`IsLotTerrainEditEnabled`).

## Lane 261222b: `cTSWinPieMenu.size.cpp` shape cleanup (7 -> 0 `shape.py` findings; 2026-12-22)

Eliminated all 7 `shape.py` findings in `src/ui/cTSWinPieMenu.size.cpp` (0 findings remaining, exact ABI preserved):
- 4 `gameaddr`: declared `TS2_OWNED_STATIC(uint32_t, ...)` with named accessors in `src/ui/cTSWinPieMenu.h` (and
  PE-verified `.data`-tail zero-fill definitions in `standalone/owned_statics.cpp`) for the 5 uninitialised `.data`
  globals (`10de530`, `10de534`, `10dc100`, `10dc104`, `10dc108`; initialised by `StaticInit.cpp` slots 388–389 and
  `StaticInitValues.cpp` slots 320–322).
- 2 `slot`: replaced `RawSlot<32, uint8_t>` and `RawSlot<79, bool>` in `OnTick` with `padslots::PadAfter` typed views
  (`PersonPieMenuView::GetUnidentified492Bit1` for `cITSPerson` slot 32 / `0x51c160`, and
  `EdithObjectModulePieMenuView::UnidentifiedSlot79` for `cEdithObjectModule::vf79` / `0x428760`, traced receiver
  `cIEdithObjectModule` at site `0x5c83a5`), matching the `cTSPersonSlice11.cpp` precedent while `standalone/` stubs
  still override `vf32_cITSPerson` / `vf79_GscObjectTable`.
- 1 `ptrword`: added typed inline wrapper `cIGZUILegacyScriptService::PushNewScript(cIGZUnknown *)` in
  `src/gz/cGZUIScriptService.h` and called `legacySvc->PushNewScript(static_cast<cGZWin *>(this))`. **Deferred boundary
  debt:** the inline wrapper still performs 1 `std::bit_cast<uint32_t>` conversion into the underlying raw `uint32_t`
  virtual slot (untouched here because `cGZUIScriptService.size.cpp` / `LoadUIScript.cpp` were outside lane scope).

## Lane 261222c: UI shape cleanup (291 -> 0 `shape.py` findings; 2026-12-22)

Eliminated all 291 `shape.py` findings across four UI implementation files (0 findings across all 8 `.h`/`.cpp` files,
exact ABI preserved, zero edits to `standalone/` or `src/hook/tables/`):
- `src/ui/cTSWinProcGraphicsOptionsDialog.size.cpp` (4 -> 0): replaced `ReleaseObject` free helper with direct
  `cIGZUnknown::Release()` in the destructor; switched `cIGZUIDefaults *` to
  `static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB())` (`src/gz/cGZWinCtrlMgr.h`, slot 5 `GetFont` returning
  `cIGZUnknown *`, removing both `reinterpret_cast` pointer-word casts); viewed returned fonts via `As<cIGZFont>(...)`
  (`src/game/vtable.h`); named `kWhiteChannel = 0xff` for `ConvertRGBToNative`.
- `src/ui/cTSWinProcTutorialProgressDialog.size.cpp` (4 -> 0): replaced `ReleaseObject` free helper with direct
  `cIGZUnknown::Release()` in the destructor; replaced `LoadUIScript(..., reinterpret_cast<uint32_t>(mainWin), ...)`
  with `LoadUIScriptForObject`; switched both `GetFont` calls to `cIGZWinCtrlMgr::GetFont` with `As<cIGZFont>(...)`.
- `src/ui/cTSWinProcVacationCollection.{h,cpp}` (159 -> 0): replaced `cIObjTableSelectView` (39 pads) with real
  `ifaces::GscObjectTable::GetSelectedPerson()` (`ifaces/GscObjectTable.h`, slot 39) wrapped in `As<cIGZUnknown>(...)`;
  replaced manual `Pad*` virtuals in `cIPersonMementoView` (slot 168, unverified in `db/methods/`, viewed via
  `As<cIPersonMementoView>(...)`) and `cIProgressBarView` (slots 3–4, 6–12, 14) with `padslots::PadAfter<...>`;
  extracted `TokenizeRZString`'s body into typed helper `TokenizeString(const cRZString &, ...)` called directly by
  `UpdateLabels` and moved the `__fastcall` hook ABI forwarder into `namespace TokenizeRZStringAdapters` (exposed via
  `using` so read-only `src/hook/tables/cTSWinProcVacationCollection.cpp` stays untouched; follow-up: move onto
  `cRZString` and update the hook table).
- `src/ui/cScreenGrabber.size.cpp` (124 -> 0, plus `LayerState::mPad0` flagged by `shape.py --lines`): replaced manual
  `Pad*` virtuals in `ViewerRenderView` (slots 94, 123, 128–131, 139) and all 213 manual `UnusedN()` virtuals across
  all 12 remaining local view structs (`UIServiceSub2View`, `UIServiceSub2HolderView`, `UIServicePathProviderView`,
  `SettingsServiceView`, `PostEffectsTextureView`, `RenderTargetProviderView`, `CaptureSurfaceView`,
  `ImageSurfaceView`, `ImageManipView`, `SceneSub23View`, `SceneViewerHolderView`, `StateServiceView`) with
  `padslots::PadAfter<...>` chains (using local `NoSlots` for non-`cIGZUnknown` bases, exact slot indices preserved);
  typed `CaptureSurfaceDescView::CreateDescriptor`'s `fmt` parameter as `nGZGraphic4::cIPixelFormat *`; replaced
  `PixelFormatsMgrView` with `nGZGraphic4::cIPixelFormatsManager` (`src/gz/cIPixelFormatsManager.h`); renamed
  `LayerState::mPad0` to `mUnidentified0` with an expanded `// UNKNOWN:` comment noting no other reader/writer of
  `LayerState` exists in `src/` and cross-referencing `cViewerRefEntry::mType` (`src/sg/cViewerRefNodeImpl.h`).
- `tests/ui_screen_grabber.cpp`: tightened fake logging for `tex.GetTarget(index)`, `capSurf.CreateDesc(w, h, levels)`,
  and `imgManip.SaveBitmap(path, flags)` to verify exact ABI arguments against the original binary.
- Verified: `difftest.ps1 -Filter "ui_screen_grabber,ui_win_proc_u10a,ui_win_proc_u9b"` 24/24 pass;
  `coverage_lines.py --selective` (`build/cov_261222c.log`) — selective run, 100% refactored lines hit (the 1 missed
  line in `cTSWinProcTutorialProgressDialog::Show` is line 176 `~ScopedWinMgr() { holder.ReleaseObject(); }`, hidden by
  default as a destructor range and not a lane-changed line); `mutate.py` (`build/m261222c_p2_final.log`, plan rev 2)
  34/34 killed, 0 survived, 0 invalid.

### Lane 261222f: UI shape cleanup + `0x6ecdb8` sort comparator (6 files -> 0 `shape.py`, 0 `UnusedN()`)
- `src/ui/cTSUIWinListBox.{h,cpp}`, `src/hook/tables/cTSUIWinListBox.cpp`, `db/status/cTSUIWinListBox.jsonl`:
  implemented, hooked, differentially tested, and verified **`0x6ecdb8` (`cTSWinSimListBox::CompareNeighborsByName`,
  190 B `__cdecl`, `original_calls: []`)**; replaced `GameAddress<void>(0x6ecdb8)` in `cTSWinSimListBox::Init` with
  `&cTSWinSimListBox::CompareNeighborsByName` (removed `game/game.h` include, added `ifaces/cITSGlobals.h`,
  `ifaces/cITSNeighbor.h`, `ifaces/cITSNeighborManager.h`). Renamed `mUnknown2c..38` to `mUnidentified2c..38` with
  `// UNKNOWN:` evidence comments (layout asserts preserved). Recorded tentative Ghidra annotation for `0x6ecdb8`.
- `src/ui/cTSWinProcOptionsPanelCredits.h`: replaced all 29 `vfN_cIGZWWWSystem` / `vfN_cIGZWinHTML` placeholders with
  `padslots::PadAfter<...>` chains (`src/gz/PadSlots.h`), preserving every slot index (0–14 and 0–34).
- `src/ui/cTSUICollectionsSupport.{h,size.cpp}`: replaced all `Unused*` virtuals across `cITSCollectionBinInfo`,
  `cITSCollectionFragment`, `cITSProductNameProvider`, `cITSProductBase`, `cITSProductObjectDef`,
  `cITSProductObjectView`, and `cITSProductPatternView` with `padslots::PadAfter<...>` chains (using
  `ui_collections_detail::NoSlots` for non-`cIGZUnknown` bases; dropped matching `Unused*` overrides in
  `tests/ui_collections_support.cpp`). Cleared all 4 `ptrword` findings via `As<ifaces::cITSPersistSystem>` for
  `GetSegmentPath` (line 474) and a local typed `cITSPersistOpenSegmentView` (`padslots::PadAfter<cIGZUnknown, 18>`,
  slot 21) for `OpenSegmentFromValues` (line 328). Switched cross-face casts to `As<T>`.
- `src/ui/cTSUIPhoneBookEntryNeighbor.{h,size.cpp}`: renamed `mFlag8C..8F` and `{Get,Set}Flag8C..8F` to
  `mUnidentified8C..8F` / `{Get,Set}Unidentified8C..8F` with `// UNKNOWN:` evidence comments (updated
  `tests/ui_u10c.cpp`; kept `cTSUIPhoneBookEntryNeighborAdapters::{Get,Set}Flag8*` names to match out-of-scope
  `src/hook/tables/cTSUIPhoneBookEntryNeighbor.cpp`).
- Verified: `difftest.ps1` 26/26 pass (17 cases in `cTSWinSimListBox_CompareNeighborsByName`, including
  `AllocationCounter::Blocks() == 0` and exact `AddSortCriterion` function-pointer check in `cTSWinSimListBox_Init`);
  `coverage_lines.py --selective` (`build/cov_261222f.log`) 100% covered on `0x6ecdb8` and
  `cTSUICollectionsSupport.size.cpp` (435/435), real methods 100% on Credits and PhoneBookEntryNeighbor;
  `mutate.py` 40/40 unique mutants killed (`build/m261222f_run.log` 35/40 killed + `build/m261222f_retry.log` 5/5
  killed after tightening `FakeGetSegmentPath` non-null arg log and `phone.adapter.set8{C..F}` checks).

### Lane 261222g: UI interface header & `cGZSndEa` shape cleanup (7 target files + `cGZSndEa.h` -> 0 `shape.py`, 0 `vfN_*`)
- Replaced all 203 `vfN_*` placeholder virtuals across 6 UI interface headers with `padslots::PadAfter` chains
  (`src/gz/PadSlots.h`), preserving every real method's exact vtable slot index and signature (verified
  programmatically against inline slot comments and `tests/legacy_win_faces.h` with 0 mismatches):
  - `src/ui/cIGZWinGrid.h`: 87 -> 0 (121 slots, 0..120)
  - `src/ui/cIGZWinFileBrowser.h`: 54 -> 0 (108 slots, 0..107)
  - `src/ui/cIGZUIDefaults.h`: 32 -> 0 (39 slots, 0..38)
  - `src/ui/cIGZWinButton.h`: 21 -> 0 (47 slots, 0..46)
  - `src/ui/cIGZLegacyImage.h`: 6 -> 0 (13 slots, 0..12; removed obsolete `vf3..vf8_cIGZLegacyImage` overrides in
    `tests/gz_win_bmp.cpp`, `tests/gz_win_folders.cpp`, `tests/ui_gz_win_folder_row.cpp`, and
    `tests/ui_gz_win_pie_menu.cpp`)
  - `src/ui/cIGZWinTextTicker.h`: 3 -> 0 (13 slots, 0..12)
- `src/gz/cGZSndEa.{h,size.cpp}`: cleared all 4 findings (`3 -> 0` in `cGZSndEa.size.cpp`, `1 -> 0` `vtstore` in
  `cGZSndEa.h`) following `cHitChannel`'s typed-view pattern: moved `SubobjectOrNull` to private member
  `cGZSndEa::SubobjectAt`, replaced `VirtualCall<..., 1>` with `As<cIGZSnd>(this)->AddRef()`, replaced
  `VirtualCall<..., 37>(self, 1)` with `delete reinterpret_cast<cGZSndEaDeleteView *>(this)` (where
  `cGZSndEaDeleteView : public cIGZSnd` puts the scalar deleting destructor at slot 37), and replaced
  `const void *mVTable; uint8_t mBases[0x10c - sizeof(void *)];` with `uint8_t mBases[0x10c];` (preserving
  `offsetof(cGZSndEa, mRefCount) == 0x10c` and keeping `cGZSndEa`'s hooked methods non-virtual for
  `src/hook/tables/cGZSndEa.cpp`). Note: no `docs/subsystems/audio.md` exists, so `cGZSndEa` is recorded here.
- Verified: `difftest.ps1` 315/315 pass across 24 files; `ts2host` build + `checkgamebase` pass;
  `coverage_lines.py --selective` on `cGZSndEa.size.cpp` 24/27 lines hit (the 3 missed are `SubobjectAt`, inlined
  into `QueryInterface` under `/O1`); `mutate.py` 10/10 killed (5 `mutgen.py` + 5 hand-written, including
  `sndea-subobject-offset <- cGZSndEa_QueryInterface`, `build/m261222g_final.log`).
