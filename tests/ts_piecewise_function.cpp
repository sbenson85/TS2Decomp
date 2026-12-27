// Differential tests for cTSPiecewiseFunction (src/ts/cTSPiecewiseFunction.{h,cpp}).
//
// Builds original objects with 0x54b890 (in image operator new memory) and ours with new cTSPiecewiseFunction(), then
// calls every slot through the object's own vtable (and direct non-virtual helpers for 0x47e070, 0x54b8e0, 0x54b990,
// 0x54be60, 0x54c2f0).
//
// Narrowings / notes:
// - RecomputeInvDx (0x54c2f0) and ParsePoints("") on an empty curve throw std::length_error in the original due to
//   unsigned comparison against (size - 1) (marked ORIGINAL-BUG in src/ts/cTSPiecewiseFunction.cpp); tests always
//   provide >= 1 point to RecomputeInvDx and ParsePoints.
// - Image sscanf (0x242ec5) is patched to std::sscanf during ParsePoints tests if it calls CRT locale imports.
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "game/vtable.h"
#include "ts/cTSPiecewiseFunction.h"
#include "vt_pairs.h"

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <limits>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace pwtest {

const void *OwnVTable()
{
    static const void *const table = [] {
        cTSPiecewiseFunction obj;
        const void *word = nullptr;
        std::memcpy(&word, &obj, sizeof(word));
        return word;
    }();
    return table;
}

const vtpair::Entry kPairs[] = {
    {"cTSPiecewiseFunction", cTSPiecewiseFunction::kVTable, &OwnVTable},
};
REGISTER_VT_PAIRS(kPairs);

using Point = cTSPiecewiseFunction::Point;

uint32_t Bits(float f)
{
    uint32_t b = 0;
    std::memcpy(&b, &f, 4);
    return b;
}

void *GameNew(difftest::Context &ctx, size_t n)
{
    return ctx.Original<void *(__cdecl *)(size_t)>(0x824632)(n);
}

cTSPiecewiseFunction *Build(difftest::Context &ctx, bool original)
{
    if (original) {
        void *mem = GameNew(ctx, sizeof(cTSPiecewiseFunction));
        std::memset(mem, 0xaa, sizeof(cTSPiecewiseFunction));
        return ctx.Original<cTSPiecewiseFunction *(__thiscall *)(void *)>(0x54b890)(mem);
    }
    return new cTSPiecewiseFunction();
}

void Destroy(void *obj, bool original)
{
    if (original) VirtualCall<void *(__thiscall *)(void *, uint32_t), 14>(obj, 1u);
    else delete static_cast<cTSPiecewiseFunction *>(obj);
}

void PushFloat(std::vector<uint32_t> &out, float f)
{
    if (std::isnan(f)) out.push_back(0x7fc00000u);
    else out.push_back(Bits(f));
}

void Digest(std::vector<uint32_t> &d, cTSPiecewiseFunction *fn, bool original)
{
    d.push_back(vtpair::IsTableOf(vtpair::WordAt(fn, 0), original ? vtpair::Side::Original : vtpair::Side::Ours,
                                  cTSPiecewiseFunction::kVTable)
                    ? 1u
                    : 0u);
    d.push_back(fn->mRefCount);
    d.push_back(uint32_t(fn->mMaxPoints));
    d.push_back(uint32_t(fn->mPoints.size()));
    d.push_back(uint32_t(fn->mPoints.capacity()));
    for (const Point &p : fn->mPoints) {
        PushFloat(d, p.x);
        PushFloat(d, p.y);
    }
    d.push_back(uint32_t(fn->mInvDx.size()));
    d.push_back(uint32_t(fn->mInvDx.capacity()));
    for (float s : fn->mInvDx) PushFloat(d, s);
}

bool Same(difftest::Context &ctx, const std::vector<uint32_t> &a, const std::vector<uint32_t> &b, const char *label,
          uint32_t seed)
{
    if (a == b) return true;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s seed %u mismatch at word %u (sizes %u/%u): orig=%08x ours=%08x", label, seed, unsigned(i),
             unsigned(a.size()), unsigned(b.size()), i < a.size() ? a[i] : 0u, i < b.size() ? b[i] : 0u);
    return false;
}

