// Differential tests for small world and lot helpers: the support change broadcast (src/world/WorldSupportChange.h), the
// menu gather's global (src/world/GlobalMenuSim.h), and a curve's points (src/world/CurvePoints.h).
//
// The broadcast runs on a fake object, world database and message server. The server reads the message and the data it
// carries while they are alive; everything else is compared through the call log. Directed by the generator: no object, an
// object that supports no floor, a position outside the world, both directions, and object ids that are negative.
//
// Narrowing: the original's allocation is never made to fail: it would go on to call SetType on the null message, where
// ours throws.
#include "difftest.h"
#include "logging_property_set.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"
#include "world/CurvePoints.h"
#include "world/GlobalMenuSim.h"
#include "world/WorldMessageData.h"
#include "world/WorldSupportChange.h"
#include "world/cWorldDB.h"

#include <cstring>
#include <random>
#include <vector>

namespace {

using svcfx::Blob;
using svcfx::Ev;

constexpr uint32_t kWorldDBCell = 0x10cc298;
constexpr uint32_t kSupportChangedVtable = 0xdd36d4;

const void *OurSupportChangedVtable()
{
    const nTSWorld::cSupportChanged change(false, nTSWorld::cSupportChanged::kObject, 0, 0, 0, 0, 0);
    const void *vtable;
    std::memcpy(&vtable, static_cast<const void *>(&change), sizeof(vtable));
    return vtable;
}
const vtpair::Entry kWorldLotPairs[] = {{"nTSWorld::cSupportChanged", kSupportChangedVtable, &OurSupportChangedVtable}};
REGISTER_VT_PAIRS(kWorldLotPairs);

int gPosted = 0, gOfUnknownClass = 0; // the changes the server saw, and those that were no cSupportChanged

// cTSObject with the two slots the broadcast asks (svcfx's fakes have fewer slots than it needs).
class FakeObject {
public:
    FakeObject(uint32_t supportsFloor, uint32_t objectId) : mSupportsFloor(supportsFloor), mObjectId(objectId)
    {
        for (void *&slot : mSlots) slot = reinterpret_cast<void *>(&Unexpected);
        mSlots[47] = reinterpret_cast<void *>(&GetObjectId);
        mSlots[116] = reinterpret_cast<void *>(&IsKind5Object);
    }
    ifaces::cTSObject *Object() { return reinterpret_cast<ifaces::cTSObject *>(this); }

private:
    static void Unexpected() { std::abort(); }
    static uint32_t __fastcall GetObjectId(FakeObject *self) { return Ev(0x47), self->mObjectId; }
    static uint32_t __fastcall IsKind5Object(FakeObject *self) { return Ev(0x116), self->mSupportsFloor; }

