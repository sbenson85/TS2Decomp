#pragma once
// Fixture of cAnimResourceConst's binary Write difftests (lane 261120e, rows AN-5e/f): tests/anim_res_write.cpp.
//   - an arena allocator over both operator news and deletes while the call runs (Run): 16-byte-aligned bump blocks,
//     each new and delete noted in order (block index and size; a delete of a block the arena did not give, its record),
//     one allocation failing at a chosen count, the blocks left live dumped after the call. Outside the call, new is
//     arfx::NewStub (the layout's blocks) and delete frees. No per-block heap use, so labelled writes of thousands of
//     keys (each key's labels allocate) stay comparable;
//   - the writer gFakes[kWriter]: every slot Write reaches logs its arguments in order (wrfx's logging; slots 4 and 6 log
//     their low byte, all the stream writer uses of them), SetBytes (slot 22) logs up to 0x20000 bytes, the QI (slot 0)
//     can hand out gFakes[kAnswer] and answers a drawn word, and the stream's data bytes after the image size are kept
//     (gCapture) for the read-back test;
//   - the counted objects' GetTypeInfo (their fake's slot 4): a name or none, a drawn type id, always the out record;
//   - the object: laid by the image's constructor and loaded by our verified ReadImage from an arfx::Build image, then
//     changed per case (long names and texts, special floats), and changed during the call by gMutate (counts lowered,
//     pointers moved one entry on, data words changed: every value Write re-reads after a writer call).
#include "anim_res_fixture.h"
#include "anim_res_writer_fx.h"

#include <cstdarg>

namespace awfx {

using namespace arfx;
using Obj = cAnimResourceConst;
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);
using ReadFn = void(__fastcall *)(void *, void *, void *);
using WriteFn = uint32_t(__fastcall *)(void *, void *, void *);

constexpr unsigned kWriter = 10, kAnswer = 11, kTypeName = 1;
enum : uint32_t { evKey = 0x7e40, evArenaDump = 0x7e41, evMutateKind = 0x7e42 };

// ---- the arena ----
constexpr size_t kArenaBytes = 24u << 20;
constexpr unsigned kArenaEntries = 1u << 18;
constexpr uint32_t kArenaTag = 0x30000000;
alignas(16) inline uint8_t gArenaMem[kArenaBytes];
struct ArenaNote {
    uint32_t kind, index, size; // kind: 1 new, 2 failed, 3 delete, 4 delete again, 0x13 / 0x14 a foreign block's delete
};
struct ArenaBlock {
    uint32_t offset, size;
    bool live;
};
inline ArenaNote gArenaLog[kArenaEntries];
inline ArenaBlock gArenaBlocks[kArenaEntries];
inline unsigned gArenaLogCount = 0, gArenaBlockCount = 0;
inline size_t gArenaUsed = 0;
inline bool gArena = false;
inline int gArenaFailAt = 0, gArenaNews = 0;

