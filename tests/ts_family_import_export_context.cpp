// Differential tests for cTSFamilyDataImportExportContext (src/ts/cTSFamilyDataImportExportContext.*).
//
// Side 0 builds a context with the original factory (0x470bf0) and calls the original RVA. Side 1 builds a context with
// our real C++ constructor (Ctx::Create) and calls every verified virtual slot through our real compiler-emitted vtable.
// Both sides are filled through our std containers (same layout): the id table, the object list, the two held objects,
// the reference count and the key. The counted objects are recording fakes (slot 0 query, slot 1 AddRef, slot 2 Release;
// every call appended to the event log, pointers normalised to ids), and the stream is a scripted fake (slots 8 / 9 read
// the next scripted word or log the written one, slot 18 answers the error state). Both sides start from worlds built from
// one seed; compared are the result, the event log, the whole state afterwards (table in list order with its bucket count,
// list, held objects, key, count) and the fakes' reference counts. 8-bit answers carry junk in the rest of eax (compared by
// the low byte).
#include "difftest.h"
#include "free_recorder.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "ts/cTSFamilyDataImportExportContext.h"
#include "ts_services_fixture.h"

#include <cstring>
#include <random>
#include <vector>

namespace {

using Ctx = cTSFamilyDataImportExportContext;
using Blob = std::vector<uint32_t>;

enum : uint32_t { evQuery = 1, evAddRef, evRelease, evRead, evWrite, evError };

Blob gEv;
void Ev(std::initializer_list<uint32_t> words) { gEv.insert(gEv.end(), words); }

// ---- counted-object fakes ----
struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t queryAnswer;
    Fake *queryOut;
};
constexpr unsigned kFakes = 16;
Fake gFakes[kFakes];
void *gFakeVT[4];
uint32_t gJunk = 0;
bool gLogOutAddr = true;
Ctx *gCtx = nullptr;

uint32_t Id(const void *p)
{
    if (!p) return 0;
    for (const auto &f : gFakes)
        if (p == &f) return f.id;
    const auto base = reinterpret_cast<uintptr_t>(gCtx);
    const auto at = reinterpret_cast<uintptr_t>(p);
    if (gCtx && at >= base && at < base + sizeof(Ctx)) return 0x2000 + uint32_t(at - base);
    return 0xdead0000;
}
uint32_t __fastcall FAddRef(Fake *self, void *)
{
    Ev({evAddRef, self->id});
    return uint32_t(++self->refs);
}
uint32_t __fastcall FRelease(Fake *self, void *)
{
    Ev({evRelease, self->id});
    return uint32_t(--self->refs);
}
uint32_t __fastcall FQuery(Fake *self, void *, uint32_t id, void **out)
{
    Ev({evQuery, self->id, id, gLogOutAddr ? Id(out) : (out ? 1u : 0u)});
    if (self->queryOut) {
        *out = self->queryOut;
        ++self->queryOut->refs;
    }
    return (self->queryAnswer & 0xff) | (gJunk << 8);
}
void ResetFakes()
{
    gFakeVT[0] = reinterpret_cast<void *>(&FQuery);
    gFakeVT[1] = reinterpret_cast<void *>(&FAddRef);
    gFakeVT[2] = reinterpret_cast<void *>(&FRelease);
    for (unsigned i = 0; i < kFakes; ++i) gFakes[i] = Fake{gFakeVT, 100 + i, 1000, 0, nullptr};
}

// ---- the stream ----
struct Stream {
    void **vt;
    bool reading;
    Blob script;
    size_t pos;
    uint32_t error;
} gStream;
void *gStreamVT[24];
template <uint32_t Slot> uint8_t __fastcall StreamWord(Stream *s, void *, uint32_t arg)
{
    if (s->reading) {
        const uint32_t v = s->pos < s->script.size() ? s->script[s->pos] : 0;
        ++s->pos;
        Ev({evRead, Slot, v});
        *reinterpret_cast<uint32_t *>(arg) = v;
    } else {
        Ev({evWrite, Slot, arg});
    }
    return 1;
}
uint32_t __fastcall StreamError(Stream *s, void *)
{
    Ev({evError});
    return (s->error & 0xff) | (gJunk << 8);
}
void SetupStream(bool reading, Blob script, uint32_t error)
{
    for (auto &p : gStreamVT) p = nullptr;
    gStreamVT[8] = reinterpret_cast<void *>(&StreamWord<8>);
    gStreamVT[9] = reinterpret_cast<void *>(&StreamWord<9>);
    gStreamVT[18] = reinterpret_cast<void *>(&StreamError);
    gStream.vt = gStreamVT;
    gStream.reading = reading;
    gStream.script = std::move(script);
    gStream.pos = 0;
    gStream.error = error;
}

