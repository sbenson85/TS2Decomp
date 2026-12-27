// Differential tests for nGZSceneDBAnim::cActiveAnimLoco's cycle adders and its update (lane 261121g, row AN-6e part
// b): primary slots 17 AddCycle 0x9fd460 and 18 AddSlotCycles 0x9fd6b0 (through the object's vtable copy) and the
// face's slot 0 Update 0x9f9b80 (through a copy of the face's table, behind the image's thunk or the same adjustment);
// and the class's vtable route, every slot through the tables the object carries (ActiveAnimLoco_Slots, at the end).
// Fixture: tests/anim_active_loco_fx.h; the shells and fakes added here:
//   - the framework (0x1ae18d and our GZCOM, stood in): fake kFw, whose slot 3 (class id, iid, out)
//     is logged, then fills the out word with the next cycle of gCreate (counted) unless the call threw;
//   - the face's slots 12 and 13 (through the object's vbptr, word 2): logged with their receiver, answered by fake kOF
//     (X, the shell sX, and Y, fake kY); X's unknown (its row's word 1: fake kXU or kXU + 1) answers QueryInterface with
//     the set (shell sQ, counted on fake kQU); the set's face (its row's word 2: shell sQF or sQF + 1) answers slots 2,
//     13 and 60; Y's slot 10 answers Z (fake kZ), whose slot 1 takes five arguments.
#include "anim_active_loco_fx.h"
#include "rz/StaticGetters.h"