int __cdecl LibSscanf(const char *buf, const char *fmt, float *x, float *y)
{
    return std::sscanf(buf, fmt, x, y);
}

std::string FormatPoint(float x, float y)
{
    char buf[64];
    std::snprintf(buf, sizeof(buf), "(%.3f;%.3f)", x, y);
    return buf;
}

} // namespace pwtest

using namespace pwtest;

DIFF_TEST(PiecewiseFunction_LifecycleAndQI, 0x54c220)
{
    // Covers 0x54b890, 0x54b8e0, 0x47e350, 0x47e070, 0x54c220, 0x54c250.
    for (uint32_t seed = 1; seed <= 80; ++seed) {
        std::mt19937 rng(seed);
        const int32_t ptCount = (seed == 80) ? 520 : int32_t(rng() % 12);
        std::vector<Point> pts;
        for (int32_t i = 0; i < ptCount; ++i) {
            pts.push_back({float(i) * 1.5f - 4.0f, float(int32_t(rng() % 200) - 100) * 0.25f});
        }

        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            cTSPiecewiseFunction *fn = Build(ctx, original);
            for (const Point &p : pts) {
                Point copy = p;
                VirtualCall<void(__thiscall *)(void *, void *), 5>(fn, &copy);
            }
            for (uint32_t iid : {1u, cTSPiecewiseFunction::kIid, 0x7bcdf303u, 0u, rng()}) {
                void *out = reinterpret_cast<void *>(uintptr_t(0xdeadbeefu));
                const bool ok = VirtualCall<bool(__thiscall *)(void *, uint32_t, void **), 0>(fn, iid, &out);
                d.push_back(ok ? 1u : 0u);
                d.push_back(out == fn ? 0x1111u : (out == reinterpret_cast<void *>(uintptr_t(0xdeadbeefu)) ? 0x2222u : 0x3333u));
                d.push_back(fn->mRefCount);
            }
            // AddRef and ReleaseNoDelete (including 0, 1, 2, 0x80000000u edge values).
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 1>(fn));
            for (uint32_t startRef : {0u, 1u, 2u, 5u, 0x80000000u}) {
                fn->mRefCount = startRef;
                d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 15>(fn));
                d.push_back(fn->mRefCount);
            }
            fn->mRefCount = 3u;
            // Copy construct (0x47e070) — including >4 KB path at seed 80.
            cTSPiecewiseFunction *copy = nullptr;
            if (original) {
                void *mem = GameNew(ctx, sizeof(cTSPiecewiseFunction));
                copy = ctx.Original<cTSPiecewiseFunction *(__thiscall *)(void *, const void *)>(0x47e070)(mem, fn);
            } else {
                copy = new cTSPiecewiseFunction(*fn);
            }
            Digest(d, copy, original);
            // Non-deleting destructor call (flags = 0), then deleting free.
            if (original) {
                void *ret = VirtualCall<void *(__thiscall *)(void *, uint32_t), 14>(copy, 0u);
                d.push_back(ret == copy ? 1u : 0u);
                ctx.Original<void(__cdecl *)(void *, size_t)>(0x824624)(copy, sizeof(cTSPiecewiseFunction));
            } else {
                void *ret = cTSPiecewiseFunctionAdapters::DeletingDestructor(copy, nullptr, 0u);
                d.push_back(ret == copy ? 1u : 0u);
                ::operator delete(copy, sizeof(cTSPiecewiseFunction));
            }
            // Release down through deleting Release (slot 2), verifying free count matches.
            fn->mRefCount = 2u;
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 2>(fn));
            d.push_back(fn->mRefCount);
            {
                shape::DeleteRecorder deletes;
                deletes.Begin();
                const uint32_t finalRef = VirtualCall<uint32_t(__thiscall *)(void *), 2>(fn);
                deletes.End();
                d.push_back(finalRef);
                d.push_back(uint32_t(deletes.Count()));
                deletes.Release();
            }
            return d;
        };

        if (!Same(ctx, run(true), run(false), "LifecycleAndQI", seed)) break;
    }
}

