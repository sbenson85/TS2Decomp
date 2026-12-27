// Differential tests for src/simantics/PrimSpatialHelpers.{h,cpp} (lane 261219d):
//   0x45c160 FixedOffset2D::FromDirection
//   0x5795f0 SpatialChecks::RotateOctantPair
//   0x546af0 SpatialChecks::GetTileWallMask
//   0x57ea20 SpatialChecks::MatchesMessageFilter
//   0x7ebb10 SpatialChecks::CheckSlotAttachment
//   0x7e8aa0 SpatialChecks::CanSnapIntoSlot
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "rz/RZAutoRef.h"
#include "scoped_restore.h"
#include "simantics/PrimSpatialHelpers.h"
#include "world/SnapState.h"
#include "world/WorldHeights.h"
#include "world/WorldTileMath.h"

#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <limits>
#include <random>
#include <vector>

namespace {

using primspatial::FixedOffset2D;
using primspatial::SpatialChecks;

struct FakeObj {
    void **vtable;
};

struct CallLog {
    std::vector<uint32_t> entries;
    void Clear() { entries.clear(); }
    void Push(std::initializer_list<uint32_t> vals) { entries.insert(entries.end(), vals); }
};

CallLog gLog;

uint32_t PickU32(std::mt19937 &rng, std::initializer_list<uint32_t> values)
{
    return values.begin()[rng() % values.size()];
}

uint32_t Bits(float f)
{
    uint32_t v;
    std::memcpy(&v, &f, sizeof(v));
    return v;
}

float AsFloat(uint32_t v)
{
    float f;
    std::memcpy(&f, &v, sizeof(f));
    return f;
}

uint32_t JunkAl(std::mt19937 &rng, bool nonzero)
{
    return (rng() & ~0xffu) | (nonzero ? (1u + rng() % 255u) : 0u);
}

uint32_t Junk16(std::mt19937 &rng, uint16_t low)
{
    return (rng() & 0xffff0000u) | low;
}

void SameVec(difftest::Context &ctx, const std::vector<uint32_t> &a, const std::vector<uint32_t> &b, const char *label,
             uint32_t seed)
{
    if (a.size() != b.size()) {
        ctx.Fail("%s seed %u: size orig=%zu ours=%zu", label, seed, a.size(), b.size());
        return;
    }
    for (size_t i = 0; i < a.size(); ++i) {
        if (a[i] != b[i]) {
            ctx.Fail("%s seed %u: word[%zu] orig=0x%08x ours=0x%08x", label, seed, i, a[i], b[i]);
            return;
        }
    }
}

// ---- 0x546af0 GetTileWallMask ----

struct WallFixture {
    void *worldVt[64]{};
    void *partVt[64]{};
    FakeObj world{worldVt};
    FakeObj parts{partVt};
    uint32_t wallBits = 0;
    std::mt19937 *rng = nullptr;
};

WallFixture *gWallFx = nullptr;

void *__fastcall WallGetPartitions(void *self, void *)
{
    gLog.Push({0x1039u, self == &gWallFx->world ? 1u : 2u});
    return &gWallFx->parts;
}

uint32_t __fastcall WallOnCellEdge(void *self, void *, const uint32_t *query)
{
    gLog.Push({0x2043u, self == &gWallFx->parts ? 1u : 2u, query[0], query[1], query[2], query[3]});
    const bool hit = (gWallFx->wallBits & query[3]) != 0;
    return JunkAl(*gWallFx->rng, hit);
}

// ---- 0x57ea20 MatchesMessageFilter ----

struct FilterFixture {
    void *objVt[160]{};
    void *worldVt[64]{};
    void *partVt[96]{};
    FakeObj obj{objVt};
    FakeObj world{worldVt};
    FakeObj parts{partVt};
    uint32_t ownerId = 0;
    uint32_t category = 0;
    uint8_t tileBytes[3]{};
    uint32_t room = 0;
};

FilterFixture *gFilterFx = nullptr;

uint32_t __fastcall FilterGetOwnerId(void *self, void *)
{
    gLog.Push({0x3131u, self == &gFilterFx->obj ? 1u : 2u});
    return gFilterFx->ownerId;
}

uint32_t __fastcall FilterGetCategory(void *self, void *)
{
    gLog.Push({0x3036u, self == &gFilterFx->obj ? 1u : 2u});
    return gFilterFx->category;
}

uint8_t *__fastcall FilterGetTileBytes(void *self, void *, uint8_t *out)
{
    gLog.Push({0x3101u, self == &gFilterFx->obj ? 1u : 2u});
    out[0] = gFilterFx->tileBytes[0];
    out[1] = gFilterFx->tileBytes[1];
    out[2] = gFilterFx->tileBytes[2];
    return out;
}

void *__fastcall FilterGetPartitions(void *self, void *)
{
    gLog.Push({0x3039u, self == &gFilterFx->world ? 1u : 2u});
    return &gFilterFx->parts;
}

uint32_t __fastcall FilterGetRoomAtPos(void *self, void *, const uint32_t *pos, uint32_t kind, uint32_t flag)
{
    gLog.Push({0x3080u, self == &gFilterFx->parts ? 1u : 2u, pos[0], pos[1], pos[2], kind, flag});
    return gFilterFx->room;
}

// ---- 0x7ebb10 CheckSlotAttachment / 0x7e8aa0 CanSnapIntoSlot ----

struct SnapFixture {
    void *objVt[256]{};
    void *contVt[256]{};
    void *parentVt[256]{};
    void *slotVt[32]{};
    void *faceVt[16]{};

