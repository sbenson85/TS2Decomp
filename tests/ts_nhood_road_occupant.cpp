// Differential tests for neighbourhood road occupants (lane 261216f):
//   - cTSNHoodRoadOccupant (0x558990, 0x558af0, 0x558ca0, 0x559e60/0x559ea9, 0x559c60, 0x15e510, 0x55a940/0x55aa3a,
//     0x558e50, 0x558d80, 0x55a730, 0x5598e0, 0x55a5e0, 0x16e970, 0x1fc130, 0x1dff70, 0x55a7a0, 0x559930, 0x55a560,
//     0x558d70, 0x558d10, 0x559d60, 0x559340, 0x55a580, 0x559d40, 0x559cf0, 0x5592c0, 0x55a250, 0x55a7c0, 0x559c80,
//     0x3736c0, 0x559950)
//   - cTSNHoodRoadOccupantWithModel (0x558a10, 0x558cd0, 0x559ec0/0x559f33/0x559f3b, 0x559c70, 0x15e570,
//     0x55aa50/0x55aa98/0x55aaa0, 0x55a480/0x55a522, 0x558d90, 0x55a710, 0x5598c0, 0x559810, 0x1f0e70, 0x147790)
//
// Standalone-shape tests: our side is constructed via `new cTSNHoodRoadOccupant` / `new cTSNHoodRoadOccupantWithModel`
// and every virtual is dispatched through our compiler-emitted vtables (+0x00, +0x28, +0x98). The original side is
// constructed with 0x558990 / 0x558a10 and dispatched through the game's vtables (0xdd478c, 0xdd47d8, 0xdd4848,
// 0xdd4894, 0xdd4904). Uninitialised constructor fields left untouched by 0x558990 / 0x558a10 are zero-initialised in
// our C++ constructors and masked when comparing raw constructor images.
#include "difftest.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNHoodRoadOccupant.h"
#include "ts/cTSNHoodTerrain.h"

#include <cfloat>
#include <cstdint>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

uint32_t Bits(float f)
{
    uint32_t u = 0;
    std::memcpy(&u, &f, sizeof(u));
    return u;
}

float FromBits(uint32_t u)
{
    float f = 0.0f;
    std::memcpy(&f, &u, sizeof(f));
    return f;
}

struct Event {
    const char *tag;
    uint32_t a = 0;
    uint32_t b = 0;
    bool operator==(const Event &o) const { return std::strcmp(tag, o.tag) == 0 && a == o.a && b == o.b; }
};

std::vector<Event> gLog;

void Log(const char *tag, uint32_t a = 0, uint32_t b = 0)
{
    gLog.push_back({tag, a, b});
}

// ---- Minimal binary streams (real vtables matching ifaces::cIGZOStream / ifaces::cIGZIStream) ---------------------

struct FakeOStream {
    void **vt;
    std::vector<uint8_t> bytes;

    static bool __fastcall SetUint8(FakeOStream *s, void *, uint8_t v)
    {
        s->bytes.push_back(v);
        return true;
    }
    static bool __fastcall SetUint32(FakeOStream *s, void *, uint32_t v)
    {
        const auto *p = reinterpret_cast<const uint8_t *>(&v);
        s->bytes.insert(s->bytes.end(), p, p + 4);
        return true;
    }
    static bool __fastcall SetFloat32(FakeOStream *s, void *, float v)
    {
        const uint32_t u = Bits(v);
        return SetUint32(s, nullptr, u);
    }

    static void **VTable()
    {
        static void *vt[20] = {};
        if (!vt[5]) {
            vt[5] = reinterpret_cast<void *>(&SetUint8);
            vt[9] = reinterpret_cast<void *>(&SetUint32);
            vt[12] = reinterpret_cast<void *>(&SetFloat32);
        }
        return vt;
    }

    FakeOStream() : vt(VTable()) {}
    ifaces::cIGZOStream *AsIface() { return reinterpret_cast<ifaces::cIGZOStream *>(this); }
};

struct FakeIStream {
    void **vt;
    std::vector<uint8_t> bytes;
    size_t pos = 0;

    void PutU8(uint8_t v) { bytes.push_back(v); }
    void PutU32(uint32_t v)
    {
        const auto *p = reinterpret_cast<const uint8_t *>(&v);
        bytes.insert(bytes.end(), p, p + 4);
    }
    void PutF32(float v) { PutU32(Bits(v)); }

    static bool __fastcall GetUint8(FakeIStream *s, void *, uint8_t *out)
    {
        if (s->pos >= s->bytes.size()) return false;
        *out = s->bytes[s->pos++];
        return true;
    }
    static bool __fastcall GetUint32(FakeIStream *s, void *, uint32_t *out)
    {
        if (s->pos + 4 > s->bytes.size()) return false;
        std::memcpy(out, s->bytes.data() + s->pos, 4);
        s->pos += 4;
        return true;
    }
    static bool __fastcall GetFloat32(FakeIStream *s, void *, float *out)
    {
        uint32_t u = 0;
        if (!GetUint32(s, nullptr, &u)) return false;
        *out = FromBits(u);
        return true;
    }

    static void **VTable()
    {
        static void *vt[20] = {};
        if (!vt[5]) {
            vt[5] = reinterpret_cast<void *>(&GetUint8);
            vt[9] = reinterpret_cast<void *>(&GetUint32);
            vt[12] = reinterpret_cast<void *>(&GetFloat32);
        }
        return vt;
    }

    FakeIStream() : vt(VTable()) {}
    ifaces::cIGZIStream *AsIface() { return reinterpret_cast<ifaces::cIGZIStream *>(this); }
};

// ---- Fake cITSNHoodTerrain & cITSGlobals for SnapToTerrain (0x5592c0) ----------------------------------------------

struct FakeTerrain {
    void **vt;

    static float __fastcall GetInterpolatedHeight(FakeTerrain *, void *, float x, float y)
    {
        Log("GetH", Bits(x), Bits(y));
        return x * 0.25f - y * 0.5f + 12.0f;
    }

    static void **VTable()
    {
        static void *vt[44] = {};
        if (!vt[11]) {
            vt[11] = reinterpret_cast<void *>(&GetInterpolatedHeight);
        }
        return vt;
    }

    FakeTerrain() : vt(VTable()) {}
};

struct FakeGlobals {
    void **vt;
    void *terrain = nullptr;

    static void *__fastcall GetNeighborhoodTerrain(FakeGlobals *g, void *)
    {
        Log("GetTerrain", g->terrain ? 1u : 0u);
        return g->terrain;
    }

    static void **VTable()
    {
        static void *vt[60] = {};
        if (!vt[11]) {
            vt[11] = reinterpret_cast<void *>(&GetNeighborhoodTerrain);
        }
        return vt;
    }

    FakeGlobals() : vt(VTable()) {}
};