DIFF_TEST(PiecewiseFunction_MutatorsAndQueries, 0x54bdb0)
{
    // Covers 0x54c260, 0x54c280, 0x54ba70, 0x54b990, 0x54c2f0, 0x54bd40, 0x54bdb0, 0x54be50, 0x54c1e0, 0x54bb50,
    // 0x54bba0, 0x54bcd0.
    for (uint32_t seed = 1; seed <= 300; ++seed) {
        std::mt19937 rng(seed);
        const int32_t capChoices[] = {-1, 0, 1, 2, 3, 5, 16};
        const int32_t cap = capChoices[rng() % 7];
        const int32_t ops = int32_t(rng() % 18);
        std::vector<Point> points;
        for (int32_t i = 0; i < ops; ++i) {
            const float x = (rng() % 5 == 0 && !points.empty()) ? points[rng() % points.size()].x
                                                                 : float(int32_t(rng() % 40) - 20) * 0.5f;
            const float y = float(int32_t(rng() % 40) - 20) * 0.5f;
            points.push_back({x, y});
        }
        std::vector<float> evalXs;
        for (int i = 0; i < 10; ++i) evalXs.push_back(float(int32_t(rng() % 60) - 30) * 0.5f);
        evalXs.push_back(std::numeric_limits<float>::quiet_NaN());
        float intervals[6][2];
        for (int i = 0; i < 6; ++i) {
            intervals[i][0] = float(int32_t(rng() % 50) - 25) * 0.5f;
            intervals[i][1] = float(int32_t(rng() % 50) - 25) * 0.5f;
        }
        const int32_t idxQueries[] = {-2, -1, 0, 1, 2, 3, 10, 100};
        const bool doClearAtEnd = (rng() % 3 == 0);

        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            cTSPiecewiseFunction *fn = Build(ctx, original);
            VirtualCall<void(__thiscall *)(void *, int32_t), 4>(fn, cap);
            Digest(d, fn, original);

            for (size_t i = 0; i < points.size(); ++i) {
                Point p = points[i];
                if (i % 4 == 0) {
                    if (original) ctx.Original<void(__thiscall *)(void *, const Point *, uint8_t)>(0x54b990)(fn, &p, 0);
                    else fn->AddPointSorted(&p, false);
                } else {
                    VirtualCall<void(__thiscall *)(void *, void *), 5>(fn, &p);
                }
            }
            if (!fn->mPoints.empty()) {
                if (original) ctx.Original<void(__thiscall *)(void *)>(0x54c2f0)(fn);
                else fn->RecomputeInvDx();
            }
            Digest(d, fn, original);

            d.push_back(uint32_t(VirtualCall<int32_t(__thiscall *)(void *), 7>(fn)));
            d.push_back(uint32_t(VirtualCall<int32_t(__thiscall *)(void *), 9>(fn)));

            for (float x : evalXs) {
                PushFloat(d, VirtualCall<float(__thiscall *)(void *, float), 8>(fn, x));
            }
            for (int32_t idx : idxQueries) {
                Point out{999.0f, -999.0f};
                void *ret = VirtualCall<void *(__thiscall *)(void *, void *, int32_t), 10>(fn, &out, idx);
                d.push_back(ret == &out ? 1u : 0u);
                PushFloat(d, out.x);
                PushFloat(d, out.y);
            }
            float range[2] = {77.0f, 88.0f};
            float *xr = VirtualCall<float *(__thiscall *)(void *, float *), 11>(fn, range);
            d.push_back(xr == range ? 1u : 0u);
            PushFloat(d, range[0]);
            PushFloat(d, range[1]);

            range[0] = 77.0f;
            range[1] = 88.0f;
            float *yr = VirtualCall<float *(__thiscall *)(void *, float *), 13>(fn, range);
            d.push_back(yr == range ? 1u : 0u);
            PushFloat(d, range[0]);
            PushFloat(d, range[1]);

            for (const auto &iv : intervals) {
                float out[2] = {55.0f, 66.0f};
                float *r = VirtualCall<float *(__thiscall *)(void *, float *, const float *), 12>(fn, out, iv);
                d.push_back(r == out ? 1u : 0u);
                PushFloat(d, out[0]);
                PushFloat(d, out[1]);
            }

            if (doClearAtEnd) {
                VirtualCall<void(__thiscall *)(void *), 3>(fn);
                Digest(d, fn, original);
            }
            Destroy(fn, original);
            return d;
        };

        if (!Same(ctx, run(true), run(false), "MutatorsAndQueries", seed)) break;
    }
}

