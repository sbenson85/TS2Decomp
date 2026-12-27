// Differential tests for nGZSceneDBAnim::cLocoSet (lane 261119e, row AN-4e): Add and the vector's Insert, Bracket,
// WeightedTime and FindPose. The other bodies: tests/anim_loco_set.cpp. Fixture: tests/anim_loco_fixture.h (the set's
// layout, the cycles' kinds and float slots, the fake face).
#include "anim_loco_fixture.h"

namespace {

using namespace lcfx;

using FaceFn = double(__fastcall *)(void *, void *);
uint32_t Bits(float v) { return std::bit_cast<uint32_t>(v); }
float AsFloat(uint32_t v) { return std::bit_cast<float>(v); }
// A float near `v` in the x87's way of narrowing a double (for the cases' own draws, not compared).
float Near(double v) { return float(v); }
// Out words: in gArea, or in a fake's own buffer (seen by every call through gProbe).
uint8_t *OutWord(unsigned where, unsigned at)
{
    return where ? reinterpret_cast<uint8_t *>(&gFakes[1 + at % 9].word[at % 6]) : gArea + 0x40 + 4 * at;
}

// ---- Add: a cycle inserted after the lower kinds and its kind's no later times; the longest times kept ----
// Where Add puts the cycle (the case's own count, as Add's loop on floats narrowed to nearest).
unsigned AddPosition(uint32_t kind, float time, unsigned count)
{
    unsigned i = 0;
    for (; i < count; ++i) {
        const Fake *const f = static_cast<const Fake *>(Ptr(SetCycle(i)));
        if (f->ret[23] > kind) break;
        if (f->ret[23] == kind && Near(gLcSt[f - gFakes][1]) > time) break;
    }
    return i;
}
DIFF_TEST(LocoSet_Add, 0xa0cf00)
{
    using Fn = void(__fastcall *)(void *, void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0cf00), reinterpret_cast<Fn>(&cLocoSetAdapters::Add)};
    LocoScope scope;
    static const char *const names[] = {"into an empty set", "at the front", "in between", "at the end",
                                        "a tie", "a NaN time", "reallocated", "the allocation failing", "a throw",
                                        "kind 100", "kind 6 or 7, slot 45 at 0", "kind 6 or 7 moving",
                                        "fake face", "changed by a call", "x87 and SSE apart", "unsorted entries",
                                        "receivers elsewhere", "a cycle already in", "a count of 2^31 or more"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1800; ++seed) {
        std::mt19937 rng(seed);
        const FpMode mode = kModes[rng() % std::size(kModes)];
        const bool apart = rng() % 3 == 0;
        const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
        SetCase c;
        DrawShape(rng, c);
        c.fakeFace = rng() % 4 == 0;
        c.faceCount = c.count ? c.count - rng() % 2 : 0;
        c.spread = rng() % 2;
        const bool sorted = rng() % 6 != 0;
        const unsigned added = rng() % 3 == 0 ? 11 : rng() % 10;
        const unsigned kindPick = rng() % 6;
        const bool tie = c.count && rng() % 4 == 0;
        const unsigned still = rng() % 3; // slot 45 of the added: 0, -0 or tiny (as 0), or drawn
        const bool fail = !c.room && rng() % 3 == 0;
        const unsigned throwAt = rng() % 5 == 0 ? 1 + rng() % (2 * c.count + 6) : 0;
        const unsigned mutateAtDrawn = rng() % 4 == 0 ? 1 + rng() % (2 * c.count + 5) : 0;
        const unsigned mutateWordDrawn = rng() % 4;
        const uint32_t value = DrawBits(rng, 3);
        // Sometimes a fake face counting 2^31 or more (unsigned: the loop runs), the first entry's cycle of a higher
        // kind (fake `high`), so the loop ends at once; no member changed meanwhile.
        const bool huge = c.fakeFace && c.count && rng() % 3 == 0;
        if (huge) c.faceCount = 0x80000000u + rng() % 0x7fffffffu;
        const unsigned high = (added + 1) % 10;
        const unsigned mutateAt = huge ? 0 : mutateAtDrawn, mutateWord = mutateWordDrawn;
        unsigned position = 0;
        uint32_t kind = 0;
        float time = 0;
        bool nan = false, already = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 1), draw(seed);
            uint8_t *const obj = PlaceSet(side, fill, draw, c, [&] {
                // kinds nearer each other, so ties of kind are common
                for (unsigned i = 0; i < kFakes; ++i)
                    if (draw() % 2) SetKind(i, draw() % 2 ? 100 : 6 + draw() % 2);
                const uint32_t k = kindPick == 0 ? 100 : kindPick == 1 ? 6 : kindPick == 2 ? 7 : DrawKind(draw);
                if (kindPick != 3) SetKind(added, k);
                static const double zeros[] = {0.0, -0.0, 1e-50, -7e-46};
                if (still == 0) gLcSt[added][2] = zeros[draw() % std::size(zeros)];
                if (huge) {
                    SetKind(high, 0xffffffffu);
                    if (gFakes[added].ret[23] == 0xffffffffu) SetKind(added, 100);
                }
            });
            if (sorted) SortEntries(obj);
            if (huge) Put(Ptr(Word(obj + 0x10)), P(&gFakes[high]));
            if (tie) {
                const Fake *const f = static_cast<const Fake *>(Ptr(SetCycle(fill() % c.count)));
                gLcSt[added][1] = gLcSt[f - gFakes][1];
            }
            // the longest times: 0 (either sign), drawn, or near the added time
            for (uint32_t at : {0x1cu, 0x20u}) {
                const unsigned p = fill() % 4;
                Lay(obj + at, p == 0 ? 0 : p == 1 ? 0x80000000u : p == 2 ? DrawBits(fill) : Bits(Near(gLcSt[added][1]) * 0.5f));
            }
            kind = gFakes[added].ret[23];
            time = Near(gLcSt[added][1]);
            nan = time != time;
            already = false;
            for (unsigned i = 0; i < c.count; ++i) already |= SetCycle(i) == P(&gFakes[added]);
            position = AddPosition(kind, time, c.fakeFace ? c.faceCount : c.count);
            gFailAt = fail ? 1 : 0;
            gThrowAt = throwAt;
            uint8_t *const words[] = {obj + 0x1c, obj + 0x20, obj + 0x24,
                                      c.count ? static_cast<uint8_t *>(Ptr(Word(obj + 0x10) + 8 * (fill() % c.count)))
                                              : obj + 0x1c};
            ArmMutate(mutateAt, words[mutateWord], mutateWord == 3 ? P(&gFakes[fill() % 10]) : DrawBits(fill));
            gProbe[0] = obj + 0x14, gProbe[1] = obj + 0x1c;
            Blob &b = out[side];
            {
                difftest::X87Precision precision(mode.pc);
                Rounding rounding(mode.rc, sseRc);
                Ended(b, [&] { fns[side](obj + 0x34, nullptr, &gFakes[added], value); });
            }
            gProbe[0] = gProbe[1] = nullptr;
            gMutate = nullptr;
            DumpSet(b, obj);
            Events(b);
            EndSide(b);
        }
        paths.Hit(!c.count ? 0 : position == 0 ? 1 : position >= (c.fakeFace ? c.faceCount : c.count) ? 3 : 2);
        if (tie) paths.Hit(4);
        if (nan) paths.Hit(5);
        if (!c.room) paths.Hit(fail ? 7 : 6);
        if (throwAt) paths.Hit(8);
        if (kind == 100) paths.Hit(9);
        if ((kind == 6 || kind == 7) && still == 0) paths.Hit(10);
        if ((kind == 6 || kind == 7) && still != 0) paths.Hit(11);
        if (c.fakeFace) paths.Hit(12);
        if (mutateAt) paths.Hit(13);
        if (apart) paths.Hit(14);
        if (!sorted && c.count > 1) paths.Hit(15);
        if (c.spread) paths.Hit(16);
        if (already) paths.Hit(17);
        if (huge) paths.Hit(18);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set add", seed)) return;
    }
    paths.Check(ctx, "loco set add");
}

