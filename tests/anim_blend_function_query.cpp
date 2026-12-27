// Differential tests for nGZSceneDBAnim::cBlendFunction2's queries (lane 261119b, row AN-3e): face slots 11..26, 28
// and 29, under x87 precisions 24 and 53 bits and the four rounding modes (the SSE unit's set alike, or apart).
// Fixture: tests/anim_blend_function_fixture.h. Every piece is a logging fake answering doubles; the face's own slots
// (14, 15, 10, 27, 30) are logging pass-throughs; a count may lie (2^31 or more, stopped by a throw where the loop
// would not end; or smaller than the list); a fake call may change the pieces, the list or the start.
#include "anim_blend_function_fixture.h"

namespace {

using namespace bffx;

// A case: the list (a built curve's modes or drawn ones, plain durations or drawn answers), the start, the count's
// lie, the throw, the changes; then the slot's own arguments.
struct Draw {
    unsigned count = 0, room = 0, list[16] = {}, odds = 0;
    uint32_t start = 0, told = 0, throwAt = 0;
    bool lie = false, curve = false, plainD = false;
    uint32_t mode[16] = {};
    double d[16] = {};
    uint32_t arg[3] = {};
    uint32_t sum = 0; // the plain durations' sum (bits), for drawing times
};
// A plain duration: mostly positive, sometimes 0, negative, NaN or the sentinel.
uint32_t DrawD(std::mt19937 &rng)
{
    switch (rng() % 12) {
    case 0: return Sign(rng);
    case 1: return Bits(-float(1 + rng() % 50) / 10.0f);
    case 2: return 0x7fc00000u | (rng() & 0x3fffffu) | Sign(rng);
    case 3: return kSentinel;
    case 4: return FullBits(rng) & 0x7fffffffu;
    default: return Bits(0.05f + float(rng() % 400) / 100.0f);
    }
}
void DrawCase(std::mt19937 &rng, Draw &c, bool stops)
{
    c.count = rng() % 5 == 0 ? 6 + rng() % 10 : DrawCount(rng);
    c.room = rng() % 2;
    c.curve = rng() % 2;
    if (c.curve) {
        static const uint32_t shape[] = {0, 3, 1, 3, 2};
        const unsigned first = rng() % kListPieces;
        for (unsigned i = 0; i < c.count; ++i) {
            c.list[i] = (first + i) % kListPieces;
            uint32_t m = i < 5 ? shape[i] : rng() % 6;
            if ((i == 1 || i == 3) && rng() % 3 == 0) m = i == 1 ? 5 : 4;
            if (rng() % 6 == 0) m = DrawMode(rng);
            c.mode[i] = m;
        }
        if (c.count >= 3 && rng() % 3 == 0) // the overlaps or the hold dropped
            for (unsigned i = 1; i + 1 < c.count; ++i)
                if (rng() % 2) c.mode[i] = c.mode[i + 1];
        if (const unsigned k = rng() % 7; k < 3) c.mode[0] = k == 0 ? 2 : k == 1 ? 4 : 5; // found first
    } else DrawList(rng, c.list, c.count);
    c.plainD = rng() % 3 != 0;
    float sum = 0;
    for (unsigned i = 0; i < c.count; ++i) {
        const uint32_t d = DrawD(rng);
        c.d[i] = double(Float(d));
        if (Float(d) > 0 && d != kSentinel) sum += Float(d);
    }
    c.sum = Bits(sum);
    c.start = rng() % 4 ? (rng() % 2 ? Bits(0.0f) : PlainBits(rng)) : EdgeBits(rng);
    c.lie = rng() % 7 == 0;
    c.told = rng() % 3 ? 0x80000000u + (rng() % 2 ? rng() % 4 : rng() % 0x7fffffffu)
                       : c.count ? rng() % c.count : 0;
    if (!c.lie) c.told = c.count;
    c.throwAt = c.lie && c.told >= 0x80000000u && !stops ? 30 + rng() % 50 : rng() % 8 ? 0 : 1 + rng() % 12;
    c.odds = rng() % 5 ? 0 : 4;
}
// A time against the case's durations: 0, inside, at a boundary, before the start, past the end, an edge value.
uint32_t DrawTime(std::mt19937 &rng, const Draw &c)
{
    const float start = Float(c.start), sum = Float(c.sum);
    switch (rng() % 9) {
    case 0: return c.start;
    case 1: return EdgeBits(rng);
    case 2: return Bits(start - float(rng() % 100) / 10.0f);
    case 3: return Bits(start + sum + float(rng() % 100) / 10.0f);
    case 4: { // a boundary
        float at = start;
        for (unsigned i = 0, n = c.count ? rng() % c.count : 0; i < n; ++i) at += float(c.d[i]);
        return Bits(at);
    }
    case 5: return Sign(rng);
    default: return Bits(start + sum * float(rng() % 1000) / 1000.0f);
    }
}
void Lay(const Draw &c, std::mt19937 &fill, int side, uint32_t seed)
{
    StartCase(side, seed, c.odds);
    FillObjects(fill);
    FillArea(fill);
    LayPieces(fill);
    for (unsigned i = 0; i < c.count; ++i) {
        if (c.curve) gPieces[c.list[i]].mode = c.mode[i];
        if (c.plainD) gPieces[c.list[i]].rd = c.d[i];
    }
    LayFunction(fill, c.list, c.count, c.room, c.start);
    gLie = c.lie, gCountLie = c.told, gThrowAt = c.throwAt;
}
bool Wide(double v) { return v == v && double(float(v)) != v; }
// The first listed piece with `mode` (the count as laid), or -1.
int First(const Draw &c, uint32_t mode)
{
    for (unsigned i = 0; i < c.count; ++i)
        if ((c.curve ? c.mode[i] : 0xffffffffu) == mode) return int(i);
    return -1;
}

// Runs `seeds` cases per floating-point mode (8 modes): `args` draws the slot's arguments into c.arg, `call` runs the
// slot (pushing its result), `hit` marks the paths. The common paths: an empty list, a lie of 2^31 or more, a smaller
// lie, a throw, changes by calls.
constexpr unsigned kCommon = 5;
template <size_t N, class Args, class Call, class Hit>
void Run(difftest::Context &ctx, const char *what, const char *const (&own)[N], uint32_t seeds, bool stops, Args args,
         Call call, Hit hit)
{
    FunctionScope scope;
    static const char *names[N + kCommon];
    const char *const common[kCommon] = {"empty list", "count 2^31 or more", "count smaller", "a call throws",
                                         "changed by a call"};
    for (size_t i = 0; i < kCommon; ++i) names[i] = common[i];
    for (size_t i = 0; i < N; ++i) names[kCommon + i] = own[i];
    Paths<N + kCommon> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc, mode.pc == difftest::X87Pc::Bits53 ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
        for (uint32_t seed = 0; seed < seeds; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            Draw c;
            DrawCase(rng, c, stops);
            args(rng, c);
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 11);
                Lay(c, fill, side, seed);
                Blob &b = out[side];
                // The slot's answer goes to a blob reserved before the call (no allocation while the allocators are
                // armed: a block of the case is freed at the side's end).
                Blob answer;
                answer.reserve(8);
                Ended(b, [&] { call(answer, c); });
                b.insert(b.end(), answer.begin(), answer.end());
                b.push_back(AreaWord(0));
                DumpAll(b);
            }
            if (!c.count && !c.lie) paths.Hit(0);
            if (c.lie) paths.Hit(c.told >= 0x80000000u ? 1 : 2);
            if (c.throwAt) paths.Hit(3);
            if (c.odds && c.count > 1) paths.Hit(4);
            hit(paths, c, kCommon);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
    }
    paths.Check(ctx, what);
}
void Double(Blob &b, double r) { b.push_back(Hi(r)), b.push_back(Lo(r)); }
using NoArgFn = double(__fastcall *)(void *, void *);
auto NoArgs = [](std::mt19937 &, Draw &) {};
auto CallFloat(unsigned slot)
{
    return [slot](Blob &b, const Draw &) { Double(b, FnSlot<NoArgFn>(slot)(Face(), nullptr)); };
}

