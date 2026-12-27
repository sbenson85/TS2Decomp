// Differential tests for cHitList (lane 261223t, src/gz/cHitList.h): the whole class.
//
// The original side is a list the original constructor (0xb3772a) built, with the game's table; ours one our constructor
// built. Ours has the compiler's table for the even seeds and, for the odd ones, the game's with our hooks in it: the table
// every list of the game has (cHitResource<cHitList>'s constructor stores it). The HIT manager (its cell 0x10f51bc), the
// record a list is read from and the stream it is written to are fakes that log.
//
// Compared: every result, the log, and the list: its reference count, both lists in order, the limit and its flag, the vtable
// word as a pair (kPairs), and the number of lists alive (0x10faec0).
//
// RVAs: 0xb2a32d (the class factory) 0xb3772a 0xb3775c 0xb37799 0xb378c0 0xb37a2e 0xb377b8 0xb37a45 0xb37a8b 0xb308d8 0xb377f4 0xb2f924 0xb378a4 0xb37afa
// 0xb37aa2 0xb378f2 0xb3790f 0xb37b5b.
//
// Narrowings (each also in the function's status row):
// - 0xb377f4 with no sound at all reads the history's end as if it were a sound (0xb3780e). Scripts choose from lists that
//   have sounds; the test never chooses from an empty one.
// - 0xb377f4 goes round the list for a random index past its end (0xb3783f), over the end's own place. The manager's Random
//   answers less than it is given; so does the fake.
// - 0xb377f4 with a negative limit goes on when the history is empty (0xb37894). A limit is a count, 0 or more.
// - 0xb3790f reads the version of a record that is too short for one (0xb37977), and takes 8 off its size unasked (0xb37983,
//   0xb379bf). The game's lists have the version and the count at least.
#include "audio_hit_fakes.h"

#include "gz/cHitList.h"
#include "gz/cHitTrackPlayerServices.h"
#include "gz/cIGZOStream.h"

#include <functional>
#include <iterator>

extern "C" const uint8_t ts2_hit_list_vt0; // our table, by the compiler's name
#pragma comment(linker, "/alternatename:_ts2_hit_list_vt0=??_7cHitList@@6B@")