inline bool ArenaOn() { return gArena && GetCurrentThreadId() == gThread && !difftest::InsideNotCounted(); }
inline void Note(uint32_t kind, uint32_t index, uint32_t size)
{
    if (gArenaLogCount == kArenaEntries) {
        std::fprintf(stderr, "awfx: arena log full\n");
        std::abort();
    }
    gArenaLog[gArenaLogCount++] = ArenaNote{kind, index, size};
}
// The load's blocks (arfx::NewStub's armed path: its events, failures, zeroed slack and tags), from a static buffer reset
// per side, so both sides' blocks have the same addresses: Write's key passes read past a component's keys into the
// block's own pointer words for key types with no bytes of their own, so those words must match too.
constexpr size_t kLaidBytes = 24u << 20;
alignas(16) inline uint8_t gLaidMem[kLaidBytes];
inline size_t gLaidUsed = 0;
inline bool gLaidOn = false;
inline bool InLaid(const void *p)
{
    return static_cast<const uint8_t *>(p) >= gLaidMem && static_cast<const uint8_t *>(p) < gLaidMem + kLaidBytes;
}
inline void *LaidNew(size_t n)
{
    ++gNews;
    if (gNews == gNullAt) {
        Ev(evNull), Ev(uint32_t(n));
        return nullptr;
    }
    if (gNews == gFailAt || n > 0x800000) {
        Ev(evThrow), Ev(uint32_t(n));
        throw std::bad_alloc();
    }
    Ev(evNew), Ev(uint32_t(n));
    const size_t total = n + gSlack ? n + gSlack : 1, at = (gLaidUsed + 15) & ~size_t(15);
    if (at + total + 1 > kLaidBytes || gBlockCount == kMaxBlocks || gBig == 31) std::abort();
    gLaidUsed = at + total + 1;
    uint8_t *const p = gLaidMem + at;
    std::memset(p, 0, total);
    svcfx::AddRange(p, total + 1, total <= 0xffff ? 0x40000000u | gBlockCount << 16 : 0x60000000u + (gBig++ << 24));
    gBlocks[gBlockCount++] = nullptr; // not EndSide's to free
    return p;
}
inline void *__cdecl ArenaNew(size_t n)
{
    if (!ArenaOn()) return gLaidOn && Armed() ? LaidNew(n) : arfx::NewStub(n);
    if (++gArenaNews == gArenaFailAt) {
        Note(2, uint32_t(gArenaNews), uint32_t(n));
        throw std::bad_alloc();
    }
    const size_t at = (gArenaUsed + 15) & ~size_t(15);
    if (n > kArenaBytes || at + n + 1 > kArenaBytes || gArenaBlockCount == kArenaEntries) {
        std::fprintf(stderr, "awfx: arena full (%zu bytes asked)\n", n);
        std::abort();
    }
    gArenaUsed = at + (n ? n : 1);
    gArenaBlocks[gArenaBlockCount] = ArenaBlock{uint32_t(at), uint32_t(n), true};
    Note(1, gArenaBlockCount++, uint32_t(n));
    std::memset(gArenaMem + at, 0xcd, n);
    return gArenaMem + at;
}
inline bool InArena(const void *p)
{
    return static_cast<const uint8_t *>(p) >= gArenaMem && static_cast<const uint8_t *>(p) < gArenaMem + kArenaBytes;
}
inline void ArenaDelete(void *p, size_t size)
{
    if (!p) return;
    if (InArena(p)) {
        if (!ArenaOn()) return; // a block of an earlier call: the arena is reset per side
        const uint32_t offset = uint32_t(static_cast<uint8_t *>(p) - gArenaMem);
        unsigned lo = 0, hi = gArenaBlockCount;
        while (lo < hi) {
            const unsigned mid = (lo + hi) / 2;
            if (gArenaBlocks[mid].offset < offset) lo = mid + 1;
            else hi = mid;
        }
        if (lo == gArenaBlockCount || gArenaBlocks[lo].offset != offset) {
            Note(5, offset, uint32_t(size)); // inside a block, not its start
            return;
        }
        Note(gArenaBlocks[lo].live ? 3 : 4, lo, uint32_t(size));
        gArenaBlocks[lo].live = false;
        return;
    }
    if (ArenaOn()) {
        Note(0x13, Rec(P(p)), uint32_t(size)); // kept: a layout block (EndSide frees it)
        return;
    }
    if (InLaid(p)) return; // a load block: the buffer is reset per side
    const int index = BlockIndex(p);
    if (index >= 0) gBlocks[index] = nullptr; // freed here, not again by EndSide
    anfx::FreeBlock(p);                       // a side block (arfx::NewStub's) is kept until the next side
}
inline void __cdecl ArenaSized(void *p, size_t size) { ArenaDelete(p, size); }
inline void __cdecl ArenaUnsized(void *p) { ArenaDelete(p, 0); }

// Made after arfx::Scope (its patches over the same entries are restored in turn).
struct ArenaScope {
    shape::CodePatch newImage{0x824632u, reinterpret_cast<const void *>(&ArenaNew)};
    shape::CodePatch newOurs{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&ArenaNew)};
    shape::CodePatch deleteImageSized{0x824624u, reinterpret_cast<const void *>(&ArenaSized)};
    shape::CodePatch deleteImage{0x82540fu, reinterpret_cast<const void *>(&ArenaUnsized)};
    shape::CodePatch deleteOursSized{reinterpret_cast<void *>(static_cast<void (*)(void *, size_t)>(&::operator delete)),
                                     reinterpret_cast<const void *>(&ArenaSized)};
    shape::CodePatch deleteOurs{reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete)),
                                reinterpret_cast<const void *>(&ArenaUnsized)};
    ~ArenaScope() { gArena = false; }
};

// Each side starts from the buffers' first state (all zero), not from what the side before left: a write with the
// records moved one on mid-pass can follow a word of the laid data as an element list (see GuardedWrite) and walk into
// these buffers (or gCapture, cleared in SetWriter); past the end of the current side's use they would otherwise hold
// the previous side's notes and blocks (lane 261123e: case 1068 followed a word of its laid data, 0x07f0a353, into
// gArenaLog and read the original side's notes there as element names on our side only, at the layouts that put
// gArenaLog under that word).
inline void ArenaReset()
{
    std::memset(gArenaMem, 0, gArenaUsed);
    std::memset(gArenaLog, 0, gArenaLogCount * sizeof(ArenaNote));
    std::memset(gArenaBlocks, 0, gArenaBlockCount * sizeof(ArenaBlock));
    std::memset(gLaidMem, 0, gLaidUsed);
    gArenaLogCount = gArenaBlockCount = 0, gArenaUsed = 0, gArenaNews = 0, gArenaFailAt = 0, gLaidUsed = 0;
    svcfx::AddRange(gArenaMem, kArenaBytes, kArenaTag);
}
// The notes in order, then the blocks left live (index, size).
inline void ArenaDump(Blob &b)
{
    b.push_back(evArenaDump), b.push_back(gArenaLogCount);
    for (unsigned i = 0; i < gArenaLogCount; ++i)
        b.push_back(gArenaLog[i].kind), b.push_back(gArenaLog[i].index), b.push_back(gArenaLog[i].size);
    unsigned live = 0;
    for (unsigned i = 0; i < gArenaBlockCount; ++i) live += gArenaBlocks[i].live;
    b.push_back(live);
    for (unsigned i = 0; i < gArenaBlockCount; ++i)
        if (gArenaBlocks[i].live) b.push_back(i), b.push_back(gArenaBlocks[i].size);
}

