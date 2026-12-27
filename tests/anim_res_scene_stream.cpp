// Differential tests for cAnimScene's stream (lane 261120c, row AN-5c): Read (0xa1be00) and Write (0xa1c690), the
// virtual base's slots 3 and 5, called through a copy of the virtual base's vtable (the image's vtordisp thunk on the
// original side, our body on ours); the face's slots through scfx::FaceTables (logged; Write's in decoy mode answer
// from tables, counts of 2^31 and up included). The reader (svcfx::gObjs[1]) answers from a script, the writer
// (gObjs[5]) records in order. Fixture: tests/anim_res_scene_fx.h.
#include "anim_res_scene_fx.h"

namespace {

using namespace scfx;

void Mark(difftest::Context &ctx, int side) { ctx.Mark(side ? "ours" : "original"); }

using ReadFn = void(__fastcall *)(void *, void *, void *);
using WriteFn = uint32_t(__fastcall *)(void *, void *, void *);

// The virtual base's vtable copied into gVt[1] (slot `slot` this side's function), and put at +0x5c.
void BaseTable(uint8_t *obj, int side, unsigned slot, void *ours)
{
    void *const *const vt = static_cast<void *const *>(Ptr(Word(obj + Obj::kSecondaryOffset)));
    for (unsigned i = 0; i < 25; ++i) gVt[1][i] = vt[i];
    if (side) gVt[1][slot] = ours;
    PutP(obj + Obj::kSecondaryOffset, gVt[1]);
}

// ---- the cases' changes (gMutate) ----
unsigned gMutateAt = 0, gMutateSeen = 0;
uint32_t gMutateVersion = 0;
void MutateVersion() // the type record's version changed after a call
{
    if (++gMutateSeen != gMutateAt || !gTypeRecord) return;
    Ev(evMutate);
    static_cast<cPersistTypeInfo *>(gTypeRecord)->mVersion = gMutateVersion;
}
void LowerEnd() // the list's end lowered by one event after a call (its strings left: a leak on both sides)
{
    if (++gMutateSeen != gMutateAt) return;
    const uint32_t begin = Word(gObj + 0x2c), end = Word(gObj + 0x30);
    if (end <= begin) return;
    Ev(evMutate);
    Put(gObj + 0x30, end - kEventSize);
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

constexpr uint32_t kVersions[] = {0, 1, 2, 3, 4, 5, 0x80000000u, 0xffffffffu, 2, 3, 4, 4};

unsigned VersionPath(uint32_t v) { return v <= 5 ? v : 6; }

// The reader's texts: kTexts, and a few with a zero byte inside (copied up to it into events, whole into the name).
std::string ReadText(std::mt19937 &rng, bool shortOnly)
{
    if (rng() % 8 == 0) {
        static const char kZero[] = "ab\0cd\0";
        return std::string(kZero, rng() % 2 ? 5 : 3);
    }
    return kTexts[DrawText(rng, shortOnly || rng() % 6 != 0)];
}

} // namespace

// ---- 0xa1be00: Read (virtual base slot 3) ----
DIFF_TEST(AnimScene_Read, 0xa1be00)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    void *const ours = Code(&SA::Read);
    scfx::Scope scope;
    static const char *const names[] = {"version 0",    "version 1",           "version 2",          "version 3",
                                        "version 4",    "version 5",           "version 2^31 and up", "no events",
                                        "events",       "count 2^31 and up",   "reader throws",      "allocation fails",
                                        "version changed mid-read", "zero inside a text", "appended", "record named",
                                        "probe sees the list's end"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng, 3, true);
        const uint32_t version = kVersions[rng() % std::size(kVersions)];
        const unsigned typeNames = rng() % 4;
        const bool huge = rng() % 8 == 0;
        const uint32_t count = huge ? (rng() % 2 ? 0xffffffffu : 0x80000000u + rng() % 0x100) : rng() % 4 ? rng() % 7 : 0;
        std::vector<std::string> texts;
        bool zero = false;
        for (unsigned i = 0; i < 48; ++i) {
            texts.push_back(ReadText(rng, huge));
            zero |= texts.back().size() != std::strlen(texts.back().c_str());
        }
        float times[16];
        for (float &t : times) t = rng() % 4 ? kTimes[rng() % std::size(kTimes)] : SomeFloat(rng);
        const uint32_t throwAt = huge || rng() % 3 == 0 ? 1 + rng() % 40 : 0;
        const int failAt = rng() % 4 == 0 ? int(1 + rng() % 10) : 0;
        const unsigned mutateAt = rng() % 5 == 0 ? 1 + rng() % 12 : 0;
        const uint32_t mutateVersion = kVersions[rng() % std::size(kVersions)];
        const bool probe = rng() % 4 == 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            FaceTables(gObj, side, false);
            BaseTable(gObj, side, 3, ours);
            gVersion = version, gTypeNames = typeNames, gCount = count;
            gReadTexts = texts;
            std::memcpy(gReadTimes, times, sizeof(times));
            gMutateAt = mutateAt, gMutateSeen = 0, gMutateVersion = mutateVersion;
            if (mutateAt) gMutate = &MutateVersion;
            if (probe) gProbe[0] = gObj + 0x30;
            Blob &b = out[side];
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                gFailAt = failAt;
                reinterpret_cast<ReadFn>(gVt[1][3])(gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[1]);
            });
            gThrowAt = 0, gFailAt = 0, gMutate = nullptr, gProbe[0] = nullptr;
            if (!side) ended = e;
            b.push_back(gReadText), b.push_back(gReadTime), b.push_back(gMutateSeen);
            scfx::gConstructorThrew = e != 0 && failAt != 0; // the room's table word: see anim_res_scene_fx.h
            scfx::DumpObject(b, gObj);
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
        if (!svcfx::Same(ctx, out[0], out[1], "read", seed)) return;
    }
    paths.Check(ctx, "read");
}

