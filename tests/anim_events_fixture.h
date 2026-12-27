#pragma once
// Shared fixture of the event keys' difftests (lane 261118k, row AN-3b): tests/anim_events_text.cpp (the "key=value"
// text helpers 0xaf46e0 / 0xaf4900), tests/anim_events_key.cpp (cEventKey, its pool, cEventKeyConst slots 6 and 14) and
// tests/anim_events_list.cpp (cEventKeyList).
//   - operator new (the image's 0x824632 and ours) and RZMemory::Malloc 0x1be3b0 (the pool's) are logged; operator new
//     fails with bad_alloc at the chosen allocation or for a size over 64 KB; each block is a registered range, so
//     pointers into it compare by offset; deletes are recorded (shape::DeleteRecorder);
//   - the fakes are this file's own: a scripted object (Fake) whose slots log their calls (pointer arguments as records),
//     answer the case's values or run a handler, and throw an int at the case's chosen call (AddRef and Release never);
//   - objects are laid out alike on both sides in static buffers, their vtables this file's copies of the image's (the
//     slots under test the image's entries on the original side and our bodies on ours), their vbptr the real table or
//     an alternate one leading to a fake.
// Pool globals of cEventKey (0x10632b8..c4) are saved and restored around a test.
#include "anim_channels_fixture.h" // anfx::Paths, Put, PutP, Bits, Float, Addr, SomeFloat
#include "game/vtable.h"
#include "rz/RZMemory.h"
#include "rz/cRZString.h"
#include "sg/AnimChannels.h"
#include "sg/EventKeyText.h"
#include "sg/cEventKey.h"
#include "sg/cEventKeyList.h"
#include "shape.h"
#include "vt_pairs.h"
#include "vtable_faces.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <utility>

namespace evfx {

using anfx::Addr;
using anfx::Bits;
using anfx::Float;
using anfx::Paths;
using anfx::Put;
using anfx::PutP;
using anfx::SomeFloat;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::P;
using normwords::Drawn;      // a laid filler word (tests/norm_words.h): Rec leaves it as it is on both sides
using normwords::DrawnBytes;

enum : uint32_t { evNew = 0xe1, evMalloc = 0xe2, evCall = 0xe6, evText = 0xe7, evThrow = 0xe8, evMutate = 0xe9 };

inline uint32_t Word(const void *p)
{
    uint32_t w;
    std::memcpy(&w, p, 4);
    return w;
}
inline void *Ptr(uint32_t w) { return reinterpret_cast<void *>(uintptr_t(w)); }

// A pointer's record (tests/norm_words.h: a registered block tag | offset, the stack, the image as it is); a drawn word
// (normwords::Drawn) and anything else as it is.
inline uint32_t Rec(uint32_t v, const std::source_location &where = std::source_location::current())
{
    return normwords::Permissive(v, svcfx::gRanges, where);
}

// ---- the allocators ----
inline DWORD gThread = 0;
inline bool gArmed = false;
inline shape::DeleteRecorder *gDeletes = nullptr;
inline int gFailAt = 0, gNews = 0;
constexpr unsigned kMaxBlocks = 512; // (96 until lane 261120k: anim_res_build's directed key lists of over 255 nodes)
inline void *gBlocks[kMaxBlocks];
inline unsigned gBlockCount = 0;
// Each block's size as the fixture asked the heap for it (what _msize answered for a heap block; a side block has no heap
// header to ask), recorded by the allocators beside gBlocks. Valid for indexes below gBlockCount.
inline size_t gBlockSize[kMaxBlocks];
inline size_t BlockSizeAt(unsigned index) { return gBlockSize[index]; }

// The side's blocks are side blocks (anfx::SideBlock, lane 261120h): both sides lay the same blocks at the same
// addresses, filled alike, so a value coincidence (a block pointer equal to a drawn word, a written pointer equal to the
// image's bytes) happens on both sides or neither.
using anfx::FreeBlock;
using anfx::SideBlock;
using anfx::SideRelease;
using anfx::gSideSweep;
using anfx::gSideUsed;

inline void *Block(size_t n, uint32_t ev)
{
    Ev(ev), Ev(uint32_t(n));
    void *p = anfx::gSideBlocks ? SideBlock(n ? n : 1, false) : nullptr;
    if (!p) p = std::malloc(n ? n : 1);
    if (!p || gBlockCount == kMaxBlocks) std::abort();
    svcfx::AddRange(p, n ? n : 1, 0x40000000u | gBlockCount << 16);
    gBlockSize[gBlockCount] = n ? n : 1;
    gBlocks[gBlockCount++] = p;
    return p;
}
inline bool Armed() { return gArmed && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted(); }
inline void *__cdecl NewStub(size_t n)
{
    if (Armed()) {
        ++gNews;
        if (gNews == gFailAt || n > 0x10000) {
            Ev(evThrow), Ev(uint32_t(n));
            throw std::bad_alloc();
        }
        return Block(n, evNew);
    }
    // Unarmed: the test's own allocations (its output Blobs, std::vector bookkeeping), never the code under test's, so
    // never a watched heap block (difftest::UnwatchedMalloc: a word resolving into the output buffer is a coincidence).
    void *const p = difftest::UnwatchedMalloc(n ? n : 1);
    if (!p) throw std::bad_alloc();
    return p;
}
// The pool's blocks (the Malloc stand-in never fails: the pool does not check).
inline void *__cdecl StandMalloc(uint32_t bytes)
{
    if (Armed()) return Block(bytes, evMalloc);
    return difftest::UnwatchedMalloc(bytes ? bytes : 1); // the test's own, as NewStub's
}

inline int BlockIndex(const void *p)
{
    for (unsigned i = 0; i < gBlockCount; ++i)
        if (gBlocks[i] == p) return int(i);
    return -1;
}

constexpr uint32_t kPoolGlobals[] = {0x10632b8, 0x10632bc, 0x10632c0, 0x10632c4};

struct Scope {
    shape::CodePatch newImage{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch newOurs{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&NewStub)};
    shape::DeleteRecorder deletes;
    shape::StandIn malloc{0x1be3b0, &RZMemory::Malloc, &StandMalloc};
    uint32_t saved[std::size(kPoolGlobals)];
    Scope()
    {
        gThread = GetCurrentThreadId();
        gDeletes = &deletes;
        deletes.Keep(&SideRelease);
        gSideSweep = std::getenv("TS2_HEAP_FILL") != nullptr;
        anfx::gSideBlocks = true;
        svcfx::gEv.reserve(1 << 14);
        svcfx::gRanges.reserve(160);
        for (size_t i = 0; i < std::size(kPoolGlobals); ++i) saved[i] = *GameAddress<uint32_t>(kPoolGlobals[i]);
    }
    ~Scope()
    {
        gArmed = false;
        anfx::gSideBlocks = false;
        for (size_t i = 0; i < std::size(kPoolGlobals); ++i) *GameAddress<uint32_t>(kPoolGlobals[i]) = saved[i];
    }
};

// ---- the fakes ----
constexpr unsigned kFakeSlots = 32, kFakes = 12;
struct Fake;
using Handler = uint32_t (*)(Fake *self, unsigned slot, const uint32_t *args);
struct Fake {
    void **vt;
    uint32_t id;
    int32_t refs;
    uint32_t word[6]; // free words for handlers
    void *table[kFakeSlots];
    Handler handler[kFakeSlots];
    uint32_t ret[kFakeSlots];
    // per argument: 'p' a pointer (logged as its record), 'd' data, 't' a C string's text, 'o' an out pointer (only
    // whether it is null: the callee writes through it, and the caller may pass a member's address or a local's)
    char kinds[kFakeSlots][4];
    bool noThrow[kFakeSlots];
    void Reset(uint32_t newId);
    template <size_t N> void Set(unsigned slot, const char (&argKinds)[N], uint32_t result = 0, Handler fn = nullptr);
    void SetFloat(unsigned slot, float result); // a slot of no arguments returning a float (x87)
};
inline Fake gFakes[kFakes];
inline uint32_t gCalls = 0, gThrowAt = 0; // the calls of fakes that may throw, and the one that throws (0: none)
inline void (*gMutate)() = nullptr;        // run after each fake call is logged (the case's changes)

// A C string's text: its length and bytes, packed.
inline void LogText(const char *s)
{
    if (!s) return Ev(evText), Ev(0xffffffffu);
    const size_t n = std::strlen(s);
    Ev(evText), Ev(uint32_t(n));
    for (size_t i = 0; i < n; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, s + i, n - i < 4 ? n - i : 4);
        Ev(w);
    }
}
template <class R = uint32_t, class... A> R Slot(const void *obj, unsigned i, A... a)
{
    using Fn = R(__fastcall *)(const void *, void *, A...);
    return (*reinterpret_cast<Fn const *const *>(obj))[i](obj, nullptr, a...);
}
// A cIGZString's text, through its own slots 7 (Strlen) and 5 (ToChar).
inline void LogString(const void *s)
{
    const uint32_t n = Slot(s, 7);
    const char *const text = Slot<const char *>(s, 5);
    Ev(evText + 0x100), Ev(n);
    LogText(text);
}

