#pragma once
// The undo record of decks, foundations, pools and stages built and removed. RVAs are 1.18.0.187.
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "ts/cTSUserToolUndoable.h"
#include "world/cWorldDB.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include <vector>

// cTSUserToolUndoableDeckFoundation (vtables 0xdec07c +0, 25 slots, and 0xdec0e4 +4; 0x60 bytes). The record itself holds
// which quarters of tiles have a deck; the walls, floors, supports and levelled ground that go with them are records of
// their own among its children (world/DeckFoundationHelpers.h).
class cTSUserToolUndoableDeckFoundation : public cTSUserToolUndoable {
public:
    static constexpr uint32_t kClassId = 0x6c1677a5;
    static constexpr uint32_t kVTable = 0xdec07c;
    static constexpr uint32_t kMessageVTable = 0xdec0e4;

    // 0x6bc765 (ret 8): by level, then x, then y, then the segments.
    struct TileLess {
        bool operator()(const nTSWorld::WorldTile &a, const nTSWorld::WorldTile &b) const;
    };
    using TileSet = std::set<nTSWorld::WorldTile, TileLess, GZServiceAllocator<nTSWorld::WorldTile>>;

    // One quarter of a tile that got another deck.
    struct Change {
        nTSWorld::WorldTile mQuarter; // +0x00: with one segment
        uint32_t mDeckId;             // +0x10: the one it has when the record is turned round
    };

    cTSUserToolUndoableDeckFoundation();           // 0x6bc6dc
    ~cTSUserToolUndoableDeckFoundation() override; // 0x6bc745 (deleting 0x6bc791)

    static cIGZUnknown *__cdecl Create(); // 0x6bc864: the COM director's factory: new, uncounted

    // The price is for the deck as a whole: what its parts cost is not added.
    uint32_t Do() override;          // 5: 0x6bc7b0
    int32_t GetTotalCost() override; // 13: folded 0x1ad030
    uint32_t UndoSelf() override;    // 21: 0x6bc8e3
    uint32_t RedoSelf() override;    // 22: 0x6bc8e3, the same function: each turns the changes round
    uint32_t CommitSelf() override;  // 23: 0x6bc8eb: takes them back and forgets them

    // ---- for the tools ----

    // 0x6bc902 (ret 8): the tile's segments get the deck (0xffffffff: none) for a quarter of its price each, less what the
    // one there is still worth.
    void SetDeckFoundation(const nTSWorld::WorldTile *tile, const uint32_t *deckId);
    // 0x6bc89c (ret 4): the quarters that were changed. `out` may be null.
    void AddTilesTo(TileSet *out) const;

    // ---- the steps of those ----

    // 0x6bc7c0 (ret 8; the original is a member that does not use its this): 0 for a deck the catalogue does not have.
    static int32_t __stdcall PriceOf(const uint32_t *deckId, bool resale);
    void ReverseAll();            // 0x6bca1a
    void Reverse(Change *change); // 0x6bca4d (ret 4)

    std::vector<Change> mChanges; // +0x54
};
static_assert(sizeof(cTSUserToolUndoableDeckFoundation::Change) == 0x14, "Change size");
static_assert(offsetof(cTSUserToolUndoableDeckFoundation, mChanges) == 0x54, "mChanges offset");
static_assert(sizeof(cTSUserToolUndoableDeckFoundation) == 0x60, "cTSUserToolUndoableDeckFoundation size");
