// nTSSG::cPoolManager (lane 261207h, WL-B2b) against the original, through the lotfx fixture (tests/lotfx.h).
//
// Pool_Manager: per seed, a manager from the original factory 0x30c060 (a quarter of the seeds the constructor
// 0x30ba30) and one from ours, then the same random operations through their vtables (both faces): Init, Shutdown,
// Update, Clear, MarkDirty, UpdateViewers, CausticsEnabled, QueryInterface, DoMessage and the final Release. The two
// visibility filters are driven where the manager hands them to a viewer: their QueryInterface, Accept and last Release.
// After each operation: the members; at the end the call log and the fakes' counts.
// Stand-ins over both sides: the texture manager, device enum, display list and render group registry getters, and the
// two tree walkers SetFlagInTree and SetLayersByFlag.
//
// Narrowing (docs/verification.md): Update and DoMessage run with the scene present (the game updates the lot only
// with its scene made); the framework's classes the manager asks for are always there.
#include "lotfx.h"

#include "code_patch.h"
#include "free_recorder.h"
#include "gz/GraphicServices.h"
#include "gz/cIGZPropertySet.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/DetailObject.h"
#include "sg/cIViewerRefNode.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cPoolManager.h"
#include "sg/cRenderGroupManager.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cRenderableNodeImpl.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cViewerRefNodeImpl.h"

#include <cstdio>
#include <cstring>
#include <random>

