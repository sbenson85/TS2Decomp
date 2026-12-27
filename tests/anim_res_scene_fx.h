#pragma once
// Shared fixture of cAnimScene's difftests (lane 261120c, row AN-5c): tests/anim_res_scene_life.cpp (constructor,
// destructors, factory, QueryInterface, the type record), tests/anim_res_scene_stream.cpp (Read, Write) and
// tests/anim_res_scene_face.cpp (the face's bodies).
//   - built on tests/anim_res_fixture.h (read only): its operator new (null or bad_alloc at a chosen allocation, every
//     block registered), its scope, its reader's type records (slot 26) and the name pool cSGResource::Read opens;
//   - the reader (svcfx fake 1) answers a script: slot 10 the count, slot 11 the times (a float, x87), slot 22 the texts
//     in turn (the first cSGResource's name; a text may hold zero bytes: it is handed over with its length);
//   - the writer (svcfx fake 5) is an ordered recording fake: every slot call is logged in order with its arguments
//     (slot 28 the type record's words and name text, 10 / 11 the words, 23 the text and where it is);
//   - every reader, writer and decoy face call may throw (gThrowAt), logs the probes (gProbe) and runs gMutate after it;
//   - the object is laid on both sides by the image's constructor, then given its events and name through a registering
//     helper (Building: the list's block, the long texts' blocks, all numbered alike) with filler (Drawn) in the list's
//     unused room; the face's vtable (+0x64) is a copy whose slots 4-11 log their calls, then either run this side's
//     bodies (the image's thunks on the original side, ours on ours) or answer as decoys from the case's tables;
//   - since lane 261122k the class is real C++ inheritance: our side calls the hook rows' adapters (cAnimSceneAdapters) and
//     our compiler's constructor, and a dumped word that is one of our class's tables is recorded as the image's table of
//     the same face (VtWord), so both sides compare as one and a table at the wrong face does not.
#include "anim_res_fixture.h"
#include "sg/cAnimScene.h"
#include "sg/cSGResource.h"
#include "vtable_faces.h"

#include <array>
#include <limits>
#include <string>
#include <vector>

namespace scfx {

using namespace arfx;
using nGZSceneDBAnim::cAnimScene;
using nGZSceneDBAnim::cAnimSceneAdapters;
using nGZSceneDBAnim::SceneEvent;
using Obj = cAnimScene;
using SA = cAnimSceneAdapters;
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);

// The image's face vtable (the face tests' original side), then our class's tables with the image's of the same face.
constexpr uint32_t kImageFaceVt = 0xe66950;
#define SCFX_TABLES(X)                                                                                                    \
    X(SceneVt, "??_7cAnimScene@nGZSceneDBAnim@@6BcGZPersistResource@@@", 0xe668b0)                                       \
    X(SceneSecondaryVt, "??_7cAnimScene@nGZSceneDBAnim@@6BcISGResource@nGZSceneGraph@@@", 0xe668e8)                      \
    X(SceneFaceVt, "??_7cAnimScene@nGZSceneDBAnim@@6BcIAnimScene@1@@", 0xe66950)                                         \
    X(SceneVbt, "??_8cAnimScene@nGZSceneDBAnim@@7BcSGResource@nGZSceneGraph@@@", 0xe66980)                               \
    X(SceneFaceVbt, "??_8cAnimScene@nGZSceneDBAnim@@7BcIAnimScene@1@@", 0xe6698c)
VTFACES_TABLES(SCFX_TABLES);
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(SCFX_TABLES, w, w); }

// Our compiler's constructor (thiscall, the most-derived flag on the stack), as the hook row has it.
inline CtorFn OurCtor() { return reinterpret_cast<CtorFn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cAnimScene_Constructor)); }

constexpr uint32_t kSceneCtor = 0xa1b460, kSceneDtor = 0xa1b790, kSceneDeleting = 0xa1b8c0, kSceneCreate = 0xa1bc10, kSceneQuery = 0xa1bd90,
                   kSceneRead = 0xa1be00, kSceneTypeInfo = 0xa1c5e0, kSceneWrite = 0xa1c690;