// Words logged (as records) by every fake call: what a callee sees of the object under test at that moment.
inline const void *gProbe[2] = {nullptr, nullptr};
// Lane 261123a: a probed word passed through this when set (a test of a real C++ class maps our compiler's table
// words to the image's, as its object dumps do).
inline uint32_t (*gProbeMap)(uint32_t) = nullptr;
// Lane 261123p: bit i set = probe i is a data word (a flag, a CRC, a count): logged as it is, not through Rec (a data
// word that happens to equal a live block's address on one side only would become a record there).
inline unsigned gProbeRaw = 0;
inline uint32_t Dispatch(Fake *self, unsigned slot, const uint32_t *a, unsigned n)
{
    Ev(evCall), Ev(self->id), Ev(slot);
    for (unsigned i = 0; i < 2; ++i)
        if (gProbe[i]) {
            const uint32_t w = gProbeMap ? gProbeMap(Word(gProbe[i])) : Word(gProbe[i]);
            Ev(gProbeRaw >> i & 1 ? w : Rec(w));
        }
    for (unsigned i = 0; i < n; ++i) {
        const char k = self->kinds[slot][i];
        if (k == 't') LogText(static_cast<const char *>(Ptr(a[i])));
        else if (k == 'o') Ev(a[i] != 0); // an out pointer: where it points (a member or a local) is the caller's own
        else Ev(k == 'p' ? Rec(a[i]) : a[i]);
    }
    if (!self->noThrow[slot] && ++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
    uint32_t r;
    if (self->handler[slot]) r = self->handler[slot](self, slot, a);
    else if (slot == 1) r = uint32_t(++self->refs);
    else if (slot == 2) r = uint32_t(--self->refs);
    else r = self->ret[slot];
    if (gMutate) gMutate();
    return r;
}
namespace detail {
template <unsigned S> struct Gen {
    static uint32_t __fastcall F0(Fake *s, void *) { return Dispatch(s, S, nullptr, 0); }
    static uint32_t __fastcall F1(Fake *s, void *, uint32_t a)
    {
        const uint32_t v[] = {a};
        return Dispatch(s, S, v, 1);
    }
    static uint32_t __fastcall F2(Fake *s, void *, uint32_t a, uint32_t b)
    {
        const uint32_t v[] = {a, b};
        return Dispatch(s, S, v, 2);
    }
    static uint32_t __fastcall F3(Fake *s, void *, uint32_t a, uint32_t b, uint32_t c)
    {
        const uint32_t v[] = {a, b, c};
        return Dispatch(s, S, v, 3);
    }
    static float __fastcall FF(Fake *s, void *) { return Float(Dispatch(s, S, nullptr, 0)); }
    static void __fastcall Unexpected(Fake *s, void *)
    {
        std::fprintf(stderr, "evfx: unexpected call of fake %#x slot %u\n", s->id, S);
        std::abort();
    }
};
inline void *gGen[kFakeSlots][6];
template <size_t... S> void FillAll(std::index_sequence<S...>)
{
    ((gGen[S][0] = reinterpret_cast<void *>(&Gen<S>::F0), gGen[S][1] = reinterpret_cast<void *>(&Gen<S>::F1),
      gGen[S][2] = reinterpret_cast<void *>(&Gen<S>::F2), gGen[S][3] = reinterpret_cast<void *>(&Gen<S>::F3),
      gGen[S][4] = reinterpret_cast<void *>(&Gen<S>::FF), gGen[S][5] = reinterpret_cast<void *>(&Gen<S>::Unexpected)),
     ...);
}
} // namespace detail

inline void Fake::Reset(uint32_t newId)
{
    if (!detail::gGen[0][0]) detail::FillAll(std::make_index_sequence<kFakeSlots>());
    vt = table;
    id = newId;
    refs = 1000;
    std::memset(word, 0, sizeof(word));
    for (unsigned i = 0; i < kFakeSlots; ++i)
        table[i] = detail::gGen[i][5], handler[i] = nullptr, ret[i] = 0, noThrow[i] = false;
    std::memset(kinds, 0, sizeof(kinds));
    Set(1, "");
    Set(2, "");
    noThrow[1] = noThrow[2] = true;
}
template <size_t N> void Fake::Set(unsigned slot, const char (&argKinds)[N], uint32_t result, Handler fn)
{
    static_assert(N - 1 <= 3, "at most 3 arguments");
    table[slot] = detail::gGen[slot][N - 1];
    ret[slot] = result;
    handler[slot] = fn;
    std::memset(kinds[slot], 0, 4);
    for (size_t i = 0; i + 1 < N; ++i) kinds[slot][i] = argKinds[i];
}
inline void Fake::SetFloat(unsigned slot, float result)
{
    table[slot] = detail::gGen[slot][4];
    ret[slot] = Bits(result);
    handler[slot] = nullptr;
}

// ---- the sides ----
// Static buffers both sides use at the same addresses: always mapped by offset.
alignas(16) inline uint8_t gObj[0x80];      // the object under test
alignas(16) inline uint8_t gSrc[0x80];      // a second object (a copy's source)
alignas(16) inline uint8_t gArea[0x400];    // pool elements, out words, the cIGZString out object
alignas(16) inline char gText[0x400];       // texts handed to the code under test
inline void *gVt[4][32];                    // vtable copies (the case fills them)
inline int32_t gVbt[4][4];                  // vbtables (the case fills them)

inline void StartSide()
{
    svcfx::ResetAll();
    gNews = 0, gFailAt = 0, gBlockCount = 0, gCalls = 0, gThrowAt = 0, gMutate = nullptr;
    gProbeRaw = 0;
    anfx::ResetSideMem();
    for (unsigned i = 0; i < kFakes; ++i) gFakes[i].Reset(0x300 + i);
    svcfx::AddRange(gFakes, sizeof(gFakes), 0x0b000000);
    svcfx::AddRange(gObj, sizeof(gObj), 0x0c000000);
    svcfx::AddRange(gSrc, sizeof(gSrc), 0x0d000000);
    svcfx::AddRange(gArea, sizeof(gArea), 0x0e000000);
    svcfx::AddRange(gText, sizeof(gText), 0x0f000000);
    svcfx::AddRange(gVt, sizeof(gVt), 0x10000000);
    svcfx::AddRange(gVbt, sizeof(gVbt), 0x11000000);
}

// The deletes (block index, or the record of another block, and size), the blocks' count; frees what nobody deleted.
inline void EndSide(Blob &b)
{
    gArmed = false;
    shape::DeleteRecorder &deletes = *gDeletes;
    // (past the record's capacity a delete frees at once, and the loop below would free its block again)
    if (deletes.Overflowed()) {
        std::fputs("EndSide: more deletes than shape::DeleteRecorder keeps\n", stderr);
        std::abort();
    }
    b.push_back(0xde1e7e00u | uint32_t(deletes.Count()));
    for (int i = 0; i < deletes.Count(); ++i) {
        const int index = BlockIndex(deletes.At(i).block);
        b.push_back(index >= 0 ? uint32_t(index) : 0x1000000u | Rec(P(deletes.At(i).block)));
        b.push_back(deletes.At(i).size);
    }
    b.push_back(gBlockCount);
    for (unsigned i = 0; i < gBlockCount; ++i)
        if (!deletes.Deleted(gBlocks[i])) FreeBlock(gBlocks[i]);
    deletes.End();
    deletes.Release();
}

// Runs the call with the allocators armed, the deletes recorded and the heap counted; pushes how it ended (0 returned,
// 1 an int thrown, 2 bad_alloc) and the heap blocks allocated minus freed (deleted blocks are kept by the recorder, so
// this counts every allocation the call made from the heap past the allocators: theirs are the side's blocks, each
// logged as an event).
// The output Blob gets its room before the allocators are armed: many calls push to `b` inside the lambda, and a Blob
// grown there was the call's allocation (a side block and an evNew event) and the delete of its old buffer (lane
// 261126ah: that buffer, the test's own and unwatched (NewStub), is logged raw in EndSide's deletes, so it would differ).
inline constexpr size_t kOutputRoom = 0x4000; // words: more than any call here pushes
inline int Ended(Blob &b, auto &&call)
{
    if (b.capacity() - b.size() < kOutputRoom) b.reserve((std::max)(b.capacity() * 2, b.size() + kOutputRoom));
    const uint32_t *const buffer = b.data();
    int how = 0;
    long long blocks;
    {
        difftest::AllocationCounter heap;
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
        heap.Stop();
        blocks = heap.Blocks();
    }
    if (b.data() != buffer) std::fputs("evfx::Ended: the output Blob grew inside the call (raise kOutputRoom)\n", stderr);
    b.push_back(uint32_t(how)), b.push_back(uint32_t(blocks));
    return how;
}

// Runs `build` with the allocators armed but nothing counted against the case (a layout's own blocks: registered,
// numbered alike on both sides).
inline void Building(auto &&build)
{
    gArmed = true;
    build();
    gArmed = false;
    gNews = 0;
}

inline void Events(Blob &b) { b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end()); }

