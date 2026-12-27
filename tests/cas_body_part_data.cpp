// Differential tests for nTSCASCore::cTSBodyPartData (src/cas/cTSBodyPartData.cpp): points by part id. See
// cas_data_fixture.h for how the two sides run.
//
// Preconditions the tests keep to:
// - 0xcea2a0 (CopyFrom): the source is another object (from itself it calls Clear at 0xcea2a8 before reading source from
//   0xcea2b3, clearing what it is to copy).
#include "cas_data_fixture.h"

#include "cas/cTSBodyPartData.h"

#include <new>

namespace {

using namespace casdata;
using nTSCASCore::cITSBodyPartData;
using nTSCASCore::cTSBodyPartData;
using nTSCASCore::PartPoint;
using nTSCASCore::PartPointVector;

const void *OurDataTable()
{
    static const uint32_t kFaces[] = {0};
    return shape::Ours<cTSBodyPartData>(kFaces).face[0];
}
const vtpair::Entry kDataPairs[] = {{"nTSCASCore::cTSBodyPartData", cTSBodyPartData::kVTable, &OurDataTable}};
REGISTER_VT_PAIRS(kDataPairs);

void LogData(const cTSBodyPartData *data, int side)
{
    LogVTable(data, 0, side, cTSBodyPartData::kVTable);
    Ev(data->mRefCount);
    LogKey(data->mKey);
    Ev(uint32_t(data->mIds.size()));
    Ev(uint32_t(data->mIds.capacity()));
    for (const uint32_t id : data->mIds) Ev(id);
    Ev(uint32_t(data->mPoints.size()));
    for (const auto &[id, points] : data->mPoints) {
        Ev(id);
        LogPoints(points);
    }
}

cTSBodyPartData *Make(difftest::Context &ctx, int side)
{
    return side ? cTSBodyPartData::Create() : ctx.Original<cTSBodyPartData *(__cdecl *)()>(0xcebbc0)();
}

PartPointVector RandomPoints(std::mt19937 &rng)
{
    PartPointVector points(rng() % 6);
    for (PartPoint &point : points)
        for (float &f : point.mXyz) f = float(int(rng() % 2001) - 1000) / 8.0f;
    return points;
}

// A source that lists a part it has no points for.
class PartialSource : public cTSBodyPartData {
public:
    uint32_t missing = 0;
    const PartPointVector *GetPoints(uint32_t id) override
    {
        Ev(id);
        return id == missing ? nullptr : cTSBodyPartData::GetPoints(id);
    }
};

} // namespace

// 0xcebbc0 with the constructor 0xcdde50 it calls, and the way back: Release (folded 0x44cc60), the deleting destructor
// 0xce0950 with and without freeing the block, and the destructor 0xcdfa90 it calls.
DIFF_TEST(BodyPartData_Lifetime, 0xcebbc0)
{
    static const SlotRva kSlots[] = {
        {0, 0xcf5ed0},  {1, 0x148fb0},  {2, 0x44cc60},  {3, 0x1ebbd0},  {4, 0x1eec50},  {12, 0xcf7f30}, {13, 0xcf1d40},
        {15, 0xce5bb0}, {16, 0xcfa290}, {17, 0xce9580}, {18, 0xce9500}, {19, 0xce0950}, {20, 0xcea2a0},
    };
    CheckSlots(ctx, cTSBodyPartData::kVTable, kSlots);

    Heap heap(ctx);
    const auto fill = [](cTSBodyPartData *data, uint32_t seed) {
        std::mt19937 rng(seed);
        for (uint32_t i = 0; i < 4; ++i) {
            const PartPointVector points = RandomPoints(rng);
            CallSlot<void>(data, 12, uint32_t(rng() % 5), &points);
        }
    };
    for (uint32_t refs = 0; refs < 4; ++refs) {
        Compare(ctx, "Release", refs, [&](int side) {
            cTSBodyPartData *const data = Make(ctx, side);
            LogData(data, side);
            fill(data, refs);
            data->mRefCount = refs;
            uint32_t left = 0;
            do {
                left = CallSlot<uint32_t>(data, 2);
                Ev(left);
            } while (left != 0);
        });
    }
    Compare(ctx, "deleting destructor", 0, [&](int side) {
        cTSBodyPartData *const data = Make(ctx, side);
        fill(data, 11);
        Ev(CallSlot<void *>(data, 19, 0u) == data);
        ::operator delete(data);
        CallSlot<void *>(Make(ctx, side), 19, 1u);
    });
    Compare(ctx, "constructor and destructor", 0, [&](int side) {
        void *const block = ::operator new(sizeof(cTSBodyPartData));
        std::memset(block, 0xcd, sizeof(cTSBodyPartData));
        auto *const data = static_cast<cTSBodyPartData *>(block);
        if (side) ::new (block) cTSBodyPartData;
        else ctx.Original<void *(__thiscall *)(void *)>(0xcdde50)(block);
        LogData(data, side);
        fill(data, 12);
        if (side) data->cTSBodyPartData::~cTSBodyPartData();
        else ctx.Original<void(__thiscall *)(void *)>(0xcdfa90)(block);
        ::operator delete(block);
    });
}

