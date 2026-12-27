// Differential tests for nGZSceneDBAnim::cBlendInterval's float slots (lane 261119a, row AN-3e): Evaluate, Integral and
// Solve (face slots 10, 11, 12), under x87 precisions 24 and 53 bits and the four rounding modes (the SSE unit's set
// alike). Fixture: tests/anim_blend_fixture.h. Solve's call of its own slot 11 goes to the real Integral (the image's
// on the original side, ours on ours), to a logging fake (which may change A, B and D), or through a moved vbtable to
// the decoy interval's face.
#include "anim_blend_fixture.h"

#include <cmath>

namespace {

using namespace blfx;

// A duration: mostly positive, sometimes 0, negative or an edge value.
uint32_t DrawDuration(std::mt19937 &rng)
{
    switch (rng() % 8) {
    case 0: return Bits(1.0f);
    case 1: return EdgeBits(rng);
    case 2: return FullBits(rng) & 0x7fffffffu;
    case 3: return rng() % 2 ? Sign(rng) : Bits(-float(1 + rng() % 100) / 10.0f);
    default: return Bits(0.01f + float(rng() % 1000) / 100.0f);
    }
}
// A time relative to the duration `d`: a zero, D itself, inside, before 0, past D, or an edge value.
uint32_t DrawTime(std::mt19937 &rng, uint32_t d)
{
    const float df = Float(d);
    switch (rng() % 9) {
    case 0: return Sign(rng);
    case 1: return d;
    case 2: return EdgeBits(rng);
    case 3: return Bits(-float(rng() % 1000) / 100.0f);
    case 4: return Bits(df * (1.0f + float(rng() % 1000) / 1000.0f));
    case 5: return Bits(Float(FullBits(rng) & 0x7fffffffu) * df / 16.0f);
    default: return Bits(df * float(rng() % 1000) / 1000.0f);
    }
}

float MaxH(float a, float b) { return a > b ? a : b; }
float MinH(float a, float b) { return a < b ? a : b; }
// The integral as the tests classify paths by (plain C++: only which branch is taken matters).
float HostIntegral(float a, float b, float d, float from, float to)
{
    const float u = MinH(d, MaxH(0.0f, to)), l = MinH(d, MaxH(0.0f, from));
    if (!(u > l)) return 0.0f;
    return (b - a) * 0.5f * (l + u) / d * (u - l) + (u - l) * a;
}

// ---- Evaluate (slot 10) ----
DIFF_TEST(BlendInterval_Evaluate, 0xa1fed0)
{
    BlendScope scope;
    static const char *const names[] = {"t at or before 0", "t NaN", "t at or past D", "ramp", "D not positive",
                                        "a NaN on the ramp", "a signalling NaN returned", "vtordisp moved",
                                        "D NaN"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc, mode.pc == difftest::X87Pc::Bits53 ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
        for (uint32_t seed = 0; seed < 400; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const uint32_t d = DrawDuration(rng), t = DrawTime(rng, d);
            uint32_t a = DrawBits(rng), b = DrawBits(rng);
            if (rng() % 8 == 0) (rng() % 2 ? a : b) = 0x7f800001u | (rng() & 0x3ffffeu) | Sign(rng); // signalling
            const int32_t fd = rng() % 8 ? 0 : 4 * int32_t(rng() % 6) - 8; // the moved A, B and D below +0x24
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartSide();
                Tables(side);
                std::mt19937 fill(seed * 7 + 3);
                FillObjects(fill);
                LayInterval(Obj(), fill, nullptr, 0, fd, a, b, d);
                Put(Obj() - fd + 0x10, a), Put(Obj() - fd + 0x14, b), Put(Obj() - fd + 0x18, d);
                NoteLaid(Obj() - fd + 0x10, 12);
                const double r = FaceSlot<EvaluateFn>(10)(FaceOf(Obj()), nullptr, t);
                out[side].push_back(Hi(r)), out[side].push_back(Lo(r));
                DumpObjects(out[side]);
            }
            const float tf = Float(t), df = Float(d);
            const bool returnsA = 0.0f >= tf, nanT = IsNaN(t), returnsB = !returnsA && !(df > tf);
            paths.Hit(returnsA ? 0 : nanT ? 1 : returnsB ? 2 : 3);
            if (!(df > 0.0f)) paths.Hit(4);
            if (!returnsA && !returnsB && (IsNaN(a) || IsNaN(b))) paths.Hit(5);
            const uint32_t returned = returnsA ? a : returnsB ? b : 0;
            if (IsNaN(returned) && !(returned & 0x00400000u)) paths.Hit(6);
            if (fd) paths.Hit(7);
            if (IsNaN(d)) paths.Hit(8);
            if (!svcfx::Same(ctx, out[0], out[1], "interval evaluate", seed)) return;
        }
    }
    paths.Check(ctx, "interval evaluate");
}