// ---- Helpers to construct and destroy original objects via 0x558990 / 0x558a10 -------------------------------------

cTSNHoodRoadOccupant *MakeOrigRoad(difftest::Context &ctx)
{
    void *mem = ::operator new(sizeof(cTSNHoodRoadOccupant));
    std::memset(mem, 0, sizeof(cTSNHoodRoadOccupant));
    auto fn = ctx.Original<cTSNHoodRoadOccupant *(__thiscall *)(void *)>(0x558990);
    return fn(mem);
}

cTSNHoodRoadOccupantWithModel *MakeOrigModelRoad(difftest::Context &ctx)
{
    void *mem = ::operator new(sizeof(cTSNHoodRoadOccupantWithModel));
    std::memset(mem, 0, sizeof(cTSNHoodRoadOccupantWithModel));
    auto fn = ctx.Original<cTSNHoodRoadOccupantWithModel *(__thiscall *)(void *)>(0x558a10);
    return fn(mem);
}

void DeleteOrigRoad(cTSNHoodRoadOccupant *obj)
{
    void **vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    auto dtor = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(vt[14]);
    dtor(obj, 1u);
}

// Snapshot full logical state of a cTSNHoodRoadOccupant (excluding vtables & padding).
struct RoadSnapshot {
    uint32_t pos[3]{};
    uint32_t refCount = 0;
    uintptr_t sceneNode = 0;
    uint32_t boundsMin[2]{};
    uint32_t boundsMax[2]{};
    uint32_t corners[4][5]{};
    uint32_t roadType = 0;
    uint32_t unid80 = 0;
    uint8_t orientation = 0;
    uint8_t unidFlags = 0;
    uint8_t connMask = 0;
    uint8_t groupMark = 0;
    std::vector<uint32_t> triWords;

    static RoadSnapshot Capture(const cTSNHoodRoadOccupant *r)
    {
        RoadSnapshot s;
        for (int i = 0; i < 3; ++i) s.pos[i] = Bits(r->mPosition[i]);
        s.refCount = r->mRefCount;
        s.sceneNode = reinterpret_cast<uintptr_t>(r->mSceneNode);
        for (int i = 0; i < 2; ++i) {
            s.boundsMin[i] = Bits(r->mBoundsMin[i]);
            s.boundsMax[i] = Bits(r->mBoundsMax[i]);
        }
        for (int i = 0; i < 4; ++i) {
            s.corners[i][0] = Bits(r->mCorners[i].mPosition.x);
            s.corners[i][1] = Bits(r->mCorners[i].mPosition.y);
            s.corners[i][2] = Bits(r->mCorners[i].mPosition.z);
            s.corners[i][3] = Bits(r->mCorners[i].mUV.x);
            s.corners[i][4] = Bits(r->mCorners[i].mUV.y);
        }
        s.roadType = r->mRoadType;
        s.unid80 = r->mUnidentified80;
        s.orientation = r->mOrientation;
        s.unidFlags = r->mUnidentifiedFlags;
        s.connMask = r->mConnectionMask;
        s.groupMark = r->mGroupMark;
        s.triWords.resize(r->mTriangles.size() * 16);
        if (!r->mTriangles.empty()) {
            std::memcpy(s.triWords.data(), r->mTriangles.data(), r->mTriangles.size() * sizeof(cTSNHoodRoadTriangle));
        }
        return s;
    }

    bool operator==(const RoadSnapshot &o) const
    {
        return std::memcmp(pos, o.pos, sizeof(pos)) == 0 && refCount == o.refCount && sceneNode == o.sceneNode &&
               std::memcmp(boundsMin, o.boundsMin, sizeof(boundsMin)) == 0 &&
               std::memcmp(boundsMax, o.boundsMax, sizeof(boundsMax)) == 0 &&
               std::memcmp(corners, o.corners, sizeof(corners)) == 0 && roadType == o.roadType &&
               unid80 == o.unid80 && orientation == o.orientation && unidFlags == o.unidFlags &&
               connMask == o.connMask && groupMark == o.groupMark && triWords == o.triWords;
    }
};

struct ModelRoadSnapshot {
    RoadSnapshot base;
    uint32_t modelPos[3]{};
    uint32_t modelRot[4]{};
    uint32_t unidB8[3]{};

    static ModelRoadSnapshot Capture(const cTSNHoodRoadOccupantWithModel *m)
    {
        ModelRoadSnapshot s;
        s.base = RoadSnapshot::Capture(m);
        s.modelPos[0] = Bits(m->mModelPosition.x);
        s.modelPos[1] = Bits(m->mModelPosition.y);
        s.modelPos[2] = Bits(m->mModelPosition.z);
        s.modelRot[0] = Bits(m->mModelRotation.x);
        s.modelRot[1] = Bits(m->mModelRotation.y);
        s.modelRot[2] = Bits(m->mModelRotation.z);
        s.modelRot[3] = Bits(m->mModelRotation.w);
        s.unidB8[0] = Bits(m->mUnidentifiedB8.x);
        s.unidB8[1] = Bits(m->mUnidentifiedB8.y);
        s.unidB8[2] = Bits(m->mUnidentifiedB8.z);
        return s;
    }

    bool operator==(const ModelRoadSnapshot &o) const
    {
        return base == o.base && std::memcmp(modelPos, o.modelPos, sizeof(modelPos)) == 0 &&
               std::memcmp(modelRot, o.modelRot, sizeof(modelRot)) == 0 &&
               std::memcmp(unidB8, o.unidB8, sizeof(unidB8)) == 0;
    }
};

cTSNHoodRoadTriangle MakeTriangle(uint32_t seed)
{
    cTSNHoodRoadTriangle t{};
    t.mType = 0x100u + seed;
    for (int i = 0; i < 3; ++i) {
        t.mPositions[i] = {static_cast<float>(seed * 3 + i) - 4.5f, static_cast<float>(i * 7 - static_cast<int>(seed)),
                           static_cast<float>(seed) * 0.5f};
        t.mUVs[i] = {static_cast<float>(i) * 0.25f, static_cast<float>(seed & 3u) * 0.125f};
    }
    return t;
}

} // namespace