Ctx *BuildCtx(difftest::Context &ctx, std::mt19937 &rng, int side)
{
    Ctx *c = side == 0 ? ctx.Original<Ctx *(__cdecl *)()>(0x470bf0)() : Ctx::Create();
    gCtx = c;
    const unsigned entries = rng() % 9;
    for (unsigned i = 0; i < entries; ++i) {
        const uint32_t id = rng() % 3 == 0 ? uint32_t(rng()) : rng() % 12;
        c->mIdMap[id] = rng() % 4 == 0 ? Ctx::kNoMapping : uint32_t(rng() % 30);
    }
    const unsigned objects = rng() % 5;
    for (unsigned i = 0; i < objects; ++i) c->mObjects.push_back(NeighborDataRef(&gFakes[rng() % 8]));
    if (rng() % 3) c->mSource.Assign(&gFakes[8 + rng() % 4]);
    if (rng() % 3) {
        c->mDestination = reinterpret_cast<cIGZUnknown *>(&gFakes[8 + rng() % 4]);
        c->mDestination->AddRef();
    }
    c->mRefCount = rng() % 4;
    c->mKey.type = uint32_t(rng());
    c->mKey.group = uint32_t(rng());
    c->mKey.instance = uint32_t(rng());
    c->mKey.resource = uint32_t(rng());
    return c;
}

void Capture(Blob &b, Ctx *c)
{
    b.insert(b.end(), {0xeeee0000u, c->mRefCount, c->mContextGroup, c->mKey.type, c->mKey.group, c->mKey.instance, c->mKey.resource,
                       uint32_t(c->mIdMap.size()), uint32_t(c->mIdMap.bucket_count()), uint32_t(c->mObjects.size()),
                       Id(c->mSource.Get()), Id(c->mDestination)});
    for (const auto &e : c->mIdMap) b.insert(b.end(), {e.first, e.second});
    for (const auto &e : c->mObjects) b.push_back(Id(e.Get()));
    for (const auto &f : gFakes) b.push_back(uint32_t(f.refs));
}

void Destroy(difftest::Context &ctx, Ctx *c, int side)
{
    if (side == 0) ctx.Original<Ctx *(__thiscall *)(void *, uint32_t)>(0x470a60)(c, 1);
    else delete c;
}

// One case on both sides: build from the seed, `setup` adjusts the world, `call` runs the function (side 0 the original).
template <class Setup, class Call>
void Case(difftest::Context &ctx, const char *name, uint32_t seed, Setup setup, Call call)
{
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ResetFakes();
        std::mt19937 rng(seed);
        Ctx *c = BuildCtx(ctx, rng, side);
        setup(rng, c);
        gEv.clear();
        gJunk = seed * 0x9e3779b1u;
        const uint32_t r = call(side, rng, c);
        blobs[side] = gEv;
        blobs[side].push_back(r);
        Capture(blobs[side], c);
        gCtx = c;
        Destroy(ctx, c, side);
    }
    svcfx::Same(ctx, blobs[0], blobs[1], name, seed);
}

void NoSetup(std::mt19937 &, Ctx *) {}

void *AnyFake(std::mt19937 &rng) { return rng() % 5 == 0 ? nullptr : &gFakes[rng() % kFakes]; }

uint32_t Low8(uint32_t v) { return v & 0xff; }

using Query = uint8_t(__thiscall *)(void *, uint32_t, void **);

} // namespace

