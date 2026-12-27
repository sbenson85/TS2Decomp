// Differential tests for nGZSceneDBAnim::cActiveAnimLoco's small bodies (lane 261121g, row AN-6e part b): primary
// slots 9 ClearCycles 0x9fd970, 10 ClearSlots 0x9fd9c0, 11 FindCyclePair 0x9fa9b0, 12 BlendPlace 0x9f9dd0, 13
// BlendRates 0x9f9ef0, 14 LengthWeight 0x9fa050 and 19 MarkCycles 0x9fd2e0 (through the object's vtable copy), the face's
// slot 1 AddTime 0x9feb50, the unknown's QueryInterface 0x9fd900 and the part's slot 1 Clear 0x9fd2c0 (through their
// tables' copies, behind the image's thunks or the same adjustment). Fixture: tests/anim_active_loco_fx.h.
#include "anim_active_loco_fx.h"

#include <bit>
#include <cmath>

namespace {

using namespace locofx;

// ---- primary slot 9: ClearCycles ----
DIFF_TEST(ActiveAnimLoco_ClearCycles, 0x9fd970)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"no cycles", "cycles", "a full vector", "a cycle kept", "a cycle cleared",
                                        "a call throws", "an entry changed", "the vector moved"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed + 11000);
        const Members m = DrawMembers(rng);
        const VecChange vc = DrawVecChange(rng, 2 * m.count);
        const unsigned spare = m.count + rng() % 3, spareRoom = rng() % 2;
        const uint32_t throwAt = rng() % 5 == 0 ? 1 + rng() % (2 * m.count + 1) : 0;
        const uint32_t keepSeed = rng();
        Blob out[2];
        unsigned kept = 0, cleared = 0;
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 41);
            Begin(side, fill);
            LayMembers(fill, m);
            LaySpare(fill, spare, spareRoom);
            std::mt19937 keeps(keepSeed);
            DrawKeeps(keeps);
            gVec = vc;
            Probe(gSelf + 0x34, 12);
            gProbe[0] = gSelf + 0x34, gProbe[1] = gSelf + 0x38;
            Arm(&ChangeVector);
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                Slot(gSelf, 9);
            });
            if (!side) {
                how = ended;
                for (unsigned c = 0; c < kCycles; ++c) kept += gAsk[CycLo(c) + 1][2], cleared += gAsk[CycLo(c)][2];
            }
            End(b);
        }
        paths.Hit(m.count ? 1 : 0);
        if (m.count && !m.room) paths.Hit(2);
        if (cleared < kept) paths.Hit(3);
        if (cleared) paths.Hit(4);
        if (how) paths.Hit(5);
        if (vc.kind && vc.at <= 2 * m.count && m.count) paths.Hit(5 + vc.kind);
        if (!svcfx::Same(ctx, out[0], out[1], "clear cycles", seed)) return;
    }
    paths.Check(ctx, "clear cycles");
}

// ---- primary slot 10: ClearSlots ----
struct SlotChange {
    uint32_t at = 0;
    unsigned index = 0;
    int object = -1;
    uint32_t value = 0;
};
SlotChange gSlotChange;
void ChangeSlot()
{
    if (gLocoCalls != gSlotChange.at) return;
    const SlotChange &c = gSlotChange;
    PutP(gSelf + 0xa0 + 4 * c.index, c.object >= 0 ? Object(unsigned(c.object)) : nullptr);
    Put(gSelf + 0x50 + 4 * c.index, c.value);
}
DIFF_TEST(ActiveAnimLoco_ClearSlots, 0x9fd9c0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"no slot objects", "some slot objects", "all slot objects", "a release throws",
                                        "a later slot changed", "an earlier slot changed", "an object's row relaid"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed + 12000);
        const Members m = DrawMembers(rng);
        unsigned objects = 0;
        for (int o : m.objects) objects += o >= 0;
        const uint32_t throwAt = rng() % 5 == 0 ? 1 + rng() % (objects + 1) : 0;
        SlotChange sc;
        if (rng() % 2) {
            sc.at = 1 + rng() % (objects + 1), sc.index = rng() % kLocoSlots;
            sc.object = rng() % 3 == 0 ? -1 : int(rng() % kObjects), sc.value = rng();
        }
        // an object's row word 1 leading to another object's unknown
        const int relaid = rng() % 4 == 0 ? int(rng() % kObjects) : -1;
        const unsigned relaidTo = rng() % kObjects;
        Blob out[2];
        int how = 0;
        unsigned firstIndex = kLocoSlots; // the slot of the first release (side 0)
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 42);
            Begin(side, fill);
            LayMembers(fill, m);
            for (unsigned o = 0; o < kObjects; ++o) gL[kObjU0 + o].noThrow[2] = false;
            if (relaid >= 0)
                gLsRow[sObj0 + relaid][1] = int32_t(P(&gL[kObjU0 + relaidTo]) - P(Object(unsigned(relaid)) + 4));
            gSlotChange = sc;
            Probe(gSelf + 0x50, 0xa0);
            gProbe[0] = gSelf + 0x50, gProbe[1] = gSelf + 0xa0;
            Arm(&ChangeSlot);
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                Slot(gSelf, 10);
            });
            if (!side) how = ended;
            End(b);
        }
        for (unsigned i = 0; i < kLocoSlots && firstIndex == kLocoSlots; ++i)
            if (m.objects[i] >= 0) firstIndex = i;
        paths.Hit(objects == 0 ? 0 : objects == kLocoSlots ? 2 : 1);
        if (how) paths.Hit(3);
        if (sc.at && sc.at <= objects) {
            // (the n-th release is at a slot past the first's: the index is later or earlier than the n-th's)
            unsigned n = 0, at = 0;
            for (unsigned i = 0; i < kLocoSlots; ++i)
                if (m.objects[i] >= 0 && ++n == sc.at) at = i;
            paths.Hit(sc.index > at ? 4 : 5);
        }
        if (relaid >= 0) {
            bool used = false;
            for (int o : m.objects) used |= o == relaid;
            if (used) paths.Hit(6);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "clear slots", seed)) return;
    }
    paths.Check(ctx, "clear slots");
}