namespace {

using lotfx::F;
using Manager = nTSSG::cPoolManager;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;

// The world database's helpers and the object fakes are free here (no planted world, no game objects).
enum : unsigned {
    kShapeRef = lotfx::kHolder, kShape = lotfx::kLotLink, kNode = lotfx::kLot, kGeometry = lotfx::kCatalog,
    kViewer = lotfx::kCatalogEntry, kReflection = lotfx::kSettings, kTarget = lotfx::kTerrain,
    kTextures = lotfx::kRoofs, kDevice = lotfx::kPools, kWalls = lotfx::kCurved, kScene = lotfx::kPartitions,
    kWorld = lotfx::kOutside, kLights = lotfx::kWallGraph, kDisplay = lotfx::kLighting, kRegistry = lotfx::kFirstFree,
    kBounded, kProps,
};
static_assert(uint32_t(kProps) < uint32_t(svcfx::kFakes), "fits");
constexpr uint32_t kSgSystemCell = 0x10cc29c;
constexpr uint32_t kSettingsId = 0x0ac1887e;
constexpr uint32_t kShapeRefClass = 0x65245517, kPoolNodeClass = 0x4f46c335, kCausticsViewerClass = 0xdca76dbb,
                   kReflectionClass = 0x0c152b8e;
constexpr uint32_t kGeometryIid = 0x5ba38381;
constexpr uint32_t evText = 0x70, evStep = 0x72, evWords = 0x73, evViewer = 0x74, evFilter = 0x75, evStand = 0x76;

std::mt19937 gRng; // the fakes' answers within a side (reseeded per side)

template <class T> T *Ptr(uint32_t a) { return reinterpret_cast<T *>(uintptr_t(a)); }

void LogText(const char *text)
{
    Ev(evText);
    if (!text) return Ev(0xffffffff);
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
}
void LogWords(const void *p, size_t count)
{
    Ev(evWords);
    for (size_t i = 0; i < count; ++i) Ev(static_cast<const uint32_t *>(p)[i]);
}
float Coordinate() { return float(int32_t(gRng() % 4001) - 2000) / 128.0f; }
void Floats(void *out, size_t count)
{
    for (size_t i = 0; i < count; ++i) static_cast<float *>(out)[i] = Coordinate();
}

// ---- the fakes' handlers ----
uint32_t TextArg(Obj *, uint32_t *a)
{
    LogText(Ptr<const char>(a[0]));
    return gRng() % 2;
}
uint32_t TwoTexts(Obj *, uint32_t *a)
{
    LogText(Ptr<const char>(a[0]));
    LogText(Ptr<const char>(a[1]));
    return gRng() % 2;
}
uint32_t AddTexture(Obj *, uint32_t *a)
{
    LogText(Ptr<const char>(a[1]));
    return 1;
}
uint32_t FindOrLoad(Obj *, uint32_t *a)
{
    LogText(Ptr<const char>(a[0]));
    return gRng() % 8 ? gRng() % 5 : 0xffffffffu;
}
uint32_t GetTexture(Obj *, uint32_t *) { return gRng() % 6 ? P(&F(kTarget)) : 0; }
uint32_t QueryTarget(Obj *self, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cIRenderTargetTexture::kIid && gRng() % 8) return lotfx::HandOut(a[1], *self);
    *Ptr<void *>(a[1]) = nullptr;
    return 0;
}
uint32_t TargetClear(Obj *, uint32_t *a)
{
    LogWords(Ptr<void>(a[1]), 4);
    Ev(a[2]);
    Ev(a[3]);
    return 0;
}
// Create (eight stack words): past the shared fixture's seven.
uint32_t __fastcall TargetCreate(Obj *self, void *, uint32_t w, uint32_t h, uint32_t format, uint32_t alpha,
                                 uint32_t stencil, uint32_t a5, const float *colour, uint32_t a7)
{
    Ev(evViewer);
    Ev(self->id);
    for (uint32_t x : {w, h, format, alpha, stencil, a5}) Ev(x);
    LogWords(colour, 4);
    Ev(a7);
    return 1;
}
uint32_t NodeQuery(Obj *, uint32_t *a)
{
    if (a[0] == kGeometryIid) return lotfx::HandOut(a[1], F(kGeometry));
    *Ptr<void *>(a[1]) = nullptr;
    return 0;
}
uint32_t Words3(Obj *, uint32_t *a)
{
    LogWords(Ptr<void>(a[0]), 3);
    return 0;
}
uint32_t Words4(Obj *, uint32_t *a)
{
    LogWords(Ptr<void>(a[0]), 4);
    return 0;
}
uint32_t Words16(Obj *, uint32_t *a)
{
    LogWords(Ptr<void>(a[0]), 16);
    return 0;
}
uint32_t Parent(Obj *, uint32_t *) { return gRng() % 3 ? P(&F(kScene)) : 0; }
uint32_t GetProperty(Obj *, uint32_t *a)
{
    LogText(Ptr<const GZServiceString>(a[0])->c_str());
    if (gRng() % 6) Ptr<uint8_t>(a[1])[4] = gRng() % 5 != 0;
    return 1;
}
uint32_t SunOut(Obj *, uint32_t *a)
{
    Floats(Ptr<void>(a[0]), 3);
    if (gRng() % 16 == 0) std::memset(Ptr<void>(a[0]), 0, 12);
    return a[0];
}
uint32_t WallBounds(Obj *, uint32_t *a)
{
    Ev(a[0]);
    float *const box = Ptr<float>(a[1]);
    for (int i = 0; i < 3; ++i) {
        box[i] = Coordinate();
        box[i + 3] = box[i] + float(gRng() % 40) / 4.0f;
    }
    if (gRng() % 8 == 0) box[2] = box[5] = 0.0f; // a ground at 0: no reflection viewer
    else if (gRng() % 6 == 0) { // the edges of "zero": a few float steps either side of it
        static constexpr uint32_t kSteps[] = {1, 0x1f, 0x20, 0x3f, 0x40, 0x80000000, 0x80000001, 0x8000001f,
                                              0x80000020, 0x8000003f};
        const uint32_t bits = kSteps[gRng() % 10];
        std::memcpy(&box[2], &bits, 4);
        std::memcpy(&box[5], &bits, 4);
    }
    if (gRng() % 10 == 0) {
        const unsigned axis = gRng() % 3;
        box[axis] = box[axis + 3] + 1.0f; // empty along one axis
    }
    return gRng() % 8 != 0;
}
uint32_t LocalTransform(Obj *, uint32_t *a)
{
    float *const v = Ptr<float>(a[0]);
    Floats(v, 3);
    float length = 0;
    for (int i = 3; i < 7; ++i) {
        v[i] = Coordinate() + 0.5f / 128.0f;
        length += v[i] * v[i];
    }
    for (int i = 3; i < 7; ++i) v[i] /= std::sqrt(length);
    return a[0];
}
uint32_t SetClear(Obj *, uint32_t *a)
{
    LogWords(Ptr<void>(a[0]), 7);
    return 0;
}
uint32_t LayerState(Obj *, uint32_t *a)
{
    Ptr<uint32_t>(a[0])[0] = gRng() % 2 ? gRng() : 1u << (gRng() % 32);
    Ptr<uint32_t>(a[0])[1] = gRng();
    return a[0];
}
uint32_t BoundedQuery(Obj *self, uint32_t *a)
{
    if (a[0] == nGZSceneGraph::cRenderableNodeImpl::kIid && gRng() % 3) return lotfx::HandOut(a[1], *self);
    Ev(a[0]);
    *Ptr<void *>(a[1]) = nullptr;
    return 0;
}
uint32_t BoundedFlags(Obj *, uint32_t *)
{
    static constexpr uint32_t kFlags[] = {0, 0x100, 0x40000, 0x400000, 0x1000000, 0x2000000, 0x4000000, 0x200};
    return kFlags[gRng() % 8] | (gRng() % 8 == 0 ? gRng() : 0);
}
uint32_t BoundAndPlane(Obj *, uint32_t *a)
{
    Ev(svcfx::Norm(a[0]));
    LogWords(Ptr<void>(a[1]), 4);
    Ev(a[2]);
    return 0;
}