namespace {

using namespace locofx;

enum : uint32_t { evCreated = 0x6e10, evFace = 0x6e11, evTell = 0x6e12, evQuery = 0x6e13 };

// ---- the framework ----
unsigned gCreate[8], gCreated = 0;
void (*gOnCreate)(unsigned k) = nullptr; // after the k-th cycle handed out (from 1)
void *StandFramework()
{
    Stand(0x10);
    Counted();
    return &gL[kFw];
}
uint32_t __fastcall FwCreate(Fake *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    Ev(evCreated), Ev(Rec(P(*out)));
    const uint32_t a[] = {cls, iid};
    const uint32_t r = Dispatch(self, 3, a, 2);
    const unsigned c = gCreate[gCreated++ % std::size(gCreate)];
    *out = Cycle(c);
    ++gL[CycUnk(c)].refs;
    if (gOnCreate) gOnCreate(gCreated);
    return r;
}

// ---- the update's shells ----
uint32_t __fastcall FaceAsk12(void *f, void *)
{
    Ev(evFace), Ev(Rec(P(f)));
    return Slot(&gL[kOF], 12);
}
uint32_t __fastcall FaceAsk13(void *f, void *)
{
    Ev(evFace + 0x100), Ev(Rec(P(f)));
    return Slot(&gL[kOF], 13);
}
uint32_t __fastcall XQuery(Fake *self, void *, uint32_t riid, void **ppv)
{
    Ev(evQuery), Ev(Rec(P(*ppv)));
    const uint32_t a[] = {riid};
    const uint32_t r = Dispatch(self, 0, a, 1);
    *ppv = Ls(sQ);
    ++gL[kQU].refs;
    return r;
}
uint32_t __fastcall ZTell(Fake *self, void *, uint32_t a, uint32_t b, uint32_t c, uint32_t d, uint32_t e)
{
    Ev(evTell), Ev(d), Ev(e);
    const uint32_t v[] = {a, b, c};
    return Dispatch(self, 1, v, 3);
}

// The cycles' slots the adders and the update call (each answering by call, gAns): 0 the update (time, target, set), 2
// Clear, 3, 4, 7-21 and 23-27 the settings (a word each), 31 the link (a pointer), 34 kept, 36 and 37 the found
// checks (words), 50 the weight (a float).
void CycleSlotsAdd()
{
    for (unsigned c = 0; c < kCycles; ++c) {
        LShell(sCyc0 + c, CycLo(c), CycUnk(c),
               {LOCO_F3(0),  LOCO_F0(2),  LOCO_F1(3),  LOCO_F1(4),  LOCO_F1(7),  LOCO_F1(8),  LOCO_F1(9),
                LOCO_F1(10), LOCO_F1(11), LOCO_F1(12), LOCO_F1(13), LOCO_F1(14), LOCO_F1(15), LOCO_F1(16),
                LOCO_F1(17), LOCO_F1(18), LOCO_F1(19), LOCO_F1(20), LOCO_F1(21), LOCO_F1(23), LOCO_F1(24),
                LOCO_F1(25), LOCO_F1(26), LOCO_F1(27), LOCO_F1(31), LOCO_F0(34), LOCO_F0(36), LOCO_F0(37),
                LOCO_FF(50)});
        Fake &lo = gL[CycLo(c)], &hi = gL[CycLo(c) + 1];
        lo.Set(0, "dpp", 0, &Answer);
        lo.Set(2, "", 0, &Answer), lo.noThrow[2] = false;
        for (unsigned s : {3u, 4u, 7u, 8u, 9u, 10u, 11u, 12u, 13u, 14u, 15u, 16u, 17u, 18u, 19u, 20u, 21u, 23u, 24u, 25u,
                           26u, 27u})
            lo.Set(s, "d", 0, &Answer);
        lo.Set(31, "p", 0, &Answer);
        for (unsigned s : {2u, 4u, 5u}) hi.Set(s, "", 0, &Answer), hi.noThrow[s] = false;
        hi.SetFloat(18, 0.0f), hi.handler[18] = &Answer;
        gL[CycUnk(c)].handler[1] = gL[CycUnk(c)].handler[2] = &RefCall; // no vector change in the container's own calls
    }
}
// The other shells: X's unknown `xu` (0 or 1), the set's face `qf` (0 or 1).
void AddShells(unsigned xu, unsigned qf)
{
    CycleSlotsAdd();
    gL[kFw].Set(3, "dd"), gL[kFw].table[3] = reinterpret_cast<void *>(&FwCreate);
    gL[kOF].Set(12, "", P(Ls(sX))), gL[kOF].Set(13, "", P(&gL[kY]));
    gL[kY].Set(10, "", P(&gL[kZ]));
    gL[kZ].Set(1, "ddd", 0, &Answer), gL[kZ].noThrow[1] = false;
    gL[kZ].table[1] = reinterpret_cast<void *>(&ZTell);
    for (unsigned i = 0; i < 2; ++i) gL[kXU + i].Set(0, "d"), gL[kXU + i].table[0] = reinterpret_cast<void *>(&XQuery);
    LShell(sX, kXU, kXU + xu, {});
    LShell(sQ, kQU, kQU, {});
    for (unsigned i = 0; i < 2; ++i) {
        LShell(sQF + i, kQF + 2 * i, kQF + 2 * i, {LOCO_F1(2), LOCO_F1(13), LOCO_F0(60)});
        Fake &lo = gL[kQF + 2 * i], &hi = gL[kQF + 2 * i + 1];
        lo.Set(2, "d", 0, &Answer), lo.noThrow[2] = false;
        lo.Set(13, "d", 0, &Answer);
        hi.Set(28, "", 0, &Answer);
    }
    gLsRow[sQ][2] = int32_t(P(Ls(sQF + qf)) - P(Ls(sQ) + 4));
}

// Which asked answers (the first min(asks, 4)) satisfy `pred`.
template <class Pred> bool AnyAsked(unsigned fake, unsigned slot, Pred pred)
{
    const uint32_t asks = gAsk[fake][slot] < 4 ? gAsk[fake][slot] : 4;
    for (uint32_t k = 0; k < asks; ++k)
        if (pred(gAns[fake][slot][k])) return true;
    return false;
}
bool CyclesAsked(unsigned slot, auto pred)
{
    for (unsigned c = 0; c < kCycles; ++c)
        if (AnyAsked(CycLo(c) + slot / 32, slot % 32, pred)) return true;
    return false;
}

// ---- primary slot 17: AddCycle ----
struct Settings {
    uint32_t w[21];
};
static_assert(sizeof(Settings) == 0x54);
uint32_t gBlendAt = 0, gBlendTo = 0;
void ChangeAdd()
{
    ChangeVector();
    if (gLocoCalls == gBlendAt) Put(gSelf + 0xf0, Drawn(gBlendTo));
}
DIFF_TEST(ActiveAnimLoco_AddCycle, 0x9fd460)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    static const char *const names[] = {"room left",    "the vector grows", "an empty vector",
                                        "an allocation fails", "a call throws", "the blend changed before slot 7",
                                        "an entry changed", "the vector moved", "a NaN setting",
                                        "a cycle held already", "DAZ or FTZ"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed + 21000);
        const FpEnv e = DrawFp(rng);
        const Members m = DrawMembers(rng);
        Settings s;
        bool nan = false;
        for (unsigned i = 0; i < 21; ++i) {
            const bool word = i < 2 || i == 6 || i == 15;
            s.w[i] = word ? (rng() % 3 ? rng() % 8 : rng()) : Maybe(rng, Ord(rng, -2, 4), 4);
            nan |= !word && IsNaN(s.w[i]);
        }
        const unsigned created = rng() % kCycles;
        const uint32_t blend = Maybe(rng, Ord(rng, 0, 1));
        const uint32_t blendAt = rng() % 3 == 0 ? 1 + rng() % 5 : 0, blendTo = rng();
        const VecChange vc = DrawVecChange(rng, 26);
        const unsigned spare = rng() % 4, spareRoom = rng() % 2;
        const uint32_t throwAt = rng() % 5 == 0 ? 1 + rng() % 26 : 0;
        const int failAt = rng() % 3 == 0 ? 1 : 0;
        Blob out[2];
        int how = 0, news = 0;
        uint32_t calls = 0;
        bool vecDone = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 51);
            Begin(side, fill);
            AddShells(0, 0);
            LayMembers(fill, m);
            LaySpare(fill, spare, spareRoom);
            Put(gSelf + 0xf0, Drawn(blend));
            for (unsigned &c : gCreate) c = created;
            gCreated = 0, gOnCreate = nullptr;
            gVec = vc, gBlendAt = blendAt, gBlendTo = blendTo;
            Probe(gSelf + 0x34, 12), Probe(gSelf + 0xf0);
            gProbe[0] = gSelf + 0x38, gProbe[1] = gSelf + 0xf0;
            Arm(&ChangeAdd);
            Blob &b = out[side];
            uint32_t r = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt, gFailAt = failAt;
                FpScope fp(e);
                r = Slot(gSelf, 17, s);
            });
            gFailAt = 0;
            b.push_back(Rec(r));
            if (!side) how = ended, news = gNews, calls = gLocoCalls, vecDone = gVecDone;
            End(b);
        }
        if (how == 2) paths.Hit(3);
        else if (how) paths.Hit(4);
        else paths.Hit(news ? 1 : 0);
        if (!m.count) paths.Hit(2);
        if (blendAt && blendAt <= 3 && calls > 3) paths.Hit(5);
        if (vecDone) paths.Hit(5 + vc.kind);
        if (nan) paths.Hit(8);
        for (unsigned i = 0; i < m.count; ++i)
            if (m.cycles[i] == created) {
                paths.Hit(9);
                break;
            }
        if (e.ftz || e.daz) paths.Hit(10);
        if (!svcfx::Same(ctx, out[0], out[1], "add cycle", seed)) return;
    }
    paths.Check(ctx, "add cycle");
}