// ---- the vector's insert: a copy of *value before `where` (in place, shifted, or reallocated); *out the element ----
DIFF_TEST(LocoSet_Insert, 0xa0cb60)
{
    using Fn = void *(__fastcall *)(void *, void *, void *, void *, const void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0cb60), reinterpret_cast<Fn>(Addr(&cLocoSetEntries::Insert))};
    LocoScope scope;
    static const char *const names[] = {"into no block", "at the end, with room", "in between, with room",
                                        "at the front, with room", "reallocated", "the allocation failing",
                                        "the value an element", "a null cycle", "out in a fake",
                                        "changed by a call", "reallocated in between"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1200; ++seed) {
        std::mt19937 rng(seed);
        SetCase c;
        DrawShape(rng, c);
        if (rng() % 8 == 0) c.count = c.room = 0;
        c.nullOneIn = rng() % 3 ? 0 : 3;
        c.spread = rng() % 2;
        const unsigned index = rng() % (c.count + 1);
        const bool inside = c.count && rng() % 4 == 0;
        const unsigned element = c.count ? rng() % c.count : 0;
        const bool nullValue = !inside && rng() % 4 == 0;
        const bool fail = !c.room && rng() % 3 == 0;
        const bool outFake = rng() % 3 == 0;
        const unsigned mutateAt = rng() % 3 == 0 ? 1 + rng() % (2 * c.count + 3) : 0;
        const unsigned mutateWord = rng() % 3;
        // the second probe: the end word, or (with room: no block freed under it) a value word of the entries moved
        // one up, seen while the assignments AddRef and Release
        const unsigned probeValue = c.room && index < c.count && rng() % 2 ? index + rng() % (c.count - index) : ~0u;
        bool block = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 2), draw(seed);
            uint8_t *const obj = PlaceSet(side, fill, draw, c);
            block = Word(obj + 0x10) != 0;
            uint8_t *const first = static_cast<uint8_t *>(Ptr(Word(obj + 0x10)));
            uint8_t *const local = gArea + 0x80;
            Put(local, nullValue ? 0 : P(&gFakes[fill() % 12])), Put(local + 4, DrawBits(fill, 3));
            const uint8_t *const value = inside ? first + 8 * element : local;
            uint8_t *const outAt = OutWord(outFake, 2);
            // a call changes the value's float, the value's cycle, or an entry's cycle
            uint8_t *const words[] = {const_cast<uint8_t *>(value) + 4, const_cast<uint8_t *>(value),
                                      c.count ? first + 8 * (fill() % c.count) : local};
            ArmMutate(mutateAt, words[mutateWord], mutateWord ? P(&gFakes[fill() % 10]) : DrawBits(fill));
            gFailAt = fail ? 1 : 0;
            gProbe[0] = outAt, gProbe[1] = probeValue == ~0u ? obj + 0x14 : first + 8 * probeValue + 4;
            Blob &b = out[side];
            void *r = nullptr;
            Ended(b, [&] { r = fns[side](obj + 0x10, nullptr, outAt, first ? first + 8 * index : nullptr, value); });
            gProbe[0] = gProbe[1] = nullptr;
            gMutate = nullptr;
            b.push_back(Rec(P(r))), b.push_back(Rec(Word(outAt)));
            DumpSet(b, obj);
            b.push_back(Word(local)), b.push_back(Word(local + 4));
            Events(b);
            EndSide(b);
        }
        if (!block) paths.Hit(0);
        else if (c.room) paths.Hit(index == c.count ? 1 : index == 0 ? 3 : 2);
        else paths.Hit(fail ? 5 : 4);
        if (block && !c.room && !fail && index && index < c.count) paths.Hit(10);
        if (inside) paths.Hit(6);
        if (nullValue) paths.Hit(7);
        if (outFake) paths.Hit(8);
        if (mutateAt) paths.Hit(9);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set insert", seed)) return;
    }
    paths.Check(ctx, "loco set insert");
}