DIFF_TEST(FamilyContext_Create, 0x470bf0)
{
    for (uint32_t seed = 0; seed < 4; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetFakes();
            Ctx *c = side == 0 ? ctx.Original<Ctx *(__cdecl *)()>(0x470bf0)() : Ctx::Create();
            gCtx = c;
            Capture(blobs[side], c);
            blobs[side].push_back(uint32_t(c->mIdMap.max_load_factor() * 100));
            // Destroying it frees every block the factory made: the same sizes show the same allocations.
            difftest::FreeRecorder rec;
            Destroy(ctx, c, side);
            rec.Stop();
            size_t sizes[16];
            const unsigned n = unsigned(rec.SortedSizes(sizes, 16));
            blobs[side].push_back(n);
            for (unsigned i = 0; i < n; ++i) blobs[side].push_back(uint32_t(sizes[i]));
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "Create", seed);
    }
}

DIFF_TEST(FamilyContext_DeletingDestructor, 0x470a60)
{
    for (uint32_t seed = 0; seed < 80; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetFakes();
            std::mt19937 rng(seed);
            Ctx *c = BuildCtx(ctx, rng, side);
            gEv.clear();
            difftest::FreeRecorder rec;
            Destroy(ctx, c, side);
            rec.Stop();
            blobs[side] = gEv;
            blobs[side].push_back(rec.Freed(c));
            blobs[side].push_back(uint32_t(rec.Count()));
            size_t sizes[32];
            const unsigned n = unsigned(rec.SortedSizes(sizes, 32));
            for (unsigned i = 0; i < n; ++i) blobs[side].push_back(uint32_t(sizes[i]));
            for (const auto &f : gFakes) blobs[side].push_back(uint32_t(f.refs));
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed);
    }
}

DIFF_TEST(FamilyContext_QueryInterface, 0x470f40)
{
    const uint32_t ids[] = {0, 1, 2, 0x6db5bf2e, 0x6db5bf2d, 0x6db5bf2f, 0x456b8f1d, 0x456b8f1c, 0x6db6f3ff, 0x6db6f400, 0xe4fda3d4,
                            0xe4fda3d3, 0xdb5c0c2, 0xffffffff};
    uint32_t seed = 0;
    for (uint32_t id : ids) {
        for (int nullOut = 0; nullOut < 2; ++nullOut, ++seed) {
            Case(ctx, "QueryInterface", seed, NoSetup,
                 [&](int side, std::mt19937 &, Ctx *c) {
                     void *out = reinterpret_cast<void *>(0x1234);
                     void **target = nullOut ? nullptr : &out;
                     cITSFamilyDataImportExportContext *iface = c;
                     const uint32_t r = Low8(side == 0 ? ctx.Original<Query>(0x470f40)(c, id, target) : iface->QueryInterface(id, target));
                     Ev({Id(out)}); // 0x2000 + the offset into the context, or the untouched marker
                     return r;
                 });
        }
    }
}

DIFF_TEST(FamilyContext_QueryInterfaceThunk, 0x470f9d)
{
    const uint32_t ids[] = {1, 0x456b8f1d, 0xe4fda3d4, 0x6db6f3ff, 7};
    uint32_t seed = 0;
    for (uint32_t id : ids) {
        Case(ctx, "QueryInterfaceThunk", seed++, NoSetup,
             [&](int side, std::mt19937 &, Ctx *c) {
                 void *out = nullptr;
                 cIGZSerializable *face = c;
                 const uint32_t r = Low8(side == 0 ? ctx.Original<Query>(0x470f9d)(face, id, &out) : face->QueryInterface(id, &out));
                 Ev({Id(out)});
                 return r;
             });
    }
}

DIFF_TEST(FamilyContext_Release, 0x471080)
{
    for (uint32_t seed = 0; seed < 24; ++seed) {
        const uint32_t refs = seed % 6 == 5 ? 0xffffffffu : seed % 4;
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetFakes();
            std::mt19937 rng(seed);
            Ctx *c = BuildCtx(ctx, rng, side);
            c->mRefCount = refs;
            gEv.clear();
            difftest::FreeRecorder rec;
            cITSFamilyDataImportExportContext *iface = c;
            const uint32_t r = side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x471080)(c) : iface->Release();
            rec.Stop();
            blobs[side] = gEv;
            blobs[side].push_back(r);
            blobs[side].push_back(rec.Freed(c));
            if (!rec.Freed(c)) {
                Capture(blobs[side], c);
                Destroy(ctx, c, side);
            } else {
                for (const auto &f : gFakes) blobs[side].push_back(uint32_t(f.refs));
            }
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "Release", seed);
    }
}