// ---- primary slot 18: AddSlotCycles ----
// The slots the body takes (drawn values and objects, under the case's DAZ), in order.
unsigned gTaken[kLocoSlots], gTakenCount = 0;
// After the k-th cycle handed out, the k-th taken slot's object (an index, or -1 for null) and value changed.
unsigned gTakeChangeK = 0;
int gTakeObject = -1;
uint32_t gTakeValue = 0;
void OnCreateChange(unsigned k)
{
    if (k != gTakeChangeK || k > gTakenCount) return;
    const unsigned i = gTaken[k - 1];
    PutP(gSelf + 0xa0 + 4 * i, gTakeObject >= 0 ? Object(unsigned(gTakeObject)) : nullptr);
    Put(gSelf + 0x50 + 4 * i, Drawn(gTakeValue));
}
// After the n-th fake call: another slot changed (gSlotsAt), the blend changed (gBlendAt), the vector changed (gVec).
uint32_t gSlotsAt = 0, gSlotsValue = 0;
unsigned gSlotsIndex = 0;
int gSlotsObject = -1;
void ChangeSlots()
{
    ChangeAdd();
    if (gLocoCalls != gSlotsAt) return;
    PutP(gSelf + 0xa0 + 4 * gSlotsIndex, gSlotsObject >= 0 ? Object(unsigned(gSlotsObject)) : nullptr);
    Put(gSelf + 0x50 + 4 * gSlotsIndex, Drawn(gSlotsValue));
}
bool Denormal(uint32_t w) { return (w & 0x7f800000u) == 0 && (w & 0x7fffffu); }
// Whether comiss finds the value above zero (DAZ: a denormal reads as zero).
bool Above(uint32_t w, bool daz)
{
    if (IsNaN(w) || (w & 0x80000000u) || !(w & 0x7fffffffu)) return false;
    return !(daz && Denormal(w));
}
uint32_t SlotValue(std::mt19937 &rng, unsigned density)
{
    const unsigned k = rng() % 12;
    if (k < 2 * density) return B(Ord(rng, 0.01f, 4));
    switch (k) {
    case 6: return QuietNaN(rng);
    case 7: return SignallingNaN(rng);
    case 8: return Sign(rng) | (1 + rng() % 0x7fffffu);
    case 9: return EdgeBits(rng);
    case 10: return Sign(rng);
    default: return B(-Ord(rng, 0.01f, 4));
    }
}
DIFF_TEST(ActiveAnimLoco_AddSlotCycles, 0x9fd6b0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    static const char *const names[] = {"no slot taken",
                                        "one slot taken",
                                        "a chain of slots",
                                        "a NaN value skipped",
                                        "a denormal value under DAZ",
                                        "a denormal value taken",
                                        "a zero or negative value skipped",
                                        "a value with no object",
                                        "the taken slot's object and value changed",
                                        "the vector grows",
                                        "an allocation fails",
                                        "a call throws",
                                        "the vector moved",
                                        "the blend changed",
                                        "another slot changed"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed + 22000);
        const FpEnv e = DrawFp(rng);
        const Members m = DrawMembers(rng);
        const unsigned density = rng() % 4;
        uint32_t values[kLocoSlots];
        for (uint32_t &v : values) v = SlotValue(rng, density);
        unsigned taken[kLocoSlots], takenCount = 0;
        bool nan = false, dazSkip = false, denTaken = false, low = false, noObject = false;
        for (unsigned i = 0; i < kLocoSlots; ++i) {
            const bool object = m.objects[i] >= 0, above = Above(values[i], e.daz);
            if (object && above) taken[takenCount++] = i;
            if (!above && object) {
                if (IsNaN(values[i])) nan = true;
                else if (Denormal(values[i]) && !(values[i] >> 31)) dazSkip = true;
                else low = true;
            }
            if (above && object && Denormal(values[i])) denTaken = true;
            if (above && !object) noObject = true;
        }
        const uint32_t link = P(Cycle(rng() % kCycles));
        const uint32_t f1 = Maybe(rng, Ord(rng, 0, 3)), f2 = Maybe(rng, Ord(rng, 0, 3));
        unsigned create[std::size(gCreate)];
        for (unsigned &c : create) c = rng() % kCycles;
        const unsigned changeK = rng() % 3 == 0 ? 1 + rng() % (takenCount ? takenCount : 1) : 0;
        const int takeObject = rng() % 3 == 0 ? -1 : int(rng() % kObjects);
        const uint32_t takeValue = SlotValue(rng, 2);
        const uint32_t estimate = 25 * takenCount + 2;
        const uint32_t slotsAt = rng() % 3 == 0 ? 1 + rng() % estimate : 0, slotsValue = SlotValue(rng, 2);
        const unsigned slotsIndex = rng() % kLocoSlots;
        const int slotsObject = rng() % 3 == 0 ? -1 : int(rng() % kObjects);
        const uint32_t blendAt = rng() % 4 == 0 ? 1 + rng() % estimate : 0, blendTo = rng();
        const VecChange vc = DrawVecChange(rng, estimate);
        const unsigned spare = rng() % 4, spareRoom = rng() % 2;
        const uint32_t throwAt = rng() % 5 == 0 ? 1 + rng() % estimate : 0;
        const int failAt = rng() % 3 == 0 ? 1 + int(rng() % 2) : 0;
        Blob out[2];
        int how = 0, news = 0;
        uint32_t calls = 0, made = 0;
        bool vecDone = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 52);
            Begin(side, fill);
            AddShells(0, 0);
            LayMembers(fill, m);
            LaySpare(fill, spare, spareRoom);
            for (unsigned i = 0; i < kLocoSlots; ++i) Put(gSelf + 0x50 + 4 * i, Drawn(values[i]));
            for (unsigned i = 0; i < std::size(gCreate); ++i) gCreate[i] = create[i];
            gCreated = 0, gOnCreate = &OnCreateChange;
            for (unsigned i = 0; i < takenCount; ++i) gTaken[i] = taken[i];
            gTakenCount = takenCount, gTakeChangeK = changeK, gTakeObject = takeObject, gTakeValue = takeValue;
            gSlotsAt = slotsAt, gSlotsValue = slotsValue, gSlotsIndex = slotsIndex, gSlotsObject = slotsObject;
            gVec = vc, gBlendAt = blendAt, gBlendTo = blendTo;
            Probe(gSelf + 0x34, 12), Probe(gSelf + 0xf0);
            gProbe[0] = gSelf + 0x38, gProbe[1] = gSelf + 0xf0;
            Arm(&ChangeSlots);
            Blob &b = out[side];
            uint32_t r = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt, gFailAt = failAt;
                FpScope fp(e);
                r = Slot(gSelf, 18, link, f1, f2);
            });
            gFailAt = 0, gOnCreate = nullptr;
            b.push_back(Rec(r));
            if (!side) how = ended, news = gNews, calls = gLocoCalls, made = gCreated, vecDone = gVecDone;
            End(b);
        }
        if (how == 2) paths.Hit(10);
        else if (how) paths.Hit(11);
        else paths.Hit(made == 0 ? 0 : made == 1 ? 1 : 2);
        if (nan) paths.Hit(3);
        if (dazSkip && e.daz) paths.Hit(4);
        if (denTaken) paths.Hit(5);
        if (low) paths.Hit(6);
        if (noObject) paths.Hit(7);
        if (changeK && changeK <= made) paths.Hit(8);
        if (news) paths.Hit(9);
        if (vc.kind == 2 && vecDone) paths.Hit(12);
        if (blendAt && blendAt <= calls) paths.Hit(13);
        if (slotsAt && slotsAt <= calls) paths.Hit(14);
        if (!svcfx::Same(ctx, out[0], out[1], "add slot cycles", seed)) return;
    }
    paths.Check(ctx, "add slot cycles");
}