// ---- 0xa1c690: Write (virtual base slot 5) ----
DIFF_TEST(AnimScene_Write, 0xa1c690)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    void *const ours = Code(&SA::Write);
    scfx::Scope scope;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"no events",        "events",        "decoy answers",   "count 2^31 and up",
                                        "writer throws",    "allocation fails", "count lowered mid-write",
                                        "long texts",       "ten events and up", "type name null", "segment"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed);
        const Laid s = DrawLaid(rng, 6, rng() % 2 != 0);
        const bool decoy = rng() % 3 == 0;
        std::mt19937 decoyRng(rng());
        const bool huge = decoy && rng() % 3 == 0;
        const uint32_t decoyCount = huge ? (rng() % 2 ? 0xffffffffu : 0x80000000u + rng() % 0x100)
                                         : rng() % 4 == 0 ? 10 + rng() % 4 : rng() % 9;
        const uint32_t throwAt = huge || rng() % 3 == 0 ? 1 + rng() % 60 : 0;
        const int failAt = rng() % 4 == 0 ? int(1 + rng() % 8) : 0;
        const unsigned mutateAt = !decoy && s.count && rng() % 4 == 0 ? 1 + rng() % 16 : 0;
        const int nullAt = rng() % 10 == 0 ? 1 : 0;
        const unsigned layout = rng();
        Blob out[2];
        int ended = 0;
        uint32_t result = 0;
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, s, fill);
            std::mt19937 dr = decoyRng;
            DrawDecoy(dr, decoyCount);
            FaceTables(gObj, side, decoy);
            BaseTable(gObj, side, 5, ours);
            gMutateAt = mutateAt, gMutateSeen = 0;
            if (mutateAt) gMutate = &LowerEnd;
            Blob &b = out[side];
            uint32_t r = 0;
            const int e = Ended(b, [&] {
                gThrowAt = throwAt;
                gFailAt = failAt;
                gNullAt = nullAt;
                r = reinterpret_cast<WriteFn>(gVt[1][5])(gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[5]);
            });
            gThrowAt = 0, gFailAt = 0, gNullAt = 0, gMutate = nullptr;
            if (!side) ended = e, result = r;
            b.push_back(r), b.push_back(gMutateSeen);
            scfx::DumpObject(b, gObj);
            Events(b);
            EndSide(b);
        }
        const uint32_t count = decoy ? decoyCount : s.count;
        paths.Hit(count ? 1 : 0);
        if (decoy) paths.Hit(huge ? 3 : 2);
        if (ended == 1) paths.Hit(4);
        if (ended == 2) paths.Hit(5);
        if (mutateAt && gMutateSeen >= mutateAt) paths.Hit(6);
        bool longText = std::strlen(kTexts[s.name]) > 15;
        for (const auto &t : s.texts)
            for (uint8_t k : t) longText |= std::strlen(kTexts[k]) > 15;
        if (longText) paths.Hit(7);
        if (count >= 10 && !ended) paths.Hit(8);
        if (nullAt) paths.Hit(9);
        if (s.segment) paths.Hit(10);
        (void)result;
        if (!svcfx::Same(ctx, out[0], out[1], "write", seed)) return;
    }
    paths.Check(ctx, "write");
}