// The face's bodies by slot (slot 3 is an adjustor into cRZString's, not this class's).
constexpr uint32_t kFaceBodies[12] = {0xa1b8f0, 0xa1c490, 0xa1bab0, 0,        0xa1c5c0, 0xa1bbb0,
                                      0xa1bd10, 0xa1bd60, 0xa1bbe0, 0xa1bd30, 0xa1bcf0, 0xa1bc00};
constexpr uint32_t kEventSize = sizeof(SceneEvent);
enum : uint32_t { evFace = 0x5c00, evFloat = 0x7e11, evWriterType = 0x7e28, evWriterText = 0x7e23, evMut = 0x7e99 };

// ---- texts ----
// Empty, one byte, the small buffer's edges (15, 16), long, non-ASCII, spaces.
inline const char *const kTexts[] = {"",
                                     "a",
                                     "\xe9",
                                     "hand_l",
                                     "x y",
                                     "abcdefghijklmno",
                                     "abcdefghijklmnop",
                                     "a-bone-name-of-forty-characters-and-more",
                                     "Sim_walk_to_stand",
                                     "B"};
constexpr unsigned kShortTexts = 5; // kTexts[0..4] fit the small buffer
inline const float kTimes[] = {0.f, 0.5f, 1.f, 1.f, 2.f, -1.f, 3.25f, -0.f, std::numeric_limits<float>::quiet_NaN(),
                               std::numeric_limits<float>::infinity(), 1e-30f, 7.f, 30.f, -2.5f, 16777217.f, 0.25f};

inline unsigned DrawText(std::mt19937 &rng, bool shortOnly)
{
    return rng() % (shortOnly ? kShortTexts : unsigned(std::size(kTexts)));
}

// ---- the laid object ----
struct Laid {
    unsigned count = 0, room = 0; // events, and the list's capacity (0: no block)
    std::vector<float> times;
    std::vector<std::array<uint8_t, 5>> texts;
    unsigned name = 0;            // kTexts index of the scene's name
    bool segment = false;         // cSGResource's segment (+0x24) a fake
};

inline Laid DrawLaid(std::mt19937 &rng, unsigned most = 6, bool shortOnly = false)
{
    Laid s;
    const unsigned shape = rng() % 8;
    s.count = shape == 0 ? 0 : rng() % (most + 1);
    s.room = shape == 1 ? s.count : s.count + (rng() % 3 ? rng() % 4 : 0); // shape 1: at capacity
    if (shape == 0 && rng() % 2) s.room = 0;                                // empty, no block
    for (unsigned i = 0; i < s.count; ++i) {
        s.times.push_back(rng() % 6 ? kTimes[rng() % std::size(kTimes)] : float(int(rng() % 64) - 16) / 4.f);
        std::array<uint8_t, 5> t;
        for (uint8_t &k : t) k = uint8_t(DrawText(rng, shortOnly || rng() % 3 != 0));
        s.texts.push_back(t);
    }
    s.name = DrawText(rng, rng() % 2 != 0);
    s.segment = rng() % 6 == 0;
    return s;
}

// The object at `obj`, built by the image's constructor (most derived), then given the laid state through Building.
inline void Lay(CtorFn imageCtor, uint8_t *obj, const Laid &s, std::mt19937 &fill)
{
    for (uint32_t off = 0; off < 0x80; off += 4) Put(obj + off, Drawn(fill()));
    imageCtor(obj, nullptr, 1);
    Put(obj + 4, fill() % 4 ? fill() % 8 : fill()); // the count: data (dumped raw)
    for (uint32_t off = 0xc; off < 0x1c; off += 4) Put(obj + off, Drawn(fill()));
    // cSGResource's constructor zeroes +0x28's low half (a flag word) only: its high half laid as data (dumped raw)
    Put(obj + 0x28, fill() & 0x7fff0000u);
    if (s.segment) PutP(obj + 0x24, &gFakes[2]);
    Obj *const o = reinterpret_cast<Obj *>(obj);
    Building([&] {
        if (s.room) {
            auto *const block = static_cast<uint8_t *>(::operator new(size_t(s.room) * kEventSize));
            for (uint32_t off = 0; off < s.room * kEventSize; off += 4) Put(block + off, Drawn(fill()));
            for (unsigned i = 0; i < s.count; ++i) {
                const auto &t = s.texts[i];
                new (block + size_t(i) * kEventSize) SceneEvent(s.times[i], kTexts[t[0]], kTexts[t[1]], kTexts[t[2]],
                                                                kTexts[t[3]], kTexts[t[4]]);
            }
            PutP(obj + 0x2c, block);
            PutP(obj + 0x30, block + size_t(s.count) * kEventSize);
            PutP(obj + 0x34, block + size_t(s.room) * kEventSize);
        }
        o->mName.mString.assign(kTexts[s.name]);
    });
}

