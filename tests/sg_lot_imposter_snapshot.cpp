// Differential test for row LT2b2f of the lot imposter manager (lane 261112e, scenegraph; src/sg/cLotImposterManager.h):
// the lot's snapshots (0x36b3e0, Snapshot).
//
// The manager is a junk-filled static block (0xc5) with the members the body reads set by hand: the world (+0x18: slot
// 36 the roofs fake or null, 81-84 the extent), m198 (+0x198), m19c / m1a0 (sizes, some odd or with the top bit set) and
// mImageExtension (+0x1a4, a constructed std::string, up to 26 characters). Patched on both sides (originals nobody has
// replaced, our replacements stood in with fakes): the view service 0xb38ef0 (slot 20 the view selected: its text logged,
// a scripted answer whose low byte decides; 25; 33 the camera; 37 the lot, a custom object whose slot 12 names it and
// whose virtual base (vbptr +4, entry 1) is a fake posting the centre event), the service object 0x14323f (slot 5 by
// class: 0x8af76dc8 the "ok" fake whose slot 5 answers, 0x0bd09b0b the same fake whose slot 4 hands out the exporter;
// the second ask may find no service), the scene graph system 0x20defb (34 / 32 its two parts or null, 75 the copy:
// both rectangles and the surface's implementation logged), the level service 0x20df51 (slot 20 the level count, from -3
// to 3 and the top-bit boundaries), the file name's setters 0x1c8a65 / 0x1c8b12 / 0x1c8abb (text and flag logged),
// 0xb52d30 (the image converted); stood in: ConstructRZStringFromStd 0x2574c0 (a string from a std::string, verified
// by tests/sg_object_stream.cpp), GetCachedSingletonB (the settings,
// slots 26-29, or null), GetGameStateController (slots 6 / 8 the lot's name string, 9 the current lot: slot 4 its neighbour,
// slot 10 the direction), CurrentLotName, OpenLotResource, SnapshotName, GroundHeightAt (NaN with payloads now and
// then), CaptureViewerTextures / ApplyViewerTextures (the state's words written and logged), the image writer's
// Construct / WriteTop, cRZFileName::GetFullPath and the app option getter GetAppOptionText. The director framework
// makes the two images (or null); the texture manager global hands out the render target as in the render test. The
// camera is a static object with its own 140-slot table: every slot the body uses logs its arguments (byte arguments by
// their low byte: the original leaves the upper bytes as they were), 104 writes scripted words, 139 returns a scripted
// state block (NaN floats with payloads, a junk byte word). Every call ticks a counter; at four scripted ticks a
// mutation changes what the body may re-read (m198[0], m19c, m1a0, the state block, the direction, the target's size,
// the selector's answers, the image's pitch, the exporter, the clear words). Compared per seed: the ordered log, the
// manager's bytes, the fakes' counts and words, the camera's count, the heap blocks left.
#include "sg/RoofFaces.h"
#include "rz/ServiceGetters.h"
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "hook/hooks.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "sg/SGUtilities.h"
#include "sg/cImposterImageWriter.h"
#include "sg/cLotImposterManager.h"
#include "sg/cObjectStream.h"
#include "world/WorldHeights.h"
#include "world/cWorldDB.h"

#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <new>
#include <random>
#include <string>
#include <utility>

namespace lotimprender_test {
uint32_t W(const void *o, uint32_t off);
void PutW(void *o, uint32_t off, uint32_t v);
void *__cdecl GameNew(size_t n);
void __cdecl GameDelete(void *p, size_t);
} // namespace lotimprender_test