// The filter the manager hands a viewer (SetVisibilityFilter), exercised and let go.
uint32_t Filter(Obj *, uint32_t *a)
{
    auto *const filter = static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(Ptr<cIGZUnknown>(a[0]));
    Ev(evFilter);
    Ev(filter->AddRef());
    for (uint32_t iid : {0x8a67504eu, 1u, 0x1234u}) {
        void *out = nullptr;
        const bool r = filter->QueryInterface(iid, &out);
        Ev(r);
        Ev(out == filter ? 1 : out ? 2 : 0);
        // ORIGINAL-BUG 0x263950: by its own id the filter is counted although the answer is false
        if (out) Ev(static_cast<cIGZUnknown *>(out)->Release());
    }
    for (int i = 0; i < 12; ++i)
        Ev(filter->Accept(reinterpret_cast<nGZSceneGraph::cIBoundedNode *>(&F(kBounded)), nullptr));
    Ev(filter->Release()); // the last: deleted
    return 0;
}

// ---- the viewers: slots past the shared fixture's 96 ----
constexpr unsigned kViewerSlots = 147;
void *gViewerTable[2][kViewerSlots];
nGZSceneGraph::cViewerRefEntry gEntry;

void ViewerEvent(Obj *self, unsigned slot)
{
    Ev(evViewer);
    Ev(self->id);
    Ev(slot);
}
template <unsigned S> uint32_t __fastcall V0(Obj *self, void *) { ViewerEvent(self, S); return 0; }
template <unsigned S> uint32_t __fastcall V1(Obj *self, void *, uint32_t a)
{
    ViewerEvent(self, S);
    Ev(a);
    return 0;
}
template <unsigned S> uint32_t __fastcall V2(Obj *self, void *, uint32_t a, uint32_t b)
{
    ViewerEvent(self, S);
    Ev(a);
    Ev(S == 130 ? b & 0xff : b);
    return 0;
}
uint32_t __fastcall VFilter(Obj *self, void *, uint32_t filter)
{
    ViewerEvent(self, 103);
    return Filter(self, &filter);
}
uint32_t __fastcall VBoundAndPlane(Obj *self, void *, uint32_t bound, uint32_t plane, uint32_t flags)
{
    ViewerEvent(self, 101);
    uint32_t a[] = {bound, plane, flags};
    return BoundAndPlane(self, a);
}
uint32_t __fastcall VClearInfo(Obj *self, void *, nGZSceneGraph::cViewerClearInfo *out)
{
    ViewerEvent(self, 104);
    LogWords(out->mColor, 4); // what the caller preset
    out->mFlags = gRng() % 4;
    if (gRng() % 2) Floats(out->mColor, 4);
    out->mDepth = Coordinate();
    out->mStencil = gRng() % 256;
    return 0;
}
uint32_t __fastcall VHandleTexture(Obj *self, void *)
{
    ViewerEvent(self, 109);
    return gRng() % 4 ? P(&F(kTarget)) : 0;
}
uint32_t __fastcall VViewport(Obj *self, void *, uint32_t i, uint32_t x, uint32_t y, uint32_t w, uint32_t h)
{
    ViewerEvent(self, 128);
    for (uint32_t v : {i, x, y, w, h}) Ev(v);
    return 0;
}
uint32_t __fastcall VOrtho(Obj *self, void *, uint32_t i, uint32_t l, uint32_t r, uint32_t b, uint32_t t, uint32_t n,
                           uint32_t f)
{
    ViewerEvent(self, 136);
    for (uint32_t v : {i, l, r, b, t, n, f}) Ev(v);
    return 0;
}
void *__fastcall VEntry(Obj *self, void *, uint32_t index)
{
    ViewerEvent(self, 139);
    Ev(index);
    Floats(gEntry.mProjection, 16);
    return &gEntry;
}
void *__fastcall VView(Obj *self, void *, uint32_t out, uint32_t index)
{
    ViewerEvent(self, 140);
    Ev(index);
    LocalTransform(self, &out);
    return Ptr<void>(out);
}