DIFF_TEST(FamilyContext_ReleaseThunk, 0x471097)
{
    for (uint32_t seed = 0; seed < 8; ++seed) {
        const uint32_t refs = seed % 4;
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ResetFakes();
            std::mt19937 rng(seed);
            Ctx *c = BuildCtx(ctx, rng, side);
            c->mRefCount = refs;
            gEv.clear();
            difftest::FreeRecorder rec;
            cIGZSerializable *face = c;
            const uint32_t r = side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x471097)(face) : face->Release();
            rec.Stop();
            blobs[side] = gEv;
            blobs[side].push_back(r);
            blobs[side].push_back(rec.Freed(c));
            if (!rec.Freed(c)) {
                Capture(blobs[side], c);
                Destroy(ctx, c, side);
            } else {
                for (const auto &f : gFakes) blobs[side].push_back(uint32_t(f.refs));
            }
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "ReleaseThunk", seed);
    }
}

DIFF_TEST(FamilyContext_GetClassId, 0x470d30)
{
    Case(ctx, "GetClassId", 0, NoSetup, [&](int side, std::mt19937 &, Ctx *c) {
        cITSFamilyDataImportExportContext *iface = c;
        return side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x470d30)(c) : iface->GetClassId();
    });
}

DIFF_TEST(FamilyContext_GetGZCLSID, 0x470ddd)
{
    Case(ctx, "GetGZCLSID", 0, NoSetup, [&](int side, std::mt19937 &, Ctx *c) {
        cIGZSerializable *face = c;
        return side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x470ddd)(face) : face->GetGZCLSID();
    });
}

// Slots 12 and 27 forward a query to a held object.
static void QueryForwardTest(difftest::Context &ctx, uint32_t rva, bool source)
{
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Case(ctx, source ? "QuerySource" : "QueryDestination", seed,
             [&](std::mt19937 &rng, Ctx *c) {
                 if (seed % 5 == 0) {
                     if (source) {
                         c->mSource.Assign(nullptr);
                     } else if (cIGZUnknown *old = c->mDestination) {
                         c->mDestination = nullptr;
                         old->Release();
                     }
                 }
                 for (auto &f : gFakes) {
                     f.queryAnswer = rng() % 2;
                     f.queryOut = rng() % 2 ? &gFakes[12 + rng() % 4] : nullptr;
                 }
             },
             [&](int side, std::mt19937 &rng, Ctx *c) {
                 void *out = reinterpret_cast<void *>(0x77);
                 const uint32_t id = rng();
                 cITSFamilyDataImportExportContext *iface = c;
                 uint32_t r;
                 if (side == 0) r = ctx.Original<Query>(rva)(c, id, &out);
                 else r = source ? iface->QueryHeld(id, &out) : iface->QueryDestination(id, &out);
                 Ev({Id(out)});
                 // The answer is the low byte; with nothing held the original leaves eax as it was, so skip it then.
                 const bool held = source ? (c->mSource.Get() != nullptr) : (c->mDestination != nullptr);
                 return held ? Low8(r) : 0u;
             });
    }
}
DIFF_TEST(FamilyContext_QuerySource, 0x470d80) { QueryForwardTest(ctx, 0x470d80, true); }
DIFF_TEST(FamilyContext_QueryDestination, 0x470e00) { QueryForwardTest(ctx, 0x470e00, false); }

DIFF_TEST(FamilyContext_SetSource, 0x4711c0)
{
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Case(ctx, "SetSource", seed, NoSetup, [&](int side, std::mt19937 &rng, Ctx *c) {
            void *object = seed % 6 == 0 ? static_cast<void *>(c->mSource.Get()) : AnyFake(rng);
            cITSFamilyDataImportExportContext *iface = c;
            if (side == 0) ctx.Original<void(__thiscall *)(void *, void *)>(0x4711c0)(c, object);
            else iface->SetHeld(object);
            return 0u;
        });
    }
}

