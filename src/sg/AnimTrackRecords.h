#pragma once
// The scene-graph system's record of the animation tracks it has started (lane 261126z): a ring of 400 records the
// cinematic player and the animation primitives fill (one per track, the 401st slot only reached by an explicit index),
// plus the debug reports a track makes. In the shipped game the reports go nowhere: the log calls compile to an empty
// function (0x140fe0) and no class answers the statistics service they ask for (sg/cSceneManager.cpp), so a record's
// visible effect is the record itself and the calls the object it names answers.
#include "game/owned.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cTSObject;
}
class cIGZString;

namespace nTSSG {

// One record (0x7c bytes; startupobj::RecordPoolReset zeroes the pool and StaticInitHT's slot 135 builds the strings).
// The words past the two strings are the track's arguments as the caller gave them (cIAnimatable::QueueEvent; the names
// are those of what MakeRequest, the cinematic player and DumpSystemTracks pass). Only `priority` is read back.
struct AnimTrackRecord {
    cRZString objectName;      // +0x00 the object's name, cleaned (CleanTrackObjectName)
    cRZString animName;        // +0x20 the animation's name, lower case
    uint32_t sim;              // +0x40 the tree stack element that asked (a cTSTreeStackElem; 0 without one)
    ifaces::cTSObject *object; // +0x44 the sim object the track plays on (or null)
    uint32_t startTime;        // +0x48
    uint32_t priority;         // +0x4c QueueEvent's priority: 0 for an animation, else an event's
    uint8_t played;            // +0x50 the track was attached (a missing one is reported when not)
    uint8_t forward;           // +0x51 played at a speed not below 0
    uint8_t mirrored;          // +0x52 played for the other side
    char trackType[4];         // +0x53 three letters ("int" unless the caller gives its own) and a zero
    uint32_t animType;         // +0x58 the animation spec's type (cIAnimRequest::GetAnimType; 2 from the cinematic player)
    uint8_t blends[3];         // +0x5c blended in, blended out, interruptible (cIAnimRequest's three flags)
    uint8_t ownTrackType;      // +0x5f the caller's track type was used
    // +0x60 of the animation: its valid targets, those of kind 8, 7 and 9, its header's flag bit 0, and whether a target's
    // chain matches 0, 1 and 2
    uint8_t targets[8];
    uint32_t eventKeyCount;    // +0x68 the keys in the animation's event channel
    int16_t eventCode;         // +0x6c
    uint8_t stateWasSet;       // +0x6e cIChoreoRequest::StateWasSet
    uint32_t treeFrame[3];     // +0x70 the tree frame that asked: node index, tree id, the object it runs on
};
static_assert(sizeof(AnimTrackRecord) == 0x7c);
static_assert(offsetof(AnimTrackRecord, object) == 0x44 && offsetof(AnimTrackRecord, trackType) == 0x53);
static_assert(offsetof(AnimTrackRecord, ownTrackType) == 0x5f && offsetof(AnimTrackRecord, eventKeyCount) == 0x68);
static_assert(offsetof(AnimTrackRecord, treeFrame) == 0x70);

struct AnimTrackRecords {
    static constexpr uint32_t kRecords = 0x10cca58;   // AnimTrackRecord[401]
    static constexpr uint32_t kNext = 0x10cca40;      // int32_t: the next record a track without an index takes
    static constexpr uint32_t kReady = 0xff8ba8;      // uint8_t, set by RecordPoolReset
    static constexpr uint32_t kTraceNames = 0x10d8ca0; // std::vector<cRZString>: the names the trace is limited to
    static constexpr uint32_t kDumpNames = 0x10d8c94;  // std::vector<cRZString>: the names a dump is limited to
    static constexpr int32_t kRing = 400;             // records taken in turn (the pool holds one more)
};

// 0x271b50 (__cdecl): whether any of the trace names occurs in `name` (case-insensitively, at any position; each
// entry's text read through its own slot 5). An empty `name` matches nothing, an empty entry any other name.
bool __cdecl TraceNameMatches(const char *name);

// 0x273350 (__cdecl, lane 261126ae): replaces the dump names with the comma-separated `list`'s pieces, each trimmed of
// spaces and tabs (a null `list` leaves the list empty; an empty piece is kept). The old entries are destroyed through
// their own slot 33.
void __cdecl SetDumpNames(const char *list);

// 0x271ac0 (__cdecl, lane 261126ae): TraceNameMatches over the dump names.
bool __cdecl DumpNameMatches(const char *name);

// 0x26fa70 (__cdecl, lane 261126ae): the record dump the animation primitives make for a name already playing: sets the
// dump names from `names`, then reports every ring record from the next one on (with `skipEvents`, only those whose
// priority is 0) whose object name a dump name matches (every one when `names` is null). The reports go to the empty
// debug log, so the visible effect is the dump-name list and the slot 5 calls on its entries.
void __cdecl DumpTrackRecords(const char *names, bool skipEvents);

// 0x26fc20 (__cdecl): `name` without a "user<5 characters> - " prefix (when longer than the prefix) and without an
// "_objt" suffix, given to `out` through its slot 4.
void __cdecl CleanTrackObjectName(const char *name, cIGZString *out);

// 0x26cbe0 (__cdecl, 30 stack words): records a track in record `index` (the next ring record when negative) and makes
// its debug reports. The bytes are passed as words; the record keeps their low bytes.
void __cdecl RecordAnimationTrack(const char *animName, const char *objectName, uint32_t sim,
                                  ifaces::cTSObject *object, uint32_t startTime, uint32_t priority, uint8_t played,
                                  uint8_t forward, uint8_t mirrored, const char *trackType, uint32_t animType, uint8_t blendIn,
                                  uint8_t blendOut, uint8_t interruptible, uint8_t ownTrackType, uint8_t validTargets, uint8_t targetsKind8,
                                  uint8_t targetsKind7, uint8_t targetsKind9, uint8_t headerBit0, uint8_t chain0, uint8_t chain1,
                                  uint8_t chain2, uint32_t eventKeyCount, int16_t eventCode, uint8_t stateWasSet, int32_t index,
                                  uint32_t nodeIndex, uint32_t treeId, uint32_t onObjectId);

} // namespace nTSSG

// Animation track pool (0x10cca58), next ring index (0x10cca40), and dump-name filter list (0x10d8c94).
TS2_OWNED_STATIC(int32_t, 10cca40);
TS2_OWNED_STATIC(nTSSG::AnimTrackRecord, 10cca58)[401];
TS2_OWNED_STATIC(std::vector<cRZString>, 10d8c94);