    FakeObj obj{objVt};
    FakeObj cont{contVt};
    FakeObj parent{parentVt};
    FakeObj slot{slotVt};
    FakeObj face{faceVt};
    uint8_t fakeState[0x20]{};

    bool hasSlot = true;
    int32_t occupantCall = 0;
    uint32_t occupantFirst = 0;
    uint32_t occupantSecond = 0;
    uint32_t placementFlags = 0;
    uint32_t maskForKind = 0;
    uint32_t objId = 1;
    uint32_t contId = 2;
    uint32_t parentId = 3;
    int32_t chainLen = 1;
    uint32_t objKind = 0;
    uint32_t slotCount = 1;
    uint32_t attrObj1B = 0;
    uint32_t attrObj04 = 0;
    uint32_t attrCont1C = 0;
    uint32_t attrCont01 = 0;
    uint32_t notifyRet = 0;
    uint32_t contArg0 = 0;
    bool hasMultiTile = false;
    uint32_t qiRet = 0;
    float slotOffset[3]{};
    float defKey1[3]{};
    float defKey2[3]{};
    int32_t defKeyCalls = 0;
    uint32_t groundLevel = 0;
    uint32_t attachRet = 1;
};

SnapFixture *gSnapFx = nullptr;

uint32_t NormObj(const void *p)
{
    if (!p) return 0;
    if (p == &gSnapFx->obj) return 1;
    if (p == &gSnapFx->cont) return 2;
    if (p == &gSnapFx->parent) return 3;
    if (p == &gSnapFx->slot) return 4;
    if (p == &gSnapFx->face) return 5;
    if (p == gSnapFx->fakeState) return 6;
    return 99;
}

void *__fastcall SnapGetSlot(void *self, void *, int32_t index)
{
    gLog.Push({0x4068u, NormObj(self), static_cast<uint32_t>(index)});
    return gSnapFx->hasSlot ? &gSnapFx->slot : nullptr;
}

uint32_t __fastcall SnapGetOccupant(void *self, void *)
{
    gLog.Push({0x4104u, NormObj(self)});
    return (gSnapFx->occupantCall++ == 0) ? gSnapFx->occupantFirst : gSnapFx->occupantSecond;
}

uint32_t __fastcall SnapGetPlacementFlags(void *self, void *)
{
    gLog.Push({0x4105u, NormObj(self)});
    return gSnapFx->placementFlags;
}

uint32_t __fastcall SnapGetMaskForKind(void *self, void *, uint32_t kind)
{
    gLog.Push({0x4111u, NormObj(self), kind});
    return gSnapFx->maskForKind;
}

uint32_t __fastcall SnapGetObjectId(void *self, void *)
{
    gLog.Push({0x4047u, NormObj(self)});
    if (self == &gSnapFx->obj) return gSnapFx->objId;
    if (self == &gSnapFx->cont) return gSnapFx->contId;
    if (self == &gSnapFx->parent) return gSnapFx->parentId;
    return 0;
}

uint32_t __fastcall SnapObjectKind(void *self, void *)
{
    gLog.Push({0x4098u, NormObj(self)});
    return gSnapFx->objKind;
}

uint32_t __fastcall SnapGetSlotCount(void *self, void *)
{
    gLog.Push({0x4066u, NormObj(self)});
    return gSnapFx->slotCount;
}

uint32_t __fastcall SnapGetAttribute(void *self, void *, uint32_t index)
{
    gLog.Push({0x4013u, NormObj(self), index});
    if (self == &gSnapFx->obj) {
        if (index == 0x1bu) return gSnapFx->attrObj1B;
        if (index == 0x04u) return gSnapFx->attrObj04;
    } else if (self == &gSnapFx->cont) {
        if (index == 0x1cu) return gSnapFx->attrCont1C;
        if (index == 0x01u) return gSnapFx->attrCont01;
    }
    return 0;
}

void *__fastcall SnapGetLinkedObject(void *self, void *)
{
    gLog.Push({0x4071u, NormObj(self)});
    if (self == &gSnapFx->cont && gSnapFx->chainLen >= 2) return &gSnapFx->parent;
    return nullptr;
}

uint32_t __fastcall SnapNotifyEvent(void *self, void *, uint32_t kind, uint32_t subject, const uint16_t *payload,
                                    uint32_t arg3, uint32_t arg4)
{
    uint32_t w0 = 0, w1 = 0;
    std::memcpy(&w0, payload, 4);
    std::memcpy(&w1, payload + 2, 4);
    gLog.Push({0x4238u, NormObj(self), kind, subject, w0, w1, arg3, arg4});
    return gSnapFx->notifyRet;
}

uint32_t __fastcall SnapGetArg(void *self, void *, uint32_t index)
{
    gLog.Push({0x4019u, NormObj(self), index});
    return gSnapFx->contArg0;
}

uint32_t __fastcall SnapAddRef(void *self, void *)
{
    gLog.Push({0x4001u, NormObj(self)});
    return 1;
}

uint32_t __fastcall SnapRelease(void *self, void *)
{
    gLog.Push({0x4002u, NormObj(self)});
    return 0;
}

uint32_t __fastcall SnapQueryInterface(void *self, void *, uint32_t iid, void **out)
{
    gLog.Push({0x4000u, NormObj(self), iid});
    if (gSnapFx->hasMultiTile) *out = &gSnapFx->face;
    return gSnapFx->qiRet;
}

uint32_t __fastcall SnapFaceRelease(void *self, void *)
{
    gLog.Push({0x4202u, NormObj(self)});
    return 0;
}

float *__fastcall SnapGetSlotOffset(void *self, void *, float *out, uint32_t index)
{
    gLog.Push({0x4075u, NormObj(self), index});
    std::memcpy(out, gSnapFx->slotOffset, sizeof(gSnapFx->slotOffset));
    return out;
}

void *__fastcall SnapGetDefKey(void *self, void *, float *out)
{
    gLog.Push({0x4042u, NormObj(self)});
    const float *src = (gSnapFx->defKeyCalls++ == 0 && gSnapFx->hasMultiTile) ? gSnapFx->defKey1 : gSnapFx->defKey2;
    std::memcpy(out, src, 12);
    return out;
}

float *__cdecl StandWithGroundHeight(float *out, const float *in)
{
    gLog.Push({0x7dddc0u, Bits(in[0]), Bits(in[1]), Bits(in[2])});
    out[0] = in[0];
    out[1] = in[1];
    out[2] = AsFloat(Bits(in[2]) ^ 1u);
    return out;
}

void __fastcall StandStateAdd(void *self, void *, const ObjectPlacement::SnapErrorReport *report)
{
    const auto &pos = report->Position();
    gLog.Push({0x7f0720u, NormObj(self), static_cast<uint32_t>(report->Code()), Bits(pos.x), Bits(pos.y), Bits(pos.z),
               NormObj(report->Object()), report->GetKind()});
}

uint32_t *__cdecl StandWithLevelOfGround(uint32_t *out, const uint32_t *in)
{
    gLog.Push({0x7ddd90u, in[0], in[1], in[2]});
    out[0] = Bits(AsFloat(in[0]) + 0.25f);
    out[1] = Bits(AsFloat(in[1]) - 0.5f);
    out[2] = gSnapFx->groundLevel;
    return out;
}

uint32_t __cdecl StandCheckSlotAttachment(void *obj, const uint32_t *pos, void *cont, int32_t slot, void *state)
{
    gLog.Push({0x7ebb10u, NormObj(obj), pos[0], pos[1], pos[2], NormObj(cont), static_cast<uint32_t>(slot),
               NormObj(state)});
    return gSnapFx->attachRet;
}

void WireSnap(SnapFixture &fx)
{
    fx.objVt[0] = reinterpret_cast<void *>(&SnapQueryInterface);
    fx.objVt[1] = reinterpret_cast<void *>(&SnapAddRef);
    fx.objVt[2] = reinterpret_cast<void *>(&SnapRelease);
    fx.objVt[13] = reinterpret_cast<void *>(&SnapGetAttribute);
    fx.objVt[47] = reinterpret_cast<void *>(&SnapGetObjectId);
    fx.objVt[98] = reinterpret_cast<void *>(&SnapObjectKind);

    fx.contVt[1] = reinterpret_cast<void *>(&SnapAddRef);
    fx.contVt[2] = reinterpret_cast<void *>(&SnapRelease);
    fx.contVt[13] = reinterpret_cast<void *>(&SnapGetAttribute);
    fx.contVt[19] = reinterpret_cast<void *>(&SnapGetArg);
    fx.contVt[42] = reinterpret_cast<void *>(&SnapGetDefKey);
    fx.contVt[47] = reinterpret_cast<void *>(&SnapGetObjectId);
    fx.contVt[66] = reinterpret_cast<void *>(&SnapGetSlotCount);
    fx.contVt[68] = reinterpret_cast<void *>(&SnapGetSlot);
    fx.contVt[71] = reinterpret_cast<void *>(&SnapGetLinkedObject);
    fx.contVt[75] = reinterpret_cast<void *>(&SnapGetSlotOffset);
    fx.contVt[238] = reinterpret_cast<void *>(&SnapNotifyEvent);

    fx.parentVt[47] = reinterpret_cast<void *>(&SnapGetObjectId);
    fx.parentVt[71] = reinterpret_cast<void *>(&SnapGetLinkedObject);

    fx.slotVt[4] = reinterpret_cast<void *>(&SnapGetOccupant);
    fx.slotVt[5] = reinterpret_cast<void *>(&SnapGetPlacementFlags);
    fx.slotVt[11] = reinterpret_cast<void *>(&SnapGetMaskForKind);

    fx.faceVt[2] = reinterpret_cast<void *>(&SnapFaceRelease);
}

} // namespace