// A cRZString's state: its vtable, size, capacity, count, its text (the size's bytes) and, when it is out of the small
// buffer, where it is.
inline void DumpString(Blob &b, const uint8_t *at)
{
    const uint32_t size = Word(at + 0x14), cap = Word(at + 0x18);
    b.push_back(0x57a1e000u), b.push_back(Rec(Word(at))), b.push_back(size), b.push_back(cap), b.push_back(Word(at + 0x1c));
    if (size > 0x1000 || cap < size) return b.push_back(0xbadu);
    const uint8_t *const text = cap > 15 ? static_cast<const uint8_t *>(Ptr(Word(at + 4))) : at + 4;
    if (cap > 15) b.push_back(Rec(Word(at + 4)));
    for (uint32_t i = 0; i <= size; i += 4) {
        uint32_t w = 0;
        std::memcpy(&w, text + i, (std::min<uint32_t>)(4, size + 1 - i));
        b.push_back(w);
    }
}

// Set by a case whose call ended in an allocation failure: a room string's table word (word 0) is then not compared.
// Narrowing (lane 261201o, a demand beyond what the game can reach): the list's unused room is never read by the game,
// and the one difference there is the half-built element whose string constructor's allocation failed. The game's
// compiler stores cRZString's vtable after the string member is built (so the image leaves the room's filler), ours
// (a real C++ constructor) stores it first, so our room holds the table word over the filler. Every other room word is
// still compared, and the table word of every live string is compared by the list's own dump.
inline bool gConstructorThrew = false;

// A string in the list's room: a destroyed one (capacity 15, size 0: its tidy-up wrote a zero over the first buffer
// byte, which held the low byte of its heap pointer, if it had one) as its state and that byte; anything else (the
// layout's filler, a string never built) as words.
inline void DumpRoomString(Blob &b, const uint8_t *at)
{
    if (Word(at + 0x18) == 15 && Word(at + 0x14) == 0) {
        b.push_back(0xdead57a1u), b.push_back(gConstructorThrew ? 0x7e0u : Rec(Word(at))), b.push_back(Word(at + 0x1c)),
            b.push_back(at[4]);
        return;
    }
    if (Word(at + 0x18) == 15 && Word(at + 0x14) <= 15) { // a string left whole: its text in the buffer is data
        b.push_back(0x57a1e00fu), b.push_back(gConstructorThrew ? 0x7e0u : Rec(Word(at)));
        for (uint32_t off = 4; off < 0x20; off += 4) b.push_back(Word(at + off));
        return;
    }
    b.push_back(gConstructorThrew ? 0x7e0u : Rec(Word(at)));
    for (uint32_t off = 4; off < 0x20; off += 4) b.push_back(Rec(Word(at + off)));
}

