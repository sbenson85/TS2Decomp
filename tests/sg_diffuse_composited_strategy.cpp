// Differential tests for row LT3b3 (lane 261115b): nTSSG's cDiffuseCompositedTextureUpdateStrategy and its block image
// (src/sg/cDiffuseCompositedTextureUpdateStrategy.h). Each original at its RVA against ours on recording fakes
// (tests/ts_services_fixture.h).
//
// The world: images are fakes (cIImageData: levels, sizes, pitches, formats, level data in a test buffer per fake,
// registered as a block so pointers into it log by offset); Init (slot 6) makes a fake the image it describes. The
// director's framework (fake 0, slot 3 GetClassObject) hands out blank images (fakes 19-22) or nothing, scripted. The
// image manipulator (cell 0x10ca990, fake 1) logs CopySurfaceRect (the two memory surfaces' fields read from their
// objects, the rectangles, the colour key) and "encodes" each 4-row band of the source into 8 bytes of the target (a hash),
// CopyTexture (the textures' top levels) and fills the target from a hash of the source, answering scripted bools, and
// LoadSurfaceFromMemory (a hash of the bits it was given). The pixel formats manager (cell 0x10ca830, fake 2) answers
// ARGB and DXT formats (fakes 3 and 4; the DXT one answers the DXT interface, fake 5, with 8 bytes a block).
//
// Stood in on both sides: the blend kernels 0xbb0cd0 / 0xbb1650 / 0xbb2190 / 0xbb29b0, the mask kernels 0xbafd80 /
// 0xbb0250 / 0xbb05d0 / 0xbb0950 and the masked blend 0xbaec80, all ours (lanes 261115c, 261115d, 261115e), so StandIn
// patches the image's code and our function alike; their own tests are tests/sg_composite_blocks_kernels.cpp and
// tests/sg_composite_blocks_masked.cpp. The image fakes and the block image are tests/sg_diffuse_composited_fixture.h. Each logs its arguments and the block image's state, then marks some blocks newer and changes
// their pixels (a hash of the call), so what comes after it sees its effect.
//
// The allocation log (AllocLog): the image's operator new / deletes and ours go to malloc / free for the test's lifetime;
// inside a side's window every allocation's size and every delete's block (by its number in the window) are logged in
// order with the calls. The block image's vectors are built inside the window, so they are numbered too.
//
// Compared: the event log, the result, the block image (counts, each vector's size, capacity and contents), every image
// buffer's hash and every fake's count.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "sg_diffuse_composited_fixture.h"
#include "sg_lot_imposter_display_fakes.h"
#include "ts_services_fixture.h"

#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

#include <windows.h>