// ---- texts ----
// Keys and values worth testing: empty, one character, 15 and 16 characters (the small buffer's edge), INT32 limits,
// signs, spaces, non-ASCII, the separators' own characters.
inline const char *const kKeys[] = {"a", "A", "ab", "key", "KEY", "Key2", "", "x y", "\xe9t\xe9", "longkeylongkey16",
                                    "k=", "=", "b;c", "t\xc9"};
inline const char *const kValues[] = {"", "1", "-2147483648", "2147483647", "+5", " 12 ", "abcdefghijklmno",
                                      "abcdefghijklmnop", "0123456789012345678901234567890123456789", "\xff\x80\x01",
                                      "a=b", "-0", "x"};
inline const char kSeps[] = {10, ';', 0, ',', '=', ' ', '\xe9', 'a'};

inline std::string DrawKey(std::mt19937 &rng) { return kKeys[rng() % std::size(kKeys)]; }
inline std::string DrawValue(std::mt19937 &rng) { return kValues[rng() % std::size(kValues)]; }
// A property list: segments "key=value", bare words and empty segments, joined by `sep`, perhaps starting or ending
// with it or with it doubled. With sep 0 the segments are NUL-separated (the text read past its first NUL).
inline std::string DrawList(std::mt19937 &rng, char sep)
{
    std::string s;
    const unsigned n = rng() % 6 == 0 ? 0 : 1 + rng() % 5;
    if (rng() % 5 == 0) s += sep;
    for (unsigned i = 0; i < n; ++i) {
        if (i) s += sep;
        switch (rng() % 8) {
        case 0: s += "flag"; break;
        case 1: break; // an empty segment (the separator doubled)
        case 2: s += DrawKey(rng); break;
        default: s += DrawKey(rng) + "=" + DrawValue(rng); break;
        }
    }
    if (rng() % 4 == 0) s += sep;
    if (sep) { // no segment may hold a NUL: cut at the first (a separator 0 is handled by the caller)
        const size_t z = s.find('\0');
        if (z != std::string::npos) s.resize(z);
    }
    return s;
}
// The text as the code reads it: the list, its NUL, then (sep != 0) a decoy segment after the NUL, and two NULs.
inline const char *PutText(char *at, size_t room, const std::string &s, char sep)
{
    std::string full = s;
    full += '\0';
    if (sep) full += std::string("a=decoy") + '\0';
    full += '\0';
    full += '\0';
    if (full.size() > room) std::abort();
    std::memcpy(at, full.data(), full.size());
    return at;
}

// ---- cEventKey and cEventKeyList layouts ----
constexpr uint32_t kKeyVbt = 0xe62df0, kKeyVt = 0xe62dac, kKeyFaceVt = 0xe62db4;
constexpr uint32_t kListVbt = 0xe62e8c, kListVt = 0xe62e44, kListFaceVt = 0xe62e54;
constexpr unsigned kKeyFaceSlots = 15, kListFaceSlots = 14;

} // namespace evfx

// ---- cEventKey's tables (lane 261123k, real C++ inheritance) ----
// Our compiler's vtables and vbtable, each recorded as the image's table of the same face: an object our constructor or
// destructor stamped compares with one the image's stamped, and a table at the wrong face does not.
#define EVFX_KEY_TABLES(X)                                                                                              \
    X(KeyVt, "??_7cEventKey@nGZSceneDBAnim@@6B01@@", 0xe62dac)                                                         \
    X(KeyFaceVt, "??_7cEventKey@nGZSceneDBAnim@@6BcIEventKey@1@@", 0xe62db4)                                           \
    X(KeyVbt, "??_8cEventKey@nGZSceneDBAnim@@7B@", 0xe62df0)
// cEventKeyList's and cEventChannel's (the same lane).
#define EVFX_LIST_TABLES(X)                                                                                             \
    X(ListVt, "??_7cEventKeyList@nGZSceneDBAnim@@6B01@@", 0xe62e44)                                                    \
    X(ListFaceVt, "??_7cEventKeyList@nGZSceneDBAnim@@6BcIEventKeyList@1@@", 0xe62e54)                                  \
    X(ListVbt, "??_8cEventKeyList@nGZSceneDBAnim@@7B@", 0xe62e8c)                                                      \
    X(ChanVt, "??_7cEventChannel@nGZSceneDBAnim@@6BcEventKeyList@1@@", 0xe62f18)                                       \
    X(ChanPersistVt, "??_7cEventChannel@nGZSceneDBAnim@@6BcIGZPersistSerializableReferent@@@", 0xe62f28)               \
    X(ChanFaceVt, "??_7cEventChannel@nGZSceneDBAnim@@6BcIEventChannel@1@@", 0xe62f48)                                  \
    X(ChanListVt, "??_7cEventChannel@nGZSceneDBAnim@@6BcIEventKeyList@1@@", 0xe62fa8)                                  \
    X(ChanVbt, "??_8cEventChannel@nGZSceneDBAnim@@7B@", 0xe62fe0)
VTFACES_TABLES(EVFX_KEY_TABLES);
VTFACES_TABLES(EVFX_LIST_TABLES);