DIFF_TEST(FamilyContext_SetDestinationFrom, 0x471220)
{
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Case(ctx, "SetDestinationFrom", seed,
             [&](std::mt19937 &rng, Ctx *) {
                 for (auto &f : gFakes) {
                     f.queryAnswer = rng() % 2;
                     f.queryOut = rng() % 3 ? &gFakes[12 + rng() % 4] : nullptr;
                 }
             },
             [&](int side, std::mt19937 &rng, Ctx *c) {
                 void *object = AnyFake(rng);
                 cITSFamilyDataImportExportContext *iface = c;
                 // Our SetDestinationFrom passes a strict-aliasing-clean void * local rather than
                 // reinterpret_cast<void **>(&mDestination); verify out is non-null instead of comparing addresses.
                 gLogOutAddr = false;
                 if (side == 0) ctx.Original<void(__thiscall *)(void *, void *)>(0x471220)(c, object);
                 else iface->SetDestinationFrom(object);
                 gLogOutAddr = true;
                 return 0u;
             });
    }
    // Re-entrant Release: dropping `mDestination = nullptr;` before `old->Release()` would let
    // QueryDestination called inside Release() still observe the dangling mDestination.
    struct ReentrantFake {
        void **vt;
        uint32_t id;
        int32_t refs;
        uint32_t queryAnswer;
        Fake *queryOut;
        static uint32_t __fastcall Rel(ReentrantFake *self, void *)
        {
            void *qout = nullptr;
            const bool sawDest = gCtx && static_cast<cITSFamilyDataImportExportContext *>(gCtx)->QueryDestination(0x99887766u, &qout);
            Ev({evRelease, self->id, uint32_t(sawDest ? 1 : 0)});
            return uint32_t(--self->refs);
        }
        static uint32_t __fastcall Qry(ReentrantFake *self, void *, uint32_t id, void **)
        {
            Ev({evQuery, self->id, id, 0u});
            return 0u;
        }
        static uint32_t __fastcall Add(ReentrantFake *self, void *) { return uint32_t(++self->refs); }
    };
    void *reentVT[4] = {reinterpret_cast<void *>(&ReentrantFake::Qry), reinterpret_cast<void *>(&ReentrantFake::Add),
                        reinterpret_cast<void *>(&ReentrantFake::Rel), nullptr};
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ResetFakes();
        ReentrantFake rf{reentVT, 999, 2, 0, nullptr};
        Ctx *c = side == 0 ? ctx.Original<Ctx *(__cdecl *)()>(0x470bf0)() : Ctx::Create();
        gCtx = c;
        c->mDestination = reinterpret_cast<cIGZUnknown *>(&rf);
        gEv.clear();
        cITSFamilyDataImportExportContext *iface = c;
        gLogOutAddr = false;
        if (side == 0) ctx.Original<void(__thiscall *)(void *, void *)>(0x471220)(c, &gFakes[0]);
        else iface->SetDestinationFrom(&gFakes[0]);
        gLogOutAddr = true;
        blobs[side] = gEv;
        blobs[side].push_back(uint32_t(rf.refs));
        blobs[side].push_back(c->mDestination ? 1u : 0u);
        Destroy(ctx, c, side);
    }
    svcfx::Same(ctx, blobs[0], blobs[1], "SetDestinationFrom_ReentrantRelease", 0);
}

