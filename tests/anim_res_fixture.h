#pragma once
// Shared fixture of the cAnimResourceConst difftests (lane 261120a, row AN-5a): tests/anim_res_slots.cpp (the face
// slots over the target records), tests/anim_res_life.cpp (constructor, destructors, factory, QueryInterface, the type
// record, Unload) and tests/anim_res_load.cpp (ReadImage).
//   - built on tests/anim_events_fixture.h and tests/anim_blend_fixture.h (read only): their fakes, buffers, allocators,
//     records and floating-point modes; svcfx's fakes (tests/ts_services_fixture.h) are the reader (1), the framework
//     (2), the resource manager (3), the name pool (4) and the director framework (0);
//   - operator new (the image's and ours) is arfx::NewStub here: it can fail (bad_alloc) or answer null at a chosen
//     allocation, zeroes the block and adds slack after it (an image walk may read past a short block: the slack is
//     zero, as the walker below assumes), and registers blocks over 0xffff bytes under their own tags; the blocks are
//     anfx's side blocks when the test sets anfx::gSideBlocks (the same addresses on both sides: the block dump's
//     "unchanged" test compares a written pointer with the image's bytes, so a coincidence there must be both sides' or
//     neither's; AnimResourceConst_ReadImage), else the heap's;
//   - the image builder lays an ANIM key image of a layout version (sg/AnimKeyImage.h) with every section present,
//     absent or at its limits; the walker follows ReadImage's own walk over the bytes the block will hold (for any
//     version, so a type version that is not the layout's is walked as ReadImage walks it) and gives the words it writes
//     (the marks: pointers, translated ids), how far it reads, and how many director calls it makes;
//   - the block dump compares the words at the marks as records (or "unchanged" when the word is still the image's own
//     bytes) and every other byte as it is;
//   - since lane 261122m the class is real C++ inheritance: our side calls the hook rows' adapters
//     (cAnimResourceConstAdapters) and our compiler's constructor, and a dumped word that is one of our class's tables
//     is recorded as the image's table of the same face (ResVtWord).
#include "anim_blend_fixture.h"
#include "animfx.h"
#include "sg/AnimKeyImage.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/cAnimResourceConst.h"
#include "vtable_faces.h"

#include <algorithm>
#include <optional>
#include <unordered_map>
#include <vector>

namespace arfx {

using namespace evfx;
using blfx::DrawBits;
using blfx::EdgeBits;
using blfx::FpMode;
using blfx::Hi;
using blfx::kModes;
using blfx::Lo;
using blfx::Rounding;
using nGZSceneDBAnim::cAnimResourceConst;
using nGZSceneDBAnim::cAnimResourceConstAdapters;
using RA = cAnimResourceConstAdapters;
using ResCtorFn = void *(__fastcall *)(void *, void *, uint32_t);

// Our class's tables with the image's of the same face: the primary (+0), the face (+0x2c), the virtual base (+0x58),
// cSGResource's vbtable (+0x1c) and the face's (+0x30).
#define ARFX_TABLES(X)                                                                                                    \
    X(ResVt, "??_7cAnimResourceConst@nGZSceneDBAnim@@6BcGZPersistResource@@@", 0xe66434)                                 \
    X(ResFaceVt, "??_7cAnimResourceConst@nGZSceneDBAnim@@6BcIAnimResource@1@@", 0xe66470)                                \
    X(ResSecondaryVt, "??_7cAnimResourceConst@nGZSceneDBAnim@@6BcISGResource@nGZSceneGraph@@@", 0xe6657c)                \
    X(ResVbt, "??_8cAnimResourceConst@nGZSceneDBAnim@@7BcSGResource@nGZSceneGraph@@@", 0xe665e0)                         \
    X(ResFaceVbt, "??_8cAnimResourceConst@nGZSceneDBAnim@@7BcIAnimResourceConst@1@@", 0xe665e8)
VTFACES_TABLES(ARFX_TABLES);
inline uint32_t ResVtWord(uint32_t w) { return VTFACES_MAP(ARFX_TABLES, w, w); }
// The key-channel elements ReadImage constructs in the block (lane 261122r): our classes' tables with the image's.
// cSharedChannelCubicKeysConstProxy4 (v6) joined them in lane 261123a.
#define ARFX_KEY_TABLES(X)                                                                                                \
    X(EventKeyVt, "??_7cEventKeyConst@nGZSceneDBAnim@@6B@", 0xe67f00)                                                    \
    X(KeyV3Vt, "??_7cSharedChannelCubicKeysConstProxy@nGZSceneDBAnim@@6B@", 0xe67fd0)                                    \
    X(KeyV4Vt, "??_7cSharedChannelCubicKeysConstProxy2@nGZSceneDBAnim@@6B@", 0xe680e4)                                   \
    X(KeyV5Vt, "??_7cSharedChannelCubicKeysConstProxy3@nGZSceneDBAnim@@6B@", 0xe68200)                                   \
    X(KeyV6Vt, "??_7cSharedChannelCubicKeysConstProxy4@nGZSceneDBAnim@@6B@", 0xe68324)
VTFACES_TABLES(ARFX_KEY_TABLES);
inline uint32_t KeyVtWord(uint32_t w) { return VTFACES_MAP(ARFX_KEY_TABLES, w, w); }
// Our compiler's constructor (thiscall, the most-derived flag on the stack), as the hook row has it.
inline ResCtorFn OurResCtor()
{
    return reinterpret_cast<ResCtorFn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimResourceConst_Constructor));
}

