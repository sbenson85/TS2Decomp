// Differential tests for nTSCASCore::cTSBodyPartDataFactory (src/cas/cTSBodyPartDataFactory.cpp): the record form of a Sim's
// body part points. See cas_data_fixture.h for how the two sides run. The body part system is a fake whose three point
// exports log their source and hand the target points made from it.
//
// Narrowings (the original throws std::out_of_range from the image's CRT, which the harness cannot unwind; the throws are
// checked on our side alone, BodyPartDataFactory_OurThrows):
// - 0xce7e10 (ExpandPoints): every index is inside the palette (0xce7e87 -> 0xce7ec9), as in every record the game writes.
// - 0xcfc460 (Write): at least one part has a point (0xcfc859 -> 0xcfc9dd; // ORIGINAL-BUG: in the source: the palette's
//   first point is taken unchecked).
// - 0xcfc460 (Write): fewer than 65,536 distinct points (16-bit count at 0xcfc7b8, 0xcfc850), the most a record can number.
// - 0xcf5f50 (Read): the stream holds as much as its counts say; after a short read (e.g. 0xcf6154) the original goes on
//   with whatever its locals held.
// - 0xcf5f50 (Read), 0xcfc460 (Write): a framework exists (0xcdda60; AcquireBodyPartSystem calls at 0xcf646e, 0xcf6781,
//   0xcfc542); without one the body-part system stays null and both sides call through it.
#include "cas_data_fixture.h"

#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSBodyPartDataFactory.h"

#include <cmath>
#include <stdexcept>

namespace {

using namespace casdata;
using nTSCASCore::cITSBodyPartData;
using nTSCASCore::cTSBodyPartData;
using nTSCASCore::cTSBodyPartDataFactory;
using nTSCASCore::PartPoint;
using nTSCASCore::PartPointVector;
using nTSCASCore::PointIndexVector;

template <uint32_t kOffset> const void *OurFactoryTable()
{
    static const uint32_t kFaces[] = {0, 4};
    return shape::Ours<cTSBodyPartDataFactory>(kFaces).face[kOffset / 4];
}
const vtpair::Entry kFactoryPairs[] = {
    {"nTSCASCore::cTSBodyPartDataFactory", cTSBodyPartDataFactory::kVTable, &OurFactoryTable<0>},
    {"nTSCASCore::cTSBodyPartDataFactory+4", cTSBodyPartDataFactory::kUnknownVTable, &OurFactoryTable<4>},
};
REGISTER_VT_PAIRS(kFactoryPairs);

constexpr uint32_t kKeye = 0x6b657965, kMstr = 0x6d737472, kData = 0x64617461;

// The image has no constructor to call: 0xcf3580 builds the factory in line.
void *MakeFactory(int side)
{
    if (side) return new cTSBodyPartDataFactory;
    auto **const words = static_cast<const void **>(::operator new(sizeof(cTSBodyPartDataFactory)));
    words[0] = GameAddress<void>(cTSBodyPartDataFactory::kVTable);
    words[1] = GameAddress<void>(cTSBodyPartDataFactory::kUnknownVTable);
    words[2] = nullptr;
    return words;
}
uint32_t RefCount(const void *factory) { return static_cast<const uint32_t *>(factory)[2]; }
void LogFactory(const void *factory, int side)
{
    LogVTable(factory, 0, side, cTSBodyPartDataFactory::kVTable);
    LogVTable(factory, 4, side, cTSBodyPartDataFactory::kUnknownVTable);
    Ev(RefCount(factory));
}

cTSBodyPartData *MakeData(difftest::Context &ctx, int side)
{
    auto *const data = side ? cTSBodyPartData::Create() : ctx.Original<cTSBodyPartData *(__cdecl *)()>(0xcebbc0)();
    data->mRefCount = 1;
    return data;
}
void LogData(cTSBodyPartData *data)
{
    Ev(data->mRefCount);
    LogKey(data->mKey);
    Ev(uint32_t(data->mIds.size()));
    for (const uint32_t id : data->mIds) {
        Ev(id);
        LogPoints(data->mPoints.at(id));
    }
}

// The resource a record is read into or written from: hands out the data object's interface, or refuses to.
class Resource : public Counted<cIGZUnknown, 0> {
public:
    cTSBodyPartData *data;
    explicit Resource(cTSBodyPartData *object) : data(object) {}
    bool QueryInterface(uint32_t riid, void **out) override
    {
        Ev(evQuery + 1);
        Ev(riid);
        return answers && CallSlot<bool>(data, 0, riid, out);
    }
};

// Slots 76 to 78 of the body part system: the target is given the source's points, changed so that a wrong object, slot or
// order shows. `gFlatten` makes many of them alike, `gDrop` leaves a part of the target without points, and `gUnlisted` puts
// a part in its list that it knows no points for (Write asks for that; no step of the class itself leaves it so).
bool gFlatten = false;
uint32_t gDrop = 0;
bool gUnlisted = false;
void Export(uint32_t from, uint32_t to, float offset)
{
    auto *const source = reinterpret_cast<cITSBodyPartData *>(uintptr_t(from));
    auto *const target = reinterpret_cast<cITSBodyPartData *>(uintptr_t(to));
    Ev(source->GetRefCount());
    Ev(target->GetRefCount());
    target->Clear();
    uint32_t place = 0;
    for (const uint32_t id : *source->GetIds()) {
        const PartPointVector *const points = source->GetPoints(id);
        Ev(id);
        LogPoints(*points);
        PartPointVector changed = *points;
        for (PartPoint &point : changed)
            for (float &f : point.mXyz) f = gFlatten ? std::fmod(f, 2.0f) : f + offset;
        if (++place == gDrop) changed.clear();
        target->SetPoints(id, &changed);
    }
    if (gUnlisted) static_cast<cTSBodyPartData *>(target)->mIds.push_back(99);
}

constexpr uint32_t kFrameworkCell = 0x10c9378; // what RZFramework answers
void InstallSystem(svcfx::Globals &globals)
{
    using svcfx::F;
    using svcfx::Obj;
    F(0).Set(5, "ddx", 1, [](Obj *, uint32_t *a) -> uint32_t { // GetSystemService; the out pointer is the caller's
        propfx::KeyServices::Give(a[2], &F(1));
        ++F(1).refs;
        return 1;
    });
    globals.Set(kFrameworkCell, &F(0));
    // The objects are the side's own: Export logs what they hold.
    F(1).Set(76, "xx", 0, [](Obj *, uint32_t *a) -> uint32_t { return Export(a[0], a[1], 0.0f), 0; });
    F(1).Set(77, "xx", 0, [](Obj *, uint32_t *a) -> uint32_t { return Export(a[0], a[1], 1.0f), 0; });
    F(1).Set(78, "xxd", 0, [](Obj *, uint32_t *a) -> uint32_t { return Export(a[0], a[1], 2.0f), 0; });
}

PartPoint RandomPoint(std::mt19937 &rng)
{
    // Differences on both sides of the palette's tolerance, 0.0001: in every coordinate, from a zero one exactly.
    static const float kNear[] = {0.0f, 0.00005f, 0.0001f, std::nextafter(0.0001f, 0.0f), std::nextafter(0.0001f, 1.0f),
                                  -0.0001f, 0.0002f, 1.0f, 1.00005f, 1.0002f};
    PartPoint point;
    for (float &f : point.mXyz) f = rng() % 3 ? 0.0f : kNear[rng() % std::size(kNear)];
    if (rng() % 4 == 0) point.mXyz[rng() % 3] = float(int(rng() % 41) - 20) / 4.0f;
    return point;
}

} // namespace