// Runs the call with the arena on and the heap counted; pushes how it ended (0 returned, 1 an int thrown, 2 bad_alloc),
// the heap blocks it made (none: the arena gives every block) and the arena's notes.
inline int Run(Blob &b, auto &&call)
{
    int how = 0;
    long long blocks;
    {
        difftest::AllocationCounter heap;
        gArena = true;
        try {
            call();
        } catch (int) {
            how = 1;
        } catch (const std::bad_alloc &) {
            how = 2;
        }
        gArena = false;
        heap.Stop();
        blocks = heap.Blocks();
    }
    b.push_back(uint32_t(how)), b.push_back(uint32_t(blocks));
    ArenaDump(b);
    return how;
}

// ---- cRZString::Sprintf (0x1ad6f7 and ours): the text logged, then set (the image's own reaches CRT imports) ----
inline cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[128];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    Ev(evKey);
    LogText(text);
    self->mString = text;
    return self;
}

// ---- the writer ----
alignas(16) inline uint8_t gCapture[8u << 20]; // the data bytes written after the image size (the read-back test)
inline size_t gCaptureLength = 0;
inline bool gCaptureStarted = false, gCaptureOverflow = false;
inline uint32_t gImageSizeWord = 0;
inline uint32_t gQiAnswer = 0, gReleaseWord = 0;
inline bool gQiHold = false;

inline void Keep(const void *data, size_t n)
{
    if (!gCaptureStarted) return;
    if (gCaptureLength + n > sizeof(gCapture)) {
        gCaptureOverflow = true;
        return;
    }
    if (data) std::memcpy(gCapture + gCaptureLength, data, n);
    else std::memset(gCapture + gCaptureLength, 0, n);
    gCaptureLength += n;
}
inline uint32_t KeepWord(Fake *self, unsigned slot, const uint32_t *a)
{
    if (slot == wrfx::kSetUint32 && !gCaptureStarted) {
        gCaptureStarted = true; // the first SetUint32 is the image size; the image's bytes follow
        gImageSizeWord = a[0];
    } else {
        const size_t width = slot == wrfx::kSetUint8 || slot == wrfx::kSetByte ? 1 : slot <= wrfx::kSetUint16 ? 2 : 4;
        Keep(&a[0], width);
    }
    return self->ret[slot];
}
inline uint32_t KeepBytes(Fake *self, unsigned slot, const uint32_t *a)
{
    const uint32_t n = a[1] <= 0x20000 ? a[1] : 0;
    wrfx::LogBytes(Ptr(a[0]), n);
    Keep(Ptr(a[0]), n);
    return self->ret[slot];
}
inline uint32_t Query(Fake *self, unsigned, const uint32_t *a)
{
    if (gQiHold) {
        PutP(Ptr(a[1]), &gFakes[kAnswer]);
        ++gFakes[kAnswer].refs;
    }
    (void)self;
    return gQiAnswer;
}
inline uint32_t AnswerRelease(Fake *self, unsigned, const uint32_t *)
{
    --self->refs;
    return gReleaseWord;
}
// Slots 4 and 6: the byte (the stream writes the low byte; the original leaves other bytes of the word as they were).
template <unsigned S> uint32_t __fastcall LowByte(Fake *s, void *, uint32_t a)
{
    const uint32_t v[] = {a & 0xff};
    return Dispatch(s, S, v, 1);
}

constexpr unsigned kSetSint16 = 7, kSetBytes = 22;
inline void SetWriter(const uint32_t (&answers)[32])
{
    Fake &w = gFakes[kWriter];
    w.Set(0, "dp", 0, &Query);
    for (unsigned slot : {unsigned(wrfx::kSetUint8), unsigned(wrfx::kSetByte), kSetSint16, unsigned(wrfx::kSetUint16),
                          unsigned(wrfx::kSetSint32), unsigned(wrfx::kSetUint32), unsigned(wrfx::kSetFloat32)})
        w.Set(slot, "d", answers[slot], &KeepWord);
    w.table[wrfx::kSetUint8] = reinterpret_cast<void *>(&LowByte<wrfx::kSetUint8>);
    w.table[wrfx::kSetByte] = reinterpret_cast<void *>(&LowByte<wrfx::kSetByte>);
    w.Set(kSetBytes, "pd", answers[kSetBytes], &KeepBytes);
    w.Set(wrfx::kWriteRZCharStr, "t", answers[wrfx::kWriteRZCharStr]);
    w.Set(wrfx::kWriteTypeInfo, "p", answers[wrfx::kWriteTypeInfo], &wrfx::WriteRecord);
    gFakes[kAnswer].Set(2, "", 0, &AnswerRelease);
    std::memset(gCapture, 0, gCaptureLength); // cleared as ArenaReset clears the arena (see there)
    gCaptureLength = 0, gCaptureStarted = false, gCaptureOverflow = false, gImageSizeWord = 0;
}