void WireViewer(unsigned which, unsigned fake)
{
    Obj &o = F(fake);
    o.Set(34, 0, 0, &Parent);
    o.Set(53, "x", 0, &LocalTransform);
    o.Set(65, "x", 0, &Words4);
    o.Set(66, "d");
    o.Set(77, "x", 0, &TextArg);
    o.Set(79, "x", 0, &TextArg);
    o.Set(80, "d");
    o.Set(81, "d");
    o.Set(86, "x", 0, &LayerState);
    o.Set(91, "x", 0, &SetClear);
    o.Set(94, "d");
    void **const table = gViewerTable[which];
    std::memset(table, 0, sizeof gViewerTable[which]);
    std::memcpy(table, o.table, sizeof o.table);
    auto put = [&](unsigned slot, auto fn) { table[slot] = reinterpret_cast<void *>(fn); };
    put(97, &V1<97>);
    put(98, &V1<98>);
    put(101, &VBoundAndPlane);
    put(103, &VFilter);
    put(104, &VClearInfo);
    put(109, &VHandleTexture);
    put(123, &V0<123>);
    put(124, &V1<124>);
    put(128, &VViewport);
    put(130, &V2<130>);
    put(131, &V2<131>);
    put(136, &VOrtho);
    put(139, &VEntry);
    put(140, &VView);
    o.vt = table;
}

// ---- stand-ins ----
void *__cdecl StandTextures() { return &F(kTextures); }
void *__cdecl StandDeviceEnum() { return &F(kDevice); }
void *__cdecl StandDisplay() { return &F(kDisplay); }
void *__cdecl StandRegistry() { return &F(kRegistry); }
void __cdecl StandSetFlagInTree(void *node, int32_t flag, int32_t on)
{
    Ev(evStand);
    Ev(svcfx::Norm(P(node)));
    Ev(uint32_t(flag));
    Ev(uint32_t(on) & 0xff);
}
void __cdecl StandSetLayers(void *node, int32_t flag, const char *add, const char *remove, int32_t depth)
{
    Ev(evStand);
    Ev(svcfx::Norm(P(node)));
    Ev(uint32_t(flag));
    LogText(add);
    LogText(remove);
    Ev(uint32_t(depth));
}

void BuildSide(uint32_t seed)
{
    gRng.seed(seed * 2654435761u + 11);
    lotfx::Build();
    lotfx::Provide(kShapeRefClass, kShapeRef);
    lotfx::Provide(nGZSceneGraph::cShape::kClassId, kShape);
    lotfx::Provide(kPoolNodeClass, kNode);
    lotfx::Provide(kCausticsViewerClass, kViewer);
    lotfx::Provide(kReflectionClass, kReflection);
    lotfx::Provide(nGZSceneGraph::cRenderTargetTexture::kDirectorClassId, kTarget);
    lotfx::ProvideService(kSettingsId, kProps);

    F(kShapeRef).Set(34, 0, 0, &Parent);
    F(kShapeRef).Set(64, "x", 0, &Words3);
    F(kShapeRef).Set(94, "p");
    F(kShape).Set(34, "xx", 0, &TwoTexts);
    F(kShape).Set(41, "pd", 1);
    F(kNode).Set(0, "dx", 0, &NodeQuery);
    F(kNode).Set(3, 0);
    F(kNode).Set(4, "d");
    F(kNode).Set(5, "dddd");
    F(kNode).Set(6, 0);
    WireViewer(0, kViewer);
    WireViewer(1, kReflection);

    F(kTarget).Set(0, "dx", 0, &QueryTarget);
    F(kTarget).Set(6, 0, gRng() % 5 != 0);
    F(kTarget).Set(10, "ddd");
    F(kTarget).Set(13, "dxdd", 0, &TargetClear);
    F(kTarget).table[9] = reinterpret_cast<void *>(&TargetCreate);

    F(kTextures).Set(17, "x", 0, &FindOrLoad);
    F(kTextures).Set(18, "d");
    F(kTextures).Set(19, "d");
    F(kTextures).Set(20, "pxd", 0, &AddTexture);
    F(kTextures).Set(23, "d", 0, &GetTexture);
    F(kTextures).Set(25, "x", 0, &TextArg);
    F(kDevice).Set(21, "d", gRng() % 4);
    F(kProps).Set(9, "xx", 0, &GetProperty);

    F(lotfx::kStateService).Set(34, 0, &F(kWalls));
    F(lotfx::kStateService).Set(49, 0, &F(kLights));
    F(lotfx::kSceneManager).Set(11, "pp");
    F(lotfx::kSceneManager).Set(17, 0, &F(kScene));
    F(kLights).Set(30, "x", 0, &SunOut);
    F(kWalls).Set(31, "dx", 0, &WallBounds);
    F(kScene).Set(45, "p");
    F(kScene).Set(46, "p");
    F(kDisplay).Set(36, "x", 0, &Words16);
    F(kDisplay).Set(37, "x", 0, &Words3);
    F(kRegistry).Set(3, "x", 0, [](Obj *, uint32_t *a) -> uint32_t {
        LogText(Ptr<const char>(a[0]));
        return gRng() % 32;
    });
    F(kBounded).Set(0, "dx", 0, &BoundedQuery);
    F(kBounded).Set(49, 0, 0, &BoundedFlags);
    F(kBounded).Set(86, "x", 0, &LayerState);
    F(kWorld).Set(88, 0, uint32_t(-1));
    *GameAddress<void *>(worldsvc::kWorldDbCell) = &F(kWorld);
}

