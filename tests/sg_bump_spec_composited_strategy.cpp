// Differential tests for lane 261124r: nTSSG's bump-map and specular-mask composited texture update strategies
// (src/sg/cBumpMapCompositedTextureUpdateStrategy.h). Each original at its RVA against ours on recording fakes
// (tests/ts_services_fixture.h); the image fakes and the allocation log are tests/sg_diffuse_composited_fixture.h's.
//
// The fakes, each modelled on the image's own object it stands for:
//   - images (fakes 11-19; cImageData 0x1c4a276c's slots, nGZSceneGraph::cIImageData): levels, sizes, pitches, a format,
//     level data in a test buffer per fake (registered, so pointers into it log by offset); Init (slot 6) makes a fake
//     the one-level image it describes, SetFormat (slot 16) relabels it, GetEntryScale (slot 36) answers a drawn float;
//   - the director's framework (fake 0, GetClassObject slot 3): image surfaces (class 0x3b75b71b, fakes 20-23, round
//     robin) and blank images (fakes 17-19);
//   - image surfaces (fakes 20-23; nGZGraphic4::cImageSurfaceDX's Create 29, Lock 26, Unlock 27): Create keeps the size
//     and the bytes a pixel of the format it was given and answers a scripted bool, Lock fills the lock over the
//     surface's buffer (counted, a drawn pad on the pitch), Unlock now and then clears the lock's surface;
//   - the image manipulator (cell 0x10ca990, fake 1; nGZGraphic4::cImageManipDX): LoadSurfaceFromMemory logs a hash
//     of what it was given and fills the surface's buffer (bytes 0, 0xff or anything, so every blend weight is seen),
//     ComputeNormalMap logs both memory textures and fills the target's bits, CopySurface logs the memory surface and a
//     hash of its bits;
//   - the pixel formats manager (cell 0x10ca830, fake 2; cPixelFormatsManager's GetARGB slot 6): 32-bit (fake 3) or
//     8-bit (fake 4);
//   - the graphic system (cell 0x10ca87c, fake 5; cGraphicSystemDX's slots 21 / 24): device 0, fake 9;
//   - the surface the update writes (fake 6; cILockableSurface's GetWidth / GetHeight 20 / 21);
//   - the framework (cell 0x10c9378, fake 10): no resource manager (slot 5 answers 0), as LoadLayers asks.
//
// Compared: the event log (with the allocations and frees in order), the result, the object's fields, every fake's
// count, every buffer's hash and the made images' descriptions.
#include "difftest.h"
#include "game/game.h"
#include "sg_diffuse_composited_fixture.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "sg/cBumpMapCompositedTextureUpdateStrategy.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>