// --------------------------------------------------------------------------------------------------------------------
// 1. Constructors (0x558990, 0x558a10), destructors (0x558af0, 0x558ca0, 0x558cd0), QueryInterface (0x559e60/0x559ea9,
//    0x559ec0/0x559f33/0x559f3b), GetOccupantType (0x559c60, 0x559c70), GetLayer (0x15e510, 0x15e570),
//    AsOccupant (0x558d80), AsRoadOccupant (0x558d90).
// --------------------------------------------------------------------------------------------------------------------
DIFF_TEST(NHoodRoad_CtorDtorQI, 0x558990)
{
    // Verify raw constructor layout on poisoned memory for both classes.
    for (int cls = 0; cls < 2; ++cls) {
        const size_t sz = cls == 0 ? sizeof(cTSNHoodRoadOccupant) : sizeof(cTSNHoodRoadOccupantWithModel);
        std::vector<uint8_t> origBuf(sz, 0x5a);
        std::vector<uint8_t> oursBuf(sz, 0x5a);

        if (cls == 0) {
            ctx.Original<void *(__thiscall *)(void *)>(0x558990)(origBuf.data());
            new (oursBuf.data()) cTSNHoodRoadOccupant();
        } else {
            ctx.Original<void *(__thiscall *)(void *)>(0x558a10)(origBuf.data());
            new (oursBuf.data()) cTSNHoodRoadOccupantWithModel();
        }

        const auto *a = reinterpret_cast<const uint32_t *>(origBuf.data());
        const auto *b = reinterpret_cast<const uint32_t *>(oursBuf.data());
        const uint32_t vt0 = cls == 0 ? cTSNHoodRoadOccupant::kVTable : cTSNHoodRoadOccupantWithModel::kVTable;
        const uint32_t vt40 = cls == 0 ? cTSNHoodRoadOccupant::kFaceVTable : cTSNHoodRoadOccupantWithModel::kRoadFaceVTable;
        if (!vtpair::IsTableOf(a[0], vtpair::Side::Original, vt0) || !vtpair::IsTableOf(b[0], vtpair::Side::Ours, vt0))
            ctx.Fail("cls %d +0 vtable mismatch", cls);
        if (!vtpair::IsTableOf(a[10], vtpair::Side::Original, vt40) || !vtpair::IsTableOf(b[10], vtpair::Side::Ours, vt40))
            ctx.Fail("cls %d +40 vtable mismatch", cls);
        if (cls == 1) {
            if (!vtpair::IsTableOf(a[38], vtpair::Side::Original, cTSNHoodRoadOccupantWithModel::kModelFaceVTable) ||
                !vtpair::IsTableOf(b[38], vtpair::Side::Ours, cTSNHoodRoadOccupantWithModel::kModelFaceVTable))
                ctx.Fail("cls 1 +152 vtable mismatch");
        }
        // Check every word initialised by the original constructor.
        for (size_t w : {1u, 2u, 3u, 4u, 5u, 6u, 8u, 34u, 35u, 36u}) {
            if (a[w] != b[w]) ctx.Fail("cls %d ctor word %zu differs: %08x vs %08x", cls, w, a[w], b[w]);
        }
        if (origBuf[0x85] != oursBuf[0x85] || origBuf[0x94] != oursBuf[0x94])
            ctx.Fail("cls %d ctor byte +0x85/+0x94 differs", cls);
        if (cls == 1) {
            for (size_t w : {42u, 43u, 44u, 45u}) {
                if (a[w] != b[w]) ctx.Fail("cls 1 ctor rot word %zu differs: %08x vs %08x", w, a[w], b[w]);
            }
        }
        // Verify that every word/byte masked in tests/ts_nhood_occupants.cpp still retains the 0x5a poison on the
        // original side (proving 0x558990 / 0x558a10 leave them uninitialised) and is zero-initialised on ours.
        for (size_t w = 11; w <= 32; ++w) {
            if (a[w] != 0x5a5a5a5au) ctx.Fail("cls %d orig word %zu was written by ctor: %08x", cls, w, a[w]);
            if (b[w] != 0u) ctx.Fail("cls %d ours word %zu not zero-init: %08x", cls, w, b[w]);
        }
        for (size_t off : {size_t(0x84), size_t(0x86)}) {
            if (origBuf[off] != 0x5au) ctx.Fail("cls %d orig byte +0x%zx was written by ctor: %02x", cls, off, origBuf[off]);
            if (oursBuf[off] != 0u) ctx.Fail("cls %d ours byte +0x%zx not zero-init: %02x", cls, off, oursBuf[off]);
        }
        for (size_t off : {size_t(0x87), size_t(0x95), size_t(0x96), size_t(0x97)}) {
            if (origBuf[off] != 0x5au) ctx.Fail("cls %d orig pad byte +0x%zx was written by ctor: %02x", cls, off, origBuf[off]);
        }
        if (cls == 1) {
            for (size_t w : {39u, 40u, 41u, 46u, 47u, 48u}) {
                if (a[w] != 0x5a5a5a5au) ctx.Fail("cls 1 orig word %zu was written by ctor: %08x", w, a[w]);
                if (b[w] != 0u) ctx.Fail("cls 1 ours word %zu not zero-init: %08x", w, b[w]);
            }
        }
        // Destroy non-deleting (flags = 0).
        if (cls == 0) {
            ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x558ca0)(origBuf.data(), 0u);
            reinterpret_cast<cTSNHoodRoadOccupant *>(oursBuf.data())->~cTSNHoodRoadOccupant();
        } else {
            ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x558cd0)(origBuf.data(), 0u);
            reinterpret_cast<cTSNHoodRoadOccupantWithModel *>(oursBuf.data())->~cTSNHoodRoadOccupantWithModel();
        }
        ++ctx.cases;
    }

    // QI, GetOccupantType, GetLayer, AsOccupant, AsRoadOccupant, and deleting destruction with triangles (0, 2, 70).
    const uint32_t testIids[] = {
        0u,
        1u,
        cITSNHoodOccupant::kIid,
        cITSNHoodRoadOccupant::kIid,
        cITSNHoodRoadOccupantWithModel::kIid,
        cITSNHoodFloraOccupant::kIid,
        cITSNHoodPropOccupant::kIid,
        0xdeadbeefu,
    };

    for (int cls = 0; cls < 2; ++cls) {
        for (uint32_t triCount : {0u, 2u, 70u}) {
            cTSNHoodRoadOccupant *orig = cls == 0 ? MakeOrigRoad(ctx) : MakeOrigModelRoad(ctx);
            cTSNHoodRoadOccupant *ours = cls == 0 ? new cTSNHoodRoadOccupant() : new cTSNHoodRoadOccupantWithModel();

            cITSNHoodOccupant *oOcc = orig;
            cITSNHoodOccupant *uOcc = ours;
            cITSNHoodRoadOccupant *oRoad = orig;
            cITSNHoodRoadOccupant *uRoad = ours;

            if (oOcc->GetOccupantType() != uOcc->GetOccupantType())
                ctx.Fail("cls %d GetOccupantType: %u vs %u", cls, oOcc->GetOccupantType(), uOcc->GetOccupantType());
            if (oOcc->GetLayer() != uOcc->GetLayer())
                ctx.Fail("cls %d GetLayer: %u vs %u", cls, oOcc->GetLayer(), uOcc->GetLayer());

            // AsOccupant (+0x28 slot 3, 0x558d80)
            if (reinterpret_cast<uintptr_t>(oRoad->AsOccupant()) - reinterpret_cast<uintptr_t>(orig) !=
                reinterpret_cast<uintptr_t>(uRoad->AsOccupant()) - reinterpret_cast<uintptr_t>(ours)) {
                ctx.Fail("cls %d AsOccupant offset mismatch", cls);
            }

            // AsRoadOccupant (+0x98 slot 3, 0x558d90)
            if (cls == 1) {
                auto *oModel = static_cast<cITSNHoodRoadOccupantWithModel *>(static_cast<cTSNHoodRoadOccupantWithModel *>(orig));
                auto *uModel = static_cast<cITSNHoodRoadOccupantWithModel *>(static_cast<cTSNHoodRoadOccupantWithModel *>(ours));
                if (reinterpret_cast<uintptr_t>(oModel->AsRoadOccupant()) - reinterpret_cast<uintptr_t>(orig) !=
                    reinterpret_cast<uintptr_t>(uModel->AsRoadOccupant()) - reinterpret_cast<uintptr_t>(ours)) {
                    ctx.Fail("cls 1 AsRoadOccupant offset mismatch");
                }
            }

            // QI on every face (+0x00, +0x28, and +0x98 for model road).
            const int faces = cls == 0 ? 2 : 3;
            for (int face = 0; face < faces; ++face) {
                cIGZUnknown *oFace = face == 0 ? static_cast<cIGZUnknown *>(oOcc)
                                               : (face == 1 ? static_cast<cIGZUnknown *>(oRoad)
                                                            : static_cast<cIGZUnknown *>(static_cast<cITSNHoodRoadOccupantWithModel *>(
                                                                  static_cast<cTSNHoodRoadOccupantWithModel *>(orig))));
                cIGZUnknown *uFace = face == 0 ? static_cast<cIGZUnknown *>(uOcc)
                                               : (face == 1 ? static_cast<cIGZUnknown *>(uRoad)
                                                            : static_cast<cIGZUnknown *>(static_cast<cITSNHoodRoadOccupantWithModel *>(
                                                                  static_cast<cTSNHoodRoadOccupantWithModel *>(ours))));
                for (uint32_t iid : testIids) {
                    void *oOut = reinterpret_cast<void *>(0x11111111u);
                    void *uOut = reinterpret_cast<void *>(0x11111111u);
                    const bool oOk = oFace->QueryInterface(iid, &oOut);
                    const bool uOk = uFace->QueryInterface(iid, &uOut);
                    if (oOk != uOk) ctx.Fail("cls %d face %d QI %08x ok: %d vs %d", cls, face, iid, oOk, uOk);
                    if (oOk) {
                        const uintptr_t oOff = reinterpret_cast<uintptr_t>(oOut) - reinterpret_cast<uintptr_t>(orig);
                        const uintptr_t uOff = reinterpret_cast<uintptr_t>(uOut) - reinterpret_cast<uintptr_t>(ours);
                        if (oOff != uOff)
                            ctx.Fail("cls %d face %d QI %08x off: %zu vs %zu", cls, face, iid, oOff, uOff);
                    } else if (oOut != uOut) {
                        ctx.Fail("cls %d face %d QI %08x mutated out on fail", cls, face, iid);
                    }
                    if (orig->mRefCount != ours->mRefCount)
                        ctx.Fail("cls %d face %d QI %08x refCount: %u vs %u", cls, face, iid, orig->mRefCount, ours->mRefCount);
                    ++ctx.cases;
                }
            }

            // Populate triangles so destructor (0x558af0 / 0x558ca0 / 0x558cd0) exercises small & >4KB frees.
            for (uint32_t i = 0; i < triCount; ++i) {
                const cTSNHoodRoadTriangle t = MakeTriangle(i);
                oRoad->AddTriangle(&t);
                uRoad->AddTriangle(&t);
            }

            // Release down to 0 through the last face (triggers deleting dtor through virtual Release).
            while (orig->mRefCount > 1) {
                const uint32_t r1 = oRoad->Release();
                const uint32_t r2 = uRoad->Release();
                if (r1 != r2) ctx.Fail("cls %d Release: %u vs %u", cls, r1, r2);
            }
            if (oRoad->Release() != 0 || uRoad->Release() != 0) ctx.Fail("cls %d final Release nonzero", cls);
            ++ctx.cases;
        }
    }
}

