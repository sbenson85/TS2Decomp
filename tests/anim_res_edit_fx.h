#pragma once
// Shared fixture of cAnimResource's difftests (lane 261120b, row AN-5b): tests/anim_res_edit_life.cpp (constructor,
// destructors, factory, QueryInterface, RemoveTarget), tests/anim_res_edit_slots.cpp (the face slot bodies) and
// tests/anim_res_edit_stream.cpp (Read, GetTypeInfo, Write).
// fakes: cIAnimTarget (gT), cIGZPersistReader (gFakes[0]), cIGZPersistWriter (gFakes[1], tests/anim_res_writer_fx.h)
//   - built on tests/anim_res_fixture.h (read only): its operator new, counted objects (held through their virtual
//     base), services (the name pool, the framework, the resource manager cSGResource's bodies reach) and fp modes;
//   - the object (0xd4 bytes) sits at gRes, built by the image's constructor on both sides, then given a state: the held
//     object (+0x30, gCounted[4] whose release may put gCounted[5] back, or gCounted[3]), the +0x38 object (gFakes[3]),
//     the name and the event text (set through the image's cRZString slot 4), the fields drawn, and the target vector
//     (+0xb0) laid by hand from operator new with the targets gT[0..7] (fakes 0x400..0x407: slot 7 the owner set,
//     slot 29 IsValidKind);
//   - the face's vtable (+0xcc) is a copy of the image's (gFaceVt): the slot under test holds the body of the side,
//     the others the image's (their vtordisp thunks), some replaced by the logging stand-ins below;
//   - the dump: every word of the object as a record but the strings' bytes (their texts and capacities instead), the
//     vector's elements, the fakes' counts;
//   - since lane 261122q the class is real C++ inheritance: our side calls the hook rows' adapters
//     (cAnimResourceAdapters) and our compiler's constructor, and a dumped word that is one of our class's tables is
//     recorded as the image's table of the same face (EdVtWord).
#include "anim_res_fixture.h"
#include "anim_res_writer_fx.h"
#include "sg/cAnimResource.h"
#include "sg/cSGResource.h"
#include "vt_pairs.h"
#include "vtable_faces.h"