// Non-hooked virtual slots exercised through both real vtables (B3), plus routed GetClassId adapter test (B2).
DIFF_TEST(FamilyContext_OtherSlots, 0x470bf0)
{
    using KeyFn = void(__thiscall *)(void *, cGZPersistResourceKey *);
    using SetKeyFn = uint8_t(__thiscall *)(void *, const cGZPersistResourceKey *);
    using U32Fn = uint32_t(__thiscall *)(void *);
    using SetU32Fn = uint8_t(__thiscall *)(void *, uint32_t);
    using VoidSetU32Fn = void(__thiscall *)(void *, uint32_t);
    using PtrFn = void *(__thiscall *)(void *);

    for (uint32_t seed = 0; seed < 8; ++seed) {
        Case(ctx, "OtherSlots", seed, NoSetup, [&](int side, std::mt19937 &rng, Ctx *c) {
            cITSFamilyDataImportExportContext *iface = c;
            void **vt = *reinterpret_cast<void ***>(c);
            const auto callU32 = [&](unsigned slot) {
                return side == 0 ? reinterpret_cast<U32Fn>(vt[slot])(c) : 0u;
            };
            const uint32_t rAdd = side == 0 ? callU32(1) : iface->AddRef();
            const uint32_t rRef = side == 0 ? callU32(11) : iface->GetRefCount();
            cGZPersistResourceKey got{};
            if (side == 0) reinterpret_cast<KeyFn>(vt[3])(c, &got);
            else got = iface->GetKey();
            const cGZPersistResourceKey setK{rng(), rng(), rng(), rng()};
            const uint32_t rSetKey = side == 0 ? Low8(reinterpret_cast<SetKeyFn>(vt[4])(c, &setK)) : uint32_t(iface->SetKey(setK) ? 1 : 0);
            const uint32_t rType = side == 0 ? callU32(5) : iface->GetType();
            const uint32_t rGroup = side == 0 ? callU32(6) : iface->GetGroup();
            const uint32_t rInst = side == 0 ? callU32(7) : iface->GetInstance();
            const uint32_t newT = rng(), newG = rng(), newI = rng(), newCG = rng();
            const uint32_t rSetT = side == 0 ? Low8(reinterpret_cast<SetU32Fn>(vt[8])(c, newT)) : uint32_t(iface->SetType(newT) ? 1 : 0);
            const uint32_t rSetG = side == 0 ? Low8(reinterpret_cast<SetU32Fn>(vt[9])(c, newG)) : uint32_t(iface->SetGroup(newG) ? 1 : 0);
            const uint32_t rSetI = side == 0 ? Low8(reinterpret_cast<SetU32Fn>(vt[10])(c, newI)) : uint32_t(iface->SetInstance(newI) ? 1 : 0);
            const uint32_t rCG0 = side == 0 ? callU32(14) : iface->GetContextGroup();
            if (side == 0) reinterpret_cast<VoidSetU32Fn>(vt[15])(c, newCG);
            else iface->SetContextGroup(newCG);
            const uint32_t rCG1 = side == 0 ? callU32(14) : iface->GetContextGroup();
            void *asRes = side == 0 ? reinterpret_cast<PtrFn>(vt[21])(c) : static_cast<void *>(iface->AsPersistResource());
            Ev({rAdd, rRef, got.type, got.group, got.instance, got.resource, rSetKey, rType, rGroup, rInst, rSetT, rSetG, rSetI,
                rCG0, rCG1, Id(asRes)});
            return 0u;
        });
    }
    // Routed adapter check for GetClassId (0x470d30) with a trap vtable (proves adapter never dispatches virtually).
    void *trapVT[32]{};
    struct TrapObj {
        void **vt;
    } fake{trapVT};
    const uint32_t origId = ctx.Original<U32Fn>(0x470d30)(&fake);
    const uint32_t oursId = cTSFamilyDataImportExportContextAdapters::GetClassId(reinterpret_cast<Ctx *>(&fake), nullptr);
    svcfx::Same(ctx, {origId}, {oursId}, "GetClassId_AdapterTrapVT", 0);
}

DIFF_TEST(FamilyContext_AddObject, 0x470b00)
{
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Case(ctx, "AddObject", seed, NoSetup, [&](int side, std::mt19937 &rng, Ctx *c) {
            void *object = AnyFake(rng);
            cITSFamilyDataImportExportContext *iface = c;
            if (side == 0) ctx.Original<void(__thiscall *)(void *, void *)>(0x470b00)(c, object);
            else iface->AddObject(object);
            return 0u;
        });
    }
}