namespace lotimpsnap_test {

using namespace svcfx;
using lotimprender_test::PutW;
using lotimprender_test::W;
using Mgr = nTSSG::cLotImposterManager;

enum : unsigned {
    fWorld = 0, fRoofs, fTexMgr, fTexture, fTarget, fSurface, fSystem, fFramework, fImg, fImg2, fView, fServices, fSvc,
    fExporter, fPartA, fPartB, fSettings, fSlot23, fCurLot, fNeighbour, fResource, fLotBase, fFile, fCodec,
};
constexpr uint32_t kTextureManagerCell = 0x10f8f94;

const char *const kNames[] = {"", "Lot7", "N001_Lot_Seventeen", "0123456789abcdef_ab"};
const char *const kDirs[] = {"", "C:\\Shots\\", "C:/Shots/", "C:\\Shots", "d", "C:\\a_long_directory_name"};
const char *const kExtensions[] = {"jpg", "", "png", "a_long_image_extension_xyz"};
const char *const kOptions[] = {"", "C:\\Option\\", "Opt"};
const char *const kLotTexts[] = {"", "View0", "a_long_view_name_of_the_lot"};
const uint32_t kAnswers[] = {0, 1, 0x100, 0xffffff01};
const uint32_t kSizes[] = {300, 256, 1, 333, 127, 0x80000010u, 0};

struct Mutation {
    unsigned kind; // 0 none; see Mutate
    uint32_t at;
    uint32_t a, b;
};
struct Script {
    bool writeFiles;
    uint8_t m198;
    uint32_t m19c, m1a0;
    unsigned dir, ext, option;
    bool viewNull, cameraNull, settingsNull, roofsNull, partANull, partBNull, servicesNull2;
    uint32_t ok;
    bool imgNull, img2Null;
    uint32_t img2Init;
    bool lotNameOk;
    unsigned name, lotName;
    int32_t extent[4]; // 81 minX, 82 minY, 83 maxX, 84 maxY
    double ground;
    bool resourceNull;
    uint32_t group;
    uint32_t has, ready;
    bool texNull, targetNull;
    uint32_t surfW, surfH;
    bool exporterNull;
    uint32_t key;
    // The captured state.
    uint32_t stCount, stScale, stHandle, stDevice;
    int stTex[4], stRef94;
    uint32_t viewState[14];
    unsigned lotText;
    uint32_t walls, level, roofs;
    bool curLotNull, neighbourNull;
    int32_t direction;
    int32_t levels;
    uint32_t select[8];
    uint32_t writeTop;
    bool fileNull, codecNull;
    uint32_t clear[7];
    uint32_t pitch;
    Mutation mut[4];
};
Script gS;
alignas(16) uint8_t gMgr[Mgr::kSize];
uint32_t gTick;
unsigned gSelect, gPaths, gSnapNames;
int gSide;
cRZString gDir, gLotNameString;
struct Coverage {
    int mutated, early, loops, iterations, retries, writes, exports, optionDir, sepAdded, sepKept, nanGround, topSize;
    int noLoop, accepted2;
} gCov;

void Count(int &c)
{
    if (gSide) ++c;
}
void LogText(const char *text)
{
    const uint32_t size = uint32_t(std::strlen(text));
    Ev(size);
    uint32_t h = 2166136261u;
    for (uint32_t i = 0; i < size; ++i) h = (h ^ uint8_t(text[i])) * 16777619u;
    Ev(h);
}
void LogString(const void *s) { LogText(static_cast<const cRZString *>(s)->ToChar()); }
void LogWords(uint32_t at, unsigned n)
{
    const auto *w = reinterpret_cast<const uint32_t *>(uintptr_t(at));
    for (unsigned i = 0; i < n; ++i) Ev(w[i]);
}
uint32_t Bits(float f) { return std::bit_cast<uint32_t>(f); }
uint32_t FakeOrNull(int i) { return i < 0 ? 0 : P(&F(unsigned(i))); }

void Mutate(const Mutation &m)
{
    Count(gCov.mutated);
    Ev(0x3070), Ev(m.kind);
    switch (m.kind) {
    case 1: gMgr[0x198] ^= 1; break;
    case 2: PutW(gMgr, 0x19c, kSizes[m.a % 5]); break;
    case 3: PutW(gMgr, 0x1a0, kSizes[m.a % 5]); break;
    case 4: gS.viewState[m.a % 14] = m.b; break;
    case 5: F(fNeighbour).value[0] = uint32_t(int32_t(m.a % 6) - 1); break;
    case 6: F(fSurface).value[0] = 256u + m.a % 512, F(fSurface).value[1] = 256u + m.b % 512; break;
    case 7: gS.select[m.a % 8] = kAnswers[m.b % 4]; break;
    case 8: F(fImg).value[1] = 4 * (64u << (m.a % 3)); break;
    case 9: F(fSvc).value[1] = F(fSvc).value[1] ? 0 : P(&F(fExporter)); break;
    case 10: gS.clear[m.a % 7] = m.b; break;
    default: break;
    }
}
void Tick()
{
    ++gTick;
    for (const Mutation &m : gS.mut)
        if (m.kind && m.at == gTick) Mutate(m);
}

// ---- the camera ----

struct Viewer {
    void **vt;
    int32_t refs;
} gViewer;
void *gViewerVT[140];

uint32_t ViewerCall(unsigned slot, const uint32_t *a)
{
    Tick();
    Ev(0x71e3), Ev(slot);
    switch (slot) {
    case 91: Ev(Norm(a[0])), LogWords(a[0], 7); return 0;
    case 94: Ev(a[0]); return 0;
    case 104: Ev(Norm(a[0])), std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), gS.clear, sizeof(gS.clear)); return 0;
    case 123: Count(gCov.iterations); return 0;
    case 128: for (unsigned i = 0; i < 5; ++i) Ev(a[i]); return 0;
    case 130: Ev(a[0]), Ev(a[1] & 0xff); return 0; // a byte: the original leaves the upper bytes as they were
    case 131: Ev(a[0]), Ev(a[1]); return 0;
    case 139: Ev(a[0]); return P(gS.viewState);
    default:
        std::fprintf(stderr, "snapshot test: unexpected camera slot %u\n", slot);
        std::abort();
    }
}
constexpr unsigned ViewerArity(unsigned slot)
{
    switch (slot) {
    case 123: return 0;
    case 128: return 5;
    case 130:
    case 131: return 2;
    default: return 1;
    }
}
template <size_t> using Word = uint32_t;
template <unsigned Slot, class Seq> struct ViewerGen;
template <unsigned Slot, size_t... I> struct ViewerGen<Slot, std::index_sequence<I...>> {
    static uint32_t __fastcall Fn(Viewer *, void *, Word<I>... a)
    {
        const uint32_t args[] = {a..., 0u};
        return ViewerCall(Slot, args);
    }
};
template <size_t... S> void FillViewer(std::index_sequence<S...>)
{
    ((gViewerVT[S] = reinterpret_cast<void *>(
          &ViewerGen<unsigned(S), std::make_index_sequence<ViewerArity(unsigned(S))>>::Fn)),
     ...);
}

