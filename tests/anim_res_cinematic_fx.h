#pragma once
// Shared fixture of cCinematicScene's difftests (lane 261120d, row AN-5d): tests/anim_res_cinematic_life.cpp
// (constructor, destructors, factory, QueryInterface, the type record), tests/anim_res_cinematic_stream.cpp (Read,
// Write) and tests/anim_res_cinematic_face.cpp (the face's bodies).
//   - built on tests/anim_res_scene_fx.h (read only; its texts, string dumps, reader script and recording writer) and
//     so on tests/anim_res_fixture.h;
//   - the reader (svcfx fake 1) adds slot 4 (GetBool): answers in turn from a script, only al meant (the upper bytes
//     drawn); slot 10 (GetUint32) answers the count first, then words in turn (gReadWords);
//   - the writer (svcfx fake 5) adds slot 4 (SetUint8): recorded by its low byte only (the image pushes the flag as a
//     dword whose upper bytes are whatever the register held);
//   - the object (0x74 bytes) is laid on both sides by the image's constructor, then given its actors and name through
//     Building, with filler (Drawn) in the list's unused room; the face's vtable (+0x6c) is a copy whose slots 6 and
//     8-17 log their calls, then run this side's bodies (the image's thunks on the original side, ours on ours; slots
//     6 and 17 are the image's shared bodies on both) or answer as decoys from the case's tables;
//   - since lane 261122k the class is real C++ inheritance: our side calls the hook rows' adapters
//     (cCinematicSceneAdapters) and our compiler's constructor, and a dumped word that is one of our class's tables is
//     recorded as the image's table of the same face (VtWord).
#include "anim_res_scene_fx.h"
#include "sg/cCinematicScene.h"

namespace cnfx {

using namespace arfx;
using scfx::Code;
using scfx::DumpRoomString;
using scfx::DumpString;
using scfx::kShortTexts;
using scfx::kTexts;
using nGZSceneDBAnim::CinematicActor;
using nGZSceneDBAnim::cCinematicScene;
using nGZSceneDBAnim::cCinematicSceneAdapters;
using Obj = cCinematicScene;
using CA = cCinematicSceneAdapters;
using CtorFn = void *(__fastcall *)(void *, void *, uint32_t);

// The image's face vtable (the face tests' original side), then our class's tables with the image's of the same face.
constexpr uint32_t kImageFaceVt = 0xe66b68;
#define CNFX_TABLES(X)                                                                                                    \
    X(CineVt, "??_7cCinematicScene@nGZSceneDBAnim@@6BcGZPersistResource@@@", 0xe66ac8)                                   \
    X(CineSecondaryVt, "??_7cCinematicScene@nGZSceneDBAnim@@6BcISGResource@nGZSceneGraph@@@", 0xe66b00)                  \
    X(CineFaceVt, "??_7cCinematicScene@nGZSceneDBAnim@@6BcICinematicScene@1@@", 0xe66b68)                                \
    X(CineVbt, "??_8cCinematicScene@nGZSceneDBAnim@@7BcSGResource@nGZSceneGraph@@@", 0xe66bb0)                           \
    X(CineFaceVbt, "??_8cCinematicScene@nGZSceneDBAnim@@7BcICinematicScene@1@@", 0xe66bbc)
VTFACES_TABLES(CNFX_TABLES);
inline uint32_t VtWord(uint32_t w) { return VTFACES_MAP(CNFX_TABLES, w, w); }

// Our compiler's constructor (thiscall, the most-derived flag on the stack), as the hook row has it.
inline CtorFn OurCtor()
{
    return reinterpret_cast<CtorFn>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cCinematicScene_Constructor));
}

constexpr uint32_t kCineCtor = 0xa1cf90, kCineDtor = 0xa1d260, kCineDeleting = 0xa1d330, kCineCreate = 0xa1d4a0,
                   kCineQuery = 0xa1d5e0, kCineRead = 0xa1d650, kCineTypeInfo = 0xa1de00, kCineWrite = 0xa1dec0;