DIFF_TEST(SimAnticsSpatial_FixedOffset2D, 0x45c160)
{
    using Fn = int32_t *(__thiscall *)(void *, int32_t);
    auto original = ctx.Original<Fn>(0x45c160);
    std::mt19937 rng(0x45c160u);
    const int32_t dirs[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 15, -1, -2, -7, -8, -9, (std::numeric_limits<int32_t>::min)(),
                            (std::numeric_limits<int32_t>::max)()};
    for (uint32_t i = 0; i < 64; ++i) {
        const int32_t dir = (i < std::size(dirs)) ? dirs[i] : static_cast<int32_t>(rng());
        FixedOffset2D out[2];
        int32_t *ret[2];
        const int32_t junkX = static_cast<int32_t>(rng());
        const int32_t junkY = static_cast<int32_t>(rng());
        out[0] = {junkX, junkY};
        out[1] = {junkX, junkY};
        ret[0] = original(&out[0], dir);
        ret[1] = reinterpret_cast<int32_t *>(out[1].FromDirection(dir));
        if (ret[0] != &out[0].mX || ret[1] != &out[1].mX || out[0].mX != out[1].mX || out[0].mY != out[1].mY) {
            ctx.Fail("FixedOffset2D dir=%d: orig=(%d,%d) ours=(%d,%d)", dir, out[0].mX, out[0].mY, out[1].mX,
                     out[1].mY);
            return;
        }
    }
}

