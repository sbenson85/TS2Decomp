// Differential tests for cCinematicScene's stream (lane 261120d, row AN-5d): Read (0xa1d650) and Write (0xa1dec0), the
// virtual base's slots 3 and 5, called through a copy of the virtual base's vtable (the image's vtordisp thunk on the
// original side, our body on ours); the face's slots through cnfx::FaceTables (logged; Write's in decoy mode answer
// from tables, counts of 2^31 and up included). The reader (svcfx::gObjs[1]) answers from a script, the writer
// (gObjs[5]) records in order. Fixture: tests/anim_res_cinematic_fx.h.
#include "anim_res_cinematic_fx.h"

namespace {

using namespace cnfx;

void Mark(difftest::Context &ctx, int side) { ctx.Mark(side ? "ours" : "original"); }

using ReadFn = void(__fastcall *)(void *, void *, void *);
using WriteFn = uint32_t(__fastcall *)(void *, void *, void *);

// The virtual base's vtable copied into gVt[1] (slots `slot` this side's functions), and put at +0x64.
void BaseTable(uint8_t *obj, int side, unsigned slot, void *ours, unsigned slot2 = 0, void *ours2 = nullptr)
{
    void *const *const vt = static_cast<void *const *>(Ptr(Word(obj + Obj::kSecondaryOffset)));
    for (unsigned i = 0; i < 25; ++i) gVt[1][i] = vt[i];
    if (side) {
        gVt[1][slot] = ours;
        if (ours2) gVt[1][slot2] = ours2;
    }
    PutP(obj + Obj::kSecondaryOffset, gVt[1]);
}

// ---- the cases' changes (gMutate) ----
unsigned gMutateAt = 0, gMutateSeen = 0;
uint32_t gMutateVersion = 0;
void MutateVersion() // the type record's version changed after a call
{
    if (++gMutateSeen != gMutateAt || !scfx::gTypeRecord) return;
    Ev(evMutate);
    static_cast<cPersistTypeInfo *>(scfx::gTypeRecord)->mVersion = gMutateVersion;
}
void LowerEnd() // the list's end lowered by one actor after a call (its strings left: a leak on both sides)
{
    if (++gMutateSeen != gMutateAt) return;
    const uint32_t begin = Word(gObj + 0x50), end = Word(gObj + 0x54);
    if (end <= begin) return;
    Ev(evMutate);
    Put(gObj + 0x54, end - kActorSize);
}

// cRZString::Sprintf (the image's 0x1ad6f7 and ours) stood in for on both sides: the image's formatting reaches CRT
// state the harness has not initialised. Each key is logged (Write builds and drops them: the order shows).
constexpr uint32_t evKey = 0x7e40;
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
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

// Below the lowest (0), each version (1-4), above the highest (5) and far above; the real ones again.
constexpr uint32_t kVersions[] = {0, 1, 2, 3, 4, 5, 0x80000000u, 0xffffffffu, 2, 3, 4, 4, 3, 1};

unsigned VersionPath(uint32_t v) { return v <= 5 ? v : 6; }

// The reader's texts: kTexts, and a few with a zero byte inside (copied up to it into actors, whole into the name).
std::string ReadText(std::mt19937 &rng, bool shortOnly)
{
    if (rng() % 8 == 0) {
        static const char kZero[] = "ab\0cd\0";
        return std::string(kZero, rng() % 2 ? 5 : 3);
    }
    return kTexts[DrawText(rng, shortOnly || rng() % 6 != 0)];
}

// The reader's GetGZStr (slot 22) seen before scfx's: which destination it is (the distinct strings in order of first
// use: the name, a reused local, a fresh one) and what that string holds as the call starts (its size and text), so a
// read into a fresh local where the image reuses one (still holding the earlier text) shows.
constexpr uint32_t evReadDest = 0x7e41;
const void *gReadDests[64];
unsigned gReadDestCount = 0;
uint32_t ReaderTextSeen(svcfx::Obj *self, uint32_t *a)
{
    const auto *const dest = static_cast<const uint8_t *>(Ptr(a[0]));
    unsigned k = 0;
    while (k < gReadDestCount && gReadDests[k] != dest) ++k;
    if (k == gReadDestCount && gReadDestCount < std::size(gReadDests)) gReadDests[gReadDestCount++] = dest;
    const uint32_t size = Word(dest + 0x14), room = Word(dest + 0x18); // the std::string at +4: size, capacity
    Ev(evReadDest), Ev(k), Ev(size), Ev(room);
    if (size < 0x400 && room >= size) {
        const char *const text = room > 15 ? static_cast<const char *>(Ptr(Word(dest + 4))) : reinterpret_cast<const char *>(dest + 4);
        char copy[0x400]; // no heap use inside a side
        std::memcpy(copy, text, size);
        copy[size] = 0;
        LogText(copy);
    }
    return scfx::ReaderText(self, a);
}
void SetReaderSeen()
{
    svcfx::gObjs[1].Set(22, "x", 0, &ReaderTextSeen);
    gReadDestCount = 0;
}

// The scene name's vtable for a Write case: a copy of the image's cRZString table whose slot 5 (ToChar) logs and
// answers another text, so Write must ask the name through its vtable (0xa1df1d), not read the buffer.
constexpr uint32_t evNameText = 0x7e42;
void *gNameVt[34];
char gNameText[16] = "decoy name";
const char *__fastcall NameToChar(const void *s, void *)
{
    Ev(evNameText), Ev(Rec(P(s)));
    return gNameText;
}

} // namespace