DIFF_TEST(PiecewiseFunction_MonotonicityCases, 0x54bd40)
{
    const std::vector<std::vector<Point>> cases = {
        {},
        {{0.0f, 5.0f}},
        {{0.0f, 2.0f}, {1.0f, 2.0f}, {2.0f, 2.0f}},
        {{0.0f, 1.0f}, {1.0f, 2.0f}, {2.0f, 2.0f}, {3.0f, 4.0f}},
        {{0.0f, 4.0f}, {1.0f, 2.0f}, {2.0f, 2.0f}, {3.0f, 0.0f}},
        {{0.0f, 1.0f}, {1.0f, 3.0f}, {2.0f, 2.0f}},
        {{0.0f, 3.0f}, {1.0f, 1.0f}, {2.0f, 2.0f}},
    };
    for (uint32_t i = 0; i < cases.size(); ++i) {
        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            cTSPiecewiseFunction *fn = Build(ctx, original);
            for (Point p : cases[i]) VirtualCall<void(__thiscall *)(void *, void *), 5>(fn, &p);
            d.push_back(uint32_t(VirtualCall<int32_t(__thiscall *)(void *), 7>(fn)));
            Destroy(fn, original);
            return d;
        };
        if (!Same(ctx, run(true), run(false), "MonotonicityCases", i)) break;
    }
}