    void **mVtable = mSlots;
    void *mSlots[120];
    uint32_t mSupportsFloor; // al answers, the rest is junk
    uint32_t mObjectId;      // ax answers, the rest is junk
};

// MessageSend: what the message says and the data it carries, while both are alive.
uint32_t __fastcall LogSupportMessage(svcfx::Obj *, void *, const uint32_t *message)
{
    svcfx::LogMessage(uint32_t(reinterpret_cast<uintptr_t>(message)));
    const auto *change = reinterpret_cast<const uint32_t *>(uintptr_t(message[9]));
    if (!change) return 0;
    ++gPosted;
    gOfUnknownClass += !vtpair::IsTable(change[0], kSupportChangedVtable);
    Ev(change[1]);        // references
    Ev(change[2] & 0xff); // added
    for (int i = 3; i < 7; ++i) Ev(change[i]);
    Ev(change[7] & 0xff); // segments
    Ev(change[8]);
    return 0;
}

using PostFn = void(__stdcall *)(ifaces::cTSObject *, const nTSWorld::WorldPoint *, uint32_t);

Blob RunPost(PostFn post, uint32_t seed)
{
    std::mt19937 rng(seed);
    svcfx::ResetAll();
    svcfx::Globals globals;
    globals.Set(kWorldDBCell, &svcfx::F(1));
    globals.Set(svcfx::kMessageServerCell, &svcfx::F(2));
    svcfx::F(1).Values("d"); // the answer of IsInWorldPoint, junk above al
    svcfx::F(1).value[0] = (rng() << 8) | (rng() % 5 ? 1 : 0);
    svcfx::F(1).Set(69, "x", 0, [](svcfx::Obj *self, uint32_t *a) -> uint32_t {
        for (int i = 0; i < 3; ++i) Ev(reinterpret_cast<const uint32_t *>(uintptr_t(a[0]))[i]);
        return self->value[0];
    });
    svcfx::UseAsMessageServer(svcfx::F(2));
    svcfx::F(2).table[3] = reinterpret_cast<void *>(&LogSupportMessage);

    FakeObject object((rng() << 8) | (rng() % 5 ? 1 : 0), rng());
    nTSWorld::WorldPoint position;
    for (float *const at : {&position.x, &position.y}) {
        *at = float(int32_t(rng() % 4000) - 500) / 16.0f;
        if (rng() % 4 == 0) *at = float(int32_t(rng() % 140) - 4); // a tile's corner
    }
    position.level = int32_t(rng() % 8) - 2;
    const uint32_t added = (rng() << 8) | (rng() & 1);
    post(rng() % 12 ? object.Object() : nullptr, &position, added);
    svcfx::CaptureFakes(svcfx::gEv);
    return svcfx::gEv;
}

using GetPointsFn = void(__thiscall *)(const startupobj::ZeroedVector20 *, std::vector<startupobj::CurvePoint> *);

Blob RunGetPoints(GetPointsFn getPoints, uint32_t seed)
{
    std::mt19937 rng(seed);
    startupobj::ZeroedVector20 curve{};
    curve.items.resize(rng() % 12);
    for (startupobj::Element20 &item : curve.items) {
        uint32_t words[5];
        for (uint32_t &word : words) word = rng();
        std::memcpy(&item, words, sizeof(item));
    }
    // The count usually is the number of points; the reader goes by it, not by the vector.
    curve.count = int32_t(rng() % 4 ? curve.items.size() : rng() % (curve.items.size() + 1));
    // Points left from before: fewer, as many or more than the curve has.
    std::vector<startupobj::CurvePoint> points(rng() % 3 ? rng() % 16 : size_t(curve.count));
    for (startupobj::CurvePoint &point : points) point = {float(rng() % 100), float(rng() % 100)};
    getPoints(&curve, &points);

    Blob result{uint32_t(points.size()), uint32_t(curve.items.size()), uint32_t(curve.count)};
    for (const startupobj::CurvePoint &point : points) {
        uint32_t words[2];
        std::memcpy(words, &point, sizeof(words));
        result.insert(result.end(), words, words + 2);
    }
    for (const startupobj::Element20 &item : curve.items) {
        uint32_t words[5];
        std::memcpy(words, &item, sizeof(words));
        result.insert(result.end(), words, words + 5);
    }
    return result;
}

} // namespace

DIFF_TEST(WorldLotHelpers_PostObjectSupportChange, 0x5416a0)
{
    svcfx::AllocatorScope allocator;
    propfx::ImageHeap heap;
    const auto ours = reinterpret_cast<PostFn>(&nTSWorld::PostObjectSupportChange);
    for (uint32_t seed = 0; seed < 3000; ++seed)
        svcfx::Same(ctx, RunPost(ctx.Original<PostFn>(0x5416a0), seed), RunPost(ours, seed), "PostObjectSupportChange", seed);
    ++ctx.cases;
    if (!gPosted || gOfUnknownClass) ctx.Fail("%d of %d changes posted are no cSupportChanged", gOfUnknownClass, gPosted);
}

DIFF_TEST(WorldLotHelpers_ClearGlobalMenuSim, 0x4519b0)
{
    uint32_t sim = 0;
    const auto clear = [&](void(__cdecl * run)()) {
        svcfx::Globals globals;
        globals.Set(0x10da960, &sim);
        run();
        return GlobalMenuSim() == nullptr;
    };
    ++ctx.cases;
    if (!clear(ctx.Original<void(__cdecl *)()>(0x4519b0))) ctx.Fail("the original leaves the gather");
    if (!clear(&ClearGlobalMenuSim)) ctx.Fail("ours leaves the gather");
}

DIFF_TEST(WorldLotHelpers_GetCurvePoints, 0xc0a727)
{
    propfx::ImageHeap heap;
    const auto ours = reinterpret_cast<GetPointsFn>(&CurvePointsAdapters::GetCurvePoints);
    for (uint32_t seed = 0; seed < 2000; ++seed)
        svcfx::Same(ctx, RunGetPoints(ctx.Original<GetPointsFn>(0xc0a727), seed), RunGetPoints(ours, seed), "GetCurvePoints",
                    seed);
}