// The folded slots on both faces, each on the factory's own vtables, to the last reference: QueryInterface (0xb7bd10, +4
// thunk 0xb7bd37), AddRef, Release, and the deleting destructor (+4 slot 3: thunk 0xb87779 to 0x3a2ad0).
DIFF_TEST(BodyPartDataFactory_Lifetime, 0xceaa30)
{
    static const SlotRva kSlots[] = {{0, 0xb7bd10}, {1, 0x1dab20}, {2, 0x1e3970}, {3, 0x5522d0},
                                     {4, 0xceaa30}, {5, 0xcf5f50}, {6, 0xcfc460}};
    static const SlotRva kUnknownSlots[] = {{0, 0xb7bd37}, {1, 0x1dab28}, {2, 0x1e3978}, {3, 0xb87779}, {4, 0x1b9538}, {5, 0x147a30}};
    CheckSlots(ctx, cTSBodyPartDataFactory::kVTable, kSlots);
    CheckSlots(ctx, cTSBodyPartDataFactory::kUnknownVTable, kUnknownSlots);

    Heap heap(ctx);
    for (const uint32_t face : {0u, 4u}) {
        for (const uint32_t riid : {1u, 0xa56b8f17u, 0u, 0x456b8f1du, 0xa56b8f16u}) {
            Compare(ctx, "factory lifetime", riid + face, [&](int side) {
                auto *const factory = static_cast<uint8_t *>(MakeFactory(side));
                LogFactory(factory, side);
                Ev(CallSlot<uint32_t>(factory + face, 1));
                Ev(CallSlot<uint32_t>(factory + 4, 5));
                void *out = nullptr;
                const bool answered = CallSlot<bool>(factory + face, 0, riid, &out);
                Ev(answered);
                Ev(out ? uint32_t(static_cast<uint8_t *>(out) - factory) : ~0u);
                LogFactory(factory, side);
                if (answered) Ev(CallSlot<uint32_t>(factory + face, 2));
                Ev(CallSlot<uint32_t>(factory + face, 2)); // the last reference: Compare sees a block that stays
            });
        }
    }
    Compare(ctx, "factory deleting destructor", 0, [&](int side) {
        auto *const factory = static_cast<uint8_t *>(MakeFactory(side));
        CallSlot<void *>(factory + 4, 3, 0u);
        ::operator delete(factory);
        CallSlot<void *>(static_cast<uint8_t *>(MakeFactory(side)) + 4, 3, 1u);
    });
}