DIFF_TEST(FamilyContext_RemoveObject, 0x471130)
{
    for (uint32_t seed = 0; seed < 80; ++seed) {
        Case(ctx, "RemoveObject", seed,
             [&](std::mt19937 &, Ctx *c) {
                 if (seed % 4 == 0) c->mObjects.clear();
                 c->mObjects.push_back(NeighborDataRef(&gFakes[seed % 8])); // duplicates of one object
                 c->mObjects.push_back(NeighborDataRef(&gFakes[seed % 8]));
             },
             [&](int side, std::mt19937 &rng, Ctx *c) {
                 void *object = seed % 7 == 0 ? static_cast<void *>(&gFakes[15]) : static_cast<void *>(&gFakes[rng() % 8]);
                 cITSFamilyDataImportExportContext *iface = c;
                 if (side == 0) ctx.Original<void(__thiscall *)(void *, void *)>(0x471130)(c, object);
                 else iface->RemoveObject(object);
                 return 0u;
             });
    }
}

DIFF_TEST(FamilyContext_ClearObjects, 0x470bc0)
{
    for (uint32_t seed = 0; seed < 20; ++seed) {
        Case(ctx, "ClearObjects", seed, NoSetup, [&](int side, std::mt19937 &, Ctx *c) {
            cITSFamilyDataImportExportContext *iface = c;
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x470bc0)(c);
            else iface->ClearObjects();
            // The emptied list must be a valid empty list again.
            Ev({uint32_t(c->mObjects.size()), uint32_t(c->mObjects.begin() == c->mObjects.end())});
            return 0u;
        });
    }
}

// Slots 19 and 23 append to a caller's vector in the allocator service's memory.
DIFF_TEST(FamilyContext_CopyObjects, 0x470d40)
{
    svcfx::AllocatorScope allocator;
    for (uint32_t seed = 0; seed < 80; ++seed) {
        Case(ctx, "CopyObjects", seed, NoSetup, [&](int side, std::mt19937 &rng, Ctx *c) {
            auto *out = new ServicePointerVector();
            const unsigned preset = rng() % 7;
            if (seed % 3 == 0) out->reserve(preset + rng() % 6);
            for (unsigned i = 0; i < preset; ++i) out->push_back(reinterpret_cast<void *>(uintptr_t(0x1000 + i)));
            cITSFamilyDataImportExportContext *iface = c;
            if (side == 0) ctx.Original<void(__thiscall *)(void *, void *)>(0x470d40)(c, out);
            else iface->CopyObjects(out);
            Ev({uint32_t(out->size()), uint32_t(out->capacity())});
            for (void *v : *out) Ev({Id(v)});
            delete out;
            return 0u;
        });
    }
}

DIFF_TEST(FamilyContext_CopyIds, 0x470da0)
{
    svcfx::AllocatorScope allocator;
    for (uint32_t seed = 0; seed < 80; ++seed) {
        Case(ctx, "CopyIds", seed, NoSetup, [&](int side, std::mt19937 &rng, Ctx *c) {
            auto *out = new ServiceWordVector();
            const unsigned preset = rng() % 7;
            if (seed % 3 == 0) out->reserve(preset + rng() % 6);
            for (unsigned i = 0; i < preset; ++i) out->push_back(0x1000 + i);
            cITSFamilyDataImportExportContext *iface = c;
            if (side == 0) ctx.Original<void(__thiscall *)(void *, void *)>(0x470da0)(c, out);
            else iface->CopyFamilyIds(out);
            Ev({uint32_t(out->size()), uint32_t(out->capacity())});
            for (uint32_t v : *out) Ev({v});
            delete out;
            return 0u;
        });
    }
}

DIFF_TEST(FamilyContext_AddId, 0x470eb0)
{
    for (uint32_t seed = 0; seed < 120; ++seed) {
        Case(ctx, "AddId", seed, NoSetup, [&](int side, std::mt19937 &rng, Ctx *c) {
            // Half of the ids are ones the table holds (the first entry), the rest new.
            const uint32_t id = (seed % 2 && !c->mIdMap.empty()) ? c->mIdMap.begin()->first : uint32_t(rng() % 3 ? rng() % 40 : rng());
            cITSFamilyDataImportExportContext *iface = c;
            if (side == 0) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x470eb0)(c, id);
            else iface->AddFamilyId(id);
            return 0u;
        });
    }
}

