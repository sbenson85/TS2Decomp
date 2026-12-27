#pragma once
// Shared fixture of the locomotion difftests (lane 261119e, rows AN-4d and AN-4e): tests/anim_loco_cycle.cpp and
// tests/anim_loco_cycle_play.cpp (cLocoCycle), tests/anim_loco_set*.cpp (cLocoSet).
//   - built on tests/anim_paths_fixture.h (read only; its pools, fakes, area and float draws), with its own object
//     helpers (objects up to 0x100 bytes: cLocoCycle is 0xa8);
//   - the object is a registered heap block; its words are drawn and noted as laid (a word still as laid compares raw
//     unless laid as a pointer, a changed one as a record);
//   - fakes are interfaces: their `id` word is a vbptr (gItemVbt, laid by MakeItems), word 1 and word 2 each leading to
//     the fake itself or to another fake (drawn), so a receiver reached through the vbtable is checked by the fake
//     that logs the call; each fake's vtable is extended past slot 31 (32 answered as 20, 35 as 21, 55 as 22);
//   - the pool of cLocoCycle (0x1067bcc..0x1067bd8) is saved and restored around a test, with ptfx's.
#include "anim_paths_fixture.h"
#include "sg/SGUtilities.h"
#include "sg/cLocoCycle.h"
#include "sg/cLocoSet.h"

#include <bit>
#include <cmath>
#include <utility>