namespace diffcomp_test {

using namespace svcfx;
using lotimpdisp_test::Take;
using Blocks = nTSSG::cCompositeBlocks;
using Self = nTSSG::cDiffuseCompositedTextureUpdateStrategy;
using Adapters = nTSSG::cDiffuseCompositedTextureUpdateStrategyAdapters;
using nGZSceneGraph::cIImageData;

// (evNew and evDelete, 0x7c00 / 0x7c01, are the allocation log's: tests/sg_diffuse_composited_fixture.h.)
enum : uint32_t { evKernel = 0x7c02, evMasked, evCopyRect, evCopyTexture, evLoadSurface, evDirector, evMake };
constexpr uint32_t kBlocksTag = 0x7b000000, kObjectTag = 0x7a000000;

// A format's QueryInterface(iid, out): the DXT one answers the DXT interface, counted.
uint32_t QueryFormat(Obj *self, uint32_t *a)
{
    if (Index(self) != fFmtDxt) return 0;
    *reinterpret_cast<void **>(a[1]) = &F(fDxtFace);
    ++F(fDxtFace).refs;
    return 1;
}

// ---- the world ----
struct ImageDraw {
    uint32_t levels;
    int32_t w[4], h[4], pad[4];
    int32_t format;
};
struct World {
    ImageDraw image[kImages];
    uint8_t made[kScript], madeWrite[kScript], copyOk[kScript];
    BlocksDraw blocks;
    uint32_t bufSeed;
};

World gW;
unsigned gMakes, gTextureCopies, gRectCopies, gKernels[9], gLoadSurfaces;
const Blocks *gComposite; // the block image the recorders read pixel and block pointers against

const uint32_t kKernelRvas[9] = {0xbb0cd0, 0xbb1650, 0xbb2190, 0xbb29b0, 0xbafd80, 0xbb0250, 0xbb05d0, 0xbb0950, 0xbaec80};

// A pointer's record: into the block image's pixels or DXT1 blocks by offset, else as the fixture's.
uint32_t BitsRecord(uint32_t bits)
{
    if (gComposite) {
        const auto *pixels = reinterpret_cast<const uint8_t *>(gComposite->mPixels.data());
        const auto *blocks = reinterpret_cast<const uint8_t *>(gComposite->mBlocks.data());
        const uint32_t pixelBytes = uint32_t(gComposite->mPixels.size() * sizeof(nTSSG::PixelBlock));
        const uint32_t blockBytes = uint32_t(gComposite->mBlocks.size() * sizeof(nTSSG::Dxt1Block));
        if (pixels && bits >= P(pixels) && bits < P(pixels) + pixelBytes) return 0x10000000u | (bits - P(pixels));
        if (blocks && bits >= P(blocks) && bits < P(blocks) + blockBytes) return 0x20000000u | (bits - P(blocks));
    }
    return Norm(bits);
}
// The bytes from `p` to the end of the image buffer holding it (0 when none does).
uint32_t BufferLeft(const uint8_t *p)
{
    for (unsigned i = 0; i < kFakes; ++i)
        if (p >= gBuf[i] && p < gBuf[i] + kBuf) return uint32_t(gBuf[i] + kBuf - p);
    return 0;
}

struct SurfaceView {
    uint8_t *bits = nullptr;
    uint32_t pitch = 0, w = 0, h = 0;
};
// A memory surface's object (its count, its side's fields): the same layout on both sides (src/gz/cMemBlock.h).
SurfaceView LogSurface(const void *surface)
{
    SurfaceView v;
    Ev(Word(surface, 4));
    const auto *impl = reinterpret_cast<const uint8_t *>(uintptr_t(Word(surface, 8)));
    if (!impl) return Ev(0xdead), v;
    Ev(Word(impl, 4)), Ev(Word(impl, 8)), Ev(Word(impl, 0xc));
    v.bits = reinterpret_cast<uint8_t *>(uintptr_t(Word(impl, 0x14)));
    v.pitch = Word(impl, 0x18), v.w = Word(impl, 0x1c), v.h = Word(impl, 0x20);
    Ev(BitsRecord(P(v.bits))), Ev(v.pitch), Ev(v.w), Ev(v.h), Ev(Word(impl, 0x24)), Ev(Norm(Word(impl, 0x28)));
    return v;
}

// The manipulator's slot 3: CopySurfaceRect(source, sourceRect, target, targetRect, colourKey).
uint32_t CopyRect(Obj *, uint32_t *a)
{
    ++gRectCopies;
    Ev(evCopyRect);
    const SurfaceView s = LogSurface(reinterpret_cast<void *>(a[0]));
    const SurfaceView d = LogSurface(reinterpret_cast<void *>(a[2]));
    Ev(a[0] == a[2]);
    const auto *sr = reinterpret_cast<const LONG *>(a[1]);
    const auto *dr = reinterpret_cast<const LONG *>(a[3]);
    for (int k = 0; k < 4; ++k) Ev(uint32_t(sr[k]));
    Ev(a[1] == a[3]);
    for (int k = 0; k < 4; ++k) Ev(uint32_t(dr[k]));
    const auto *key = reinterpret_cast<const uint32_t *>(a[4]);
    Ev(key != nullptr), Ev(key ? *key : 0);
    // "Encodes" each band of four source rows into eight target bytes (the band's hash and its row).
    if (sr[0] == 0 && sr[2] == 4 && sr[1] >= 0 && sr[1] <= sr[3] && uint32_t(sr[3]) <= s.h && uint32_t(sr[3]) <= d.h &&
        s.bits && d.bits && d.pitch >= 8) {
        for (LONG y = sr[1]; y + 4 <= sr[3]; y += 4) {
            const uint32_t words[2] = {Fnv(s.bits + uint32_t(y) * s.pitch, 4 * s.pitch), uint32_t(y) * 0x9e3779b9u};
            std::memcpy(d.bits + uint32_t(y / 4) * d.pitch, words, 8);
        }
    }
    return 1;
}

// A memory texture's object, its Impl and top level.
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
// The manipulator's slot 8: CopyTexture(source, target): the target filled from the source's hash.
uint32_t CopyTexture(Obj *, uint32_t *a)
{
    Ev(evCopyTexture);
    const SurfaceView s = LogTexture(reinterpret_cast<void *>(a[0]));
    const SurfaceView d = LogTexture(reinterpret_cast<void *>(a[1]));
    const uint8_t ok = gW.copyOk[gTextureCopies++ % kScript];
    if (s.bits && d.bits) {
        uint32_t sourceBytes = s.pitch * s.h, left = BufferLeft(s.bits);
        if (sourceBytes > left) sourceBytes = left;
        uint32_t h = Fnv(s.bits, sourceBytes);
        Ev(h);
        uint32_t targetBytes = d.pitch * d.h;
        left = BufferLeft(d.bits);
        if (targetBytes > left) targetBytes = left;
        for (uint32_t i = 0; i < targetBytes; ++i) h = h * 1664525u + 1013904223u, d.bits[i] = uint8_t(h >> 24);
    }
    return ok;
}
// The manipulator's slot 6: LoadSurfaceFromMemory(bits, format, width, height, pitch, surface).
uint32_t LoadSurface(Obj *, uint32_t *a)
{
    ++gLoadSurfaces;
    const auto *bits = reinterpret_cast<const uint8_t *>(a[0]);
    uint32_t bytes = a[4] * a[3];
    const uint32_t left = BufferLeft(bits);
    if (bytes > left) bytes = left;
    Ev(evLoadSurface), Ev(Fnv(bits, bytes));
    return 1;
}

// The director framework's slot 3: GetClassObject(class, iid, out).
uint32_t Make(Obj *, uint32_t *a)
{
    auto **out = reinterpret_cast<void **>(a[2]);
    Ev(evMake), Ev(Norm(P(*out)));
    const unsigned k = gMakes++ % kScript;
    const uint8_t made = gW.made[k];
    if (made == 0xff) {
        if (!gW.madeWrite[k]) return 0;
        *out = &F(fMade + kMade - 1); // a failure that still wrote an image
        ++F(fMade + kMade - 1).refs;
        return 0;
    }
    gSpec[fMade + made] = ImageSpec();
    *out = &F(fMade + made);
    ++F(fMade + made).refs;
    return 1;
}
void OnDirector() { Ev(evDirector); }

// ---- the kernels' recorders ----
// The block image as a kernel sees it, then some blocks marked newer and their pixels changed (a hash of the call).
void Touch(Blocks *self, uint32_t salt)
{
    Ev(self->mBlocksWide), Ev(self->mBlocksHigh), Ev(self->mBlockCount), Ev(self->mDecodedCount);
    Ev(uint32_t(self->mBlocks.size())), Ev(uint32_t(self->mPixels.size())), Ev(uint32_t(self->mNewer.size()));
    const uint32_t count = self->mBlockCount;
    if (self->mPixels.size() < count || self->mNewer.size() * 32 < count) return;
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t h = (i + 1) * 0x9e3779b9u ^ salt * 0x85ebca6bu;
        if (h % 3) continue;
        self->mNewer[i >> 5] |= 1u << (i & 31);
        self->mPixels[i].pixels[h % 16] ^= h;
    }
}
template <unsigned K> void __fastcall Kernel(Blocks *self, void *, cIImageData *image, uint32_t level)
{
    ++gKernels[K];
    Ev(evKernel), Ev(kKernelRvas[K]), Ev(Norm(P(self))), Ev(Norm(P(image))), Ev(level);
    Touch(self, kKernelRvas[K] ^ level ^ Index(reinterpret_cast<Obj *>(image)));
}
void __fastcall Masked(Blocks *self, void *, cIImageData *layer, int32_t level, cIImageData *mask, int32_t maskLevel,
                       uint32_t alpha)
{
    ++gKernels[8];
    Ev(evMasked), Ev(Norm(P(self))), Ev(Norm(P(layer))), Ev(uint32_t(level)), Ev(Norm(P(mask))), Ev(uint32_t(maskLevel));
    Ev(alpha & 0xff);
    Touch(self, uint32_t(level) * 31 + uint32_t(maskLevel) * 7 + (alpha & 0xff));
}