constexpr uint32_t kCtor = 0xa10b10, kDtor = 0xa10bf0, kDeleting = 0xa10d30, kCreate = 0xa111c0, kQuery = 0xa165b0,
                   kTypeInfo = 0xa177a0, kRead = 0xa16630, kUnload = 0xa17610;
constexpr uint32_t kPoolCell = 0x10f9070, kFrameworkCell = 0x10c9378;
constexpr uint32_t kUnchanged = 0x5a5a0001; // a mark whose word is still the image's own bytes
enum : uint32_t { evNull = 0x1e1, evDirector = 0x7d1, evMay = 0x7d2 };

// ---- operator new ----
inline int gNullAt = 0;     // the allocation that answers null (0: none)
inline uint32_t gSlack = 0; // zero bytes after each block
inline unsigned gBig = 0;   // blocks over 0xffff bytes (their own tags)
inline uint8_t gFill = 0;   // the byte new blocks are filled with (0: zeroed); Start() leaves it, callers set it per case
inline void *__cdecl NewStub(size_t n)
{
    if (!Armed()) {
        // The test's own memory (output Blobs, gSource, its vectors): never a heap record, as anfx/evfx's NewStub
        // (difftest::UnwatchedMalloc; no function under test can produce a pointer into it, so a word resolving there is a
        // coincidence: AnimResource_SetEventText seed 749 logged a laid word as ours' heap block 0, lane 261126ah).
        void *const p = difftest::UnwatchedMalloc(n ? n : 1);
        if (!p) throw std::bad_alloc();
        return p;
    }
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
    const size_t total = n + gSlack ? n + gSlack : 1;
    void *p = anfx::gSideBlocks ? anfx::SideBlock(total + 1, true) : nullptr; // anfx::SideBlock (when opted in)
    if (!p) p = std::malloc(total);
    if (!p || gBlockCount == kMaxBlocks || gBig == 31) std::abort();
    std::memset(p, 0, total);
    if (gFill) std::memset(p, gFill, n); // the block's own bytes only: the slack stays zero
    // one byte past the end too: a pass that reads nothing leaves its pointer at the block's end
    svcfx::AddRange(p, total + 1, total <= 0xffff ? 0x40000000u | gBlockCount << 16 : 0x60000000u + (gBig++ << 24));
    gBlockSize[gBlockCount] = total;
    gBlocks[gBlockCount++] = p;
    return p;
}
// A block's size (what _msize answered for it; a side block cannot be asked): the size NewStub recorded. `p` must be a
// block of this run (InBlock).
inline size_t BlockSize(const void *p) { return gBlockSize[BlockIndex(p)]; }

// ---- the counted objects: held through their virtual base (vbptr at +4, word 1 to the fake) ----
constexpr unsigned kCounted = 6, kFirstCountedFake = 4;
alignas(16) inline uint32_t gCounted[kCounted][16];
inline int32_t gCountedVbt[kCounted][2];
inline uint8_t *gObjAt = nullptr;      // the object under test (its +0x38 for the held-object release below)
inline bool gHeldPutBack = false;      // the held object's release puts gCounted[5] back into +0x38 (once)
inline uint32_t HeldRelease(Fake *self, unsigned, const uint32_t *)
{
    if (gObjAt) Ev(0x7d4), Ev(Word(gObjAt + 0x3c)); // what the release sees of the object's +0x3c word
    if (gHeldPutBack && gObjAt) {
        gHeldPutBack = false;
        Ev(0x7d3);
        PutP(gObjAt + 0x38, gCounted[5]);
    }
    return uint32_t(--self->refs);
}
inline void LayCounted()
{
    for (unsigned i = 0; i < kCounted; ++i) {
        std::memset(gCounted[i], 0, sizeof(gCounted[i]));
        PutP(&gCounted[i][1], gCountedVbt[i]);
        gCountedVbt[i][0] = 0;
        gCountedVbt[i][1] = int32_t(P(&gFakes[kFirstCountedFake + i]) - P(&gCounted[i][1]));
    }
    gFakes[kFirstCountedFake + 4].Set(2, "", 0, &HeldRelease);
    gFakes[kFirstCountedFake + 4].noThrow[2] = true;
}

// ---- the face of the slots test (66 slots, the image's but a few) and its targets ----
inline void *gFaceVt[66];
struct Target {
    void **vt;
    uint32_t index;
    uint32_t pad[2];
};
inline Target gTargets[8];
inline void *gTargetVt[40];

inline void MayThrow()
{
    for (const void *probe : gProbe)
        if (probe) Ev(Rec(Word(probe)));
    if (++gCalls == gThrowAt) {
        Ev(evThrow);
        throw 7;
    }
}

