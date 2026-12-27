// Shared fixture of the AN-2b channel tests (lane 261117o): tests/anim_channels_data.cpp (cChannelData and the factory
// 0x9f0ca0) and tests/anim_channels_strategy.cpp (the channel strategies).
//   - operator new (the image's 0x824632, which its operator new[] 0x8252b1 jumps to, and ours) is logged and may fail
//     with bad_alloc at the chosen allocation, or for any size over 1 MB (an operator new[] size that saturated); each
//     block is registered as a range, so pointers into it compare by offset;
//   - deletes are recorded (shape::DeleteRecorder); the image's operator delete[] 0x6c4b50 is a jump to its operator
//     delete, and ours is routed to our operator delete, so they are recorded too;
//   - the fakes are svcfx fakes; a "face" fake's id word is a vbptr to its unknown fake (fwfx::VirtualBaseFace), as for
//     the channel types' cIChannelType faces and the data faces.
#pragma once

#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "sg_framework_factory_fakes.h"
#include "game/game.h"

#include <windows.h>

#include <cstring>
#include <new>
#include <optional>
#include <random>

namespace anfx {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Norm;
using svcfx::P;

template <typename T> void *Addr(T pmf)
{
    void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}

enum : uint32_t { evNew = 0xe1, evMalloc = 0xe2, evFace = 0xe3, evRecord = 0xe4, evThrow = 0xe5 };

// ---- operator new (the image's and ours) ----
inline DWORD gThread = 0;
inline bool gArmed = false;
inline shape::DeleteRecorder *gDeletes = nullptr;
inline int gFailAt = 0, gNews = 0;
inline void *gBlocks[16]; // (16 since lane 261124n: the choreography handlers' vectors)
inline unsigned gBlockCount = 0;

// Side blocks (lane 261120h): a side's blocks carved in order from one static buffer that every side's start empties, so
// both sides lay the same blocks at the same addresses. A block's address is part of what a dump compares wherever the
// record of a word depends on its value: a heap pointer that equals a drawn filler word on one side only was raw there
// and a record on the other (normwords::Permissive; EventKeyList_EraseFrom seed 464 and CubicPrepare_Prepare seeds 16
// and 131 in full-suite runs, 2026-11-20), and a written pointer that equals the image's own bytes at its position on
// one side only read as unchanged there (arfx::DumpBlock; AnimResourceConst_ReadImage seed 1781). With the same
// addresses on both sides each such coincidence happens on both or neither. A block's fresh bytes are kSideFill on both
// sides (what the heap left differed between the sides: an unwritten word compared as noise); with TS2_HEAP_FILL set
// (the harness's sweep) they are a byte that changes per block instead, so a dump of a word neither side wrote still
// shows up there. Each block is reported to the heap watcher as a heap block would be (so an end pointer still has its
// block's record) and is kept, never freed, until the next side's start (the delete recorder and EndSide leave it:
// SideRelease). A side that outgrows the buffer gets the heap's blocks, as before. The allocators (anfx's and evfx's
// NewStub, evfx's Malloc stand-in, arfx's NewStub) lay them while gSideBlocks is set: every Scope sets it (evfx's, anfx's, arfx's; lane 261121b: the channel tests free their blocks through FreeBlock and
// anim_res_build sizes them from the size NewStub recorded, so none needs heap blocks any more).
constexpr size_t kSideBytes = 32u << 20;
constexpr uint8_t kSideFill = 0xcd;
alignas(16) inline uint8_t gSideMem[kSideBytes];
inline size_t gSideUsed = 0;
inline bool gSideSweep = false;  // TS2_HEAP_FILL (read by the scopes: never inside a side)
inline bool gSideBlocks = false; // the fixtures' armed blocks are side blocks (above)
inline uint8_t gSideSweepByte = 0;
inline bool InSide(const void *p)
{
    return static_cast<const uint8_t *>(p) >= gSideMem && static_cast<const uint8_t *>(p) < gSideMem + kSideBytes;
}
// `bytes` from the buffer (16-byte aligned, 16 bytes clear of the previous block's end, as the heap's headers keep them),
// filled; null when the side outgrew it.
inline void *SideBlock(size_t bytes, bool zeroed)
{
    const size_t at = (gSideUsed + 15) & ~size_t(15);
    if (bytes > kSideBytes || at + bytes + 16 > kSideBytes) return nullptr;
    gSideUsed = at + bytes + 16;
    uint8_t *const p = gSideMem + at;
    std::memset(p, zeroed ? 0 : gSideSweep ? (gSideSweepByte = uint8_t(gSideSweepByte * 13 + 0x47)) : kSideFill, bytes);
    difftest::WatchedAllocation(p, bytes);
    return p;
}
// The delete recorder's and EndSide's free of a side block: the heap watcher hears of it, nothing is freed (true); false
// for any other block.
inline bool SideRelease(void *p)
{
    if (!InSide(p)) return false;
    difftest::WatchedFree(p);
    return true;
}
inline void FreeBlock(void *p)
{
    if (!SideRelease(p)) std::free(p);
}

inline void *__cdecl NewStub(size_t n)
{
    if (gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted()) {
        ++gNews;
        Ev(evNew), Ev(uint32_t(n));
        if (gNews == gFailAt || n > 0x100000) throw std::bad_alloc();
        void *p = gSideBlocks ? SideBlock(n ? n : 1, false) : nullptr;
        if (!p) p = std::malloc(n ? n : 1);
        if (!p || gBlockCount == std::size(gBlocks)) std::abort();
        svcfx::AddRange(p, n ? n : 1, 0x01000000u * (gBlockCount + 1));
        gBlocks[gBlockCount++] = p;
        return p;
    }
    // Unarmed: the test's own allocations (its output Blobs, std::vector bookkeeping), never the code under test's, so
    // never a watched heap block (difftest::UnwatchedMalloc: a word resolving into the output buffer is a coincidence).
    void *const p = difftest::UnwatchedMalloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
// Distinct code (the counter), so the linker cannot fold it with our operator delete[], whose patch jumps here.
inline volatile uint32_t gArrayDeletes = 0;
inline void __cdecl ArrayDeleteStub(void *p)
{
    gArrayDeletes = gArrayDeletes + 1;
    ::operator delete(p);
}

inline int BlockIndex(const void *p)
{
    for (unsigned i = 0; i < gBlockCount; ++i)
        if (gBlocks[i] == p) return int(i);
    return -1;
}

// The class pool globals of cChannelData (element size, block size, blocks, free list) and the type cells, saved and
// restored around a test (the harness leaves the image's data uninitialised).
constexpr uint32_t kSaved[] = {0x10632a8, 0x10632ac, 0x10632b0, 0x10632b4, 0x10f5b60, 0x10f5b64, 0x10f5b68, 0x10f5b6c,
                               0x10f5b98, 0x10f5b9c};

struct Scope {
    shape::CodePatch newImage{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch newOurs{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&NewStub)};
    shape::DeleteRecorder deletes; // the image's operator delete[] 0x6c4b50 is a jump to its 0x82540f, recorded here
    std::optional<shape::CodePatch> arrayDeleteOurs;
    uint32_t saved[std::size(kSaved)];
    Scope()
    {
        void *const ours = reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete[]));
        // When the linker folded delete[] into delete, the recorder's patch already covers it.
        if (ours != reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete)) &&
            ours != reinterpret_cast<void *>(&ArrayDeleteStub))
            arrayDeleteOurs.emplace(ours, reinterpret_cast<const void *>(&ArrayDeleteStub));
        gThread = GetCurrentThreadId();
        gDeletes = &deletes;
        deletes.Keep(&SideRelease);
        gSideSweep = std::getenv("TS2_HEAP_FILL") != nullptr;
        gSideBlocks = true; // (lane 261121b: the channel tests free through FreeBlock; see the note above)
        svcfx::gEv.reserve(1 << 12);
        svcfx::gRanges.reserve(64);
        for (size_t i = 0; i < std::size(kSaved); ++i) saved[i] = *GameAddress<uint32_t>(kSaved[i]);
    }
    ~Scope()
    {
        gArmed = false;
        gSideBlocks = false;
        for (size_t i = 0; i < std::size(kSaved); ++i) *GameAddress<uint32_t>(kSaved[i]) = saved[i];
    }
};