// ---- the view's lot: slot 12 its name, a virtual base (vbptr +4, entry 1) that is a fake ----

struct Lot {
    void **vt;
    const int32_t *vbtable;
} gLot;
void *gLotVT[16];
int32_t gLotVB[2];
const char *__fastcall LotText(Lot *, void *)
{
    Tick();
    Ev(0x1077);
    return kLotTexts[gS.lotText];
}
void __fastcall LotBadSlot(Lot *, void *)
{
    std::fprintf(stderr, "snapshot test: unexpected lot slot\n");
    std::abort();
}

// ---- the fakes' slots ----

uint32_t Ret0(Obj *self, uint32_t *) { return Tick(), self->value[0]; }
uint32_t Ret1(Obj *self, uint32_t *) { return Tick(), self->value[1]; }
uint32_t Ret2(Obj *self, uint32_t *) { return Tick(), self->value[2]; }
uint32_t Ret3(Obj *self, uint32_t *) { return Tick(), self->value[3]; }
uint32_t Ret4(Obj *self, uint32_t *) { return Tick(), self->value[4]; }
uint32_t Ret7(Obj *self, uint32_t *) { return Tick(), self->value[7]; }
uint32_t TickOnly(Obj *, uint32_t *) { return Tick(), 0x7a7au; }

uint32_t Select(Obj *, uint32_t *args)
{
    Tick();
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    const uint32_t answer = gSelect < 8 ? gS.select[gSelect] : 0;
    ++gSelect;
    return answer;
}
uint32_t ServiceFind(Obj *, uint32_t *args)
{
    Tick();
    Ev(args[0]), Ev(args[1]), Ev(Norm(args[2]));
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[2]));
    ++F(fSvc).refs;
    *out = P(&F(fSvc));
    return 1;
}
uint32_t ExporterKey(Obj *, uint32_t *args)
{
    Tick();
    Ev(args[0]), Ev(args[1]), Ev(args[2] & 0xff), Ev(args[3] & 0xff); // bytes: the original's upper bytes are junk
    return gS.key;
}
uint32_t ExporterAdd(Obj *, uint32_t *args)
{
    Tick();
    Count(gCov.exports);
    Ev(Norm(args[0])), LogWords(args[0], 4), Ev(Norm(args[1])), Ev(args[2]), Ev(args[3]);
    return 0x48;
}
uint32_t RoofsSet(Obj *, uint32_t *args)
{
    Tick();
    Ev(args[0] & 0xff); // a byte
    return 0;
}
uint32_t RoofsShown(Obj *self, uint32_t *) { return Tick(), self->value[0]; }
uint32_t CopySurface(Obj *, uint32_t *args)
{
    Tick();
    LogWords(args[0], 4), LogWords(args[2], 4);
    const uint32_t surface = args[1];
    Ev(Norm(surface)), Ev(W(reinterpret_cast<void *>(uintptr_t(surface)), 4));
    const auto *impl = reinterpret_cast<const uint8_t *>(uintptr_t(W(reinterpret_cast<void *>(uintptr_t(surface)), 8)));
    Ev(Norm(W(impl, 0x14))), Ev(W(impl, 0x18)), Ev(W(impl, 0x1c)), Ev(W(impl, 0x20)), Ev(Norm(W(impl, 0x28)));
    return 0;
}
uint32_t Create(Obj *, uint32_t *args)
{
    Tick();
    Ev(args[0]), Ev(args[1]), Ev(Norm(args[2]));
    auto *out = reinterpret_cast<uint32_t *>(uintptr_t(args[2]));
    const bool second = args[0] == 0xc470d325u;
    const bool none = second ? gS.img2Null : gS.imgNull;
    if (none) {
        Count(gCov.early);
        *out = 0;
        return 0;
    }
    Obj &img = F(second ? fImg2 : fImg);
    ++img.refs;
    *out = P(&img);
    return 1;
}
uint32_t ImageData(Obj *self, uint32_t *) { return Tick(), P(&self->value[4]); }
uint32_t ImageFormat(Obj *, uint32_t *) { return Tick(), P(&F(fSurface)); }
uint32_t Has(Obj *, uint32_t *args)
{
    Tick();
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    return gS.has;
}
uint32_t FindOrLoad(Obj *, uint32_t *args)
{
    Tick();
    LogText(reinterpret_cast<const char *>(uintptr_t(args[0])));
    return 0x155;
}
uint32_t TextureQuery(Obj *, uint32_t *args)
{
    Tick();
    Ev(args[0]), Ev(Norm(args[1]));
    if (gS.targetNull) {
        *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = 0;
        return 0;
    }
    ++F(fTarget).refs;
    *reinterpret_cast<uint32_t *>(uintptr_t(args[1])) = P(&F(fTarget));
    return 1;
}
uint32_t PostEvent(Obj *, uint32_t *args)
{
    Tick();
    const auto *event = reinterpret_cast<const uint32_t *>(uintptr_t(args[2]));
    Ev(Norm(args[2])), Ev(vtpair::IsTable(reinterpret_cast<const void *>(uintptr_t(event[0])), 0xdb5e70)), Ev(event[1]), Ev(event[2]), Ev(event[3]);
    return 0;
}