DIFF_TEST(SimAnticsSpatial_RotateOctantPair, 0x5795f0)
{
    using Fn = void(__cdecl *)(int32_t, int32_t *, int32_t *);
    auto original = ctx.Original<Fn>(0x5795f0);
    std::mt19937 rng(0x5795f0u);
    const int32_t octants[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 10, -1, -2, -4, -6, -8, (std::numeric_limits<int32_t>::min)(),
                               (std::numeric_limits<int32_t>::max)()};
    for (uint32_t i = 0; i < 200; ++i) {
        const int32_t oct = (i < std::size(octants)) ? octants[i] : static_cast<int32_t>(rng());
        const int32_t a = (i < 16 && i % 4 == 0) ? (std::numeric_limits<int32_t>::min)()
                          : (i % 5 == 0)         ? static_cast<int32_t>(i) - 10
                                                 : static_cast<int32_t>(rng() % 1000) - 500;
        const int32_t b = (i < 16 && i % 4 == 2) ? (std::numeric_limits<int32_t>::min)()
                          : (i % 7 == 0)         ? 0
                                                 : static_cast<int32_t>(rng() % 1000) - 500;
        const bool alias = (i % 9 == 0);
        int32_t x[2] = {a, a}, y[2] = {b, b};
        original(oct, &x[0], alias ? &x[0] : &y[0]);
        SpatialChecks::RotateOctantPair(oct, &x[1], alias ? &x[1] : &y[1]);
        if (x[0] != x[1] || (!alias && y[0] != y[1])) {
            ctx.Fail("RotateOctantPair oct=%d alias=%d: orig=(%d,%d) ours=(%d,%d)", oct, alias, x[0], y[0], x[1],
                     y[1]);
            return;
        }
    }
}

