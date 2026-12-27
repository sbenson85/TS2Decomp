#pragma once
// System animation track dump (0x26ef60) and trace-name filter setter (0x273590), alongside AnimTrackRecords.h
// (lane 261213w). RVAs are 1.18.0.187.
#include "game/owned.h"
#include "rz/cRZString.h"

#include <cstdint>
#include <vector>

// Trace-name list (0x10d8ca0) and ready/filter flag (0xff8ba8) shared with AnimTrackRecords.
TS2_OWNED_STATIC(uint8_t, ff8ba8);
TS2_OWNED_STATIC(std::vector<cRZString>, 10d8ca0);

namespace nTSSG {

// 0x273590 (__cdecl): clears the trace-name list (each entry through its virtual destructor), sets the trace-ready
// flag (0xff8ba8) to `ready`, and when `list` is non-null replaces the list with `list`'s comma-separated trimmed
// pieces.
__declspec(noinline) void __cdecl SetTraceNames(const char *list, uint8_t ready);

// 0x26ef60 (__cdecl): sets the dump-name filter from `names`, then walks every choreography queue on the scene-graph
// system's animation manager whose owner node's tag matches `DumpNameMatches` and records each active request into the
// 401st track record slot (index 400) via `RecordAnimationTrack`.
__declspec(noinline) void __cdecl DumpSystemTracks(const char *names);

} // namespace nTSSG