inline void Start()
{
    StartSide();
    gBig = 0, gNullAt = 0, gSlack = 0, gObjAt = nullptr, gHeldPutBack = false;
    gProbe[0] = gProbe[1] = nullptr;
    svcfx::AddRange(svcfx::gObjs, sizeof(svcfx::gObjs), 0x20000000);
    svcfx::AddRange(gCounted, sizeof(gCounted), 0x21000000);
    svcfx::AddRange(gCountedVbt, sizeof(gCountedVbt), 0x22000000);
    svcfx::AddRange(gFaceVt, sizeof(gFaceVt), 0x23000000);
    svcfx::AddRange(gTargets, sizeof(gTargets), 0x24000000);
    svcfx::AddRange(gTargetVt, sizeof(gTargetVt), 0x25000000);
    LayCounted();
}

// ---- the services ReadImage reaches (svcfx fakes) ----
// The reader (gObjs[1]): slot 26 the type records (the first ReadImage's own, the second cSGResource::Read's), 22 the
// resource's name, 10 the image size, 15 the image bytes.
inline std::vector<uint8_t> gSource;   // what GetVoid copies (at most the size asked)
inline uint32_t gSize = 0;             // what GetUint32 answers
inline uint32_t gVersion = 0;          // the first type record's version
inline uint32_t gTypeWord4 = 0;
inline unsigned gTypeNames = 0;        // bit 0: the first record has a name (gFakes[0]); bit 1: the second (gFakes[1])
inline unsigned gTypeCalls = 0;
inline std::string gName;              // the resource's name (GetGZStr)
inline unsigned gSegmentAnswer = 0;    // the manager's slot 34: 0 leaves the segment, 1 / 2 gFakes[2] / [3]
inline unsigned gPoolHandles = 0;
inline uint32_t gDirectorAnswers[64];  // the director's answers in turn (kDecline: leaves *out alone)
inline unsigned gDirectorCalls = 0;
inline bool gLifeDirector = false;     // declines only when *out is 0 or a counted object, else writes one
constexpr uint32_t kDecline = 0xdec1;

inline void MayThrowSvc()
{
    MayThrow();
}
inline uint32_t ReaderType(svcfx::Obj *, uint32_t *a)
{
    Ev(Rec(a[0]));
    MayThrowSvc();
    auto *record = static_cast<cPersistTypeInfo *>(Ptr(a[0]));
    const unsigned call = gTypeCalls++;
    if (call == 0) {
        record->mName = (gTypeNames & 1) ? reinterpret_cast<cIGZUnknown *>(&gFakes[0]) : nullptr;
        record->mTypeId = gTypeWord4;
        record->mVersion = gVersion;
    } else {
        record->mName = (gTypeNames & 2) ? reinterpret_cast<cIGZUnknown *>(&gFakes[1]) : nullptr;
        record->mTypeId = 0;
        record->mVersion = 2;
    }
    return a[0];
}
inline uint32_t ReaderString(svcfx::Obj *, uint32_t *a)
{
    Ev(Rec(a[0]));
    MayThrowSvc();
    std::memcpy(gText, gName.c_str(), gName.size() + 1);
    Slot(Ptr(a[0]), 3, P(gText), uint32_t(gName.size()));
    return 1;
}
inline uint32_t ReaderSize(svcfx::Obj *, uint32_t *)
{
    MayThrowSvc();
    return gSize;
}
inline uint32_t ReaderBytes(svcfx::Obj *, uint32_t *a)
{
    MayThrowSvc();
    const size_t n = (std::min<size_t>)(a[1], gSource.size());
    if (n) std::memcpy(Ptr(a[0]), gSource.data(), n);
    return 0x7f3e2d01; // a bool: only al counts (ReadImage ignores it)
}
inline uint32_t FrameworkService(svcfx::Obj *, uint32_t *a)
{
    MayThrowSvc();
    PutP(Ptr(a[2]), &svcfx::gObjs[3]);
    return 1;
}
inline uint32_t ManagerFind(svcfx::Obj *, uint32_t *a)
{
    const auto *key = static_cast<const uint32_t *>(Ptr(a[0]));
    Ev(key[0]), Ev(key[1]), Ev(key[2]), Ev(Rec(Word(Ptr(a[1]))));
    MayThrowSvc();
    if (gSegmentAnswer) PutP(Ptr(a[1]), &gFakes[1 + gSegmentAnswer]);
    return 1;
}
inline uint32_t PoolOpen(svcfx::Obj *, uint32_t *a)
{
    LogText(static_cast<const char *>(Ptr(a[0])));
    MayThrowSvc();
    return 0x5000 + gPoolHandles++;
}
inline uint32_t Director(svcfx::Obj *, uint32_t *a)
{
    const uint32_t out = Word(Ptr(a[2]));
    Ev(Rec(out));
    MayThrowSvc();
    uint32_t answer = gDirectorAnswers[gDirectorCalls++ % 64];
    if (gLifeDirector) {
        bool counted = out == 0;
        for (unsigned i = 0; i < kCounted; ++i) counted |= out == P(gCounted[i]);
        if (answer == kDecline && !counted) answer = P(gCounted[gDirectorCalls % 4]);
    }
    if (answer != kDecline) PutP(Ptr(a[2]), Ptr(answer));
    return 0x80004002u + gDirectorCalls;
}
inline void LogDirectorFramework() { Ev(evDirector); }