// ---- FadeIn (15), FadeOut (16), FadeInEnd (12): a leading fade in / the first fade out, an overlap beside it ----
DIFF_TEST(BlendFunction_FadeIn, 0xa1e450)
{
    static const char *const names[] = {"no leading fade in", "fade in alone", "overlap after", "other after",
                                        "drawn answers"};
    Run(ctx, "function fade in", names, 220, true, NoArgs, CallFloat(15), [](auto &p, const Draw &c, unsigned k) {
        if (c.count && c.curve) {
            if (c.mode[0] != 0) p.Hit(k + 0);
            else if (c.count == 1) p.Hit(k + 1);
            else p.Hit(c.mode[1] == 3 ? k + 2 : k + 3);
        }
        if (!c.plainD && c.count > 1) p.Hit(k + 4);
    });
}
DIFF_TEST(BlendFunction_FadeOut, 0xa1e580)
{
    static const char *const names[] = {"no fade out", "fade out first", "overlap before", "other before",
                                        "drawn answers"};
    Run(ctx, "function fade out", names, 150, false, NoArgs, CallFloat(16), [](auto &p, const Draw &c, unsigned k) {
        if (c.curve && c.count) {
            const int i = First(c, 2);
            p.Hit(i < 0 ? k + 0 : i == 0 ? k + 1 : c.mode[i - 1] == 3 ? k + 2 : k + 3);
        }
        if (!c.plainD && c.count > 1) p.Hit(k + 4);
    });
}
DIFF_TEST(BlendFunction_FadeInEnd, 0xa1e4f0)
{
    static const char *const names[] = {"with a fade in", "start an edge value"};
    Run(ctx, "function fade in end", names, 100, true, NoArgs, CallFloat(12), [](auto &p, const Draw &c, unsigned k) {
        if (c.curve && c.count && c.mode[0] == 0) p.Hit(k + 0);
        if ((c.start & 0x7f800000u) == 0x7f800000u || (c.start && !(c.start & 0x7f800000u))) p.Hit(k + 1);
    });
}