namespace bumpspec_test {

using namespace svcfx;
using lotimpdisp_test::Take;
using diffcomp_test::AllocLog;
using diffcomp_test::Fnv;
using diffcomp_test::gBuf;
using diffcomp_test::gSpec;
using diffcomp_test::Image;
using diffcomp_test::ImageSpec;
using diffcomp_test::Index;
using diffcomp_test::kBuf;
using diffcomp_test::Word;
using nGZSceneGraph::cIImageData;
using Bump = nTSSG::cBumpMapCompositedTextureUpdateStrategy;
using Spec = nTSSG::cSpecMaskCompositedTextureUpdateStrategy;
using Base = nTSSG::cCompositedTextureUpdateStrategy;
using Adapters = nTSSG::cBumpMapCompositedTextureUpdateStrategyAdapters;

enum : unsigned {
    fDirector = 0, fManip = 1, fFormats = 2, fFmt32 = 3, fFmt8 = 4, fGraphics = 5, fOutput = 6, fFmtNormal = 7,
    fFmtOther = 8, fDevice = 9, fFramework = 10, fImage = 11, fMade = 17, fSurface = 20
};
constexpr unsigned kImages = 9, kMade = 3, kSurfaces = 4, kScript = 32;
constexpr uint32_t kSurfaceClass = 0x3b75b71b, kObjectTag = 0x7a000000;
constexpr uint32_t kBumpVt = 0xe8bb58, kSpecVt = 0xe8bb24;
enum : uint32_t { evDirector = 0x7c10, evScale, evNormals, evCopy, evLoad };

// ---- the world ----
struct ImageDraw {
    uint32_t levels;
    int32_t w[4], h[4], pad[4];
    int32_t format;
    uint32_t scale; // GetEntryScale's float bits
};
struct World {
    ImageDraw image[kImages];
    uint8_t createOk[kScript], unlockClears[kScript];
    uint8_t surfacePad[kSurfaces];
    uint8_t fillMode;
    int32_t outW, outH;
    uint32_t bufSeed;
};
World gW;
unsigned gSurfaceMakes, gImageMakes, gCreates, gUnlocks, gLoads, gNormals, gCopies, gCreateFails;

int32_t BytesPerPixel(int32_t format)
{
    switch (format) {
    case nTSSG::kFormatRgb24Normal: return 3;
    case nTSSG::kFormatByte8:
    case nTSSG::kFormatLuminance8: return 1;
    case 2: return 3;
    default: return 4;
    }
}
uint32_t BufferLeft(const uint8_t *p)
{
    for (unsigned i = 0; i < kFakes; ++i)
        if (p >= gBuf[i] && p < gBuf[i] + kBuf) return uint32_t(gBuf[i] + kBuf - p);
    return 0;
}
bool IsSurface(const void *p)
{
    return p >= &F(fSurface) && p < &F(fSurface + kSurfaces) &&
           (reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(&F(fSurface))) % sizeof(Obj) == 0;
}

// ---- the images ----
uint32_t ImageFormatOf(Obj *self, uint32_t *)
{
    return P(&F(gSpec[Index(self)].format == nTSSG::kFormatRgb24Normal ? fFmtNormal : fFmtOther));
}
// Slot 6: Init(width, height, levels, format, scale, entries): one level of the size.
uint32_t InitImage(Obj *self, uint32_t *a)
{
    ImageSpec &s = gSpec[Index(self)];
    s = ImageSpec();
    s.levels = a[2];
    s.format = int32_t(a[3]);
    s.w[0] = int32_t(a[0]), s.h[0] = int32_t(a[1]);
    s.pitch[0] = s.w[0] * BytesPerPixel(s.format);
    const uint64_t total = uint64_t(uint32_t(s.pitch[0])) * uint32_t(s.h[0]);
    s.total = total > kBuf ? kBuf : uint32_t(total);
    return 1;
}
// Slot 16: SetFormat(format).
uint32_t SetFormat(Obj *self, uint32_t *a)
{
    gSpec[Index(self)].format = int32_t(a[0]);
    return 0;
}
// Slot 36: GetEntryScale(), a float (x87).
float __fastcall ScaleOf(Obj *self, void *)
{
    Ev(evScale), Ev(self->id);
    float f;
    std::memcpy(&f, &self->value[0], 4);
    return f;
}
void SetImageFake(unsigned i)
{
    using namespace diffcomp_test;
    Obj &o = F(i);
    o.Set(6, "dddddd", 1, &bumpspec_test::InitImage);
    o.Set(8, "d", 0, &LevelPtr);
    o.Set(9, "d", 0, &LevelPtr);
    o.Set(16, "d", 0, &SetFormat);
    o.Set(26, "d", 0, &LevelW);
    o.Set(27, "d", 0, &LevelH);
    o.Set(28, "d", 0, &LevelPitch);
    o.Set(29, 0u, 0, &Total);
    o.Set(31, 0u, 0, &Levels);
    o.Set(32, 0u, 0, &Format);
    o.Set(33, 0u, 0, &ImageFormatOf);
    o.table[36] = reinterpret_cast<void *>(&ScaleOf);
}

// ---- the director ----
void OnDirector() { Ev(evDirector); }
// Slot 3: GetClassObject(class, iid, out).
uint32_t Make(Obj *, uint32_t *a)
{
    auto **out = reinterpret_cast<void **>(a[2]);
    unsigned i;
    if (a[0] == kSurfaceClass) {
        i = fSurface + gSurfaceMakes++ % kSurfaces;
        for (auto &v : F(i).value) v = 0;
    } else {
        i = fMade + gImageMakes++ % kMade;
        gSpec[i] = ImageSpec();
    }
    *out = &F(i);
    ++F(i).refs;
    return 1;
}

// ---- the surfaces ----
// Slot 29: Create(device, width, height, format, pool).
uint32_t Create(Obj *self, uint32_t *a)
{
    self->value[0] = a[1], self->value[1] = a[2];
    self->value[2] = a[3] == P(&F(fFmt8)) ? 1 : 4;
    const uint8_t ok = gW.createOk[gCreates++ % kScript];
    gCreateFails += !ok;
    return ok;
}
// Slot 26: Lock(lock, readOnly).
uint32_t Lock(Obj *self, uint32_t *a)
{
    Ev(a[1] & 0xff);
    auto *lock = reinterpret_cast<uint32_t *>(a[0]);
    const uint32_t w = self->value[0], h = self->value[1], bpp = self->value[2];
    lock[0] = P(self);
    ++self->refs;
    lock[1] = 0, lock[2] = 0, lock[3] = w, lock[4] = h;
    lock[5] = P(gBuf[Index(self)]);
    lock[6] = w * bpp + gW.surfacePad[Index(self) - fSurface];
    lock[7] = w * bpp;
    lock[8] = h;
    return 1;
}
// Slot 27: Unlock(lock).
uint32_t Unlock(Obj *, uint32_t *a)
{
    if (gW.unlockClears[gUnlocks++ % kScript]) reinterpret_cast<uint32_t *>(a[0])[0] = 0;
    return 1;
}

// ---- the manipulator ----
void Fill(uint8_t *bits, uint32_t bytes, uint32_t h)
{
    for (uint32_t i = 0; i < bytes; ++i) {
        h = h * 1664525u + 1013904223u;
        const uint32_t pick = (h >> 8) % 3;
        bits[i] = gW.fillMode == 0 ? uint8_t(h >> 24) : pick == 0 ? 0 : pick == 1 ? 0xff : uint8_t(h >> 24);
    }
}
uint32_t Bounded(const uint8_t *bits, uint32_t bytes)
{
    const uint32_t left = BufferLeft(bits);
    return bytes > left ? left : bytes;
}
// Slot 6: LoadSurfaceFromMemory(bits, format, width, height, pitch, surface).
uint32_t LoadSurface(Obj *, uint32_t *a)
{
    ++gLoads;
    const auto *bits = reinterpret_cast<const uint8_t *>(a[0]);
    const uint32_t h = Fnv(bits, Bounded(bits, a[4] * a[3]));
    Ev(evLoad), Ev(h);
    if (IsSurface(reinterpret_cast<void *>(a[5]))) Fill(gBuf[Index(reinterpret_cast<Obj *>(a[5]))], kBuf, h);
    return 1;
}

struct SurfaceView {
    uint8_t *bits = nullptr;
    uint32_t pitch = 0, w = 0, h = 0;
};
// A memory surface's object (its count, its fields; the same layout on both sides, src/gz/cMemBlock.h).
SurfaceView LogSurface(const void *surface)
{
    SurfaceView v;
    Ev(Word(surface, 4));
    const auto *impl = reinterpret_cast<const uint8_t *>(uintptr_t(Word(surface, 8)));
    if (!impl) return Ev(0xdead), v;
    Ev(Word(impl, 4)), Ev(Word(impl, 8)), Ev(Word(impl, 0xc));
    v.bits = reinterpret_cast<uint8_t *>(uintptr_t(Word(impl, 0x14)));
    v.pitch = Word(impl, 0x18), v.w = Word(impl, 0x1c), v.h = Word(impl, 0x20);
    Ev(Norm(P(v.bits))), Ev(v.pitch), Ev(v.w), Ev(v.h), Ev(Word(impl, 0x24)), Ev(Norm(Word(impl, 0x28)));
    return v;
}
// A memory texture's object, its impl and its top level.
SurfaceView LogTexture(const void *texture)
{
    Ev(Word(texture, 4));
    const auto *impl = reinterpret_cast<const uint8_t *>(uintptr_t(Word(texture, 8)));
    if (!impl) return Ev(0xdead), SurfaceView();
    Ev(Word(impl, 4));
    const uint32_t first = Word(impl, 8), last = Word(impl, 0xc);
    Ev((last - first) / 4);
    if (first == last) return SurfaceView();
    const void *surface = reinterpret_cast<const void *>(uintptr_t(Word(reinterpret_cast<void *>(uintptr_t(first)), 0)));
    const auto *surfaceImpl = reinterpret_cast<const uint8_t *>(uintptr_t(Word(surface, 8)));
    Ev(surfaceImpl && Word(surfaceImpl, 0x10) == P(impl));
    return LogSurface(surface);
}
// Slot 13: ComputeNormalMap(source, target, amplitude, occlusion): the target's bits filled from the source's hash.
uint32_t Normals(Obj *, uint32_t *a)
{
    ++gNormals;
    Ev(evNormals), Ev(a[3] & 0xff);
    const SurfaceView s = LogTexture(reinterpret_cast<void *>(a[0]));
    const SurfaceView d = LogTexture(reinterpret_cast<void *>(a[1]));
    if (s.bits && d.bits) {
        const uint32_t h = Fnv(s.bits, Bounded(s.bits, s.pitch * s.h));
        Ev(h);
        Fill(d.bits, Bounded(d.bits, d.pitch * d.h), h ^ 0x5bd1e995u);
    }
    return 1;
}
// Slot 4: CopySurface(source, target).
uint32_t Copy(Obj *, uint32_t *a)
{
    ++gCopies;
    Ev(evCopy);
    const SurfaceView s = LogSurface(reinterpret_cast<void *>(a[0]));
    if (s.bits) Ev(Fnv(s.bits, Bounded(s.bits, s.pitch * s.h)));
    return 1;
}

// ---- a side ----
struct Harness {
    AllocLog allocations;
    Globals globals;
    Harness()
    {
        globals.Set(0x10ca990, &F(fManip));
        globals.Set(0x10ca830, &F(fFormats));
        globals.Set(0x10ca87c, &F(fGraphics));
        globals.Set(0x10c9378, &F(fFramework));
        gFrameworkIndex = fDirector;
        gOnDirectorFramework = &OnDirector;
        gEv.reserve(1 << 16);
    }
    ~Harness() { gOnDirectorFramework = nullptr; }
    Harness(const Harness &) = delete;
    Harness &operator=(const Harness &) = delete;
};

uint32_t GetArgb(Obj *, uint32_t *a) { return P(&F(a[0] == 0x20 ? fFmt32 : fFmt8)); }

void Prepare(const World &w)
{
    ResetAll();
    gW = w;
    gSurfaceMakes = gImageMakes = gCreates = gUnlocks = gLoads = gNormals = gCopies = gCreateFails = 0;
    F(fDirector).Set(3, "ddx", 0, &Make);
    F(fManip).Set(4, "xp", 1, &Copy);
    F(fManip).Set(6, "ppdddp", 1, &LoadSurface);
    F(fManip).Set(13, "ppdx", 1, &Normals);
    F(fFormats).Set(6, "ddddd", 0, &GetArgb);
    // The formats' QueryInterface (cPixelFormat's slot 0): none is DXT.
    for (unsigned f : {fFmt32, fFmt8, fFmtNormal, fFmtOther}) F(f).Set(0, "dp", 0u);
    F(fGraphics).Set(21, 0u, 0u);
    F(fGraphics).Set(24, "d", &F(fDevice));
    F(fOutput).Set(20, 0u, uint32_t(w.outW));
    F(fOutput).Set(21, 0u, uint32_t(w.outH));
    F(fFramework).Set(5, "ddp", 0u);
    for (unsigned i = fSurface; i < fSurface + kSurfaces; ++i) {
        F(i).Set(26, "px", 1, &Lock);
        F(i).Set(27, "p", 1, &Unlock);
        F(i).Set(29, "pddpd", 0, &Create);
    }
    std::mt19937 fill(w.bufSeed);
    for (unsigned i = fImage; i < fSurface + kSurfaces; ++i) {
        AddRange(gBuf[i], kBuf, 0x40000000u + (i << 16));
        for (auto &byte : gBuf[i]) byte = uint8_t(fill());
        gSpec[i] = ImageSpec();
    }
    for (unsigned k = 0; k < kImages; ++k) {
        const unsigned i = fImage + k;
        SetImageFake(i);
        const ImageDraw &d = w.image[k];
        F(i).value[0] = d.scale;
        ImageSpec &s = gSpec[i];
        s.levels = d.levels;
        s.format = d.format;
        uint32_t offset = 0;
        for (unsigned l = 0; l < 4; ++l) {
            s.w[l] = d.w[l], s.h[l] = d.h[l];
            s.pitch[l] = d.w[l] * BytesPerPixel(d.format) + d.pad[l];
            const uint32_t bytes = (uint32_t(s.pitch[l]) * uint32_t(d.h[l]) + 15) & ~15u;
            if (offset + bytes > kBuf) offset = 0;
            s.offset[l] = offset;
            offset += bytes;
        }
        s.total = offset;
    }
}

// ---- draws ----
int32_t DrawSide(std::mt19937 &gen) { return gen() % 4 == 0 ? int32_t(1 + gen() % 4) : int32_t(1 + gen() % 32); }
int32_t DrawFormat(std::mt19937 &gen)
{
    static const int32_t formats[] = {9, 9, 9, 6, 6, 6, 3, 3, 1, 7};
    return formats[gen() % 10];
}
ImageDraw DrawImage(std::mt19937 &gen)
{
    ImageDraw d{};
    d.levels = 1 + gen() % 4;
    int32_t w = DrawSide(gen), h = DrawSide(gen);
    for (unsigned l = 0; l < 4; ++l) {
        d.w[l] = w, d.h[l] = h;
        d.pad[l] = gen() % 3 ? 0 : int32_t(gen() % 13);
        if (gen() % 4 == 0) w = DrawSide(gen), h = DrawSide(gen);
        else w = w > 1 ? w / 2 : 1, h = h > 1 ? h / 2 : 1;
    }
    d.format = DrawFormat(gen);
    const float scales[] = {1.0f, 0.5f, 2.5f, -3.0f, 0.0f, 17.25f};
    std::memcpy(&d.scale, &scales[gen() % 6], 4);
    return d;
}
// An image whose level `level` (or level 0) is width x height.
void Give(ImageDraw &d, unsigned level, int32_t width, int32_t height)
{
    if (d.levels <= level) d.levels = level + 1;
    d.w[level] = width, d.h[level] = height;
}
World DrawWorld(std::mt19937 &gen)
{
    World w{};
    for (auto &image : w.image) image = DrawImage(gen);
    for (auto &ok : w.createOk) ok = 1;
    for (auto &clears : w.unlockClears) clears = gen() % 6 == 0;
    for (auto &pad : w.surfacePad) pad = gen() % 2 ? 0 : uint8_t(gen() % 9);
    w.fillMode = gen() % 5 == 0 ? 0 : 1;
    w.outW = DrawSide(gen), w.outH = DrawSide(gen);
    w.bufSeed = gen();
    return w;
}

// ---- the object ----
alignas(8) unsigned char gStore[Bump::kSize];

Base *Build(void *where, bool spec, int side)
{
    Base *const self = spec ? static_cast<Base *>(::new (where) Spec) : static_cast<Base *>(::new (where) Bump);
    if (!side) *static_cast<void **>(where) = GameAddress<void>(spec ? kSpecVt : kBumpVt);
    self->mWidth = int32_t(0x1111), self->mHeight = int32_t(0x2222);
    self->mQuality = 0.25f;
    return self;
}
cIImageData *&ImageOf(Base *self) { return *reinterpret_cast<cIImageData **>(reinterpret_cast<uint8_t *>(self) + 0x54); }
void Hold(cIImageData *&cell, unsigned fake)
{
    cell = Image(fake);
    ++F(fake).refs;
}
// The cells of a layer or mask list (fakes, or 0xff for none), counted.
void FillCells(RefPtrVector &cells, const uint8_t *images, unsigned count, unsigned spare)
{
    cells = {};
    if (count + spare == 0) return;
    auto **block = static_cast<void **>(::operator new((count + spare) * sizeof(void *)));
    for (unsigned i = 0; i < count + spare; ++i) block[i] = nullptr;
    for (unsigned i = 0; i < count; ++i) {
        if (images[i] == 0xff) continue;
        block[i] = &F(images[i]);
        ++F(images[i]).refs;
    }
    cells.mFirst = block, cells.mLast = block + count, cells.mEnd = block + count + spare;
}
void DumpCells(Blob &out, const RefPtrVector &cells)
{
    out.push_back(uint32_t(cells.mLast - cells.mFirst));
    out.push_back(uint32_t(cells.mEnd - cells.mFirst));
    for (void **p = cells.mFirst; p != cells.mLast; ++p) out.push_back(Norm(P(*p)));
}
void DumpObject(Blob &out, Base *self)
{
    out.push_back(0x0b1e);
    out.push_back(self->mRefs);
    out.push_back(Norm(P(ImageOf(self))));
    out.push_back(uint32_t(self->mWidth)), out.push_back(uint32_t(self->mHeight));
    uint32_t quality;
    std::memcpy(&quality, &self->mQuality, 4);
    out.push_back(quality), out.push_back(self->mPostProcess);
    out.push_back(uint32_t(self->mLayerNames.size())), out.push_back(uint32_t(self->mMaskNames.size()));
    out.push_back(uint32_t(self->mAlphas.size()));
    DumpCells(out, self->mLayerImages);
    DumpCells(out, self->mMaskImages);
}
void DumpWorld(Blob &out)
{
    out.push_back(0xf0f0);
    for (unsigned i = 0; i < kFakes; ++i) out.push_back(uint32_t(F(i).refs));
    for (unsigned i = fImage; i < fSurface + kSurfaces; ++i) out.push_back(Fnv(gBuf[i], kBuf));
    for (unsigned i = fImage; i < fSurface; ++i) {
        out.push_back(gSpec[i].levels), out.push_back(uint32_t(gSpec[i].w[0])), out.push_back(uint32_t(gSpec[i].h[0]));
        out.push_back(uint32_t(gSpec[i].pitch[0])), out.push_back(uint32_t(gSpec[i].format));
    }
    for (unsigned i = fSurface; i < fSurface + kSurfaces; ++i)
        for (unsigned k = 0; k < 3; ++k) out.push_back(F(i).value[k]);
}

void CheckPaths(difftest::Context &ctx, const unsigned *paths, unsigned count)
{
    for (unsigned k = 0; k < count; ++k)
        if (paths[k] < 10) ctx.Fail("path %u hit %u times", k, paths[k]);
}

// ---- the helpers ----
enum class Helper { kFind, kLock, kUnlock };

void RunHelper(difftest::Context &ctx, Helper which, uint32_t rva, unsigned seeds)
{
    using FindFn = int32_t(__cdecl *)(cIImageData *, int32_t, int32_t);
    using LockFn = bool(__cdecl *)(cIImageData *, void **, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                   uint32_t, uint32_t, uint32_t);
    using UnlockFn = void(__thiscall *)(void *);
    Harness harness;
    unsigned paths[4] = {};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        World w = DrawWorld(gen);
        ImageDraw &d = w.image[0];
        if (gen() % 8 == 0) d.levels = 0;
        int32_t width = DrawSide(gen), height = DrawSide(gen);
        const unsigned pick = gen() % 4;
        if (pick < 4 && gen() % 3) width = d.w[pick], height = d.h[pick];
        uint32_t level = gen() % 4, bits[5] = {8, 8, 0, 0, 0};
        if (gen() % 2) bits[0] = 0x20, bits[1] = 0, bits[2] = bits[3] = bits[4] = 8;
        if (which == Helper::kLock) w.createOk[0] = gen() % 4 != 0;
        const bool held = gen() % 5 != 0;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            uint32_t lock[9] = {};
            void *out = nullptr;
            if (which == Helper::kUnlock) {
                if (held) lock[0] = P(&F(fSurface + 1)), ++F(fSurface + 1).refs;
                lock[1] = 0, lock[3] = 5, lock[4] = 6;
                lock[5] = P(gBuf[fSurface + 1]), lock[6] = 40, lock[7] = 36, lock[8] = 9;
            }
            AllocLog::Begin();
            ctx.Mark(side ? "ours" : "original");
            uint32_t result = 0xee;
            switch (which) {
            case Helper::kFind:
                result = uint32_t(side ? nTSSG::FindImageLevelOfSize(Image(fImage), width, height)
                                       : ctx.Original<FindFn>(rva)(Image(fImage), width, height));
                break;
            case Helper::kLock:
                result = side ? nTSSG::LockImageLevelAsSurface(
                                    Image(fImage), reinterpret_cast<nGZGraphic4::cIImageSurface **>(&out),
                                    reinterpret_cast<nGZGraphic4::cSurfaceLock *>(lock), level, uint32_t(width),
                                    uint32_t(height), bits[0], bits[1], bits[2], bits[3], bits[4])
                              : ctx.Original<LockFn>(rva)(Image(fImage), &out, lock, level, uint32_t(width),
                                                          uint32_t(height), bits[0], bits[1], bits[2], bits[3], bits[4]);
                result &= 0xff;
                break;
            case Helper::kUnlock:
                if (side) nTSSG::UnlockSurfaceLock(reinterpret_cast<nGZGraphic4::cSurfaceLock *>(lock));
                else ctx.Original<UnlockFn>(rva)(lock);
                result = 0;
                break;
            }
            AllocLog::End();
            outcome[side] = Take(result);
            outcome[side].push_back(Norm(P(out)));
            outcome[side].push_back(Norm(lock[0]));
            for (unsigned k = 1; k < 5; ++k) outcome[side].push_back(lock[k]);
            outcome[side].push_back(Norm(lock[5]));
            for (unsigned k = 6; k < 9; ++k) outcome[side].push_back(lock[k]);
            DumpWorld(outcome[side]);
            if (side == 1) {
                switch (which) {
                case Helper::kFind:
                    paths[0] += result == 0;
                    paths[1] += int32_t(result) > 0;
                    paths[2] += result == 0xffffffffu;
                    break;
                case Helper::kLock:
                    paths[0] += result != 0;
                    paths[1] += result == 0;
                    break;
                case Helper::kUnlock:
                    paths[0] += held && gUnlocks && !w.unlockClears[0];
                    paths[1] += held && w.unlockClears[0];
                    paths[2] += !held;
                    break;
                }
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "helper", seed)) return;
    }
    CheckPaths(ctx, paths, which == Helper::kLock ? 2 : 3);
}