DIFF_TEST(SimAnticsSpatial_GetTileWallMask, 0x546af0)
{
    using Fn = uint32_t(__cdecl *)(const uint8_t *, int32_t);
    auto original = ctx.Original<Fn>(0x546af0);
    const ScopedRestore restoreCell(*ctx.image.At<void *>(0x10cc298));
    WallFixture fx;
    fx.worldVt[39] = reinterpret_cast<void *>(&WallGetPartitions);
    fx.partVt[43] = reinterpret_cast<void *>(&WallOnCellEdge);
    gWallFx = &fx;
    std::mt19937 rng(0x546af0u);
    const int32_t dirs[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, -1, -2, -3, -4, -5, -6, -7, -8,
                            (std::numeric_limits<int32_t>::min)(), (std::numeric_limits<int32_t>::max)()};
    for (uint32_t seed = 0; seed < 512; ++seed) {
        const uint8_t tile[3] = {static_cast<uint8_t>(rng()), static_cast<uint8_t>(rng()), static_cast<uint8_t>(rng())};
        const int32_t dir = (seed < std::size(dirs)) ? dirs[seed] : static_cast<int32_t>(rng() % 33) - 16;
        fx.wallBits = ((seed & 1u) ? 2u : 0u) | ((seed & 2u) ? 4u : 0u) | ((seed & 4u) ? 8u : 0u) |
                      ((seed & 8u) ? 16u : 0u) | ((seed & 16u) ? 32u : 0u);
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 callRng(seed * 97u + 13u);
            fx.rng = &callRng;
            *ctx.image.At<void *>(0x10cc298) = &fx.world;
            gLog.Clear();
            const uint32_t ret = side == 0 ? original(tile, dir) : SpatialChecks::GetTileWallMask(tile, dir);
            out[side] = gLog.entries;
            out[side].push_back(0xeeeeu);
            out[side].push_back(ret);
        }
        SameVec(ctx, out[0], out[1], "GetTileWallMask", seed);
    }
    gWallFx = nullptr;
}