// ---- FadeOutStart (13), Length (14), End (11): sums of the durations ----
DIFF_TEST(BlendFunction_FadeOutStart, 0xa1e630)
{
    static const char *const names[] = {"no fade out", "fade out first", "overlap before", "other before"};
    Run(ctx, "function fade out start", names, 150, false, NoArgs, CallFloat(13), [](auto &p, const Draw &c, unsigned k) {
        if (c.curve && c.count) {
            const int i = First(c, 2);
            p.Hit(i < 0 ? k + 0 : i == 0 ? k + 1 : c.mode[i - 1] == 3 ? k + 2 : k + 3);
        }
    });
}
bool HasSentinel(const Draw &c)
{
    for (unsigned i = 0; i < c.count; ++i)
        if (c.plainD && Bits(float(c.d[i])) == kSentinel) return true;
    return false;
}
bool HasNaN(const Draw &c)
{
    for (unsigned i = 0; i < c.count; ++i)
        if (c.plainD && c.d[i] != c.d[i]) return true;
    return false;
}
DIFF_TEST(BlendFunction_Length, 0xa1e710)
{
    static const char *const names[] = {"a sentinel", "a NaN", "plain sum", "drawn answers"};
    Run(ctx, "function length", names, 150, false, NoArgs, CallFloat(14), [](auto &p, const Draw &c, unsigned k) {
        if (HasSentinel(c)) p.Hit(k + 0);
        if (HasNaN(c)) p.Hit(k + 1);
        if (c.plainD && c.count && !HasSentinel(c)) p.Hit(k + 2);
        if (!c.plainD && c.count) p.Hit(k + 3);
    });
}
DIFF_TEST(BlendFunction_End, 0xa1e7a0)
{
    static const char *const names[] = {"a sentinel", "plain sum", "drawn answers"};
    Run(ctx, "function end", names, 150, false, NoArgs, CallFloat(11), [](auto &p, const Draw &c, unsigned k) {
        if (HasSentinel(c)) p.Hit(k + 0);
        if (c.plainD && c.count && !HasSentinel(c)) p.Hit(k + 1);
        if (!c.plainD && c.count) p.Hit(k + 2);
    });
}

