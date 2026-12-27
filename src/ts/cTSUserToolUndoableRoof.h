#pragma once
// The undo record of the roof tools. RVAs are 1.18.0.187.
#include "misc/ClassesRound3.h" // tRoofCorner
#include "ts/cTSUserToolUndoable.h"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace ifaces {
class cTSObject;
}
namespace nTSWorld {
struct WorldPoint;
struct WorldTile;
} // namespace nTSWorld

// cTSUserToolUndoableRoof (vtables 0xdec2dc +0, 27 slots, and 0xdec34c +4; 0x64 bytes): roofs added to the lot, or removed
// from it. What hangs from the ceiling below is moved to the new one, or sold when nothing is left to hang from.
class cTSUserToolUndoableRoof : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x2c167852;
    static constexpr uint32_t kVTable = 0xdec2dc;
    static constexpr uint32_t kMessageVTable = 0xdec34c;

    using Corner = nTSWorld::tRoofCorner;

    // Where the record's roofs are now.
    enum State : uint32_t {
        kNoChange = 0,
        kOnLot = 1,
        kOffLot = 2,
    };
    struct Roof {
        // 0x6bde45 (ret 0x1c)
        Roof(int32_t id, const Corner &corner0, const Corner &corner1, int32_t type, bool announced, float pitch,
             uint32_t unidentified2c);

        int32_t mId;              // +0x00
        Corner mCorner0;          // +0x04
        Corner mCorner1;          // +0x10
        int32_t mType;            // +0x1c
        float mPitch;             // +0x20
        bool mAnnounced;          // +0x24: the lot's other parts are told at once, not by a refresh afterwards
        uint32_t mUnidentified2c; // +0x28: nTSWorld::tRoofObject's of the same name
    };

    cTSUserToolUndoableRoof();           // 0x6bde9b
    ~cTSUserToolUndoableRoof() override; // 0x6bdec8 (deleting 0x6bdee8)

    static cIGZUnknown *__cdecl Create(); // 0x6be237: the COM director's factory: new, uncounted

    uint32_t UndoSelf() override;   // 21: 0x6be347
    uint32_t RedoSelf() override;   // 22: 0x6be347, the same function: each turns the changes round
    uint32_t CommitSelf() override; // 23: 0x6be34f: turns them round and forgets them

    // ---- for the tools ----

    // 25 (0x6be4a7, ret 0x1c): a roof between the corners, paid for by the tile. *outId is its id, -1 (and false) when there
    // can be none. One that is not announced has the lot's own pitch.
    virtual bool AddRoof(const Corner *corner0, const Corner *corner1, int32_t type, int32_t *outId, float pitch,
                         uint32_t unidentified2c, bool announced);
    // 26 (0x6be5f4, ret 8): takes the roof away and gives back what it is still worth. False when there is no such roof.
    virtual bool RemoveRoof(int32_t id, bool announced);

    // ---- the steps of those ----

    // 0x6be36a: takes the roofs away, or puts them back.
    void ReverseAll();
    // 0x6be303 (__cdecl): the price of a tile of the type; 0 when the catalogue does not have it.
    static int32_t __cdecl PriceOf(int32_t type);
    // 0x800340 (__cdecl): the catalogue's id of a type (1 to 22), -1 for others.
    static uint32_t __cdecl CatalogIdOf(int32_t type);

    // 0x6be7c3 (ret 4): brings the objects below the roof, and one tile round it, to the ceiling they have now.
    void RehangObjects(const Roof *roof);
    // 0x6bea55 (ret 4): those of one tile.
    void RehangObjectsOnTile(const nTSWorld::WorldTile *tile);
    // 0x6be26f (ret 0xc): moves the object to the height, with a record that is undone before this one's own.
    void MoveObject(ifaces::cTSObject *object, const nTSWorld::WorldPoint *position, float height);
    // 0x6bdf65 (ret 4): sells the object, likewise.
    void SellObject(ifaces::cTSObject *object);

    State mState;             // +0x54
    std::vector<Roof> mRoofs; // +0x58
};
static_assert(sizeof(cTSUserToolUndoableRoof::Roof) == 0x2c, "Roof size");
static_assert(offsetof(cTSUserToolUndoableRoof, mState) == 0x54, "mState offset");
static_assert(offsetof(cTSUserToolUndoableRoof, mRoofs) == 0x58, "mRoofs offset");
static_assert(sizeof(cTSUserToolUndoableRoof) == 0x64, "cTSUserToolUndoableRoof size");