namespace erfx {

using namespace arfx;
using nGZSceneDBAnim::cAnimResource;
using nGZSceneDBAnim::cAnimResourceAdapters;
using EA = cAnimResourceAdapters;

// Our class's tables with the image's of the same face: the primary (+0), the virtual base (+0xc4), the face (+0xcc),
// cSGResource's vbtable (+0x1c) and the face's (+0xd0).
#define ERFX_TABLES(X)                                                                                                    \
    X(EdVt, "??_7cAnimResource@nGZSceneDBAnim@@6BcGZPersistResource@@@", 0xe65e8c)                                       \
    X(EdSecondaryVt, "??_7cAnimResource@nGZSceneDBAnim@@6BcISGResource@nGZSceneGraph@@@", 0xe65ec4)                      \
    X(EdFaceVt, "??_7cAnimResource@nGZSceneDBAnim@@6BcIAnimResource@1@@", 0xe65f2c)                                      \
    X(EdVbt, "??_8cAnimResource@nGZSceneDBAnim@@7BcSGResource@nGZSceneGraph@@@", 0xe66024)                               \
    X(EdFaceVbt, "??_8cAnimResource@nGZSceneDBAnim@@7BcIAnimResource@1@@", 0xe66030)
VTFACES_TABLES(ERFX_TABLES);
inline uint32_t EdVtWord(uint32_t w) { return VTFACES_MAP(ERFX_TABLES, w, w); }
// A dumped object word: one of our tables as the image's, then as a record.
inline uint32_t RecVt(uint32_t w) { return Rec(EdVtWord(w)); }
// The events as Events appends them, but a word that is one of our tables as recorded (the probes of the fixture's
// MayThrow log the object's vtable word raw, through Rec) as the image's table of the same face.
#define ERFX_REC_(n, sym, rva)                                                                                           \
    if (w == Rec(uint32_t(uintptr_t(&VTF_##n)))) return Rec(uint32_t(uintptr_t(GameAddress<void>(rva))));
inline uint32_t EdRecWord(uint32_t w)
{
    ERFX_TABLES(ERFX_REC_)
    return w;
}
#undef ERFX_REC_
inline void EdEvents(Blob &b)
{
    for (uint32_t w : svcfx::gEv) b.push_back(EdRecWord(w));
}
// Our compiler's constructor (thiscall, the most-derived flag on the stack), as the hook row has it.
inline void *OurEdCtor() { return const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimResource_Constructor); }

constexpr uint32_t kEdCtor = 0xa0ee00, kEdDtor = 0xa0efd0, kEdDeleting = 0xa0f170, kEdCreate = 0xa0f440, kEdQuery = 0xa0f810,
                   kEdRemove = 0xa0fb40, kEdRead = 0xa0f880, kEdTypeInfo = 0xa105f0, kEdWrite = 0xa106c0;
constexpr uint32_t kSize = cAnimResource::kSize, kSec = cAnimResource::kSecondaryOffset,
                   kFace = cAnimResource::kFaceOffset;
constexpr unsigned kFaceSlots = 62, kTargets = 8;
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);

alignas(16) inline uint8_t gRes[0x100]; // the object
inline Fake gT[kTargets];               // the targets
inline void *gSecVt[32];                // the secondary's vtable copy
inline void *gPrimVt[16];               // the primary's vtable copy
inline uint32_t gTargetAnswers[64];     // the targets' slot 29 answers in turn
inline unsigned gTargetAsks = 0;

inline uint32_t TargetValid(Fake *, unsigned, const uint32_t *) { return gTargetAnswers[gTargetAsks++ % 64]; }

inline void StartRes()
{
    Start();
    SetServices();
    svcfx::AddRange(gRes, sizeof(gRes), 0x28000000);
    svcfx::AddRange(gT, sizeof(gT), 0x29000000);
    svcfx::AddRange(gSecVt, sizeof(gSecVt), 0x2a000000);
    svcfx::AddRange(gPrimVt, sizeof(gPrimVt), 0x2b000000);
    for (unsigned i = 0; i < kTargets; ++i) {
        gT[i].Reset(0x400 + i);
        gT[i].Set(7, "p");
        gT[i].Set(29, "", 0, &TargetValid);
    }
    gTargetAsks = 0;
    for (uint32_t &a : gTargetAnswers) a = 0;
    gFakes[2].Set(16, "d"); // a target list (Read's slot 15 tells the old and the new one)
    gFakes[3].Set(16, "d");
    gFakes[2].Set(15, "", 0);
    gFakes[3].Set(15, "", 0);
}

// ---- the laid state ----
struct State {
    unsigned held = 0;    // 0 none, 1 gCounted[4] (its release may put gCounted[5] back), 2 gCounted[3]
    bool putBack = false;
    bool object38 = false; // gFakes[3] at +0x38
    bool vector = true;    // false: the vector's words null
    unsigned targets = 0;  // its size
    unsigned room = 0;     // its spare capacity
    std::string name, events;
    uint32_t refs = 0;     // +4
};

inline std::string DrawText(std::mt19937 &rng)
{
    switch (rng() % 7) {
    case 0: return "";
    case 1: return std::string(1, char(0x20 + rng() % 0x60));
    case 2: return std::string(15, 'a' + char(rng() % 26));
    case 3: return std::string(16 + rng() % 40, 'B');
    case 4: return "\xe9t\xe9 AnimName";
    case 5: return DrawList(rng, '\n');
    default: {
        std::string s(1 + rng() % 24, ' ');
        for (char &c : s) c = char(1 + rng() % 255);
        return s;
    }
    }
}

inline State DrawState(std::mt19937 &rng)
{
    State s;
    s.held = rng() % 3;
    s.putBack = s.held == 1 && rng() % 2;
    s.object38 = rng() % 2;
    s.vector = rng() % 8 != 0;
    s.targets = s.vector ? (rng() % 4 ? rng() % 5 : rng() % 40) : 0;
    s.room = s.vector ? (rng() % 2 ? 0 : rng() % 4) : 0;
    if (s.vector && s.targets + s.room == 0 && rng() % 2) s.vector = false;
    s.name = DrawText(rng);
    s.events = DrawText(rng);
    s.refs = rng() % 4 ? rng() % 8 : rng();
    return s;
}

inline uint8_t *gVecBlock = nullptr;

// The object at gRes, built by the image's constructor (most derived), then given the state.
inline void Lay(CtorFn imageCtor, const State &s, std::mt19937 &fill)
{
    for (uint32_t off = 0; off < sizeof(gRes); off += 4) Put(gRes + off, Drawn(fill()));
    imageCtor(gRes, nullptr, 1);
    Put(gRes + 4, s.refs);
    Put(gRes + 0x2c, fill() % 2 ? fill() % 4 : fill());
    Put(gRes + 0x34, fill() % 3 ? fill() % 8 : fill());
    for (uint32_t off = 0x7c; off <= 0xa4; off += 4) Put(gRes + off, blfx::EdgeBits(fill));
    Put(gRes + 0x84, fill() % 2 ? fill() % 200 : fill());
    Put(gRes + 0xa8, fill());
    gRes[0xac] = uint8_t(fill() % 3 ? fill() % 2 : fill());
    gRes[0xad] = uint8_t(fill() % 3 ? fill() % 2 : fill());
    gRes[0xbc] = uint8_t(fill());
    if (s.held) PutP(gRes + 0x30, gCounted[s.held == 1 ? 4 : 3]);
    gObjAt = gRes - 8, gHeldPutBack = s.putBack; // HeldRelease's +0x38 is this object's +0x30, its +0x3c our +0x34
    if (s.object38) PutP(gRes + 0x38, &gFakes[3]);
    Building([&] {
        Slot<uint32_t>(gRes + 0x3c, 4, s.name.c_str());
        Slot<uint32_t>(gRes + 0x5c, 4, s.events.c_str());
    });
    gVecBlock = nullptr;
    if (s.vector) {
        const unsigned cap = s.targets + s.room;
        Building([&] { gVecBlock = static_cast<uint8_t *>(::operator new(cap ? cap * 4 : 1)); });
        for (unsigned i = 0; i < cap; ++i) Put(gVecBlock + 4 * i, i < s.targets ? P(&gT[i % kTargets]) : Drawn(fill()));
        PutP(gRes + 0xb0, gVecBlock), PutP(gRes + 0xb4, gVecBlock + 4 * s.targets),
            PutP(gRes + 0xb8, gVecBlock + 4 * cap);
    } else {
        Put(gRes + 0xb0, 0), Put(gRes + 0xb4, 0), Put(gRes + 0xb8, 0);
    }
}

// The face's vtable copy (the image's slots) at +0xcc.
inline void FaceTable()
{
    void *const *const image = GameAddress<void *>(cAnimResource::kFaceVTable);
    for (unsigned i = 0; i < kFaceSlots; ++i) gFaceVt[i] = image[i];
    PutP(gRes + kFace, gFaceVt);
}
// The secondary's vtable copy (25 slots) at +0xc4.
inline void SecondaryTable()
{
    void *const *const image = GameAddress<void *>(cAnimResource::kSecondaryVTable);
    for (unsigned i = 0; i < 25; ++i) gSecVt[i] = image[i];
    PutP(gRes + kSec, gSecVt);
}
inline void PrimaryTable()
{
    void *const *const image = GameAddress<void *>(cAnimResource::kVTable);
    for (unsigned i = 0; i < 13; ++i) gPrimVt[i] = image[i];
    PutP(gRes, gPrimVt);
}

// ---- dumps ----
inline void DumpString(Blob &b, const uint8_t *s)
{
    b.push_back(Rec(Word(s)));
    if (!vtpair::IsTable(Word(s), 0xd9b470)) return;
    const uint32_t n = Slot(s, 7);
    const char *const text = Slot<const char *>(s, 5);
    b.push_back(n), b.push_back(Word(s + 0x18)), b.push_back(Word(s + 0x1c));
    if (Word(s + 0x18) > 15) b.push_back(Rec(Word(s + 4)));
    for (uint32_t i = 0; i < n && i < 0x400; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, n - i < 4 ? n - i : 4);
        b.push_back(w);
    }
}
inline void DumpTargets(Blob &b)
{
    const uint32_t first = Word(gRes + 0xb0), last = Word(gRes + 0xb4);
    b.push_back(0x7ec70000u);
    if (first && last >= first && last - first < 0x4000)
        for (uint32_t p = first; p < last; p += 4) b.push_back(Rec(Word(Ptr(p))));
    for (const Fake &t : gT) b.push_back(uint32_t(t.refs));
}
// The object (strings as their texts), the vector's elements, the counts.
inline void Dump(Blob &b, const uint8_t *obj = gRes)
{
    b.push_back(0x0b1ec701u);
    for (uint32_t off = 0; off < kSize; off += 4) {
        if (off == 0x3c || off == 0x5c) {
            DumpString(b, obj + off);
            off += 0x1c;
            continue;
        }
        // Value fields (flags, words, floats, the bytes and their drawn padding) as they are: Rec would turn a value
        // that happens to fall inside one side's registered block into a tag (seen at +0xac: two read bytes and two
        // padding bytes).
        // 0x28: cSGResource's key flag (a byte) and its three padding bytes, which keep Lay's drawn filler: dumped as a
    // value, since a filler word that happened to fall inside one side's registered blocks was recorded as a tag on
    // that side only (the full-suite flake of AnimResource_EventProperty seed 455, word 13; lane 261124t)
    const bool value = off == 0x28 || off == 0x2c || off == 0x34 || (off >= 0x7c && off <= 0xac) || off == 0xbc;
        const uint32_t w = Word(obj + off);
        b.push_back(value ? w : RecVt(w));
    }
    if (obj == gRes) DumpTargets(b);
    DumpCounts(b);
}

// cSGResource's destructor (the image's 0xa3c2f0, ours cSGResourceAdapters::Destruct) leaves its classes' vtables at +0
// and in the virtual base (+0xc4): the game's on the original side, our compiler's on ours. Learnt per side, then coded.
inline uint32_t gAfterBase[2][2];
inline void LearnBaseVTables(difftest::Context &ctx)
{
    alignas(8) static uint8_t scratch[0x100];
    static int32_t vbt[3] = {-0x1c, 0xa8, 0xb0};
    for (int side = 0; side < 2; ++side) {
        std::memset(scratch, 0, sizeof(scratch));
        PutP(scratch + 0x1c, vbt);
        Put(scratch + 0x20, 0xffffffffu);
        if (side)
            nGZSceneGraph::cSGResourceAdapters::Destruct(reinterpret_cast<nGZSceneGraph::cSGResource *>(scratch), nullptr);
        else
            ctx.Original<void(__thiscall *)(void *)>(0xa3c2f0)(scratch);
        gAfterBase[side][0] = Word(scratch), gAfterBase[side][1] = Word(scratch + kSec);
    }
}
inline void CodeBaseVTables(uint8_t *obj, int side)
{
    if (Word(obj) == gAfterBase[side][0]) Put(obj, 0x0ba5e000u);
    if (Word(obj + kSec) == gAfterBase[side][1]) Put(obj + kSec, 0x0ba5e001u);
}

// ---- the face's logging stand-ins: the target count (slot 51) and GetTarget (slot 20) ----
inline uint32_t gCounts[64]; // slot 51's answers in turn
inline unsigned gCountCalls = 0;
inline unsigned gGets = 0;
inline bool gGetNull = false; // slot 20 answers null for odd indexes
inline uint32_t __fastcall Count51(void *face, void *)
{
    Ev(0x733), Ev(Rec(P(face)));
    MayThrow();
    return gCounts[gCountCalls++ % 64];
}
inline void *__fastcall Get20(void *face, void *, uint32_t i)
{
    Ev(0x720), Ev(Rec(P(face))), Ev(i);
    MayThrow();
    ++gGets;
    if (gGetNull && i % 2) return nullptr;
    return &gT[i % kTargets];
}
inline void StandInTargets()
{
    gFaceVt[20] = reinterpret_cast<void *>(&Get20);
    gFaceVt[51] = reinterpret_cast<void *>(&Count51);
    gCountCalls = gGets = 0;
    gGetNull = false;
}

template <class F> inline void *Our(F fn) { return reinterpret_cast<void *>(fn); }

} // namespace erfx