DIFF_TEST(PiecewiseFunction_Simplify, 0x54be60)
{
    std::vector<std::vector<Point>> cases = {
        {},
        {{0.0f, 1.0f}},
        {{0.0f, 1.0f}, {1.0f, 1.0f}},
        {{0.0f, 1.0f}, {1.0f, 2.0f}},
        {{0.0f, 1.0f}, {1.0f, 1.0f}, {2.0f, 1.0f}},
        {{0.0f, 1.0f}, {1.0f, 1.0f}, {2.0f, 2.0f}},
        {{0.0f, 1.0f}, {1.0f, 2.0f}, {2.0f, 2.0f}},
        {{0.0f, 1.0f}, {1.0f, 2.0f}, {2.0f, 2.0f}, {3.0f, 3.0f}},
        {{0.0f, 1.0f}, {1.0f, 2.0f}, {2.0f, 2.0f}, {3.0f, 2.0f}, {4.0f, 3.0f}},
        {{0.0f, 1.0f}, {1.0f, 1.0f}, {2.0f, 1.0f}, {3.0f, 1.0f}, {4.0f, 1.0f}, {5.0f, 2.0f}, {6.0f, 2.0f}, {7.0f, 2.0f},
         {8.0f, 2.0f}, {9.0f, 2.0f}, {10.0f, 3.0f}},
        {{0.0f, 5.0f}, {1.0f, 5.0f}, {2.0f, 5.0f}, {3.0f, 5.0f}, {4.0f, 5.0f}, {5.0f, 5.0f}, {6.0f, 5.0f}},
    };
    // Add a >4 KB simplify case (520 points with leading, interior, and trailing flat runs).
    {
        std::vector<Point> big;
        for (int i = 0; i < 520; ++i) {
            float y = 1.0f;
            if (i >= 10 && i < 500) y = (i % 10 < 5) ? float(i / 10) : float((i / 10) + 1);
            else if (i >= 500) y = 99.0f;
            big.push_back({float(i), y});
        }
        cases.push_back(std::move(big));
    }
    // Add random sequences including unrolled-loop boundaries.
    for (uint32_t seed = 1; seed <= 120; ++seed) {
        std::mt19937 rng(seed);
        const int n = int(rng() % 20);
        std::vector<Point> pts;
        for (int i = 0; i < n; ++i) pts.push_back({float(i), float(int(rng() % 3))});
        cases.push_back(std::move(pts));
    }
    for (uint32_t i = 0; i < cases.size(); ++i) {
        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            cTSPiecewiseFunction *fn = Build(ctx, original);
            for (const Point &p : cases[i]) {
                if (original) ctx.Original<void(__thiscall *)(void *, const Point *, uint8_t)>(0x54b990)(fn, &p, 0);
                else fn->AddPointSorted(&p, false);
            }
            if (!fn->mPoints.empty()) {
                if (original) ctx.Original<void(__thiscall *)(void *)>(0x54c2f0)(fn);
                else fn->RecomputeInvDx();
            }
            if (original) ctx.Original<void(__thiscall *)(void *)>(0x54be60)(fn);
            else fn->Simplify();
            Digest(d, fn, original);
            Destroy(fn, original);
            return d;
        };
        if (!Same(ctx, run(true), run(false), "Simplify", i)) break;
    }
}

DIFF_TEST(PiecewiseFunction_ParsePoints, 0x54ba80)
{
    // CRT stand-in for image sscanf (0x242ec5, which depends on uninitialized CRT locale state); ours calls std::sscanf
    // directly. Does not patch 0x54ba80 itself.
    shape::CodePatch sscanfPatch(0x242ec5, reinterpret_cast<const void *>(&LibSscanf));
    const std::vector<std::string> inputs = {
        "(0;0)",
        "(0;1)(10;2)",
        "prefix (2;4) middle (0;1) (5;3) suffix",
        "(0;1)(1;1)(2;1)(3;2)(4;2)(5;2)(6;3)(7;3)",
        "(0;1)(0;99)(2;3)",
        "() (bad;text) (1;2) (unclosed;5",
        "(-10.5;3.25)(0.0;0.0)(12.75;-4.5)",
        "garbage (1;2) (3;4",
        "(1;5)(2;5)(3;5)(4;5)(5;5)",
    };
    for (uint32_t i = 0; i < inputs.size(); ++i) {
        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            cTSPiecewiseFunction *fn = Build(ctx, original);
            VirtualCall<void(__thiscall *)(void *, const char *), 6>(fn, inputs[i].c_str());
            Digest(d, fn, original);
            Destroy(fn, original);
            return d;
        };
        if (!Same(ctx, run(true), run(false), "ParsePoints", i)) break;
    }
    // Random strings with optional capacity limit.
    for (uint32_t seed = 1; seed <= 80; ++seed) {
        std::mt19937 rng(seed);
        const int32_t cap = (rng() % 3 == 0) ? int32_t(1 + rng() % 4) : -1;
        std::string s = FormatPoint(0.0f, float(int(rng() % 4)));
        for (int k = 0, n = int(rng() % 10); k < n; ++k) {
            if (rng() % 6 == 0) s += " junk ";
            if (rng() % 8 == 0) s += "(x;y)";
            else s += FormatPoint(float(int(rng() % 12) - 6), float(int(rng() % 4)));
        }
        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            cTSPiecewiseFunction *fn = Build(ctx, original);
            VirtualCall<void(__thiscall *)(void *, int32_t), 4>(fn, cap);
            VirtualCall<void(__thiscall *)(void *, const char *), 6>(fn, s.c_str());
            Digest(d, fn, original);
            Destroy(fn, original);
            return d;
        };
        if (!Same(ctx, run(true), run(false), "ParsePoints_rng", seed)) break;
    }
    // Regression (ours only; 0x54ba80 overflows its 256-byte stack buffer on overlong tokens): tokens with span >= 256
    // (pad=251 -> span=256 boundary, pad=312 -> span=317) are skipped without crashing, and valid tokens still parse.
    for (size_t pad : {size_t(251), size_t(312)}) {
        std::string overlong = "(0;9";
        overlong.append(pad, ' ');
        overlong += ")(1;2)(3;4)";
        cTSPiecewiseFunction fn;
        fn.ParsePoints(overlong.c_str());
        if (fn.GetPointCount() != 2 || Bits(fn.mPoints[0].x) != Bits(1.0f) || Bits(fn.mPoints[0].y) != Bits(2.0f) ||
            Bits(fn.mPoints[1].x) != Bits(3.0f) || Bits(fn.mPoints[1].y) != Bits(4.0f)) {
            ctx.Fail("ParsePoints overlong token regression failed (pad=%u, count=%d)", unsigned(pad),
                     fn.GetPointCount());
            break;
        }
    }
}