// ---- the part's slot 1: Clear (the object's slots 9 and 10, the vtable read again for 10) ----
DIFF_TEST(ActiveAnimLoco_PartClear, 0x9fd2c0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"cleared", "the vtable swapped at slot 9", "slot 9 throws", "slot 10 throws",
                                        "a shifted part"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed + 13000);
        const Layout l = DrawLayout(rng);
        const bool swap = rng() % 2;
        const uint32_t throwAt = rng() % 4 == 0 ? 1 + rng() % 2 : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 43);
            Begin(side, fill);
            LayObjectRow(l);
            PutP(gSelf, gLocoVt);
            gSwapAt9 = swap;
            uint8_t *const part = gSelf + l.part;
            PutP(part, gLocoPartVt);
            Put(part - 4, uint32_t(l.part - 0x10c));
            Blob &b = out[side];
            Ended(b, [&] {
                gThrowAt = throwAt;
                Slot(part, 1);
            });
            End(b);
        }
        paths.Hit(throwAt == 1 ? 2 : throwAt == 2 ? 3 : 0);
        if (swap && throwAt != 1) paths.Hit(1);
        if (l.part != 0x10c) paths.Hit(4);
        if (!svcfx::Same(ctx, out[0], out[1], "part clear", seed)) return;
    }
    paths.Check(ctx, "part clear");
}

// ---- the face's slot 1: AddTime ----
uint32_t gTimeAt = 0, gTimeTo = 0;
void ChangeTime()
{
    ChangeVector();
    if (gLocoCalls == gTimeAt) Put(gSelf + 0x40, gTimeTo);
}
DIFF_TEST(ActiveAnimLoco_AddTime, 0x9feb50)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"no time yet", "a time", "a time near the none word", "no cycles", "cycles",
                                        "a full vector", "a call throws", "an entry changed", "the vector moved",
                                        "the time changed", "a shifted face", "a sum past the sign"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 700; ++seed) {
        std::mt19937 rng(seed + 14000);
        const Layout l = DrawLayout(rng);
        const Members m = DrawMembers(rng);
        const unsigned tp = rng() % 4;
        static const uint32_t kNear[] = {0x00000100u, 0x80000101u, 0x800000ffu, 0x80010100u, 0x7fffffffu};
        const uint32_t time = tp == 0 ? kNoTime : tp == 1 ? kNear[rng() % std::size(kNear)] : rng();
        const uint32_t dp = rng() % 4;
        const uint32_t delta = dp == 0 ? rng() % 100 : dp == 1 ? uint32_t(-int32_t(rng() % 100)) : rng();
        const VecChange vc = DrawVecChange(rng, m.count);
        const unsigned spare = m.count + rng() % 3, spareRoom = rng() % 2;
        const uint32_t timeAt = rng() % 4 == 0 ? 1 + rng() % (m.count + 1) : 0, timeTo = rng();
        const uint32_t throwAt = rng() % 5 == 0 ? 1 + rng() % (m.count + 1) : 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 44);
            Begin(side, fill);
            LayObjectRow(l);
            LayMembers(fill, m);
            LaySpare(fill, spare, spareRoom);
            Put(gSelf + 0x40, time);
            uint8_t *const face = gSelf + l.face;
            PutP(face, gLocoFaceVt);
            Put(face - 4, uint32_t(l.face - 0x100));
            gVec = vc, gTimeAt = timeAt, gTimeTo = timeTo;
            Probe(gSelf + 0x34, 0x10);
            gProbe[0] = gSelf + 0x40, gProbe[1] = gSelf + 0x34;
            Arm(&ChangeTime);
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                Slot(face, 1, delta);
            });
            if (!side) how = ended;
            End(b);
        }
        paths.Hit(tp == 0 ? 0 : tp == 1 ? 2 : 1);
        paths.Hit(m.count ? 4 : 3);
        if (m.count && !m.room) paths.Hit(5);
        if (how) paths.Hit(6);
        if (vc.kind && vc.at < m.count) paths.Hit(6 + vc.kind);
        if (timeAt && timeAt <= m.count) paths.Hit(9);
        if (l.face != 0x100) paths.Hit(10);
        if (time != kNoTime && ((time + delta) ^ time) >> 31) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "add time", seed)) return;
    }
    paths.Check(ctx, "add time");
}

