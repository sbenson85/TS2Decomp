#pragma once
// The tool that covers walls with a pattern, and takes it off again. RVAs are 1.18.0.187.
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "ts/UserTools.h"
#include "ts/cTSUserToolUndoable.h"
#include "world/WorldStructureQueries.h" // WallSegment
#include "world/cWorldDB.h"              // WorldName

#include <cstddef>
#include <cstdint>

// The tool's sounds (.bss; the static initialisers hash their names).
TS2_OWNED_STATIC(uint32_t, 10de630); // ui_build_wallcovering_appear
TS2_OWNED_STATIC(uint32_t, 10de634); // ui_build_wallcovering_plop

// cTSUserToolWallpaper (vtable 0xde9dcc, 55 slots; 0x94 bytes). While the button is down every side of a wall that comes
// under the mouse gets the pattern, or a whole run of walls does. The record only shows the patterns in the scene; letting
// go of the button hands it to the undo manager, which puts them in the world, and starts a new one.
class cTSUserToolWallpaper : public cTSUserToolBuyBuild {
public:
    static constexpr uint32_t kClassId = 0x49876dc3;
    static constexpr uint32_t kVTable = 0xde9dcc;

    using WallSegment = worldstructure::WallSegment;

    enum Mode : int32_t {
        kCoverWall = 0,
        kStripWall = 1, // back to the pattern its kind of wall is built with
        kCoverRun = 2,  // all walls in a row that have the same pattern
        kStripRun = 3,
    };
    // What the tool window sends to slot 11 (the low word).
    enum Command : uint16_t {
        kCommandCoverWall = 1,
        kCommandStripWall = 2,
        kCommandCoverRun = 3,
        kCommandStripRun = 4,
    };

    cTSUserToolWallpaper();                    // 0x692bd1
    ~cTSUserToolWallpaper() noexcept override; // 0x692c30 (deleting 0x692c6c)

    static cIGZUnknown *__cdecl Create(); // 0x693071: the COM director's factory: new, uncounted

    // ---- cITSUserTool ----
    bool Init(uint32_t a1) override;                    // 4: 0x6930ac: a variant with the pattern's name
    bool Shutdown() override;                           // 5: 0x69326b
    void UnidentifiedSlot11(uint32_t command) override; // 11: 0x693287
    void UnidentifiedSlot12() override;                 // 12: 0x69332c: something else has changed the walls
    uint32_t UnidentifiedSlot15() override;             // 15: 0x6930a6: the class id

    // ---- cTSUserToolOneButton, cTSUserToolBuyBuild ----
    void OnActivateTool() override;                                      // 38: 0x692cac
    void OnButtonEvent(uint32_t eventType, const int32_t *pos) override; // 42: 0x693104: finds the wall under the mouse
    void OnEventUp(const int32_t *pos) override;                         // 44: 0x693191
    void OnEventMove(const int32_t *pos) override;                       // 45: 0x69324e
    void OnDeactivateTool() override;                                    // 49: 0x693049
    void UnidentifiedSlot50() override;                                  // 50: 0x692c8e

    // ---- its steps ----
    void Lay();                                // 0x6932db: does what the mode says to mWall, and shows the cost and the count
    void LayWall(const WallSegment *wall);     // 0x692cb7 (ret 4)
    void LayRun(const WallSegment *wall);      // 0x692e80 (ret 4)

private:
    void RenewRecord();
    void TakeBack();                        // what the record shows, and the cost and the count
    void OnLaid(const WallSegment *wall);   // a sound, unless the last one was for the same wall
    int32_t ChangeCount() const;

public:
    cRZAutoRefCount<cTSUserToolUndoable> mRecord; // +0x50: a cTSUserToolUndoableWallpaper
    nTSWorld::WorldName mPattern;                 // +0x54
    int32_t mMode;                                // +0x58: a Mode. Not set by the constructor
    bool mHasWall;                                // +0x5c: a wall that may be changed is under the mouse
    WallSegment mWall;                            // +0x60: that wall, from the side the mouse is on
    WallSegment mLastWall;                        // +0x78: the one that sounded last
    bool mIsPushing;                              // +0x90: the change to the walls is this tool's own
    bool mIsFence;                                // +0x91: mWall is the wall under a fence
};
static_assert(offsetof(cTSUserToolWallpaper, mRecord) == 0x50, "mRecord offset");
static_assert(offsetof(cTSUserToolWallpaper, mPattern) == 0x54, "mPattern offset");
static_assert(offsetof(cTSUserToolWallpaper, mMode) == 0x58, "mMode offset");
static_assert(offsetof(cTSUserToolWallpaper, mHasWall) == 0x5c, "mHasWall offset");
static_assert(offsetof(cTSUserToolWallpaper, mWall) == 0x60, "mWall offset");
static_assert(offsetof(cTSUserToolWallpaper, mLastWall) == 0x78, "mLastWall offset");
static_assert(offsetof(cTSUserToolWallpaper, mIsPushing) == 0x90, "mIsPushing offset");
static_assert(offsetof(cTSUserToolWallpaper, mIsFence) == 0x91, "mIsFence offset");
static_assert(sizeof(cTSUserToolWallpaper) == 0x94, "cTSUserToolWallpaper size");

// What the tool does to the lot, as free __cdecl functions. `record` is a cTSUserToolUndoableWallpaper; the last argument is
// not used.
namespace wallpaperlaying {

using nTSWorld::WorldName;
using worldstructure::WallSegment;

// 0x79c5de: the pattern the catalogue's product for this wall is built with, "blank" without one.
WorldName *__cdecl DefaultPattern(WorldName *out, const WallSegment *wall, bool isFence);

// 0x79c6ba: gives this side of the wall the pattern. False when its kind takes none, or it has that one.
bool __cdecl CoverWall(const WorldName *pattern, const WallSegment *wall, cTSUserToolUndoable *record, bool isFence,
                       uint32_t unused);
// 0x79c76b: the same for the walls in a row with it, both ways round, up to the first with another pattern than this one
// has. False when nothing changed.
bool __cdecl CoverRun(const WorldName *pattern, const WallSegment *wall, cTSUserToolUndoable *record, bool isFence,
                      uint32_t unused);

// 0x79c660 and 0x79c68d: those with the wall's default pattern.
bool __cdecl StripWall(const WallSegment *wall, cTSUserToolUndoable *record, bool isFence, uint32_t unused);
bool __cdecl StripRun(const WallSegment *wall, cTSUserToolUndoable *record, bool isFence, uint32_t unused);

} // namespace wallpaperlaying
