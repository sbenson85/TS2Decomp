// Differential tests for the undo record of decks, foundations, pools and stages
// (src/ts/cTSUserToolUndoableDeckFoundation.h, vtables 0xdec07c +0 and 0xdec0e4 +4) and for the base's MakeChildrenFree.
//
// Records are built, called through their own tables and destroyed by their own side's code. The world remembers which
// quarter of a tile has which deck and logs every change; the catalogue has a deck for some of the ids.
//
// Narrowings (docs/verification.md):
// 0x6bc7c0 narrowed: prices between 0 and 2^22: 0x6bc82f rounds down by adding 1.5 * 2^23, which is right within that
//   range alone. The catalogue's prices are some hundreds.
// 0x6bc902 narrowed: the record has its world, which 0x6bc963 does not check; Init (0x78f080) sets it before the tools see it.
// 0x6bca4d narrowed: the same at 0x6bca67.
#include "user_tool_made_fx.h"

#include "ts/cTSUserToolUndoableDeckFoundation.h"

#include <cstdint>
#include <cstring>
#include <vector>

using namespace madefx;

namespace {

using Record = cTSUserToolUndoableDeckFoundation;
using nTSWorld::WorldTile;

constexpr uint32_t kTrials = 2000;
constexpr uint32_t kNoDeck = 0xffffffff;
constexpr uint32_t kDecks = 5; // the ids 1 to 5 are in the catalogue

template <size_t FaceOffset> const void *OwnVTable()
{
    static const Record probe;
    const void *table;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}
const vtpair::Entry kPairs[] = {
    {"cTSUserToolUndoableDeckFoundation", Record::kVTable, &OwnVTable<0>},
    {"cTSUserToolUndoableDeckFoundation+4", Record::kMessageVTable, &OwnVTable<4>},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the world and the catalogue ----

constexpr int kSpan = 4, kLowest = -2, kLevels = 4;

struct DeckWorld {
    uint32_t deck[kSpan][kSpan][kLevels][4];
    Plain catalog;
    // A deck as the catalogue gives it: its own table, the table of its virtual bases, and the face with the price.
    struct Product {
        void **vt;
        const int32_t *bases;
        Plain face;
    } product[kDecks];
    int32_t price[kDecks];
    float valueScale;
    bool noCatalog;
    uint64_t changed, kept; // for RequireOccurred, over the whole test
};
DeckWorld gDecks;

uint32_t &DeckAt(const WorldTile *quarter)
{
    int index = 0;
    while (index < 4 && quarter->segments != 1 << index) ++index;
    if (index == 4 || quarter->x < 0 || quarter->x >= kSpan || quarter->y < 0 || quarter->y >= kSpan ||
        quarter->level < kLowest || quarter->level >= kLowest + kLevels) {
        Die("deck", Words(quarter, 4).c_str());
    }
    return gDecks.deck[quarter->x][quarter->y][quarter->level - kLowest][index];
}
uint32_t AnyDeck(Rng &rng) { return rng.Chance(25) ? kNoDeck : 1 + rng.Below(kDecks + 1); }

void ResetDecks(Rng &rng)
{
    static Table world = [] {
        Table table = T().worldDb;
        return table
            .On(29, [](Plain *, void *, const uint32_t *deckId, const WorldTile *quarter) -> void {
                Log("deck %d at %d %d %d/%d", int32_t(*deckId), quarter->x, quarter->y, quarter->level, quarter->segments);
                ++gDecks.changed;
                DeckAt(quarter) = *deckId;
            })
            .On(58, [](Plain *, void *, const WorldTile *quarter) -> uint32_t { return DeckAt(quarter); });
    }();
    static Table globals = [] {
        Table table = T().globals;
        return table.On(16, [](Plain *, void *) -> void * { return gDecks.noCatalog ? nullptr : &gDecks.catalog; });
    }();
    static Table simulator = [] {
        Table table = T().simulator;
        return table.On(44, [](Plain *, void *, int32_t kind, int32_t delta) -> void { Log("funds %d by %d", kind, delta); });
    }();
    static Table catalog = [] {
        Table table;
        return table
            .On(39, [](Plain *, void *, uint32_t key) -> void * {
                return key >= 1 && key <= kDecks ? &gDecks.product[key - 1] : nullptr;
            })
            .On(79, [](Plain *, void *) -> float { return gDecks.valueScale; });
    }();
    static Table face = [] {
        Table table;
        return table.On(20, [](Plain *self, void *) -> int32_t { return gDecks.price[self->index]; });
    }();
    // The face is the second of the virtual bases (ts/cITSProduct.h).
    static const int32_t bases[] = {-4, 0x7000, int32_t(offsetof(DeckWorld::Product, face)) - 4, 0x7000};
    W().worldDb.vt = world.Slots();
    W().globals.vt = globals.Slots();
    W().simulator.vt = simulator.Slots();
    Place(gDecks.catalog, catalog, "catalogue");
    for (int i = 0; i < int(kDecks); ++i) {
        gDecks.product[i].vt = nullptr;
        gDecks.product[i].bases = bases;
        Place(gDecks.product[i].face, face, "deck", i);
        gDecks.price[i] = int32_t(rng.Below(600));
    }
    gDecks.valueScale = float(rng.Below(17)) / 16.0f;
    gDecks.noCatalog = rng.Chance(5);
    for (auto &column : gDecks.deck) {
        for (auto &tile : column) {
            for (auto &level : tile) {
                for (uint32_t &quarter : level) quarter = AnyDeck(rng);
            }
        }
    }
}
void LogDecks()
{
    uint32_t hash = 0;
    for (const auto &column : gDecks.deck) {
        for (const auto &tile : column) {
            for (const auto &level : tile) {
                for (const uint32_t quarter : level) hash = hash * 31 + quarter;
            }
        }
    }
    Log("decks %08x", hash);
}

// ---- the record ----

WorldTile AnyTile(Rng &rng)
{
    // Few tiles, so that they meet; the last three bytes mean nothing.
    WorldTile tile{int32_t(rng.Below(3)), int32_t(rng.Below(2)) + 1, int32_t(rng.Below(3)) - 1, int8_t(rng.Below(16)), {}};
    if (rng.Chance(20)) tile.segments = int8_t(rng.Next());
    std::memset(tile.pad, int(rng.Below(256)), sizeof(tile.pad));
    return tile;
}
void LogRecord(Record *record)
{
    Log("record tables %d %d", HasTable(record, 0, Record::kVTable), HasTable(record, 4, Record::kMessageVTable));
    Log("base %u %d %u %s %d %08x %u %u", record->mRefCount, record->mListenForMessages, record->mState,
        Name(record->mWorldDB).c_str(), record->mFlag, Bits(record->mValueToFloor), record->mActionType, record->mSubType);
    Log("%zu changes", record->mChanges.size());
    for (const Record::Change &change : record->mChanges) {
        Log("  quarter %d %d %d/%d has %d", change.mQuarter.x, change.mQuarter.y, change.mQuarter.level,
            change.mQuarter.segments, int32_t(change.mDeckId));
    }
}

struct MadeRecord : Made<Record> {
    explicit MadeRecord(difftest::Context &ctx) : Made(ctx, 0x6bc6dc, 0x6bc745)
    {
        Get()->mWorldDB = reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb);
    }
};
Record *NewRecord(difftest::Context &ctx)
{
    void *const made = gSide ? Record::Create() : ctx.Original<void *(__cdecl *)()>(0x6bc864)();
    return static_cast<Record *>(made);
}

void SetDeck(difftest::Context &ctx, Record *record, const WorldTile *tile, const uint32_t *deckId)
{
    if (gSide) record->SetDeckFoundation(tile, deckId);
    else ctx.Original<void(__thiscall *)(void *, const WorldTile *, const uint32_t *)>(0x6bc902)(record, tile, deckId);
}
void SetSomeDecks(difftest::Context &ctx, Rng &rng, Record *record, uint32_t count)
{
    for (; count; --count) {
        const WorldTile tile = AnyTile(rng);
        const uint32_t deckId = AnyDeck(rng);
        const size_t before = record->mChanges.size();
        SetDeck(ctx, record, &tile, &deckId);
        gDecks.kept += (tile.segments & 0xf) != 0 && record->mChanges.size() == before;
    }
}
// Some decks set and removed, then the record's slots in this order.
void CompareSlots(difftest::Context &ctx, const std::vector<int> &slots)
{
    gDecks.changed = 0;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        ResetDecks(rng);
        MadeRecord record(ctx);
        SetSomeDecks(ctx, rng, record.Get(), rng.Below(5));
        for (const int slot : slots) {
            Log("slot %d answers %u", slot, record.Slot<uint32_t>(slot));
            LogRecord(record.Get());
            LogDecks();
        }
    });
    fuzz::RequireOccurred(ctx, "a deck was set", gDecks.changed, 100);
}