namespace {

using Adapters = cHitListAdapters;

const vtpair::Entry kPairs[] = {
    {"cHitList +0", cHitList::kVTable, [] { return static_cast<const void *>(&ts2_hit_list_vt0); }},
};
REGISTER_VT_PAIRS(kPairs);
constexpr unsigned kSlots = 21;
constexpr uint32_t kSize = sizeof(cHitList);

// ---- fakes ----

Object gHitMan, gRecord, gStream;
Words gData; // the record's content
uint32_t gDataSize;
bool gRecordAnswers;

uint32_t __fastcall Random(Face *, void *, uint32_t count, uint32_t second)
{
    Log({0x127, count, second});
    return count ? uint32_t(gLog.size() * 0x9e3779b1) % count : 0;
}
uint32_t __fastcall RecordQuery(Face *face, void *, uint32_t iid, void **out)
{
    Log({0x200, iid});
    if (!gRecordAnswers) return Bool(false);
    ++gRecord.refs;
    *out = face;
    return Bool(true);
}
uint32_t __fastcall RecordGetSize(Face *, void *) { return gDataSize; }
uint32_t __fastcall RecordGetVoid(Face *, void *, void *out, uint32_t size)
{
    Log({0x227, size});
    std::memcpy(out, gData.data(), size);
    return Bool(true);
}
uint32_t __fastcall StreamSetUint32(Face *, void *, uint32_t value)
{
    Log({0x309, value});
    return Bool(true);
}
Table gHitManTable{S(27, &Random)};
Table gRecordTable{S(0, &RecordQuery), S(27, &RecordGetVoid), S(52, &RecordGetSize)};
Table gStreamTable{S(9, &StreamSetUint32)};

struct Environment {
    GameHeap heap;
    Cell<void *> framework{0x10c9378}, cachedFramework{0x10f5194}, hitMan{0x10f51bc};
    Cell<int32_t> lists{0x10faec0};
};

void ResetFakes(bool hasHitMan)
{
    gLog.clear();
    for (const auto &[object, table] : {std::pair{&gHitMan, &gHitManTable}, {&gRecord, &gRecordTable}, {&gStream, &gStreamTable}}) {
        object->refs = 100;
        object->face = {table->slot, object};
    }
    *GameAddress<void *>(0x10c9378) = nullptr;
    *GameAddress<void *>(0x10f5194) = nullptr;
    *GameAddress<void *>(0x10f51bc) = hasHitMan ? &gHitMan.face : nullptr;
    *GameAddress<int32_t>(0x10faec0) = 7;
}

// ---- a side's list ----

bool gHooked;
const HookedTable &ListTable()
{
    static const HookedTable table = MakeHookedTable(cHitList::kVTable, kSlots);
    return table;
}
cHitList *Construct(void *memory, bool withGameTable)
{
    cHitList *const list = Pick(0xb3772a, &Adapters::Construct)(memory, nullptr);
    if (gOurs && gHooked && withGameTable) *static_cast<uint32_t *>(memory) = P(ListTable().data());
    return list;
}
using Ids = std::list<uint64_t>; // the same library's on both sides
Words Dump(cHitList *list)
{
    const uint32_t *const words = reinterpret_cast<const uint32_t *>(list);
    Words out{(gOurs && gHooked && words[0] == P(ListTable().data())) ||
                  vtpair::IsTableOf(words[0], gOurs ? vtpair::Side::Ours : vtpair::Side::Original, cHitList::kVTable),
              words[1], words[6], words[7] & 0xff, uint32_t(*GameAddress<int32_t>(0x10faec0))};
    for (const uint32_t at : {2u, 4u}) {
        const Ids &ids = *reinterpret_cast<const Ids *>(words + at);
        out.push_back(uint32_t(ids.size()));
        for (const uint64_t id : ids) out.insert(out.end(), {uint32_t(id), uint32_t(id >> 32)});
    }
    return out;
}

using Body = std::function<void(cHitList &list, Words &out, std::mt19937 &rng)>;
void RunSeeds(difftest::Context &ctx, unsigned seeds, const Body &body)
{
    const Environment environment;
    gContext = &ctx;
    for (uint32_t seed = 1; seed <= seeds && ctx.failures.empty(); ++seed) {
        Words out[2];
        ++ctx.cases;
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            gHooked = seed % 2 != 0;
            std::mt19937 rng(seed * 2654435761u + 5);
            char mark[64];
            std::snprintf(mark, sizeof(mark), "%s: seed %u", gOurs ? "ours" : "original", seed);
            ctx.Mark(mark);
            ResetFakes(rng() % 8 != 0);
            alignas(8) uint8_t buffer[kSize];
            for (uint8_t &byte : buffer) byte = uint8_t(rng());
            cHitList *const list = Construct(buffer, true);
            for (unsigned n = rng() % 7; n; --n) list->Add(rng() % 5, rng() % 2);
            body(*list, out[side], rng);
            const Words state = Dump(list);
            out[side].insert(out[side].end(), state.begin(), state.end());
            Pick(0xb3775c, &Adapters::Destruct)(list, nullptr);
            out[side].insert(out[side].end(), {uint32_t(*GameAddress<int32_t>(0x10faec0)), uint32_t(gRecord.refs), uint32_t(gHitMan.refs)});
            out[side].insert(out[side].end(), gLog.begin(), gLog.end());
        }
        Differs(ctx, "outcomes", out[0], out[1], seed);
    }
}

int32_t Index(cHitList &list, std::mt19937 &rng) { return int32_t(rng() % (list.GetCount() + 3)) - 1; }

const Body kCalls[] = {
    [](cHitList &list, Words &out, std::mt19937 &rng) { out.push_back(list.Add(rng() % 5, rng() % 2)); },
    [](cHitList &list, Words &out, std::mt19937 &rng) { out.push_back(list.Remove(rng() % 5, rng() % 2)); },
    [](cHitList &list, Words &out, std::mt19937 &rng) {
        if (rng() % 4 == 0) out.push_back(list.Clear());
    },
    [](cHitList &list, Words &out, std::mt19937 &rng) { out.push_back(list.SetCriterion(rng() % 6)); },
    [](cHitList &list, Words &out, std::mt19937 &) {
        if (!list.GetCount()) return;
        const uint64_t id = list.Choose();
        out.insert(out.end(), {uint32_t(id), uint32_t(id >> 32)});
    },
    [](cHitList &list, Words &out, std::mt19937 &) { out.push_back(uint32_t(list.GetCount())); },
    [](cHitList &list, Words &out, std::mt19937 &rng) {
        uint32_t low = 0x1234, high = 0x5678;
        out.push_back(list.GetAt(Index(list, rng), &low, &high));
        out.insert(out.end(), {low, high});
    },
    [](cHitList &list, Words &out, std::mt19937 &rng) {
        const int32_t index = Index(list, rng);
        out.push_back(list.SetAt(index, rng(), rng() % 3));
    },
    [](cHitList &list, Words &out, std::mt19937 &rng) { out.push_back(list.RemoveAt(Index(list, rng))); },
    [](cHitList &list, Words &out, std::mt19937 &) { // the slots that do nothing, and the counting ones
        out.insert(out.end(), {list.UnidentifiedSlot3(1), list.UnidentifiedSlot10(1, 2), list.UnidentifiedSlot12(1, 2),
                               list.UnidentifiedSlot13(1, 2), list.UnidentifiedSlot15(1, 2), list.AddRef(), list.AddRef(),
                               uint32_t(list.GetRefCount()), list.Release()});
    },
    [](cHitList &list, Words &out, std::mt19937 &) {
        for (const uint32_t iid : {1u, cIHitList::kIid, 0x77u}) {
            void *face = nullptr;
            out.push_back(list.QueryInterface(iid, &face));
            out.push_back(face ? P(face) - P(&list) : 0x99);
        }
    },
    [](cHitList &list, Words &out, std::mt19937 &) {
        out.push_back(list.Write(reinterpret_cast<cIGZOStream *>(&gStream.face), 1, 2));
    },
};

} // namespace