// ---- Bracket: the two cycles of a kind around a time, and a time (st0) ----
DIFF_TEST(LocoSet_Bracket, 0xa0d2d0)
{
    using Fn = double(__fastcall *)(void *, void *, int32_t, uint32_t, int32_t *, int32_t *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0d2d0), reinterpret_cast<Fn>(&cLocoSetAdapters::Bracket)};
    LocoScope scope;
    static const char *const names[] = {"none", "one", "two", "moved on", "the first's time", "the second's time",
                                        "the time itself", "a NaN time", "fake face", "outs in a fake",
                                        "the same out word", "changed by a call", "x87 and SSE apart"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const FpMode mode = kModes[rng() % std::size(kModes)];
        const bool apart = rng() % 3 == 0;
        const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
        SetCase c;
        DrawShape(rng, c);
        c.fakeFace = rng() % 4 == 0;
        c.faceCount = c.count;
        const unsigned outs = rng() % 4;
        const unsigned timePick = rng() % 5;
        const unsigned mutateAt = c.count && rng() % 4 == 0 ? 1 + rng() % 12 : 0;
        int32_t first = 0, second = 0, kind = 0, seen = 0;
        uint32_t time = 0;
        double r = 0;
        bool movedOn = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 3), draw(seed);
            kind = int32_t(draw() % 3 ? 100 : 6);
            uint8_t *const obj = PlaceSet(side, fill, draw, c, [&] {
                for (unsigned i = 0; i < kFakes; ++i)
                    if (draw() % 3) SetKind(i, uint32_t(kind));
            });
            SortEntries(obj);
            seen = 0;
            for (unsigned i = 0; i < c.count; ++i) seen += static_cast<const Fake *>(Ptr(SetCycle(i)))->ret[23] == uint32_t(kind);
            // the time: an entry's (exactly, or nearly), drawn, NaN or an edge value
            const float at = c.count ? Near(gLcSt[static_cast<const Fake *>(Ptr(SetCycle(fill() % c.count))) - gFakes][1]) : 1.0f;
            time = timePick == 0 ? Bits(at)
                   : timePick == 1 ? Bits(at) + (fill() % 2 ? 1 : uint32_t(-1))
                   : timePick == 2 ? DrawBits(fill)
                   : timePick == 3 ? 0x7fc00000u | (fill() & 0x803fffffu)
                                   : blfx::EdgeBits(fill);
            int32_t *const a = reinterpret_cast<int32_t *>(OutWord(outs == 1, 0));
            int32_t *const z = outs == 2 ? a : reinterpret_cast<int32_t *>(OutWord(outs == 1, 1));
            if (mutateAt)
                ArmMutate(mutateAt, static_cast<uint8_t *>(Ptr(Word(obj + 0x10) + 8 * (fill() % c.count))),
                          P(&gFakes[fill() % 10]));
            gProbe[0] = a, gProbe[1] = z;
            Blob &b = out[side];
            {
                difftest::X87Precision precision(mode.pc);
                Rounding rounding(mode.rc, sseRc);
                Ended(b, [&] { r = fns[side](obj + 0x34, nullptr, kind, time, a, z); });
            }
            gProbe[0] = gProbe[1] = nullptr;
            gMutate = nullptr;
            first = *a, second = *z;
            // moved on: the first index past the kind's first entry (read here: EndSide frees the vector's block)
            movedOn = false;
            if (!c.fakeFace && seen > 2 && first > 0 && outs != 2) {
                unsigned firstOf = 0;
                while (firstOf < c.count &&
                       static_cast<const Fake *>(Ptr(SetCycle(firstOf)))->ret[23] != uint32_t(kind))
                    ++firstOf;
                movedOn = uint32_t(first) > firstOf;
            }
            ptfx::PushDouble(b, r);
            b.push_back(uint32_t(first)), b.push_back(uint32_t(second));
            DumpSet(b, obj);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        if (c.fakeFace) paths.Hit(8);
        else paths.Hit(seen == 0 ? 0 : seen == 1 ? 1 : 2);
        if (movedOn) paths.Hit(3);
        if (seen >= 2 || c.fakeFace) {
            const float t = AsFloat(time);
            if (t != t) paths.Hit(7);
            else if (std::bit_cast<uint64_t>(r) == std::bit_cast<uint64_t>(double(t))) paths.Hit(6);
            else if (float(r) > t) paths.Hit(4);
            else paths.Hit(5);
        }
        if (outs == 1) paths.Hit(9);
        if (outs == 2) paths.Hit(10);
        if (mutateAt) paths.Hit(11);
        if (apart) paths.Hit(12);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set bracket", seed)) return;
    }
    paths.Check(ctx, "loco set bracket");
}