// Plugs the services in (both sides): the cells, the slots, the counters.
inline void SetServices()
{
    svcfx::Obj &reader = svcfx::gObjs[1], &framework = svcfx::gObjs[2], &manager = svcfx::gObjs[3],
               &pool = svcfx::gObjs[4], &director = svcfx::gObjs[0];
    reader.Set(26, "x", 0, &ReaderType);
    reader.Set(22, "x", 0, &ReaderString);
    reader.Set(10, "", 0, &ReaderSize);
    reader.Set(15, "pd", 0, &ReaderBytes);
    framework.Set(5, "ddx", 0, &FrameworkService);
    manager.Set(34, "xp", 0, &ManagerFind);
    pool.Set(5, "xd", 0, &PoolOpen);
    pool.Set(6, "d");
    pool.Set(7, "d");
    director.Set(3, "ddx", 0, &Director);
    gTypeCalls = 0, gPoolHandles = 0, gDirectorCalls = 0;
    svcfx::gOnDirectorFramework = &LogDirectorFramework;
}

// The scope: evfx's (allocators, deletes, the pool globals), our NewStub over both operator news, our delete[] to
// a recorded delete when it is not folded into delete, the service cells.
struct Scope : evfx::Scope {
    shape::CodePatch newImage2{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch newOurs2{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                              reinterpret_cast<const void *>(&NewStub)};
    std::optional<shape::CodePatch> arrayDeleteOurs;
    svcfx::Globals globals;
    Scope()
    {
        void *const ours = reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete[]));
        if (ours != reinterpret_cast<void *>(static_cast<void (*)(void *)>(&::operator delete)) &&
            ours != reinterpret_cast<void *>(&anfx::ArrayDeleteStub))
            arrayDeleteOurs.emplace(ours, reinterpret_cast<const void *>(&anfx::ArrayDeleteStub));
        // side blocks (anfx::SideBlock, lane 261121b): the same addresses on both sides. anim_res_build sizes its blocks
        // from BlockSize (what NewStub recorded), not _msize, so it no longer needs heap blocks. evfx::Scope set the flag; kept
        // here so a test that clears it does so knowingly
        anfx::gSideBlocks = true;
        globals.Set(kPoolCell, &svcfx::gObjs[4]);
        globals.Set(kFrameworkCell, &svcfx::gObjs[2]);
        svcfx::gFrameworkIndex = 0;
        svcfx::gRanges.reserve(256);
    }
    ~Scope() { svcfx::gOnDirectorFramework = nullptr; }
};

// ---- the image builder ----
template <class T> T Load(const uint8_t *p)
{
    T v;
    std::memcpy(&v, p, sizeof(T));
    return v;
}
template <class T> void Store(std::vector<uint8_t> &b, size_t at, T v) { std::memcpy(b.data() + at, &v, sizeof(T)); }

// Which dimension a case takes to its limit (0x8000..0xffff, or 255 for a record's chains).
enum class Big { none, records, events, elements, chains, targets, keys };
struct Shape {
    uint32_t vb = 6; // the layout version (0-2: no elements, 3-5: 0x3c elements, 6+: 0x18 elements)
    Big big = Big::none;
    bool v3High = false;   // layout 3: one component's count word with bits 16-17 set (its keys 1-3 MB on)
    bool longText = false; // one event key (not the last) with a text of 0x8000 bytes or more
};
inline unsigned gBuilt = 0; // what Build placed: 1 the v3 count word with high bits, 2 the long text before another
inline unsigned gBigCount = 0; // a big dimension's exact count (lane 261120e: 0x7fff / 0x8000 / 0xffff); 0: drawn

inline void Fill(std::mt19937 &rng, std::vector<uint8_t> &b, size_t at, size_t n)
{
    for (size_t i = 0; i < n; ++i) b[at + i] = uint8_t(rng());
}
inline void PutName(std::mt19937 &rng, std::vector<uint8_t> &b, size_t &at, unsigned length)
{
    for (unsigned i = 0; i < length; ++i) b[at + i] = uint8_t(0x20 + rng() % 0x5f);
    b[at + length] = 0;
    at += length + 1;
}
inline unsigned Small(std::mt19937 &rng, unsigned most) { return rng() % 3 == 0 ? 0 : rng() % (most + 1); }