// ---- a side ----
struct Harness {
    AllocLog allocations;
    Globals globals;
    // The kernels that are ours (lanes 261115c, 261115d) are stood in on both sides; their own tests:
    // sg_composite_blocks_kernels.
    shape::StandIn k0{0xbb0cd0u, &Blocks::BlendArgb32, &Kernel<0>};
    shape::StandIn k1{0xbb1650u, &Blocks::BlendDxt1, &Kernel<1>};
    shape::StandIn k2{0xbb2190u, &Blocks::BlendDxt3, &Kernel<2>};
    shape::StandIn k3{0xbb29b0u, &Blocks::BlendDxt5, &Kernel<3>};
    shape::StandIn k4{0xbafd80u, &Blocks::MaskArgb32, &Kernel<4>};
    shape::StandIn k5{0xbb0250u, &Blocks::MaskDxt1, &Kernel<5>};
    shape::StandIn k6{0xbb05d0u, &Blocks::MaskDxt3, &Kernel<6>};
    shape::StandIn k7{0xbb0950u, &Blocks::MaskDxt5, &Kernel<7>};
    shape::StandIn k8{0xbaec80u, &Blocks::BlendLayerMasked, &Masked}; // lane 261115e's; tests/sg_composite_blocks_masked.cpp
    Harness()
    {
        globals.Set(0x10ca990, &F(fManip));
        globals.Set(0x10ca830, &F(fFormats));
        gFrameworkIndex = fDirector;
        gOnDirectorFramework = &OnDirector;
        gEv.reserve(1 << 16);
    }
    ~Harness() { gOnDirectorFramework = nullptr; }
    Harness(const Harness &) = delete;
    Harness &operator=(const Harness &) = delete;
};

void Prepare(const World &w)
{
    ResetAll();
    gW = w;
    gMakes = gTextureCopies = gRectCopies = gLoadSurfaces = 0;
    std::memset(gKernels, 0, sizeof gKernels);
    gComposite = nullptr;
    F(fDirector).Set(3, "ddx", 0, &Make);
    F(fManip).Set(3, "xxxxx", 1, &CopyRect);
    F(fManip).Set(6, "ppdddp", 1, &LoadSurface);
    F(fManip).Set(8, "xx", 0, &CopyTexture);
    F(fFormats).Set(6, "ddddd", &F(fFmtArgb));
    F(fFormats).Set(10, "d", &F(fFmtDxt));
    for (unsigned f : {fFmtArgb, fFmtDxt, fFmtRgb, fFmtOther}) F(f).Set(0, "dp", 0, &QueryFormat);
    F(fDxtFace).Set(16, 0u, 8);
    std::mt19937 fill(w.bufSeed);
    for (unsigned i = fImage; i < fMade + kMade; ++i) {
        SetImage(i);
        AddRange(gBuf[i], kBuf, 0x40000000u + (i << 16));
        auto *words = reinterpret_cast<uint32_t *>(gBuf[i]);
        uint32_t x = fill() | 1;
        for (unsigned k = 0; k < kBuf / 4; ++k) {
            x ^= x << 13, x ^= x >> 17, x ^= x << 5, words[k] = x;
            // Some words with equal halves: DXT colour pairs whose two endpoints are the same.
            if ((x >> 24) % 4 == 0) words[k] = (x & 0xffffu) | (x << 16);
        }
        gSpec[i] = ImageSpec();
    }
    for (unsigned k = 0; k < kImages; ++k) {
        const ImageDraw &d = w.image[k];
        ImageSpec &s = gSpec[fImage + k];
        s.levels = d.levels;
        s.format = d.format;
        uint32_t offset = 0;
        for (unsigned l = 0; l < 4; ++l) {
            s.w[l] = d.w[l], s.h[l] = d.h[l];
            s.pitch[l] = PitchFor(d.format, d.w[l] > 0 ? d.w[l] : 0, d.pad[l]);
            s.offset[l] = offset;
            if (d.w[l] > 0 && d.h[l] > 0 && d.w[l] <= 64 && d.h[l] <= 64)
                offset += (LevelBytes(d.format, d.h[l], s.pitch[l]) + 15) & ~15u;
            if (offset > kBuf - 0x1000) offset = kBuf - 0x1000;
        }
        s.total = offset;
    }
}

// ---- draws ----
int32_t DrawFormat(std::mt19937 &gen)
{
    static const int32_t formats[] = {1, 1, 1, 1, 2, 2, 4, 4, 4, 4, 5, 5, 8, 8, 3, 0, 7, 9};
    return formats[gen() % (sizeof(formats) / sizeof(formats[0]))];
}
int32_t DrawSide(std::mt19937 &gen)
{
    static const int32_t sides[] = {1, 2, 4, 4, 8, 8, 16, 16, 32, 32, 3, 6, 12, 30};
    return sides[gen() % (sizeof(sides) / sizeof(sides[0]))];
}
int32_t Halve(int32_t v) { return ((v - 1) >> 1) + 1; }
ImageDraw DrawImage(std::mt19937 &gen)
{
    ImageDraw d = {};
    d.levels = 1 + gen() % 4;
    d.format = DrawFormat(gen);
    d.w[0] = DrawSide(gen);
    d.h[0] = gen() % 2 ? d.w[0] : DrawSide(gen);
    for (unsigned l = 1; l < 4; ++l) {
        const bool chain = gen() % 6 != 0;
        d.w[l] = chain ? Halve(d.w[l - 1]) : DrawSide(gen);
        d.h[l] = chain ? Halve(d.h[l - 1]) : DrawSide(gen);
    }
    for (auto &pad : d.pad) pad = gen() % 4 == 0 ? int32_t(4 * (gen() % 3)) : 0;
    return d;
}
// An image of exactly `wide` x `high` blocks (or a little off, one time in `offOneIn`) in level `level`.
ImageDraw DrawCovering(std::mt19937 &gen, uint32_t wide, uint32_t high, unsigned offOneIn, bool roundable)
{
    ImageDraw d = DrawImage(gen);
    const unsigned level = gen() % d.levels;
    int32_t w = int32_t(wide * 4), h = int32_t(high * 4);
    if (roundable && gen() % 3 == 0) w -= int32_t(gen() % 4), h -= int32_t(gen() % 4);
    if (gen() % offOneIn == 0) (gen() % 2 ? w : h) += gen() % 2 ? 4 : -4;
    d.w[level] = w > 0 ? w : 1;
    d.h[level] = h > 0 ? h : 1;
    return d;
}