// ---- WeightedTime: kinds 100..119, each kind's last time x 1000, weighted ----
DIFF_TEST(LocoSet_WeightedTime, 0xa0d470)
{
    using Fn = double(__fastcall *)(void *, void *, const float *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0d470), reinterpret_cast<Fn>(&cLocoSetAdapters::WeightedTime)};
    LocoScope scope;
    static const char *const names[] = {"weighted", "no weight: the first kind's", "no weight: 1.75",
                                        "a NaN weight", "a weight at 0.01", "a kind with several cycles",
                                        "fake face", "a weight changed by a call", "x87 and SSE apart", "a throw",
                                        "a negative weight", "two NaNs in the first term"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const FpMode mode = kModes[rng() % std::size(kModes)];
        const bool apart = rng() % 3 == 0;
        const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
        SetCase c;
        DrawShape(rng, c);
        c.fakeFace = rng() % 5 == 0;
        const unsigned weightPick = rng() % 4; // 0: all 0 or below, 1: some, 2: many, 3: edge values
        const unsigned throwAt = rng() % 8 == 0 ? 1 + rng() % 20 : 0;
        const unsigned mutateAtDrawn = rng() % 4 == 0 ? 1 + rng() % 12 : 0;
        // Sometimes two NaNs in the first term: weight 0 one (quiet or signalling) and kind 100's last time another (its
        // payload apart), kind 101 weighted 0.5 with a positive time (the sum positive): the product's operand order
        // shows in the result's bits. No fake face, call change or throw then.
        const bool nanPair = rng() % 5 == 0;
        const uint32_t payloadA = 1 + rng() % 0x3fffffu, payloadB = 1 + (payloadA + rng() % 0x3ffffeu) % 0x3fffffu;
        const uint32_t nanA = rng() % 2 ? 0x7fc00000u | payloadA : 0x7f800000u | (payloadA & 0x3fffffu);
        const unsigned mutateAt = nanPair ? 0 : mutateAtDrawn, throwAtUsed = nanPair ? 0 : throwAt;
        if (nanPair) c.fakeFace = false, c.count = c.count < 2 ? 2 : c.count;
        bool nanWeight = false, edge = false, several = false, negative = false;
        double r = 0;
        float weights[20] = {};
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 4), draw(seed);
            uint8_t *const obj = PlaceSet(side, fill, draw, c, [&] {
                for (unsigned i = 0; i < kFakes; ++i)
                    if (draw() % 4) SetKind(i, 100 + (draw() % 3 ? draw() % 4 : draw() % 20));
                if (nanPair)
                    for (unsigned i = 0; i < 10; ++i) {
                        SetKind(i, i < 5 ? 100 : 101);
                        gLcSt[i][1] = i < 5 ? std::bit_cast<double>(0x7ff8000000000000ull | uint64_t(payloadB) << 29)
                                            : 0.25 + 0.125 * i;
                    }
            });
            if (nanPair) Put(Ptr(Word(obj + 0x10)), P(&gFakes[0])), Put(Ptr(Word(obj + 0x10) + 8), P(&gFakes[5]));
            nanWeight = edge = several = negative = false;
            for (unsigned i = 0; i < 20; ++i) {
                const unsigned p = weightPick == 0 ? (fill() % 2 ? 0 : 4) : weightPick == 3 ? fill() % 8 : fill() % 6;
                uint32_t w;
                switch (p) {
                case 0: w = 0; break;
                case 1: w = Bits(0.00999999978f), edge = true; break;
                case 2: w = Bits(0.0100000007f), edge = true; break;
                case 3: w = Bits(float(fill() % 1000) / 1000.0f + 0.02f); break;
                case 4: w = 0x80000000u | (fill() % 2 ? Bits(float(fill() % 100) / 50.0f) : 0); break;
                case 5: w = weightPick == 2 ? Bits(float(1 + fill() % 50) / 10.0f) : 0; break;
                case 6: w = 0x7fc00000u | (fill() & 0x3fffffu), nanWeight = true; break;
                default: w = DrawBits(fill); break;
                }
                if (blfx::IsNaN(w)) nanWeight = true;
                if (w & 0x80000000u && (w & 0x7fffffffu)) negative = true;
                Put(gArea + 0x100 + 4 * i, w);
            }
            if (nanPair) Put(gArea + 0x100, nanA), Put(gArea + 0x104, Bits(0.5f)), nanWeight = true;
            std::memcpy(weights, gArea + 0x100, sizeof(weights));
            unsigned perKind[20] = {};
            for (unsigned i = 0; i < c.count; ++i) {
                const uint32_t k = static_cast<const Fake *>(Ptr(SetCycle(i)))->ret[23];
                if (k >= 100 && k < 120 && ++perKind[k - 100] > 1) several = true;
            }
            gThrowAt = throwAtUsed;
            ArmMutate(mutateAt, gArea + 0x100 + 4 * (fill() % 20), fill() % 2 ? 0 : Bits(0.5f));
            Blob &b = out[side];
            {
                difftest::X87Precision precision(mode.pc);
                Rounding rounding(mode.rc, sseRc);
                Ended(b, [&] { r = fns[side](obj + 0x34, nullptr, reinterpret_cast<const float *>(gArea + 0x100)); });
            }
            gMutate = nullptr;
            ptfx::PushDouble(b, r);
            DumpSet(b, obj);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        if (r == 1.75) paths.Hit(2);
        else if (weightPick == 0) paths.Hit(1);
        else paths.Hit(0);
        if (nanWeight) paths.Hit(3);
        if (edge) paths.Hit(4);
        if (several) paths.Hit(5);
        if (c.fakeFace) paths.Hit(6);
        if (mutateAt) paths.Hit(7);
        if (apart) paths.Hit(8);
        if (throwAtUsed) paths.Hit(9);
        if (negative) paths.Hit(10);
        if (nanPair) paths.Hit(11);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set weighted time", seed)) return;
    }
    paths.Check(ctx, "loco set weighted time");
}