// ---- the counted objects' GetTypeInfo (slot 4 of gFakes[4..7], the chains' objects' virtual base) ----
inline uint32_t gTypeIds[4];
inline uint32_t gTypeNameBits = 0; // per call (bit call % 32): a name
inline unsigned gTypeInfoCalls = 0;
inline uint32_t CountedTypeInfo(Fake *self, unsigned, const uint32_t *a)
{
    auto *record = static_cast<cPersistTypeInfo *>(Ptr(a[0]));
    const unsigned i = unsigned(self - &gFakes[kFirstCountedFake]);
    const unsigned call = gTypeInfoCalls++ % 32;
    if (gTypeNameBits >> call & 1) {
        ++gFakes[kTypeName].refs;
        record->mName = reinterpret_cast<cIGZUnknown *>(&gFakes[kTypeName]);
    } else {
        record->mName = nullptr;
    }
    record->mTypeId = gTypeIds[i];
    record->mVersion = 0x40 + i;
    // Always the hidden return buffer, as any method returning the record by value does: a body answering another
    // pointer is not a reachable state (our caller reads the record it was given).
    return a[0];
}
inline void SetCounted(std::mt19937 &rng)
{
    for (unsigned i = 0; i < 4; ++i) {
        gFakes[kFirstCountedFake + i].Set(4, "p", 0, &CountedTypeInfo);
        gTypeIds[i] = rng() % 3 ? rng() : rng() % 0x100;
    }
    gTypeInfoCalls = 0;
}

// ---- the object ----
inline uint8_t *Header() { return static_cast<uint8_t *>(Ptr(Word(gObj + 0x44))); }
inline uint8_t *Records() { return static_cast<uint8_t *>(Ptr(Word(gObj + 0x48))); }
inline uint8_t *EventKeys() { return static_cast<uint8_t *>(Ptr(Word(gObj + 0x4c))); }
inline uint16_t U16(const uint8_t *p) { return Load<uint16_t>(p); }
inline void SetU16(uint8_t *p, uint32_t v)
{
    const uint16_t x = uint16_t(v);
    std::memcpy(p, &x, 2);
}
inline uint8_t *RecordAt(unsigned r) { return Records() + 0x1c * r; }
inline unsigned RecordCount() { return U16(Header() + 2); }
inline uint8_t *ElementAt(unsigned r, unsigned e) { return static_cast<uint8_t *>(Ptr(Word(RecordAt(r) + 0x10))) + 0x18 * e; }
inline uint8_t *ChainAt(unsigned r, unsigned c) { return static_cast<uint8_t *>(Ptr(Word(RecordAt(r) + 0x14))) + 0x46 * c; }
inline unsigned ComponentCount(const uint8_t *element) { return Word(element + 0x10) >> 29; }
inline uint8_t *ComponentAt(const uint8_t *element, unsigned k)
{
    return static_cast<uint8_t *>(Ptr(Word(element + 0x14))) + 8 * k;
}
// Write's bytes per key: desc bits 16-17 the format (3: none), wider with a float when bits 18-20 are 4.
inline unsigned WriteStride(uint32_t desc)
{
    const unsigned format = (desc >> 16) & 3;
    const bool wide = (desc & 0x1c0000) == 0x100000;
    return format == 3 ? 0 : format == 0 ? (wide ? 4 : 2) : format == 1 ? (wide ? 8 : 6) : (wide ? 10 : 8);
}

// Long names and texts (the 16-bit lengths at their limits): bytes 0x21.., a NUL at the end of each buffer, and the
// element name's NUL where the case puts it.
alignas(16) inline char gLong[0x10010];
alignas(16) inline char gLongElement[0x10010];
inline void LayLong()
{
    for (size_t i = 0; i < sizeof(gLong); ++i) gLong[i] = char(0x21 + i % 0x5d), gLongElement[i] = char(0x41 + i % 26);
    gLong[sizeof(gLong) - 1] = 0, gLongElement[sizeof(gLongElement) - 1] = 0;
    svcfx::AddRange(gLong, sizeof(gLong), 0x32000000);
    svcfx::AddRange(gLongElement, sizeof(gLongElement), 0x33000000);
}
// What a case points at a long buffer: 1 a record's name (its 16-bit length), 2 an element's name (strlen), 3 an event
// key's text (its 16-bit length). False when the image has no such entry.
inline bool PlaceLong(unsigned what, unsigned length, unsigned pick)
{
    if (what == 1) {
        if (!RecordCount()) return false;
        uint8_t *const record = RecordAt(pick % RecordCount());
        PutP(record + 0x18, gLong);
        SetU16(record + 0xe, length);
        return true;
    }
    if (what == 2) {
        for (unsigned n = 0; n < RecordCount(); ++n) {
            const unsigned r = (pick + n) % RecordCount();
            if (const unsigned count = U16(RecordAt(r) + 0xa)) {
                gLongElement[length] = 0;
                PutP(ElementAt(r, pick % count) + 0xc, gLongElement);
                return true;
            }
        }
        return false;
    }
    const unsigned events = U16(Header() + 4);
    if (!events) return false;
    uint8_t *const key = EventKeys() + 0xe * (pick % events);
    PutP(key + 0xa, gLong);
    SetU16(key + 8, length);
    return true;
}