// --------------------------------------------------------------------------------------------------------------------
// 2. Quad (0x55a730, 0x5598e0), RoadType (0x55a5e0, 0x16e970), Unidentified80 (0x1fc130, 0x1dff70),
//    Orientation (0x55a7a0, 0x559930), UnidentifiedFlag (0x55a560, 0x558d70), ConnectionMask (0x55a580),
//    HasRoadConnection (0x559d40), IsIntersection (0x559cf0), GroupMark (0x55a7c0, 0x559c80, 0x3736c0).
// --------------------------------------------------------------------------------------------------------------------
DIFF_TEST(NHoodRoad_QuadAndProps, 0x55a730)
{
    cTSNHoodRoadOccupant *orig = MakeOrigRoad(ctx);
    auto *ours = new cTSNHoodRoadOccupant();
    cITSNHoodRoadOccupant *oRoad = orig;
    cITSNHoodRoadOccupant *uRoad = ours;

    // SetQuad / GetQuad
    cTSNHoodRoadCorner inCorners[4]{};
    for (int i = 0; i < 4; ++i) {
        inCorners[i].mPosition = {10.0f * i - 5.0f, 20.0f * i + 3.5f, 1.25f * i};
        inCorners[i].mUV = {0.25f * i, 1.0f - 0.125f * i};
    }
    oRoad->SetQuad(inCorners);
    uRoad->SetQuad(inCorners);
    cTSNHoodRoadCorner outO[4]{}, outU[4]{};
    std::memset(outO, 0xaa, sizeof(outO));
    std::memset(outU, 0xaa, sizeof(outU));
    oRoad->GetQuad(outO);
    uRoad->GetQuad(outU);
    if (std::memcmp(outO, outU, sizeof(outO)) != 0 || std::memcmp(outO, inCorners, sizeof(outO)) != 0)
        ctx.Fail("SetQuad/GetQuad mismatch");
    ++ctx.cases;

    // SetRoadType / GetRoadType & SetUnidentified80 / GetUnidentified80
    for (uint32_t v : {0u, 1u, 0x00010002u, 0xdeadbeefu, 0xffffffffu}) {
        oRoad->SetRoadType(v);
        uRoad->SetRoadType(v);
        if (oRoad->GetRoadType() != uRoad->GetRoadType() || uRoad->GetRoadType() != v)
            ctx.Fail("RoadType mismatch for %08x", v);
        oRoad->SetUnidentified80(v ^ 0x55aa33ccu);
        uRoad->SetUnidentified80(v ^ 0x55aa33ccu);
        if (oRoad->GetUnidentified80() != uRoad->GetUnidentified80())
            ctx.Fail("Unidentified80 mismatch for %08x", v);
        ++ctx.cases;
    }

    // SetOrientation / GetOrientation (including rotation edge values and flipped true/false)
    for (uint8_t rot : {uint8_t(0), uint8_t(1), uint8_t(3), uint8_t(127), uint8_t(128), uint8_t(255)}) {
        for (bool flip : {false, true}) {
            oRoad->SetOrientation(rot, flip);
            uRoad->SetOrientation(rot, flip);
            uint8_t rO = 0x55, rU = 0x55;
            bool fO = false, fU = false;
            oRoad->GetOrientation(&rO, &fO);
            uRoad->GetOrientation(&rU, &fU);
            if (orig->mOrientation != ours->mOrientation || rO != rU || fO != fU)
                ctx.Fail("Orientation mismatch rot=%u flip=%d: raw %02x/%02x out (%u,%d)/(%u,%d)", rot, flip,
                         orig->mOrientation, ours->mOrientation, rO, fO, rU, fU);
            ++ctx.cases;
        }
    }

    // SetUnidentifiedFlag / GetUnidentifiedFlag (verify upper bits of mUnidentifiedFlags are preserved)
    for (uint8_t baseByte : {uint8_t(0x00), uint8_t(0xfe), uint8_t(0xa4), uint8_t(0xff)}) {
        for (bool set : {false, true}) {
            orig->mUnidentifiedFlags = baseByte;
            ours->mUnidentifiedFlags = baseByte;
            oRoad->SetUnidentifiedFlag(set);
            uRoad->SetUnidentifiedFlag(set);
            if (orig->mUnidentifiedFlags != ours->mUnidentifiedFlags ||
                oRoad->GetUnidentifiedFlag() != uRoad->GetUnidentifiedFlag()) {
                ctx.Fail("UnidentifiedFlag mismatch base=%02x set=%d", baseByte, set);
            }
            ++ctx.cases;
        }
    }

    // SetConnectionMask / HasRoadConnection / IsIntersection (all 16 4-bit masks + extended masks & sides)
    for (uint32_t mask = 0; mask < 16; ++mask) {
        oRoad->SetConnectionMask(static_cast<uint8_t>(mask));
        uRoad->SetConnectionMask(static_cast<uint8_t>(mask));
        for (uint32_t side : {0u, 1u, 2u, 3u, 4u, 7u, 8u, 31u, 32u, 33u}) {
            if (oRoad->HasRoadConnection(side) != uRoad->HasRoadConnection(side))
                ctx.Fail("HasRoadConnection mask=%u side=%u differs", mask, side);
        }
        if (oRoad->IsIntersection() != uRoad->IsIntersection())
            ctx.Fail("IsIntersection mask=%u differs", mask);
        ++ctx.cases;
    }

    // SetGroupMark / IncrementGroupMark / GetGroupMark (including 255 -> 0 wrap)
    for (uint8_t start : {uint8_t(0), uint8_t(1), uint8_t(42), uint8_t(254), uint8_t(255)}) {
        oRoad->SetGroupMark(start);
        uRoad->SetGroupMark(start);
        if (oRoad->GetGroupMark() != uRoad->GetGroupMark()) ctx.Fail("SetGroupMark %u differs", start);
        oRoad->IncrementGroupMark();
        uRoad->IncrementGroupMark();
        if (oRoad->GetGroupMark() != uRoad->GetGroupMark()) ctx.Fail("IncrementGroupMark from %u differs", start);
        ++ctx.cases;
    }

    DeleteOrigRoad(orig);
    delete ours;
}