// ---- the slots ----
enum class Slot { kInit, kStart, kBlend, kPost, kWrite, kDelete };

void RunSlot(difftest::Context &ctx, bool spec, Slot slot, uint32_t rva, unsigned seeds)
{
    using InitFn = bool(__thiscall *)(void *, cIImageData *, uint32_t, uint32_t);
    using StartFn = bool(__thiscall *)(void *, uint32_t, uint32_t, cIImageData *);
    using BlendFn = bool(__thiscall *)(void *, cIImageData *, cIImageData *, uint32_t);
    using WriteFn = void(__thiscall *)(void *, void *);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    Harness harness;
    unsigned paths[8] = {};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva + spec);
        World w = DrawWorld(gen);
        int32_t width = DrawSide(gen), height = DrawSide(gen);
        const uint32_t alpha = gen();
        unsigned layer = fImage, mask = fImage + 1;
        bool hasImage = gen() % 3 != 0;
        const uint32_t flags = gen() % 4;
        ImageDraw &composite = w.image[fMade - fImage];
        const uint8_t layers[3] = {uint8_t(fImage + gen() % 6), 0xff, uint8_t(fImage + gen() % 6)};
        const uint8_t masks[3] = {uint8_t(fImage + gen() % 6), uint8_t(fImage + gen() % 6), 0xff};
        switch (slot) {
        case Slot::kInit: layer = fMade + 1; break;
        case Slot::kStart: {
            ImageDraw &d = w.image[0];
            if (spec && gen() % 3) d.format = nTSSG::kFormatByte8;
            if (gen() % 4) Give(d, gen() % 4, width, height);
            if (gen() % 10 == 0) d.levels = 0;
            break;
        }
        case Slot::kBlend: {
            hasImage = true;
            Give(composite, 0, width, height);
            ImageDraw &d = w.image[0];
            static const int32_t formats[] = {9, 9, 9, 6, 6, 6, 6, 3, 1};
            d.format = formats[gen() % 9];
            if (gen() % 6) Give(d, 0, width, height);
            if (gen() % 12 == 0) d.levels = 0;
            if (d.format == nTSSG::kFormatLuminance8 && gen() % 4 == 0) w.createOk[1] = 0;
            if (gen() % 12 == 0) layer = 0xff;
            if (gen() % 12 == 0) mask = 0xff;
            break;
        }
        case Slot::kWrite:
            hasImage = !spec || hasImage;
            break;
        default: break;
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            void *const where = slot == Slot::kDelete ? ::operator new(Bump::kSize) : gStore;
            AddRange(where, Bump::kSize, kObjectTag);
            AllocLog::Begin();
            Base *const self = Build(where, spec, side);
            if (hasImage) Hold(ImageOf(self), fMade);
            if (slot == Slot::kDelete) {
                FillCells(self->mLayerImages, layers, seed % 4, seed % 2);
                FillCells(self->mMaskImages, masks, seed % 3, 0);
            }
            cIImageData *const layerImage = layer == 0xff ? nullptr : Image(layer);
            cIImageData *const maskImage = mask == 0xff ? nullptr : Image(mask);
            void *back = nullptr;
            uint32_t result = 0xee;
            ctx.Mark(side ? "ours" : "original");
            switch (slot) {
            case Slot::kInit:
                if (side) result = spec ? static_cast<Spec *>(self)->Spec::InitImage(layerImage, width, height)
                                        : static_cast<Bump *>(self)->Bump::InitImage(layerImage, width, height);
                else result = ctx.Original<InitFn>(rva)(self, layerImage, width, height);
                break;
            case Slot::kStart:
                if (side) result = spec ? static_cast<Spec *>(self)->Spec::StartComposite(width, height, layerImage)
                                        : static_cast<Bump *>(self)->Bump::StartComposite(width, height, layerImage);
                else result = ctx.Original<StartFn>(rva)(self, width, height, layerImage);
                break;
            case Slot::kBlend:
                if (side) result = static_cast<Bump *>(self)->Bump::BlendLayer(layerImage, maskImage, uint8_t(alpha));
                else result = ctx.Original<BlendFn>(rva)(self, layerImage, maskImage, alpha);
                break;
            case Slot::kWrite:
                if (side) {
                    auto *surface = reinterpret_cast<nGZGraphic4::cILockableSurface *>(&F(fOutput));
                    if (spec) static_cast<Spec *>(self)->Spec::WriteSurface(surface);
                    else static_cast<Bump *>(self)->Bump::WriteSurface(surface);
                } else {
                    ctx.Original<WriteFn>(rva)(self, &F(fOutput));
                }
                result = 0;
                break;
            case Slot::kDelete:
                back = side ? static_cast<void *>(Adapters::DeletingDestruct(static_cast<Bump *>(self), nullptr, flags))
                            : ctx.Original<DeleteFn>(rva)(self, flags);
                result = back == where;
                break;
            default: break;
            }
            Blob dumped;
            if (slot != Slot::kDelete) DumpObject(dumped, self);
            AllocLog::End();
            outcome[side] = Take(result & 0xff);
            outcome[side].insert(outcome[side].end(), dumped.begin(), dumped.end());
            DumpWorld(outcome[side]);
            if (side == 1) {
                const bool ok = (result & 0xff) != 0;
                const int32_t format = w.image[0].format;
                switch (slot) {
                case Slot::kInit: paths[0] += 1; break;
                case Slot::kStart:
                    if (spec) {
                        paths[0] += ok;
                        paths[1] += !ok && format == nTSSG::kFormatByte8; // no level of the size
                        paths[2] += !ok && format != nTSSG::kFormatByte8;
                    } else {
                        paths[0] += ok && format == nTSSG::kFormatRgb24Normal;
                        paths[1] += ok && format != nTSSG::kFormatRgb24Normal;
                        paths[2] += !ok;
                    }
                    paths[3] += hasImage;
                    break;
                case Slot::kBlend:
                    paths[0] += ok && format == nTSSG::kFormatRgb24Normal;
                    paths[1] += ok && format == nTSSG::kFormatLuminance8;
                    paths[2] += gCreateFails > 0;
                    paths[3] += !ok && gCreates == 0;
                    paths[4] += !ok && layer != 0xff && mask != 0xff && gCreates == 1;
                    paths[5] += gUnlocks > 0 && w.unlockClears[0];
                    break;
                case Slot::kWrite: paths[0] += hasImage; break;
                case Slot::kDelete:
                    paths[0] += (flags & 1) != 0;
                    paths[1] += (flags & 1) == 0;
                    paths[2] += hasImage;
                    break;
                default: break;
                }
            }
            if (slot != Slot::kDelete) self->~Base();
            else if (!(flags & 1)) ::operator delete(where);
        }
        if (!Same(ctx, outcome[0], outcome[1], "slot", seed)) return;
    }
    const unsigned checked = slot == Slot::kStart ? 4 :slot == Slot::kBlend ? 6
                             : slot == Slot::kDelete ? 3 : 1;
    CheckPaths(ctx, paths, checked);
}