void DumpManager(Blob &b, const Manager *m)
{
    b.push_back(m->mInitialised);
    b.push_back(m->mRefCount);
    b.push_back(uint32_t(m->mMessageIds.size()));
    for (uint32_t id : m->mMessageIds) b.push_back(id);
    b.push_back(m->mCausticsTarget.mId);
    b.push_back(m->mUnidentifiedTexture.mId);
    for (const void *p : {static_cast<const void *>(m->mCausticsViewer.Get()),
                          static_cast<const void *>(m->mReflectionViewer.Get()),
                          static_cast<const void *>(m->mUnidentified28.Get()),
                          static_cast<const void *>(m->mUnidentified2c.Get()),
                          static_cast<const void *>(m->mShapeRef.Get()), static_cast<const void *>(m->mNode.Get()),
                          static_cast<const void *>(m->mGeometry.Get()), static_cast<const void *>(m->mShape.Get())})
        b.push_back(svcfx::Norm(P(p)));
    b.push_back(m->mDirty);
    b.push_back(m->mMatrixPending);
    b.push_back(m->mCausticsEnabled);
}

template <class R, class... A> R Slot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

struct Counts {
    unsigned enabled = 0, built = 0, rendered = 0, matrix = 0, placed = 0, reflected = 0, disturbed = 0, cleared = 0,
             freedAll = 0;
};