constexpr unsigned kFaceSlots = 18;
constexpr uint32_t kActorSize = sizeof(CinematicActor);
enum : uint32_t { evCFace = 0x5d00, evWriterByte = 0x7e24, evReaderBool = 0x7e25 };

inline unsigned DrawText(std::mt19937 &rng, bool shortOnly) { return scfx::DrawText(rng, shortOnly); }

// ---- the laid object ----
struct LaidActor {
    std::array<uint8_t, 4> texts{}; // kTexts indices: name, object name, auto model, auto anim list
    bool nullModel = false, nullList = false;
    uint32_t groups = 0;
    std::array<uint8_t, 3> flags{};
};
struct Laid {
    unsigned count = 0, room = 0; // actors, and the list's capacity (0: no block)
    std::vector<LaidActor> actors;
    unsigned name = 0;            // kTexts index of the scene's name
    uint32_t word2c = 1, word5c = 0;
    bool segment = false;         // cSGResource's segment (+0x24) a fake
};

inline uint8_t DrawFlag(std::mt19937 &rng)
{
    const unsigned k = rng() % 6;
    return k < 2 ? uint8_t(k) : k < 4 ? uint8_t(k - 2) : uint8_t(rng());
}
inline uint32_t DrawWord(std::mt19937 &rng)
{
    const unsigned k = rng() % 6;
    return k == 0 ? 0 : k == 1 ? 1 : k == 2 ? 0xffffffffu : k == 3 ? 0x80000000u : rng() % 2 ? rng() % 64 : rng();
}

inline Laid DrawLaid(std::mt19937 &rng, unsigned most = 5, bool shortOnly = false)
{
    Laid s;
    const unsigned shape = rng() % 8;
    s.count = shape == 0 ? 0 : rng() % (most + 1);
    s.room = shape == 1 ? s.count : s.count + (rng() % 3 ? rng() % 4 : 0); // shape 1: at capacity
    if (shape == 0 && rng() % 2) s.room = 0;                                // empty, no block
    for (unsigned i = 0; i < s.count; ++i) {
        LaidActor a;
        for (uint8_t &k : a.texts) k = uint8_t(DrawText(rng, shortOnly || rng() % 3 != 0));
        a.nullModel = rng() % 6 == 0, a.nullList = rng() % 6 == 0;
        a.groups = DrawWord(rng);
        for (uint8_t &f : a.flags) f = DrawFlag(rng);
        s.actors.push_back(a);
    }
    s.name = DrawText(rng, rng() % 2 != 0);
    s.word2c = rng() % 3 ? 1 : DrawWord(rng);
    s.word5c = rng() % 3 ? 0 : DrawWord(rng);
    s.segment = rng() % 6 == 0;
    return s;
}

inline bool HasLong(const Laid &s)
{
    for (const LaidActor &a : s.actors)
        for (uint8_t k : a.texts)
            if (k >= kShortTexts && std::strlen(kTexts[k]) > 15) return true;
    return false;
}