namespace evfx {

// A word that is one of our compiler's event tables as the image's (else the word).
inline uint32_t EventVtWord(uint32_t w)
{
    return VTFACES_MAP(EVFX_KEY_TABLES, w, VTFACES_MAP(EVFX_LIST_TABLES, w, w));
}

inline void *ImageSlot(uint32_t vtable, unsigned slot) { return GameAddress<void *>(vtable)[slot]; }

// The vtable copy `t` of the image's `vtable` (`slots` entries), with our bodies in `ours` on our side.
struct Ours {
    unsigned slot;
    void *body;
};
inline void CopyVt(unsigned t, uint32_t vtable, unsigned slots, int side, std::initializer_list<Ours> ours)
{
    for (unsigned i = 0; i < 32; ++i) gVt[t][i] = i < slots ? ImageSlot(vtable, i) : nullptr;
    if (side)
        for (const Ours &o : ours) gVt[t][o.slot] = o.body;
}

// The table `t` of a real class of one vtable: the image's slots on the original side, our compiler's on ours.
template <class T> void ClassVt(unsigned t, uint32_t vtable, unsigned slots, int side)
{
    static const uint32_t faces[] = {0};
    void *const *const ours = shape::Ours<T>(faces).face[0];
    for (unsigned i = 0; i < 32; ++i) gVt[t][i] = i >= slots ? nullptr : side ? ours[i] : ImageSlot(vtable, i);
}

// The vbtable `t`: the real words of `vbtable`, word 1 shifted by `shift` (or, with `to`, leading from `self` + 4 to it).
inline void MakeVbt(unsigned t, uint32_t vbtable, int32_t shift, const uint8_t *self = nullptr, const void *to = nullptr)
{
    const int32_t *const real = GameAddress<int32_t>(vbtable);
    gVbt[t][0] = real[0], gVbt[t][1] = real[1] + shift, gVbt[t][2] = gVbt[t][3] = 0;
    if (to) gVbt[t][1] = int32_t(P(to) - P(self + 4));
}

// A name (cRZString) at `at`, built by our cRZString on both sides, armed (its block registered).
inline void BuildName(uint8_t *at, const char *text)
{
    Building([&] { reinterpret_cast<cRZString *>(at)->Construct(text); });
}

// A cEventKey at `self`: vtables gVt[0] (primary) and gVt[1] (face), vbptr gVbt[vbt], vtordisp 0, time, value and
// name drawn (the name a property list with the separator 10, or a plain text).
inline void LayKey(uint8_t *self, std::mt19937 &fill, unsigned vbt, const std::string &name)
{
    for (uint32_t i = 0; i < 0x80; i += 4) Put(self + i, Drawn(fill()));
    PutP(self, gVt[0]), PutP(self + 4, gVbt[vbt]);
    Put(self + 8, Drawn(fill() % 4 ? fill() % 5 : fill()));
    Put(self + 0xc, Drawn(Bits(SomeFloat(fill))));
    Put(self + 0x10, Drawn(fill() % 3 ? fill() % 200 - 100 : fill()));
    if (fill() % 6 == 0) Put(self + 0xc, Drawn(0x7f800001u | (fill() & 0x3ffffeu) | (fill() & 0x80000000u))); // a signalling NaN
    BuildName(self + 0x14, name.c_str());
    Put(self + 0x34, 0), PutP(self + 0x38, gVt[1]);
}
// The words of a key object (the name's buffer word as a pointer only when the name is long), its name's text.
// `face`: where the face's vtable is (another offset with a shifted vbtable).
inline void DumpKey(Blob &b, const uint8_t *self, uint32_t bytes = 0x3c, uint32_t face = 0x38, bool stale = false)
{
    const uint32_t cap = Word(self + 0x2c);
    for (uint32_t i = 0; i + 4 <= bytes; i += 4) {
        const bool pointer = i == 0 || i == 4 || i == 0x14 || i == face || (i == 0x18 && cap > 15);
        // After a destructor freed a long name, word 0x18 is the freed buffer's address with its low byte cleared (the
        // emptied text's NUL): only that byte compares.
        if (i == 0x18 && stale && cap <= 15) b.push_back(Word(self + i) & 0xff);
        else b.push_back(pointer ? Rec(EventVtWord(Word(self + i))) : Word(self + i));
    }
    const uint32_t size = Word(self + 0x28);
    if (cap > 15 && size <= cap && size < 0x10000 && Rec(Word(self + 0x18)) != Word(self + 0x18)) {
        const char *const text = static_cast<const char *>(Ptr(Word(self + 0x18)));
        for (uint32_t i = 0; i <= size; i += 4) {
            uint32_t w = 0;
            std::memcpy(&w, text + i, size + 1 - i < 4 ? size + 1 - i : 4);
            b.push_back(w);
        }
    }
}

// A cEventKeyList at `self`: vtables gVt[2] (primary) and gVt[3] (face), vbptr gVbt[vbt], vtordisp 0, refs drawn, its
// vector `count` keys (fakes from `keys`) with room for `room` more (null words when both are 0, or an empty block).
inline void LayList(uint8_t *self, std::mt19937 &fill, unsigned vbt, unsigned count, unsigned room,
                    Fake *const *keys, unsigned keyCount)
{
    for (uint32_t i = 0; i < 0x80; i += 4) Put(self + i, Drawn(fill()));
    PutP(self, gVt[2]), PutP(self + 4, gVbt[vbt]);
    Put(self + 8, Drawn(fill() % 4 ? fill() % 5 : fill()));
    Put(self + 0x18, 0), PutP(self + 0x1c, gVt[3]);
    uint8_t *const v = self + 0xc;
    if (count + room == 0 && fill() % 3) {
        Put(v, 0), Put(v + 4, 0), Put(v + 8, 0);
        return;
    }
    if (count + room == 0) room = 1;
    uint8_t *block = nullptr;
    Building([&] { block = static_cast<uint8_t *>(NewStub((count + room) * 4)); });
    for (unsigned i = 0; i < count + room; ++i)
        PutP(block + 4 * i, i < count ? static_cast<void *>(keys[fill() % keyCount]) : Ptr(Drawn(fill())));
    PutP(v, block), PutP(v + 4, block + 4 * count), PutP(v + 8, block + 4 * (count + room));
}
inline unsigned ListCount(const uint8_t *self) { return (Word(self + 0x10) - Word(self + 0xc)) / 4; }
// A list object's words (the vector's three as pointers) and the vector's items.
inline void DumpList(Blob &b, const uint8_t *self)
{
    for (uint32_t i = 0; i < 0x20; i += 4) {
        const bool pointer = i == 0 || i == 4 || i == 0xc || i == 0x10 || i == 0x14 || i == 0x1c;
        b.push_back(pointer ? Rec(EventVtWord(Word(self + i))) : Word(self + i));
    }
    const uint32_t first = Word(self + 0xc), last = Word(self + 0x10);
    if (first && last >= first && last - first < 0x1000 && Rec(first) != first)
        for (uint32_t p = first; p < last; p += 4) b.push_back(Rec(Word(Ptr(p))));
}
// The fakes' reference counts.
inline void DumpRefs(Blob &b)
{
    for (const Fake &f : gFakes) b.push_back(uint32_t(f.refs));
}

// The pool's globals (element size, block size, blocks, free list), as records.
inline void DumpPool(Blob &b)
{
    for (uint32_t g : kPoolGlobals) b.push_back(Rec(*GameAddress<uint32_t>(g)));
}
inline void SetPool(uint32_t element, uint32_t block, const void *blocks, const void *freeList)
{
    *GameAddress<uint32_t>(0x10632b8) = element;
    *GameAddress<uint32_t>(0x10632bc) = block;
    *GameAddress<uint32_t>(0x10632c0) = P(blocks);
    *GameAddress<uint32_t>(0x10632c4) = P(freeList);
}
// A free list of `n` elements of `size` bytes in gArea from `at` (in drawn order), or null.
inline void *MakeFreeList(std::mt19937 &fill, unsigned n, uint32_t size, uint32_t at = 0x200)
{
    if (!n) return nullptr;
    unsigned order[8];
    for (unsigned i = 0; i < n; ++i) order[i] = i;
    for (unsigned i = n; i > 1; --i) std::swap(order[i - 1], order[fill() % i]);
    for (unsigned i = 0; i < n; ++i)
        PutP(gArea + at + order[i] * size, i + 1 < n ? static_cast<void *>(gArea + at + order[i + 1] * size) : nullptr);
    return gArea + at + order[0] * size;
}

} // namespace evfx

// ---- cEventChannel and cEventChannelConstProxy layouts (lane 261118l, row AN-3c: tests/anim_events_channel.cpp and
// tests/anim_events_channel_life.cpp). Keys are fakes 4 to 11 (slot 11 the time, 12 the value, 14 GetProperty). ----
#include "sg/cEventChannel.h"
#include "sg/cEventChannelConstProxy.h"

#include <limits>