BlocksDraw DrawBlocks(std::mt19937 &gen, bool consistent)
{
    BlocksDraw b = {};
    b.wide = gen() % 6 == 0 ? 0 : 1 + gen() % 8;
    b.high = gen() % 6 == 0 ? 0 : 1 + gen() % 8;
    b.count = b.wide * b.high;
    b.decoded = gen() % 3 ? b.count : gen() % 100;
    b.spare = gen() % 3 ? 0 : gen() % 5;
    if (consistent) {
        b.nBlocks = b.nPixels = b.count;
        b.nNewer = (b.count + 31) / 32;
    } else {
        b.wide = gen() % 10, b.high = gen() % 10, b.count = gen() % 3 ? b.wide * b.high : gen() % 64;
        b.nBlocks = gen() % 70, b.nPixels = gen() % 3 ? b.nBlocks : gen() % 70, b.nNewer = gen() % 4;
    }
    b.newerMode = gen() % 5;
    b.seed = gen();
    return b;
}

World DrawWorld(std::mt19937 &gen, bool consistent)
{
    World w = {};
    for (auto &image : w.image) image = DrawImage(gen);
    for (unsigned k = 0; k < kScript; ++k) {
        w.made[k] = gen() % 5 == 0 ? 0xff : uint8_t(gen() % (kMade - 1));
        w.madeWrite[k] = uint8_t(gen() % 3 == 0);
        w.copyOk[k] = uint8_t(gen() % 4 != 0);
    }
    w.blocks = DrawBlocks(gen, consistent);
    w.bufSeed = gen();
    return w;
}

void DumpWorld(Blob &out)
{
    out.push_back(0xf0f0);
    for (unsigned i = 0; i < kFakes; ++i) out.push_back(uint32_t(F(i).refs));
    for (unsigned i = fImage; i < fMade + kMade; ++i) out.push_back(Fnv(gBuf[i], kBuf));
    for (unsigned i = fMade; i < fMade + kMade; ++i) {
        out.push_back(gSpec[i].levels), out.push_back(uint32_t(gSpec[i].w[0])), out.push_back(uint32_t(gSpec[i].h[0]));
        out.push_back(uint32_t(gSpec[i].format));
    }
}

alignas(8) unsigned char gBlocksStore[sizeof(Blocks)];
alignas(8) unsigned char gStore[Self::kSize];

// ---- the block image's functions ----
enum class Op {
    kLoad, kLoadArgb32, kLoadRgb24, kLoadDxt1, kLoadDxt35, kStore, kStoreArgb32, kStoreDxt1, kEncode, kDecodeStale,
    kFree, kBlend, kMask, kDestruct
};
const uint32_t kOpRvas[] = {0xbb3df0, 0xbb3fe0, 0xbb41f0, 0xbb4140, 0xbb4170, 0xbb3990, 0xbb3a00,
                            0xbb3b50, 0xbb43b0, 0xbb46b0, 0xbb45a0, 0xbafc20, 0xbafcd0, 0xbaeb90};

// The format an op's image must have (0: drawn).
int32_t ForcedFormat(Op op, std::mt19937 &gen)
{
    switch (op) {
    case Op::kLoadArgb32:
    case Op::kStoreArgb32: return 1;
    case Op::kLoadRgb24: return 2;
    case Op::kLoadDxt1:
    case Op::kStoreDxt1: return 4;
    case Op::kLoadDxt35: return gen() % 2 ? 5 : 8;
    case Op::kStore: {
        static const int32_t formats[] = {1, 1, 4, 4, 4, 2, 5, 8, 0};
        return formats[gen() % 9];
    }
    default: return 0;
    }
}