// ---- cLocoSet's tables (lane 261123c, real C++ inheritance) ----
// Our compiler's vtables and vbtables, each recorded as the image's table of the same face (tests/vtable_faces.h): an
// object our constructor or destructor stamped compares with one the image's stamped, and a table at the wrong face
// does not.
#define LCFX_SET_TABLES(X)                                                                                              \
    X(LsVt, "??_7cLocoSet@nGZSceneDBAnim@@6B@", 0xe65b20)                                                               \
    X(LsUnknownVt, "??_7cLocoSet@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe65b28)                                           \
    X(LsFaceVt, "??_7cLocoSet@nGZSceneDBAnim@@6BcILocoSet@1@@", 0xe65b38)                                               \
    X(LsVbt, "??_8cLocoSet@nGZSceneDBAnim@@7B01@@", 0xe65b80)                                                           \
    X(LsFaceVbt, "??_8cLocoSet@nGZSceneDBAnim@@7BcILocoSet@1@@", 0xe65b8c)
VTFACES_TABLES(LCFX_SET_TABLES);

// ---- cLocoCycle's tables (lane 261214zh, real C++ inheritance) ----
#define LCFX_CYCLE_TABLES(X)                                                                                            \
    X(LcVt, "??_7cLocoCycle@nGZSceneDBAnim@@6B@", 0xe65980)                                                             \
    X(LcUnknownVt, "??_7cLocoCycle@nGZSceneDBAnim@@6BcIGZUnknown@@@", 0xe6598c)                                         \
    X(LcFaceVt, "??_7cLocoCycle@nGZSceneDBAnim@@6BcILocoCycle@1@@", 0xe6599c)                                           \
    X(LcVbt, "??_8cLocoCycle@nGZSceneDBAnim@@7B01@@", 0xe65a94)                                                         \
    X(LcFaceVbt, "??_8cLocoCycle@nGZSceneDBAnim@@7BcILocoCycle@1@@", 0xe65aa0)
VTFACES_TABLES(LCFX_CYCLE_TABLES);

namespace lcfx {

using namespace evfx;
using blfx::AreaWord;
using blfx::DrawBits;
using blfx::DumpArea;
using blfx::EdgeBits;
using blfx::FillArea;
using blfx::FpMode;
using blfx::IsNaN;
using blfx::kModes;
using blfx::Rounding;
using ptfx::DumpPathPool;
using ptfx::gItemVbt;
using ptfx::MakeItems;
using ptfx::SetPathPool;

constexpr uint32_t kCyclePool = 0x1067bcc;

// The cycle pool's globals saved and restored (alone around ptfx's pool tests, which make their own scope).
struct CyclePoolSave {
    uint32_t pool[4];
    CyclePoolSave()
    {
        for (uint32_t i = 0; i < 4; ++i) pool[i] = *GameAddress<uint32_t>(kCyclePool + 4 * i);
    }
    ~CyclePoolSave()
    {
        for (uint32_t i = 0; i < 4; ++i) *GameAddress<uint32_t>(kCyclePool + 4 * i) = pool[i];
    }
};
struct LocoScope : ptfx::PathScope, CyclePoolSave {};

// ---- the object under test ----
// A word that is one of our real C++ classes' tables as the image's (else the word): cLocoSet's, then blfx's.
inline uint32_t VtWord(uint32_t w)
{
    return VTFACES_MAP(LCFX_CYCLE_TABLES, w, VTFACES_MAP(LCFX_SET_TABLES, w, blfx::VtWord(w)));
}
// A torn table word: a table stored, then its low half overwritten by a 16-bit member store (the constructor as a
// base, a moved vbtable putting the cIGZUnknown on +0x24, where both compilers store the flags after the tables). Its
// high half, when it is one of our tables' high half, becomes the image table's, the low half kept: the stored order
// still compares (a member stored before the table leaves a whole table word, a table never stored leaves filler).
// This corrects the mapping, which could only map whole words; it does not relax what either side must store.
#define LCFX_TORN_(n, sym, rva)                                                                                         \
    if ((w_ >> 16) == (uint32_t(uintptr_t(&VTF_##n)) >> 16))                                                            \
        return (uint32_t(uintptr_t(GameAddress<void>(rva))) & 0xffff0000u) | (w_ & 0xffffu);
inline uint32_t VtWordTorn(uint32_t w)
{
    const uint32_t whole = VtWord(w);
    if (whole != w) return whole;
    return [&](uint32_t w_) -> uint32_t {
        LCFX_SET_TABLES(LCFX_TORN_)
        return w_;
    }(w);
}
#undef LCFX_TORN_
constexpr uint32_t kMaxObject = 0x100;
inline uint8_t *gObject = nullptr;
inline uint32_t gObjectBytes = 0;
inline uint32_t gLaid[kMaxObject / 4];
inline bool gLaidPointer[kMaxObject / 4];

inline void Note(const uint8_t *p, uint32_t bytes, bool pointer = false)
{
    for (uint32_t i = 0; i < bytes; i += 4) {
        const uint8_t *const w = p + i;
        if (w < gObject || w + 4 > gObject + gObjectBytes) continue;
        gLaid[(w - gObject) / 4] = Word(w), gLaidPointer[(w - gObject) / 4] = pointer;
    }
}
inline void Lay(uint8_t *at, uint32_t value, bool pointer = false,
                const std::source_location &where = std::source_location::current())
{
    Put(at, pointer ? value : Drawn(value, where)); // a value laid as data is registered (normwords::Drawn) wherever it goes
    Note(at, 4, pointer);
}
inline void LayP(uint8_t *at, const void *p) { Lay(at, P(p), true); }
// A new heap block of `bytes` (registered alike on both sides), its words drawn.
inline uint8_t *PlaceObject(std::mt19937 &fill, uint32_t bytes)
{
    uint8_t *at = nullptr;
    Building([&] { at = static_cast<uint8_t *>(NewStub(bytes)); });
    gObject = at, gObjectBytes = bytes;
    for (uint32_t i = 0; i < bytes; i += 4) Lay(at + i, fill());
    return at;
}
inline void DumpObject(Blob &b)
{
    for (uint32_t i = 0; i < gObjectBytes; i += 4) {
        const uint32_t w = Word(gObject + i);
        b.push_back(w == gLaid[i / 4] && !gLaidPointer[i / 4] ? w : Rec(VtWordTorn(w)));
    }
}

// ---- the fakes ----
inline void *gLcExtVt[kFakes][64];
// The fakes' vbtables (word 1 and word 2 each the fake itself or another, drawn), then their vtables extended. Call
// after the case's Set()s: the extension copies the table as it is.
inline void MakeLocoFakes(std::mt19937 &rng, bool spread)
{
    MakeItems();
    for (unsigned i = 0; i < kFakes; ++i)
        for (unsigned w = 1; w <= 2; ++w) {
            const unsigned to = spread && rng() % 3 == 0 ? rng() % kFakes : i;
            gItemVbt[i][w] = int32_t(P(&gFakes[to]) - P(&gFakes[i].id));
        }
}
inline void ExtendAll()
{
    for (unsigned i = 0; i < kFakes; ++i) {
        Fake &f = gFakes[i];
        void **const t = gLcExtVt[i];
        for (unsigned s = 0; s < 64; ++s) t[s] = s < kFakeSlots ? f.table[s] : detail::gGen[0][5];
        t[32] = f.table[20], t[35] = f.table[21], t[55] = f.table[22];
        f.vt = t;
    }
}
inline void StartLoco()
{
    StartSide();
    svcfx::AddRange(gLcExtVt, sizeof(gLcExtVt), 0x14000000);
    svcfx::AddRange(ptfx::gItemVbt, sizeof(ptfx::gItemVbt), 0x15000000);
}
// A fake's cIGZUnknown (word 1) as the code reaches it: where its Release lands.
inline Fake *UnknownOf(const Fake *f)
{
    return reinterpret_cast<Fake *>(const_cast<uint8_t *>(reinterpret_cast<const uint8_t *>(&f->id)) +
                                    gItemVbt[f - gFakes][1]);
}

// A primary slot 0 that only logs (a deleting destructor's call), returning `self`.
inline void *__fastcall LoggedDelete(void *self, void *, uint32_t flags)
{
    Ev(evCall), Ev(0x777), Ev(Rec(P(self))), Ev(flags);
    return self;
}

// gMutate helpers: on the `gMutateAt`th fake call (1-based), the word at `gMutateWord` set to `gMutateValue`.
inline unsigned gMutateCount = 0, gMutateAt = 0;
inline uint8_t *gMutateWord = nullptr, *gMutateWord2 = nullptr; // the second, when set, at the same call
inline uint32_t gMutateValue = 0, gMutateValue2 = 0;
inline void MutateOnce()
{
    if (++gMutateCount != gMutateAt) return;
    if (gMutateWord) Put(gMutateWord, gMutateValue), Ev(evMutate);
    if (gMutateWord2) Put(gMutateWord2, gMutateValue2), Ev(evMutate);
}
inline void ArmMutate(unsigned at, uint8_t *word, uint32_t value, uint8_t *word2 = nullptr, uint32_t value2 = 0)
{
    gMutateCount = 0, gMutateAt = at, gMutateWord = word, gMutateValue = value;
    gMutateWord2 = word2, gMutateValue2 = value2;
    gMutate = at ? &MutateOnce : nullptr;
}

// ---- nGZSceneGraph::AttachAnimation (0xae1f50) stood in on both sides: every argument logged (the placement's seven
// words, not its address; the floats as words, so a signalling NaN stays one), *out set to gAttachOut (AddRef'd, not logged), then a throw when gAttachThrow ----
inline void *gAttachOut = nullptr;
inline bool gAttachThrow = false;
inline bool __cdecl StandAttach(void **out, void *target, void *scene, const void *placement, void *animation,
                                int32_t now, int32_t start, uint32_t a7, uint32_t a8, uint32_t a9, uint32_t a10,
                                uint32_t a11, void *blend, uint32_t a13, uint32_t a14, uint32_t a15, uint32_t a16,
                                uint32_t a17, uint32_t a18, void *a19, uint32_t a20, uint32_t a21)
{
    Ev(evCall), Ev(0xa77ac4), Ev(*out ? Rec(P(*out)) : 0);
    Ev(Rec(P(target))), Ev(Rec(P(scene))), Ev(Rec(P(placement))), Ev(Rec(P(animation)));
    Ev(uint32_t(now)), Ev(uint32_t(start)), Ev(a7), Ev(a8), Ev(a9), Ev(a10), Ev(a11);
    Ev(Rec(P(blend))), Ev(a13), Ev(a14), Ev(a15), Ev(a16);
    if (a17)
        for (unsigned i = 0; i < 7; ++i) Ev(Word(Ptr(a17 + 4 * i)));
    Ev(Rec(a18)), Ev(Rec(P(a19))), Ev(Rec(a20)), Ev(a21);
    *out = gAttachOut;
    if (gAttachOut) ++static_cast<Fake *>(gAttachOut)->refs;
    if (gAttachThrow) {
        Ev(evThrow);
        throw 7;
    }
    return true;
}
struct AttachScope {
    shape::StandIn attach{0xae1f50, &nGZSceneGraph::AttachAnimation, &StandAttach};
};

// ---- cLocoSet (tests/anim_loco_set.cpp, tests/anim_loco_set_add.cpp) ----
// Cycles are fakes 0..9: slot 38 (the kind) answered as slot 23 (Set(23, "", kind)); slots 40, 44 and 45 (floats on
// the x87 stack) logged as slots 24, 25 and 26 and answering the doubles gLcSt[fake][0..2] (each a float's value). Fake 10 is the set's own face
// when the vbtable's word 2 leads there ("fake face"): slots
// 14 (the count), 5 (an entry's cycle, or another fake past the end), 7 (indices going up, bounded by the size) and
// 15 (logged as slot 27, answering gLcSt[10][3]).
// Since lane 261123c cLocoSet is a real C++ class: our side's bodies are the hook rows' adapters (cLocoSetAdapters),
// and our compiler's tables, where our constructor or destructor stores them, are recorded as the image's of the same
// face (LCFX_SET_TABLES above).
using nGZSceneDBAnim::cLocoSet;
using nGZSceneDBAnim::cLocoSetAdapters;
using nGZSceneDBAnim::cLocoSetEntries;
using nGZSceneDBAnim::cLocoSetEntry;

constexpr uint32_t kSetVbt = 0xe65b80, kSetFaceVbt = 0xe65b8c, kSetUnknownVt = 0xe65b28, kSetFaceVt = 0xe65b38;
constexpr uint32_t kSetBytes = cLocoSet::kSize + 0x18; // room for moved subobjects
constexpr unsigned kFaceFake = 10;

inline double gLcSt[kFakes][4];
template <unsigned K> double __fastcall LocoSt(Fake *self, void *)
{
    Dispatch(self, 24 + K, nullptr, 0);
    return gLcSt[self - gFakes][K];
}
// After ExtendAll's: slots 38, 40, 44, 45 (and the face fake's 15).
inline void ExtendSet()
{
    ExtendAll();
    for (unsigned i = 0; i < kFakes; ++i) {
        void **const t = gLcExtVt[i];
        t[38] = gFakes[i].table[23];
        t[40] = reinterpret_cast<void *>(&LocoSt<0>);
        t[44] = reinterpret_cast<void *>(&LocoSt<1>);
        t[45] = reinterpret_cast<void *>(&LocoSt<2>);
    }
    gLcExtVt[kFaceFake][15] = reinterpret_cast<void *>(&LocoSt<3>);
}
inline void SetKind(unsigned fake, uint32_t kind) { gFakes[fake].Set(23, "", kind); }

// A float slot's value, as st0 carries it: always a float (edge values one in three), as the real slots load floats
// from the record. Narrowed by lane 261208i (docs/verification.md, "Documented narrowing"): the named float virtual
// calls cannot carry a wider st0, which the game never produces.
inline double DrawSt(std::mt19937 &rng)
{
    const uint32_t bits = rng() % 3 ? DrawBits(rng) : EdgeBits(rng);
    return double(std::bit_cast<float>(bits));
}

// The face's slots on our side: the image's vtordisp thunk (this - [this - 4]) into the hook rows' adapters.
inline void *SetFace(void *p)
{
    uint8_t *const b = static_cast<uint8_t *>(p);
    return b - int32_t(Word(b - 4));
}
inline void *__fastcall OurSetAt(void *p, void *, int32_t i) { return cLocoSetAdapters::At(SetFace(p), nullptr, i); }
inline int32_t __fastcall OurSetNext(void *p, void *, int32_t kind, int32_t after)
{
    return cLocoSetAdapters::FindNext(SetFace(p), nullptr, kind, after);
}
inline int32_t __fastcall OurSetCount(void *p, void *) { return cLocoSetAdapters::Count(SetFace(p), nullptr); }
inline float __fastcall OurSetLongest100(void *p, void *) { return cLocoSetAdapters::Longest100(SetFace(p), nullptr); }
inline uint32_t __fastcall OurSetAddRef(void *p, void *) { return cLocoSetAdapters::AddRef(SetFace(p), nullptr); }
inline void *__fastcall OurSetDelete(void *p, void *, uint32_t flags)
{
    return cLocoSetAdapters::DeletingDestructor(static_cast<cLocoSet *>(p), nullptr, flags);
}
// gVt[0] the primary (slot 0 logs, or with `realDelete` the deleting destructor: the image's, ours on our side),
// gVt[1] the cIGZUnknown (ours: AddRef), gVt[2] the face (ours: 5, 7, 14, 15).
inline void SetTables(int side, bool realDelete = false)
{
    for (unsigned i = 0; i < 32; ++i) gVt[0][i] = nullptr;
    gVt[0][0] = !realDelete ? reinterpret_cast<void *>(&LoggedDelete)
                : side      ? reinterpret_cast<void *>(&OurSetDelete)
                            : GameAddress<void>(0xa0ced0);
    CopyVt(1, kSetUnknownVt, 3, side, {{1, reinterpret_cast<void *>(&OurSetAddRef)}});
    CopyVt(2, kSetFaceVt, 18, side,
           {{5, reinterpret_cast<void *>(&OurSetAt)},
            {7, reinterpret_cast<void *>(&OurSetNext)},
            {14, reinterpret_cast<void *>(&OurSetCount)},
            {15, reinterpret_cast<void *>(&OurSetLongest100)}});
}

// The set under test (its entries' block) for the fake face's handlers.
inline uint8_t *gSet = nullptr;
inline unsigned gNextStep[8];
inline uint32_t SetSize() { return (Word(gSet + 0x14) - Word(gSet + 0x10)) / 8; }
inline uint32_t SetCycle(uint32_t i) { return Word(Ptr(Word(gSet + 0x10) + 8 * i)); }
inline uint32_t FaceAt(Fake *, unsigned, const uint32_t *a)
{
    return a[0] < SetSize() ? SetCycle(a[0]) : P(&gFakes[a[0] % 10]);
}
inline uint32_t FaceNext(Fake *, unsigned, const uint32_t *a)
{
    const uint32_t next = a[1] + gNextStep[(a[1] + 1) % 8];
    return int32_t(next) >= 0 && next < SetSize() ? next : 0xffffffffu;
}
// The set's face as fake 10 (vbtable word 2 leading there): call after MakeLocoFakes, before ExtendSet.
inline void FakeFace(std::mt19937 &rng, uint32_t count)
{
    Fake &f = gFakes[kFaceFake];
    f.Set(14, "", count);
    f.Set(5, "d", 0, &FaceAt);
    f.Set(7, "dd", 0, &FaceNext);
    for (unsigned &s : gNextStep) s = 1 + rng() % 2;
}

// The set at `self`: vbptr `vbt`, the count and +0xc drawn, the entries (`count` of them, `room` spare; cycles drawn by
// `cycle(i)`, values by `value(i)`), the floats and bytes as given, the subobjects' vtables at their real places
// (vtordisps from the vbtable) and the interface's vbptr.
template <class C, class V>
void LaySet(uint8_t *self, std::mt19937 &fill, const int32_t *vbt, unsigned count, unsigned room, C &&cycle, V &&value)
{
    gSet = self;
    LayP(self, gVt[0]);
    LayP(self + 4, vbt);
    Lay(self + 8, fill() % 4 ? fill() % 5 : fill());
    ptfx::LayVector(self + 0x10, fill, count, room, 8, false,
                    [&](unsigned i, uint32_t j) { return j ? value(i) : cycle(i); });
    Lay(self + 0x28, uint32_t(vbt[1] - 0x28)), LayP(self + 0x2c, gVt[1]);
    Lay(self + 0x30, uint32_t(GameAddress<int32_t>(kSetVbt)[2] - 0x30)), LayP(self + 0x34, gVt[2]);
    LayP(self + 0x38, GameAddress<void>(kSetFaceVbt));
}
// The entries: the vector's words (records), each entry's cycle (a record) and value (raw).
inline void DumpEntries(Blob &b, const uint8_t *self)
{
    const uint32_t first = Word(self + 0x10), last = Word(self + 0x14);
    b.push_back(Rec(first)), b.push_back(Rec(last)), b.push_back(Rec(Word(self + 0x18)));
    if (first && last >= first && last - first < 0x2000 && Rec(first) != first)
        for (uint32_t p = first; p < last; p += 8) b.push_back(Rec(Word(Ptr(p)))), b.push_back(Word(Ptr(p + 4)));
}
// A vbtable for the set: the real one, or word 2 leading to the fake face.
inline const int32_t *SetVbt(const uint8_t *self, bool fakeFace)
{
    const int32_t *const real = GameAddress<int32_t>(kSetVbt);
    for (unsigned i = 0; i < 4; ++i) gVbt[0][i] = i < 3 ? real[i] : 0;
    if (fakeFace) gVbt[0][2] = int32_t(P(&gFakes[kFaceFake]) - P(self + 4));
    return gVbt[0];
}

// The kinds a cycle answers: 6, 7, 100 and a few others (one in five drawn from wider values).
inline uint32_t DrawKind(std::mt19937 &rng)
{
    static const uint32_t kinds[] = {6, 7, 100, 100, 6, 7, 101, 205, 0, 8};
    if (rng() % 5 == 0) {
        static const uint32_t odd[] = {0xffffffffu, 0x80000000u, 99, 200, 207, 119, 120};
        return odd[rng() % std::size(odd)];
    }
    return kinds[rng() % std::size(kinds)];
}

// A set case: `count` entries and `room` spare (cycles fakes 0..9, null one in `nullOneIn`, 0 never), the cycles'
// kinds and float slots drawn (floats), the fake face answering `faceCount`.
struct SetCase {
    unsigned count = 0, room = 0, nullOneIn = 0;
    bool fakeFace = false, spread = false, realDelete = false;
    uint32_t faceCount = 0;
};
inline uint8_t *PlaceSet(int side, std::mt19937 &fill, std::mt19937 &draw, const SetCase &c, auto &&more)
{
    StartLoco();
    SetTables(side, c.realDelete);
    MakeLocoFakes(draw, c.spread);
    for (unsigned i = 0; i < kFakes; ++i) {
        SetKind(i, DrawKind(draw));
        for (unsigned k = 0; k < 4; ++k) gLcSt[i][k] = DrawSt(draw);
    }
    if (c.fakeFace) FakeFace(draw, c.faceCount);
    more();
    ExtendSet();
    FillArea(fill);
    uint8_t *const obj = PlaceObject(fill, kSetBytes);
    LaySet(
        obj, fill, SetVbt(obj, c.fakeFace), c.count, c.room,
        [&](unsigned) { return c.nullOneIn && fill() % c.nullOneIn == 0 ? 0u : P(&gFakes[fill() % 10]); },
        [&](unsigned) { return DrawBits(fill, 3); });
    return obj;
}
inline uint8_t *PlaceSet(int side, std::mt19937 &fill, std::mt19937 &draw, const SetCase &c)
{
    return PlaceSet(side, fill, draw, c, [] {});
}
inline void DumpSet(Blob &b, const uint8_t *obj)
{
    DumpObject(b);
    DumpEntries(b, obj);
    DumpRefs(b);
}
// Entries 0..4 and 1..3 spare, sometimes none at all; at capacity one in three.
inline void DrawShape(std::mt19937 &rng, SetCase &c, unsigned least = 0)
{
    c.count = least + (rng() % 4 ? rng() % 5 : rng() % 9);
    c.room = rng() % 3 == 0 ? 0 : 1 + rng() % 3;
}

// The entries sorted as Add keeps them: by kind (unsigned), then time (as a float; NaNs last).
inline void SortEntries(const uint8_t *self)
{
    uint8_t *const first = static_cast<uint8_t *>(Ptr(Word(self + 0x10)));
    const uint32_t n = SetSize();
    auto key = [](uint32_t cycle) {
        const Fake *const f = static_cast<const Fake *>(Ptr(cycle));
        const float t = float(gLcSt[f - gFakes][1]);
        return std::pair<uint32_t, float>(f->ret[23], t != t ? 3.4e38f : t);
    };
    for (uint32_t i = 1; i < n; ++i)
        for (uint32_t j = i; j > 0 && key(Word(first + 8 * j)) < key(Word(first + 8 * (j - 1))); --j) {
            const uint32_t c = Word(first + 8 * j), v = Word(first + 8 * j + 4);
            Put(first + 8 * j, Word(first + 8 * (j - 1))), Put(first + 8 * j + 4, Word(first + 8 * (j - 1) + 4));
            Put(first + 8 * (j - 1), c), Put(first + 8 * (j - 1) + 4, v);
        }
}

} // namespace lcfx