namespace evfx::chan {

using nGZSceneDBAnim::cEventChannel;
using nGZSceneDBAnim::cEventChannelConstProxy;
using nGZSceneDBAnim::cEventChannelAdapters;
using nGZSceneDBAnim::cEventKeyListAdapters;
using nGZSceneDBAnim::cEventKeyList;

constexpr uint32_t kChanVbt = 0xe62fe0, kChanVt = 0xe62f18, kPersistVt = 0xe62f28, kFaceVt = 0xe62f48,
                   kChanListVt = 0xe62fa8, kProxyVt = 0xe67f50;
constexpr unsigned kFirstKey = 4, kKeyFakes = 8;

inline Fake *KeyFake(unsigned i) { return &gFakes[kFirstKey + i % kKeyFakes]; }

// Our side's key list face slot 8: the image's thunk there (0x9e23b0) moves `this` from the list face to the channel
// face (vtordisp 0 here), into AddKey.
inline uint32_t __fastcall OursListAddKey(uint8_t *face, void *, void *key)
{
    return cEventChannelAdapters::AddKey(face - 8, nullptr, static_cast<cIGZUnknown *>(key));
}

// gVt[0] primary, [1] persist face, [2] channel face, [3] key list face (copies of the image's).
inline void ChannelTables(int side)
{
    using A = cEventChannelAdapters;
    using L = cEventKeyListAdapters;
    const auto at = [](auto fn) { return reinterpret_cast<void *>(fn); };
    CopyVt(0, kChanVt, 3, side, {{0, at(&A::DeletingDestructor)}, {1, at(&L::Append)}, {2, at(&L::Insert)}});
    CopyVt(1, kPersistVt, 7, side,
           {{0, at(&A::QueryInterface)}, {3, at(&A::Read)}, {4, at(&A::GetTypeInfo)}, {5, at(&A::Write)},
            {6, at(&A::OwnerRoot)}});
    CopyVt(2, kFaceVt, 23, side,
           {{8, at(&A::AddKey)}, {14, at(&A::PersistFace)}, {15, at(&A::PersistFace)}, {18, at(&A::FirstAfter)},
            {19, at(&A::FirstAtOrAfter)}, {20, at(&A::FindValue)}, {21, at(&A::FindValueText)},
            {22, at(&A::FindValueNumber)}});
    CopyVt(3, kChanListVt, 14, side, {{8, reinterpret_cast<void *>(&OursListAddKey)}});
}
// The vbtable `t`: the channel's words, 1 to 3 shifted.
inline void ChanVbt(unsigned t, int32_t s1 = 0, int32_t s2 = 0, int32_t s3 = 0)
{
    const int32_t *const real = GameAddress<int32_t>(kChanVbt);
    gVbt[t][0] = real[0], gVbt[t][1] = real[1] + s1, gVbt[t][2] = real[2] + s2, gVbt[t][3] = real[3] + s3;
}

// The channel at `self`: words drawn, the tables at the faces gVbt[vbt] gives (vtordisps 0), no owner, no keys.
// The channel's drawn filler words as laid: DumpChannel compares a word still as drawn raw (a drawn word can land on
// a live address on one side only), a changed one through Rec.
inline const uint8_t *gChannelLaidAt = nullptr;
inline uint32_t gChannelLaid[0x20];
inline void LayChannel(uint8_t *self, std::mt19937 &fill, unsigned vbt)
{
    gChannelLaidAt = self;
    for (uint32_t i = 0; i < 0x80; i += 4) Put(self + i, gChannelLaid[i / 4] = Drawn(fill()));
    PutP(self, gVt[0]), PutP(self + 4, gVbt[vbt]);
    Put(self + 8, Drawn(fill() % 4 ? fill() % 5 : fill()));
    Put(self + 0xc, 0), Put(self + 0x10, 0), Put(self + 0x14, 0), Put(self + 0x18, 0);
    const int32_t *const vb = gVbt[vbt];
    for (unsigned w = 1; w <= 3; ++w) Put(self + vb[w], 0), PutP(self + 4 + vb[w], gVt[w == 1 ? 3 : w - 1]);
}
// The key vector in a heap block: `count` keys and `room` spare (null words or an empty block when both are 0).
inline void HeapKeys(uint8_t *self, std::mt19937 &fill, unsigned count, unsigned room)
{
    uint8_t *const v = self + 0xc;
    if (count + room == 0 && fill() % 3) return;
    if (count + room == 0) room = 1;
    uint8_t *block = nullptr;
    Building([&] { block = static_cast<uint8_t *>(NewStub((count + room) * 4)); });
    for (unsigned i = 0; i < count + room; ++i)
        PutP(block + 4 * i, i < count ? static_cast<void *>(KeyFake(fill())) : Ptr(Drawn(fill())));
    PutP(v, block), PutP(v + 4, block + 4 * count), PutP(v + 8, block + 4 * (count + room));
}
// The key vector in gArea, three keys before it (what a negative index reads).
inline void AreaKeys(uint8_t *self, std::mt19937 &fill, unsigned count)
{
    uint8_t *const at = gArea + 0x40;
    for (unsigned i = 0; i < 3 + count; ++i) PutP(at + 4 * i, KeyFake(fill()));
    PutP(self + 0xc, at + 12), PutP(self + 0x10, at + 12 + 4 * count), PutP(self + 0x14, at + 12 + 4 * count);
}
inline void DumpChannel(Blob &b, const uint8_t *self)
{
    for (uint32_t i = 0; i < 0x80; i += 4) {
        const uint32_t w = Word(self + i);
        b.push_back(self == gChannelLaidAt && w == gChannelLaid[i / 4] ? w : Rec(EventVtWord(w)));
    }
    DumpList(b, self);
    DumpRefs(b);
}
inline void DrawShape(std::mt19937 &rng, unsigned &count, unsigned &room)
{
    switch (rng() % 5) {
    case 0: count = 0, room = rng() % 2 ? 0 : 1 + rng() % 3; break;
    case 1: count = 1, room = rng() % 3; break;
    case 2: count = 2 + rng() % 7, room = 0; break;
    default: count = 2 + rng() % 12, room = rng() % 4; break;
    }
}

// ---- the keys' answers ----
inline const float kTimes[] = {0.f, 0.5f, 1.f, 1.f, 2.f, -1.f, 3.25f, -0.f, std::numeric_limits<float>::quiet_NaN(),
                               std::numeric_limits<float>::infinity()};
inline const char *const kProps[] = {"", "1", "-2147483648", "2147483647", "+5", " 12 ", "abc", "ABC", "aBc", "x",
                                     "abcdefghijklmno", "abcdefghijklmnop", "ABCDEFGHIJKLMNOP", "0", "-0", "12abc",
                                     "2147483648", "0123456789012345678901234567890123456789"};
inline const int32_t kNumbers[] = {0, 1, 12, 5, INT32_MIN, INT32_MAX, -1, 2147483647};

// GetProperty (key, out): logs the out string as it comes, then (word 1) sets it to the key's text.
inline uint32_t GetProp(Fake *self, unsigned, const uint32_t *a)
{
    cRZString *const out = static_cast<cRZString *>(Ptr(a[1]));
    LogString(out);
    if (self->word[1]) out->FromChar(kProps[self->word[0]]);
    return self->word[2];
}
struct KeyDraw {
    float time[kKeyFakes];
    uint32_t value[kKeyFakes], prop[kKeyFakes], has[kKeyFakes], ret[kKeyFakes];
    void Draw(std::mt19937 &rng)
    {
        for (unsigned i = 0; i < kKeyFakes; ++i) {
            time[i] = rng() % 6 ? kTimes[rng() % std::size(kTimes)] : SomeFloat(rng);
            value[i] = Drawn(rng() % 6 ? rng() % 3 : rng());
            prop[i] = rng() % std::size(kProps), has[i] = rng() % 5 != 0, ret[i] = Drawn(rng());
            Drawn(Bits(time[i]));
        }
    }
    void Set() const
    {
        for (unsigned i = 0; i < kKeyFakes; ++i) {
            Fake &f = *KeyFake(i);
            f.SetFloat(11, time[i]);
            f.Set(12, "", value[i]);
            f.Set(14, "tp", 0, &GetProp);
            f.word[0] = prop[i], f.word[1] = has[i], f.word[2] = ret[i];
        }
    }
};

// ---- the proxy's layout: the owner gSrc, its header gArea + 0x80, its 14-byte records from gArea + 0x100 ----
inline void ProxyTables(int side)
{
    ClassVt<cEventChannelConstProxy>(0, kProxyVt, 24, side);
}
inline uint8_t *RecBase() { return gArea + 0x100 + 3 * 14; } // record 0 (three before it)
inline uint8_t gRecFake[24];
inline Fake *RecFake(const void *r) { return KeyFake(gRecFake[(int32_t(P(r)) - int32_t(P(RecBase()))) / 14 + 3]); }
// A record's slots 11, 12 and 14: the fake its index maps to answers.
inline float __fastcall RecTime(void *r, void *) { return Slot<float>(RecFake(r), 11); }
inline uint32_t __fastcall RecValue(void *r, void *) { return Slot(RecFake(r), 12); }
inline uint32_t __fastcall RecProp(void *r, void *, const char *key, void *out) { return Slot(RecFake(r), 14, key, out); }
inline void *gRecVt[16];
inline void LayProxy(std::mt19937 &fill, unsigned count)
{
    gRecVt[11] = reinterpret_cast<void *>(&RecTime), gRecVt[12] = reinterpret_cast<void *>(&RecValue);
    gRecVt[14] = reinterpret_cast<void *>(&RecProp);
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gSrc + i, Drawn(fill()));
    PutP(gObj, gVt[0]), PutP(gObj + 4, gSrc);
    PutP(gSrc + 0x44, gArea + 0x80), PutP(gSrc + 0x4c, RecBase());
    Put(gArea + 0x80, Drawn(fill())), Put(gArea + 0x84, Drawn((fill() & 0xffff0000u) | count));
    for (unsigned i = 0; i < 3 + count; ++i) {
        uint8_t *const r = gArea + 0x100 + 14 * i;
        for (unsigned j = 4; j < 14; ++j) r[j] = uint8_t(fill());
        PutP(r, gRecVt);
        gRecFake[i] = uint8_t(fill() % kKeyFakes);
    }
    // The records' drawn bytes (their vtable words too: a static), at every byte offset (a 14-byte record's fields are
    // read at any alignment).
    for (unsigned k = 0; k < 4; ++k) DrawnBytes(gArea + 0x100 + k, 14 * (3 + count) - k);
}