// Special floats: signalling and quiet NaNs with payloads, signed zeros, denormals, infinities, the float limits.
constexpr uint32_t kSpecials[] = {0x7f800001u, 0x7fa12345u, 0xffbfffffu, 0x7fc00000u, 0x7fc00001u, 0xffc12345u,
                                  0x00000000u, 0x80000000u, 0x00000001u, 0x807fffffu, 0x00400000u, 0x7f800000u,
                                  0xff800000u, 0x7f7fffffu, 0x00800000u, 0x3f800000u};
// Into the header's floats and the wide keys' float words; returns how many words it changed in keys.
inline unsigned PlaceFloats(std::mt19937 &rng, bool header, bool keys)
{
    if (header)
        for (unsigned off = 0x1c; off < 0x40; off += 4)
            if (rng() % 2) Put(Header() + off, kSpecials[rng() % std::size(kSpecials)]);
    unsigned placed = 0;
    if (!keys) return 0;
    for (unsigned r = 0; r < RecordCount(); ++r)
        for (unsigned e = 0; e < U16(RecordAt(r) + 0xa); ++e) {
            const uint8_t *const element = ElementAt(r, e);
            for (unsigned k = 0; k < ComponentCount(element); ++k) {
                const uint8_t *const component = ComponentAt(element, k);
                const uint32_t desc = Word(component);
                if ((desc & 0x1c0000) != 0x100000 || ((desc >> 16) & 3) == 3) continue;
                const unsigned format = (desc >> 16) & 3, stride = WriteStride(desc), at = format == 0 ? 0 : 2;
                uint8_t *const data = static_cast<uint8_t *>(Ptr(Word(component + 4)));
                const unsigned count = desc & 0xffff;
                for (unsigned i = 0; i < count && i < 0x400; ++i)
                    if (rng() % 2) Put(data + stride * i + at, kSpecials[rng() % std::size(kSpecials)]), ++placed;
            }
        }
    return placed;
}

// ---- the changes during the call (gMutate): at the case's first writer call and every n-th after ----
inline std::mt19937 gMut;
inline unsigned gMutCalls = 0, gMutFirst = 0, gMutEvery = 0, gMutKinds = 0; // gMutKinds: bit k allows kind k
constexpr unsigned kMutKinds = 18;
inline unsigned gMutDone[kMutKinds];

inline bool PickRecord(unsigned &r)
{
    const unsigned n = RecordCount();
    if (!n) return false;
    r = gMut() % n;
    return true;
}
inline bool PickElement(uint8_t *&element)
{
    const unsigned n = RecordCount();
    for (unsigned t = 0; t < 4 && n; ++t) {
        const unsigned r = gMut() % n, count = U16(RecordAt(r) + 0xa);
        if (count) return element = ElementAt(r, gMut() % count), true;
    }
    return false;
}
inline bool PickComponent(uint8_t *&component)
{
    uint8_t *element;
    for (unsigned t = 0; t < 4; ++t)
        if (PickElement(element) && ComponentCount(element)) return component = ComponentAt(element, gMut() % ComponentCount(element)), true;
    return false;
}
inline bool PickChain(uint8_t *&chain)
{
    const unsigned n = RecordCount();
    for (unsigned t = 0; t < 4 && n; ++t) {
        const unsigned r = gMut() % n, count = RecordAt(r)[0xc];
        if (count) return chain = ChainAt(r, gMut() % count), true;
    }
    return false;
}
inline unsigned Lower(unsigned v) { return v ? gMut() % v : 0; }

// The entry one past the end of a list the change moved one on (the loop keeps its running index, so Write reads it) is
// whatever follows the list in the laid block: the next block's bytes, or the zeroed slack. Its pointer words (the
// elements, chains and name of a record; the name and components of an element; the keys of a component; the text of
// an event key; the object and targets of a chain) are then data words of the laid resource, and the write follows
// them: into the runner's own statics or the heap, which differ between the two sides (the original image's data
// changes with what ran before; lane 261129b: AnimResourceConst_Write seeds 587 and 1068, the original side walked
// 4975 arena notes where ours stopped at 17, on the layouts that put such a word inside mapped memory). The game reads
// whatever its heap holds there; nothing it ensures. When one of the entry's pointer words is not null and not fixture
// memory, the whole entry is zeroed (counts 0, no pointers read), so both sides read the same; the caller then gives it
// the pointers a zero entry still needs (an empty name, a counted object). This narrows the test only for those
// entries (one in a few hundred cases): an entry whose pointers all point into the fixture's blocks, or are null, stays
// as the load wrote it.
alignas(16) inline const uint8_t gZeroBytes[1u << 20] = {};
inline bool InRange(uint32_t w, const void *base, size_t n)
{
    return w >= P(base) && w - P(base) < n;
}
inline bool FixtureWord(uint32_t w)
{
    return !w || InLaid(Ptr(w)) || InRange(w, gArenaMem, kArenaBytes) || InRange(w, gLong, sizeof gLong) ||
           InRange(w, gArea, sizeof gArea) || InRange(w, gText, sizeof gText) || InRange(w, gZeroBytes, sizeof gZeroBytes);
}
inline bool Defined(uint8_t *entry, size_t size, std::initializer_list<unsigned> pointers)
{
    bool wild = false;
    for (unsigned at : pointers) wild |= !FixtureWord(Word(entry + at));
    if (wild) std::memset(entry, 0, size);
    return wild;
}