// Every side starts from the same bytes: what the side before laid (its blocks, the gaps between them) is cleared, not
// only forgotten (lane 261123m: a walk past a block's end read the other side's leftovers).
inline void ResetSideMem()
{
    std::memset(gSideMem, 0, gSideUsed);
    gSideUsed = 0;
}
inline void StartSide()
{
    svcfx::ResetAll();
    gNews = 0;
    gFailAt = 0;
    gBlockCount = 0;
    ResetSideMem();
}

// The deletes (block index, or 0xdead for another block, and size), the blocks' count; frees what nobody deleted.
inline void EndSide(Blob &b)
{
    gArmed = false;
    shape::DeleteRecorder &deletes = *gDeletes;
    b.push_back(uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        uint32_t record;
        const int index = BlockIndex(deletes.At(i).block);
        if (index >= 0) record = uint32_t(index);
        else if (!normwords::Pointer(P(deletes.At(i).block), svcfx::gRanges, record)) record = 0xdead;
        b.push_back(record), b.push_back(deletes.At(i).size);
    }
    b.push_back(gBlockCount);
    for (unsigned i = 0; i < gBlockCount; ++i)
        if (!deletes.Deleted(gBlocks[i])) FreeBlock(gBlocks[i]);
    deletes.End();
    deletes.Release();
}