// ---- the patched callees ----

void *__cdecl StandView()
{
    Tick();
    Ev(0xb38e);
    return gS.viewNull ? nullptr : &F(fView);
}
unsigned gServiceAsks;
void *__cdecl StandServices()
{
    Tick();
    Ev(0x1432);
    return gServiceAsks++ && gS.servicesNull2 ? nullptr : &F(fServices);
}
void *__cdecl StandSystem()
{
    Tick();
    Ev(0x20de);
    return &F(fSystem);
}
void *__cdecl StandLevels()
{
    Tick();
    Ev(0x20df);
    return &F(fSystem);
}
void *__cdecl StandSettings()
{
    Tick();
    Ev(0x20d5);
    return gS.settingsNull ? nullptr : &F(fSettings);
}
void *__cdecl StandSlot23()
{
    Tick();
    Ev(0x20dd);
    return &F(fSlot23);
}
uint32_t __fastcall StandSetFile(void *self, void *, const cRZString *text, uint32_t flag)
{
    Tick();
    Ev(0x1c8a), Ev(Norm(P(self))), Ev(Norm(P(text))), Ev(flag);
    LogString(text);
    return 1;
}
uint32_t __fastcall StandSetName(void *self, void *, const cRZString *text, uint32_t flag)
{
    Tick();
    Ev(0x1c8b), Ev(Norm(P(self))), Ev(Norm(P(text))), Ev(flag);
    LogString(text);
    return 1;
}
uint32_t __fastcall StandSetExtension(void *self, void *, const cRZString *text, uint32_t flag)
{
    Tick();
    Ev(0x1c8c), Ev(Norm(P(self))), Ev(Norm(P(text))), Ev(flag);
    LogString(text);
    return 1;
}
cRZString *__fastcall StandFromStd(cRZString *out, void *, const std::string *text)
{
    Tick();
    Ev(0x2574), Ev(Norm(P(out))), Ev(Norm(P(text)));
    LogText(text->c_str());
    out->Construct(text->c_str());
    return out;
}
void __cdecl StandConvert(void *image, uint32_t level, void *target)
{
    Tick();
    Ev(0xb52d), Ev(Norm(P(image))), Ev(level), Ev(Norm(P(target)));
}
bool __stdcall StandLotName(void *out)
{
    Tick();
    Ev(0x368d), Ev(Norm(P(out)));
    static_cast<cRZString *>(out)->mString.assign(kNames[gS.name]);
    if (!gS.lotNameOk) Count(gCov.early);
    return gS.lotNameOk;
}
bool __stdcall StandOpen(void *name, void *unused, uint32_t *group, void **out)
{
    Tick();
    Ev(0x368e), Ev(Norm(P(name))), Ev(Norm(P(unused))), Ev(Norm(P(group))), Ev(Norm(P(out)));
    LogString(name), LogString(unused);
    *group = gS.group;
    if (gS.resourceNull) {
        *out = nullptr;
        return false;
    }
    ++F(fResource).refs;
    *out = &F(fResource);
    return true;
}
cRZString *__cdecl StandSnapshotName(cRZString *out, int32_t n, int32_t direction)
{
    Tick();
    Ev(0x368f), Ev(Norm(P(out))), Ev(uint32_t(n)), Ev(uint32_t(direction));
    char text[64];
    std::snprintf(text, sizeof(text), gSnapNames++ % 2 ? "Snapshot_view_direction_%d_%d" : "S%d_%d", direction, n);
    out->Construct(text);
    return out;
}
double __cdecl StandGround(const nTSWorld::WorldPoint *point)
{
    Tick();
    Ev(0x7e46), Ev(Norm(P(point))), LogWords(P(point), 3);
    return gS.ground;
}
void __cdecl StandCapture(nGZSceneGraph::ViewerTextureState *out, nGZSceneGraph::cIViewerRefNodeBase *viewer)
{
    Tick();
    Ev(0xaf24), Ev(Norm(P(out))), Ev(Norm(P(viewer)));
    LogWords(P(out) + 8, 6); // the counted cells and the handle (the count, scale and device byte are not set before)
    out->mCount = gS.stCount;
    out->mScale = std::bit_cast<float>(gS.stScale);
    for (unsigned i = 0; i < 4; ++i) {
        if (gS.stTex[i] >= 0) ++F(unsigned(gS.stTex[i])).refs;
        out->mTextures[i] = reinterpret_cast<cIGZUnknown *>(uintptr_t(FakeOrNull(gS.stTex[i])));
    }
    if (gS.stRef94 >= 0) ++F(unsigned(gS.stRef94)).refs;
    out->mTextureDepthSurface = reinterpret_cast<cIGZUnknown *>(uintptr_t(FakeOrNull(gS.stRef94)));
    out->mHandle = gS.stHandle;
    out->mDeviceView = uint8_t(gS.stDevice);
}
void __cdecl StandApply(nGZSceneGraph::cIViewerRefNodeBase *viewer, const nGZSceneGraph::ViewerTextureState *state)
{
    Tick();
    Ev(0xaf23), Ev(Norm(P(viewer))), Ev(Norm(P(state)));
    Ev(state->mCount), Ev(Bits(state->mScale));
    for (cIGZUnknown *t : state->mTextures) Ev(Norm(P(t)));
    Ev(Norm(P(state->mTextureDepthSurface))), Ev(state->mHandle), Ev(state->mDeviceView);
}
nTSSG::cImposterImageWriter *__fastcall StandWriter(nTSSG::cImposterImageWriter *self, void *)
{
    Tick();
    Ev(0xb401), Ev(Norm(P(self)));
    if (!gS.fileNull) ++F(fFile).refs;
    if (!gS.codecNull) ++F(fCodec).refs;
    self->mFile = gS.fileNull ? nullptr : reinterpret_cast<cIGZFile *>(&F(fFile));
    self->mCodec = gS.codecNull ? nullptr : reinterpret_cast<cIGZGimexWriter *>(&F(fCodec));
    self->mReady = !gS.fileNull && !gS.codecNull;
    return self;
}
bool __fastcall StandWriteTop(nTSSG::cImposterImageWriter *self, void *, void *image, const char *path, uint32_t format)
{
    Tick();
    Count(gCov.writes);
    Ev(0xb405), Ev(Norm(P(self))), Ev(Norm(P(image))), Ev(format);
    LogText(path);
    return (gS.writeTop & 0xff) != 0;
}
cRZString *__fastcall StandFullPath(cRZFileName *self, void *, cRZString *out)
{
    Tick();
    Ev(0x1c88), Ev(Norm(P(self))), Ev(Norm(P(out)));
    char text[64];
    std::snprintf(text, sizeof(text), gPaths % 2 ? "C:\\full\\path_number_%u.jpg" : "p%u", gPaths);
    ++gPaths;
    out->Construct(text);
    return out;
}
uint32_t __cdecl StandOption(uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    Tick();
    Count(gCov.optionDir);
    Ev(0x1d0c), Ev(a), Ev(Norm(b)), Ev(c), Ev(d), Ev(e);
    LogString(reinterpret_cast<const void *>(uintptr_t(b)));
    reinterpret_cast<cRZString *>(uintptr_t(b))->mString.assign(kOptions[gS.option]);
    return 1;
}