// ---- Integral (slot 11) ----
DIFF_TEST(BlendInterval_Integral, 0xa1fbc0)
{
    BlendScope scope;
    static const char *const names[] = {"empty", "reversed", "equal ends", "from below 0", "to past D", "inside",
                                        "a NaN end", "A or B NaN", "D not positive", "vtordisp moved", "nonzero"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc, mode.pc == difftest::X87Pc::Bits53 ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
        for (uint32_t seed = 0; seed < 400; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const uint32_t d = DrawDuration(rng), a = DrawBits(rng), b = DrawBits(rng);
            uint32_t from = DrawTime(rng, d), to = DrawTime(rng, d);
            if (rng() % 8 == 0) to = from;
            if (Float(from) > Float(to) && rng() % 2) std::swap(from, to);
            const int32_t fd = rng() % 8 ? 0 : 4 * int32_t(rng() % 6) - 8; // the moved A, B and D below +0x24
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartSide();
                Tables(side);
                std::mt19937 fill(seed * 7 + 3);
                FillObjects(fill);
                LayInterval(Obj(), fill, nullptr, 0, fd, a, b, d);
                Put(Obj() - fd + 0x10, a), Put(Obj() - fd + 0x14, b), Put(Obj() - fd + 0x18, d);
                NoteLaid(Obj() - fd + 0x10, 12);
                const double r = FaceSlot<IntegralFn>(11)(FaceOf(Obj()), nullptr, from, to);
                out[side].push_back(Hi(r)), out[side].push_back(Lo(r));
                DumpObjects(out[side]);
            }
            const float ff = Float(from), tf = Float(to), df = Float(d);
            const float u = MinH(df, MaxH(0.0f, tf)), l = MinH(df, MaxH(0.0f, ff));
            const bool empty = !(u > l);
            if (empty) paths.Hit(0);
            if (ff > tf) paths.Hit(1);
            if (from == to) paths.Hit(2);
            if (!empty && ff < 0.0f) paths.Hit(3);
            if (!empty && tf > df) paths.Hit(4);
            if (!empty && ff >= 0.0f && tf <= df) paths.Hit(5);
            if (IsNaN(from) || IsNaN(to)) paths.Hit(6);
            if (!empty && (IsNaN(a) || IsNaN(b))) paths.Hit(7);
            if (!(df > 0.0f)) paths.Hit(8);
            if (fd) paths.Hit(9);
            if (!empty && HostIntegral(Float(a), Float(b), df, ff, tf) != 0.0f) paths.Hit(10);
            if (!svcfx::Same(ctx, out[0], out[1], "interval integral", seed)) return;
        }
    }
    paths.Check(ctx, "interval integral");
}

// ---- Solve (slot 12) ----
// The fake slot 11: logs its receiver and arguments, may change the interval's A, B and D, answers gIntegral.
uint32_t gIntegral = 0, gNewA = 0, gNewB = 0, gNewD = 0;
bool gChange = false;
float __fastcall FakeIntegral(void *self, void *, uint32_t from, uint32_t to)
{
    Ev(0x1f11), Ev(Rec(P(self))), Ev(from), Ev(to);
    if (gChange) Put(Obj() + 0x10, gNewA), Put(Obj() + 0x14, gNewB), Put(Obj() + 0x18, gNewD);
    return std::bit_cast<float>(gIntegral);
}

enum : unsigned { kRealSlot, kFakeSlot, kDecoySlot };