// ---- 0xa1d650: Read (virtual base slot 3) ----
DIFF_TEST(CinematicScene_Read, 0xa1d650)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    void *const ours = Code(&CA::Read);
    cnfx::Scope scope;
    static const char *const names[] = {"version 0",       "version 1",          "version 2",
                                        "version 3",       "version 4",          "version 5",
                                        "version 2^31 and up", "no actors",      "actors",
                                        "count 2^31 and up", "reader throws",    "allocation fails",
                                        "version changed mid-read", "zero inside a text", "appended",
                                        "record named",    "probe sees the list's end", "bool not 0 or 1"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng, 3, true);
        const uint32_t version = kVersions[rng() % std::size(kVersions)];
        const unsigned typeNames = rng() % 4;
        const bool huge = rng() % 8 == 0;
        const uint32_t count = huge ? (rng() % 2 ? 0xffffffffu : 0x80000000u + rng() % 0x100) : rng() % 4 ? rng() % 6 : 0;
        std::vector<std::string> texts;
        bool zero = false;
        for (unsigned i = 0; i < 48; ++i) {
            texts.push_back(ReadText(rng, huge));
            zero |= texts.back().size() != std::strlen(texts.back().c_str());
        }
        uint32_t bools[16];
        bool oddBool = false;
        for (uint32_t &v : bools) {
            v = DrawBool(rng);
            oddBool |= (v & 0xff) > 1;
        }
        uint32_t words[16];
        for (uint32_t &w : words) w = DrawWord(rng);
        const uint32_t throwAt = huge || rng() % 3 == 0 ? 1 + rng() % 50 : 0;
        const int failAt = rng() % 4 == 0 ? int(1 + rng() % 14) : 0;
        const unsigned mutateAt = rng() % 5 == 0 ? 1 + rng() % 16 : 0;
        const uint32_t mutateVersion = kVersions[rng() % std::size(kVersions)];
        const bool probe = rng() % 4 == 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            SetReaderSeen();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            FaceTables(gObj, side, false);
            BaseTable(gObj, side, 3, ours);
            gVersion = version, gTypeNames = typeNames, scfx::gCount = count;
            scfx::gReadTexts = texts;
            std::memcpy(gReadBools, bools, sizeof(bools));
            std::memcpy(gReadWords, words, sizeof(words));
            gMutateAt = mutateAt, gMutateSeen = 0, gMutateVersion = mutateVersion;
            if (mutateAt) gMutate = &MutateVersion;
            if (probe) gProbe[0] = gObj + 0x54;
            Blob &b = out[side];
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                gFailAt = failAt;
                reinterpret_cast<ReadFn>(gVt[1][3])(gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[1]);
            });
            gThrowAt = 0, gFailAt = 0, gMutate = nullptr, gProbe[0] = nullptr;
            if (!side) ended = e;
            b.push_back(scfx::gReadText), b.push_back(gReadBool), b.push_back(gReadWord), b.push_back(gMutateSeen);
            scfx::gConstructorThrew = e != 0 && failAt != 0; // the room's table word: see anim_res_scene_fx.h
            cnfx::DumpObject(b, gObj);
            scfx::gConstructorThrew = false;
            Events(b);
            EndSide(b);
        }
        paths.Hit(VersionPath(version));
        paths.Hit(huge ? 9 : count ? 8 : 7);
        if (ended == 1) paths.Hit(10);
        if (ended == 2) paths.Hit(11);
        if (mutateAt && gMutateSeen >= mutateAt) paths.Hit(12);
        if (zero) paths.Hit(13);
        if (s.count && count) paths.Hit(14);
        if (typeNames & 1) paths.Hit(15);
        if (probe && count) paths.Hit(16);
        if (oddBool && count) paths.Hit(17);
        if (!svcfx::Same(ctx, out[0], out[1], "read", seed)) return;
    }
    paths.Check(ctx, "read");
}