// An image of layout version `s.vb`. Sizes stay under 6 MB.
inline std::vector<uint8_t> Build(std::mt19937 &rng, const Shape &s)
{
    gBuilt = 0;
    const bool elements = s.vb >= 3, wide = s.vb >= 3 && s.vb <= 5;
    const unsigned drawnN = 0x8000 + rng() % 0x8000, bigN = gBigCount ? gBigCount : drawnN;
    const unsigned R = s.big == Big::records ? bigN : 1 + Small(rng, 4) - (rng() % 6 == 0 ? 1 : 0) * 1;
    const unsigned E = !elements && s.vb < 3 ? 0 : s.big == Big::events ? bigN : Small(rng, 4);
    const unsigned L1 = rng() % 4 ? rng() % 12 : rng() % 256, L2 = rng() % 4 ? rng() % 12 : rng() % 256;
    const unsigned bigRecord = R ? rng() % R : 0;
    std::vector<unsigned> K(R), C(R), NL(R);
    for (unsigned i = 0; i < R; ++i) {
        const bool many = s.big == Big::records;
        K[i] = many ? (rng() % 64 == 0) : Small(rng, 3);
        C[i] = s.vb < 3 ? 0 : many ? (rng() % 64 == 0) : Small(rng, 2);
        NL[i] = many ? rng() % 3 : rng() % 5 ? rng() % 10 : rng() % 0x200;
    }
    if (R && s.big == Big::elements) K[bigRecord] = bigN;
    if (R && s.big == Big::chains && s.vb >= 3) C[bigRecord] = 200 + rng() % 56;
    if (R && (s.big == Big::targets || s.big == Big::keys) && s.vb >= 3 && C[bigRecord] == 0 && s.big == Big::targets)
        C[bigRecord] = 1;
    if (R && s.big == Big::keys && elements && K[bigRecord] == 0) K[bigRecord] = 1;

    std::vector<uint8_t> b(0x40 + 2 * 256 + 8);
    Fill(rng, b, 0, 0x40);
    Store<uint16_t>(b, 2, uint16_t(R));
    Store<uint16_t>(b, 4, uint16_t(E));
    b[6] = uint8_t(L2);
    b[7] = rng() % 3 ? 0 : uint8_t(rng());
    const unsigned band = rng() % 3;
    const uint32_t id = band == 0 ? rng() % 0xb : band == 1 ? 0xb + rng() % 0x13 : 0x1e + rng() % 0xe2;
    uint32_t flags = rng();
    flags = (flags & 0x0000ffffu) | id << 16 | L1 << 24;
    if (rng() % 4 == 0) flags = (flags & 0xff000fffu) | (rng() & 0xfff) << 12; // the new layout's bits 12-23
    Store<uint32_t>(b, 8, flags);
    for (unsigned off = 0xc; off < 0x1c; off += 4) Store<uint32_t>(b, off, rng() % 0x10000);
    size_t at = 0x40;
    PutName(rng, b, at, L1);
    PutName(rng, b, at, L2);
    at += (L1 - 2 + L2) & 3;
    auto grow = [&](size_t n) {
        if (b.size() < at + n) b.resize(at + n);
    };
    // The records.
    grow(size_t(R) * 0x1c);
    const size_t records = at;
    for (unsigned i = 0; i < R; ++i, at += 0x1c) {
        Fill(rng, b, at, 0x1c);
        Store<uint16_t>(b, at + 0xa, uint16_t(K[i]));
        b[at + 0xc] = uint8_t(C[i]);
        Store<uint16_t>(b, at + 0xe, uint16_t(NL[i]));
    }
    uint32_t sum = 0;
    for (unsigned i = 0; i < R; ++i) {
        grow(NL[i] + 1);
        PutName(rng, b, at, NL[i]);
        sum += NL[i] + 1;
    }
    at += int32_t(sum) % 4;
    if (!elements) {
        b.resize(at + rng() % 8);
        return b;
    }
    // The elements.
    struct El {
        size_t at;
        unsigned comps;
        unsigned lengths[3];
    };
    std::vector<El> els;
    for (unsigned i = 0; i < R; ++i)
        for (unsigned j = 0; j < K[i]; ++j) {
            El e{at, 0, {}};
            const unsigned most = wide ? (s.big == Big::keys ? 3 : 4) : 7;
            e.comps = s.big == Big::elements ? (rng() % 16 == 0) : Small(rng, most);
            const size_t size = wide ? 0x3c : 0x18;
            grow(size);
            Fill(rng, b, at, size);
            if (wide) {
                for (unsigned n = 0; n < 3; ++n) {
                    e.lengths[n] = s.big == Big::elements ? rng() % 2 : rng() % 6 ? rng() % 9 : rng() % 0x100;
                    Store<uint16_t>(b, at + 0xc + 2 * n, uint16_t(e.lengths[n]));
                }
                Store<uint32_t>(b, at + 0x24, els.size() < 64 ? Drawn(rng()) : rng() % 0x10000); // few drawn words (norm_words.h)
                b[at + 0x37] = uint8_t(e.comps);
            } else {
                e.lengths[0] = s.big == Big::elements ? rng() % 2 : rng() % 6 ? rng() % 12 : rng() % 0x100;
                Store<uint32_t>(b, at + 0x10, (Load<uint32_t>(b.data() + at + 0x10) & 0x1fffffffu) | e.comps << 29);
            }
            els.push_back(e);
            at += size;
        }
    sum = 0;
    for (El &e : els) {
        if (wide) {
            for (unsigned n = 0; n < 3; ++n) {
                grow(e.lengths[n] + 1);
                PutName(rng, b, at, e.lengths[n]);
                sum += e.lengths[n] + 1;
            }
        } else {
            grow(e.lengths[0] + 1);
            for (unsigned n = 0; n < e.lengths[0]; ++n) b[at + n] = uint8_t(1 + rng() % 255);
            b[at + e.lengths[0]] = 0;
            at += e.lengths[0] + 1;
            sum += e.lengths[0] + 1;
        }
    }
    at += int32_t(sum) % 4;
    // The components, then their keys.
    std::vector<uint32_t> bytes;
    bool bigDone = false;
    for (El &e : els)
        for (unsigned k = 0; k < e.comps; ++k) {
            grow(8);
            Fill(rng, b, at, 8);
            uint32_t desc, n;
            const bool big = s.big == Big::keys && !bigDone && rng() % 2;
            const unsigned count = big ? bigN : rng() % 5 ? rng() % 6 : rng() % 0x40;
            bigDone |= big;
            if (s.vb == 3) {
                desc = count, n = count << 4;
                if (s.v3High && !(gBuilt & 1)) desc |= (1 + rng() % 3) << 16, gBuilt |= 1;
            } else if (wide) {
                const uint32_t index = rng() % 5 ? rng() % 3 : 3;
                desc = (rng() & 0xfffc0000u) | index << 16 | count;
                n = count * (index == 0 ? 4 : index == 1 ? 6 : index == 2 ? 8 : 0);
            } else {
                const uint32_t type = rng() % 4 ? rng() % 0x13 : rng() % 0x20;
                desc = (rng() & 0xffe00000u) | type << 16 | count;
                n = count * animfx::V6KeyBytes(type);
            }
            Store<uint32_t>(b, at, desc);
            bytes.push_back(n);
            at += 8;
        }
    for (uint32_t n : bytes) {
        grow(n);
        Fill(rng, b, at, n);
        at += n;
    }
    // The chains, then their targets.
    std::vector<unsigned> targets;
    for (unsigned i = 0; i < R; ++i)
        for (unsigned j = 0; j < C[i]; ++j) {
            grow(0x46);
            Fill(rng, b, at, 0x46);
            const unsigned T = s.big == Big::targets && i == bigRecord && j == 0 ? bigN : Small(rng, 3);
            Store<uint16_t>(b, at + 0xa, uint16_t(T));
            Store<uint32_t>(b, at + 0x16, targets.size() < 64 ? Drawn(rng()) : rng() % 0x10000);
            targets.push_back(T);
            at += 0x46;
        }
    for (unsigned T : targets) {
        grow(size_t(T) * 0x2b);
        Fill(rng, b, at, size_t(T) * 0x2b);
        at += size_t(T) * 0x2b;
    }
    // The event keys, then their texts.
    std::vector<unsigned> lengths;
    grow(size_t(E) * 0xe);
    for (unsigned i = 0; i < E; ++i, at += 0xe) {
        Fill(rng, b, at, 0xe);
        unsigned n = s.big == Big::events ? rng() % 3 : rng() % 5 ? rng() % 20 : rng() % 0x400;
        if (s.longText && i + 1 < E && !(gBuilt & 2)) n = 0x8000 + rng() % 0x8000, gBuilt |= 2;
        Store<uint16_t>(b, at + 8, uint16_t(n));
        lengths.push_back(n);
    }
    for (unsigned n : lengths) {
        grow(n + 1);
        PutName(rng, b, at, n);
    }
    b.resize(at + (rng() % 4 ? 0 : rng() % 16));
    (void)records;
    return b;
}