DIFF_TEST(PiecewiseFunction_NonDyadicKnots, 0x54bdb0)
{
    // Covers float32 rounding at non-dyadic interior knots where Evaluate's `dx > 0.0f` vs `dx >= 0.0f`
    // (pw_eval_dx_gt0) and GetYRangeInXInterval's `x > x[0]` vs `x >= x[0]` (pw_yrange_x_bound) differ by 1+ ULP.
    const std::vector<std::vector<Point>> curves = {
        {{0.1f, 0.3f}, {0.3f, 1.7f}, {0.7f, 0.2f}, {1.3f, 2.9f}, {2.1f, -0.4f}, {2.9f, 1.1f}, {3.7f, 0.6f}},
        {{-1.3f, 2.3f}, {-0.7f, -0.6f}, {-0.1f, 3.1f}, {0.3f, 0.1f}, {0.9f, 4.7f}, {1.7f, -1.9f}, {2.6f, 0.8f}},
    };
    std::vector<std::vector<Point>> allCurves = curves;
    std::mt19937 rng(261219u);
    for (int c = 0; c < 40; ++c) {
        std::vector<Point> pts;
        float x = -2.3f + float(rng() % 7) * 0.1f;
        const int n = 4 + int(rng() % 6);
        for (int i = 0; i < n; ++i) {
            x += 0.1f * float(1 + (rng() % 13));
            const float y = float(int(rng() % 101) - 50) * 0.13f;
            pts.push_back({x, y});
        }
        allCurves.push_back(std::move(pts));
    }

    for (uint32_t ci = 0; ci < allCurves.size(); ++ci) {
        const auto &pts = allCurves[ci];
        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            cTSPiecewiseFunction *fn = Build(ctx, original);
            for (Point p : pts) VirtualCall<void(__thiscall *)(void *, void *), 5>(fn, &p);
            for (size_t i = 0; i < pts.size(); ++i) {
                PushFloat(d, VirtualCall<float(__thiscall *)(void *, float), 8>(fn, pts[i].x));
                for (size_t j = i; j < pts.size(); ++j) {
                    const float iv[2] = {pts[i].x, pts[j].x};
                    float out[2] = {0.0f, 0.0f};
                    VirtualCall<float *(__thiscall *)(void *, float *, const float *), 12>(fn, out, iv);
                    PushFloat(d, out[0]);
                    PushFloat(d, out[1]);
                }
            }
            Destroy(fn, original);
            return d;
        };
        if (!Same(ctx, run(true), run(false), "NonDyadicKnots", ci)) break;
    }
}