void RunBlocks(difftest::Context &ctx, Op op, unsigned seeds)
{
    using LevelFn = void(__thiscall *)(Blocks *, cIImageData *, uint32_t);
    using PlainFn = void(__thiscall *)(Blocks *);
    const uint32_t rva = kOpRvas[unsigned(op)];
    const bool takesImage = op <= Op::kStoreDxt1 || op == Op::kBlend || op == Op::kMask;
    Harness harness;
    unsigned paths[8] = {};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        const bool loading = op <= Op::kLoadDxt35;
        World w = DrawWorld(gen, op != Op::kLoad);
        BlocksDraw &bd = w.blocks;
        uint32_t level = 0;
        if (takesImage) {
            const int32_t forced = ForcedFormat(op, gen);
            if (loading) {
                // The block image sized to the level, as Load leaves it before its loader.
                if (op != Op::kLoad) {
                    ImageDraw &d = w.image[0];
                    level = gen() % d.levels;
                    if (forced) d.format = forced;
                    bd.wide = uint32_t(d.w[level] + 3) / 4, bd.high = uint32_t(d.h[level] + 3) / 4;
                    bd.count = bd.wide * bd.high;
                    bd.nBlocks = bd.nPixels = bd.count, bd.nNewer = (bd.count + 31) / 32;
                } else {
                    level = gen() % w.image[0].levels;
                }
            } else {
                const bool roundable = op == Op::kBlend || op == Op::kMask;
                w.image[0] = DrawCovering(gen, bd.wide, bd.high, 5, roundable);
                if (forced) w.image[0].format = forced;
                level = 0;
                for (unsigned l = 0; l < w.image[0].levels; ++l)
                    if (uint32_t(w.image[0].w[l] + 3) / 4 == bd.wide) level = l;
            }
            if (gen() % 8 == 0 && op == Op::kLoad) level = gen() % 4;
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            AddRange(gBlocksStore, sizeof gBlocksStore, kBlocksTag);
            AllocLog::Begin();
            Blocks *const b = BuildBlocks(bd, gBlocksStore);
            gComposite = b;
            cIImageData *const image = Image(fImage);
            ctx.Mark(side ? "ours" : "original");
            if (takesImage) {
                if (side) {
                    switch (op) {
                    case Op::kLoad: b->Load(image, level); break;
                    case Op::kLoadArgb32: b->LoadArgb32(image, level); break;
                    case Op::kLoadRgb24: b->LoadRgb24(image, level); break;
                    case Op::kLoadDxt1: b->LoadDxt1(image, level); break;
                    case Op::kLoadDxt35: b->LoadDxt35(image, level); break;
                    case Op::kStore: b->Store(image, level); break;
                    case Op::kStoreArgb32: b->StoreArgb32(image, level); break;
                    case Op::kStoreDxt1: b->StoreDxt1(image, level); break;
                    case Op::kBlend: b->BlendLayer(image, level); break;
                    default: b->ApplyMask(image, level); break;
                    }
                } else {
                    ctx.Original<LevelFn>(rva)(b, image, level);
                }
            } else if (op == Op::kDestruct) {
                if (side) Adapters::DestructBlocks(b);
                else ctx.Original<PlainFn>(rva)(b);
            } else if (side) {
                if (op == Op::kEncode) b->EncodeNewer();
                else if (op == Op::kDecodeStale) b->DecodeStale();
                else b->FreeBlocks();
            } else {
                ctx.Original<PlainFn>(rva)(b);
            }
            Blob dumped;
            if (op != Op::kDestruct) DumpBlocks(dumped, b);
            AllocLog::End();
            outcome[side] = Take(0);
            outcome[side].insert(outcome[side].end(), dumped.begin(), dumped.end());
            DumpWorld(outcome[side]);
            if (side == 1) {
                const int32_t format = w.image[0].format;
                unsigned kernels = 0;
                for (unsigned k = 0; k < 8; ++k) kernels += gKernels[k];
                switch (op) {
                case Op::kLoad:
                    paths[format == 1 ? 0 : format == 2 ? 1 : format == 4 ? 2 : format == 5 || format == 8 ? 3 : 4] += 1;
                    paths[5] += b->mBlocks.capacity() > bd.nBlocks + bd.spare;
                    break;
                case Op::kStore:
                case Op::kStoreDxt1:
                case Op::kEncode:
                    paths[0] += gRectCopies > 0;
                    paths[1] += gRectCopies > 1;
                    paths[2] += gRectCopies == 0;
                    paths[3] += op != Op::kStore || format == 1;
                    break;
                case Op::kBlend:
                case Op::kMask: {
                    const unsigned base = op == Op::kBlend ? 0 : 4;
                    for (unsigned k = 0; k < 4; ++k) paths[k] += gKernels[base + k] > 0;
                    paths[4] += kernels == 0;
                    break;
                }
                default: paths[0] += bd.count > 0; break;
                }
            }
            if (op != Op::kDestruct) b->~Blocks();
            gComposite = nullptr;
        }
        if (!Same(ctx, outcome[0], outcome[1], "blocks", seed)) return;
    }
    const unsigned checked = op == Op::kLoad ? 6 : op == Op::kBlend || op == Op::kMask ? 5
                             : op == Op::kStore || op == Op::kStoreDxt1 || op == Op::kEncode ? 4 : 1;
    for (unsigned k = 0; k < checked; ++k)
        if (paths[k] < 10) ctx.Fail("path %u hit %u times", k, paths[k]);
}

} // namespace diffcomp_test

using namespace diffcomp_test;

// SG_DiffuseComposite_Load (0xbb3df0, thiscall (image, level), ret 8): the block image as drawn (vectors of any size,
// some with spare room), an image of any format, sides 1-32 (not multiples of 4 too), levels up to 4 (now and then a
// level past its count: the fake answers its last).
DIFF_TEST(SG_DiffuseComposite_Load, 0xbb3df0) { RunBlocks(ctx, Op::kLoad, 2500); }
// The loaders on their own (thiscall (image, level), ret 8): the block image sized to the level, as Load leaves it.
DIFF_TEST(SG_DiffuseComposite_LoadArgb32, 0xbb3fe0) { RunBlocks(ctx, Op::kLoadArgb32, 1200); }
DIFF_TEST(SG_DiffuseComposite_LoadRgb24, 0xbb41f0) { RunBlocks(ctx, Op::kLoadRgb24, 1200); }
DIFF_TEST(SG_DiffuseComposite_LoadDxt1, 0xbb4140) { RunBlocks(ctx, Op::kLoadDxt1, 1200); }
DIFF_TEST(SG_DiffuseComposite_LoadDxt35, 0xbb4170) { RunBlocks(ctx, Op::kLoadDxt35, 1200); }
// SG_DiffuseComposite_Store (0xbb3990, thiscall (image, level), ret 8): a consistent block image (newer bits all, none,
// random, sparse, runs; trailing bits past the last block too) into an image of its size (one time in five 4 off),
// ARGB, DXT1 or another format.
DIFF_TEST(SG_DiffuseComposite_Store, 0xbb3990) { RunBlocks(ctx, Op::kStore, 2000); }
DIFF_TEST(SG_DiffuseComposite_StoreArgb32, 0xbb3a00) { RunBlocks(ctx, Op::kStoreArgb32, 1200); }
DIFF_TEST(SG_DiffuseComposite_StoreDxt1, 0xbb3b50) { RunBlocks(ctx, Op::kStoreDxt1, 1200); }
// SG_DiffuseComposite_EncodeNewer (0xbb43b0, thiscall): runs of newer blocks along each row through CopySurfaceRect.
DIFF_TEST(SG_DiffuseComposite_EncodeNewer, 0xbb43b0) { RunBlocks(ctx, Op::kEncode, 2000); }
DIFF_TEST(SG_DiffuseComposite_DecodeStale, 0xbb46b0) { RunBlocks(ctx, Op::kDecodeStale, 1500); }
DIFF_TEST(SG_DiffuseComposite_FreeBlocks, 0xbb45a0) { RunBlocks(ctx, Op::kFree, 800); }
// SG_DiffuseComposite_BlendLayer / ApplyMask (0xbafc20 / 0xbafcd0, thiscall (image, level), ret 8): an image whose level
// rounds up to the blocks (one time in five off by a block), any format; the kernels stood in.
DIFF_TEST(SG_DiffuseComposite_BlendLayer, 0xbafc20) { RunBlocks(ctx, Op::kBlend, 2000); }
DIFF_TEST(SG_DiffuseComposite_ApplyMask, 0xbafcd0) { RunBlocks(ctx, Op::kMask, 2000); }
// SG_DiffuseComposite_BlocksDestruct (0xbaeb90, thiscall): the vectors freed, in order.
DIFF_TEST(SG_DiffuseComposite_BlocksDestruct, 0xbaeb90) { RunBlocks(ctx, Op::kDestruct, 800); }