// The object's words (records where they point; the name's buffer, +0x3c..+0x4b, through DumpString, as it may hold a
// destroyed string's stale pointer), the name, then, when it is alive, every event (the times' bits, the texts) and the
// list's unused room, by events.
inline void DumpObject(Blob &b, const uint8_t *obj, bool alive = true, uint32_t bytes = Obj::kSize)
{
    b.push_back(0x0b1ec700u);
    const uint32_t begin = Word(obj + 0x2c), end = Word(obj + 0x30), cap = Word(obj + 0x34);
    const bool bad =
        !begin || end < begin || cap < end || (end - begin) % kEventSize || (end - begin) / kEventSize > 0x1000;
    // A live object's list words, when they make a list, are the block's pointers the bodies or the layout stored: the
    // strict kind (svcfx::Norm ignores the drawn registry, so a block end equal to some filler value stays a record on
    // both sides; Rec flaked one-sided on that in the twin fixture, CinematicScene_Count seed 905).
    const bool strictList = alive && !bad;
    for (uint32_t off = 0; off < bytes; off += 4)
        if (off == 4 || off == 0x28) b.push_back(Word(obj + off)); // data: the count; flags (the high half laid)
        else if (strictList && off >= 0x2c && off <= 0x34) b.push_back(svcfx::Norm(Word(obj + off)));
        else if (off < 0x3c || off >= 0x4c) b.push_back(Rec(VtWord(Word(obj + off))));
    DumpString(b, obj + 0x38);
    if (!alive) return;
    if (bad) return b.push_back(0xbad2u);
    for (uint32_t at = begin; at < end; at += kEventSize) {
        const auto *const e = static_cast<const uint8_t *>(Ptr(at));
        b.push_back(Word(e));
        for (unsigned k = 0; k < 5; ++k) DumpString(b, e + 4 + 0x20 * k);
    }
    if (cap - end <= 0x40 * kEventSize && (cap - end) % kEventSize == 0)
        for (uint32_t at = end; at < cap; at += kEventSize) {
            const auto *const e = static_cast<const uint8_t *>(Ptr(at));
            b.push_back(Word(e)); // a time left behind, or the layout's filler (the same on both sides): data
            for (unsigned k = 0; k < 5; ++k) DumpRoomString(b, e + 4 + 0x20 * k);
        }
}

// cSGResource's destructor (the image's 0xa3c2f0, ours a C++ destructor) leaves its base classes' vtables at +0 and in
// the virtual base (+0x5c): learnt per side from a scratch object, then coded.
inline uint32_t gAfterBase[2][2];
inline void LearnBaseVTables(difftest::Context &ctx)
{
    alignas(8) static uint8_t scratch[0x80];
    static int32_t vbt[3] = {0, 0x40, 0x48};
    for (int side = 0; side < 2; ++side) {
        std::memset(scratch, 0, sizeof(scratch));
        PutP(scratch + 0x1c, vbt);
        Put(scratch + 0x20, 0xffffffffu);
        if (side)
            nGZSceneGraph::cSGResourceAdapters::Destruct(reinterpret_cast<nGZSceneGraph::cSGResource *>(scratch), nullptr);
        else
            ctx.Original<void(__thiscall *)(void *)>(0xa3c2f0)(scratch);
        gAfterBase[side][0] = Word(scratch), gAfterBase[side][1] = Word(scratch + 0x5c);
    }
}
inline void CodeBaseVTables(uint8_t *obj, int side)
{
    if (Word(obj) == gAfterBase[side][0]) Put(obj, 0x0ba5e000u);
    if (Word(obj + 0x5c) == gAfterBase[side][1]) Put(obj + 0x5c, 0x0ba5e001u);
}

// ---- calls that may throw, probe and mutate ----
inline const void *gDataProbe = nullptr; // a data word (a time) logged as it is at each face call
inline void ProbeData()
{
    if (gDataProbe) Ev(Word(gDataProbe));
}
inline void Hook()
{
    MayThrow();
    if (gMutate) gMutate();
}

// ---- the reader's script ----
inline uint32_t gCount = 0;
inline std::vector<std::string> gReadTexts; // in turn (cSGResource's name first)
inline unsigned gReadText = 0, gReadTime = 0;
inline float gReadTimes[16];
inline void *gTypeRecord = nullptr;         // the first type record (the case may change it)