// ---- the face's slot 0: Update ----
void *gUpdFaceVt[kFaceSlotsLoco];
void __fastcall OursLocoUpdate(void *f, void *, int32_t now) { LocoA::Advance(LocoAdjusted(f), nullptr, now); }
void UpdateFaceTable(int side)
{
    for (unsigned i = 0; i < kFaceSlotsLoco; ++i) gUpdFaceVt[i] = ImageSlot(locofx::kVTableFace, i);
    gUpdFaceVt[12] = reinterpret_cast<void *>(&FaceAsk12);
    gUpdFaceVt[13] = reinterpret_cast<void *>(&FaceAsk13);
    if (side) gUpdFaceVt[0] = reinterpret_cast<void *>(&OursLocoUpdate);
    svcfx::AddRange(gUpdFaceVt, sizeof(gUpdFaceVt), 0x24000000);
}
// A face row change after the n-th fake call: the object's row word 2 turned to a third face (gRowFace), so a body that
// keeps the face from its first read (slot 12) for its second (slot 13) shows the old receiver.
uint32_t gRowAt = 0;
int32_t gRowFace = 0;
bool gRowDone = false;
void ChangeUpdate()
{
    ChangeVector();
    if (gRowAt && gLocoCalls == gRowAt) gRow[0][2] = gRowFace - 4, gRowDone = true;
}
// A word answer of a check: 0, 1, a zero byte with junk above it, or any word (zero at `zeroRate` in 4 more).
uint32_t CheckAnswer(std::mt19937 &rng, unsigned zeroRate)
{
    if (rng() % 4 < zeroRate) return 0;
    switch (rng() % 4) {
    case 0: return 0;
    case 1: return 1;
    case 2: return rng() & 0xffffff00u;
    default: return rng();
    }
}
uint32_t Weight(std::mt19937 &rng)
{
    switch (rng() % 9) {
    case 0: return B(-Ord(rng, 0.01f, 2));
    case 1: return Sign(rng);
    case 2: return rng() % 2 ? QuietNaN(rng) : SignallingNaN(rng);
    case 3: return 0x80000000u | (1 + rng() % 0x7fffffu);
    case 4: return 1 + rng() % 0x7fffffu;
    case 5: return EdgeBits(rng);
    default: return B(Ord(rng, 0.01f, 2));
    }
}
DIFF_TEST(ActiveAnimLoco_Update, 0x9f9b80)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"the same time",
                                        "no cycles",
                                        "a cycle's update true",
                                        "every update false",
                                        "the target told",
                                        "the set's flag",
                                        "a cycle cleared",
                                        "a kept cycle checked",
                                        "found by slot 36",
                                        "found by slot 37",
                                        "not found: the set told",
                                        "a NaN weight",
                                        "a negative denormal weight under DAZ",
                                        "a call throws",
                                        "the vector moved",
                                        "the face through another row",
                                        "the set's other face",
                                        "X's other unknown",
                                        "an entry changed",
                                        "an update byte 0 over junk",
                                        "the face row changed before slot 13"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2000; ++seed) {
        std::mt19937 rng(seed + 23000);
        const FpEnv e = DrawFp(rng);
        const Layout l = DrawLayout(rng);
        const Members m = DrawMembers(rng);
        const uint32_t stored = rng() % 4 == 0 ? kNoTime : rng();
        const uint32_t now = rng() % 6 == 0 ? stored : rng() % 2 ? stored + 1 + rng() % 50 : rng();
        const int32_t face2 = rng() % 4 == 0 ? 0x120 + 4 * int32_t(rng() % 4) : l.face;
        const unsigned xu = rng() % 2, qf = rng() % 2;
        const unsigned updateRate = rng() % 3, zeroRate = rng() % 4;
        uint32_t upd[kCycles][4], weights[kCycles][4], a34[kCycles][4], a36[kCycles][4], a37[kCycles][4], flags[4];
        for (unsigned c = 0; c < kCycles; ++c)
            for (unsigned k = 0; k < 4; ++k) {
                upd[c][k] = updateRate == 0 ? rng() & 0xffffff00u : ByteAnswer(rng);
                weights[c][k] = Weight(rng);
                a34[c][k] = CheckAnswer(rng, 1);
                a36[c][k] = CheckAnswer(rng, zeroRate);
                a37[c][k] = CheckAnswer(rng, zeroRate);
            }
        for (uint32_t &f : flags) f = ByteAnswer(rng);
        const VecChange vc = DrawVecChange(rng, 4 * m.count + 8);
        // The spare holds at least the count (the body reads the count once, before the vector may move).
        const unsigned spare = m.count + rng() % 3, spareRoom = rng() % 2;
        const uint32_t throwAt = rng() % 5 == 0 ? 1 + rng() % (4 * m.count + 10) : 0;
        // Calls 1-3 come before the second face read: slot 12, X's QueryInterface, the set's slot 2.
        const uint32_t rowAt = rng() % 4 == 0 ? 1 + rng() % 4 : 0;
        const int32_t rowFace = 0x134 + 4 * int32_t(rng() % 2);
        Blob out[2];
        int how = 0;
        uint32_t calls = 0;
        bool vecDone = false, rowDone = false;
        bool updTrue = false, updJunk = false, told = false, flag = false, cleared = false, kept = false, by36 = false,
             by37 = false, setTold = false, nan = false, negDen = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 53);
            Begin(side, fill);
            AddShells(xu, qf);
            UpdateFaceTable(side);
            LayObjectRow(l);
            gRow[0][2] = face2 - 4;
            LayMembers(fill, m);
            LaySpare(fill, spare, spareRoom);
            Put(gSelf + 0x40, Drawn(stored)), Drawn(now);
            uint8_t *const face = gSelf + l.face;
            PutP(face, gUpdFaceVt);
            Put(face - 4, uint32_t(l.face - 0x100));
            if (face2 != l.face) PutP(gSelf + face2, gUpdFaceVt);
            if (rowAt) PutP(gSelf + rowFace, gUpdFaceVt);
            gRowAt = rowAt, gRowFace = rowFace, gRowDone = false;
            for (unsigned c = 0; c < kCycles; ++c)
                for (unsigned k = 0; k < 4; ++k) {
                    Answers(c, 0)[k] = upd[c][k], Answers(c, 50)[k] = weights[c][k];
                    Answers(c, 34)[k] = a34[c][k], Answers(c, 36)[k] = a36[c][k], Answers(c, 37)[k] = a37[c][k];
                }
            for (unsigned k = 0; k < 4; ++k) gAns[kQF + 2 * qf + 1][28][k] = flags[k];
            gVec = vc;
            Probe(gSelf + 0x34, 12), Probe(gSelf + 0x40);
            gProbe[0] = gSelf + 0x40, gProbe[1] = gSelf + 0x38;
            Arm(&ChangeUpdate);
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                FpScope fp(e);
                Slot(face, 0, now);
            });
            if (!side) {
                how = ended, calls = gLocoCalls, vecDone = gVecDone, rowDone = gRowDone;
                updTrue = CyclesAsked(0, [](uint32_t w) { return (w & 0xff) != 0; });
                updJunk = CyclesAsked(0, [](uint32_t w) { return !(w & 0xff) && w; });
                told = gAsk[kZ][1] != 0;
                flag = AnyAsked(kQF + 2 * qf + 1, 28, [](uint32_t w) { return (w & 0xff) != 0; });
                for (unsigned c = 0; c < kCycles; ++c) cleared |= gAsk[CycLo(c)][2] != 0;
                kept = CyclesAsked(34, [](uint32_t w) { return w != 0; });
                by36 = CyclesAsked(36, [](uint32_t w) { return w != 0; });
                by37 = CyclesAsked(37, [](uint32_t w) { return w != 0; });
                setTold = gAsk[kQF + 2 * qf][13] != 0;
                nan = CyclesAsked(50, [](uint32_t w) { return IsNaN(w); });
                negDen = e.daz && CyclesAsked(50, [](uint32_t w) { return (w >> 31) && Denormal(w); });
            }
            End(b);
        }
        if (now == stored) paths.Hit(0);
        else {
            if (!m.count) paths.Hit(1);
            if (face2 != l.face) paths.Hit(15);
            if (qf) paths.Hit(16);
            if (xu) paths.Hit(17);
        }
        if (updTrue) paths.Hit(2);
        else if (m.count && told == false && calls > 5 + m.count) paths.Hit(3);
        if (told) paths.Hit(4);
        if (flag) paths.Hit(5);
        if (cleared) paths.Hit(6);
        if (kept) paths.Hit(7);
        if (by36) paths.Hit(8);
        if (by37) paths.Hit(9);
        if (setTold) paths.Hit(10);
        if (nan) paths.Hit(11);
        if (negDen) paths.Hit(12);
        if (how) paths.Hit(13);
        if (vecDone) paths.Hit(vc.kind == 2 ? 14 : 18);
        if (updJunk) paths.Hit(19);
        if (rowDone && rowAt <= 3) paths.Hit(20);
        if (!svcfx::Same(ctx, out[0], out[1], "update", seed)) return;
    }
    paths.Check(ctx, "update");
}