DIFF_TEST(BodyPartDataFactory_CreateInstanceByType, 0xceaa30)
{
    Heap heap(ctx);
    for (const uint32_t type : {0xcccef852u, 0u, 0xaccef84cu, 0xcccef853u}) {
        for (const uint32_t riid : {1u, 0x456b8f1du, 0xaccef84cu, 0u, 0xcccef852u}) {
            Compare(ctx, "CreateInstanceByType", type ^ riid, [&](int side) {
                void *const factory = MakeFactory(side);
                void *out = nullptr;
                Ev(CallSlot<bool>(factory, 4, type, riid, &out, 7u, 8u));
                Ev(out != nullptr);
                if (auto *const data = static_cast<cTSBodyPartData *>(out)) {
                    LogVTable(data, 0, side, cTSBodyPartData::kVTable);
                    LogData(data);
                    Ev(CallSlot<uint32_t>(data, 2)); // the only reference
                }
                CallSlot<void *>(static_cast<uint8_t *>(factory) + 4, 3, 1u);
            });
        }
    }
}

DIFF_TEST(BodyPartDataFactory_ExpandPoints, 0xce7e10)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Compare(ctx, "ExpandPoints", seed, [&](int side) {
            std::mt19937 rng(seed);
            PartPointVector palette(1 + rng() % 9);
            for (PartPoint &point : palette) point = RandomPoint(rng);
            PointIndexVector indices(rng() % 12);
            for (uint16_t &index : indices) index = uint16_t(rng() % palette.size());
            PartPointVector points(rng() % 8);
            if (side) nTSCASCore::ExpandPoints(indices, &points, palette);
            else ctx.Original<void(__cdecl *)(const PointIndexVector *, PartPointVector *, const PartPointVector *)>(0xce7e10)(
                     &indices, &points, &palette);
            LogPoints(points);
        });
    }
}

// Records of every version (and none there is), whole or with a wrong marker after one of the sections, into an object that
// has points already; also records without a stream and resources without the interface.
DIFF_TEST(BodyPartDataFactory_Read, 0xcf5f50)
{
    Heap heap(ctx);
    svcfx::Globals globals;
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        Compare(ctx, "Read", seed, [&](int side) {
            std::mt19937 rng(seed);
            InstallSystem(globals);
            gFlatten = gUnlisted = false;
            gDrop = 0;
            const uint32_t version = seed % 8 == 7 ? rng() : seed % 8;
            const uint32_t wrong = rng() % 12; // which marker is wrong
            InStream stream;
            stream.answers = rng() % 16 != 0;
            stream.Put(version);
            const uint32_t count = rng() % 5;
            stream.Put(count);
            for (uint32_t i = 0; i < count; ++i) stream.Put(uint32_t(rng() % 6)); // a part may be there twice
            stream.Put(kKeye + (wrong == 0));
            if (version == 1) {
                for (uint32_t i = 0; i < count; ++i) {
                    const uint32_t points = rng() % 4;
                    stream.Put(points);
                    for (uint32_t j = 0; j < points; ++j) stream.Put(RandomPoint(rng));
                }
            } else {
                const uint16_t palette = uint16_t(1 + rng() % 6);
                stream.Put(palette);
                for (uint32_t i = 0; i < palette; ++i) stream.Put(RandomPoint(rng));
                stream.Put(kMstr + (wrong == 1));
                for (uint32_t i = 0; i < count; ++i) {
                    const uint16_t points = uint16_t(rng() % 5);
                    stream.Put(points);
                    for (uint32_t j = 0; j < points; ++j) stream.Put(uint16_t(rng() % palette));
                }
            }
            stream.Put(kData + (wrong == 2));

            void *const factory = MakeFactory(side);
            cTSBodyPartData *const data = MakeData(ctx, side);
            const PartPointVector old(3, RandomPoint(rng));
            CallSlot<void>(data, 12, 9u, &old);
            Resource resource(data);
            resource.answers = rng() % 16 != 0;
            Record record;
            record.stream = &stream;
            Ev(CallSlot<bool>(factory, 5, static_cast<cIGZUnknown *>(&resource), static_cast<cIGZUnknown *>(&record)));
            Ev(uint32_t(stream.at));
            Ev(uint32_t(stream.refs));
            LogData(data);
            CallSlot<uint32_t>(data, 2);
            CallSlot<void *>(static_cast<uint8_t *>(factory) + 4, 3, 1u);
        });
    }
}

