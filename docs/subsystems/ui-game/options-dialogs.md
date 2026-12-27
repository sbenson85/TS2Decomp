# ui-game: the options panels' song list and custom playlist dialogs

Part of the ui-game notes (`docs/subsystems/ui-game.md`: the list of pages and of the sections on them).
Read when working on the sound options panel, its song list, or the dialogs for the player's own stations.

## Sound options: song list and custom playlist dialogs (lane 261224zh, 2026-12-24)
What the sound options panel (`cTSWinProcOptionsPanelSound`) shows and opens. Real classes with the compiler's vtables;
every slot, constructor, destructor, creator and helper is done, `original_calls: []`, and the panel with everything it
reaches here has no reference to the original image left.

| Class | Size | Vtables | Script |
| --- | --- | --- | --- |
| `cTSWinProcSongTrack` | `0x78` | `0xdfc174` (40 slots), `0xdfc218` (+8), `0xdfc248` (+0xc) | the owner's window `0x0cc3ba9b` |
| `cTSWinProcTrackItem` | `0x98` | `0xdfc298`, `0xdfc300` (+8) | rows `0x49060f04`; without a check box `0x49060f07` |
| `cTSWinProcCustomPlaylistDialog` | `0x7c` | `0xdfc364`, `0xdfc3d4` (+8), `0xdfc3e4` (+0xc) | `0x0bb40025` |
| `cTSWinProcEditCustomPlaylistDialog` | `0x118` | `0xdf2cac`, `0xdf2d1c` (+8), `0xdf2d2c` (+0xc) | `0x0bb40024` |
| `cTSWinProcEditCustomPlaylistDialog::cTSTrackEntry` | `0x18` | `0xdf2c9c` | |

- **`cTSWinProcSongTrack`** lists the songs of one station (`SetStation` `0x77a22a`) in a page of rows that a scroll bar
  turns. The song that can be heard is the active one; `cTSTrackInfo` (`0x40` B) is a song as the list keeps it.
- **A row's buttons** (`cTSWinProcTrackItem::OnButtonClick` `0x77af37`): the check box turns the song on or off with the
  music manager (slot 17) and posts `0x2cc4761f` to the row's parent; play and stop *send* `0x6ced9114` (the song's id in
  two halves) and `0x0d12745b` (the sound) to the window that is the parent's user data, the panel or the edit dialog;
  the name selects the row. The sound manager's slot 41 says whether a sound can be heard.
- **`cTSWinProcCustomPlaylistDialog`** lists the player's own stations (music manager slot 21, its slot 5), and makes,
  edits and deletes them; deleting asks first (`ShowDialog`, string table `0xbb41` entries `0x44` and `0x45`, group
  `0x7fa7dc7c`; the answer `0x53018147` is no).
- **`cTSWinProcEditCustomPlaylistDialog`** has a button for each station with songs, cloned from the script's one, that
  station's songs, and the playlist with its name. Songs are added until there are more than 100 (so 101 fit). Accept
  is off for an empty name, so the name `Save` falls back to is not reached in play.
- **`CloneControl`** (`0x742402`) makes a button through the COM and copies looks, texts, tooltip and sounds; the station
  buttons of the panel and of the edit dialog are its clones.
- **Course of both dialogs:** `LoadWindow` builds the window, `Show` runs it modally; the caller holds the control set
  between the two. `PlaylistDialogParts` holds what they share.
- **ORIGINAL-BUG:** `0x77a3c1` answers its own iid with the object, not the +8 face (nobody asks); `0x77b4bf` takes the
  playlist from the list before `RemovePlaylist` looks for its name, and never frees the entry; `0x719640` lets go of the
  wrong scroll button, so the pressed one stays down.
- **Folded slots (overridden, never hooked):** `0x62bb67`, `0x62b2ea`, `0x77a218` of the song list and `0x6eef25` of the
  playlist dialog, besides the row's (`src/ui/cTSWinProcTrackItem.h`).
- **STL, not reimplemented:** `0x606841`, `0x608624`, `0x64df8c`, `0x746211`, `0x74623c`, `0x7463f3`, `0x77ab64`.
- **Services** (first and second id): music `0x4bb90be0`/`0xabb90bdb`, sound `0xcba95d2d`/`0x4ba8123a`, settings
  `0x0ac1887e`/`0x4bb0d269`.
- **Fixture:** `tests/ui_playlist_dialogs_fx.h` adds stations, playlists, the sound, music and settings services, full
  buttons, text boxes and scroll bars to the world and the three routes of `tests/ui_vacation_dialogs_fx.h`.

| Member | Type | Allocated | Emptied / freed | Allocator |
| --- | --- | --- | --- | --- |
| song list `mTracks`, `mCells` | `std::vector` | `SetStation`, `AddTrack`; `OnGenMessage5` | `ClearTracks`, `SetStation`; destructor | CRT `new` |
| edit `mTracks` | `std::vector<cRZAutoRefCount<cTSTrackEntry>>` | `FillFromPlaylist`, `AddActiveTrack` | the same, row buttons; destructor | CRT `new` |
| edit `mStations` | `std::unordered_map<uint32_t, uint64_t>` | constructor (head, buckets), `MakeStationButtons` | `MakeStationButtons`; destructor | CRT `new` |