// The object at `obj`, built by the image's constructor (most derived), then given the laid state through Building.
inline void Lay(CtorFn imageCtor, uint8_t *obj, const Laid &s, std::mt19937 &fill)
{
    // Filler is odd (`| 1`): every pointer these tests dump is 4-aligned, so no filler value can equal one and turn it
    // raw on one side through the drawn registry (the one-sided flakes of CinematicScene_Count seed 905 and
    // CinematicScene_SetAutoAnimList seed 431 under -Repeat; norm_words.h's 1-in-2^32 per pair).
    for (uint32_t off = 0; off < 0x80; off += 4) Put(obj + off, Drawn(fill() | 1));
    imageCtor(obj, nullptr, 1);
    Put(obj + 4, fill() % 4 ? fill() % 8 : fill()); // the count: data (dumped raw)
    for (uint32_t off = 0xc; off < 0x1c; off += 4) Put(obj + off, Drawn(fill() | 1));
    // cSGResource's constructor zeroes +0x28's low half (a flag word) only: its high half laid as data (dumped raw)
    Put(obj + 0x28, fill() & 0x7fff0000u);
    if (s.segment) PutP(obj + 0x24, &gFakes[2]);
    Put(obj + 0x2c, s.word2c), Put(obj + 0x5c, s.word5c);
    Obj *const o = reinterpret_cast<Obj *>(obj);
    Building([&] {
        if (s.room) {
            auto *const block = static_cast<uint8_t *>(::operator new(size_t(s.room) * kActorSize));
            for (uint32_t off = 0; off < s.room * kActorSize; off += 4) Put(block + off, Drawn(fill() | 1));
            for (unsigned i = 0; i < s.count; ++i) {
                const LaidActor &a = s.actors[i];
                new (block + size_t(i) * kActorSize)
                    CinematicActor(kTexts[a.texts[0]], kTexts[a.texts[1]], a.groups, a.flags[0], a.flags[1], a.flags[2],
                                   a.nullModel ? nullptr : kTexts[a.texts[2]], a.nullList ? nullptr : kTexts[a.texts[3]]);
            }
            PutP(obj + 0x50, block);
            PutP(obj + 0x54, block + size_t(s.count) * kActorSize);
            PutP(obj + 0x58, block + size_t(s.room) * kActorSize);
        }
        o->mName.mString.assign(kTexts[s.name]);
    });
}

// One actor: its four strings, the render groups, the flags word (+0x44..+0x47) and where it is.
inline void DumpActor(Blob &b, const uint8_t *e)
{
    DumpString(b, e), DumpString(b, e + 0x20);
    b.push_back(Word(e + 0x40)), b.push_back(Word(e + 0x44));
    DumpString(b, e + 0x48), DumpString(b, e + 0x68);
}

// The object's words (records where they point; the name's buffer, +0x34..+0x43, through DumpString, as it may hold a
// destroyed string's stale pointer), the name, then, when it is alive, every actor and the list's unused room.
inline void DumpObject(Blob &b, const uint8_t *obj, bool alive = true, uint32_t bytes = Obj::kSize)
{
    b.push_back(0x0c1e7400u);
    const uint32_t begin = Word(obj + 0x50), end = Word(obj + 0x54), cap = Word(obj + 0x58);
    const bool empty = !begin && !end && !cap;
    const bool bad =
        !begin || end < begin || cap < end || (end - begin) % kActorSize || (end - begin) / kActorSize > 0x1000;
    // A live object's list words, when they make a list, are the block's pointers the bodies or the layout stored: the
    // strict kind (svcfx::Norm ignores the drawn registry, so a block end equal to some filler value stays a record on
    // both sides; Rec flaked one-sided on that, CinematicScene_Count seed 905 in a -Repeat 50 run).
    const bool strictList = alive && !empty && !bad;
    for (uint32_t off = 0; off < bytes; off += 4)
        if (off == 4 || off == 0x28 || off == 0x2c || off == 0x5c) b.push_back(Word(obj + off)); // data
        else if (strictList && off >= 0x50 && off <= 0x58) b.push_back(svcfx::Norm(Word(obj + off)));
        else if (off < 0x34 || off >= 0x44) b.push_back(Rec(VtWord(Word(obj + off))));
    DumpString(b, obj + 0x30);
    if (!alive) return;
    if (empty) return b.push_back(0x0e3b7u);
    if (bad) return b.push_back(0xbad2u);
    for (uint32_t at = begin; at < end; at += kActorSize) DumpActor(b, static_cast<const uint8_t *>(Ptr(at)));
    if (cap - end <= 0x40 * kActorSize && (cap - end) % kActorSize == 0)
        for (uint32_t at = end; at < cap; at += kActorSize) {
            const auto *const e = static_cast<const uint8_t *>(Ptr(at));
            DumpRoomString(b, e), DumpRoomString(b, e + 0x20);
            b.push_back(Word(e + 0x40)), b.push_back(Word(e + 0x44)); // left behind, or the layout's filler: data
            DumpRoomString(b, e + 0x48), DumpRoomString(b, e + 0x68);
        }
}