// ---- Mode4Duration (17), Mode5Duration (18), Mode5Start (23), FirstStart (20), LastEnd (22), Peak (21) ----
void TestFirstWith(difftest::Context &ctx, const char *what, unsigned slot, uint32_t mode)
{
    static const char *const names[] = {"found", "not found", "found first", "drawn answers"};
    Run(ctx, what, names, 120, false, NoArgs, CallFloat(slot), [mode](auto &p, const Draw &c, unsigned k) {
        if (c.curve && c.count) {
            const int i = First(c, mode);
            p.Hit(i < 0 ? k + 1 : k + 0);
            if (i == 0) p.Hit(k + 2);
        }
        if (!c.plainD && c.count) p.Hit(k + 3);
    });
}
DIFF_TEST(BlendFunction_Mode4Duration, 0xa1f1f0) { TestFirstWith(ctx, "function mode 4 duration", 17, 4); }
DIFF_TEST(BlendFunction_Mode5Duration, 0xa1f2b0) { TestFirstWith(ctx, "function mode 5 duration", 18, 5); }
DIFF_TEST(BlendFunction_Mode5Start, 0xa1f310) { TestFirstWith(ctx, "function mode 5 start", 23, 5); }
DIFF_TEST(BlendFunction_FirstStart, 0xa1f600)
{
    static const char *const names[] = {"pieces"};
    Run(ctx, "function first start", names, 120, true, NoArgs, CallFloat(20),
        [](auto &p, const Draw &c, unsigned k) { if (c.count) p.Hit(k); });
}
DIFF_TEST(BlendFunction_LastEnd, 0xa1e800)
{
    static const char *const names[] = {"pieces"};
    Run(ctx, "function last end", names, 120, true, NoArgs, CallFloat(22),
        [](auto &p, const Draw &c, unsigned k) { if (c.count) p.Hit(k); });
}
DIFF_TEST(BlendFunction_Peak, 0xa1f650)
{
    static const char *const names[] = {"a curve", "drawn modes", "one piece"};
    Run(ctx, "function peak", names, 120, false, NoArgs, CallFloat(21), [](auto &p, const Draw &c, unsigned k) {
        if (c.count) p.Hit(c.curve ? k : k + 1);
        if (c.count == 1) p.Hit(k + 2);
    });
}

