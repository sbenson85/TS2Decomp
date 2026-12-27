#pragma once
// The undo record of awnings put up, changed and taken down. RVAs are 1.18.0.187.
#include "ts/cTSUserToolUndoable.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSUserToolUndoableAwning (vtables 0xdec10c +0, 25 slots, and 0xdec174 +4; 0x60 bytes).
class cTSUserToolUndoableAwning : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x303ab8df;
    static constexpr uint32_t kVTable = 0xdec10c;
    static constexpr uint32_t kMessageVTable = 0xdec174;

    // A tile whose awning was changed, and the awning and piece it had.
    struct Change {
        nTSWorld::WorldCell mTile;
        nTSWorld::WorldPair mBefore;
    };

    cTSUserToolUndoableAwning();                    // 0x6bccb9
    ~cTSUserToolUndoableAwning() noexcept override; // 0x6bcce3 (deleting 0x6bcd0a)

    static cIGZUnknown *__cdecl Create(); // 0x6bcde8: the COM director's factory: new, uncounted

    uint32_t Do() override;                                                // 5: 0x6bcdcd
    int32_t GetTotalCost() override { return UnidentifiedFlooredValue(); } // 13: folded 0x1ad030: its children not counted
    uint32_t UndoSelf() override;                                          // 21: 0x6bce77
    uint32_t RedoSelf() override;                                          // 22: 0x6bce77, the same function
    uint32_t CommitSelf() override; // 23: 0x6bce8f: takes the changes back and forgets them

    // 0x6bce20 (ret 4): adds the tiles changed to the list (may be null).
    void ListTiles(nTSWorld::WorldCellList *out) const;
    // 0x6bcea6 (ret 8): puts the awning on the tile, its piece not chosen yet, in place of the one there; the difference of
    // their prices is added to the record's cost.
    void SetAwning(const nTSWorld::WorldTile *tile, const uint32_t *awningId);
    // 0x6bcd29 (ret 8): the price of a tile of the awning, new or, `resale`, what is paid back for it. 0 for no awning.
    static int32_t PriceOf(const uint32_t *awningId, bool resale);
    // 0x6bcf75: every tile gets the awning it had, in the order of the changes.
    void ExchangeAwnings();
    // 0x6bcfa8 (ret 4): the tile gets the awning the change keeps, which becomes the one there was.
    static void ExchangeAwning(Change &change);
    // 0x6bcff2: has the awnings of the changed tiles drawn again and tells the game. Nothing without a change.
    void AnnounceChanges();

    std::vector<Change> mChanges; // +0x54
};
static_assert(sizeof(cTSUserToolUndoableAwning::Change) == 0x14, "Change size");
static_assert(offsetof(cTSUserToolUndoableAwning, mChanges) == 0x54, "mChanges offset");
static_assert(sizeof(cTSUserToolUndoableAwning) == 0x60, "cTSUserToolUndoableAwning size");

struct cTSUserToolUndoableAwningAdapters {
    // The original's is a member that does not use its this.
    static int32_t __fastcall PriceOf(cTSUserToolUndoableAwning *self, void *, const uint32_t *awningId, bool resale);
};