// cSGResource's destructor leaves its base classes' vtables at +0 and in the virtual base (+0x64): learnt per side
// from a scratch object, then coded.
inline uint32_t gAfterBase[2][2], gDuringBase[2][2];
inline void LearnBaseVTables(difftest::Context &ctx)
{
    alignas(8) static uint8_t scratch[0x80];
    static int32_t vbt[3] = {0, 0x48, 0x50};
    for (int side = 0; side < 2; ++side) {
        std::memset(scratch, 0, sizeof(scratch));
        PutP(scratch + 0x1c, vbt);
        Put(scratch + 0x20, 0xffffffffu);
        if (side)
            nGZSceneGraph::cSGResourceAdapters::Destruct(reinterpret_cast<nGZSceneGraph::cSGResource *>(scratch), nullptr);
        else
            ctx.Original<void(__thiscall *)(void *)>(0xa3c2f0)(scratch);
        gAfterBase[side][0] = Word(scratch), gAfterBase[side][1] = Word(scratch + 0x64);
    }
}
inline void CodeBaseVTables(uint8_t *obj, int side)
{
    if (Word(obj) == gAfterBase[side][0]) Put(obj, 0x0ba5e000u);
    if (Word(obj + 0x64) == gAfterBase[side][1]) Put(obj + 0x64, 0x0ba5e001u);
}
// Codes for the probes' words in the log: cSGResource's vtables as the segment's release saw them (the image's on the
// original's side, ours on ours); the class's own tables (the face's, still at +0x6c then; the probes log them through
// Rec) as the image's.
#define CNFX_REC_(n, sym, rva) if (w == Rec(P(&VTF_##n))) w = Rec(VtWord(P(&VTF_##n)));
inline void CodeBaseVTableEvents(int side)
{
    for (uint32_t &w : svcfx::gEv)
        if (w == gDuringBase[side][0]) w = 0x0ba5e010u;
        else if (w == gDuringBase[side][1]) w = 0x0ba5e011u;
        else {
            CNFX_TABLES(CNFX_REC_)
        }
}
#undef CNFX_REC_

using scfx::Hook;

// ---- the reader's GetBool (slot 4) ----
inline uint32_t gReadBools[16];
inline unsigned gReadBool = 0;
inline uint32_t ReaderBool(svcfx::Obj *, uint32_t *)
{
    Ev(evReaderBool);
    Hook();
    return gReadBools[gReadBool++ % 16];
}
// The reader's GetUint32 (slot 10): the count (scfx::gCount) at the first call, then words in turn (the render groups
// and the two words), so each answer lands in its own place.
inline uint32_t gReadWords[16];
inline unsigned gReadWord = 0;
inline uint32_t ReaderWord(svcfx::Obj *, uint32_t *)
{
    Hook();
    const unsigned n = gReadWord++;
    return n ? gReadWords[(n - 1) % 16] : scfx::gCount;
}
// A bool answer: 0, 1 or another byte, its upper bytes drawn (only al is meant).
inline uint32_t DrawBool(std::mt19937 &rng)
{
    const unsigned k = rng() % 6;
    const uint32_t low = k < 2 ? 0 : k < 4 ? 1 : uint8_t(rng());
    return (rng() % 2 ? rng() & 0xffffff00u : 0) | low;
}

// ---- the writer's SetUint8 (slot 4): the low byte only ----
inline uint32_t WriterByte(svcfx::Obj *, uint32_t *a)
{
    Ev(evWriterByte), Ev(a[0] & 0xff);
    Hook();
    return Drawn(scfx::gWriteAnswer ^ 0x0400);
}
// ---- the writer's SetUint32 (slot 10): a new answer each call, so which write's result Write returns shows ----
inline uint32_t WriterWord(svcfx::Obj *, uint32_t *)
{
    Hook();
    return Drawn(scfx::gWriteAnswer++ ^ 0x1000);
}