// ---- FindPose: a cycle of a kind whose slot 40 matches the phase's fraction and slot 45 the snapped heading ----
constexpr double kQuarter = 0.785398185, kEdge = 0.698131680;
// The snapped heading and the phase's fraction, roughly (the case's own draws, not compared).
double ApproxTurn(float heading)
{
    double a = heading;
    if (!(std::fabs(a) < 1e5)) return 0;
    while (a < -3.14159274) a += 6.28318548;
    while (a > 2.98451304) a -= 6.28318548;
    int s = 0;
    while (a < -kEdge) a += kQuarter, --s;
    while (a > kEdge) a -= kQuarter, ++s;
    return s * kQuarter;
}
double ApproxFraction(float phase)
{
    const double p = phase;
    return std::fabs(p) < 1e6 ? p - std::floor(p) : 0;
}
uint32_t DrawHeading(std::mt19937 &rng, unsigned &pick)
{
    pick = rng() % 8;
    const float s = rng() % 2 ? -1.0f : 1.0f;
    switch (pick) {
    case 0: return Bits(float(int(rng() % 25) - 12) * 0.785398185f);
    case 1: return Bits(s * std::nextafter(0.698131680f, rng() % 3 == 0 ? 0.0f : rng() % 2 ? 1.0f : 0.698131680f));
    case 2: return Bits(rng() % 2 ? s * 3.14159274f : 2.98451304f + (rng() % 3 == 0 ? 0.0f : s * 1e-7f));
    case 3: return 0x7fc00000u | (rng() & 0x803fffffu);
    case 4: return rng() % 2 ? 0x80000000u : 0;
    case 5: return Bits(s * float(rng() % 10000));
    default: return Bits(float(int32_t(rng() % 20001) - 10000) / 1000.0f);
    }
}
uint32_t DrawPhase(std::mt19937 &rng, unsigned &pick)
{
    pick = rng() % 8;
    switch (pick) {
    case 0: return Bits(float(int(rng() % 41) - 20));
    case 1: return Bits(float(int(rng() % 41) - 20) + 0.5f);
    case 2: return Bits(float(int32_t(rng() % 40001) - 20000) / 1000.0f);
    case 3: return 0x7fc00000u | (rng() & 0x803fffffu);
    case 4: return (rng() % 2 ? 0x80000000u : 0) | (0x4a800000u + rng() % 0x1800000u); // 2^22 .. 2^25
    case 5: return (rng() % 2 ? 0x80000000u : 0) | (rng() % 0x1000000u);              // denormal or tiny
    default: return Bits(float(rng() % 5001) / 1000.0f);
    }
}
DIFF_TEST(LocoSet_FindPose, 0xa0d730)
{
    using Fn = int32_t(__fastcall *)(void *, void *, int32_t, uint32_t, uint32_t, float *, uint8_t *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa0d730), reinterpret_cast<Fn>(&cLocoSetAdapters::FindPose)};
    LocoScope scope;
    static const char *const names[] = {"found as it is", "found flipped", "flipped by the mirrored phase",
                                        "not found", "heading turned", "heading snapped", "phase whole",
                                        "phase NaN or huge", "fake face", "outs in a fake", "changed by a call",
                                        "x87 and SSE apart", "from inside", "heading NaN"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3200; ++seed) {
        std::mt19937 rng(seed);
        const FpMode mode = kModes[rng() % std::size(kModes)];
        const bool apart = rng() % 3 == 0;
        const uint32_t sseRc = apart ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc;
        SetCase c;
        DrawShape(rng, c);
        c.fakeFace = rng() % 5 == 0;
        c.faceCount = c.count ? c.count - rng() % 2 : 0;
        unsigned headingPick = 0, phasePick = 0;
        const uint32_t heading = DrawHeading(rng, headingPick), phase = DrawPhase(rng, phasePick);
        const int32_t kind = rng() % 3 ? 6 + int32_t(rng() % 2) : 100;
        const unsigned outs = rng() % 3;
        static const int32_t limits[] = {INT32_MIN, INT32_MAX, -2};
        const unsigned afterPick = rng() % 5;
        const int32_t after = afterPick < 3 ? -1 : afterPick == 3 ? int32_t(rng() % (c.count + 1))
                                                                  : limits[rng() % std::size(limits)];
        const unsigned mutateAt = c.count && rng() % 4 == 0 ? 1 + rng() % 12 : 0;
        int32_t result = 0;
        uint8_t flipped = 0;
        bool mirrored = false;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5), draw(seed);
            const double turn = ApproxTurn(AsFloat(heading)), fraction = ApproxFraction(AsFloat(phase));
            uint8_t *const obj = PlaceSet(side, fill, draw, c, [&] {
                // the tolerance itself (exact against a 0 fraction or turn), and near it
                static const double offsets[] = {0, 0.004, -0.004, 0.0099, -0.0099, 0.0101, -0.0101, 0.03, 0.2,
                                                 double(0.00999999978f), -double(0.00999999978f)};
                for (unsigned i = 0; i < kFakes; ++i) {
                    if (draw() % 3) SetKind(i, uint32_t(kind));
                    const unsigned p = draw() % 4; // slot 40: the fraction, its mirror (+-0.5), drawn
                    const double o40 = offsets[draw() % std::size(offsets)], o45 = offsets[draw() % std::size(offsets)];
                    double s40 = p == 0 ? fraction + o40 : p == 1 ? fraction + (draw() % 2 ? 0.5 : -0.5) + o40 : gLcSt[i][0];
                    const unsigned q = draw() % 4; // slot 45: the turn, minus the turn, drawn
                    double s45 = q < 2 ? turn + o45 : q == 2 ? -turn + o45 : gLcSt[i][2];
                    s40 = double(float(s40)), s45 = double(float(s45));
                    gLcSt[i][0] = s40, gLcSt[i][2] = s45;
                }
            });
            float *const snapped = reinterpret_cast<float *>(OutWord(outs == 1, 3));
            uint8_t *const flip = outs == 2 ? gArea + 0x61 + fill() % 3 : OutWord(outs == 1, 4) + fill() % 4;
            if (mutateAt)
                ArmMutate(mutateAt, static_cast<uint8_t *>(Ptr(Word(obj + 0x10) + 8 * (fill() % c.count))),
                          P(&gFakes[fill() % 10]));
            gProbe[0] = snapped, gProbe[1] = flip - (P(flip) & 3);
            Blob &b = out[side];
            {
                difftest::X87Precision precision(mode.pc);
                Rounding rounding(mode.rc, sseRc);
                Ended(b, [&] { result = fns[side](obj + 0x34, nullptr, kind, heading, phase, snapped, flip, after); });
            }
            gProbe[0] = gProbe[1] = nullptr;
            gMutate = nullptr;
            flipped = *flip;
            mirrored = false;
            if (result >= 0 && flipped == 1 && (kind == 6 || kind == 7)) {
                const Fake *const f = static_cast<const Fake *>(Ptr(SetCycle(uint32_t(result))));
                mirrored = std::fabs(std::fabs(gLcSt[f - gFakes][0] - fraction) - 0.5) < 0.02 &&
                           std::fabs(gLcSt[f - gFakes][0] - fraction) > 0.3;
            }
            b.push_back(uint32_t(result));
            DumpSet(b, obj);
            DumpArea(b, 0, 0x400);
            Events(b);
            EndSide(b);
        }
        if (result == -1) paths.Hit(3);
        else paths.Hit(flipped == 1 ? 1 : 0);
        if (mirrored) paths.Hit(2);
        const float h = AsFloat(heading);
        if (h == h && (h < -3.14159274f || h > 2.98451304f)) paths.Hit(4);
        if (h == h && std::fabs(ApproxTurn(h)) > 0) paths.Hit(5);
        if (h != h) paths.Hit(13);
        if (phasePick == 0) paths.Hit(6);
        if (phasePick == 3 || phasePick == 4) paths.Hit(7);
        if (c.fakeFace) paths.Hit(8);
        if (outs == 1) paths.Hit(9);
        if (mutateAt) paths.Hit(10);
        if (apart) paths.Hit(11);
        if (after >= 0) paths.Hit(12);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set find pose", seed)) return;
    }
    paths.Check(ctx, "loco set find pose");
}

} // namespace