DIFF_TEST(FamilyContext_SetMappedId, 0x4710a0)
{
    for (uint32_t seed = 0; seed < 120; ++seed) {
        Case(ctx, "SetMappedId", seed, NoSetup, [&](int side, std::mt19937 &rng, Ctx *c) {
            const uint32_t id = (seed % 2 && !c->mIdMap.empty()) ? c->mIdMap.begin()->first : uint32_t(rng() % 20);
            const uint32_t mapped = rng() % 5 == 0 ? Ctx::kNoMapping : uint32_t(rng());
            cITSFamilyDataImportExportContext *iface = c;
            using Fn = uint8_t(__thiscall *)(void *, uint32_t, uint32_t);
            return Low8(side == 0 ? ctx.Original<Fn>(0x4710a0)(c, id, mapped) : iface->SetMappedFamilyId(id, mapped));
        });
    }
}

DIFF_TEST(FamilyContext_GetMappedId, 0x470e20)
{
    for (uint32_t seed = 0; seed < 120; ++seed) {
        Case(ctx, "GetMappedId", seed, NoSetup, [&](int side, std::mt19937 &rng, Ctx *c) {
            const uint32_t id = (seed % 2 && !c->mIdMap.empty()) ? c->mIdMap.begin()->first : uint32_t(rng() % 20);
            uint32_t out = 0x5a5a5a5a;
            cITSFamilyDataImportExportContext *iface = c;
            using Fn = uint8_t(__thiscall *)(void *, uint32_t, uint32_t *);
            const uint32_t r = Low8(side == 0 ? ctx.Original<Fn>(0x470e20)(c, id, &out) : iface->GetMappedFamilyId(id, &out));
            Ev({out});
            return r;
        });
    }
}

DIFF_TEST(FamilyContext_Write, 0x471260)
{
    for (uint32_t seed = 0; seed < 60; ++seed) {
        Case(ctx, "Write", seed, [&](std::mt19937 &, Ctx *) { SetupStream(false, {}, seed % 4 == 0); },
             [&](int side, std::mt19937 &, Ctx *c) {
                 cIGZSerializable *face = c;
                 auto *stream = reinterpret_cast<ifaces::cIGZOStream *>(&gStream);
                 return Low8(side == 0 ? ctx.Original<uint8_t(__thiscall *)(void *, void *)>(0x471260)(face, &gStream) : face->Write(stream));
             });
    }
}

DIFF_TEST(FamilyContext_Read, 0x470fb0)
{
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Case(ctx, "Read", seed,
             [&](std::mt19937 &rng, Ctx *) {
                 // Versions 0 .. 3; counts small; ids from a small range (duplicates, collisions with the table's) or wide.
                 Blob script;
                 const uint32_t version = seed % 4;
                 script.push_back(version);
                 if (version >= 2) {
                     const uint32_t count = seed % 9 == 0 ? 0 : rng() % 6;
                     script.push_back(count);
                     for (uint32_t i = 0; i < count; ++i) {
                         script.push_back(rng() % 3 == 0 ? uint32_t(rng()) : rng() % 12);
                         script.push_back(rng() % 4 == 0 ? Ctx::kNoMapping : uint32_t(rng() % 30));
                     }
                 } else if (version == 1) {
                     script.push_back(rng() % 12);
                 }
                 if (seed % 11 == 0) script.resize(script.size() / 2 + 1); // short scripts: later reads see zeros
                 SetupStream(true, script, seed % 5 == 0);
             },
             [&](int side, std::mt19937 &, Ctx *c) {
                 cIGZSerializable *face = c;
                 auto *stream = reinterpret_cast<ifaces::cIGZIStream *>(&gStream);
                 difftest::FreeRecorder rec; // the table's nodes and buckets are allocated and freed the same way
                 const uint32_t r = Low8(side == 0 ? ctx.Original<uint8_t(__thiscall *)(void *, void *)>(0x470fb0)(face, &gStream) : face->Read(stream));
                 rec.Stop();
                 Ev({uint32_t(rec.Count())});
                 return r;
             });
    }
}