// ---- the face's vtable copy ----
inline void *gCineVt[kFaceSlots];
inline void *gFaceBody[kFaceSlots]; // this side's: the image's thunks (original) or our bodies
inline bool gDecoy = false;         // slots 6 and 8-17 answer from the tables below (and may throw)
inline uint32_t gDecoyCount = 0, gDecoyWord2c = 0, gDecoyWord5c = 0;
inline uint32_t gDecoyWords[8];     // render groups by index % 8; flags too (their low byte, upper bytes drawn)
inline uint8_t gDecoyText[16];      // kTexts indices by (index * 4 + field) % 16

inline const char *DecoyText(unsigned k)
{
    char *const at = gText + 0x200 + 0x30 * (k % 8);
    std::strcpy(at, kTexts[gDecoyText[k % 16]]);
    return at;
}

template <class R> R Body(unsigned slot, void *self) { return reinterpret_cast<R(__fastcall *)(void *, void *)>(gFaceBody[slot])(self, nullptr); }
template <class R> R Body(unsigned slot, void *self, uint32_t i)
{
    return reinterpret_cast<R(__fastcall *)(void *, void *, uint32_t)>(gFaceBody[slot])(self, nullptr, i);
}

// Slots 6, 16 and 17: no argument.
template <unsigned K> uint32_t __fastcall FaceWord(void *self, void *)
{
    Ev(evCFace + K);
    if (gDecoy) {
        Hook();
        return K == 16 ? gDecoyCount : K == 6 ? gDecoyWord2c : gDecoyWord5c;
    }
    return Body<uint32_t>(K, self);
}
// Slots 8, 9, 14, 15: the texts (fields 0-3).
template <unsigned K> const char *__fastcall FaceText(void *self, void *, uint32_t i)
{
    Ev(evCFace + K), Ev(i);
    if (gDecoy) {
        Hook();
        return DecoyText(i * 4 + (K == 8 ? 0 : K == 9 ? 1 : K - 12));
    }
    return Body<const char *>(K, self, i);
}
// Slots 10-13: the render groups and the flags (al only: the whole register handed on; the writer keeps the low byte).
template <unsigned K> uint32_t __fastcall FaceValue(void *self, void *, uint32_t i)
{
    Ev(evCFace + K), Ev(i);
    if (gDecoy) {
        Hook();
        return gDecoyWords[(i + K) % 8];
    }
    if constexpr (K == 10) return Body<uint32_t>(K, self, i);
    else return 0x5a5a5a00u | Body<uint8_t>(K, self, i);
}

// The function under test on this side: the face vtable's entry (the image's thunk) or our hook row's adapter.
inline void *FaceFn(int side, unsigned slot)
{
    void *const image = GameAddress<void *>(kImageFaceVt)[slot];
    if (!side) return image;
    switch (slot) {
    case 2: return Code(&CA::AddActor);
    case 3: return Code(&CA::Erase);
    case 4: return Code(&CA::SetAutoAnimList);
    case 8: return Code(&CA::GetSGObjectName);
    case 9: return Code(&CA::GetActorName);
    case 10: return Code(&CA::GetRenderGroups);
    case 11: return Code(&CA::IsRequired);
    case 12: return Code(&CA::IsAutoCreate);
    case 13: return Code(&CA::IsAutoOrigin);
    case 14: return Code(&CA::GetAutoModel);
    case 15: return Code(&CA::GetAutoAnimList);
    case 16: return Code(&CA::Count);
    default: return image; // the image's shared bodies and adjustor (slots 0, 1, 5, 6, 7, 17)
    }
}