DIFF_TEST(HitList_Calls, 0xb3772a, 0xb3775c, 0xb378c0, 0xb377b8, 0xb37a45, 0xb37a8b, 0xb308d8, 0xb377f4, 0xb2f924, 0xb378a4, 0xb37afa,
          0xb37aa2, 0xb37b5b)
{
    RunSeeds(ctx, 5000, [](cHitList &list, Words &out, std::mt19937 &rng) {
        for (int i = 0; i < 10; ++i) kCalls[rng() % std::size(kCalls)](list, out, rng);
    });
}

DIFF_TEST(HitList_RandomIndex, 0xb378f2)
{
    RunSeeds(ctx, 200, [](cHitList &list, Words &out, std::mt19937 &rng) {
        out.push_back(Pick(0xb378f2, &Adapters::RandomIndex)(&list, nullptr, rng() % 9));
    });
}

// Records of both versions and of an unknown one, with a rest that fills no id, into lists that have sounds or not.
DIFF_TEST(HitList_Read, 0xb3790f)
{
    RunSeeds(ctx, 2000, [](cHitList &list, Words &out, std::mt19937 &rng) {
        gRecordAnswers = rng() % 6 != 0;
        gData.assign(64, 0);
        for (uint32_t &word : gData) word = rng();
        constexpr uint32_t kVersions[] = {1, 0x38, 0x38, 0, 0x37};
        gData[0] = kVersions[rng() % std::size(kVersions)];
        gDataSize = 8 + rng() % 80;
        out.push_back(list.Read(reinterpret_cast<cIGZUnknown *>(&gRecord.face), rng(), rng()));
    });
}

// The ends of a list: Release's, and the deleting destructor with its flag and without.
DIFF_TEST(HitList_Lifetime, 0xb37a2e, 0xb37799)
{
    const Environment environment;
    gContext = &ctx;
    for (uint32_t seed = 0; seed < 24 && ctx.failures.empty(); ++seed) {
        Words out[2];
        ++ctx.cases;
        for (int side = 0; side < 2; ++side) {
            gOurs = side == 1;
            gHooked = seed % 2 != 0;
            ResetFakes(true);
            void *const memory = ::operator new(kSize);
            cHitList *const list = Construct(memory, true);
            list->Add(seed, 1);
            switch (seed / 2 % 4) {
            case 0:
                list->AddRef();
                list->AddRef();
                out[side].insert(out[side].end(), {list->Release(), list->Release()});
                break;
            case 1: out[side].push_back(list->Release()); break; // one that nobody holds
            case 2: Pick(0xb37799, &Adapters::DeletingDestructor)(list, nullptr, 1); break;
            default:
                out[side].push_back(Pick(0xb37799, &Adapters::DeletingDestructor)(list, nullptr, 0) == list);
                ::operator delete(memory);
            }
            out[side].push_back(uint32_t(*GameAddress<int32_t>(0x10faec0)));
        }
        Differs(ctx, "outcomes", out[0], out[1], seed);
    }
}

namespace {
// The heap's free blocks of `size` bytes, filled with other bytes on each side: a factory's new object shows what its
// constructor leaves unwritten as a difference every time, not by the luck of what was freed before.
void DirtyHeap(size_t size, int side)
{
    void *blocks[64];
    for (void *&block : blocks) block = std::memset(::operator new(size), side ? 0x5a : 0xa5, size);
    for (void *const block : blocks) ::operator delete(block);
}
} // namespace

// The class factory: a new list without a reference, counted among those alive.
DIFF_TEST(HitList_Create, 0xb2a32d)
{
    const Environment environment;
    gContext = &ctx;
    Words out[2];
    ++ctx.cases;
    for (int side = 0; side < 2; ++side) {
        gOurs = side == 1;
        gHooked = false;
        ResetFakes(true);
        DirtyHeap(kSize, side);
        auto *const list = static_cast<cHitList *>(Pick(0xb2a32d, &cHitList::Create)());
        if (!list) return ctx.Fail("no list (ours %d)", side);
        out[side] = Dump(list);
        list->AddRef();
        out[side].insert(out[side].end(), {list->Release(), uint32_t(*GameAddress<int32_t>(0x10faec0))});
    }
    Differs(ctx, "outcomes", out[0], out[1], 0);
}