// ---- FindMode (26), IndexOf (29): the list read directly (signed counts) ----
DIFF_TEST(BlendFunction_FindMode, 0xa1e520)
{
    static const char *const names[] = {"found", "not found", "another word"};
    Run(ctx, "function find mode", names, 600, true,
        [](std::mt19937 &rng, Draw &c) { c.arg[0] = rng() % 6 ? rng() % 6 : rng(); },
        [](Blob &b, const Draw &c) {
            b.push_back(Rec(P(FnSlot<void *(__fastcall *)(void *, void *, uint32_t)>(26)(Face(), nullptr, c.arg[0]))));
        },
        [](auto &p, const Draw &c, unsigned k) {
            if (c.curve && c.count) p.Hit(First(c, c.arg[0]) >= 0 ? k : k + 1);
            if (c.arg[0] > 5) p.Hit(k + 2);
        });
}
DIFF_TEST(BlendFunction_IndexOf, 0xa1e920)
{
    static const char *const names[] = {"listed", "not listed", "null"};
    Run(ctx, "function index of", names, 100, true,
        [](std::mt19937 &rng, Draw &c) {
            const unsigned k = rng() % 4;
            c.arg[0] = k == 0 ? 0 : k == 1 || !c.count ? P(&gPieces[kListPieces + rng() % 8])
                                                       : P(&gPieces[c.list[rng() % c.count]]);
        },
        [](Blob &b, const Draw &c) {
            b.push_back(FnSlot<uint32_t(__fastcall *)(void *, void *, void *)>(29)(Face(), nullptr, Ptr(c.arg[0])));
        },
        [](auto &p, const Draw &c, unsigned k) {
            if (!c.arg[0]) p.Hit(k + 2);
            else p.Hit(PieceIndex(Ptr(c.arg[0])) < kListPieces ? k : k + 1);
        });
}

// ---- IndexAt (28): a time walked through the durations from a start index (signed; negative or past the count) ----
DIFF_TEST(BlendFunction_IndexAt, 0xa1e8b0)
{
    static const char *const names[] = {"from 0", "from inside", "from past the count", "from below 0", "time NaN",
                                        "time at or below 0"};
    Run(ctx, "function index at", names, 150, true,
        [](std::mt19937 &rng, Draw &c) {
            c.arg[0] = rng() % 3 ? DrawTime(rng, c) : Bits(float(rng() % 100) / 10.0f);
            const unsigned k = rng() % 6;
            c.arg[1] = k < 3 ? 0 : k == 3 ? (c.count ? rng() % c.count : 0) : k == 4 ? c.count + rng() % 3
                                                                            : uint32_t(-1 - int32_t(rng() % 3));
        },
        [](Blob &b, const Draw &c) {
            b.push_back(FnSlot<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t)>(28)(Face(), nullptr, c.arg[0],
                                                                                               c.arg[1]));
        },
        [](auto &p, const Draw &c, unsigned k) {
            const int32_t s = int32_t(c.arg[1]);
            p.Hit(s < 0 ? k + 3 : s >= int32_t(c.count) ? k + 2 : s == 0 ? k : k + 1);
            if (IsNaN(c.arg[0])) p.Hit(k + 4);
            if (!(Float(c.arg[0]) > 0)) p.Hit(k + 5);
        });
}

// ---- Evaluate (19) ----
// The original side enters through the image's face slot 19, the vtordisp thunk 0xa1f8e3 (sub ecx,[ecx-4]; jmp
// 0xa1f8f0), so every case runs it; ours is our compiler's thunk, which the hooked constructor 0xa1e270 puts on every
// object (stood in here by Our<>, the same this - [this - 4]).
DIFF_TEST(BlendFunction_Evaluate, 0xa1f8f0)
{
    static const char *const names[] = {"inside", "past every piece", "before the start", "time NaN", "one piece"};
    Run(ctx, "function evaluate", names, 150, false,
        [](std::mt19937 &rng, Draw &c) { c.arg[0] = DrawTime(rng, c); },
        [](Blob &b, const Draw &c) { Double(b, FnSlot<EvaluateFn>(19)(Face(), nullptr, c.arg[0])); },
        [](auto &p, const Draw &c, unsigned k) {
            const float local = Float(c.arg[0]) - Float(c.start);
            if (c.count && c.plainD) {
                if (local < 0) p.Hit(k + 2);
                else p.Hit(local < Float(c.sum) ? k : k + 1);
            }
            if (IsNaN(c.arg[0])) p.Hit(k + 3);
            if (c.count == 1) p.Hit(k + 4);
        });
}