// SG_DiffuseComposite_BlocksConstruct (0xbaeb40, thiscall, returns this): over drawn bytes; every word compared.
DIFF_TEST(SG_DiffuseComposite_BlocksConstruct, 0xbaeb40)
{
    using Fn = Blocks *(__thiscall *)(void *);
    const auto original = ctx.Original<Fn>(0xbaeb40);
    Harness harness;
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbaeb40);
        uint8_t pattern[sizeof(Blocks)];
        for (auto &byte : pattern) byte = uint8_t(gen() % 3 ? gen() : 0xcd);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ResetAll();
            std::memcpy(gBlocksStore, pattern, sizeof gBlocksStore);
            AllocLog::Begin();
            ctx.Mark(side ? "ours" : "original");
            void *const result = side ? static_cast<void *>(Adapters::ConstructBlocks(reinterpret_cast<Blocks *>(gBlocksStore)))
                                      : original(gBlocksStore);
            AllocLog::End();
            outcome[side] = Take(result == gBlocksStore);
            uint32_t words[sizeof(Blocks) / 4];
            std::memcpy(words, gBlocksStore, sizeof words);
            for (uint32_t word : words) outcome[side].push_back(word);
            reinterpret_cast<Blocks *>(gBlocksStore)->~Blocks();
        }
        if (!Same(ctx, outcome[0], outcome[1], "blocks construct", seed)) return;
    }
}

// SG_DiffuseComposite_DecodeBlock (0xbb3370, (out, block) ret 8, `this` unused): drawn blocks (four- and three-colour
// order, equal endpoints, extremes) into a drawn output.
DIFF_TEST(SG_DiffuseComposite_DecodeBlock, 0xbb3370)
{
    using Fn = void(__stdcall *)(nTSSG::PixelBlock *, const nTSSG::Dxt1Block *);
    const auto original = ctx.Original<Fn>(0xbb3370);
    for (uint32_t seed = 0; seed < 20000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbb3370);
        nTSSG::Dxt1Block block;
        block.colour0 = uint16_t(gen()), block.colour1 = uint16_t(gen()), block.indices = gen();
        switch (gen() % 6) {
        case 0: block.colour1 = block.colour0; break;
        case 1: block.colour0 = 0xffff, block.colour1 = 0; break;
        case 2: block.colour0 = 0, block.colour1 = 0xffff; break;
        default: break;
        }
        nTSSG::PixelBlock fill;
        for (auto &px : fill.pixels) px = gen();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            nTSSG::PixelBlock out = fill;
            const nTSSG::Dxt1Block in = block;
            ctx.Mark(side ? "ours" : "original");
            if (side) Blocks::DecodeBlock(&out, &in);
            else original(&out, &in);
            outcome[side].assign(out.pixels, out.pixels + 16);
            outcome[side].push_back(in.colour0 | uint32_t(in.colour1) << 16), outcome[side].push_back(in.indices);
        }
        if (!Same(ctx, outcome[0], outcome[1], "decode block", seed)) return;
    }
}

namespace diffcomp_test {

// ---- fitting (0xbaaca0, 0xbaca30) ----
// A target size: a level's, a level halved one to three times, or anything (1-40, now and then 0 or negative).
void DrawTarget(std::mt19937 &gen, const ImageDraw &d, int32_t &w, int32_t &h)
{
    const unsigned kind = gen() % 10;
    if (kind < 3) {
        const unsigned level = gen() % d.levels;
        w = d.w[level], h = d.h[level];
    } else if (kind < 7) {
        const unsigned level = gen() % d.levels;
        w = d.w[level], h = d.h[level];
        for (unsigned n = 1 + gen() % 3; n; --n) w = Halve(w), h = Halve(h);
        if (gen() % 4 == 0) (gen() % 2 ? w : h) = Halve(gen() % 2 ? w : h);
    } else if (kind < 9) {
        w = int32_t(1 + gen() % 40), h = int32_t(1 + gen() % 40);
    } else {
        w = int32_t(gen() % 3) - 1, h = int32_t(gen() % 3) - 1;
    }
}

void RunFind(difftest::Context &ctx)
{
    using Fn = uint32_t(__cdecl *)(cIImageData *, int32_t, int32_t);
    const auto original = ctx.Original<Fn>(0xbaaca0);
    Harness harness;
    unsigned paths[3] = {};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbaaca0);
        World w = DrawWorld(gen, true);
        ImageDraw &d = w.image[0];
        if (gen() % 4 == 0)
            for (unsigned l = 0; l < 4; ++l) d.w[l] = int32_t(gen() % 70) - 4, d.h[l] = int32_t(gen() % 70) - 4;
        int32_t tw, th;
        DrawTarget(gen, d, tw, th);
        if (gen() % 5 == 0) d.levels = gen() % 2 ? 0 : 4;
        if (gen() % 6 == 0) tw = int32_t(gen() % 5000) - 100, th = int32_t(gen() % 5000) - 100;
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            ctx.Mark(side ? "ours" : "original");
            const uint32_t result = side ? nTSSG::FindClosestLevel(Image(fImage), tw, th) : original(Image(fImage), tw, th);
            outcome[side] = Take(result);
            if (side) paths[result == 0 ? 0 : result + 1 == d.levels ? 1 : 2] += 1;
        }
        if (!Same(ctx, outcome[0], outcome[1], "find closest level", seed)) return;
    }
    for (unsigned k = 0; k < 3; ++k)
        if (paths[k] < 20) ctx.Fail("path %u hit %u times", k, paths[k]);
}