DIFF_TEST(BlendInterval_Solve, 0xa1fd00)
{
    BlendScope scope;
    static const char *const names[] = {"from at or past D", "from NaN", "the rest past D", "the rest infinite or NaN",
                                        "flat", "the root", "the other root", "discriminant negative",
                                        "slot 11 a fake", "slot 11 the decoy's", "fields changed by slot 11",
                                        "amount NaN", "D not positive", "amount exactly the integral"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        // At 53 bits MXCSR rounds another way than the x87: the rest past D is the x87's alone.
        Rounding rounding(mode.rc, mode.pc == difftest::X87Pc::Bits53 ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
        for (uint32_t seed = 0; seed < 700; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const uint32_t d = DrawDuration(rng), a = DrawBits(rng);
            uint32_t b = DrawBits(rng);
            switch (rng() % 6) {
            case 0: b = a; break;
            case 1: b = Bits(Float(a) + float(rng() % 9) * 1e-6f * (rng() % 2 ? 1.0f : -1.0f)); break;
            default: break;
            }
            const uint32_t from = rng() % 4 ? DrawTime(rng, d) & (rng() % 2 ? 0x7fffffffu : ~0u) : DrawTime(rng, d);
            const unsigned slot = rng() % 10 < 6 ? kRealSlot : rng() % 5 < 3 ? kFakeSlot : kDecoySlot;
            const uint32_t da = DrawBits(rng), db = DrawBits(rng), dd = DrawDuration(rng);
            // The integral from max(0, from) to D the slot answers (the decoy's for the decoy).
            const float ff = Float(from), df = Float(d);
            const float whole = slot == kDecoySlot ? HostIntegral(Float(da), Float(db), Float(dd), ff, df)
                                                   : HostIntegral(Float(a), Float(b), df, ff, df);
            const uint32_t fakeRet = rng() % 6 ? Bits(whole * float(rng() % 1500) / 1000.0f) : DrawBits(rng, 2);
            const float integral = slot == kFakeSlot ? Float(fakeRet) : whole;
            uint32_t amount;
            switch (rng() % 8) {
            case 0: amount = Bits(integral); break;
            case 1: amount = EdgeBits(rng); break;
            case 2: amount = DrawBits(rng); break;
            default: amount = Bits(integral * float(rng() % 1500) / 1000.0f); break;
            }
            const bool change = slot == kFakeSlot && rng() % 3 == 0;
            const uint32_t na = rng() % 2 ? a : DrawBits(rng), nb = rng() % 2 ? b : DrawBits(rng),
                           nd = rng() % 2 ? d : DrawDuration(rng);
            const uint32_t atWord = rng();
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                StartSide();
                Tables(side);
                std::mt19937 fill(seed * 7 + 3);
                FillObjects(fill);
                Put(gArea, atWord);
                const int32_t *vbt = nullptr;
                if (slot == kDecoySlot) {
                    LayInterval(Decoy(), fill, nullptr, 0, 0, da, db, dd);
                    vbt = Vbt(0, 0, 0, Obj(), FaceOf(Decoy()));
                }
                if (slot == kFakeSlot) gVt[2][11] = reinterpret_cast<void *>(&FakeIntegral);
                gIntegral = fakeRet, gChange = change, gNewA = na, gNewB = nb, gNewD = nd;
                LayInterval(Obj(), fill, vbt, 0, 0, a, b, d);
                const double r = FaceSlot<SolveFn>(12)(FaceOf(Obj()), nullptr, from, amount,
                                                       reinterpret_cast<float *>(gArea));
                Blob &o = out[side];
                o.push_back(Hi(r)), o.push_back(Lo(r)), o.push_back(Word(gArea));
                DumpObjects(o);
                Events(o);
            }
            gChange = false;
            // The path (plain C++ over the same inputs).
            const float am = Float(amount);
            if (ff >= df) paths.Hit(0);
            else {
                if (IsNaN(from)) paths.Hit(1);
                const float fa = Float(change ? na : a), fb = Float(change ? nb : b), fdd = Float(change ? nd : d);
                if (am >= integral) {
                    paths.Hit(2);
                    if (!std::isfinite(double(am) - double(integral))) paths.Hit(3);
                    if (am == integral) paths.Hit(13);
                } else {
                    const float start = MaxH(0.0f, ff);
                    if (1e-5 > std::fabs(double(fa - fb))) paths.Hit(4);
                    else {
                        const double k = double((fb - fa) * 0.5f / fdd);
                        const float m = start * 0.5f * (fb - fa) / fdd + fa, c = m * -start - am;
                        const double disc = double(fa * fa) - double(c) * (k * 4.0);
                        if (disc < 0.0) paths.Hit(7);
                        const float s = float(std::sqrt(double(MaxH(0.0f, float(disc)))));
                        const float root = float(double(s - fa) / (k + k));
                        paths.Hit(start > root ? 6 : 5);
                    }
                }
                if (slot == kFakeSlot) paths.Hit(8);
                if (slot == kDecoySlot) paths.Hit(9);
                if (change) paths.Hit(10);
            }
            if (IsNaN(amount)) paths.Hit(11);
            if (!(df > 0.0f)) paths.Hit(12);
            if (!svcfx::Same(ctx, out[0], out[1], "interval solve", seed)) return;
        }
    }
    paths.Check(ctx, "interval solve");
}

} // namespace