// --------------------------------------------------------------------------------------------------------------------
// 3. Triangles (0x558d10, 0x559d60, 0x559340) and ComputeBounds (0x558e50).
// --------------------------------------------------------------------------------------------------------------------
DIFF_TEST(NHoodRoad_TrianglesAndBounds, 0x558e50)
{
    cTSNHoodRoadOccupant *orig = MakeOrigRoad(ctx);
    auto *ours = new cTSNHoodRoadOccupant();
    cITSNHoodOccupant *oOcc = orig;
    cITSNHoodOccupant *uOcc = ours;
    cITSNHoodRoadOccupant *oRoad = orig;
    cITSNHoodRoadOccupant *uRoad = ours;

    const float pos[3] = {12.5f, -7.25f, 3.0f};
    oOcc->SetPosition(pos);
    uOcc->SetPosition(pos);

    const cTSNHoodRoadCorner corners[4] = {
        {{10.0f, -10.0f, 1.0f}, {0.0f, 0.0f}},
        {{20.0f, -10.0f, 1.0f}, {1.0f, 0.0f}},
        {{20.0f, 0.0f, 1.0f}, {1.0f, 1.0f}},
        {{10.0f, 0.0f, 1.0f}, {0.0f, 1.0f}},
    };
    oRoad->SetQuad(corners);
    uRoad->SetQuad(corners);

    auto checkBounds = [&](const char *label) {
        float oMin[2]{}, oMax[2]{}, uMin[2]{}, uMax[2]{};
        oOcc->ComputeBounds(oMin, oMax);
        uOcc->ComputeBounds(uMin, uMax);
        if (Bits(oMin[0]) != Bits(uMin[0]) || Bits(oMin[1]) != Bits(uMin[1]) || Bits(oMax[0]) != Bits(uMax[0]) ||
            Bits(oMax[1]) != Bits(uMax[1])) {
            ctx.Fail("ComputeBounds (%s): orig [%g,%g..%g,%g] vs ours [%g,%g..%g,%g]", label, oMin[0], oMin[1],
                     oMax[0], oMax[1], uMin[0], uMin[1], uMax[0], uMax[1]);
        }
        ++ctx.cases;
    };

    // 0 triangles: bounds from position + corners
    checkBounds("0-tri");
    if (oRoad->GetTriangleCount() != 0 || uRoad->GetTriangleCount() != 0) ctx.Fail("initial tri count != 0");
    cTSNHoodRoadTriangle tmpO{}, tmpU{};
    if (oRoad->GetTriangle(0, &tmpO) != false || uRoad->GetTriangle(0, &tmpU) != false)
        ctx.Fail("GetTriangle(0) on empty should fail");

    // Add 0 -> 1 -> 2 -> 5 -> 70 triangles (exercising growth and bounds expansion in all 4 directions)
    const cTSNHoodRoadTriangle extremeTris[3] = {
        {1u, {{-25.0f, -5.0f, 0.0f}, {15.0f, 35.0f, 0.0f}, {12.0f, -8.0f, 0.0f}}, {{0, 0}, {1, 0}, {0, 1}}},
        {2u, {{42.5f, -33.5f, 0.0f}, {12.0f, -7.0f, 0.0f}, {12.0f, -7.0f, 0.0f}}, {{0, 0}, {1, 0}, {0, 1}}},
        {3u, {{0.0f, 0.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {2.0f, 2.0f, 0.0f}}, {{0, 0}, {1, 0}, {0, 1}}},
    };
    for (int i = 0; i < 3; ++i) {
        oRoad->AddTriangle(&extremeTris[i]);
        uRoad->AddTriangle(&extremeTris[i]);
        checkBounds("extreme-tri");
    }
    for (uint32_t i = 3; i < 70; ++i) {
        const cTSNHoodRoadTriangle t = MakeTriangle(i);
        oRoad->AddTriangle(&t);
        uRoad->AddTriangle(&t);
    }
    if (oRoad->GetTriangleCount() != uRoad->GetTriangleCount() || uRoad->GetTriangleCount() != 70u)
        ctx.Fail("tri count mismatch: %u vs %u", oRoad->GetTriangleCount(), uRoad->GetTriangleCount());
    checkBounds("70-tri");

    for (uint32_t idx : {0u, 1u, 2u, 35u, 69u, 70u, 71u, 0xffffffffu}) {
        std::memset(&tmpO, 0x55, sizeof(tmpO));
        std::memset(&tmpU, 0x55, sizeof(tmpU));
        const bool okO = oRoad->GetTriangle(idx, &tmpO);
        const bool okU = uRoad->GetTriangle(idx, &tmpU);
        if (okO != okU || std::memcmp(&tmpO, &tmpU, sizeof(tmpO)) != 0)
            ctx.Fail("GetTriangle(%u) mismatch: ok %d/%d", idx, okO, okU);
        ++ctx.cases;
    }

    DeleteOrigRoad(orig);
    delete ours;
}

// --------------------------------------------------------------------------------------------------------------------
// 4. SnapToTerrain (0x5592c0).
// --------------------------------------------------------------------------------------------------------------------
DIFF_TEST(NHoodRoad_SnapToTerrain, 0x5592c0)
{
    FakeGlobals globals;
    FakeTerrain terrain;
    auto *const savedGlobals = *ctx.image.At<void *>(0x10cc288);

    for (int hasTerrain = 0; hasTerrain < 2; ++hasTerrain) {
        globals.terrain = hasTerrain ? &terrain : nullptr;
        *ctx.image.At<void *>(0x10cc288) = &globals;

        cTSNHoodRoadOccupant *orig = MakeOrigRoad(ctx);
        auto *ours = new cTSNHoodRoadOccupant();

        const float pos[3] = {15.0f, 25.0f, -99.0f};
        orig->SetPosition(pos);
        ours->SetPosition(pos);
        const cTSNHoodRoadCorner corners[4] = {
            {{10.0f, 20.0f, 1.0f}, {0.0f, 0.0f}},
            {{20.0f, 20.0f, 2.0f}, {1.0f, 0.0f}},
            {{20.0f, 30.0f, 3.0f}, {1.0f, 1.0f}},
            {{10.0f, 30.0f, 4.0f}, {0.0f, 1.0f}},
        };
        static_cast<cITSNHoodRoadOccupant *>(orig)->SetQuad(corners);
        static_cast<cITSNHoodRoadOccupant *>(ours)->SetQuad(corners);

        gLog.clear();
        static_cast<cITSNHoodRoadOccupant *>(orig)->SnapToTerrain();
        const auto logO = gLog;

        gLog.clear();
        static_cast<cITSNHoodRoadOccupant *>(ours)->SnapToTerrain();
        const auto logU = gLog;

        if (logO != logU) ctx.Fail("SnapToTerrain(hasTerrain=%d) call log differs", hasTerrain);
        if (!(RoadSnapshot::Capture(orig) == RoadSnapshot::Capture(ours)))
            ctx.Fail("SnapToTerrain(hasTerrain=%d) state differs", hasTerrain);

        DeleteOrigRoad(orig);
        delete ours;
        ++ctx.cases;
    }

    *ctx.image.At<void *>(0x10cc288) = savedGlobals;
}

// --------------------------------------------------------------------------------------------------------------------
// 5. GetConnectedTileCorners (0x559950) — exercises GZServiceAllocator growth (matching 0x41e030).
// --------------------------------------------------------------------------------------------------------------------
DIFF_TEST(NHoodRoad_GetConnectedTileCorners, 0x559950)
{
    svcfx::AllocatorScope allocator;

    cTSNHoodRoadOccupant *orig = MakeOrigRoad(ctx);
    auto *ours = new cTSNHoodRoadOccupant();
    cITSNHoodRoadOccupant *oRoad = orig;
    cITSNHoodRoadOccupant *uRoad = ours;

    // Set up a tile at world [20..30, 40..50] -> tile bounds [2, 4, 3, 5].
    const float pos[3] = {25.0f, 45.0f, 0.0f};
    orig->SetPosition(pos);
    ours->SetPosition(pos);
    const cTSNHoodRoadCorner corners[4] = {
        {{20.0f, 40.0f, 0.0f}, {0.0f, 0.0f}},
        {{30.0f, 40.0f, 0.0f}, {1.0f, 0.0f}},
        {{30.0f, 50.0f, 0.0f}, {1.0f, 1.0f}},
        {{20.0f, 50.0f, 0.0f}, {0.0f, 1.0f}},
    };
    oRoad->SetQuad(corners);
    uRoad->SetQuad(corners);

    int32_t tb[4]{};
    ours->GetTileBounds(tb);
    const cTSNHoodRoadTileCoord testTiles[5] = {
        {tb[0], tb[1]},
        {tb[0], tb[3]},
        {tb[2], tb[3]},
        {tb[2], tb[1]},
        {99, 99}, // not a corner
    };

    for (uint8_t mask = 0; mask < 16; ++mask) {
        oRoad->SetConnectionMask(mask);
        uRoad->SetConnectionMask(mask);
        for (int ti = 0; ti < 5; ++ti) {
            for (int prefill = 0; prefill < 2; ++prefill) {
                cTSNHoodRoadTileCoordVector outO, outU;
                if (prefill) {
                    // Pre-populate with stale entries to verify clear() + capacity reuse vs fresh growth.
                    outO.push_back({-1, -2});
                    outU.push_back({-1, -2});
                }
                oRoad->GetConnectedTileCorners(&testTiles[ti], &outO);
                uRoad->GetConnectedTileCorners(&testTiles[ti], &outU);
                if (outO.size() != outU.size()) {
                    ctx.Fail("GetConnectedTileCorners mask=%u ti=%d prefill=%d size %zu vs %zu", mask, ti, prefill,
                             outO.size(), outU.size());
                } else {
                    for (size_t i = 0; i < outO.size(); ++i) {
                        if (outO[i].mX != outU[i].mX || outO[i].mY != outU[i].mY) {
                            ctx.Fail("GetConnectedTileCorners mask=%u ti=%d [%zu]: (%d,%d) vs (%d,%d)", mask, ti, i,
                                     outO[i].mX, outO[i].mY, outU[i].mX, outU[i].mY);
                        }
                    }
                }
                ++ctx.cases;
            }
        }
    }

    DeleteOrigRoad(orig);
    delete ours;
}

// --------------------------------------------------------------------------------------------------------------------
// 6. Write / Read (0x55a940/0x55aa3a, 0x55a250, 0x55aa50/0x55aa98/0x55aaa0, 0x55a480/0x55a522).
// --------------------------------------------------------------------------------------------------------------------
DIFF_TEST(NHoodRoad_WriteRead, 0x55a250)
{
    auto seedRoad = [](cTSNHoodRoadOccupant *r, uint32_t triCount) {
        const float pos[3] = {10.5f, -20.25f, 4.75f};
        r->SetPosition(pos);
        r->mBoundsMin[0] = 5.0f;
        r->mBoundsMin[1] = -25.0f;
        r->mBoundsMax[0] = 15.0f;
        r->mBoundsMax[1] = -15.0f;
        cTSNHoodRoadCorner corners[4]{};
        for (int i = 0; i < 4; ++i) {
            corners[i].mPosition = {5.0f + i * 2.5f, -25.0f + i * 3.0f, 1.0f + i};
            corners[i].mUV = {0.1f * i, 0.2f * i};
        }
        static_cast<cITSNHoodRoadOccupant *>(r)->SetQuad(corners);
        static_cast<cITSNHoodRoadOccupant *>(r)->SetRoadType(0x00020005u);
        static_cast<cITSNHoodRoadOccupant *>(r)->SetUnidentified80(0x13579bdfu);
        r->mUnidentifiedFlags = 0x53u;
        static_cast<cITSNHoodRoadOccupant *>(r)->SetConnectionMask(0x0bu);
        for (uint32_t i = 0; i < triCount; ++i) {
            const cTSNHoodRoadTriangle t = MakeTriangle(i);
            static_cast<cITSNHoodRoadOccupant *>(r)->AddTriangle(&t);
        }
    };

    // Write roundtrip on cTSNHoodRoadOccupant (+0x00 and +0x28 faces) and cTSNHoodRoadOccupantWithModel (+0x00, +0x28, +0x98).
    for (int cls = 0; cls < 2; ++cls) {
        for (uint32_t triCount : {0u, 1u, 3u}) {
            cTSNHoodRoadOccupant *orig = cls == 0 ? MakeOrigRoad(ctx) : MakeOrigModelRoad(ctx);
            cTSNHoodRoadOccupant *ours = cls == 0 ? new cTSNHoodRoadOccupant() : new cTSNHoodRoadOccupantWithModel();
            seedRoad(orig, triCount);
            seedRoad(ours, triCount);
            if (cls == 1) {
                auto *oM = static_cast<cTSNHoodRoadOccupantWithModel *>(orig);
                auto *uM = static_cast<cTSNHoodRoadOccupantWithModel *>(ours);
                const float mp[3] = {100.0f, 200.0f, 30.0f};
                const float mr[4] = {0.1f, 0.2f, 0.3f, 0.9f};
                static_cast<cITSNHoodRoadOccupantWithModel *>(oM)->SetModelPosition(mp);
                static_cast<cITSNHoodRoadOccupantWithModel *>(uM)->SetModelPosition(mp);
                static_cast<cITSNHoodRoadOccupantWithModel *>(oM)->SetModelRotation(mr);
                static_cast<cITSNHoodRoadOccupantWithModel *>(uM)->SetModelRotation(mr);
                oM->mUnidentifiedB8 = {7.5f, -8.25f, 2.0f};
                uM->mUnidentifiedB8 = {7.5f, -8.25f, 2.0f};
            }

            const int faces = cls == 0 ? 2 : 3;
            for (int face = 0; face < faces; ++face) {
                FakeOStream osO, osU;
                bool okO = false, okU = false;
                if (face == 0) {
                    okO = static_cast<cITSNHoodOccupant *>(orig)->Write(osO.AsIface());
                    okU = static_cast<cITSNHoodOccupant *>(ours)->Write(osU.AsIface());
                } else if (face == 1) {
                    okO = static_cast<cITSNHoodRoadOccupant *>(orig)->Write(osO.AsIface());
                    okU = static_cast<cITSNHoodRoadOccupant *>(ours)->Write(osU.AsIface());
                } else {
                    okO = static_cast<cITSNHoodRoadOccupantWithModel *>(static_cast<cTSNHoodRoadOccupantWithModel *>(orig))
                              ->Write(osO.AsIface());
                    okU = static_cast<cITSNHoodRoadOccupantWithModel *>(static_cast<cTSNHoodRoadOccupantWithModel *>(ours))
                              ->Write(osU.AsIface());
                }
                if (okO != okU || osO.bytes != osU.bytes)
                    ctx.Fail("Write cls=%d tri=%u face=%d differs (%zu vs %zu bytes)", cls, triCount, face,
                             osO.bytes.size(), osU.bytes.size());

                // Read back the v3 stream into fresh objects (and objects with pre-existing triangles to test shrink/grow).
                for (uint32_t preTris : {0u, 5u}) {
                    cTSNHoodRoadOccupant *dstO = cls == 0 ? MakeOrigRoad(ctx) : MakeOrigModelRoad(ctx);
                    cTSNHoodRoadOccupant *dstU =
                        cls == 0 ? new cTSNHoodRoadOccupant() : new cTSNHoodRoadOccupantWithModel();
                    for (uint32_t k = 0; k < preTris; ++k) {
                        const cTSNHoodRoadTriangle t = MakeTriangle(100 + k);
                        static_cast<cITSNHoodRoadOccupant *>(dstO)->AddTriangle(&t);
                        static_cast<cITSNHoodRoadOccupant *>(dstU)->AddTriangle(&t);
                    }
                    FakeIStream isO, isU;
                    isO.bytes = osO.bytes;
                    isU.bytes = osU.bytes;
                    bool rO = false, rU = false;
                    if (cls == 1 && face == 2) {
                        rO = static_cast<cITSNHoodRoadOccupantWithModel *>(static_cast<cTSNHoodRoadOccupantWithModel *>(dstO))
                                 ->Read(isO.AsIface(), 3u);
                        rU = static_cast<cITSNHoodRoadOccupantWithModel *>(static_cast<cTSNHoodRoadOccupantWithModel *>(dstU))
                                 ->Read(isU.AsIface(), 3u);
                    } else {
                        rO = static_cast<cITSNHoodRoadOccupant *>(dstO)->Read(isO.AsIface(), 3u);
                        rU = static_cast<cITSNHoodRoadOccupant *>(dstU)->Read(isU.AsIface(), 3u);
                    }
                    if (rO != rU || isO.pos != isU.pos || isO.pos != isO.bytes.size())
                        ctx.Fail("Read v3 cls=%d tri=%u pre=%u pos=%zu/%zu", cls, triCount, preTris, isO.pos, isU.pos);
                    if (cls == 0) {
                        if (!(RoadSnapshot::Capture(dstO) == RoadSnapshot::Capture(dstU)))
                            ctx.Fail("Read v3 road state differs");
                    } else {
                        if (!(ModelRoadSnapshot::Capture(static_cast<cTSNHoodRoadOccupantWithModel *>(dstO)) ==
                              ModelRoadSnapshot::Capture(static_cast<cTSNHoodRoadOccupantWithModel *>(dstU))))
                            ctx.Fail("Read v3 model road state differs");
                    }
                    DeleteOrigRoad(dstO);
                    delete dstU;
                    ++ctx.cases;
                }
            }

            DeleteOrigRoad(orig);
            delete ours;
        }
    }

    // Legacy Read versions: subVersion 1 (<2: reads pos inline AND scales XY by 1.25) and subVersion 2 (<3: reads pos inline, no scale).
    for (int cls = 0; cls < 2; ++cls) {
        for (uint32_t subVer : {1u, 2u}) {
            FakeIStream isO, isU;
            auto putLegacy = [&](FakeIStream &is) {
                for (int i = 0; i < 4; ++i) {
                    is.PutF32(8.0f * i + 2.0f);
                    is.PutF32(4.0f * i - 3.0f);
                    is.PutF32(1.5f * i);
                    is.PutF32(0.25f * i);
                    is.PutF32(0.5f * i);
                }
                is.PutU32(0x00030001u); // roadType
                is.PutU32(0xabcdef01u); // unid80
                // version < 3: inline mPosition
                is.PutF32(12.0f);
                is.PutF32(-16.0f);
                is.PutF32(5.0f);
                is.PutU8(0x03u); // flags
                is.PutU8(0x0fu); // connMask
                is.PutU32(1u);   // 1 triangle
                is.PutU32(7u);   // tri.mType
                for (int j = 0; j < 3; ++j) {
                    is.PutF32(1.0f + j);
                    is.PutF32(2.0f + j);
                    is.PutF32(3.0f + j);
                    is.PutF32(0.1f * j);
                    is.PutF32(0.2f * j);
                }
                if (cls == 1) {
                    // modelPos, modelRot, unidB8
                    is.PutF32(20.0f);
                    is.PutF32(40.0f);
                    is.PutF32(6.0f);
                    is.PutF32(0.0f);
                    is.PutF32(0.0f);
                    is.PutF32(0.70710677f);
                    is.PutF32(0.70710677f);
                    is.PutF32(-8.0f);
                    is.PutF32(16.0f);
                    is.PutF32(3.0f);
                }
            };
            putLegacy(isO);
            putLegacy(isU);

            cTSNHoodRoadOccupant *dstO = cls == 0 ? MakeOrigRoad(ctx) : MakeOrigModelRoad(ctx);
            cTSNHoodRoadOccupant *dstU = cls == 0 ? new cTSNHoodRoadOccupant() : new cTSNHoodRoadOccupantWithModel();
            const bool rO = static_cast<cITSNHoodRoadOccupant *>(dstO)->Read(isO.AsIface(), subVer);
            const bool rU = static_cast<cITSNHoodRoadOccupant *>(dstU)->Read(isU.AsIface(), subVer);
            if (rO != rU || isO.pos != isU.pos || isO.pos != isO.bytes.size())
                ctx.Fail("Legacy Read cls=%d subVer=%u pos mismatch", cls, subVer);
            if (cls == 0) {
                if (!(RoadSnapshot::Capture(dstO) == RoadSnapshot::Capture(dstU)))
                    ctx.Fail("Legacy Read road cls=0 subVer=%u differs", subVer);
            } else {
                if (!(ModelRoadSnapshot::Capture(static_cast<cTSNHoodRoadOccupantWithModel *>(dstO)) ==
                      ModelRoadSnapshot::Capture(static_cast<cTSNHoodRoadOccupantWithModel *>(dstU))))
                    ctx.Fail("Legacy Read model road cls=1 subVer=%u differs", subVer);
            }
            DeleteOrigRoad(dstO);
            delete dstU;
            ++ctx.cases;
        }
    }
}

// --------------------------------------------------------------------------------------------------------------------
// 7. Model-road face slots: SetModelPosition (0x55a710), GetModelPosition (0x5598c0), GetModelName (0x559810),
//    SetModelRotation (0x1f0e70), GetModelRotation (0x147790).
// --------------------------------------------------------------------------------------------------------------------
DIFF_TEST(NHoodRoad_ModelSlots, 0x559810)
{
    cTSNHoodRoadOccupantWithModel *orig = MakeOrigModelRoad(ctx);
    auto *ours = new cTSNHoodRoadOccupantWithModel();
    cITSNHoodRoadOccupantWithModel *oM = orig;
    cITSNHoodRoadOccupantWithModel *uM = ours;

    const float posIn[3] = {-12.5f, 34.75f, 56.125f};
    oM->SetModelPosition(posIn);
    uM->SetModelPosition(posIn);
    float posO[3]{}, posU[3]{};
    oM->GetModelPosition(posO);
    uM->GetModelPosition(posU);
    if (std::memcmp(posO, posU, sizeof(posO)) != 0 || std::memcmp(posO, posIn, sizeof(posO)) != 0)
        ctx.Fail("Set/GetModelPosition mismatch");
    ++ctx.cases;

    const float rotIn[4] = {0.25f, -0.5f, 0.75f, 0.35355338f};
    oM->SetModelRotation(rotIn);
    uM->SetModelRotation(rotIn);
    float rotO[4]{}, rotU[4]{};
    oM->GetModelRotation(rotO);
    uM->GetModelRotation(rotU);
    if (std::memcmp(rotO, rotU, sizeof(rotO)) != 0 || std::memcmp(rotO, rotIn, sizeof(rotO)) != 0)
        ctx.Fail("Set/GetModelRotation mismatch");
    ++ctx.cases;

    for (uint32_t roadType : {0x00000000u, 0x0001ffffu, 0x12345678u, 0xabcd0000u, 0xffff1234u}) {
        static_cast<cITSNHoodRoadOccupant *>(orig)->SetRoadType(roadType);
        static_cast<cITSNHoodRoadOccupant *>(ours)->SetRoadType(roadType);
        cRZString nameO, nameU;
        oM->GetModelName(&nameO);
        uM->GetModelName(&nameU);
        if (std::strcmp(nameO.ToChar(), nameU.ToChar()) != 0)
            ctx.Fail("GetModelName(%08x): '%s' vs '%s'", roadType, nameO.ToChar(), nameU.ToChar());
        ++ctx.cases;
    }

    DeleteOrigRoad(orig);
    delete ours;
}