// The case's change after a key's call: one key fewer (the channel's vector end, or the proxy's count).
inline std::mt19937 gMut;
inline uint32_t gMutRate = 0;
inline bool gProxyCase = false;
inline void Shorten()
{
    if (!gMutRate || gMut() % gMutRate) return;
    Ev(evMutate);
    if (gProxyCase) {
        uint16_t c;
        std::memcpy(&c, gArea + 0x84, 2);
        if (c) --c;
        std::memcpy(gArea + 0x84, &c, 2);
    } else if (ListCount(gObj)) Put(gObj + 0x10, Word(gObj + 0x10) - 4);
}

} // namespace evfx::chan

// ---- cAnimTarget layouts (lane 261118m, row AN-3d: tests/anim_events_target.cpp, anim_events_target_items.cpp and
// anim_events_target_find.cpp). The target at gObj (a second one, the decoy, at gSrc), its vtables gTvt (37 face
// slots: the image's table, or on our side our class's own (shape::Ours)), channels fakes 2 to 5, IK chains fakes 6 to 9, the owner's
// face fake 10, the "self" fake 11 (where a moved vbtable leads the face's calls of its own slots). ----
#include "sg/cAnimTarget.h"
#include "shape.h"
#include "vt_pairs.h"

namespace evfx::target {

using nGZSceneDBAnim::cAnimTarget;

constexpr uint32_t kTargetVbt = 0xe65cd4, kTargetVt = 0xe65c38, kTargetFaceVt = 0xe65c40, kTargetIfaceVt = 0xe65ba0;
constexpr uint32_t kIidChannel = 0xfb01a840, kIidChain = 0x1d55b138;
constexpr unsigned kFaceSlots = 37, kFirstChannel = 2, kChannels = 4, kFirstChain = 6, kChains = 4, kOwnerFake = 10,
                   kSelfFake = 11;

inline Fake *ChannelFake(unsigned i) { return &gFakes[kFirstChannel + i % kChannels]; }
inline Fake *ChainFake(unsigned i) { return &gFakes[kFirstChain + i % kChains]; }

// A fake's vtable with slots past 31: its own 32, then each high slot answered by one of its low ones (logged as that).
inline void *gExtVt[kFakes][52];
inline void Extend(Fake &f, std::initializer_list<std::pair<unsigned, unsigned>> high)
{
    void **const t = gExtVt[&f - gFakes];
    for (unsigned i = 0; i < 52; ++i) t[i] = i < kFakeSlots ? f.table[i] : detail::gGen[0][5];
    for (const auto &h : high) t[h.first] = f.table[h.second];
    f.vt = t;
}
// The chains' high slots: 35 as 27, 48 as 28, 49 as 29, 50 as 30. The self fake's 36 as 4.
inline void ExtendChains()
{
    for (unsigned i = 0; i < kChains; ++i) Extend(*ChainFake(i), {{35, 27}, {48, 28}, {49, 29}, {50, 30}});
}

// gTvt[0] the primary (slot 0), gTvt[1] the face; gTvt[2] a primary whose slot 0 only logs. Copies, so a case may
// lay them where it wants; our side's are our class's tables (primary at +0, face at +0x50).
inline void *gTvt[3][40];
inline void __fastcall LoggedPrimary0(void *self, void *, uint32_t flags)
{
    Ev(evCall), Ev(0x777), Ev(Rec(P(self))), Ev(flags);
}
inline const shape::OurTables<2> &OurTarget() { return shape::Ours<cAnimTarget>({0, 0x50}); }
inline void TargetTables(int side)
{
    for (unsigned i = 0; i < 40; ++i) gTvt[0][i] = gTvt[1][i] = gTvt[2][i] = nullptr;
    gTvt[0][0] = side ? OurTarget().face[0][0] : ImageSlot(kTargetVt, 0);
    gTvt[2][0] = reinterpret_cast<void *>(&LoggedPrimary0);
    for (unsigned i = 0; i < kFaceSlots; ++i) gTvt[1][i] = side ? OurTarget().face[1][i] : ImageSlot(kTargetFaceVt, i);
}
// A word our side stores, our tables read as the image's (primary 0xe65c38, face 0xe65c40, vbtable 0xe65cd4: pairs in
// tests/vt_pairs.cpp); any other word, and the original side's, as is.
inline uint32_t TargetWord(int side, uint32_t w) { return side ? vtpair::ToGame(w) : w; }
template <class Fn> Fn FaceSlot(unsigned slot) { return reinterpret_cast<Fn>(gTvt[1][slot]); }

// StartSide, the tables' ranges registered too.
inline void StartTarget(int side)
{
    StartSide();
    TargetTables(side);
    svcfx::AddRange(gTvt, sizeof(gTvt), 0x12000000);
    svcfx::AddRange(gExtVt, sizeof(gExtVt), 0x13000000);
}

// Names worth comparing: empty, one character, case variants, 15, 16 and 17 characters, non-ASCII. Each at gText +
// 32 * i (both sides alike).
inline const char *const kNames[] = {"", "a", "A", "b", "hand_l", "HAND_L", "Hand_L", "hand_r", "abcdefghijklmno",
                                     "ABCDEFGHIJKLMNO", "abcdefghijklmnop", "ABCDEFGHIJKLMNOP", "abcdefghijklmnopq",
                                     "\xe9t\xe9", "\xc9t\xc9", "hand_l ", "hand", "[\\]^_`", "{|}~\x7f@"};
inline const char *NameAt(unsigned i)
{
    char *const at = gText + 32 * (i % std::size(kNames));
    std::strcpy(at, kNames[i % std::size(kNames)]);
    return at;
}

// A vector at `v` (three words): `count` items (fakes `pick` gives) and `room` spare, in a heap block; null words when
// both are 0 (or, drawn, an empty block).
inline void LayItems(uint8_t *v, std::mt19937 &fill, unsigned count, unsigned room, Fake *(*pick)(unsigned))
{
    Put(v, 0), Put(v + 4, 0), Put(v + 8, 0);
    if (count + room == 0 && fill() % 3) return;
    if (count + room == 0) room = 1;
    uint8_t *block = nullptr;
    Building([&] { block = static_cast<uint8_t *>(NewStub((count + room) * 4)); });
    for (unsigned i = 0; i < count + room; ++i) PutP(block + 4 * i, i < count ? static_cast<void *>(pick(fill())) : Ptr(Drawn(fill())));
    PutP(v, block), PutP(v + 4, block + 4 * count), PutP(v + 8, block + 4 * (count + room));
}
inline unsigned ItemCount(const uint8_t *v) { return (Word(v + 4) - Word(v)) / 4; }
inline void *ItemAt(const uint8_t *v, unsigned i) { return Ptr(Word(static_cast<const uint8_t *>(Ptr(Word(v))) + 4 * i)); }

// The target at `self`: words drawn, primary gTvt[primary], vbptr `vbt` (null: the real table), refs drawn, no owner,
// the name `name`, the kind drawn, channels and chains as drawn by the caller (LayItems), vtordisp 0, the face gTvt[1].
inline void LayTarget(uint8_t *self, std::mt19937 &fill, const void *vbt, const char *name, unsigned primary = 0)
{
    for (uint32_t i = 0; i < 0x80; i += 4) Put(self + i, Drawn(fill()));
    PutP(self, gTvt[primary]), PutP(self + 4, vbt ? vbt : GameAddress<void>(kTargetVbt));
    Put(self + 8, Drawn(fill() % 4 ? fill() % 5 : fill()));
    Put(self + 0xc, 0);
    BuildName(self + 0x10, name);
    Put(self + 0x30, Drawn(fill() % 3 ? fill() % 8 : fill()));
    Put(self + 0x34, 0), Put(self + 0x38, 0), Put(self + 0x3c, 0);
    Put(self + 0x40, 0), Put(self + 0x44, 0), Put(self + 0x48, 0);
    Put(self + 0x4c, 0), PutP(self + 0x50, gTvt[1]);
}
inline void DrawShape(std::mt19937 &rng, unsigned &count, unsigned &room) { chan::DrawShape(rng, count, room); }

// The vbtable gVbt[t]: word 1 leading from gObj + 4 to `to` (the decoy target's face, or the self fake).
inline const void *LeadTo(unsigned t, const void *to)
{
    MakeVbt(t, kTargetVbt, 0, gObj, to);
    return gVbt[t];
}

// A name (cRZString) at `at`: its words (the buffer word a pointer only when long) and, long, its text.
inline void DumpName(Blob &b, const uint8_t *at)
{
    const uint32_t size = Word(at + 0x14), cap = Word(at + 0x18);
    for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(i == 0 || (i == 4 && cap > 15) ? Rec(Word(at + i)) : Word(at + i));
    const char *const text = cap > 15 ? static_cast<const char *>(Ptr(Word(at + 4))) : reinterpret_cast<const char *>(at + 4);
    b.push_back(0x7e57);
    if (cap <= 15 || Rec(Word(at + 4)) != Word(at + 4))
        for (uint32_t i = 0; size <= cap && size < 0x1000 && i <= size; i += 4) {
            uint32_t w = 0;
            std::memcpy(&w, text + i, size + 1 - i < 4 ? size + 1 - i : 4);
            b.push_back(w);
        }
}
inline void DumpItems(Blob &b, const uint8_t *v)
{
    const uint32_t first = Word(v), last = Word(v + 4);
    b.push_back(0x17e5);
    if (first && last >= first && last - first < 0x1000 && Rec(first) != first)
        for (uint32_t p = first; p < last; p += 4) b.push_back(Rec(Word(Ptr(p))));
}
// The target's words (as records), its name, its items and the fakes' reference counts.
inline void DumpTarget(Blob &b, const uint8_t *self)
{
    for (uint32_t i = 0; i < 0x54; i += 4)
        if (i < 0x10 || i >= 0x30) b.push_back(Rec(Word(self + i)));
    DumpName(b, self + 0x10);
    DumpItems(b, self + 0x34);
    DumpItems(b, self + 0x40);
    DumpRefs(b);
}

// The self fake's answers: its slot 31 (channel count) and 36 (as 4, the chain count) the case's, its slots 12/13 and
// 20/21 (GetChannel, GetIKChain) the item gPick gives for the index.
inline uint8_t gPick[16];
inline uint32_t SelfChannel(Fake *, unsigned, const uint32_t *a) { return P(ChannelFake(gPick[a[0] % 16])); }
inline uint32_t SelfChain(Fake *, unsigned, const uint32_t *a) { return P(ChainFake(gPick[(a[0] + 7) % 16])); }
inline void SetSelf(uint32_t channels, uint32_t chains)
{
    Fake &self = gFakes[kSelfFake];
    self.Set(12, "d", 0, &SelfChannel), self.Set(13, "d", 0, &SelfChannel);
    self.Set(20, "d", 0, &SelfChain), self.Set(21, "d", 0, &SelfChain);
    self.Set(31, "", channels), self.Set(4, "", chains);
    self.Set(28, "", 0x5eed);
    Extend(self, {{36, 4}});
}
inline void DrawPick(std::mt19937 &rng)
{
    for (uint8_t &p : gPick) p = uint8_t(rng());
}

// Where the face's calls of its own slots go (the vbtable at face - 0x4c): the target itself (the real table), the
// decoy target at gSrc (its own channels and chains), or the self fake. Lay the mode before the target.
enum : unsigned { kReal, kDecoy, kSelf };
inline const void *LayMode(unsigned mode, std::mt19937 &fill)
{
    if (mode == kSelf) return LeadTo(1, &gFakes[kSelfFake]);
    if (mode != kDecoy) return nullptr;
    LayTarget(gSrc, fill, nullptr, NameAt(fill()));
    unsigned count, room;
    DrawShape(fill, count, room);
    LayItems(gSrc + 0x34, fill, count, room, &ChannelFake);
    DrawShape(fill, count, room);
    LayItems(gSrc + 0x40, fill, count, room, &ChainFake);
    return LeadTo(0, gSrc + 0x50);
}
inline void DumpAll(Blob &b, unsigned mode)
{
    DumpTarget(b, gObj);
    if (mode == kDecoy) DumpTarget(b, gSrc);
}

// The case's change after a fake's call (gMutate): an item of either vector replaced by another fake (uncounted), or
// the channels' last dropped, or a pick redrawn.
inline std::mt19937 gMut;
inline uint32_t gMutRate = 0;
inline void Mutate()
{
    if (!gMutRate || gMut() % gMutRate) return;
    Ev(evMutate);
    switch (gMut() % 4) {
    case 0:
        if (ItemCount(gObj + 0x34)) PutP(static_cast<uint8_t *>(Ptr(Word(gObj + 0x34))) + 4 * (gMut() % ItemCount(gObj + 0x34)), ChannelFake(gMut()));
        break;
    case 1:
        if (ItemCount(gObj + 0x40)) PutP(static_cast<uint8_t *>(Ptr(Word(gObj + 0x40))) + 4 * (gMut() % ItemCount(gObj + 0x40)), ChainFake(gMut()));
        break;
    case 2:
        if (ItemCount(gObj + 0x34)) Put(gObj + 0x38, Word(gObj + 0x38) - 4);
        if (ItemCount(gObj + 0x40) && gMut() % 2) Put(gObj + 0x44, Word(gObj + 0x44) - 4);
        break;
    default: gPick[gMut() % 16] = uint8_t(gMut()); break;
    }
}

} // namespace evfx::target