// ---- the vtable route (lane 261122k: the class is real C++ inheritance) ----
// The slots of the class's four vtables, called through the tables the object carries: the image's (as its constructor
// stores them: the primary 0xe64da8, the cIGZUnknown's 0xe64dfc, the cIActiveAnim face's 0xe64e0c, the
// cIActiveAnimLoco part's 0xe64e5c, with the image's three vbtables) on the original side, ours (the compiler's) on our
// side, `this` the face the slot belongs to, the vtordisps 0. A slot-order mistake, a dropped override or a wrong thunk
// calls the wrong body here; it also covers the compiler's scalar deleting destructor (primary slot 0, and through the
// unknown's Release) and the base's bodies as this class's tables hold them. The four slots still the image's bodies
// (primary 15 0x9fa6d0, 16 0x9fa0e0, face 10 0x9fab70, part 0 0x9fdaa0: our members forward to them) run into stand-ins
// patched over those bodies, which log the receiver and the arguments: the image's slot (or thunk) and our forward
// must reach them alike. The face's slot 0 runs with the time it already has (its early return). Left out: primary
// slot 11 (FindCyclePair needs the pair tables of tests/anim_active_loco_small.cpp; every other primary slot is called
// here, so a body moved into or out of slot 11 still shows) and face slots 7-9 (they link real channels:
// ActiveAnim_Slots).
uint32_t gStandRet = 0;
uint32_t __fastcall StandTurn(void *self, void *, uint32_t mover, uint32_t key, uint32_t rate, uint32_t blend)
{
    Stand(0x15), Ev(Rec(P(self))), Ev(Rec(mover)), Ev(key), Ev(rate), Ev(blend);
    return gStandRet;
}
uint32_t __fastcall StandBlendFrom(void *self, void *, uint32_t mover, uint32_t a2, uint32_t a3, uint32_t a4, uint32_t a5)
{
    Stand(0x16), Ev(Rec(P(self))), Ev(Rec(mover)), Ev(a2), Ev(a3), Ev(a4), Ev(a5);
    return gStandRet;
}
void __fastcall StandFaceUpdate(void *self, void *) { Stand(0x1a), Ev(Rec(P(self))); }
uint32_t __fastcall StandPlan(void *self, void *, uint32_t a1, uint32_t a2)
{
    Stand(0x1b), Ev(Rec(P(self))), Ev(Rec(a1)), Ev(Rec(a2));
    return gStandRet;
}