// The folded slot 3 (0x5522d0) on this factory: it makes the resource by its record's type and reads it.
DIFF_TEST(BodyPartDataFactory_CreateInstance, 0xcf5f50)
{
    Heap heap(ctx);
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Compare(ctx, "CreateInstance", seed, [&](int side) {
            std::mt19937 rng(seed);
            InStream stream;
            stream.Put(1u).Put(1u).Put(5u).Put(kKeye).Put(1u).Put(RandomPoint(rng)).Put(kData + (rng() % 4 == 0));
            Record record;
            record.stream = &stream;
            record.key = RandomKey(rng);
            if (rng() % 4) record.key.type = cTSBodyPartData::kResourceType;
            const uint32_t riid = rng() % 4 ? cITSBodyPartData::kInterfaceId : 0x12345678u;
            void *const factory = MakeFactory(side);
            void *out = nullptr;
            Ev(CallSlot<bool>(factory, 3, static_cast<cIGZPersistDBRecord *>(&record), riid, &out, 0u, 0u));
            Ev(out != nullptr);
            if (auto *const data = static_cast<cTSBodyPartData *>(out)) {
                LogData(data);
                Ev(CallSlot<uint32_t>(data, 2));
            }
            Ev(uint32_t(stream.refs));
            CallSlot<void *>(static_cast<uint8_t *>(factory) + 4, 3, 1u);
        });
    }
}

DIFF_TEST(BodyPartDataFactory_Write, 0xcfc460)
{
    Heap heap(ctx);
    svcfx::Globals globals;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        Compare(ctx, "Write", seed, [&](int side) {
            std::mt19937 rng(seed);
            InstallSystem(globals);
            gFlatten = rng() % 2;
            gUnlisted = rng() % 4 == 0;
            gDrop = 2 + rng() % 4; // never the first part, which has a point
            void *const factory = MakeFactory(side);
            cTSBodyPartData *const data = MakeData(ctx, side);
            for (uint32_t i = 0, parts = 1 + rng() % 5; i < parts; ++i) {
                PartPointVector points(i == 0 ? 1 + rng() % 8 : rng() % 8);
                for (PartPoint &point : points) point = RandomPoint(rng);
                CallSlot<void>(data, 12, uint32_t(7 - i), &points);
            }
            OutStream stream;
            stream.answers = rng() % 16 != 0;
            Resource resource(data);
            resource.answers = rng() % 16 != 0;
            Record record;
            record.stream = &stream;
            Ev(CallSlot<bool>(factory, 6, static_cast<cIGZUnknown *>(&resource), static_cast<cIGZUnknown *>(&record)));
            Ev(uint32_t(stream.refs));
            LogData(data);
            CallSlot<uint32_t>(data, 2);
            CallSlot<void *>(static_cast<uint8_t *>(factory) + 4, 3, 1u);
        });
    }
}

// What the originals' vector::at calls throw (see the narrowings above), on our side.
DIFF_TEST(BodyPartDataFactory_OurThrows, 0xcfc460)
{
    Heap heap(ctx);
    svcfx::Globals globals;
    svcfx::ResetAll();
    InstallSystem(globals);
    gDrop = 0;
    gUnlisted = false;
    bool threw = false;
    try {
        PartPointVector points;
        nTSCASCore::ExpandPoints(PointIndexVector{0, 1}, &points, PartPointVector(1));
    } catch (const std::out_of_range &) {
        threw = true;
    }
    if (!threw) ctx.Fail("ExpandPoints takes an index past the palette");
    threw = false;
    cTSBodyPartDataFactory factory;
    cTSBodyPartData data;
    data.AddRef();
    Resource resource(&data);
    OutStream stream;
    Record record;
    record.stream = &stream;
    try {
        factory.Write(&resource, &record);
    } catch (const std::out_of_range &) {
        threw = true;
    }
    if (!threw) ctx.Fail("Write takes a body without points");
    ctx.cases += 2;
}