// One change of kind `kind`; true when it found something to change.
inline bool Change(unsigned kind)
{
    uint8_t *const h = Header();
    unsigned r;
    uint8_t *p;
    switch (kind) {
    case 0: { // header data (not the counts nor the name lengths)
        static const uint8_t kAt[] = {0, 1, 8, 9, 10, 0x1c, 0x21, 0x26, 0x2b, 0x30, 0x35, 0x3a, 0x3f};
        h[kAt[gMut() % std::size(kAt)]] = uint8_t(gMut());
        return true;
    }
    case 1: SetU16(h + 2, Lower(U16(h + 2))); return true;
    case 2: SetU16(h + 4, Lower(U16(h + 4))); return true;
    case 3: // the records moved one on
        if (!U16(h + 2)) return false;
        PutP(gObj + 0x48, Records() + 0x1c), SetU16(h + 2, U16(h + 2) - 1);
        Defined(RecordAt(RecordCount()), 0x1c, {0x10, 0x14, 0x18});
        return true;
    case 4: // the event keys moved one on
        if (!U16(h + 4)) return false;
        PutP(gObj + 0x4c, EventKeys() + 0xe), SetU16(h + 4, U16(h + 4) - 1);
        Defined(EventKeys() + 0xe * U16(h + 4), 0xe, {0xa});
        return true;
    case 5: { // a record's data, its name's length lowered, or its name moved to the long buffer
        if (!PickRecord(r)) return false;
        p = RecordAt(r);
        const unsigned what = gMut() % 4;
        if (what < 2) p[gMut() % 2 ? 8 + gMut() % 2 : 0xd] = uint8_t(gMut());
        else if (what == 2) SetU16(p + 0xe, Lower(U16(p + 0xe)));
        else PutP(p + 0x18, gLong);
        return true;
    }
    case 6: // a record's element count lowered
        if (!PickRecord(r)) return false;
        SetU16(RecordAt(r) + 0xa, Lower(U16(RecordAt(r) + 0xa)));
        return true;
    case 7: // a record's chain count lowered, or its chains moved one on
        if (!PickRecord(r)) return false;
        p = RecordAt(r);
        if (gMut() % 2 || !p[0xc]) p[0xc] = uint8_t(Lower(p[0xc]));
        else {
            PutP(p + 0x14, static_cast<uint8_t *>(Ptr(Word(p + 0x14))) + 0x46), --p[0xc];
            uint8_t *const past = static_cast<uint8_t *>(Ptr(Word(p + 0x14))) + 0x46 * p[0xc];
            if (Defined(past, 0x46, {0x16, 0x42})) PutP(past + 0x16, gCounted[0]);
        }
        return true;
    case 8: // a record's elements moved one on
        if (!PickRecord(r) || !U16(RecordAt(r) + 0xa)) return false;
        p = RecordAt(r);
        PutP(p + 0x10, static_cast<uint8_t *>(Ptr(Word(p + 0x10))) + 0x18), SetU16(p + 0xa, U16(p + 0xa) - 1);
        {
            uint8_t *const past = static_cast<uint8_t *>(Ptr(Word(p + 0x10))) + 0x18 * U16(p + 0xa);
            if (Defined(past, 0x18, {0xc, 0x14})) PutP(past + 0xc, gZeroBytes); // an empty name
        }
        return true;
    case 9: { // an element's data: its word, its flags below the count, its name shortened
        if (!PickElement(p)) return false;
        const unsigned what = gMut() % 3;
        if (what == 0) Put(p + 8, gMut());
        else if (what == 1) Put(p + 0x10, (Word(p + 0x10) & 0xe0000000u) | (gMut() & 0x1fffffffu));
        else {
            char *const name = static_cast<char *>(Ptr(Word(p + 0xc)));
            const size_t n = std::strlen(name);
            if (!n || name == gLongElement) return false;
            name[gMut() % n] = 0;
        }
        return true;
    }
    case 10: { // an element's component count lowered, or its components moved one on
        if (!PickElement(p) || !ComponentCount(p)) return false;
        const uint32_t flags = Word(p + 0x10);
        if (gMut() % 2) Put(p + 0x10, (flags & 0x1fffffffu) | Lower(flags >> 29) << 29);
        else {
            PutP(p + 0x14, ComponentAt(p, 1)), Put(p + 0x10, flags - 0x20000000u);
            Defined(ComponentAt(p, ComponentCount(p)), 8, {4});
        }
        return true;
    }
    case 11: { // a component's key count lowered, its keys moved one on, or a key's bytes changed; or every
               // component's key type (desc bits 18-20) flipped by one value, so the one being written changes
               // between keys (its float-or-not width is re-read every key)
        if (!PickComponent(p)) return false;
        const uint32_t desc = Word(p);
        const unsigned count = desc & 0xffff, stride = WriteStride(desc), what = gMut() % 4;
        if (what == 3) {
            const uint32_t flip = (1 + gMut() % 7) << 18;
            for (unsigned rr = 0; rr < RecordCount(); ++rr)
                for (unsigned e = 0; e < U16(RecordAt(rr) + 0xa); ++e) {
                    uint8_t *const element = ElementAt(rr, e);
                    for (unsigned k = 0; k < ComponentCount(element); ++k) {
                        uint8_t *const component = ComponentAt(element, k);
                        Put(component, Word(component) ^ flip);
                    }
                }
            return true;
        }
        if (what == 0) Put(p, (desc & 0xffff0000u) | Lower(count));
        else if (what == 1) {
            if (!count) return false;
            PutP(p + 4, static_cast<uint8_t *>(Ptr(Word(p + 4))) + stride), Put(p, desc - 1);
        } else {
            if (!count || !stride) return false;
            uint8_t *const keys = static_cast<uint8_t *>(Ptr(Word(p + 4)));
            keys[gMut() % (count * stride)] = uint8_t(gMut());
        }
        return true;
    }
    case 12: { // a chain's words, its target count lowered, its targets moved one on
        if (!PickChain(p)) return false;
        const unsigned what = gMut() % 4;
        static const uint8_t kAt[] = {8, 9, 0xc, 0xf, 0x11, 0x14, 0x1a, 0x1f, 0x24, 0x29, 0x2e, 0x33, 0x38, 0x3d};
        if (what == 0) p[kAt[gMut() % std::size(kAt)]] = uint8_t(gMut());
        else if (what == 1) SetU16(p + 0xa, Lower(U16(p + 0xa)));
        else if (what == 2) {
            if (!U16(p + 0xa)) return false;
            PutP(p + 0x42, static_cast<uint8_t *>(Ptr(Word(p + 0x42))) + 0x2b), SetU16(p + 0xa, U16(p + 0xa) - 1);
        } else
            return false;
        return true;
    }
    case 13: // a chain's counted object swapped for another
        if (!PickChain(p)) return false;
        PutP(p + 0x16, gCounted[gMut() % 4]);
        return true;
    case 14: { // a target's bytes
        if (!PickChain(p) || !U16(p + 0xa)) return false;
        uint8_t *const target = static_cast<uint8_t *>(Ptr(Word(p + 0x42))) + 0x2b * (gMut() % U16(p + 0xa));
        target[8 + gMut() % (0x2b - 8)] = uint8_t(gMut());
        return true;
    }
    case 15: { // an event key's words, or its text's length lowered
        const unsigned n = U16(h + 4);
        if (!n) return false;
        uint8_t *const key = EventKeys() + 0xe * (gMut() % n);
        const unsigned what = gMut() % 3;
        if (what == 0) key[4 + gMut() % 4] = uint8_t(gMut());
        else if (what == 1) SetU16(key + 8, Lower(U16(key + 8)));
        else PutP(key + 0xa, gLong);
        return true;
    }
    case 16: { // a header name's length lowered, or a name moved to the long buffer
        const unsigned what = gMut() % 3;
        if (what == 0) h[6] = uint8_t(Lower(h[6]));
        else if (what == 1) h[0xb] = uint8_t(Lower(h[0xb]));
        else PutP(h + (gMut() % 2 ? 0x14 : 0x18), gLong);
        return true;
    }
    default: { // the header moved to a copy (gArea + 0x280) with one byte changed
        uint8_t *const copy = gArea + 0x280;
        if (h == copy) return false;
        std::memcpy(copy, h, 0x40);
        copy[gMut() % 0x14] ^= uint8_t(1 + gMut() % 0xff);
        if (U16(copy + 2) > U16(h + 2)) SetU16(copy + 2, U16(h + 2)); // the counts never above the laid ones
        if (U16(copy + 4) > U16(h + 4)) SetU16(copy + 4, U16(h + 4));
        PutP(gObj + 0x44, copy);
        return true;
    }
    }
}
inline void Mutate()
{
    ++gMutCalls;
    if (gMutCalls < gMutFirst || (gMutCalls - gMutFirst) % gMutEvery) return;
    for (unsigned t = 0; t < 4; ++t) {
        const unsigned kind = gMut() % kMutKinds;
        if (!(gMutKinds >> kind & 1)) continue;
        if (Change(kind)) {
            Ev(evMutateKind), Ev(kind);
            ++gMutDone[kind];
            return;
        }
    }
}