// A pointer into (or just past) the block as its offset under its own tag (the block's dump and the object's block
// fields), anything else as Rec has it.
constexpr uint32_t kBlockRec = 0x7b000000u;
inline uint32_t BlockRec(uint32_t v, const void *block, size_t length)
{
    if (block && v - P(block) <= length) return kBlockRec + (v - P(block));
    return Rec(v);
}

// ---- the walker: ReadImage's walk over the block's bytes (the source's first `size` bytes, zero after) ----
constexpr uint32_t kDataMark = 0x80000000u; // on a mark: the word is no pointer into the block
struct Walk {
    std::vector<uint32_t> marks; // offsets of the words ReadImage writes (pointers, translated ids, chain objects)
    uint64_t reach = 0x40;       // how far it reads or writes
    unsigned director = 0;       // director calls
    unsigned chains = 0;
    bool ok = false;
};
constexpr uint64_t kWalkLimit = 6u << 20;

inline bool WalkImage(const std::vector<uint8_t> &block, uint32_t v, Walk &w)
{
    w = Walk{};
    auto rd = [&](uint64_t at, unsigned n) -> uint32_t {
        w.reach = (std::max)(w.reach, at + n);
        uint32_t x = 0;
        for (unsigned i = 0; i < n; ++i)
            if (at + i < block.size()) x |= uint32_t(block[size_t(at + i)]) << 8 * i;
        return x;
    };
    auto mark = [&](uint64_t at) {
        w.marks.push_back(uint32_t(at));
        w.reach = (std::max)(w.reach, at + 4);
    };
    auto markData = [&](uint64_t at) { // a word that is no pointer into the block (the director's object, an id)
        mark(at);
        w.marks.back() |= kDataMark;
    };
    auto over = [&](uint64_t cur) { return cur > kWalkLimit; };
    for (uint32_t off : {0xcu, 0x10u, 0x14u, 0x18u}) mark(off);
    const uint32_t L1 = rd(0xb, 1), L2 = rd(6, 1), R = rd(2, 2), E = rd(4, 2);
    uint64_t cur = 0x40 + L1 + 1 + L2 + 1 + ((L1 - 2 + L2) & 3);
    const uint64_t records = cur;
    for (uint32_t i = 0; i < R; ++i, cur += 0x1c) mark(cur), mark(cur + 4);
    uint32_t sum = 0;
    for (uint32_t i = 0; i < R; ++i) {
        mark(records + 0x1c * i + 0x18);
        const uint32_t n = rd(records + 0x1c * i + 0xe, 2);
        cur += n + 1, sum += n + 1;
    }
    cur += int64_t(int32_t(sum) % 4);
    if (v < 3) {
        for (uint32_t i = 0; i < R; ++i)
            if (rd(records + 0x1c * i + 0xc, 1)) return false; // chains at null
        if (E) return false;                                    // event keys at null
        w.reach = (std::max)(w.reach, cur);
        w.ok = true;
        return true;
    }
    const bool wide = v <= 5;
    const uint64_t stride = wide ? 0x3c : 0x18;
    std::vector<uint64_t> first(R);
    for (uint32_t i = 0; i < R; ++i) {
        const uint64_t rec = records + 0x1c * i;
        mark(rec + 0x10);
        first[i] = cur;
        const uint32_t K = rd(rec + 0xa, 2);
        for (uint32_t j = 0; j < K; ++j, cur += stride) {
            mark(cur), mark(cur + 4);
            if (wide) markData(cur + 0x24), rd(cur + 0x24, 4), ++w.director;
            if (over(cur)) return false;
        }
    }
    sum = 0;
    for (uint32_t i = 0; i < R; ++i) {
        const uint32_t K = rd(records + 0x1c * i + 0xa, 2);
        for (uint32_t j = 0; j < K; ++j) {
            const uint64_t e = first[i] + stride * j;
            if (wide) {
                const uint32_t l0 = rd(e + 0xc, 2), l1 = rd(e + 0xe, 2), l2 = rd(e + 0x10, 2);
                mark(e + 0x28), mark(e + 0x2c), mark(e + 0x30);
                cur += l0 + l1 + l2 + 3, sum += l0 + l1 + l2 + 3;
            } else {
                mark(e + 0xc);
                uint32_t n = 0;
                while (rd(cur + n, 1)) {
                    ++n;
                    if (over(cur + n)) return false;
                }
                rd(cur + n, 1);
                cur += n + 1, sum += n + 1;
            }
            if (over(cur)) return false;
        }
    }
    cur += int64_t(int32_t(sum) % 4);
    std::vector<std::vector<uint64_t>> comps(R);
    for (uint32_t i = 0; i < R; ++i) {
        const uint32_t K = rd(records + 0x1c * i + 0xa, 2);
        for (uint32_t j = 0; j < K; ++j) {
            const uint64_t e = first[i] + stride * j;
            mark(e + (wide ? 0x38 : 0x14));
            comps[i].push_back(cur);
            cur += 8ull * (wide ? rd(e + 0x37, 1) : rd(e + 0x10, 4) >> 29);
            if (over(cur)) return false;
        }
    }
    for (uint32_t i = 0; i < R; ++i) {
        const uint32_t K = rd(records + 0x1c * i + 0xa, 2);
        for (uint32_t j = 0; j < K; ++j) {
            const uint64_t e = first[i] + stride * j;
            const uint32_t count = wide ? rd(e + 0x37, 1) : rd(e + 0x10, 4) >> 29;
            for (uint32_t k = 0; k < count; ++k) {
                const uint64_t c = comps[i][j] + 8ull * k;
                mark(c + 4);
                const uint32_t desc = rd(c, 4);
                uint64_t n;
                if (v == 3) n = uint32_t(desc << 4);
                else if (wide) {
                    const uint32_t index = desc >> 16 & 3;
                    n = uint64_t(desc & 0xffff) * (index == 0 ? 4 : index == 1 ? 6 : index == 2 ? 8 : 0);
                } else n = uint64_t(desc & 0xffff) * animfx::V6KeyBytes(desc >> 16 & 0x1f);
                cur += n;
                if (over(cur)) return false;
            }
        }
    }
    std::vector<uint64_t> chains;
    for (uint32_t i = 0; i < R; ++i) {
        const uint64_t rec = records + 0x1c * i;
        mark(rec + 0x14);
        const uint32_t C = rd(rec + 0xc, 1);
        for (uint32_t j = 0; j < C; ++j, cur += 0x46) {
            mark(cur), mark(cur + 4), markData(cur + 0x16), rd(cur + 0x16, 4);
            ++w.director, ++w.chains;
            chains.push_back(cur);
            if (over(cur)) return false;
        }
    }
    for (uint64_t ch : chains) {
        mark(ch + 0x42);
        const uint32_t T = rd(ch + 0xa, 2);
        for (uint32_t t = 0; t < T; ++t, cur += 0x2b) mark(cur), mark(cur + 4);
        if (over(cur)) return false;
    }
    const uint64_t keys = cur;
    for (uint32_t i = 0; i < E; ++i, cur += 0xe) mark(cur);
    for (uint32_t i = 0; i < E; ++i) {
        mark(keys + 0xe * i + 0xa);
        cur += rd(keys + 0xe * i + 8, 2) + 1;
    }
    if (over(cur)) return false;
    w.reach = (std::max)(w.reach, cur);
    w.ok = true;
    return true;
}