// ---- 0xa1dec0: Write (virtual base slot 5) ----
DIFF_TEST(CinematicScene_Write, 0xa1dec0)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    void *const ours = Code(&CA::Write);
    cnfx::Scope scope;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"no actors",     "actors",         "decoy answers", "count 2^31 and up",
                                        "writer throws", "allocation fails", "count lowered mid-write",
                                        "long texts",    "ten actors and up", "type name null", "segment",
                                        "flags not 0 or 1", "name's vtable a decoy"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng, 5, rng() % 2 != 0);
        const bool decoy = rng() % 3 == 0;
        std::mt19937 decoyRng(rng());
        const bool huge = decoy && rng() % 3 == 0;
        const uint32_t decoyCount = huge ? (rng() % 2 ? 0xffffffffu : 0x80000000u + rng() % 0x100)
                                         : rng() % 4 == 0 ? 10 + rng() % 4 : rng() % 9;
        const uint32_t throwAt = huge || rng() % 3 == 0 ? 1 + rng() % 80 : 0;
        const int failAt = rng() % 4 == 0 ? int(1 + rng() % 8) : 0;
        const unsigned mutateAt = !decoy && s.count && rng() % 4 == 0 ? 1 + rng() % 24 : 0;
        const int nullAt = rng() % 10 == 0 ? 1 : 0;
        const unsigned layout = rng();
        const bool nameDecoy = rng() % 3 == 0;
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::memcpy(gNameVt, GameAddress<const void>(cRZString::kVTable), sizeof(gNameVt));
            gNameVt[5] = reinterpret_cast<void *>(&NameToChar);
            svcfx::AddRange(gNameVt, sizeof(gNameVt), 0x26100000);
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            std::mt19937 dr = decoyRng;
            DrawDecoy(dr, decoyCount);
            FaceTables(gObj, side, decoy);
            BaseTable(gObj, side, 5, ours);
            gMutateAt = mutateAt, gMutateSeen = 0;
            if (mutateAt) gMutate = &LowerEnd;
            const uint32_t nameVt = Word(gObj + 0x30);
            if (nameDecoy) PutP(gObj + 0x30, gNameVt);
            Blob &b = out[side];
            uint32_t r = 0;
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                gFailAt = failAt;
                gNullAt = nullAt;
                r = reinterpret_cast<WriteFn>(gVt[1][5])(gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[5]);
            });
            if (nameDecoy) Put(gObj + 0x30, nameVt);
            gThrowAt = 0, gFailAt = 0, gNullAt = 0, gMutate = nullptr;
            if (!side) ended = e;
            b.push_back(r), b.push_back(gMutateSeen);
            cnfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        const uint32_t count = decoy ? decoyCount : s.count;
        paths.Hit(count ? 1 : 0);
        if (decoy) paths.Hit(huge ? 3 : 2);
        if (ended == 1) paths.Hit(4);
        if (ended == 2) paths.Hit(5);
        if (mutateAt && gMutateSeen >= mutateAt) paths.Hit(6);
        if (HasLong(s) || std::strlen(kTexts[s.name]) > 15) paths.Hit(7);
        if (count >= 10 && !ended) paths.Hit(8);
        if (nullAt) paths.Hit(9);
        if (s.segment) paths.Hit(10);
        bool oddFlag = false;
        for (const LaidActor &a : s.actors)
            for (uint8_t f : a.flags) oddFlag |= f > 1;
        if (oddFlag && !decoy) paths.Hit(11);
        if (nameDecoy) paths.Hit(12);
        if (!svcfx::Same(ctx, out[0], out[1], "write", seed)) return;
    }
    paths.Check(ctx, "write");
}