// The face's vtable copied (this side's entries), slots 6 and 8-17 logged, and put at +0x6c.
inline void FaceTables(uint8_t *obj, int side, bool decoy)
{
    for (unsigned i = 0; i < kFaceSlots; ++i) gCineVt[i] = gFaceBody[i] = FaceFn(side, i);
    gCineVt[6] = reinterpret_cast<void *>(&FaceWord<6>);
    gCineVt[8] = reinterpret_cast<void *>(&FaceText<8>);
    gCineVt[9] = reinterpret_cast<void *>(&FaceText<9>);
    gCineVt[10] = reinterpret_cast<void *>(&FaceValue<10>);
    gCineVt[11] = reinterpret_cast<void *>(&FaceValue<11>);
    gCineVt[12] = reinterpret_cast<void *>(&FaceValue<12>);
    gCineVt[13] = reinterpret_cast<void *>(&FaceValue<13>);
    gCineVt[14] = reinterpret_cast<void *>(&FaceText<14>);
    gCineVt[15] = reinterpret_cast<void *>(&FaceText<15>);
    gCineVt[16] = reinterpret_cast<void *>(&FaceWord<16>);
    gCineVt[17] = reinterpret_cast<void *>(&FaceWord<17>);
    gDecoy = decoy;
    PutP(obj + Obj::kFaceOffset, gCineVt);
}

inline void DrawDecoy(std::mt19937 &rng, uint32_t count)
{
    gDecoyCount = count;
    gDecoyWord2c = DrawWord(rng), gDecoyWord5c = DrawWord(rng);
    for (uint32_t &w : gDecoyWords) w = rng() % 2 ? DrawWord(rng) : DrawBool(rng);
    for (uint8_t &k : gDecoyText) k = uint8_t(DrawText(rng, false));
}

using Scope = scfx::Scope;
inline void StartCinematic()
{
    Start(), SetServices(), scfx::SetReader(), scfx::SetWriter();
    svcfx::gObjs[1].Set(4, "", 0, &ReaderBool);
    svcfx::gObjs[1].Set(10, "", 0, &ReaderWord);
    svcfx::gObjs[5].Set(4, "x", 0, &WriterByte);
    svcfx::gObjs[5].Set(10, "d", 0, &WriterWord);
    svcfx::AddRange(gCineVt, sizeof(gCineVt), 0x28000000);
    gDecoy = false, scfx::gWriteAnswer = 0x3000, gReadBool = 0, gReadWord = 0;
    for (unsigned i = 0; i < 16; ++i) gReadWords[i] = 0x1000 * (i + 1) + i;
}

// cSGResource's own vtables as its destructor puts them back before it releases the segment (the image's 0xe695a4 and
// its virtual base's on the original's side, our C++ class's on ours): learnt per side from a scratch object whose
// segment's release logs the probes, the image's found in the original's log and ours at the same place in ours.
inline void LearnReleaseVTables(difftest::Context &ctx)
{
    alignas(8) static uint8_t scratch[0x80];
    static int32_t vbt[3] = {0, 0x48, 0x50};
    Blob logs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        StartCinematic();
        std::memset(scratch, 0, sizeof(scratch));
        PutP(scratch + 0x1c, vbt);
        Put(scratch + 0x20, 0xffffffffu);
        PutP(scratch + 0x24, &gFakes[2]);
        gProbe[0] = scratch, gProbe[1] = scratch + 0x64;
        svcfx::gEv.clear();
        if (side)
            nGZSceneGraph::cSGResourceAdapters::Destruct(reinterpret_cast<nGZSceneGraph::cSGResource *>(scratch), nullptr);
        else
            ctx.Original<void(__thiscall *)(void *)>(0xa3c2f0)(scratch);
        gProbe[0] = gProbe[1] = nullptr;
        logs[side] = svcfx::gEv;
    }
    const uint32_t image = uint32_t(reinterpret_cast<uintptr_t>(ctx.Original<void (*)()>(0xe695a4)));
    for (size_t i = 0; i + 1 < logs[0].size(); ++i)
        if (logs[0][i] == image && logs[1].size() == logs[0].size()) {
            gDuringBase[0][0] = logs[0][i], gDuringBase[0][1] = logs[0][i + 1];
            gDuringBase[1][0] = logs[1][i], gDuringBase[1][1] = logs[1][i + 1];
            return;
        }
    std::abort(); // the release logged no probe: the scratch object no longer reaches it
}

} // namespace cnfx