void BeginSide()
{
    ResetAll();
    gTick = 0, gSelect = 0, gPaths = 0, gSnapNames = 0, gServiceAsks = 0;
    gViewer.vt = gViewerVT, gViewer.refs = 1;
    for (void *&s : gLotVT) s = reinterpret_cast<void *>(&LotBadSlot);
    gLotVT[12] = reinterpret_cast<void *>(&LotText);
    gLot.vt = gLotVT, gLot.vbtable = gLotVB;
    gLotVB[0] = -4, gLotVB[1] = int32_t(P(&F(fLotBase)) - P(&gLot.vbtable));

    F(fWorld).Set(36, "", gS.roofsNull ? nullptr : &F(fRoofs));
    F(fWorld).Set(81, "", 0, &Ret0);
    F(fWorld).Set(82, "", 0, &Ret1);
    F(fWorld).Set(83, "", 0, &Ret2);
    F(fWorld).Set(84, "", 0, &Ret3);
    for (unsigned i = 0; i < 4; ++i) F(fWorld).value[i] = uint32_t(gS.extent[i]);
    F(fWorld).Values("dddd");
    F(fRoofs).Set(20, "", 0, &RoofsShown);
    F(fRoofs).Set(19, "x", 0, &RoofsSet);
    F(fRoofs).value[0] = gS.roofs;
    F(fRoofs).Values("d");

    F(fTexMgr).Set(25, "x", 0, &Has);
    F(fTexMgr).Set(17, "x", 0, &FindOrLoad);
    F(fTexMgr).Set(18, "d", 0, &Ret7);
    F(fTexMgr).Set(19, "d", 0, &Ret7);
    F(fTexMgr).Set(23, "d", 0, &Ret7);
    F(fTexMgr).value[7] = gS.texNull ? 0 : P(&F(fTexture));
    F(fTexMgr).Values("-------p");
    F(fTexture).Set(0, "dx", 0, &TextureQuery);
    F(fTarget).Set(6, "", 0, &Ret7);
    F(fTarget).value[7] = gS.ready;
    F(fTarget).Values("-------d");
    F(fTarget).Set(8, "d", 0, [](Obj *, uint32_t *) { return Tick(), P(&F(fSurface)); });
    F(fSurface).Set(17, "d", 0, &Ret0);
    F(fSurface).Set(18, "d", 0, &Ret1);
    F(fSurface).Set(0, "dx", 0u); // also the pixel format
    F(fSurface).value[0] = gS.surfW, F(fSurface).value[1] = gS.surfH;
    F(fSurface).Values("dd");

    F(fSystem).Set(34, "", gS.partANull ? nullptr : &F(fPartA));
    F(fSystem).Set(32, "", gS.partBNull ? nullptr : &F(fPartB));
    F(fSystem).Set(75, "xxx", 0, &CopySurface);
    F(fSystem).Set(20, "", 0, &Ret0);
    F(fSystem).value[0] = uint32_t(gS.levels);
    F(fSystem).Values("d");
    F(fPartA).Set(23, "", 0, &TickOnly);
    F(fPartB).Set(3, "", 0, &TickOnly);

    F(fFramework).Set(3, "ddx", 0, &Create);
    F(fImg).Set(6, "dddddd", 0, &TickOnly);
    F(fImg).Set(9, "d", 0, &ImageData);
    F(fImg).Set(28, "d", 0, &Ret1);
    F(fImg).Set(33, "", 0, &ImageFormat);
    F(fImg).value[1] = gS.pitch;
    F(fImg).Values("-d");
    F(fImg2).Set(3, "dddd", 0, &Ret0);
    F(fImg2).value[0] = gS.img2Init;
    F(fImg2).Values("d");

    F(fView).Set(20, "x", 0, &Select);
    F(fView).Set(25, "d", 0, &TickOnly);
    F(fView).Set(33, "", gS.cameraNull ? nullptr : static_cast<const void *>(&gViewer));
    F(fView).Set(37, "", &gLot);
    F(fServices).Set(5, "ddx", 0, &ServiceFind);
    F(fSvc).Set(5, "", 0, &Ret0);
    F(fSvc).Set(4, "", 0, &Ret1);
    F(fSvc).value[0] = gS.ok, F(fSvc).value[1] = gS.exporterNull ? 0 : P(&F(fExporter));
    F(fSvc).Values("dp");
    F(fExporter).Set(49, "xxxx", 0, &ExporterKey);
    F(fExporter).Set(48, "xxxx", 0, &ExporterAdd);
    F(fSettings).Set(26, "", 0, &Ret1);
    F(fSettings).Set(28, "", 0, &Ret0);
    F(fSettings).Set(27, "d", 0, &TickOnly);
    F(fSettings).Set(29, "d", 0, &TickOnly);
    F(fSettings).value[0] = gS.walls, F(fSettings).value[1] = gS.level;
    F(fSettings).Values("dd");

    F(fSlot23).Set(6, "", &F(fSlot23));
    F(fSlot23).Set(8, "", &gLotNameString);
    F(fSlot23).Set(9, "", gS.curLotNull ? nullptr : &F(fCurLot));
    F(fCurLot).Set(4, "", gS.neighbourNull ? nullptr : &F(fNeighbour));
    F(fNeighbour).Set(10, "", 0, &Ret0);
    F(fNeighbour).value[0] = uint32_t(gS.direction);
    F(fNeighbour).Values("d");
    F(fLotBase).Set(4, "ddx", 0, &PostEvent);
    *GameAddress<void *>(kTextureManagerCell) = &F(fTexMgr);
}