// ---- every slot through both tables ----
// Side 0 puts the image's vtable on the object, side 1 keeps the compiler's; the call is the same, through the slot.
void RunTables(difftest::Context &ctx, unsigned seeds)
{
    using QueryFn = bool(__thiscall *)(void *, uint32_t, void **);
    using CountFn = uint32_t(__thiscall *)(void *);
    using DescribeFn = bool(__thiscall *)(void *, uint32_t *, uint32_t *, uint32_t *, float *);
    using UpdateFn = void(__thiscall *)(void *, void *, uint32_t, uint32_t);
    using PlainFn = void(__thiscall *)(void *);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    using InitFn = bool(__thiscall *)(void *, cIImageData *, uint32_t, uint32_t);
    using StartFn = bool(__thiscall *)(void *, uint32_t, uint32_t, cIImageData *);
    using BlendFn = bool(__thiscall *)(void *, cIImageData *, cIImageData *, uint32_t);
    using PostFn = bool(__thiscall *)(void *, cIImageData *);
    using WriteFn = void(__thiscall *)(void *, void *);
    Harness harness;
    unsigned hits[2][12] = {}, updates = 0;
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xe8bb24);
        World w = DrawWorld(gen);
        const bool spec = gen() % 2;
        const unsigned slot = gen() % 12;
        const uint32_t refs = gen() % 3, flags = gen() % 2, riid = gen() % 3 ? 1 : gen();
        const bool hasImage = slot == 11 || slot == 9 || gen() % 2;
        // The update's layers: level 0 the surface's size, a mask under every later one (now and then missing), now and
        // then a missing first layer (made blank).
        const unsigned layers = 1 + gen() % 3;
        uint8_t layerCells[3], maskCells[3];
        for (unsigned k = 0; k < 3; ++k) {
            ImageDraw &l = w.image[k], &m = w.image[3 + k];
            Give(l, 0, w.outW, w.outH);
            Give(m, 0, w.outW + int32_t(gen() % 3), w.outH);
            l.format = spec ? (gen() % 5 ? nTSSG::kFormatByte8 : 1) : k == 0 ? DrawFormat(gen) : gen() % 2 ? 9 : 6;
            layerCells[k] = uint8_t(fImage + k), maskCells[k] = uint8_t(fImage + 3 + k);
            if (gen() % 8 == 0) maskCells[k] = 0xff;
        }
        if (gen() % 6 == 0) layerCells[0] = 0xff;
        const bool post = gen() % 2;
        int32_t width = w.outW, height = w.outH;
        ImageDraw &composite = w.image[fMade - fImage];
        Give(composite, 0, width, height);
        const uint32_t alpha = gen();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            void *const where = ::operator new(Bump::kSize);
            AddRange(where, Bump::kSize, kObjectTag);
            AllocLog::Begin();
            Base *const self = Build(where, spec, side);
            self->mRefs = refs;
            self->mPostProcess = post;
            if (hasImage) Hold(ImageOf(self), fMade);
            if (slot == 4 || slot == 5) {
                FillCells(self->mLayerImages, layerCells, layers, 0);
                FillCells(self->mMaskImages, maskCells, layers, 0);
            }
            void **const vt = *static_cast<void ***>(where);
            uint32_t result = 0xee, out[4] = {0x5e5e5e5e, 0x5e5e5e5e, 0x5e5e5e5e, 0x5e5e5e5e};
            bool gone = false;
            ctx.Mark(side ? "ours" : "original");
            switch (slot) {
            case 0: {
                void *got = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
                result = reinterpret_cast<QueryFn>(vt[0])(self, riid, &got) & 0xff;
                out[0] = NormOut(P(got));
                break;
            }
            case 1: result = reinterpret_cast<CountFn>(vt[1])(self); break;
            case 2:
                result = reinterpret_cast<CountFn>(vt[2])(self);
                gone = refs <= 1;
                break;
            case 3:
                result = reinterpret_cast<DescribeFn>(vt[3])(self, &out[0], &out[1], &out[2],
                                                             reinterpret_cast<float *>(&out[3])) & 0xff;
                break;
            case 4:
                reinterpret_cast<UpdateFn>(vt[4])(self, &F(fOutput), 0, 1);
                result = 0;
                break;
            case 5: reinterpret_cast<PlainFn>(vt[5])(self); result = 0; break;
            case 6:
                result = reinterpret_cast<DeleteFn>(vt[6])(self, flags) == where;
                gone = flags & 1;
                break;
            case 7: result = reinterpret_cast<InitFn>(vt[7])(self, Image(fMade + 1), width, height) & 0xff; break;
            case 8: result = reinterpret_cast<StartFn>(vt[8])(self, width, height, Image(fImage)) & 0xff; break;
            case 9:
                result = reinterpret_cast<BlendFn>(vt[9])(self, Image(fImage), Image(fImage + 3), alpha) & 0xff;
                break;
            case 10: result = reinterpret_cast<PostFn>(vt[10])(self, Image(fImage + 3)) & 0xff; break;
            default: reinterpret_cast<WriteFn>(vt[11])(self, &F(fOutput)); result = 0; break;
            }
            Blob dumped;
            if (!gone) DumpObject(dumped, self);
            AllocLog::End();
            outcome[side] = Take(result);
            for (uint32_t word : out) outcome[side].push_back(word);
            outcome[side].insert(outcome[side].end(), dumped.begin(), dumped.end());
            DumpWorld(outcome[side]);
            if (side == 1) ++hits[spec][slot], updates += slot == 4 && gCopies + gLoads > 0;
            if (!gone) {
                if (slot == 6) ::operator delete(where);
                else self->~Base(), ::operator delete(where);
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "tables", seed)) return;
    }
    for (unsigned c = 0; c < 2; ++c)
        for (unsigned s = 0; s < 12; ++s)
            if (hits[c][s] < 10) ctx.Fail("class %u slot %u hit %u times", c, s, hits[c][s]);
    if (updates < 10) ctx.Fail("updates that drew: %u", updates);
}

} // namespace bumpspec_test

