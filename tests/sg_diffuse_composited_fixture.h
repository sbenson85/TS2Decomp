#pragma once
// Shared fixture of the block image's tests (tests/sg_diffuse_composited_strategy.cpp, lane 261115b, and
// tests/sg_composite_blocks_kernels.cpp, lane 261115c): the image fakes (cIImageData on svcfx fakes: levels, sizes,
// pitches, formats, level data in a test buffer per fake), a drawn block image (nTSSG::cCompositeBlocks) and its dump.
#include "code_patch.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "sg/cDiffuseCompositedTextureUpdateStrategy.h"
#include "sg/cImageData.h"

#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

#include <windows.h>

namespace diffcomp_test {

using namespace svcfx;
using Blocks = nTSSG::cCompositeBlocks;
using nGZSceneGraph::cIImageData;

inline uint32_t Fnv(const uint8_t *p, size_t n)
{
    uint32_t h = 0x811c9dc5u;
    for (size_t i = 0; i < n; ++i) h = (h ^ p[i]) * 0x01000193u;
    return h;
}
inline uint32_t Word(const void *p, uint32_t offset)
{
    uint32_t v;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + offset, 4);
    return v;
}

// ---- the fakes ----
enum : unsigned {
    fDirector = 0, fManip = 1, fFormats = 2, fFmtArgb = 3, fFmtDxt = 4, fDxtFace = 5, fSurface = 6, fFmtRgb = 7,
    fFmtOther = 8, fImage = 11, fMade = 19
};
constexpr unsigned kImages = 8, kMade = 4, kScript = 32, kBuf = 0x4000;

struct ImageSpec {
    uint32_t levels = 0;
    int32_t w[4] = {}, h[4] = {}, pitch[4] = {};
    uint32_t offset[4] = {};
    int32_t format = 0;
    uint32_t total = 0;
};
inline ImageSpec gSpec[kFakes];
alignas(16) inline uint8_t gBuf[kFakes][kBuf];

inline unsigned Index(const Obj *self) { return unsigned(self - gObjs); }
inline cIImageData *Image(unsigned i) { return reinterpret_cast<cIImageData *>(&F(i)); }
inline bool IsImage(unsigned i) { return i >= fImage && i < fMade + kMade; }

inline unsigned FormatFake(int32_t format)
{
    switch (format) {
    case 1: return fFmtArgb;
    case 2: return fFmtRgb;
    case 4:
    case 5:
    case 8: return fFmtDxt;
    default: return fFmtOther;
    }
}
inline int32_t Bpp(int32_t format) { return format == 1 ? 4 : format == 2 ? 3 : 4; }
inline int32_t BlockBytes(int32_t format) { return format == 4 ? 8 : 16; }
inline bool IsDxt(int32_t format) { return format == 4 || format == 5 || format == 8; }
inline int32_t PitchFor(int32_t format, int32_t w, int32_t pad)
{
    if (IsDxt(format)) return ((w + 3) / 4) * BlockBytes(format);
    return w * Bpp(format) + pad;
}
// The bytes a level takes, with the rows of its last block row whole (the ARGB loader reads them).
inline uint32_t LevelBytes(int32_t format, int32_t h, int32_t pitch)
{
    const uint32_t blockRows = uint32_t(h + 3) / 4;
    return IsDxt(format) ? blockRows * uint32_t(pitch) : blockRows * 4 * uint32_t(pitch) + 16;
}

inline uint32_t Clamp(uint32_t level) { return level < 4 ? level : 3; }
inline uint32_t LevelPtr(Obj *self, uint32_t *a) { return P(gBuf[Index(self)] + gSpec[Index(self)].offset[Clamp(a[0])]); }
inline uint32_t LevelW(Obj *self, uint32_t *a) { return uint32_t(gSpec[Index(self)].w[Clamp(a[0])]); }
inline uint32_t LevelH(Obj *self, uint32_t *a) { return uint32_t(gSpec[Index(self)].h[Clamp(a[0])]); }
inline uint32_t LevelPitch(Obj *self, uint32_t *a) { return uint32_t(gSpec[Index(self)].pitch[Clamp(a[0])]); }
inline uint32_t Total(Obj *self, uint32_t *) { return gSpec[Index(self)].total; }
inline uint32_t Levels(Obj *self, uint32_t *) { return gSpec[Index(self)].levels; }
inline uint32_t Format(Obj *self, uint32_t *) { return uint32_t(gSpec[Index(self)].format); }
inline uint32_t PixelFormat(Obj *self, uint32_t *) { return P(&F(FormatFake(gSpec[Index(self)].format))); }
// Slot 6: Init(width, height, levels, format, scale, entries): one level of the size (the test's images never ask more).
inline uint32_t Init(Obj *self, uint32_t *a)
{
    ImageSpec &s = gSpec[Index(self)];
    s = ImageSpec();
    s.levels = a[2];
    s.format = int32_t(a[3]);
    s.w[0] = int32_t(a[0]);
    s.h[0] = int32_t(a[1]);
    s.pitch[0] = PitchFor(s.format, s.w[0], 0);
    const uint64_t rows = IsDxt(s.format) ? (uint64_t(uint32_t(s.h[0])) + 3) / 4 : uint64_t(uint32_t(s.h[0]));
    const uint64_t total = rows * uint64_t(uint32_t(s.pitch[0]));
    s.total = total > kBuf ? kBuf : uint32_t(total);
    return 1;
}

inline void SetImage(unsigned i)
{
    Obj &o = F(i);
    o.Set(6, "dddddd", 1, &Init);
    o.Set(8, "d", 0, &LevelPtr);
    o.Set(9, "d", 0, &LevelPtr);
    o.Set(26, "d", 0, &LevelW);
    o.Set(27, "d", 0, &LevelH);
    o.Set(28, "d", 0, &LevelPitch);
    o.Set(29, 0u, 0, &Total);
    o.Set(31, 0u, 0, &Levels);
    o.Set(32, 0u, 0, &Format);
    o.Set(33, 0u, 0, &PixelFormat);
}