// ---- the unknown's QueryInterface ----
uint32_t gQueryAnswer = 0;
bool __fastcall StandQuery(void *self, void *, uint32_t riid, void **ppv)
{
    Stand(9), Ev(Rec(P(self))), Ev(riid), Ev(Rec(P(ppv)));
    Counted();
    return gQueryAnswer & 1;
}
DIFF_TEST(ActiveAnimLoco_QueryInterface, 0x9fd900)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    shape::StandIn query{0xa28d90, const_cast<uint8_t *>(&LOCOFX_cActiveAnim_QueryInterface), &StandQuery};
    static const char *const names[] = {"the loco iid", "another iid", "no out pointer", "the base answers true",
                                        "the base throws", "a moved part", "a moved unknown", "the AddRef throws"};
    Paths<std::size(names)> paths{names};
    constexpr uint32_t kIid = cActiveAnimLoco::kIid;
    for (uint32_t seed = 0; seed < 600; ++seed) {
        std::mt19937 rng(seed + 15000);
        const Layout l = DrawLayout(rng);
        const unsigned pick = rng() % 3;
        const uint32_t riid = pick == 0 ? kIid : pick == 1 ? rng() : kIid ^ (1u << rng() % 32);
        const bool noOut = rng() % 6 == 0;
        const uint32_t answer = rng();
        const bool throws = rng() % 4 == 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 45);
            Begin(side, fill);
            LayObjectRow(l);
            gRow[0][1] = int32_t(P(&gL[kTab0]) - P(gSelf + 4)); // the AddRef's receiver: the object's unknown
            gL[kTab0].noThrow[1] = false;
            uint8_t *const unknown = gSelf + l.unknown;
            PutP(unknown, gLocoUnkVt);
            Put(unknown - 4, uint32_t(l.unknown - 0xf8));
            gQueryAnswer = answer;
            void **const ppv = noOut ? nullptr : reinterpret_cast<void **>(gOut + 0x10);
            Probe(gOut + 0x10);
            gProbe[0] = gOut + 0x10;
            Arm();
            Blob &b = out[side];
            uint32_t got = 0;
            Ended(b, [&] {
                gThrowAt = throws ? 1 : 0;
                got = Slot<uint32_t>(unknown, 0, riid, ppv);
            });
            b.push_back(got & 0xff);
            End(b);
        }
        if (noOut) paths.Hit(2);
        else if (riid == kIid) {
            paths.Hit(0);
            if (throws) paths.Hit(7);
            if (l.part != 0x10c) paths.Hit(5);
            if (l.unknown != 0xf8) paths.Hit(6);
        } else {
            paths.Hit(1);
            if (throws) paths.Hit(4);
            else if (answer & 1) paths.Hit(3);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "query interface", seed)) return;
    }
    paths.Check(ctx, "query interface");
}

// ---- the cycles of the float bodies: from and to (a cycle, the same one, or null) ----
struct Pair {
    int from = 0, to = 1; // a cycle index, or -1 for null
};
Pair DrawPair(std::mt19937 &rng)
{
    Pair p;
    p.from = rng() % 10 == 0 ? -1 : int(rng() % kCycles);
    const unsigned t = rng() % 10;
    p.to = t == 0 ? -1 : t <= 2 ? p.from : int(rng() % kCycles);
    if (p.to == p.from && p.to >= 0 && rng() % 2) p.to = (p.from + 1) % int(kCycles);
    return p;
}
void *CycleOr(int c) { return c >= 0 ? Cycle(unsigned(c)) : nullptr; }
// The answers of slot S of the pair's cycles in the order the body asks them (from's or to's first): each cycle's
// answers in turn (the same cycle's second ask its second answer), the rest edge values.
void PairAnswers(std::mt19937 &rng, const Pair &p, unsigned slot, bool fromFirst, uint32_t fromWord, uint32_t toWord)
{
    for (unsigned c = 0; c < kCycles; ++c)
        for (unsigned k = 0; k < 4; ++k) Answers(c, slot)[k] = EdgeBits(rng);
    if (p.from == p.to && p.from >= 0) {
        uint32_t *const a = Answers(unsigned(p.from), slot);
        a[0] = fromFirst ? fromWord : toWord, a[1] = fromFirst ? toWord : fromWord;
        return;
    }
    if (p.from >= 0) Answers(unsigned(p.from), slot)[0] = fromWord;
    if (p.to >= 0) Answers(unsigned(p.to), slot)[0] = toWord;
}
// The answers as laid for both sides: drawn once per case into this copy.
struct AnswerCopy {
    uint32_t a[kCycles][2][4];
    void Take()
    {
        for (unsigned c = 0; c < kCycles; ++c)
            for (unsigned k = 0; k < 4; ++k) a[c][0][k] = Answers(c, 39)[k], a[c][1][k] = Answers(c, 41)[k];
    }
    void Lay() const
    {
        for (unsigned c = 0; c < kCycles; ++c)
            for (unsigned k = 0; k < 4; ++k) Answers(c, 39)[k] = a[c][0][k], Answers(c, 41)[k] = a[c][1][k];
    }
};

// The out words' changes after a call (by the n-th): a word put over an out word (none of the bodies re-reads them).
uint32_t gOutAt = 0, gOutWord = 0;
uint8_t *gOutTo = nullptr;
void ChangeOut()
{
    if (gLocoCalls == gOutAt && gOutTo) Put(gOutTo, gOutWord);
}