// ---- Read, then Write: a scene read from the script (every version) written back ----
DIFF_TEST(CinematicScene_ReadThenWrite, 0xa1dec0)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kCineCtor);
    void *const oursRead = Code(&CA::Read);
    void *const oursWrite = Code(&CA::Write);
    cnfx::Scope scope;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"version 1", "version 2", "version 3", "version 4", "actors", "no actors"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t version = 1 + rng() % 4;
        const uint32_t count = rng() % 5 ? rng() % 6 : 0;
        std::vector<std::string> texts;
        for (unsigned i = 0; i < 48; ++i) texts.push_back(ReadText(rng, rng() % 2 != 0));
        uint32_t bools[16];
        for (uint32_t &v : bools) v = DrawBool(rng);
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, Laid{}, fill);
            FaceTables(gObj, side, false);
            BaseTable(gObj, side, 3, oursRead, 5, oursWrite);
            gVersion = version, gTypeNames = 0, scfx::gCount = count;
            scfx::gReadTexts = texts;
            std::memcpy(gReadBools, bools, sizeof(bools));
            Blob &b = out[side];
            uint32_t r = 0;
            Ended(b, [&] {
                reinterpret_cast<ReadFn>(gVt[1][3])(gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[1]);
                r = reinterpret_cast<WriteFn>(gVt[1][5])(gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[5]);
            });
            b.push_back(r);
            cnfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(version - 1);
        paths.Hit(count ? 4 : 5);
        if (!svcfx::Same(ctx, out[0], out[1], "read then write", seed)) return;
    }
    paths.Check(ctx, "read then write");
}

// ---- the vtable route (lane 261122k): every slot of the class's own, through the tables the object carries ----
// As AnimScene_Slots (tests/anim_res_scene_stream.cpp): the object built by this side's constructor (the image's
// 0xa1cf90, or our compiler's), laid with actors and a name, and each case calls one slot of the vtable it carries at
// the primary (+0), the virtual base (+0x64) or the face (+0x6c), `this` that face. The face's slots 0, 1, 5, 6, 7 and
// 17 (the image's folded bodies and adjustor, no hook row) are ours only through this route. The cases: primary 0
// QueryInterface, 1 AddRef, 12 the deleting destructor (flags 0); the virtual base's 0, 3 Read, 4 GetTypeInfo, 5 Write
// (declared void: its eax not compared), 18 / 19 (their texts); the face's eighteen. Left out, as for the scene:
// cGZPersistResource's and cSGResource's slots, Release.
namespace {

struct CineSlot {
    uint8_t face; // 0 primary, 1 the virtual base, 2 the face
    uint8_t slot;
};
constexpr CineSlot kCineSlots[] = {{0, 0},  {0, 1},  {0, 12}, {1, 0},  {1, 3},  {1, 4},  {1, 5},  {1, 18}, {1, 19},
                                   {2, 0},  {2, 1},  {2, 2},  {2, 3},  {2, 4},  {2, 5},  {2, 6},  {2, 7},  {2, 8},
                                   {2, 9},  {2, 10}, {2, 11}, {2, 12}, {2, 13}, {2, 14}, {2, 15}, {2, 16}, {2, 17}};
constexpr uint32_t kCineFaceAt[3] = {0, Obj::kSecondaryOffset, Obj::kFaceOffset};

template <class R, class... A> R CallAt(void *self, unsigned slot, A... a)
{
    return reinterpret_cast<R(__fastcall *)(void *, void *, A...)>(vtfaces::SlotOf(self, slot))(self, nullptr, a...);
}

} // namespace