using vtfaces::SlotCase;
// faces: 0 the primary (+0), 1 the cIGZUnknown (+0xf8), 2 the cIActiveAnim face (+0x100), 3 the part (+0x10c)
constexpr SlotCase kSlotCases[] = {
    {0, 0, 1, 'p'},  {0, 1, 1, 'd'},  {0, 2, 1, 'v'},  {0, 3, 1, 'v'},  {0, 4, 0, 'v'},  {0, 5, 0, 'p'},
    {0, 6, 1, 'p'},  {0, 7, 2, 'd'},  {0, 8, 0, 'd'},  {0, 9, 0, 'v'},  {0, 10, 0, 'v'}, {0, 12, 6, 'b'},
    {0, 13, 6, 'b'}, {0, 14, 4, 'b'}, {0, 15, 4, 'b'}, {0, 16, 5, 'b'}, {0, 17, 21, 'p'}, {0, 18, 3, 'p'},
    {0, 19, 1, 'v'}, {1, 0, 2, 'b'},  {1, 1, 0, 'd'},  {1, 2, 0, 'd'},  {2, 0, 1, 'v'},  {2, 1, 1, 'v'},
    {2, 2, 1, 'v'},  {2, 3, 1, 'v'},  {2, 4, 1, 'v'},  {2, 5, 1, 'p'},  {2, 6, 1, 'p'},  {2, 10, 0, 'v'},
    {2, 11, 1, 'v'}, {2, 12, 0, 'p'}, {2, 13, 0, 'p'}, {2, 14, 0, 'd'}, {2, 15, 1, 'd'}, {2, 16, 0, 'd'},
    {2, 17, 0, 'd'}, {2, 18, 0, 'p'}, {3, 0, 2, 'd'},  {3, 1, 0, 'v'},
};
constexpr unsigned kSlotCount = std::size(kSlotCases);