inline uint32_t ReaderType2(svcfx::Obj *self, uint32_t *a)
{
    if (!gTypeRecord) gTypeRecord = Ptr(a[0]);
    const uint32_t r = ReaderType(self, a);
    if (gMutate) gMutate();
    return r;
}
inline uint32_t ReaderText(svcfx::Obj *, uint32_t *a)
{
    Ev(Rec(a[0]));
    Hook();
    const std::string &t = gReadTexts[gReadText++ % gReadTexts.size()];
    std::memcpy(gText, t.data(), t.size());
    gText[t.size()] = 0;
    Slot(Ptr(a[0]), 3, P(gText), uint32_t(t.size()));
    return 1;
}
inline uint32_t ReaderCount(svcfx::Obj *, uint32_t *)
{
    Hook();
    return gCount;
}
inline float __fastcall ReaderFloat(svcfx::Obj *self, void *)
{
    Ev(evFloat), Ev(self->id);
    Hook();
    return gReadTimes[gReadTime++ % 16];
}

// The reader's slots (on top of SetServices).
inline void SetReader()
{
    svcfx::Obj &reader = svcfx::gObjs[1];
    reader.Set(26, "x", 0, &ReaderType2);
    reader.Set(22, "x", 0, &ReaderText);
    reader.Set(10, "", 0, &ReaderCount);
    reader.table[11] = reinterpret_cast<void *>(&ReaderFloat);
    gReadText = gReadTime = 0;
    gTypeRecord = nullptr;
}

// ---- the writer: an ordered recording fake ----
inline uint32_t gWriteAnswer = 0;
inline uint32_t WriterType(svcfx::Obj *, uint32_t *a)
{
    Ev(evWriterType), Ev(Rec(a[0]));
    const auto *const record = static_cast<const cPersistTypeInfo *>(Ptr(a[0]));
    Ev(record->mTypeId), Ev(record->mVersion);
    if (record->mName) {
        LogString(record->mName);
        Ev(uint32_t(Slot(record->mName, 1))), Ev(uint32_t(Slot(record->mName, 2))); // its count, plus one, and back
    } else {
        Ev(0xffffffffu);
    }
    Hook();
    return Drawn(gWriteAnswer ^ 0x2800);
}
inline uint32_t WriterHook(svcfx::Obj *, uint32_t *)
{
    Hook();
    return Drawn(gWriteAnswer ^ 0x1000);
}
inline uint32_t WriterText(svcfx::Obj *, uint32_t *a)
{
    Ev(evWriterText), Ev(Rec(a[0]));
    LogText(static_cast<const char *>(Ptr(a[0])));
    Hook();
    return Drawn(gWriteAnswer++);
}
// The pool's slot 8 (the text of a handle, reached by cSGResource::Write through the virtual base's slot 17): a text
// made from the handle, logged.
constexpr uint32_t evPoolText = 0x7e08;
inline char gPoolText[32];
inline uint32_t PoolText(svcfx::Obj *, uint32_t *a)
{
    Ev(evPoolText), Ev(a[0]);
    Hook();
    std::snprintf(gPoolText, sizeof(gPoolText), "pool %08x", a[0]);
    return P(gPoolText);
}
inline void SetWriter()
{
    svcfx::gObjs[4].Set(8, "d", 0, &PoolText);
    svcfx::Obj &writer = svcfx::gObjs[5];
    writer.Set(28, "x", 0, &WriterType);
    writer.Set(10, "d", 0, &WriterHook);
    writer.Set(11, "d", 0, &WriterHook);
    writer.Set(23, "x", 0, &WriterText);
}

// ---- the face's vtable copy ----
inline void *gSceneVt[16];
inline void *gFaceBody[12];      // this side's: the image's thunks (original) or our bodies
inline bool gDecoy = false;      // slots 4-11 answer from the tables below (and may throw)
inline uint32_t gDecoyCount = 0;
inline float gDecoyTimes[8];
inline uint8_t gDecoyText[16];   // kTexts indices by (index * 5 + field) % 16; the name's is [15]

inline const char *DecoyText(unsigned k)
{
    // each decoy text has its own place in gText (the reader's texts start at gText)
    char *const at = gText + 0x200 + 0x30 * (k % 8);
    std::strcpy(at, kTexts[gDecoyText[k % 16]]);
    return at;
}