struct BlocksDraw {
    uint32_t wide, high, count, decoded;
    uint32_t nBlocks, nPixels, nNewer, spare;
    uint32_t newerMode, seed;
};

// Builds the drawn block image at `where` (inside the side's allocation window).
inline Blocks *BuildBlocks(const BlocksDraw &d, void *where)
{
    Blocks *const b = ::new (where) Blocks;
    b->mBlocksWide = d.wide, b->mBlocksHigh = d.high, b->mBlockCount = d.count, b->mDecodedCount = d.decoded;
    std::mt19937 gen(d.seed);
    if (d.nBlocks + d.spare) b->mBlocks.reserve(d.nBlocks + d.spare);
    for (uint32_t i = 0; i < d.nBlocks; ++i) {
        nTSSG::Dxt1Block block;
        block.colour0 = uint16_t(gen()), block.colour1 = uint16_t(gen()), block.indices = gen();
        if (gen() % 5 == 0) block.colour1 = block.colour0;
        b->mBlocks.push_back(block);
    }
    if (d.nPixels + d.spare) b->mPixels.reserve(d.nPixels + d.spare);
    for (uint32_t i = 0; i < d.nPixels; ++i) {
        nTSSG::PixelBlock block;
        for (auto &px : block.pixels) px = gen();
        b->mPixels.push_back(block);
    }
    if (d.nNewer + d.spare) b->mNewer.reserve(d.nNewer + d.spare);
    for (uint32_t i = 0; i < d.nNewer; ++i) {
        uint32_t word = 0;
        switch (d.newerMode) {
        case 0: word = 0; break;
        case 1: word = 0xffffffffu; break;
        case 2: word = gen(); break;
        case 3: word = gen() & gen() & gen(); break;
        default: {
            const uint32_t lo = gen() % 32, n = gen() % 12;
            word = uint32_t((((uint64_t(1) << n) - 1) << lo) | (gen() % 2 ? gen() & gen() : 0));
            break;
        }
        }
        b->mNewer.push_back(word);
    }
    return b;
}

// ---- the allocation log (moved here from tests/sg_diffuse_composited_strategy.cpp by lane 261124r, which shares it) ----
// The image's operator new / deletes (0x824632, 0x824624, 0x82540f) and ours go to malloc / free for the log's lifetime;
// inside a side's window (Begin / End) every allocation's size and every delete's block (by its number in the window) are
// logged in order with the calls.
enum : uint32_t { evNew = 0x7c00, evDelete = 0x7c01 };
struct AllocLog {
    static constexpr int kMax = 256;
    static inline void *sBlocks[kMax];
    static inline int sCount = 0;
    static inline bool sRecording = false, sBusy = false;
    static inline DWORD sThread = 0;

    static bool Logging() { return sRecording && !sBusy && GetCurrentThreadId() == sThread; }
    static void *__cdecl New(size_t size)
    {
        void *const block = std::malloc(size ? size : 1);
        if (Logging()) {
            sBusy = true;
            if (sCount < kMax) sBlocks[sCount] = block;
            ++sCount;
            Ev(evNew), Ev(uint32_t(size));
            sBusy = false;
        }
        return block;
    }
    static void Free(void *block)
    {
        if (!block) return;
        if (Logging()) {
            sBusy = true;
            uint32_t which = 0xffff;
            for (int i = 0; i < sCount && i < kMax; ++i)
                if (sBlocks[i] == block) which = uint32_t(i);
            Ev(evDelete), Ev(which);
            sBusy = false;
        }
        std::free(block);
    }
    static void __cdecl Sized(void *block, size_t) { Free(block); }
    static void __cdecl Unsized(void *block) { Free(block); }

    shape::CodePatch imageNew{0x824632u, reinterpret_cast<const void *>(&New)};
    shape::CodePatch imageSized{0x824624u, reinterpret_cast<const void *>(&Sized)};
    shape::CodePatch imageUnsized{0x82540fu, reinterpret_cast<const void *>(&Unsized)};
    shape::CodePatch oursNew{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&New)};
    shape::CodePatch oursSized{reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&::operator delete)),
                               reinterpret_cast<const void *>(&Sized)};
    shape::CodePatch oursUnsized{reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete)),
                                 reinterpret_cast<const void *>(&Unsized)};

    AllocLog() { sThread = GetCurrentThreadId(); }
    ~AllocLog() { sRecording = false, sThread = 0; }
    AllocLog(const AllocLog &) = delete;
    AllocLog &operator=(const AllocLog &) = delete;
    static void Begin()
    {
        gEv.reserve(1 << 16);
        sCount = 0;
        sRecording = true;
    }
    static void End() { sRecording = false; }
};

template <class T> void DumpVector(Blob &out, const std::vector<T> &v)
{
    out.push_back(uint32_t(v.size()));
    out.push_back(uint32_t(v.capacity()));
    const auto *words = reinterpret_cast<const uint32_t *>(v.data());
    for (size_t i = 0; i < v.size() * sizeof(T) / 4; ++i) out.push_back(words[i]);
}
inline void DumpBlocks(Blob &out, const Blocks *b)
{
    out.push_back(0xb10c);
    out.push_back(b->mBlocksWide), out.push_back(b->mBlocksHigh), out.push_back(b->mBlockCount);
    out.push_back(b->mDecodedCount);
    DumpVector(out, b->mBlocks);
    DumpVector(out, b->mPixels);
    DumpVector(out, b->mNewer);
}
} // namespace diffcomp_test