DIFF_TEST(CinematicScene_Slots, 0xa1cf90)
{
    const CtorFn ctors[2] = {ctx.Original<CtorFn>(kCineCtor), OurCtor()};
    cnfx::Scope scope;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    LearnBaseVTables(ctx);
    static const char *const names[] = {"primary", "virtual base", "face", "face, no actors", "actors"};
    Paths<std::size(names)> paths{names};
    static const uint32_t kIids[] = {0x5b0aaa74, 0x2d51f03a, 0x4d51f042, 0x9b4bbca3, 0x456b8f1d, 1};
    for (uint32_t seed = 0; seed < 2700; ++seed) {
        std::mt19937 rng(seed + 32000);
        const CineSlot c = kCineSlots[seed % std::size(kCineSlots)];
        const Laid s = DrawLaid(rng, 4, true);
        const uint32_t iid = kIids[rng() % std::size(kIids)];
        const uint32_t index = s.count ? rng() % s.count : 0;
        const unsigned text = DrawText(rng, rng() % 2 != 0);
        const uint32_t word = DrawWord(rng);
        const uint32_t flags[3] = {DrawBool(rng), DrawBool(rng), DrawBool(rng)};
        const uint32_t readCount = rng() % 3, readVersion = 1 + rng() % 4;
        std::vector<std::string> texts;
        for (unsigned i = 0; i < 24; ++i) texts.push_back(ReadText(rng, true));
        uint32_t bools[16];
        for (uint32_t &v : bools) v = DrawBool(rng);
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartCinematic();
            std::mt19937 fill(layout);
            Lay(ctors[side], gObj, s, fill);
            gVersion = readVersion, gTypeNames = 0, scfx::gCount = readCount;
            scfx::gReadTexts = texts;
            std::memcpy(gReadBools, bools, sizeof(bools));
            Put(gArea + 0x100, 0x5e771e00u);
            uint8_t *const self = gObj + kCineFaceAt[c.face];
            const char *const t = kTexts[text];
            Blob &b = out[side];
            bool alive = true;
            Ended(b, [&] {
                switch (c.face * 32 + c.slot) {
                case 0: case 32: // QueryInterface
                    b.push_back(CallAt<uint32_t>(self, 0, iid, reinterpret_cast<void **>(gArea + 0x100)) & 0xff);
                    b.push_back(Rec(VtWord(Word(gArea + 0x100))));
                    break;
                case 1: b.push_back(CallAt<uint32_t>(self, 1)); break;
                case 12:
                    b.push_back(Rec(P(CallAt<void *>(self, 12, 0u))));
                    CodeBaseVTables(gObj, side);
                    alive = false;
                    break;
                case 32 + 3: CallAt<void>(self, 3, static_cast<void *>(&svcfx::gObjs[1])); break;
                case 32 + 4: {
                    auto *const info = static_cast<cPersistTypeInfo *>(CallAt<void *>(self, 4, gArea + 0x100));
                    b.push_back(Rec(P(info))), b.push_back(info->mTypeId), b.push_back(info->mVersion);
                    if (info->mName) LogString(info->mName), Ev(Slot(info->mName, 2));
                    break;
                }
                case 32 + 5: CallAt<void>(self, 5, static_cast<void *>(&svcfx::gObjs[5])); break;
                case 32 + 18: case 32 + 19: LogText(CallAt<const char *>(self, c.slot)); break;
                case 64 + 0: case 64 + 5: CallAt<void>(self, c.slot, word); break;
                case 64 + 1: b.push_back(Rec(P(CallAt<void *>(self, 1, t)))); break;
                case 64 + 2:
                    CallAt<void>(self, 2, t, kTexts[(text + 1) % kShortTexts], word, flags[0], flags[1], flags[2],
                                 text % 3 ? t : nullptr, text % 2 ? t : nullptr);
                    break;
                case 64 + 3:
                    if (s.count) CallAt<void>(self, 3, index);
                    break;
                case 64 + 4:
                    if (s.count) b.push_back(Rec(P(CallAt<void *>(self, 4, index, t))));
                    break;
                case 64 + 6: case 64 + 16: case 64 + 17: b.push_back(CallAt<uint32_t>(self, c.slot)); break;
                case 64 + 7: LogText(CallAt<const char *>(self, 7)); break;
                case 64 + 10:
                    if (s.count) b.push_back(CallAt<uint32_t>(self, 10, index));
                    break;
                case 64 + 11: case 64 + 12: case 64 + 13: // al only
                    if (s.count) b.push_back(CallAt<uint32_t>(self, c.slot, index) & 0xff);
                    break;
                default: // 8, 9, 14, 15: an actor's text (none without actors)
                    if (s.count) LogText(CallAt<const char *>(self, c.slot, index));
                }
            });
            cnfx::DumpObject(b, gObj, alive);
            Events(b);
            EndSide(b);
        }
        paths.Hit(c.face);
        if (c.face == 2 && !s.count) paths.Hit(3);
        if (s.count) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "slots", seed)) return;
    }
    paths.Check(ctx, "slots");
}