DIFF_TEST(BodyPartData_QueryInterface, 0xcf5ed0)
{
    Heap heap(ctx);
    for (const uint32_t riid : {1u, 0x456b8f1du, 0xaccef84cu, 0u, 0xcccef852u, 0xaccef84du, 0xffffffffu}) {
        Compare(ctx, "QueryInterface", riid, [&](int side) {
            cTSBodyPartData *const data = Make(ctx, side);
            void *out = nullptr;
            Ev(CallSlot<bool>(data, 0, riid, &out));
            Ev(out == data ? 1 : out ? 2 : 0);
            LogData(data, side);
            data->mRefCount = 1;
            CallSlot<uint32_t>(data, 2);
        });
    }
}

// The resource's key, and part ids (0xce5bb0, 0xcfa290).
DIFF_TEST(BodyPartData_KeysAndIds, 0xce5bb0)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Compare(ctx, "keys and ids", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSBodyPartData *const data = Make(ctx, side);
            const cGZPersistResourceKey key = RandomKey(rng);
            Ev(CallSlot<bool>(data, 4, &key));
            LogData(data, side);
            Ev(CallSlot<uint32_t>(data, 1));
            for (const unsigned slot : {5u, 6u, 7u, 11u}) Ev(CallSlot<uint32_t>(data, slot));
            cGZPersistResourceKey copy{};
            CallSlot<void *>(data, 3, &copy);
            LogKey(copy);
            for (const unsigned slot : {8u, 9u, 10u}) Ev(CallSlot<bool>(data, slot, uint32_t(rng())));
            LogData(data, side);

            const uint32_t kind = rng() % 2 ? 7 : rng() % 2 ? rng() % 10 : rng();
            const uint32_t id = CallSlot<uint32_t>(data, 15, kind, uint8_t(rng()), uint8_t(rng()), uint32_t(rng()),
                                                   rng() % 2 != 0);
            Ev(id);
            uint32_t split[4] = {0xcdcdcdcd, 0xcdcdcdcd, 0xcdcdcdcd, 0xcdcdcdcd};
            CallSlot<void>(data, 16, id, &split[0], &split[1], &split[2], &split[3]);
            for (const uint32_t part : split) Ev(part);
            CallSlot<uint32_t>(data, 2);
        });
    }
}

// Random steps over few part ids: SetPoints 0xcf7f30, GetPoints 0xcf1d40, RemovePoints 0xce9580, Clear 0xce9500, CopyFrom
// 0xcea2a0 and the id list.
DIFF_TEST(BodyPartData_Points, 0xcf7f30)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Compare(ctx, "points", seed, [&](int side) {
            std::mt19937 rng(seed);
            cTSBodyPartData *const data = Make(ctx, side);
            for (int step = 0; step < 40; ++step) {
                const uint32_t action = rng() % 16;
                const uint32_t id = rng() % 7 * 0x01010101u;
                Ev(action);
                if (action < 8) {
                    const PartPointVector points = RandomPoints(rng);
                    CallSlot<void>(data, 12, id, action == 0 ? nullptr : &points);
                } else if (action < 11) {
                    CallSlot<void>(data, 17, id);
                } else if (action < 13) {
                    const auto *const points = CallSlot<const PartPointVector *>(data, 13, id);
                    Ev(points != nullptr);
                    if (points) LogPoints(*points);
                } else if (action == 13) {
                    Ev(uint32_t(CallSlot<uint8_t *>(data, 14) - reinterpret_cast<uint8_t *>(data)));
                } else if (action == 14) {
                    if (rng() % 3 == 0) CallSlot<void>(data, 18);
                } else {
                    PartialSource source;
                    for (uint32_t i = rng() % 4; i > 0; --i) {
                        const PartPointVector points = RandomPoints(rng);
                        source.SetPoints(rng() % 7, &points);
                    }
                    source.missing = rng() % 7;
                    CallSlot<void>(data, 20, static_cast<cITSBodyPartData *>(&source));
                }
                LogData(data, side);
            }
            data->mRefCount = 1;
            CallSlot<uint32_t>(data, 2);
        });
    }
}