using namespace bumpspec_test;

// 0xbad530 (cdecl (image, width, height)): levels 0-4, a size one of the levels' or drawn.
DIFF_TEST(SG_BumpSpec_FindImageLevelOfSize, 0xbad530) { RunHelper(ctx, Helper::kFind, 0xbad530, 1200); }
// 0xbaaf20 (cdecl, 11 arguments): 8-bit alpha or 32-bit, any level (past the count too: the fake answers its last),
// Create failing one time in four.
DIFF_TEST(SG_BumpSpec_LockImageLevelAsSurface, 0xbaaf20) { RunHelper(ctx, Helper::kLock, 0xbaaf20, 1200); }
// 0xbad5f0 (thiscall on the lock): a held lock (Unlock now and then clearing its surface) or none.
DIFF_TEST(SG_BumpSpec_UnlockSurfaceLock, 0xbad5f0) { RunHelper(ctx, Helper::kUnlock, 0xbad5f0, 800); }

// The bump map's slots 7, 8, 9 and 11 (thiscall).
DIFF_TEST(SG_BumpSpec_BumpInitImage, 0xbac910) { RunSlot(ctx, false, Slot::kInit, 0xbac910, 600); }
// Slot 8: a layer of any format with or without a level of the size (or no levels), a composite held before or not.
DIFF_TEST(SG_BumpSpec_BumpStartComposite, 0xbacd40) { RunSlot(ctx, false, Slot::kStart, 0xbacd40, 1500); }
// Slot 9: the composite's size drawn (never 0: the original divides by it), the layer a normal map or a height map of
// that size or not (now and then no levels, another format, or missing), the mask any image (or missing), the height
// map's Create failing one time in four (only that one: the original does not check the mask's or the normal map's,
// ORIGINAL-BUG in the source). Alpha's upper bytes drawn on the original's side.
DIFF_TEST(SG_BumpSpec_BumpBlendLayer, 0xbaa700) { RunSlot(ctx, false, Slot::kBlend, 0xbaa700, 2500); }
DIFF_TEST(SG_BumpSpec_BumpWriteSurface, 0xbaaff0) { RunSlot(ctx, false, Slot::kWrite, 0xbaaff0, 600); }
// The specular mask's slots 7, 8 and 11.
DIFF_TEST(SG_BumpSpec_SpecInitImage, 0xbac9e0) { RunSlot(ctx, true, Slot::kInit, 0xbac9e0, 600); }
DIFF_TEST(SG_BumpSpec_SpecStartComposite, 0xbacf30) { RunSlot(ctx, true, Slot::kStart, 0xbacf30, 1500); }
DIFF_TEST(SG_BumpSpec_SpecWriteSurface, 0xbab1c0) { RunSlot(ctx, true, Slot::kWrite, 0xbab1c0, 600); }
// 0xbaa650 (slot 6 of both, thiscall (flags), ret 4): either class on the heap, its image and lists held or not,
// flags 0-3; the frees in order.
DIFF_TEST(SG_BumpSpec_DeletingDestruct, 0xbaa650)
{
    RunSlot(ctx, false, Slot::kDelete, 0xbaa650, 600);
    RunSlot(ctx, true, Slot::kDelete, 0xbaa650, 600);
}
// Every slot (0-11) of both classes through the image's vtables (0xe8bb58, 0xe8bb24) against the compiler's: the
// update (slot 4) over prebuilt layers and masks of the surface's size.
DIFF_TEST(SG_BumpSpec_Slots, 0xbad630) { RunTables(ctx, 3000); }