// ---- primary slot 14: LengthWeight ----
DIFF_TEST(ActiveAnimLoco_LengthWeight, 0x9fa050)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"from null", "from's length not positive", "to null",
                                        "the lengths not increasing", "a weight below 0", "a weight above 1",
                                        "a weight within", "a NaN weight", "a call throws", "MXCSR apart",
                                        "DAZ or FTZ", "the same cycle"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed + 16000);
        const Pair p = DrawPair(rng);
        const FpEnv e = DrawFp(rng);
        const float fromLength = rng() % 6 == 0 ? -Ord(rng, 0, 2) * float(rng() % 2) : Ord(rng, 0.1f, 3);
        const float toLength = rng() % 6 == 0 ? fromLength - Ord(rng, 0, 1) * float(rng() % 2)
                                              : fromLength + Ord(rng, 0.01f, 3);
        const float at = Ord(rng, fromLength - 1, toLength + 1);
        const uint32_t fromWord = Maybe(rng, fromLength, 12), toWord = Maybe(rng, toLength, 12);
        const uint32_t atWord = rng() % 10 == 0 ? (rng() % 2 ? QuietNaN(rng) : SignallingNaN(rng)) : Maybe(rng, at, 12);
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % 2 : 0;
        const uint32_t outAt = rng() % 3 == 0 ? 1 + rng() % 2 : 0, outWord = rng();
        std::mt19937 answers(rng());
        Blob out[2];
        int how = 0;
        uint32_t ret = 0, calls = 0, result = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 46);
            Begin(side, fill);
            std::mt19937 draw = answers;
            PairAnswers(draw, p, 41, true, fromWord, toWord);
            float *const o = reinterpret_cast<float *>(gOut + 0x20);
            gOutAt = outAt, gOutWord = outWord, gOutTo = gOut + 0x20;
            Probe(o);
            gProbe[0] = o;
            Arm(&ChangeOut);
            Blob &b = out[side];
            uint32_t got = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                FpScope fp(e);
                got = Slot<uint32_t>(gSelf, 14, CycleOr(p.from), CycleOr(p.to), F(atWord), o);
            });
            b.push_back(got & 0xff);
            if (!side) how = ended, ret = got & 0xff, calls = gLocoCalls, result = Word(o);
            End(b);
        }
        if (how) paths.Hit(8);
        else if (p.from < 0) paths.Hit(0);
        else if (!ret && calls == 1) paths.Hit(p.to < 0 ? 2 : 1);
        else if (!ret) paths.Hit(3);
        else if (IsNaN(result)) paths.Hit(7);
        else {
            const float w = (F(toWord) - F(atWord)) / (F(toWord) - F(fromWord));
            paths.Hit(w < 0 ? 4 : w > 1 ? 5 : 6);
        }
        if (Apart(e)) paths.Hit(9);
        if (e.ftz || e.daz) paths.Hit(10);
        if (p.from == p.to && p.from >= 0) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "length weight", seed)) return;
    }
    paths.Check(ctx, "length weight");
}

// ---- primary slot 13: BlendRates ----
DIFF_TEST(ActiveAnimLoco_BlendRates, 0x9f9ef0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"from null", "from's length not positive", "to null",
                                        "the lengths not increasing", "blended", "a low weight below 0",
                                        "a high weight above 1", "both weights within", "a NaN out", "a call throws",
                                        "MXCSR apart", "DAZ or FTZ", "the same cycle", "the outs the same word",
                                        "a NaN pair"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1600; ++seed) {
        std::mt19937 rng(seed + 17000);
        const Pair p = DrawPair(rng);
        const FpEnv e = DrawFp(rng);
        const float fromLength = rng() % 6 == 0 ? -Ord(rng, 0, 2) * float(rng() % 2) : Ord(rng, 0.1f, 3);
        const float toLength = rng() % 6 == 0 ? fromLength - Ord(rng, 0, 1) * float(rng() % 2)
                                              : fromLength + Ord(rng, 0.01f, 3);
        const float atLow = Ord(rng, fromLength - 1, toLength + 1), atHigh = Ord(rng, fromLength - 1, toLength + 1);
        const float fromRate = Ord(rng, -2, 4), toRate = Ord(rng, -2, 4);
        uint32_t fromLen = Maybe(rng, fromLength), toLen = Maybe(rng, toLength), lowWord = Maybe(rng, atLow);
        uint32_t highWord = Maybe(rng, atHigh), fromRateWord = Maybe(rng, fromRate), toRateWord = Maybe(rng, toRate);
        // a NaN pair: two operands of one step NaNs of different payloads
        const unsigned nanPair = rng() % 4 == 0 ? 1 + rng() % 3 : 0;
        if (nanPair == 1) toLen = QuietNaN(rng), lowWord = rng() % 2 ? QuietNaN(rng) : SignallingNaN(rng);
        if (nanPair == 2) toRateWord = QuietNaN(rng), fromRateWord = QuietNaN(rng);
        if (nanPair == 3) toLen = QuietNaN(rng), highWord = rng() % 2 ? QuietNaN(rng) : SignallingNaN(rng);
        const bool same = rng() % 6 == 0;
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % 4 : 0;
        const uint32_t outAt = rng() % 3 == 0 ? 1 + rng() % 4 : 0, outWord = rng();
        const bool outHigh = rng() % 2;
        std::mt19937 answers(rng());
        Blob out[2];
        int how = 0;
        uint32_t ret = 0, calls = 0, low = 0, high = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 47);
            Begin(side, fill);
            std::mt19937 draw = answers;
            PairAnswers(draw, p, 41, true, fromLen, toLen);
            PairAnswers(draw, p, 39, true, fromRateWord, toRateWord);
            float *const lo = reinterpret_cast<float *>(gOut + 0x20);
            float *const hi = same ? lo : reinterpret_cast<float *>(gOut + 0x24);
            gOutAt = outAt, gOutWord = outWord, gOutTo = outHigh ? gOut + 0x24 : gOut + 0x20;
            Probe(gOut + 0x20, 8);
            gProbe[0] = lo, gProbe[1] = gOut + 0x24;
            Arm(&ChangeOut);
            Blob &b = out[side];
            uint32_t got = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                FpScope fp(e);
                got = Slot<uint32_t>(gSelf, 13, CycleOr(p.from), CycleOr(p.to), F(lowWord), F(highWord), lo, hi);
            });
            b.push_back(got & 0xff);
            if (!side) how = ended, ret = got & 0xff, calls = gLocoCalls, low = Word(lo), high = Word(hi);
            End(b);
        }
        if (how) paths.Hit(9);
        else if (p.from < 0) paths.Hit(0);
        else if (!ret && calls == 1) paths.Hit(p.to < 0 ? 2 : 1);
        else if (!ret) paths.Hit(3);
        else {
            paths.Hit(4);
            if (IsNaN(low) || IsNaN(high)) paths.Hit(8);
            if (!nanPair) {
                const float span = F(toLen) - F(fromLen);
                const float wl = (F(toLen) - F(lowWord)) / span, wh = (F(toLen) - F(highWord)) / span;
                if (wl < 0) paths.Hit(5);
                if (wh > 1) paths.Hit(6);
                if (wl >= 0 && wl <= 1 && wh >= 0 && wh <= 1) paths.Hit(7);
            }
            if (nanPair) paths.Hit(14);
        }
        if (Apart(e)) paths.Hit(10);
        if (e.ftz || e.daz) paths.Hit(11);
        if (p.from == p.to && p.from >= 0) paths.Hit(12);
        if (same) paths.Hit(13);
        if (!svcfx::Same(ctx, out[0], out[1], "blend rates", seed)) return;
    }
    paths.Check(ctx, "blend rates");
}