DIFF_TEST(SimAnticsSpatial_MatchesMessageFilter, 0x57ea20)
{
    using Fn = uint32_t(__cdecl *)(void *, uint32_t, int32_t, int32_t);
    auto original = ctx.Original<Fn>(0x57ea20);
    const ScopedRestore restoreCell(*ctx.image.At<void *>(0x10cc45c));
    FilterFixture fx;
    fx.objVt[36] = reinterpret_cast<void *>(&FilterGetCategory);
    fx.objVt[101] = reinterpret_cast<void *>(&FilterGetTileBytes);
    fx.objVt[131] = reinterpret_cast<void *>(&FilterGetOwnerId);
    fx.worldVt[39] = reinterpret_cast<void *>(&FilterGetPartitions);
    fx.partVt[80] = reinterpret_cast<void *>(&FilterGetRoomAtPos);
    gFilterFx = &fx;
    std::mt19937 rng(0x57ea20u);
    const uint32_t kinds[] = {0, 1, 2, 3, 4, 5, 0xffffffffu};
    const uint16_t words[] = {0, 1, 0x7fff, 0x8000, 0xffff};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        const uint32_t kind = kinds[seed % std::size(kinds)];
        const uint16_t ownerLow = words[rng() % std::size(words)];
        const uint16_t catLow = words[rng() % std::size(words)];
        fx.ownerId = Junk16(rng, ownerLow);
        fx.category = Junk16(rng, catLow);
        const int16_t cmpOwner = (rng() % 2 == 0) ? static_cast<int16_t>(ownerLow)
                                                  : static_cast<int16_t>(words[rng() % std::size(words)]);
        const int32_t cmpCat = (rng() % 2 == 0) ? static_cast<int32_t>(static_cast<int16_t>(catLow))
                                                : static_cast<int32_t>(rng() % 3 == 0 ? 0x10000 | catLow : rng());
        fx.tileBytes[0] = static_cast<uint8_t>(rng());
        fx.tileBytes[1] = static_cast<uint8_t>(rng());
        fx.tileBytes[2] = static_cast<uint8_t>(rng());
        fx.room = PickU32(rng, {0u, 1u, 0xffffu, 0x10000u, 0x1234u, 0xabcd0000u});
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            *ctx.image.At<void *>(0x10cc45c) = &fx.world;
            gLog.Clear();
            const uint32_t ret =
                side == 0 ? original(&fx.obj, kind, static_cast<int32_t>(Junk16(rng, static_cast<uint16_t>(cmpOwner))),
                                     cmpCat)
                          : uint32_t(SpatialChecks::MatchesMessageFilter(reinterpret_cast<ifaces::cTSObject *>(&fx.obj),
                                                                         kind, cmpOwner, cmpCat));
            out[side] = gLog.entries;
            out[side].push_back(0xeeeeu);
            out[side].push_back(ret & 0xffu);
        }
        SameVec(ctx, out[0], out[1], "MatchesMessageFilter", seed);
    }
    gFilterFx = nullptr;
}

DIFF_TEST(SimAnticsSpatial_CheckSlotAttachment, 0x7ebb10)
{
    using Fn = uint32_t(__cdecl *)(void *, const float *, void *, int32_t, void *);
    auto original = ctx.Original<Fn>(0x7ebb10);
    shape::StandIn r1{0x7dddc0u, &worldmath::WithGroundHeight, &StandWithGroundHeight};
    shape::StandIn r2{0x7f0720u, &ObjectPlacement::SnapState::Add, &StandStateAdd};

    SnapFixture fx;
    WireSnap(fx);
    gSnapFx = &fx;
    std::mt19937 rng(0x7ebb10u);
    const uint16_t ids[] = {0, 1, 2, 0x7fff, 0x8000, 0xffff};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        const bool withState = (rng() % 3 != 0);
        fx.hasSlot = (rng() % 8 != 0);
        const uint16_t oid = ids[rng() % std::size(ids)];
        const uint16_t cid = (rng() % 3 == 0) ? oid : ids[rng() % std::size(ids)];
        const uint16_t pid = (rng() % 3 == 0) ? oid : ids[rng() % std::size(ids)];
        fx.objId = Junk16(rng, oid);
        fx.contId = Junk16(rng, cid);
        fx.parentId = Junk16(rng, pid);
        fx.occupantFirst = Junk16(rng, (rng() % 2 == 0) ? 0 : (rng() % 2 == 0 ? oid : cid));
        fx.occupantSecond = Junk16(rng, (rng() % 2 == 0) ? oid : cid);
        fx.placementFlags = PickU32(rng, {0u, 1u, 2u, 4u, 0x80000000u});
        fx.maskForKind = PickU32(rng, {0u, 1u, 2u, 0x8000u, 0xffffu, 0x10000u, 0xffffffffu});
        fx.attrObj04 = Junk16(rng, static_cast<uint16_t>(PickU32(rng, {0u, 1u, 2u, 0x8000u, 0xffffu})));
        fx.attrObj1B = Junk16(rng, static_cast<uint16_t>(PickU32(rng, {0u, 1u, 5u, 0x7fffu, 0x8000u, 0xffffu})));
        fx.attrCont1C = Junk16(rng, static_cast<uint16_t>(PickU32(rng, {0u, 1u, 5u, 0x7fffu, 0x8000u, 0xffffu})));
        fx.chainLen = static_cast<int32_t>(1 + (rng() % 2));
        fx.objKind = rng();
        fx.slotCount = rng();
        fx.notifyRet = JunkAl(rng, rng() % 3 == 0);
        fx.contArg0 = Junk16(rng, static_cast<uint16_t>(PickU32(rng, {0u, 1u, 0x42u, 0x8000u, 0xffffu})));
        const float pos[3] = {static_cast<float>(int32_t(rng() % 200) - 100),
                              static_cast<float>(int32_t(rng() % 200) - 100),
                              AsFloat(PickU32(rng, {0u, 1u, 0xffffffffu}))};
        const int32_t slotIdx = static_cast<int32_t>(PickU32(rng, {0u, 1u, 0xffffu, 0x10001u, 0xffffffffu}));
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            fx.occupantCall = 0;
            gLog.Clear();
            void *statePtr = withState ? fx.fakeState : nullptr;
            const uint32_t ret =
                side == 0 ? original(&fx.obj, pos, &fx.cont, slotIdx, statePtr)
                          : uint32_t(SpatialChecks::CheckSlotAttachment(
                                reinterpret_cast<ifaces::cTSObject *>(&fx.obj), pos,
                                reinterpret_cast<ifaces::cTSObject *>(&fx.cont), slotIdx,
                                reinterpret_cast<ObjectPlacement::SnapState *>(statePtr)));
            out[side] = gLog.entries;
            out[side].push_back(0xeeeeu);
            out[side].push_back(ret & 0xffu);
        }
        SameVec(ctx, out[0], out[1], "CheckSlotAttachment", seed);
    }
    gSnapFx = nullptr;
}