// The block as the image source zero-extended to `size` bytes (what GetVoid leaves in a zeroed block).
inline std::vector<uint8_t> BlockBytes(const std::vector<uint8_t> &source, uint32_t size)
{
    std::vector<uint8_t> block(source.begin(), source.begin() + (std::min<size_t>)(source.size(), size));
    return block;
}

// ---- dumps ----
// vtpair::ToGame through a table made once: ToGame walks every registered pair, and a big image has 0x8000 marks.
inline uint32_t PairedGameWord(uint32_t w)
{
    static const std::unordered_map<uint32_t, uint32_t> gameWord = [] {
        const difftest::NotCounted notCounted;
        std::unordered_map<uint32_t, uint32_t> words;
        size_t n = 0;
        const vtpair::Pair *pairs = vtpair::Pairs(n);
        for (size_t i = 0; i < n; ++i) words.emplace(pairs[i].ours, pairs[i].game); // the first pair of a table, as ToGame
        return words;
    }();
    const auto it = gameWord.find(w);
    return it == gameWord.end() ? w : it->second;
}
// The block: the marks' words as records (kUnchanged when still the source's bytes), the rest bytes packed.
inline void DumpBlock(Blob &b, const uint8_t *block, size_t length, const std::vector<uint8_t> &source,
                      const std::vector<uint32_t> &marks)
{
    std::vector<uint8_t> isMark(length + 4, 0);
    for (uint32_t m : marks)
        if ((m & ~kDataMark) < length) isMark[m & ~kDataMark] = m & kDataMark ? 2 : 1;
    b.push_back(0xb10c0000u), b.push_back(uint32_t(length));
    size_t i = 0;
    while (i < length) {
        if (isMark[i] && i + 4 <= length) {
            const uint32_t v = Word(block + i);
            uint32_t was = 0;
            for (unsigned k = 0; k < 4; ++k)
                if (i + k < source.size()) was |= uint32_t(source[i + k]) << 8 * k;
            // A pointer mark's word into the block is its offset, whatever drawn word it may equal (thousands of
            // pointers against the drawn registry would make a one-sided raw word); a data mark's drawn word stays
            // as it is first (the director's answer), and only then may be a block pointer (the leftover classOut).
            // An element's vtable word that is one of our classes' is recorded as the image's (KeyVtWord).
            const bool drawnFirst = isMark[i] == 2 && normwords::IsDrawn(v);
            const uint32_t mapped = PairedGameWord(KeyVtWord(v));
            b.push_back(mapped == was ? kUnchanged : drawnFirst ? v : BlockRec(mapped, block, length));
            i += 4;
            continue;
        }
        uint32_t w = 0;
        unsigned k = 0;
        for (; k < 4 && i < length && !(isMark[i] && k); ++k, ++i) w |= uint32_t(block[i]) << 8 * k;
        b.push_back(w);
    }
}