void BuildManager()
{
    std::memset(gMgr, 0xc5, sizeof(gMgr));
    PutW(gMgr, 0x18, P(&F(fWorld)));
    gMgr[0x198] = gS.m198, gMgr[0x199] = 0x5a;
    PutW(gMgr, 0x19c, gS.m19c), PutW(gMgr, 0x1a0, gS.m1a0);
    std::construct_at(reinterpret_cast<std::string *>(gMgr + 0x1a4), kExtensions[gS.ext]);
}
void CaptureManager(Blob &b)
{
    for (uint32_t off = 0; off < 0x1a4; off += 4) b.push_back(W(gMgr, off));
    const auto &ext = *reinterpret_cast<const std::string *>(gMgr + 0x1a4);
    b.push_back(uint32_t(ext.size()));
    for (char c : ext) b.push_back(uint8_t(c));
}

Script Draw(uint32_t seed)
{
    std::mt19937 gen(seed * 2654435761u + 0x36b3e0);
    auto draw = [&](uint32_t n) { return uint32_t(gen() % n); };
    auto rare = [&] { return draw(40) == 0; };
    auto yes = [&] { return draw(8) ? (draw(2) ? 1u : 0xffffff01u) : kAnswers[draw(4)]; }; // low byte decides
    Script s{};
    s.writeFiles = draw(2) == 0;
    s.m198 = uint8_t(draw(4) ? 1 : 0);
    s.m19c = draw(10) ? kSizes[draw(5)] : kSizes[5 + draw(2)];
    s.m1a0 = draw(10) ? kSizes[draw(5)] : kSizes[5 + draw(2)];
    s.dir = draw(3) ? 1 + draw(5) : 0, s.ext = draw(4), s.option = draw(3);
    s.viewNull = rare(), s.cameraNull = rare(), s.settingsNull = rare(), s.roofsNull = rare();
    s.partANull = rare(), s.partBNull = rare(), s.servicesNull2 = draw(8) == 0;
    s.ok = yes();
    s.imgNull = rare(), s.img2Null = rare();
    s.img2Init = yes();
    s.lotNameOk = !rare();
    s.name = draw(4), s.lotName = draw(4);
    static const int32_t kExtents[] = {0, 1, 7, 63, -5, 0x7fffffff, int32_t(0x80000000u), 33};
    for (int32_t &e : s.extent) e = draw(6) ? int32_t(draw(64)) : kExtents[draw(8)];
    s.ground = draw(6) ? double(int32_t(draw(2001)) - 1000) / 64.0
                       : std::bit_cast<double>(0x7ff8000000000000ull | uint64_t(draw(1u << 20)) << 29 | draw(256));
    s.resourceNull = draw(6) == 0;
    s.group = gen();
    s.has = yes();
    s.ready = yes();
    s.texNull = rare(), s.targetNull = rare();
    static const uint32_t kSurfaces[] = {512, 1024, 300, 333, 700, 999, 1531, 2047, 0x90000000u, 100};
    s.surfW = draw(12) ? kSurfaces[draw(8)] : kSurfaces[8 + draw(2)];
    s.surfH = draw(12) ? kSurfaces[draw(8)] : kSurfaces[8 + draw(2)];
    if ((int32_t(s.m19c) < 0 || int32_t(s.m1a0) < 0) && draw(3)) s.surfW = 0x90000000u + draw(9), s.surfH = 0x90000000u + draw(9);
    s.exporterNull = draw(6) == 0;
    s.key = gen();
    s.stCount = draw(6), s.stScale = draw(4) ? Bits(0.75f) : 0x7fc12345u;
    s.stHandle = draw(3) ? 0xffffffffu : 0x200 + draw(30);
    s.stDevice = draw(4) ? 0 : 1 + 0x100 * draw(3);
    static const int kTextures[] = {fTexture, fResource, fFile, fCodec, fImg2};
    for (int &t : s.stTex) t = draw(3) ? -1 : kTextures[draw(5)];
    s.stRef94 = draw(3) ? -1 : kTextures[draw(5)];
    for (uint32_t &w : s.viewState) w = gen();
    for (unsigned i = 2; i < 6; ++i)
        s.viewState[i] = draw(5) ? Bits(float(int32_t(draw(2001)) - 1000) / 1000.0f) : 0x7fc00000u | gen() % 0x400000u;
    s.viewState[12] = draw(5) ? Bits(1.25f) : 0x7fc00000u | gen() % 0x400000u;
    s.lotText = draw(3);
    s.walls = gen(), s.level = gen();
    s.roofs = draw(2) ? draw(2) : gen(); // a byte with junk above
    s.curLotNull = draw(10) == 0, s.neighbourNull = draw(10) == 0;
    s.direction = int32_t(draw(7)) - 1;
    if (draw(10) == 0) s.direction = draw(2) ? 7 : int32_t(0x80000000u);
    static const int32_t kLevels[] = {0, 1, 2, 3, -1, -2, -3, 0x7fffffff, int32_t(0x80000000u), int32_t(0xbfffffffu)};
    s.levels = draw(5) ? int32_t(draw(4)) : kLevels[draw(10)];
    for (unsigned i = 0; i < 8; ++i) s.select[i] = i < 1 + draw(4) ? kAnswers[draw(4)] : 0;
    if (draw(3)) s.select[0] = kAnswers[1 + draw(3)];
    s.writeTop = kAnswers[draw(4)];
    s.fileNull = draw(5) == 0, s.codecNull = draw(5) == 0;
    for (uint32_t &w : s.clear) w = gen();
    s.pitch = 4 * (64u << draw(3)) + draw(2) * 4;
    for (Mutation &m : s.mut) {
        m.kind = draw(3) ? 1 + draw(10) : 0;
        m.at = 1 + draw(160);
        m.a = gen(), m.b = gen();
    }
    return s;
}