DIFF_TEST(SimAnticsSpatial_CanSnapIntoSlot, 0x7e8aa0)
{
    using Fn = uint32_t(__cdecl *)(void *, void *, uint32_t, void *);
    auto original = ctx.Original<Fn>(0x7e8aa0);
    shape::StandIn r1{0x7dddc0u, &worldmath::WithGroundHeight, &StandWithGroundHeight};
    shape::StandIn r2{0x7f0720u, &ObjectPlacement::SnapState::Add, &StandStateAdd};
    shape::StandIn r3{0x7ddd90u, &worldheights::WithLevelOfGround, &StandWithLevelOfGround};
    shape::StandIn r4{0x7ebb10u, &SpatialChecks::CheckSlotAttachment, &StandCheckSlotAttachment};

    SnapFixture fx;
    WireSnap(fx);
    gSnapFx = &fx;
    std::mt19937 rng(0x7e8aa0u);
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        const bool withState = (rng() % 3 != 0);
        fx.hasMultiTile = (rng() % 2 == 0);
        fx.qiRet = JunkAl(rng, fx.hasMultiTile);
        fx.attrCont01 = Junk16(rng, static_cast<uint16_t>(rng() % 16));
        for (int k = 0; k < 3; ++k) {
            fx.slotOffset[k] = static_cast<float>(int32_t(rng() % 100) - 50) * 0.25f;
            fx.defKey1[k] = static_cast<float>(int32_t(rng() % 100) - 50) * 0.5f;
            fx.defKey2[k] = static_cast<float>(int32_t(rng() % 100) - 50) * 0.5f;
        }
        fx.groundLevel = PickU32(rng, {0u, 1u, 2u, 0xffffffffu});
        fx.attachRet = (rng() & ~0xffu) | (rng() % 2u);
        const uint32_t slotIdx = PickU32(rng, {0u, 1u, 7u, 0x12345678u});
        std::vector<uint32_t> out[2];
        for (int side = 0; side < 2; ++side) {
            fx.defKeyCalls = 0;
            gLog.Clear();
            void *statePtr = withState ? fx.fakeState : nullptr;
            const uint32_t ret =
                side == 0 ? original(&fx.obj, &fx.cont, slotIdx, statePtr)
                          : uint32_t(SpatialChecks::CanSnapIntoSlot(
                                reinterpret_cast<ifaces::cTSObject *>(&fx.obj),
                                reinterpret_cast<ifaces::cTSObject *>(&fx.cont), slotIdx,
                                reinterpret_cast<ObjectPlacement::SnapState *>(statePtr)));
            out[side] = gLog.entries;
            out[side].push_back(0xeeeeu);
            out[side].push_back(ret & 0xffu);
        }
        SameVec(ctx, out[0], out[1], "CanSnapIntoSlot", seed);
    }
    gSnapFx = nullptr;
}