Blob RunSide(difftest::Context &ctx, uint32_t seed, bool original, Counts &counts)
{
    std::mt19937 rng(seed * 7 + 3);
    BuildSide(seed);
    Blob b;
    Manager *m;
    if (seed % 4 == 1) {
        void *const memory = ::operator new(Manager::kSize);
        std::memset(memory, 0xcd, Manager::kSize);
        using Construct = Manager *(__fastcall *)(void *, void *);
        const Construct construct =
            original ? ctx.Original<Construct>(0x30ba30) : &nTSSG::cPoolManagerAdapters::Construct;
        m = construct(memory, nullptr);
        b.push_back(m == memory);
    } else {
        m = original ? ctx.Original<Manager *(__cdecl *)()>(0x30c060)() : Manager::Create();
    }
    b.push_back(original ? ctx.Original<uint32_t(__cdecl *)()>(0x30c0c0)() : Manager::DirectorClassId());
    // The padding byte past the three flags is left as the memory had it.
    svcfx::AddRange(m, Manager::kSize, 0x6d000000);
    void *const face0 = m;
    void *const face4 = reinterpret_cast<uint8_t *>(m) + 4;
    b.push_back(Slot<uint32_t>(face0, 1));
    const bool extra = seed % 2 != 0;
    if (extra) b.push_back(Slot<uint32_t>(face4, 1));
    if (rng() % 8) b.push_back(uint8_t(Slot<bool>(face0, 3)));
    DumpManager(b, m);
    // The two references nothing in the class sets: planted, so their releases show.
    if (seed % 3 == 0) {
        for (auto *ref : {&m->mUnidentified28, &m->mUnidentified2c}) {
            cIGZUnknown *const fake = reinterpret_cast<cIGZUnknown *>(&F(ref == &m->mUnidentified28 ? kShape : kGeometry));
            fake->AddRef();
            *ref->AsPPVoid() = fake;
        }
    }

    for (unsigned step = 0, steps = 6 + rng() % 24; step < steps; ++step) {
        Ev(evStep);
        Ev(step);
        uint32_t r = 0;
        switch (rng() % 14) {
        case 0: r = uint8_t(Slot<bool>(face0, 3)); break;
        case 1:
            if (rng() % 3 == 0) r = uint8_t(Slot<bool>(face0, 4));
            break;
        case 2:
        case 3:
        case 4: {
            F(kWorld).Set(88, 0, uint32_t(int32_t(rng() % 6) - 4));
            const float seconds = float(rng() % 100) / 64.0f;
            const bool had = bool(m->mShapeRef), pending = m->mMatrixPending;
            Slot<void>(face0, 5, seconds);
            if (!original) {
                if (!had && m->mShapeRef) ++counts.built;
                if (had && m->mCausticsEnabled && m->mCausticsViewer) ++counts.rendered;
                if (pending && !m->mMatrixPending) ++counts.matrix;
            }
            break;
        }
        case 5:
            if (rng() % 3) break;
            lotfx::SetScene(rng() % 4 != 0);
            F(lotfx::kSceneManager).Set(17, 0, rng() % 5 ? &F(kScene) : nullptr);
            if (!original && m->mShapeRef) ++counts.cleared;
            Slot<void>(face0, 6);
            lotfx::SetScene(true);
            F(lotfx::kSceneManager).Set(17, 0, &F(kScene));
            break;
        case 6:
        case 7: Slot<void>(face0, 7); break;
        case 8: {
            const bool had = bool(m->mReflectionViewer);
            if (!original && m->mCausticsViewer) ++counts.placed;
            Slot<void>(face0, 8);
            if (!original && !had && m->mReflectionViewer) ++counts.reflected;
            break;
        }
        case 9:
            r = uint8_t(Slot<bool>(face0, 9));
            if (!original && r) ++counts.enabled;
            break;
        case 10: {
            static constexpr uint32_t kIids[] = {1, nTSSG::cIPoolManager::kIid, Manager::kMessageTargetIid,
                                                 0x452294ab, 0};
            void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5a));
            void *const face = rng() % 2 ? face4 : face0;
            const uint32_t iid = kIids[rng() % 5];
            const bool noOut = rng() % 8 == 0;
            r = uint8_t(Slot<bool>(face, 0, iid, noOut ? nullptr : &out));
            b.push_back(r ? svcfx::Norm(P(out)) : P(out));
            if (r) b.push_back(Slot<uint32_t>(out, 2));
            break;
        }
        case 11:
            if (rng() % 2) {
                r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(nullptr)));
            } else { // a message that does not answer for the standard face
                F(kGeometry).Set(0, "dx", 0, &NodeQuery);
                r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(&F(kGeometry))));
            }
            break;
        default: {
            auto *message = new cRZMessage2Standard;
            message->AddRef();
            message->SetType(rng() % 6 ? Manager::kDisturbMessage : 0x1234);
            message->SetData1(uint32_t(int32_t(rng() % 4000) - 2000));
            message->SetData2(rng() % 4 ? rng() % 4000 : rng());
            message->SetData3(uint32_t(int32_t(rng() % 4000) - 2000));
            // whole levels, halves and anything between
            message->SetData4(uint32_t((int32_t(rng() % 11) - 5) * 50 + (rng() % 3 == 0 ? int32_t(rng() % 99) - 49 : 0)));
            if (!original && m->mShapeRef && m->mNode) ++counts.disturbed;
            r = uint8_t(Slot<bool>(face4, 3, static_cast<void *>(message)));
            message->Release();
            break;
        }
        }
        b.push_back(r);
        DumpManager(b, m);
    }
    if (extra) b.push_back(Slot<uint32_t>(face4, 2));
    // A manager destroyed without Shutdown still holds its caustics viewer.
    if (seed % 4 == 0 && !m->mCausticsViewer) {
        cIGZUnknown *const viewer = reinterpret_cast<cIGZUnknown *>(&F(kViewer));
        viewer->AddRef();
        *m->mCausticsViewer.AsPPVoid() = viewer;
    }
    {
        svcfx::gEv.reserve(svcfx::gEv.size() + 4096); // the log's own growth is not a free of the code under test
        difftest::FreeRecorder freed;
        b.push_back(Slot<uint32_t>(face0, 2)); // the last count: the deleting destructor
        freed.Stop();
        const bool gone = freed.Freed(m);
        b.push_back(gone);
        if (!original && gone) ++counts.freedAll;
        size_t sizes[256];
        const size_t n = freed.SortedSizes(sizes, 256);
        for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
    }
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    return b;
}

} // namespace