// ---- cAnimTargetConstProxy layouts (lane 261118m, row AN-3d: tests/anim_events_tproxy.cpp and
// anim_events_tproxy_find.cpp). The proxy at gObj (0x1c bytes), its owner gSrc (vbptr at +0x1c to gVbt[2], leading to the
// owner's face fake 10). Its vtables gPvt: [0] the image's 37 slots (our class's table on our side), [1] the same
// with its own slots 12, 13, 20, 21, 31 and 36 led to the target's self fake (the kSelf mode: the items are fakes). Its
// channel records (in-place objects, stride 0x3c, or 0x18 with the flag) and chain records (0x46) in gRecs: each
// record's vtable logs the record, then the channel or chain fake its index maps to (gRecMap) answers: a channel's 16,
// 19 and 21; a chain's 26, and 35, 48, 49, 50 as its 27 to 30 (the target's chain fakes alike). ----
#include "sg/cAnimTargetConstProxy.h"
#include "shape.h"
#include "vt_pairs.h"

namespace evfx::tproxy {

using nGZSceneDBAnim::cAnimTargetConstProxy;
using target::ChainFake;
using target::ChannelFake;
using target::kOwnerFake;
using target::kSelfFake;

constexpr uint32_t kProxyVt = 0xe68444;
constexpr unsigned kProxySlots = 37, kRecords = 24;
constexpr uint32_t kChanAt = 0x40, kChainAt = 0x800, kChainStride = 0x46;
enum : unsigned { kReal, kSelf };

alignas(16) inline uint8_t gRecs[0x1000];
inline uint32_t gChanStride = 0x3c;
inline uint8_t gRecMap[2][kRecords];
inline void *gRecVt[2][52];
inline void *gPvt[2][40];

inline unsigned RecIndex(const void *r, uint32_t at, uint32_t stride)
{
    return unsigned((int32_t(P(r)) - int32_t(P(gRecs + at))) / int32_t(stride)) % kRecords;
}
inline Fake *ChannelOf(const void *r)
{
    Ev(0x5ec0), Ev(Rec(P(r)));
    return ChannelFake(gRecMap[0][RecIndex(r, kChanAt, gChanStride)]);
}
inline Fake *ChainOf(const void *r)
{
    Ev(0x5ec1), Ev(Rec(P(r)));
    return ChainFake(gRecMap[1][RecIndex(r, kChainAt, kChainStride)]);
}
inline uint32_t __fastcall RecChannel16(void *r, void *) { return Slot(ChannelOf(r), 16); }
inline uint32_t __fastcall RecChannel19(void *r, void *) { return Slot(ChannelOf(r), 19); }
inline uint32_t __fastcall RecChannel21(void *r, void *) { return Slot(ChannelOf(r), 21); }
inline uint32_t __fastcall RecChain26(void *r, void *) { return Slot(ChainOf(r), 26); }
inline uint32_t __fastcall RecChain35(void *r, void *) { return Slot(ChainOf(r), 27); }
inline uint32_t __fastcall RecChain48(void *r, void *, uint32_t a, uint32_t b) { return Slot(ChainOf(r), 28, a, b); }
inline uint32_t __fastcall RecChain49(void *r, void *, uint32_t a) { return Slot(ChainOf(r), 29, a); }
inline uint32_t __fastcall RecChain50(void *r, void *, uint32_t a) { return Slot(ChainOf(r), 30, a); }

// The proxy's own slots in the kSelf mode: the self fake's (logged there).
inline uint32_t __fastcall SelfGet12(void *, void *, uint32_t i) { return Slot(&gFakes[kSelfFake], 12, i); }
inline uint32_t __fastcall SelfGet13(void *, void *, uint32_t i) { return Slot(&gFakes[kSelfFake], 13, i); }
inline uint32_t __fastcall SelfGet20(void *, void *, uint32_t i) { return Slot(&gFakes[kSelfFake], 20, i); }
inline uint32_t __fastcall SelfGet21(void *, void *, uint32_t i) { return Slot(&gFakes[kSelfFake], 21, i); }
inline uint32_t __fastcall SelfCount31(void *, void *) { return Slot(&gFakes[kSelfFake], 31); }
inline uint32_t __fastcall SelfCount36(void *, void *) { return Slot(&gFakes[kSelfFake], 36); }

inline void ProxyTables(int side)
{
    using T = cAnimTargetConstProxy;
    for (unsigned i = 0; i < 40; ++i) gPvt[0][i] = i < kProxySlots ? ImageSlot(kProxyVt, i) : nullptr;
    if (side) {
        static const uint32_t faces[] = {0};
        void **const ours = shape::Ours<T>(faces).face[0];
        for (unsigned i = 0; i < kProxySlots; ++i) gPvt[0][i] = ours[i];
    }
    for (unsigned i = 0; i < 40; ++i) gPvt[1][i] = gPvt[0][i];
    gPvt[1][12] = reinterpret_cast<void *>(&SelfGet12), gPvt[1][13] = reinterpret_cast<void *>(&SelfGet13);
    gPvt[1][20] = reinterpret_cast<void *>(&SelfGet20), gPvt[1][21] = reinterpret_cast<void *>(&SelfGet21);
    gPvt[1][31] = reinterpret_cast<void *>(&SelfCount31), gPvt[1][36] = reinterpret_cast<void *>(&SelfCount36);
    for (void **t : gRecVt)
        for (unsigned i = 0; i < 52; ++i) t[i] = nullptr;
    gRecVt[0][16] = reinterpret_cast<void *>(&RecChannel16), gRecVt[0][19] = reinterpret_cast<void *>(&RecChannel19);
    gRecVt[0][21] = reinterpret_cast<void *>(&RecChannel21);
    gRecVt[1][26] = reinterpret_cast<void *>(&RecChain26), gRecVt[1][35] = reinterpret_cast<void *>(&RecChain35);
    gRecVt[1][48] = reinterpret_cast<void *>(&RecChain48), gRecVt[1][49] = reinterpret_cast<void *>(&RecChain49);
    gRecVt[1][50] = reinterpret_cast<void *>(&RecChain50);
}
template <class Fn> Fn ProxySlot(unsigned mode, unsigned slot) { return reinterpret_cast<Fn>(gPvt[mode][slot]); }

// StartSide, the proxy's tables built and every range registered (the target's extended fake tables too).
inline void StartProxy(int side)
{
    StartSide();
    ProxyTables(side);
    svcfx::AddRange(gPvt, sizeof(gPvt), 0x14000000);
    svcfx::AddRange(gRecs, sizeof(gRecs), 0x15000000);
    svcfx::AddRange(gRecVt, sizeof(gRecVt), 0x16000000);
    svcfx::AddRange(target::gExtVt, sizeof(target::gExtVt), 0x13000000);
}

// The proxy at gObj: its vtable gPvt[mode], the owner gSrc, the kind drawn (u16), `channels` (u16) and `chains` (u8,
// the word's other bytes drawn), the stride flag, the records (each one's vtable, the rest drawn, mapped to fakes
// drawn), the name `name`. The owner's vbptr leads to the owner's face fake.
inline void LayProxy(std::mt19937 &fill, unsigned mode, uint16_t channels, uint8_t chains, bool shortRecs, const char *name)
{
    for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill())), Put(gSrc + i, Drawn(fill()));
    for (uint32_t i = 0; i < sizeof(gRecs); i += 4) Put(gRecs + i, Drawn(fill()));
    PutP(gObj, gPvt[mode]), PutP(gObj + 4, gSrc);
    const uint16_t kind = uint16_t(fill() % 4 ? fill() % 8 : fill());
    std::memcpy(gObj + 8, &kind, 2), std::memcpy(gObj + 0xa, &channels, 2);
    gObj[0xc] = chains, gObj[0xd] = shortRecs ? uint8_t(1 + fill() % 255) : 0;
    DrawnBytes(gObj + 8, 8); // the kind, counts and flag over drawn bytes
    PutP(gObj + 0x10, gRecs + kChanAt), PutP(gObj + 0x14, gRecs + kChainAt), PutP(gObj + 0x18, name);
    gChanStride = shortRecs ? 0x18 : 0x3c;
    for (unsigned i = 0; i < kRecords; ++i) {
        PutP(gRecs + kChanAt + i * gChanStride, gRecVt[0]), PutP(gRecs + kChainAt + i * kChainStride, gRecVt[1]);
        gRecMap[0][i] = uint8_t(fill()), gRecMap[1][i] = uint8_t(fill());
    }
    gVbt[2][0] = int32_t(fill() % 64), gVbt[2][1] = int32_t(P(&gFakes[kOwnerFake]) - P(gSrc + 0x1c));
    gVbt[2][2] = gVbt[2][3] = 0;
    PutP(gSrc + 0x1c, gVbt[2]);
}
inline void *ChannelRecord(unsigned i) { return gRecs + kChanAt + i * gChanStride; }
inline void *ChainRecord(unsigned i) { return gRecs + kChainAt + i * kChainStride; }

// The proxy's words (as records), the records' vtable words and the fakes' reference counts.
inline void DumpProxy(Blob &b)
{
    for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(Rec(Word(gObj + i)));
    for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(Rec(Word(gSrc + i)));
    DumpRefs(b);
}

// The case's change after a fake's call: the counts' bytes, a record's map or a pick redrawn.
inline std::mt19937 gMut;
inline uint32_t gMutRate = 0;
inline void Mutate()
{
    if (!gMutRate || gMut() % gMutRate) return;
    Ev(evMutate);
    switch (gMut() % 4) {
    case 0: {
        const uint16_t c = uint16_t(gMut() % 3);
        std::memcpy(gObj + 0xa, &c, 2);
        break;
    }
    case 1: gObj[0xc] = uint8_t(gMut() % 3); break;
    case 2: gRecMap[gMut() % 2][gMut() % kRecords] = uint8_t(gMut()); break;
    default: target::gPick[gMut() % 16] = uint8_t(gMut()); break;
    }
    DrawnBytes(gObj + 8, 8); // the changed counts are data too: register the words they now make
}

} // namespace evfx::tproxy