// The tables a side's constructor stores: the image's, or ours (tests/anim_active_loco_fx.h names them for the linker).
struct LocoTables {
    const void *vt, *vtUnknown, *vtFace, *vtPart, *vbt, *vbtFace, *vbtPart;
};
LocoTables ImageTables()
{
    return {GameAddress<void>(0xe64da8), GameAddress<void>(0xe64dfc), GameAddress<void>(0xe64e0c),
            GameAddress<void>(0xe64e5c), GameAddress<void>(0xe64e64), GameAddress<void>(0xe64e74),
            GameAddress<void>(0xe64e7c)};
}
LocoTables OurTables()
{
    return {&VTF_LocoVt, &VTF_LocoVtUnknown, &VTF_LocoVtFace, &VTF_LocoVtPart, &VTF_LocoVbt, &VTF_LocoVbtFace, &VTF_LocoVbtPart};
}

DIFF_TEST(ActiveAnimLoco_Slots, 0x9f9b10)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    shape::CodePatch turn{0x9fa6d0u, reinterpret_cast<const void *>(&StandTurn)};
    shape::CodePatch blendFrom{0x9fa0e0u, reinterpret_cast<const void *>(&StandBlendFrom)};
    shape::CodePatch faceUpdate{0x9fab70u, reinterpret_cast<const void *>(&StandFaceUpdate)};
    // Lane 261123l: face slot 10 is ours now (Update, a real body: tests/anim_active_loco_plan.cpp); the code our face
    // table's slot 10 holds (its vtordisp thunk; the adjustment is 0 here, as before the image's body) jumps to the same
    // stand-in, so the route is what this test still compares.
    shape::CodePatch faceUpdateOurs{
        static_cast<void *const *>(static_cast<const void *>(&VTF_LocoVtFace))[10],
        reinterpret_cast<const void *>(&StandFaceUpdate)};
    shape::CodePatch plan{0x9fdaa0u, reinterpret_cast<const void *>(&StandPlan)};
    // Lane 261123r: primary slots 15 and 16 and part slot 0 are ours too (tests/anim_active_loco_plan.cpp); the code our
    // tables hold for them (our members for the primary slots, the part's vtordisp thunk for part slot 0) jumps to the
    // same stand-ins, as for face slot 10.
    const auto ours = [](const void *table, unsigned slot) {
        return static_cast<void *const *>(table)[slot];
    };
    shape::CodePatch turnOurs{ours(&VTF_LocoVt, 15), reinterpret_cast<const void *>(&StandTurn)};
    shape::CodePatch blendFromOurs{ours(&VTF_LocoVt, 16), reinterpret_cast<const void *>(&StandBlendFrom)};
    shape::CodePatch planOurs{ours(&VTF_LocoVtPart, 0), reinterpret_cast<const void *>(&StandPlan)};
    // one path per case, then: freed, channels laid
    const char *names[kSlotCount + 2];
    static char labels[kSlotCount][16];
    for (unsigned i = 0; i < kSlotCount; ++i) {
        std::snprintf(labels[i], sizeof(labels[i]), "face %u slot %u", kSlotCases[i].face, kSlotCases[i].slot);
        names[i] = labels[i];
    }
    names[kSlotCount] = "freed", names[kSlotCount + 1] = "channels";
    Paths<kSlotCount + 2> paths{names};
    for (uint32_t seed = 0; seed < 2400; ++seed) {
        std::mt19937 rng(seed + 23000);
        const SlotCase &k = kSlotCases[seed % kSlotCount];
        const Members m = DrawMembers(rng);
        const uint32_t refs = rng() % 4 == 0 ? 1 : 2 + rng() % 5;
        const bool freeing = (k.face == 0 && k.slot == 0) ? rng() % 2 != 0 : (k.face == 1 && k.slot == 2 && refs == 1);
        const bool chanSlot = k.face == 2 && (k.slot == 5 || k.slot == 6 || k.slot == 15 || k.slot == 16);
        const unsigned channels = chanSlot ? 1 + rng() % 4 : rng() % 4 == 0 ? rng() % 3 : 0, chanRoom = rng() % 2;
        const bool owners = rng() % 2, keys = (k.face == 0 && k.slot >= 1 && k.slot <= 8) || rng() % 5 != 0;
        const uint32_t active = rng() % 3 ? 0 : rng(), hold = rng() % 3 ? rng() % 4 : rng();
        const uint32_t time = rng() % 3 ? kNoTime : rng();
        uint32_t a[21];
        for (uint32_t &w : a) w = rng() % 2 ? rng() % 8 : rng();
        const auto cycle = [&] { return P(Cycle(rng() % kCycles)); };
        const auto real = [&] { return Maybe(rng, Ord(rng, -2, 4), 6); };
        if (k.face == 0 && k.slot == 0) a[0] = freeing ? 1 : (rng() % 2 ? 0 : 4);
        if (k.face == 0 && (k.slot == 1 || k.slot == 7)) a[0] = rng() % 4 ? P(&gF[fAnim0 + rng() % kAnims]) : 0;
        if (k.face == 0 && k.slot >= 12 && k.slot <= 14) {
            a[0] = cycle(), a[1] = cycle();
            for (unsigned i = 2; i < k.args; ++i) a[i] = real();
            a[k.args - 1] = P(gOut + 0x40);
            if (k.slot == 13) a[4] = P(gOut + 0x50);
        }
        if (k.face == 0 && (k.slot == 15 || k.slot == 16)) {
            a[0] = rng() % 4 ? cycle() : 0;
            for (unsigned i = 1; i < k.args; ++i) a[i] = real();
            if (k.slot == 15) a[1] = rng(), a[3] = rng();
        }
        if (k.face == 0 && k.slot == 17)
            for (unsigned i = 0; i < 21; ++i) a[i] = (i < 2 || i == 6 || i == 15) ? a[i] : real();
        if (k.face == 0 && k.slot == 18) a[0] = cycle(), a[1] = real(), a[2] = real();
        if (k.face == 1 && k.slot == 0) {
            const unsigned pick = rng() % 5;
            a[0] = pick == 0 ? 1 : pick == 1 ? 0x5b008a36 : pick == 2 ? 0xfd558ff3 : pick == 3 ? cActiveAnimLoco::kIid : rng();
            a[1] = rng() % 6 ? P(gOut + 0x80) : 0;
        }
        if (k.face == 2 && k.slot == 0) a[0] = time; // the time it has: the early return
        if (k.face == 2 && (k.slot == 2 || k.slot == 3)) a[0] = Drawn(a[0]);
        if (k.face == 2 && k.slot == 4) a[0] = rng() % 3 ? P(&gF[fList]) : 0;
        if (k.face == 2 && (k.slot == 5 || k.slot == 6)) a[0] = rng() % channels;
        if (k.face == 2 && k.slot == 15) a[0] = rng() % 5 ? P(Channel(rng() % kChannels)) : 0;
        if (k.face == 3 && k.slot == 0) a[0] = rng(), a[1] = rng();
        gStandRet = rng() % 2 ? rng() : rng() % 2;
        // the cycles' float answers (slots 39, 41 and 48: the high fake's 7, 9 and 16), drawn once for both sides
        static constexpr unsigned kFloatSlots[] = {7, 9, 16};
        uint32_t answers[kCycles][3][4];
        for (auto &c : answers)
            for (auto &s : c)
                for (uint32_t &w : s) w = rng() % 3 ? real() : rng() % 4;
        const unsigned created = rng() % kCycles;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 53);
            Begin(side, fill);
            if (k.face == 0 && (k.slot == 17 || k.slot == 18)) AddShells(0, 0);
            for (unsigned &c : gCreate) c = created;
            gCreated = 0, gOnCreate = nullptr;
            for (unsigned c = 0; c < kCycles; ++c)
                for (unsigned s = 0; s < 3; ++s)
                    for (unsigned i = 0; i < 4; ++i) gAns[CycLo(c) + 1][kFloatSlots[s]][i] = answers[c][s][i];
            if (freeing) Building([&] { gSelf = static_cast<uint8_t *>(NewStub(cActiveAnimLoco::kSize)); });
            for (uint32_t i = 0; i < cActiveAnimLoco::kSize; i += 4) Put(gSelf + i, Drawn(fill()));
            // the tables the side's constructor stores (the image's, or the compiler's for our class); vtordisps 0
            const LocoTables t = side ? OurTables() : ImageTables();
            PutP(gSelf, t.vt), PutP(gSelf + 4, t.vbt);
            PutP(gSelf + 0xf8, t.vtUnknown), PutP(gSelf + 0x100, t.vtFace), PutP(gSelf + 0x104, t.vbtFace);
            PutP(gSelf + 0x10c, t.vtPart), PutP(gSelf + 0x110, t.vbtPart);
            Put(gSelf + 0xf4, 0), Put(gSelf + 0xfc, 0), Put(gSelf + 0x108, 0);
            // the base's members
            Put(gSelf + 8, refs);
            Put(gSelf + 0xc, owners ? P(&gF[fList]) : 0);
            Put(gSelf + 0x10, Drawn(active));
            LayVector(gSelf + 0x14, fill, channels, chanRoom,[&](unsigned i) { return P(Channel(i % kChannels)); });
            Put(gSelf + 0x20, keys ? P(&gF[fKeys]) : 0);
            Put(gSelf + 0x24, 0), Put(gSelf + 0x28, 0), Put(gSelf + 0x2c, 0);
            Put(gSelf + 0x30, Drawn(hold));
            // the class's members
            LayMembers(fill, m);
            Put(gSelf + 0x40, time);
            uint8_t *const self = gSelf + (k.face == 0 ? 0 : k.face == 1 ? 0xf8 : k.face == 2 ? 0x100 : 0x10c);
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                switch (k.args) {
                case 0: got = Slot(self, k.slot); break;
                case 1: got = Slot(self, k.slot, a[0]); break;
                case 2: got = Slot(self, k.slot, a[0], a[1]); break;
                case 3: got = Slot(self, k.slot, a[0], a[1], a[2]); break;
                case 4: got = Slot(self, k.slot, a[0], a[1], a[2], a[3]); break;
                case 5: got = Slot(self, k.slot, a[0], a[1], a[2], a[3], a[4]); break;
                case 6: got = Slot(self, k.slot, a[0], a[1], a[2], a[3], a[4], a[5]); break;
                default: {
                    Settings s;
                    std::memcpy(s.w, a, sizeof(s.w));
                    got = Slot(self, k.slot, s);
                    break;
                }
                }
            });
            b.push_back(k.ret == 'v' ? 0 : k.ret == 'b' ? got & 0xff : k.ret == 'p' ? Rec(got) : got);
            b.push_back(gCreated);
            End(b);
        }
        paths.Hit(seed % kSlotCount);
        if (freeing) paths.Hit(kSlotCount);
        if (channels) paths.Hit(kSlotCount + 1);
        if (!svcfx::Same(ctx, out[0], out[1], "slots", seed)) return;
    }
    paths.Check(ctx, "slots");
}

} // namespace