void RunFit(difftest::Context &ctx)
{
    using Fn = int32_t(__cdecl *)(cIImageData *, int32_t, int32_t, cIImageData **);
    const auto original = ctx.Original<Fn>(0xbaca30);
    Harness harness;
    // Paths: the level as it is; scaled and copied; the copy failing; the image not made; not a power of two; never
    // reaching the size.
    unsigned paths[6] = {};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + 0xbaca30);
        const World w = DrawWorld(gen, true);
        int32_t tw, th;
        DrawTarget(gen, w.image[0], tw, th);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            static cIImageData *out;
            AddRange(&out, sizeof out, kObjectTag);
            out = reinterpret_cast<cIImageData *>(uintptr_t(0x5e5e5e5e));
            AllocLog::Begin();
            ctx.Mark(side ? "ours" : "original");
            const int32_t result = side ? nTSSG::FitImage(Image(fImage), tw, th, &out) : original(Image(fImage), tw, th, &out);
            AllocLog::End();
            outcome[side] = Take(uint32_t(result));
            outcome[side].push_back(NormOut(P(out)));
            DumpWorld(outcome[side]);
            if (side) {
                paths[0] += result >= 0 && out == Image(fImage);
                paths[1] += result == 0 && out != Image(fImage);
                paths[2] += result == -1 && gTextureCopies > 0;
                paths[3] += result == -1 && gMakes > 0 && gTextureCopies == 0;
                paths[4] += result == -1 && gMakes == 0 && !(tw == 0 && th == 0);
                paths[5] += result == -1 && gMakes == 0;
            }
        }
        if (!Same(ctx, outcome[0], outcome[1], "fit image", seed)) return;
    }
    for (unsigned k = 0; k < 6; ++k)
        if (paths[k] < 20) ctx.Fail("path %u hit %u times", k, paths[k]);
}

} // namespace diffcomp_test

// SG_DiffuseComposite_FindClosestLevel (0xbaaca0, cdecl (image, width, height)): levels 0-4 (a count of 0 too), sides
// drawn and now and then negative, targets near the levels, halved, anything.
DIFF_TEST(SG_DiffuseComposite_FindClosestLevel, 0xbaaca0) { RunFind(ctx); }
// SG_DiffuseComposite_FitImage (0xbaca30, cdecl (image, width, height, out)): the closest level as it is, halved to the
// size (made image and copy scripted), not a power of two, never reaching the size. Sides are never 0 (the original
// loops for ever on them: ORIGINAL-BUG in the source).
DIFF_TEST(SG_DiffuseComposite_FitImage, 0xbaca30) { RunFit(ctx); }

namespace diffcomp_test {

// ---- the strategy ----
enum class Slot { kInit, kStart, kBlend, kPost, kWrite };

void RunSlot(difftest::Context &ctx, Slot slot, uint32_t rva, unsigned seeds)
{
    using InitFn = bool(__thiscall *)(Self *, cIImageData *, uint32_t, uint32_t);
    using StartFn = bool(__thiscall *)(Self *, uint32_t, uint32_t, cIImageData *);
    using BlendFn = bool(__thiscall *)(Self *, cIImageData *, cIImageData *, uint32_t);
    using PostFn = bool(__thiscall *)(Self *, cIImageData *);
    using WriteFn = void(__thiscall *)(Self *, void *);
    Harness harness;
    unsigned paths[6] = {};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 gen(seed * 2654435761u + rva);
        World w = DrawWorld(gen, slot != Slot::kStart);
        BlocksDraw &bd = w.blocks;
        uint32_t a = 0, b = 0, alpha = gen();
        unsigned layer = fImage, mask = fImage + 1;
        int32_t outputFormat = 4;
        switch (slot) {
        case Slot::kInit:
            a = gen() % 8 == 0 ? 0 : 1 + gen() % 48, b = gen() % 8 == 0 ? 0 : 1 + gen() % 48;
            layer = fMade + gen() % kMade;
            break;
        case Slot::kStart: {
            int32_t tw, th;
            DrawTarget(gen, w.image[0], tw, th);
            a = uint32_t(tw), b = uint32_t(th);
            break;
        }
        case Slot::kBlend:
        case Slot::kPost:
            for (unsigned k = 0; k < 2; ++k) {
                if (gen() % 3) {
                    w.image[k] = DrawCovering(gen, bd.wide, bd.high, 6, false);
                    if (gen() % 2) { // the size a halving away: scaled
                        for (unsigned l = 0; l < 4; ++l) w.image[k].w[l] *= 2, w.image[k].h[l] *= 2;
                    }
                }
            }
            if (gen() % 5 == 0) mask = 0xff;
            else if (gen() % 5 == 0) mask = layer;
            if (slot == Slot::kPost) layer = mask == 0xff ? fImage : mask;
            break;
        case Slot::kWrite: {
            static const int32_t formats[] = {4, 4, 4, 1, 1, 2, 5};
            outputFormat = formats[gen() % 7];
            for (auto &made : w.made) made = uint8_t(gen() % (kMade - 1));
            break;
        }
        }
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            AddRange(gStore, sizeof gStore, kObjectTag);
            AllocLog::Begin();
            Self *const self = Adapters::Construct(reinterpret_cast<Self *>(gStore));
            self->mComposite.~Blocks();
            BuildBlocks(bd, &self->mComposite);
            self->mOutputFormat = outputFormat;
            gComposite = &self->mComposite;
            cIImageData *const maskImage = mask == 0xff ? nullptr : Image(mask);
            uint32_t result = 0xee;
            ctx.Mark(side ? "ours" : "original");
            switch (slot) {
            case Slot::kInit:
                result = side ? self->Self::InitImage(Image(layer), a, b) : ctx.Original<InitFn>(rva)(self, Image(layer), a, b);
                break;
            case Slot::kStart:
                result = side ? self->Self::StartComposite(a, b, Image(layer))
                              : ctx.Original<StartFn>(rva)(self, a, b, Image(layer));
                break;
            case Slot::kBlend:
                result = side ? self->Self::BlendLayer(Image(layer), maskImage, uint8_t(alpha))
                              : ctx.Original<BlendFn>(rva)(self, Image(layer), maskImage, alpha);
                break;
            case Slot::kPost:
                result = side ? self->Self::PostProcess(Image(layer)) : ctx.Original<PostFn>(rva)(self, Image(layer));
                break;
            case Slot::kWrite:
                if (side) self->Self::WriteSurface(reinterpret_cast<nGZGraphic4::cILockableSurface *>(&F(fSurface)));
                else ctx.Original<WriteFn>(rva)(self, &F(fSurface));
                result = 0;
                break;
            }
            Blob dumped;
            DumpBlocks(dumped, &self->mComposite);
            dumped.push_back(uint32_t(self->mOutputFormat));
            AllocLog::End();
            outcome[side] = Take(result & 0xff);
            outcome[side].insert(outcome[side].end(), dumped.begin(), dumped.end());
            DumpWorld(outcome[side]);
            if (side == 1) {
                unsigned kernels = 0;
                for (unsigned k = 0; k < 8; ++k) kernels += gKernels[k];
                switch (slot) {
                case Slot::kInit: paths[0] += a * b > 0; break;
                case Slot::kStart:
                    paths[0] += (result & 0xff) != 0 && gMakes == 0;
                    paths[1] += (result & 0xff) != 0 && gMakes > 0;
                    paths[2] += (result & 0xff) == 0;
                    break;
                case Slot::kBlend:
                    paths[0] += gKernels[8] > 0;
                    paths[1] += kernels > 0;
                    paths[2] += (result & 0xff) == 0;
                    paths[3] += (result & 0xff) != 0 && gKernels[8] == 0 && kernels == 0;
                    paths[4] += gKernels[8] > 0 && gMakes > 0;
                    break;
                case Slot::kPost:
                    paths[0] += kernels > 0;
                    paths[1] += (result & 0xff) == 0;
                    paths[2] += (result & 0xff) != 0 && kernels == 0;
                    break;
                case Slot::kWrite:
                    paths[0] += gRectCopies > 0;
                    paths[1] += outputFormat == 1 && bd.count > 0;
                    paths[2] += outputFormat == 2;
                    break;
                }
            }
            gComposite = nullptr;
            self->Self::~Self();
        }
        if (!Same(ctx, outcome[0], outcome[1], "slot", seed)) return;
    }
    const unsigned checked = slot == Slot::kInit ? 1 : slot == Slot::kBlend ? 5 : 3;
    for (unsigned k = 0; k < checked; ++k)
        if (paths[k] < 10) ctx.Fail("path %u hit %u times", k, paths[k]);
}