DIFF_TEST(Pool_Manager, 0x30c060)
{
    // Also reached: the constructor 0x30ba30, destructors 0x30bb00 / 0x30bc70, QueryInterface 0x30c3d0, Init 0x30c0e0,
    // Shutdown 0x30c850, Update 0x30cae0, Clear 0x30c990, MarkDirty 0x30c3b0, UpdateViewers 0x30ce40, DoMessage
    // 0x30bed0, BuildScene 0x30cba0, CreateCausticsViewer 0x30c630, RenderCaustics 0x30bcf0, UpdateReflectionViewer
    // 0x30c430, the filters' Accept 0x30c970 / 0x30c8c0 and deleting destructors 0x30bcc0 / 0x30bc90, and the +4 QueryInterface thunk 0x30c41d.
    // Ours only (the original writes through a null out): the filters refuse it and count nothing.
    for (nGZSceneGraph::cIVisibilityQueryFilter *const filter :
         {static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(new nTSSG::cViewersVisibilityQueryFilter),
          static_cast<nGZSceneGraph::cIVisibilityQueryFilter *>(
              new nTSSG::cReflectionViewerVisibilityQueryFilter(1))}) {
        filter->AddRef();
        for (uint32_t iid : {0x8a67504eu, 1u})
            if (filter->QueryInterface(iid, nullptr)) ctx.Fail("filter answered iid %08x with no out", iid);
        const uint32_t left = filter->Release();
        if (left != 0) ctx.Fail("filter kept %u counts after a null out", left);
    }
    lotfx::Scope scope;
    svcfx::Globals cells;
    cells.Set(kSgSystemCell, &F(lotfx::kStateService));
    shape::StandIn textures{0xae8750, &nGZSceneGraph::TextureManager, &StandTextures};
    shape::StandIn device{0x18b470, &nGZGraphic4::GetCurrentDeviceEnum, &StandDeviceEnum};
    shape::StandIn display{0xaead80, &nGZSceneGraph::GetDetailObject, &StandDisplay};
    shape::StandIn registry{0xaeb370, &nGZSceneGraph::RenderGroupRegistry, &StandRegistry};
    shape::StandIn flags{0xaeac50, &nGZSceneGraph::SetFlagInTree, &StandSetFlagInTree};
    shape::StandIn layers{0xaeb0e0, &nGZSceneGraph::SetLayersByFlag, &StandSetLayers};
    Counts counts;
    constexpr uint32_t kSeeds = 3000;
    for (uint32_t seed = 1; seed <= kSeeds; ++seed) {
        char mark[64];
        std::snprintf(mark, sizeof mark, "seed %u original", seed);
        ctx.Mark(mark);
        const Blob a = RunSide(ctx, seed, true, counts);
        std::snprintf(mark, sizeof mark, "seed %u ours", seed);
        ctx.Mark(mark);
        const Blob b = RunSide(ctx, seed, false, counts);
        if (!svcfx::Same(ctx, a, b, "manager", seed)) break;
    }
    if (counts.enabled < 200 || counts.built < 500 || counts.rendered < 500 || counts.matrix < 50 ||
        counts.placed < 200 || counts.reflected < 60 || counts.disturbed < 500 || counts.cleared < 200 ||
        counts.freedAll < kSeeds)
        ctx.Fail("coverage: enabled %u built %u rendered %u matrix %u placed %u reflected %u disturbed %u cleared %u "
                 "freed %u",
                 counts.enabled, counts.built, counts.rendered, counts.matrix, counts.placed, counts.reflected,
                 counts.disturbed, counts.cleared, counts.freedAll);
}