// ---- primary slot 12: BlendPlace ----
DIFF_TEST(ActiveAnimLoco_BlendPlace, 0x9f9dd0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"a null cycle", "the range not increasing", "the rates not increasing",
                                        "the weight out of [0, 1]", "the blend out of the range", "placed",
                                        "a call throws", "precision 24", "precision 53", "rounding down",
                                        "rounding up", "rounding toward zero", "MXCSR apart", "DAZ or FTZ",
                                        "the same cycle", "a NaN pair", "a denormal blend placed",
                                        "a denormal blend placed at precision 24 to nearest"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed + 18000);
        const Pair p = DrawPair(rng);
        FpEnv e = DrawFp(rng);
        const float fromRate = Ord(rng, -1, 3);
        const float toRate = rng() % 4 == 0 ? fromRate - Ord(rng, 0, 1) * float(rng() % 2) : fromRate + Ord(rng, 0.01f, 3);
        const float at = rng() % 5 == 0 ? Ord(rng, fromRate - 2, toRate + 2) : Ord(rng, fromRate, toRate);
        // Tiny lengths put the blend among the float denormals, where precision 24 to nearest rounds twice (half of
        // them drawn in that mode; about 1 in 15 of those differs from one rounding).
        const bool tiny = rng() % 3 == 0;
        const float u = tiny ? std::ldexp(1.0f, -129) : 1.0f;
        if (tiny && rng() % 4) e.pc = difftest::X87Pc::Bits24, e.rc = 0;
        const float fromLength = Ord(rng, 0.1f, 5) * u, toLength = Ord(rng, 0.1f, 5) * u;
        const float w = (toRate - at) / (toRate - fromRate);
        const float blend = fromLength * w + toLength * (1 - w);
        const unsigned lp = rng() % 6;
        const float low = lp == 0 ? blend : lp == 1 ? blend + Ord(rng, 0.001f, 1) * u : blend - Ord(rng, 0, 1) * u;
        const unsigned hp = rng() % 6;
        const float high = hp == 0 ? blend : hp == 1 ? blend - Ord(rng, 0.001f, 1) * u : blend + Ord(rng, 0, 1) * u;
        uint32_t fromRateWord = Maybe(rng, fromRate, 12), toRateWord = Maybe(rng, toRate, 12);
        uint32_t atWord = Maybe(rng, at, 12), fromLen = Maybe(rng, fromLength, 12), toLen = Maybe(rng, toLength, 12);
        uint32_t lowWord = Maybe(rng, low, 12), highWord = Maybe(rng, high, 12);
        const unsigned nanPair = rng() % 10 == 0 ? 1 + rng() % 2 : 0;
        if (nanPair == 1) toRateWord = QuietNaN(rng), atWord = rng() % 2 ? QuietNaN(rng) : SignallingNaN(rng);
        if (nanPair == 2) highWord = rng() % 2 ? QuietNaN(rng) : SignallingNaN(rng), lowWord = QuietNaN(rng);
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % 4 : 0;
        const uint32_t outAt = rng() % 3 == 0 ? 1 + rng() % 4 : 0, outWord = rng();
        std::mt19937 answers(rng());
        Blob out[2];
        int how = 0;
        uint32_t ret = 0, calls = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 48);
            Begin(side, fill);
            std::mt19937 draw = answers;
            PairAnswers(draw, p, 39, true, fromRateWord, toRateWord);
            PairAnswers(draw, p, 41, false, fromLen, toLen); // to's length asked first
            float *const o = reinterpret_cast<float *>(gOut + 0x20);
            gOutAt = outAt, gOutWord = outWord, gOutTo = gOut + 0x20;
            Probe(o);
            gProbe[0] = o;
            Arm(&ChangeOut);
            Blob &b = out[side];
            uint32_t got = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                FpScope fp(e);
                got = Slot<uint32_t>(gSelf, 12, CycleOr(p.from), CycleOr(p.to), F(atWord), F(lowWord), F(highWord), o);
            });
            b.push_back(got & 0xff);
            if (!side) how = ended, ret = got & 0xff, calls = gLocoCalls;
            End(b);
        }
        if (how) paths.Hit(6);
        else if (p.from < 0 || p.to < 0) paths.Hit(0);
        else if (calls == 0) paths.Hit(1);
        else if (calls == 2) {
            const uint32_t fr = Answers(unsigned(p.from), 39)[0];
            const uint32_t tr = p.from == p.to ? Answers(unsigned(p.to), 39)[1] : Answers(unsigned(p.to), 39)[0];
            paths.Hit(!(F(tr) > F(fr)) ? 2 : 3);
        } else if (!ret) paths.Hit(4);
        else {
            paths.Hit(5);
            paths.Hit(e.pc == difftest::X87Pc::Bits24 ? 7 : 8);
            if (e.rc) paths.Hit(8 + e.rc);
            if (tiny) paths.Hit(16);
            if (tiny && e.pc == difftest::X87Pc::Bits24 && !e.rc) paths.Hit(17);
        }
        if (Apart(e)) paths.Hit(12);
        if (e.ftz || e.daz) paths.Hit(13);
        if (p.from == p.to && p.from >= 0) paths.Hit(14);
        if (nanPair) paths.Hit(15);
        if (!svcfx::Same(ctx, out[0], out[1], "blend place", seed)) return;
    }
    paths.Check(ctx, "blend place");
}