// ---- Integral (24): from / to against the start and the length ----
DIFF_TEST(BlendFunction_Integral, 0xa1eee0)
{
    static const char *const names[] = {"reversed or equal", "inside", "across the start", "past the end",
                                        "a NaN end", "drawn answers"};
    Run(ctx, "function integral", names, 150, false,
        [](std::mt19937 &rng, Draw &c) {
            c.arg[0] = DrawTime(rng, c), c.arg[1] = rng() % 8 ? DrawTime(rng, c) : c.arg[0];
            if (Float(c.arg[0]) > Float(c.arg[1]) && rng() % 3) std::swap(c.arg[0], c.arg[1]);
        },
        [](Blob &b, const Draw &c) { Double(b, FnSlot<IntegralFn>(24)(Face(), nullptr, c.arg[0], c.arg[1])); },
        [](auto &p, const Draw &c, unsigned k) {
            const float from = Float(c.arg[0]), to = Float(c.arg[1]), start = Float(c.start);
            if (from >= to) p.Hit(k);
            else if (c.count && c.plainD) {
                if (from < start) p.Hit(k + 2);
                else if (to > start + Float(c.sum)) p.Hit(k + 3);
                else p.Hit(k + 1);
            }
            if (IsNaN(c.arg[0]) || IsNaN(c.arg[1])) p.Hit(k + 4);
            if (!c.plainD && c.count && from < to) p.Hit(k + 5);
        });
}

uint32_t gSolved = 0; // the last side's answer (ours), for the paths
// ---- Solve (25): from t, the amount used up through the pieces' Solve (their answers and the time they write) ----
DIFF_TEST(BlendFunction_Solve, 0xa1f710)
{
    static const char *const names[] = {"amount at most 1e-6", "amount NaN", "t past the end", "solved inside",
                                        "used up (within 0.01)", "not used up", "t past every piece",
                                        "answers at the 0.01 bounds"};
    Run(ctx, "function solve", names, 220, false,
        [](std::mt19937 &rng, Draw &c) {
            c.arg[0] = DrawTime(rng, c);
            const unsigned k = rng() % 8;
            c.arg[1] = k == 0 ? Bits(1e-6f) : k == 1 ? (rng() % 2 ? Sign(rng) : Bits(5e-7f)) : k == 2 ? EdgeBits(rng)
                                                                                                      : PlainBits(rng);
            // Sometimes every piece's Solve answers at the 0.01 bounds (either sign, or the float just past them): the
            // used-up test compares in double, where no float is exactly 0.01.
            static const float kBounds[4] = {0.01f, -0.01f, std::nextafter(0.01f, 1.0f), std::nextafter(-0.01f, -1.0f)};
            c.arg[2] = rng() % 4 ? 0 : Bits(kBounds[rng() % 4]);
        },
        [](Blob &b, const Draw &c) {
            if (c.arg[2])
                for (Piece &p : gPieces) p.rSolve = double(Float(c.arg[2]));
            const uint32_t r = FnSlot<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, float *)>(25)(
                Face(), nullptr, c.arg[0], c.arg[1], reinterpret_cast<float *>(gArea));
            b.push_back(gSolved = r & 0xff);
        },
        [](auto &p, const Draw &c, unsigned k) {
            const float amount = Float(c.arg[1]), local = Float(c.arg[0]) - Float(c.start);
            if (!(amount > 1e-6f)) p.Hit(IsNaN(c.arg[1]) ? k + 1 : k);
            if (c.count && c.plainD && amount > 1e-6f) {
                if (!(local < Float(c.sum))) p.Hit(k + 2);
                else p.Hit(k + 3);
            }
            if (c.count && amount > 1e-6f) p.Hit(gSolved ? k + 4 : k + 5);
            if (c.count && c.plainD && local > Float(c.sum) && amount > 1e-6f) p.Hit(k + 6);
            if (c.arg[2] && c.count && amount > 1e-6f) p.Hit(k + 7);
        });
}

} // namespace