// Runs the call with the allocator armed and the deletes recorded; 0 returned, 1 an int thrown, 2 bad_alloc.
inline int Ended(auto &&call)
{
    int how = 0;
    gDeletes->Begin();
    gArmed = true;
    try {
        call();
    } catch (int) {
        how = 1;
    } catch (const std::bad_alloc &) {
        how = 2;
    }
    gArmed = false;
    gDeletes->End();
    return how;
}

template <size_t N> struct Paths {
    const char *const (&names)[N];
    unsigned hits[N] = {};
    void Hit(size_t i) { ++hits[i]; }
    void Check(difftest::Context &ctx, const char *test, unsigned wanted = 40)
    {
        for (size_t i = 0; i < N; ++i)
            if (hits[i] < wanted) ctx.Fail("%s: path %s hit %u times (%u wanted)", test, names[i], hits[i], wanted);
    }
};

inline void Words(Blob &b, const void *p, size_t bytes)
{
    const uint32_t *const w = static_cast<const uint32_t *>(p);
    for (size_t i = 0; i < bytes / 4; ++i) b.push_back(w[i]);
}
inline uint32_t Bits(float f)
{
    uint32_t w;
    std::memcpy(&w, &f, 4);
    return w;
}
inline float Float(uint32_t w)
{
    float f;
    std::memcpy(&f, &w, 4);
    return f;
}
inline void Put(void *at, uint32_t w) { std::memcpy(at, &w, 4); }
inline void PutP(void *at, const void *p) { Put(at, P(p)); }

// The `fake`'s slot S answers the fake's value[S & 7]: for slots 1 and 2 (AddRef / Release by default), as a face's
// Count and ByteSize.
template <unsigned S> uint32_t Answer(svcfx::Obj *self, uint32_t *) { return self->value[S & 7]; }

// A float worth testing: ordinary, zero of either sign, denormal, huge, infinite or NaN.
inline float SomeFloat(std::mt19937 &rng)
{
    switch (rng() % 12) {
    case 0: return 0.0f;
    case 1: return -0.0f;
    case 2: return Float(0x00000001u + rng() % 0x7fffff);           // denormal
    case 3: return Float(0x7f800000u);                              // +inf
    case 4: return Float(0xff800000u);                              // -inf
    case 5: return Float(0x7fc00000u | (rng() & 0x3fffff));         // NaN
    case 6: return Float(0x7f000000u + rng() % 0x7fffff);           // huge
    case 7: return 1.0f;
    default: return (float(int32_t(rng() % 20001) - 10000)) / 1000.0f;
    }
}

} // namespace anfx