// ---- primary slot 11: FindCyclePair ----
// The tables' slot 9 (key, from, to, out word, found byte, the index after): its arguments logged (the found byte's
// pointer as the caller's or another, *out and *found as they are), then by its script the out word and the found byte
// written, the index answered (gAns).
struct TabScript {
    bool writeOut = false, writeFound = false;
    uint32_t out = 0;
    uint8_t found = 0;
};
TabScript gTabScript[2];
unsigned gTabN = 0;
uint32_t *gTabOut = nullptr;
uint8_t *gTabFound = nullptr, *gFoundGiven = nullptr;
uint32_t TabFindAnswer(Fake *self, unsigned slot, const uint32_t *a)
{
    const TabScript &s = gTabScript[gTabN++ & 1];
    if (s.writeOut) *gTabOut = s.out;
    if (s.writeFound) *gTabFound = s.found;
    return Answer(self, slot, a);
}
int32_t __fastcall TabFind(void *s, void *, uint32_t key, uint32_t from, uint32_t to, uint32_t *out, uint8_t *found,
                           int32_t after)
{
    Ev(0x6e10), Ev(key), Ev(from), Ev(to), Ev(Rec(*out)), Ev(found == gFoundGiven ? 1 : 2), Ev(*found);
    Ev(uint32_t(after));
    gTabOut = out, gTabFound = found;
    return int32_t(Dispatch(LFakeOf(s, 0), 9, nullptr, 0));
}
float __fastcall TabValue(void *s, void *, uint32_t i)
{
    const uint32_t v[] = {i};
    return Float(Dispatch(LFakeOf(s, 0), 6, v, 1));
}
void Tables()
{
    for (unsigned t = 0; t < kTables; ++t) {
        LShell(sTab0 + t, kTab0 + t, kTab0 + t,
               {LOCO_F1(5), ShellSlot{6, reinterpret_cast<void *>(&TabValue)},
                ShellSlot{9, reinterpret_cast<void *>(&TabFind)}});
        Fake &f = gL[kTab0 + t];
        f.Set(5, "d", 0, &Answer), f.Set(6, "d", 0, &Answer), f.Set(9, "", 0, &TabFindAnswer);
    }
    gTabN = 0;
}
struct PairChange {
    uint32_t at = 0;
    int kind = 0; // 1 *first, 2 *second, 3 +0x44
    unsigned to = 0;
};
PairChange gPairChange;
uint8_t *gFirst = nullptr, *gSecond = nullptr;
void ChangePair()
{
    if (gLocoCalls != gPairChange.at) return;
    const PairChange &c = gPairChange;
    if (c.kind == 1) PutP(gFirst, Cycle(c.to % kCycles));
    if (c.kind == 2) PutP(gSecond, Cycle(c.to % kCycles));
    if (c.kind == 3) PutP(gSelf + 0x44, Table(c.to % kTables));
}
DIFF_TEST(ActiveAnimLoco_FindCyclePair, 0x9fa9b0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"none found", "the first found only", "both found", "a NaN pair in a rate",
                                        "the out word written", "the found byte written", "*first changed",
                                        "*second changed", "+0x44 changed", "a call throws", "outs aliased",
                                        "precision 24", "rounding not nearest", "the same cycle twice",
                                        "a NaN tie of signs"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed + 19000);
        const FpEnv e = DrawFp(rng);
        const unsigned table = rng() % kTables;
        uint32_t index[2][4];
        for (auto &t : index)
            for (uint32_t &i : t) {
                const unsigned k = rng() % 6;
                i = k <= 1 ? 0xffffffffu : k == 2 ? rng() : rng() % 8;
            }
        uint32_t cycles[2][4], values[2][4], rates[kCycles][4];
        for (auto &t : cycles)
            for (uint32_t &c : t) c = P(Cycle(rng() % kCycles));
        for (auto &t : values)
            for (uint32_t &v : t) v = Maybe(rng, Ord(rng, -5, 5), 4);
        const bool nanPair = rng() % 6 == 0;
        // A tie: the rates and the scale one quiet NaN's payload, the rates' signs drawn (the x87 then picks by sign).
        const bool tie = nanPair && rng() % 2;
        const uint32_t tieNaN = QuietNaN(rng);
        for (auto &c : rates)
            for (uint32_t &r : c)
                r = tie ? (tieNaN & 0x7fffffffu) | Sign(rng) : nanPair ? QuietNaN(rng) : Maybe(rng, Ord(rng, -3, 3), 5);
        const uint32_t scale = tie       ? tieNaN
                               : nanPair ? (rng() % 2 ? QuietNaN(rng) : SignallingNaN(rng))
                                         : Maybe(rng, Ord(rng, -2, 2), 5);
        TabScript script[2];
        for (TabScript &s : script) {
            s.writeOut = rng() % 2, s.out = rng() % 3 ? rng() : EdgeBits(rng);
            s.writeFound = rng() % 2, s.found = uint8_t(rng());
        }
        const uint32_t key = rng(), from = Maybe(rng, Ord(rng, 0, 10)), to = Maybe(rng, Ord(rng, 0, 10));
        const unsigned alias = rng() % 4; // 1 first == second, 2 the rates one word, 3 the value and the second rate
        PairChange pc;
        if (rng() % 2) pc.at = 1 + rng() % 8, pc.kind = 1 + rng() % 3, pc.to = rng();
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % 8 : 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 49);
            Begin(side, fill);
            Tables();
            PutP(gSelf + 0x44, Table(table));
            for (unsigned t = 0; t < kTables; ++t)
                for (unsigned k = 0; k < 4; ++k) {
                    gAns[kTab0 + t][9][k] = index[t][k];
                    gAns[kTab0 + t][5][k] = cycles[t][k];
                    gAns[kTab0 + t][6][k] = values[t][k];
                }
            for (unsigned c = 0; c < kCycles; ++c)
                for (unsigned k = 0; k < 4; ++k) Answers(c, 39)[k] = rates[c][k];
            gTabScript[0] = script[0], gTabScript[1] = script[1];
            uint8_t *const first = gOut + 0x20, *const second = alias == 1 ? first : gOut + 0x24;
            uint8_t *const value = gOut + 0x28, *const firstRate = gOut + 0x2c;
            uint8_t *const secondRate = alias == 2 ? firstRate : alias == 3 ? value : gOut + 0x30;
            uint8_t *const found = gOut + 0x35;
            gFoundGiven = found, gFirst = first, gSecond = second, gPairChange = pc;
            Probe(gOut + 0x20, 0x14), Probe(found, 1), Probe(gSelf + 0x44);
            gProbe[0] = first, gProbe[1] = second;
            Arm(&ChangePair);
            Blob &b = out[side];
            float got = 0;
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                FpScope fp(e);
                got = Slot<float>(gSelf, 11, F(scale), key, F(from), F(to), first, second, value, firstRate,
                                  secondRate, found);
            });
            b.push_back(Rec(B(got)));
            if (!side) how = ended;
            End(b);
        }
        if (how) paths.Hit(9);
        else {
            const uint32_t i0 = index[table][0], i1 = index[table][1];
            paths.Hit(i0 == 0xffffffffu ? 0 : i1 == 0xffffffffu ? 1 : 2);
            if (nanPair && i0 != 0xffffffffu) paths.Hit(3);
            if (tie && i0 != 0xffffffffu) paths.Hit(14);
            if (script[0].writeOut || (i0 != 0xffffffffu && script[1].writeOut)) paths.Hit(4);
            if (script[0].writeFound) paths.Hit(5);
            if (pc.kind && i0 != 0xffffffffu && pc.at <= (i1 == 0xffffffffu ? 4u : 7u)) paths.Hit(5 + pc.kind);
            if (alias && i0 != 0xffffffffu) paths.Hit(10);
            if (i0 != 0xffffffffu && e.pc == difftest::X87Pc::Bits24) paths.Hit(11);
            if (i0 != 0xffffffffu && e.rc) paths.Hit(12);
            if (i1 != 0xffffffffu && i0 != 0xffffffffu && cycles[table][0] == cycles[table][1]) paths.Hit(13);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "find cycle pair", seed)) return;
    }
    paths.Check(ctx, "find cycle pair");
}