// ---- the re-read toggles (gMutate = Toggle): one value flipped between two states after every fake call ----
// Each flip is undone by the next, so a value Write reads before a writer call and again after it differs between the
// two reads; a body that reads once (and reuses the value) writes the first state where the original writes the second.
//   1 header byte 7 (the version byte, written by the second SetByte)   2 the header pointer (+0x44), between the header
//   and a copy with every written field but the counts and name lengths changed   3 every element's flags (bits 0-28;
//   the component count kept)   4 one element name's last character (its strlen one shorter)   5 every chain's targets
//   pointer (+0x42), between the targets and a copy with every written byte changed   6 (no toggle) the face's slot 64
//   (ImageSize) answered by FaceSize through a vtable copy.
enum : uint32_t { evFaceSize = 0x7e43 };
inline unsigned gToggle = 0;
inline uint32_t gToggleXor = 0, gFaceSize = 0;
alignas(16) inline uint8_t gHeaderCopy[0x40];
alignas(16) inline uint8_t gTargetCopies[1u << 16];
inline uint8_t *gToggleHeader[2];
inline char *gToggleName = nullptr;
inline char gToggleChar[2];
struct ToggledChain {
    uint8_t *chain, *targets[2];
};
inline ToggledChain gToggleChains[64];
inline unsigned gToggleChainCount = 0, gToggleState = 0;
inline void *gFaceVt[65];