// The object's words: pointers as records, the rest as they are; then the fakes' counts.
// With `block`, the block fields (+0x44..+0x50) as BlockRec has them.
inline void DumpObject(Blob &b, const uint8_t *obj, bool shifted = false, const void *block = nullptr,
                       size_t blockLength = 0)
{
    static constexpr uint32_t kPointers[] = {0, 0x1c, 0x24, 0x2c, 0x30, 0x38, 0x44, 0x48, 0x4c, 0x50, 0x58};
    const uint32_t size = shifted ? 0x60 : 0x5c;
    b.push_back(0x0b1ec700u);
    for (uint32_t off = 0; off < size; off += 4) {
        bool pointer = std::find(std::begin(kPointers), std::end(kPointers), off) != std::end(kPointers);
        if (shifted && off == 0x5c) pointer = true;
        const uint32_t w = Word(obj + off);
        const bool blockField = !shifted && off >= 0x44 && off <= 0x50;
        b.push_back(!pointer ? w : blockField ? BlockRec(w, block, blockLength) : Rec(ResVtWord(w)));
    }
}
inline void DumpCounts(Blob &b)
{
    for (unsigned i = 0; i < 5; ++i) b.push_back(uint32_t(svcfx::gObjs[i].refs));
    DumpRefs(b);
}

} // namespace arfx