// Children in each of the lists, with costs of their own.
std::vector<Record *> AddChildren(difftest::Context &ctx, Rng &rng, Record *record)
{
    std::vector<Record *> children;
    for (auto *const list : {&record->mPreChildren, &record->mPostChildren, &record->mMidChildren}) {
        for (uint32_t n = rng.Below(3); n; --n) {
            Record *const child = NewRecord(ctx);
            child->mValueToFloor = rng.Quarter(-100, 800);
            list->push_back(cRZAutoRefCount<cITSUserToolUndoable>(child));
            children.push_back(child);
        }
    }
    return children;
}

} // namespace

DIFF_TEST(DeckFoundationRecord_Constructor, 0x6bc6dc)
{
    CompareSides(ctx, 1, 4, [&](Rng &rng) {
        ResetDecks(rng);
        MadeRecord record(ctx);
        LogRecord(record.Get());
    });
}
DIFF_TEST(DeckFoundationRecord_Create, 0x6bc864)
{
    CompareSides(ctx, 1, 4, [&](Rng &) {
        const difftest::AllocationCounter allocations;
        Record *const made = NewRecord(ctx);
        LogRecord(made);
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(static_cast<void *>(made));
        reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[18])(made, 1);
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(DeckFoundationRecord_Destructor, 0x6bc745)
{
    CompareSeeded(ctx, 20, 300, [&](Rng &rng) {
        ResetDecks(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeRecord record(ctx);
            SetSomeDecks(ctx, rng, record.Get(), rng.Below(3));
            Log("%zu changes", record->mChanges.size());
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(DeckFoundationRecord_DeletingDestructor, 0x6bc791)
{
    CompareSides(ctx, 4, 300, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        Record *const block = NewRecord(ctx);
        block->mChanges.resize(rng.Below(3));
        // Slot 18; bit 0 alone says whether the block goes.
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(static_cast<void *>(block));
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[18])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base tables %d %d", HasTable(block, 0, cTSUserToolUndoable::kVTable),
                HasTable(block, 4, cTSUserToolUndoable::kMsgVTable));
            ::operator delete(block, sizeof(Record));
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// Its list grows through the library code at 0x6bc529.
DIFF_TEST(DeckFoundationRecord_SetDeckFoundation, 0x6bc902)
{
    gDecks.changed = gDecks.kept = 0;
    CompareSeeded(ctx, 1000, kTrials, [&](Rng &rng) {
        ResetDecks(rng);
        MadeRecord record(ctx);
        record->mValueToFloor = rng.Quarter(-20, 200);
        SetSomeDecks(ctx, rng, record.Get(), 1 + rng.Below(6));
        LogRecord(record.Get());
        LogDecks();
    });
    fuzz::RequireOccurred(ctx, "a deck was set", gDecks.changed, 100);
    fuzz::RequireOccurred(ctx, "a tile had the deck already", gDecks.kept, 20);
}
DIFF_TEST(DeckFoundationRecord_PriceOf, 0x6bc7c0)
{
    const auto original = ctx.Original<int32_t(__thiscall *)(void *, const uint32_t *, uint32_t)>(0x6bc7c0);
    uint64_t resold = 0;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        ResetDecks(rng);
        const uint32_t deckId = AnyDeck(rng);
        const bool resale = rng.Chance(60);
        // The upper bytes of the word on the stack mean nothing.
        const uint32_t word = fuzz::DirtyBool(resale);
        const int32_t price = gSide ? Record::PriceOf(&deckId, resale) : original(nullptr, &deckId, word);
        resold += resale && price > 0;
        Log("price %d", price);
    });
    fuzz::RequireOccurred(ctx, "a deck had a price for resale", resold, 100);
}
DIFF_TEST(DeckFoundationRecord_AddTilesTo, 0x6bc89c)
{
    const auto original = ctx.Original<void(__thiscall *)(const void *, Record::TileSet *)>(0x6bc89c);
    CompareSeeded(ctx, 300, 1000, [&](Rng &rng) {
        ResetDecks(rng);
        const difftest::AllocationCounter allocations;
        {
            MadeRecord record(ctx);
            SetSomeDecks(ctx, rng, record.Get(), rng.Below(7));
            Record::TileSet tiles;
            for (int round = 0; round < 2; ++round) {
                Record::TileSet *const out = rng.Chance(90) ? &tiles : nullptr;
                if (gSide) record->AddTilesTo(out);
                else original(record.Get(), out);
                SetSomeDecks(ctx, rng, record.Get(), 1);
            }
            Log("%zu tiles", tiles.size());
            for (const WorldTile &tile : tiles) Log("  %d %d %d/%d", tile.x, tile.y, tile.level, tile.segments);
        }
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}
DIFF_TEST(DeckFoundationRecord_TileLess, 0x6bc765)
{
    const auto original = ctx.Original<bool(__thiscall *)(const void *, const WorldTile &, const WorldTile &)>(0x6bc765);
    static constexpr int kSegments[] = {1, 2, 0x7f, 0x80, 0xff};
    const Record::TileLess less;
    uint64_t smaller = 0;
    CompareSeeded(ctx, 2, 5000, [&](Rng &rng) {
        const auto any = [&] {
            WorldTile tile{int32_t(rng.Below(2)) - 1, int32_t(rng.Below(2)) - 1, int32_t(rng.Below(2)) - 1, 0, {}};
            tile.segments = int8_t(rng.Pick(kSegments));
            std::memset(tile.pad, int(rng.Below(256)), sizeof(tile.pad));
            return tile;
        };
        const WorldTile a = any(), b = any();
        const bool answer = gSide ? less(a, b) : original(&less, a, b);
        smaller += answer;
        Log("less %d", answer);
    });
    fuzz::RequireOccurred(ctx, "one was smaller", smaller, 500);
}

// Slots 21 and 22 are one function in the game, two here.
DIFF_TEST(DeckFoundationRecord_UndoAndRedo, 0x6bc8e3) { CompareSlots(ctx, {21, 22, 21}); }
DIFF_TEST(DeckFoundationRecord_CommitSelf, 0x6bc8eb) { CompareSlots(ctx, {23, 21, 23}); }
// The steps of those: every change is turned round, in its order.
DIFF_TEST(DeckFoundationRecord_ReverseAll, 0x6bca1a) { CompareSlots(ctx, {22, 21}); }
DIFF_TEST(DeckFoundationRecord_Reverse, 0x6bca4d) { CompareSlots(ctx, {21, 21}); }

DIFF_TEST(DeckFoundationRecord_Do, 0x6bc7b0)
{
    uint64_t withChildren = 0;
    CompareSeeded(ctx, 500, kTrials, [&](Rng &rng) {
        ResetDecks(rng);
        MadeRecord record(ctx);
        SetSomeDecks(ctx, rng, record.Get(), rng.Below(3));
        record->mValueToFloor = rng.Quarter(0, 2000);
        const std::vector<Record *> children = AddChildren(ctx, rng, record.Get());
        withChildren += !children.empty();
        Log("total %d", record.Slot<int32_t>(13)); // the children's costs are not in it
        Log("answers %u", record.Slot<uint32_t>(5));
        Log("total %d", record.Slot<int32_t>(13));
        LogRecord(record.Get());
        for (const Record *const child : children) Log("child %u cost %08x", child->mState, Bits(child->mValueToFloor));
    });
    fuzz::RequireOccurred(ctx, "it had children", withChildren, 100);
}
// The folded body of slot 13: slot 12's answer.
DIFF_TEST(DeckFoundationRecord_GetTotalCost, 0x1ad030)
{
    CompareSeeded(ctx, 300, kTrials, [&](Rng &rng) {
        ResetDecks(rng);
        MadeRecord record(ctx);
        AddChildren(ctx, rng, record.Get());
        record->mValueToFloor = rng.Quarter(-100, 2000);
        record->mFlag = rng.Chance(20);
        Log("total %d", record.Slot<int32_t>(13));
        record.Replace(12, 25, [](void *, void *) -> int32_t { return 1234; });
        Log("total %d", record.Slot<int32_t>(13));
    });
}
DIFF_TEST(TS_UserToolUndoableMakeChildrenFree, 0x78eeb1)
{
    const auto original = ctx.Original<void(__thiscall *)(cTSUserToolUndoable *)>(0x78eeb1);
    // A child that says what it is asked for: the order shows.
    static Table child = [] {
        Table table;
        return table.On(9, [](Plain *self, void *, int32_t cost) -> void { Log("%s costs %d", Name(self).c_str(), cost); });
    }();
    static Plain children[9];
    CompareSeeded(ctx, 20, 500, [&](Rng &rng) {
        ResetDecks(rng);
        MadeRecord record(ctx);
        int next = 0;
        std::vector<cRZAutoRefCount<cITSUserToolUndoable>> *const lists[] = {&record->mPreChildren, &record->mPostChildren,
                                                                             &record->mMidChildren};
        for (auto *const list : lists) {
            for (uint32_t n = rng.Below(4); n; --n) {
                Plain &fake = children[next];
                Place(fake, Refs(child), "child", next++);
                list->push_back(cRZAutoRefCount<cITSUserToolUndoable>(reinterpret_cast<cITSUserToolUndoable *>(&fake)));
            }
        }
        if (gSide) record->MakeChildrenFree();
        else original(record.Get());
    });
}