// ---- construction and destruction (0xbaa570, 0xbaa6d0) ----
void RunLifetime(difftest::Context &ctx, bool construct)
{
    using CtorFn = void *(__thiscall *)(void *);
    using DeleteFn = void *(__thiscall *)(void *, uint32_t);
    Harness harness;
    for (uint32_t seed = 0; seed < 1000; ++seed) {
        std::mt19937 gen(seed * 2654435761u + (construct ? 0xbaa570 : 0xbaa6d0));
        const World w = DrawWorld(gen, true);
        const uint32_t flags = gen() % 4;
        uint8_t pattern[Self::kSize];
        for (auto &byte : pattern) byte = uint8_t(gen() % 3 ? gen() : 0xcd);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            Prepare(w);
            if (construct) {
                std::memcpy(gStore, pattern, sizeof gStore);
                AllocLog::Begin();
                ctx.Mark(side ? "ours" : "original");
                void *const result = side ? static_cast<void *>(Adapters::Construct(reinterpret_cast<Self *>(gStore)))
                                          : ctx.Original<CtorFn>(0xbaa570)(gStore);
                AllocLog::End();
                outcome[side] = Take(result == gStore);
                uint32_t words[Self::kSize / 4];
                std::memcpy(words, gStore, sizeof words);
                outcome[side].push_back(words[0] != Word(pattern, 0) && words[0] != 0); // the vtable word: by role
                for (unsigned i = 1; i < Self::kSize / 4; ++i) outcome[side].push_back(words[i]);
                reinterpret_cast<Self *>(gStore)->Self::~Self(); // empty vectors and lists: nothing to free
                continue;
            }
            AllocLog::Begin();
            void *const where = ::operator new(Self::kSize);
            Self *const self = Adapters::Construct(static_cast<Self *>(where));
            self->mComposite.~Blocks();
            BuildBlocks(w.blocks, &self->mComposite);
            ctx.Mark(side ? "ours" : "original");
            void *const back = side ? static_cast<void *>(Adapters::DeletingDestruct(self, nullptr, flags))
                                    : ctx.Original<DeleteFn>(0xbaa6d0)(self, flags);
            AllocLog::End();
            outcome[side] = Take(back == where);
            DumpWorld(outcome[side]);
            if (!(flags & 1)) ::operator delete(where);
        }
        if (!Same(ctx, outcome[0], outcome[1], "lifetime", seed)) return;
    }
}

} // namespace diffcomp_test

// SG_DiffuseComposite_Construct (0xbaa570, thiscall, returns this): over drawn bytes; every word but the vtable's
// compared (that one by role: written, not null). The block image's counts stay as they were.
DIFF_TEST(SG_DiffuseComposite_Construct, 0xbaa570) { RunLifetime(ctx, true); }
// SG_DiffuseComposite_DeletingDestruct (0xbaa6d0, slot 6, thiscall (flags), ret 4): a drawn block image on the heap,
// flags 0-3; the frees in order.
DIFF_TEST(SG_DiffuseComposite_DeletingDestruct, 0xbaa6d0) { RunLifetime(ctx, false); }
// Slot 7 (0xbac990, thiscall (image, width, height), ret 0xc): a blank image made one-level ARGB and cleared.
DIFF_TEST(SG_DiffuseComposite_InitImage, 0xbac990) { RunSlot(ctx, Slot::kInit, 0xbac990, 600); }
// Slot 8 (0xbaceb0, thiscall (width, height, layer), ret 0xc): the layer fitted (as it is, scaled, not at all) and loaded.
DIFF_TEST(SG_DiffuseComposite_StartComposite, 0xbaceb0) { RunSlot(ctx, Slot::kStart, 0xbaceb0, 2500); }
// Slot 9 (0xbaaba0, thiscall (layer, mask, alpha), ret 0xc): no mask, the layer as its own mask, a mask; each fitted;
// alpha's upper bytes drawn on the original's side (it reads the byte).
DIFF_TEST(SG_DiffuseComposite_BlendLayerSlot, 0xbaaba0) { RunSlot(ctx, Slot::kBlend, 0xbaaba0, 2500); }
// Slot 10 (0xbad4a0, thiscall (mask), ret 4): the mask fitted and applied.
DIFF_TEST(SG_DiffuseComposite_PostProcess, 0xbad4a0) { RunSlot(ctx, Slot::kPost, 0xbad4a0, 2000); }
// Slot 11 (0xbab0b0, thiscall (surface), ret 4): the blocks written into a made image of the output format (ARGB, DXT1,
// others), freed, and the image loaded into the surface. The director always makes the image (ORIGINAL-BUG otherwise).
DIFF_TEST(SG_DiffuseComposite_WriteSurface, 0xbab0b0) { RunSlot(ctx, Slot::kWrite, 0xbab0b0, 1500); }