template <class Call> void RunSide(Blob &b, long long &blocks, Call &&call)
{
    BeginSide();
    {
        difftest::NotCounted bookkeeping;
        BuildManager();
        gDir.Construct(kDirs[gS.dir]);
        gLotNameString.Construct(kNames[gS.lotName]);
    }
    {
        difftest::AllocationCounter counter;
        call(gMgr, &gDir);
        difftest::NotCounted bookkeeping;
        b = gEv;
        b.push_back(0xeeee), b.push_back(gTick), b.push_back(uint32_t(gViewer.refs)), b.push_back(gSelect);
        CaptureManager(b);
        CaptureFakes(b);
        blocks = counter.Blocks();
    }
    difftest::NotCounted bookkeeping;
    std::destroy_at(reinterpret_cast<std::string *>(gMgr + 0x1a4));
    gDir.Destruct();
    gLotNameString.Destruct();
}

} // namespace lotimpsnap_test

DIFF_TEST(LotImposter_Snapshot, 0x36b3e0)
{
    using namespace lotimpsnap_test;
    AllocatorScope allocator;
    Globals globals;
    globals.SetWord(kTextureManagerCell, *GameAddress<uint32_t>(kTextureManagerCell));
    gFrameworkIndex = fFramework;
    FillViewer(std::make_index_sequence<140>());
    gCov = {};
    shape::CodePatch gameNew{0x824632, shape::CodeOf(&lotimprender_test::GameNew)};
    shape::CodePatch gameDelete{0x824624, shape::CodeOf(&lotimprender_test::GameDelete)};
    shape::StandIn view{0xb38ef0, &GetCachedCameraControllerManager, &StandView};
    shape::StandIn services{0x14323f, &RZFramework, shape::CodeOf(&StandServices)};
    shape::StandIn system{0x20defb, &nTSSG::GetCachedSgSystem, shape::CodeOf(&StandSystem)};
    shape::StandIn levels{0x20df51, &nTSSG::GetCachedLevelService, shape::CodeOf(&StandLevels)};
    shape::StandIn setDir{0x1c8a65, &cRZFileName::SetDrivePath, &StandSetFile};
    shape::StandIn setName{0x1c8b12, &cRZFileName::SetName, &StandSetName};
    shape::StandIn setExt{0x1c8abb, &cRZFileName::SetExtension, &StandSetExtension};
    shape::StandIn fromStd{0x2574c0, &nTSSG::cObjectStreamAdapters::ConstructRZStringFromStd, &StandFromStd};
    shape::StandIn convert{0xb52d30, &::cTSSliceImposterCreator::ConvertImage, &StandConvert};
    shape::StandIn settings{0x20de51, &GetCachedSingletonB, &StandSettings};
    shape::StandIn slot23{0x20dde0, &GetGameStateController, &StandSlot23};
    shape::StandIn lotName{0x368de0, &Mgr::CurrentLotName, &StandLotName};
    shape::StandIn open{0x368e20, &Mgr::OpenLotResource, &StandOpen};
    shape::StandIn snapName{0x368fa0, &Mgr::SnapshotName, &StandSnapshotName};
    shape::StandIn ground{0x7e4680, &worldheights::GroundHeightAt, &StandGround};
    shape::StandIn capture{0xaf2450, &nGZSceneGraph::CaptureViewerTextures, &StandCapture};
    shape::StandIn apply{0xaf23f0, &nGZSceneGraph::ApplyViewerTextures, &StandApply};
    shape::StandIn writer{0xb401c0, &nTSSG::cImposterImageWriter::Construct, &StandWriter};
    shape::StandIn writeTop{0xb40540, &nTSSG::cImposterImageWriter::WriteTop, &StandWriteTop};
    shape::StandIn fullPath{0x1c882a, &cRZFileName::GetFullPath, &StandFullPath};
    shape::StandIn option{0x1d0c00, &appinit::GetAppOptionText, &StandOption};
    using Fn = void(__thiscall *)(void *, uint32_t, void *);
    const Fn orig = ctx.Original<Fn>(0x36b3e0), ours = reinterpret_cast<Fn>(MemberAddress<&Mgr::Snapshot>());
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        const Script script = Draw(seed);
        Blob outcome[2];
        long long blocks[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            gS = script, gSide = side;
            // writeFiles as a word with junk above its byte: only the low byte is the bool.
            const uint32_t flag = (script.writeFiles ? 1u : 0u) | (seed % 3 ? 0u : 0x5a00u);
            RunSide(outcome[side], blocks[side], [&](uint8_t *o, cRZString *dir) { (side ? ours : orig)(o, flag, dir); });
            if (side) {
                if (gSelect) Count(gCov.loops);
                if (gSelect > 2) Count(gCov.accepted2);
            }
        }
        Same(ctx, outcome[0], outcome[1], "snapshot", seed);
        if (blocks[0] != blocks[1]) ctx.Fail("seed %u: heap blocks left %lld vs %lld", seed, blocks[0], blocks[1]);
        if (ctx.failures.size() >= 6) return;
    }
    if (gCov.mutated < 800 || gCov.early < 100 || gCov.loops < 600 || gCov.iterations < 1500 || gCov.writes < 400 ||
        gCov.exports < 400 || gCov.optionDir < 50 || gCov.accepted2 < 100)
        ctx.Fail("coverage: mutated %d early %d loops %d iterations %d writes %d exports %d optionDir %d accepted2 %d",
                 gCov.mutated, gCov.early, gCov.loops, gCov.iterations, gCov.writes, gCov.exports, gCov.optionDir,
                 gCov.accepted2);
}