inline int32_t __fastcall FaceCount(void *self, void *)
{
    Ev(evFace + 10), ProbeData();
    if (gDecoy) {
        Hook();
        return int32_t(gDecoyCount);
    }
    return reinterpret_cast<int32_t(__fastcall *)(void *, void *)>(gFaceBody[10])(self, nullptr);
}
inline float __fastcall FaceTime(void *self, void *, uint32_t i)
{
    Ev(evFace + 4), Ev(i), ProbeData();
    if (gDecoy) {
        Hook();
        return gDecoyTimes[i % 8];
    }
    return reinterpret_cast<float(__fastcall *)(void *, void *, uint32_t)>(gFaceBody[4])(self, nullptr, i);
}
template <unsigned K> const char *__fastcall FaceText(void *self, void *, uint32_t i)
{
    Ev(evFace + K), Ev(i), ProbeData();
    if (gDecoy) {
        Hook();
        return DecoyText(i * 5 + (K - 5));
    }
    return reinterpret_cast<const char *(__fastcall *)(void *, void *, uint32_t)>(gFaceBody[K])(self, nullptr, i);
}
inline const char *__fastcall FaceName(void *self, void *)
{
    Ev(evFace + 11), ProbeData();
    if (gDecoy) {
        Hook();
        char *const at = gText + 0x380;
        std::strcpy(at, kTexts[gDecoyText[15]]);
        return at;
    }
    return reinterpret_cast<const char *(__fastcall *)(void *, void *)>(gFaceBody[11])(self, nullptr);
}

// The function under test on this side: the face vtable's entry (the image's thunk) or our hook row's adapter.
template <class F> void *Code(F f) { return reinterpret_cast<void *>(f); }
inline void *FaceFn(int side, unsigned slot)
{
    static void *const ours[12] = {Code(&SA::AddEvent),      Code(&SA::Erase),         Code(&SA::Rebase),
                                   nullptr,                  Code(&SA::GetTime),       Code(&SA::GetAnimName),
                                   Code(&SA::GetObjectName), Code(&SA::GetParentName), Code(&SA::GetBoneName),
                                   Code(&SA::GetOtherName),  Code(&SA::Count),         Code(&SA::GetName)};
    return side ? ours[slot] : GameAddress<void *>(kImageFaceVt)[slot];
}

// The face's vtable copied (this side's entries), slots 4-11 logged, and put at +0x64.
inline void FaceTables(uint8_t *obj, int side, bool decoy)
{
    for (unsigned i = 0; i < 12; ++i) gSceneVt[i] = gFaceBody[i] = i == 3 ? GameAddress<void *>(kImageFaceVt)[3] : FaceFn(side, i);
    gSceneVt[4] = reinterpret_cast<void *>(&FaceTime);
    gSceneVt[5] = reinterpret_cast<void *>(&FaceText<5>);
    gSceneVt[6] = reinterpret_cast<void *>(&FaceText<6>);
    gSceneVt[7] = reinterpret_cast<void *>(&FaceText<7>);
    gSceneVt[8] = reinterpret_cast<void *>(&FaceText<8>);
    gSceneVt[9] = reinterpret_cast<void *>(&FaceText<9>);
    gSceneVt[10] = reinterpret_cast<void *>(&FaceCount);
    gSceneVt[11] = reinterpret_cast<void *>(&FaceName);
    gDecoy = decoy;
    PutP(obj + Obj::kFaceOffset, gSceneVt);
}

inline void DrawDecoy(std::mt19937 &rng, uint32_t count)
{
    gDecoyCount = count;
    for (float &t : gDecoyTimes) t = kTimes[rng() % std::size(kTimes)];
    for (uint8_t &k : gDecoyText) k = uint8_t(DrawText(rng, false));
}

// The scope: arfx's, the event log reserved before any window opens, the face table and the writer registered.
struct Scope : arfx::Scope {
    Scope()
    {
        svcfx::gEv.reserve(1 << 21);
        svcfx::gRanges.reserve(512);
    }
};
inline void StartScene()
{
    Start(), SetServices(), SetReader(), SetWriter();
    svcfx::AddRange(gSceneVt, sizeof(gSceneVt), 0x28000000);
    gDecoy = false, gWriteAnswer = 0x3000;
}

} // namespace scfx