// ---- primary slot 19: MarkCycles ----
// What the cycles saw (side 0), in order: K a kind answered, M1 / M0 a mark, H a pick handed over.
enum : uint32_t { tKind = 1, tMark1, tMark0, tHand };
// (a fixed array: growing a vector would allocate, and allocations are logged on side 0 only)
struct Trace {
    uint32_t w[4096];
    size_t n = 0;
    void push_back(uint32_t v)
    {
        if (n < std::size(w)) w[n++] = v;
    }
    void clear() { n = 0; }
    size_t size() const { return n; }
    uint32_t operator[](size_t i) const { return w[i]; }
};
Trace gTrace;
bool gTracing = false;
uint32_t TraceKind(Fake *self, unsigned slot, const uint32_t *a)
{
    const uint32_t r = Answer(self, slot, a);
    if (gTracing) gTrace.push_back(tKind), gTrace.push_back(r);
    return r;
}
uint32_t TraceMark(Fake *self, unsigned slot, const uint32_t *a)
{
    if (gTracing) gTrace.push_back(a[0] ? tMark1 : tMark0);
    return Answer(self, slot, a);
}
uint32_t TraceHand(Fake *self, unsigned slot, const uint32_t *a)
{
    if (gTracing) gTrace.push_back(tHand);
    return Answer(self, slot, a);
}
DIFF_TEST(ActiveAnimLoco_MarkCycles, 0x9fd2e0)
{
    LoadLoco(ctx);
    Scope scope;
    svcfx::Globals globals;
    Stands stands;
    static const char *const names[] = {"no cycles", "none marked", "marked", "marking past kind 9",
                                        "marking past kind 10", "marking stopped", "a pick handed over",
                                        "a pick byte 0 over junk", "an edge kind (99, 100, 199, 200) asked",
                                        "unmarked", "a call throws", "an entry changed", "a NaN length",
                                        "no kind object", "DAZ or FTZ"};
    Paths<std::size(names)> paths{names};
    static const uint32_t kKinds[] = {9, 10, 9, 10, 9, 10, 10, 100, 199, 99, 200, 150, 0x109, 0x10a, 0x164, 0, 5};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed + 20000);
        const FpEnv e = DrawFp(rng);
        const Members m = DrawMembers(rng);
        const uint32_t pickPick = rng() % 3;
        const uint32_t pick = pickPick == 0 ? rng() & 0xffffff00u : pickPick == 1 ? 1 : ByteAnswer(rng) | 1;
        uint32_t kinds[kCycles][4], objects[kCycles][4], lengths[kCycles][4], answers58[kCycles][4];
        bool nanLength = false;
        for (unsigned c = 0; c < kCycles; ++c) {
            const bool none = rng() % 6 == 0;
            for (unsigned k = 0; k < 4; ++k) {
                kinds[c][k] = rng() % 8 == 0 ? rng() : kKinds[rng() % std::size(kKinds)];
                objects[c][k] = none ? 0 : P(Cycle(rng() % kCycles));
                const unsigned lp = rng() % 10;
                lengths[c][k] = lp == 0 ? EdgeBits(rng) : lp == 1 ? B(1.5f) : B(Ord(rng, 0, 4));
                nanLength |= IsNaN(lengths[c][k]);
                answers58[c][k] = ByteAnswer(rng);
            }
        }
        const uint32_t keepSeed = rng();
        const VecChange vc = DrawVecChange(rng, 6 * m.count);
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % (6 * m.count + 1) : 0;
        Blob out[2];
        int how = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 50);
            gMarkHandler = &TraceMark;
            Begin(side, fill);
            gMarkHandler = &Answer;
            LayMembers(fill, m);
            LaySpare(fill, m.count + 1, 0);
            std::mt19937 keeps(keepSeed);
            DrawKeeps(keeps);
            for (unsigned c = 0; c < kCycles; ++c) {
                gL[CycLo(c) + 1].handler[6] = &TraceKind;
                gL[CycLo(c)].handler[30] = &TraceHand;
                for (unsigned k = 0; k < 4; ++k) {
                    Answers(c, 36)[k] = objects[c][k], Answers(c, 38)[k] = kinds[c][k];
                    Answers(c, 48)[k] = lengths[c][k], Answers(c, 58)[k] = answers58[c][k];
                }
            }
            gVec = vc;
            gVec.kind = vc.kind ? 1 : 0; // (the count is read once: only entries change)
            if (!side) gTrace.clear();
            gTracing = !side;
            Probe(gSelf + 0x34, 12);
            gProbe[0] = gSelf + 0x34, gProbe[1] = gSelf + 0x38;
            Arm(&ChangeVector);
            Blob &b = out[side];
            const int ended = Ended(b, [&] {
                gThrowAt = throwAt;
                FpScope fp(e);
                Slot(gSelf, 19, pick);
            });
            gTracing = false;
            if (!side) how = ended;
            End(b);
        }
        if (how) paths.Hit(10);
        else if (!m.count) paths.Hit(0);
        else {
            unsigned marks = 0, kindsAsked = 0;
            bool hand = false, unmark = false, edge = false, zeroPickEligible = false;
            for (size_t i = 0; i < gTrace.size(); ++i) {
                const uint32_t t = gTrace[i];
                if (t == tMark1) ++marks;
                if (t == tMark0) unmark = true;
                if (t == tHand) hand = true;
                if (t != tKind) continue;
                const uint32_t kind = gTrace[++i];
                ++kindsAsked;
                if (kind == 99 || kind == 100 || kind == 199 || kind == 200) edge = true;
                if (kind - 100 <= 99 && !(pick & 0xff)) zeroPickEligible = true;
                // marked after this kind, then the next kind marked too
                const bool markedHere = i + 1 < gTrace.size() && gTrace[i + 1] == tMark1;
                size_t j = i + 1;
                while (j < gTrace.size() && gTrace[j] != tKind) ++j;
                const bool nextMarked = j + 2 < gTrace.size() && gTrace[j + 2] == tMark1;
                if (markedHere && j < gTrace.size()) {
                    if (nextMarked && kind == 9) paths.Hit(3);
                    if (nextMarked && kind == 10) paths.Hit(4);
                    if (!nextMarked && kind != 9 && kind != 10) paths.Hit(5);
                }
            }
            paths.Hit(marks ? 2 : 1);
            if (hand) paths.Hit(6);
            if (zeroPickEligible) paths.Hit(7);
            if (edge && (pick & 0xff)) paths.Hit(8);
            if (unmark) paths.Hit(9);
            if (kindsAsked == 0 && marks) paths.Hit(13);
        }
        if (vc.kind && m.count && vc.at < 4 * m.count) paths.Hit(11);
        if (nanLength && m.count) paths.Hit(12);
        if ((e.ftz || e.daz) && m.count) paths.Hit(14);
        if (!svcfx::Same(ctx, out[0], out[1], "mark cycles", seed)) return;
    }
    paths.Check(ctx, "mark cycles");
}

} // namespace