// ---- Read, then Write: a scene read from the script (every version) written back ----
DIFF_TEST(AnimScene_ReadThenWrite, 0xa1c690)
{
    const CtorFn imageCtor = ctx.Original<CtorFn>(kSceneCtor);
    void *const oursRead = Code(&SA::Read);
    void *const oursWrite = Code(&SA::Write);
    scfx::Scope scope;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    static const char *const names[] = {"version 1", "version 2", "version 3", "version 4", "events", "no events"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t version = 1 + rng() % 4;
        const uint32_t count = rng() % 5 ? rng() % 6 : 0;
        std::vector<std::string> texts;
        for (unsigned i = 0; i < 48; ++i) texts.push_back(ReadText(rng, rng() % 2 != 0));
        float times[16];
        for (float &t : times) t = kTimes[rng() % std::size(kTimes)];
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(imageCtor, gObj, Laid{}, fill);
            FaceTables(gObj, side, false);
            void *const *const vt = static_cast<void *const *>(Ptr(Word(gObj + Obj::kSecondaryOffset)));
            for (unsigned i = 0; i < 25; ++i) gVt[1][i] = vt[i];
            if (side) gVt[1][3] = oursRead, gVt[1][5] = oursWrite;
            PutP(gObj + Obj::kSecondaryOffset, gVt[1]);
            gVersion = version, gTypeNames = 0, gCount = count;
            gReadTexts = texts;
            std::memcpy(gReadTimes, times, sizeof(times));
            Blob &b = out[side];
            uint32_t r = 0;
            Ended(b, [&] {
                reinterpret_cast<ReadFn>(gVt[1][3])(gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[1]);
                r = reinterpret_cast<WriteFn>(gVt[1][5])(gObj + Obj::kSecondaryOffset, nullptr, &svcfx::gObjs[5]);
            });
            b.push_back(r);
            scfx::DumpObject(b, gObj);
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
// The object is built by this side's constructor (the image's 0xa1b460 on the original side, our compiler's on ours:
// the image's tables, or ours), laid with events and a name, and each case calls one slot of the vtable it carries at
// the primary (+0), the virtual base (+0x5c) or the face (+0x64), with `this` that face: the image's vtordisp thunks on
// one side, our compiler's on the other. A table at the wrong face, a slot moved, a wrong thunk distance or a body
// routed to another slot shows. The cases: primary 0 QueryInterface, 1 AddRef, 12 the deleting destructor (flags 0);
// the virtual base's 0 QueryInterface, 3 Read, 4 GetTypeInfo, 5 Write, 18 / 19 the records (their texts: the image
// answers its own .rdata, we our literals); the face's twelve. Left out: the cGZPersistResource key slots (primary
// 3-11) and cSGResource's virtual-base slots (6-17, 20-24), which are cSGResource's bodies, tested with it
// (tests/sg_resource_class.cpp); Release (it may free the laid object).
namespace {

struct SceneSlot {
    uint8_t face; // 0 primary, 1 the virtual base, 2 the face
    uint8_t slot;
};
constexpr SceneSlot kSceneSlots[] = {{0, 0},  {0, 1},  {0, 12}, {1, 0},  {1, 3},  {1, 4},  {1, 5},  {1, 18},
                                     {1, 19}, {2, 0},  {2, 1},  {2, 2},  {2, 3},  {2, 4},  {2, 5},  {2, 6},
                                     {2, 7},  {2, 8},  {2, 9},  {2, 10}, {2, 11}};
constexpr uint32_t kFaceAt[3] = {0, Obj::kSecondaryOffset, Obj::kFaceOffset};

template <class R, class... A> R CallAt(void *self, unsigned slot, A... a)
{
    return reinterpret_cast<R(__fastcall *)(void *, void *, A...)>(vtfaces::SlotOf(self, slot))(self, nullptr, a...);
}

} // namespace

DIFF_TEST(AnimScene_Slots, 0xa1b460)
{
    const CtorFn ctors[2] = {ctx.Original<CtorFn>(kSceneCtor), OurCtor()};
    scfx::Scope scope;
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    LearnBaseVTables(ctx);
    static const char *const names[] = {"primary", "virtual base", "face", "face, no events", "events"};
    Paths<std::size(names)> paths{names};
    static const uint32_t kIids[] = {0x5b0aaa74, 0x499743df, 0x499743e5, 0x9b4bbca3, 0x456b8f1d, 1};
    for (uint32_t seed = 0; seed < 2100; ++seed) {
        std::mt19937 rng(seed + 31000);
        const SceneSlot c = kSceneSlots[seed % std::size(kSceneSlots)];
        const Laid s = DrawLaid(rng, 4, true);
        const uint32_t iid = kIids[rng() % std::size(kIids)];
        const uint32_t index = s.count ? rng() % s.count : 0;
        const unsigned text = DrawText(rng, rng() % 2 != 0);
        const float time = kTimes[rng() % std::size(kTimes)];
        const uint32_t readCount = rng() % 3, readVersion = 1 + rng() % 4;
        std::vector<std::string> texts;
        for (unsigned i = 0; i < 20; ++i) texts.push_back(ReadText(rng, true));
        float times[16];
        for (float &t : times) t = kTimes[rng() % std::size(kTimes)];
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            Mark(ctx, side);
            StartScene();
            std::mt19937 fill(layout);
            Lay(ctors[side], gObj, s, fill);
            gVersion = readVersion, gTypeNames = 0, gCount = readCount;
            gReadTexts = texts;
            std::memcpy(gReadTimes, times, sizeof(times));
            Put(gArea + 0x100, 0x5e771e00u);
            uint8_t *const self = gObj + kFaceAt[c.face];
            Blob &b = out[side];
            bool alive = true;
            Ended(b, [&] {
                const unsigned k = c.face * 32 + c.slot;
                switch (k) {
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
                case 32 + 5: CallAt<void>(self, 5, static_cast<void *>(&svcfx::gObjs[5])); break; // declared void

                case 32 + 18: case 32 + 19: LogText(CallAt<const char *>(self, c.slot)); break;
                case 64 + 0: {
                    const char *const t = kTexts[text];
                    CallAt<void>(self, 0, time, t, kTexts[(text + 1) % kShortTexts], t, "", t);
                    break;
                }
                case 64 + 1:
                    if (s.count) CallAt<void>(self, 1, index);
                    break;
                case 64 + 2: CallAt<void>(self, 2); break;
                case 64 + 3: b.push_back(Rec(P(CallAt<void *>(self, 3, kTexts[text])))); break;
                case 64 + 4:
                    if (s.count) {
                        const float r = CallAt<float>(self, 4, index);
                        uint32_t bits;
                        std::memcpy(&bits, &r, 4);
                        b.push_back(bits);
                    }
                    break;
                case 64 + 10: b.push_back(CallAt<uint32_t>(self, 10)); break;
                case 64 + 11: LogText(CallAt<const char *>(self, 11)); break;
                default: // 5-9: an event's text (none without events)
                    if (s.count) LogText(CallAt<const char *>(self, c.slot, index));
                }
            });
            scfx::DumpObject(b, gObj, alive);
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