inline uint32_t __fastcall FaceSize(void *self, void *)
{
    Ev(evFaceSize), Ev(self == gObj + Obj::kFaceOffset);
    return gFaceSize;
}

// Sets toggle `which` up on the laid object (both sides the same way); false when the image has nothing it changes
// (no element name, no chain with two targets).
inline bool ToggleStart(unsigned which, uint32_t seed)
{
    std::mt19937 rng(seed);
    gToggle = which, gToggleState = 0, gToggleName = nullptr, gToggleChainCount = 0;
    gToggleXor = 1 + rng() % 0xff;
    uint8_t *const h = Header();
    switch (which) {
    case 2: {
        std::memcpy(gHeaderCopy, h, 0x40);
        uint8_t *const c = gHeaderCopy;
        for (unsigned off : {0u, 1u, 7u, 8u, 9u, 0xau}) c[off] ^= uint8_t(1 + rng() % 0xff);
        for (unsigned off = 0x1c; off < 0x40; off += 4) Put(c + off, Word(c + off) ^ (1u + rng()));
        gToggleHeader[0] = h, gToggleHeader[1] = c;
        return true;
    }
    case 3:
        gToggleXor = 1 + rng() % 0x1fffffffu;
        for (unsigned r = 0; r < RecordCount(); ++r)
            if (U16(RecordAt(r) + 0xa)) return true;
        return false;
    case 4:
        for (unsigned r = 0; r < RecordCount(); ++r)
            for (unsigned e = 0; e < U16(RecordAt(r) + 0xa); ++e) {
                char *const name = static_cast<char *>(Ptr(Word(ElementAt(r, e) + 0xc)));
                const size_t n = std::strlen(name);
                if (!n) continue;
                gToggleName = name + n - 1, gToggleChar[0] = *gToggleName, gToggleChar[1] = 0;
                return true;
            }
        return false;
    case 5: {
        size_t used = 0;
        bool two = false;
        for (unsigned r = 0; r < RecordCount(); ++r)
            for (unsigned k = 0; k < RecordAt(r)[0xc]; ++k) {
                uint8_t *const chain = ChainAt(r, k);
                const size_t bytes = 0x2bu * U16(chain + 0xa);
                if (!bytes || used + bytes > sizeof(gTargetCopies) || gToggleChainCount == std::size(gToggleChains))
                    continue;
                uint8_t *const from = static_cast<uint8_t *>(Ptr(Word(chain + 0x42)));
                uint8_t *const copy = gTargetCopies + used;
                std::memcpy(copy, from, bytes);
                for (size_t t = 0; t < bytes; t += 0x2b)
                    for (unsigned b = 8; b < 0x2b; ++b) copy[t + b] ^= uint8_t(1 + rng() % 0xff);
                gToggleChains[gToggleChainCount++] = ToggledChain{chain, {from, copy}};
                used += bytes;
                if (U16(chain + 0xa) >= 2) two = true;
            }
        return two;
    }
    case 6: {
        void *const *const vt = static_cast<void *const *>(Ptr(Word(gObj + Obj::kFaceOffset)));
        for (unsigned i = 0; i < std::size(gFaceVt); ++i) gFaceVt[i] = vt[i];
        gFaceVt[64] = reinterpret_cast<void *>(&FaceSize);
        PutP(gObj + Obj::kFaceOffset, gFaceVt);
        gFaceSize = rng() % 2 ? rng() : rng() % 0x100;
        return true;
    }
    default:
        return true;
    }
}
inline void Toggle()
{
    gToggleState ^= 1;
    switch (gToggle) {
    case 1: Header()[7] ^= uint8_t(gToggleXor); break;
    case 2: PutP(gObj + 0x44, gToggleHeader[gToggleState]); break;
    case 3:
        for (unsigned r = 0; r < RecordCount(); ++r)
            for (unsigned e = 0; e < U16(RecordAt(r) + 0xa); ++e) {
                uint8_t *const element = ElementAt(r, e);
                Put(element + 0x10, Word(element + 0x10) ^ gToggleXor);
            }
        break;
    case 4: *gToggleName = gToggleChar[gToggleState]; break;
    case 5:
        for (unsigned i = 0; i < gToggleChainCount; ++i)
            PutP(gToggleChains[i].chain + 0x42, gToggleChains[i].targets[gToggleState]);
        break;
    default: break;
    }
}

} // namespace awfx
