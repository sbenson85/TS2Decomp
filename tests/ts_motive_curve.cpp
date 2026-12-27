// Differential tests for cTSMotiveCurve (src/ts/cTSMotiveCurve.{h,cpp}).
//
// Exercises both vtable faces (+0 cTSPiecewiseFunction 0xdca504 and +0x24 cITSMotiveCurve 0xdca548), all adjustor
// thunks (0x47ead1, 0x47e370, 0x47eb15, 0x47e464), non-deleting Release (0x47eb10 -> 0x54c250), GetPiecewiseFunction
// (0x47e380, 4 B), SetMotiveIndex/GetMotiveIndex (0x1489e0 / 0x147a30), Evaluate (0x47e450), and DeletingDestructor
// (0x47e2f0). Also tests std::vector<cTSMotiveCurve> growth/resize/copy/destroy against 0x47eb80/0x47dd60/0x47df80/
// 0x47e260.
#include "difftest.h"
#include "game/game.h"
#include "game/vtable.h"
#include "ts/cTSMotiveCurve.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace mctest {

template <size_t Offset> const void *OwnVTableAt()
{
    static const void *const table = [] {
        cTSMotiveCurve obj;
        const void *word = nullptr;
        std::memcpy(&word, reinterpret_cast<const uint8_t *>(&obj) + Offset, sizeof(word));
        return word;
    }();
    return table;
}

const vtpair::Entry kPairs[] = {
    {"cTSMotiveCurve", cTSMotiveCurve::kVTable, &OwnVTableAt<0>},
    {"cTSMotiveCurve@cITSMotiveCurve", cTSMotiveCurve::kCurveFaceVTable, &OwnVTableAt<0x24>},
};
REGISTER_VT_PAIRS(kPairs);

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

cTSMotiveCurve *Build(difftest::Context &ctx, bool original)
{
    if (original) {
        void *mem = GameNew(ctx, sizeof(cTSMotiveCurve));
        std::memset(mem, 0xaa, sizeof(cTSMotiveCurve));
        ctx.Original<void(__cdecl *)(void *, int, void *)>(0x47df80)(mem, 1, nullptr);
        return static_cast<cTSMotiveCurve *>(mem);
    }
    return new cTSMotiveCurve();
}

void *FacePtr(cTSMotiveCurve *curve)
{
    return reinterpret_cast<uint8_t *>(curve) + 0x24;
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

} // namespace mctest

using namespace mctest;

DIFF_TEST(MotiveCurve_BothFacesAndSlots, 0x47eaa0)
{
    // Covers 0x47eaa0, 0x47e450, 0x47e2f0, 0x47e380, plus adjustor thunks 0x47ead1, 0x47e370, 0x47eb10, 0x47eb15,
    // 0x47e464, and inherited cTSPiecewiseFunction slots.
    for (uint32_t seed = 1; seed <= 120; ++seed) {
        std::mt19937 rng(seed);
        const int32_t ptCount = int32_t(rng() % 8);
        std::vector<cTSPiecewiseFunction::Point> pts;
        for (int32_t i = 0; i < ptCount; ++i)
            pts.push_back({float(i) * 2.0f - 3.0f, float(int32_t(rng() % 20) - 10) * 0.5f});
        const int32_t motiveIdx = int32_t(rng() % 30) - 5;
        const float evalX = float(int32_t(rng() % 30) - 15) * 0.5f;

        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            cTSMotiveCurve *curve = Build(ctx, original);
            void *face = FacePtr(curve);
            const auto side = original ? vtpair::Side::Original : vtpair::Side::Ours;
            d.push_back(vtpair::IsTableOf(vtpair::WordAt(curve, 0), side, cTSMotiveCurve::kVTable) ? 1u : 0u);
            d.push_back(vtpair::IsTableOf(vtpair::WordAt(curve, 0x24), side, cTSMotiveCurve::kCurveFaceVTable) ? 1u : 0u);
            d.push_back(uint32_t(curve->mMotiveIndex));
            d.push_back(uint32_t(curve->mMaxPoints));

            // GetPiecewiseFunction (+0x24 slot 3, 4 B) must return primary +0 pointer.
            void *asPw = VirtualCall<void *(__thiscall *)(void *), 3>(face);
            d.push_back(asPw == curve ? 1u : 0u);

            // SetMotiveIndex / GetMotiveIndex (+0x24 slots 4 and 5).
            VirtualCall<void(__thiscall *)(void *, int32_t), 4>(face, motiveIdx);
            d.push_back(uint32_t(VirtualCall<int32_t(__thiscall *)(void *), 5>(face)));
            d.push_back(uint32_t(curve->mMotiveIndex));

            // QueryInterface on both +0 and +0x24 faces.
            for (int useFace = 0; useFace < 2; ++useFace) {
                void *target = useFace ? face : static_cast<void *>(curve);
                for (uint32_t iid : {1u, cTSPiecewiseFunction::kIid, cTSMotiveCurve::kIid, 0u, rng()}) {
                    void *out = reinterpret_cast<void *>(uintptr_t(0xdeadbeefu));
                    const bool ok = VirtualCall<bool(__thiscall *)(void *, uint32_t, void **), 0>(target, iid, &out);
                    d.push_back(ok ? 1u : 0u);
                    if (out == curve) d.push_back(0x10u);
                    else if (out == face) d.push_back(0x20u);
                    else if (out == reinterpret_cast<void *>(uintptr_t(0xdeadbeefu))) d.push_back(0x30u);
                    else d.push_back(0x40u);
                    d.push_back(curve->mRefCount);
                }
            }

            // AddRef on both faces, Release (non-deleting) on +0 slot 2, +0 slot 15, +0x24 slot 2.
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 1>(curve));
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 1>(face));
            curve->mRefCount = 2u;
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 2>(curve));
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 2>(face));
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 15>(curve));
            d.push_back(curve->mRefCount);
            curve->mRefCount = 3u;
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 2>(face));
            d.push_back(curve->mRefCount);

            // Populate via primary interface and Evaluate through both +0 slot 8 and +0x24 slot 6.
            for (auto p : pts) VirtualCall<void(__thiscall *)(void *, void *), 5>(curve, &p);
            d.push_back(Bits(VirtualCall<float(__thiscall *)(void *, float), 8>(curve, evalX)));
            d.push_back(Bits(VirtualCall<float(__thiscall *)(void *, float), 6>(face, evalX)));

            // Deleting destructor with flags=0 then flags=1.
            if (original) {
                void *r = VirtualCall<void *(__thiscall *)(void *, uint32_t), 14>(curve, 0u);
                d.push_back(r == curve ? 1u : 0u);
                // Reconstruct in place so deleting dtor(1) runs on a valid object.
                ctx.Original<void(__cdecl *)(void *, int, void *)>(0x47df80)(curve, 1, nullptr);
                VirtualCall<void *(__thiscall *)(void *, uint32_t), 14>(curve, 1u);
            } else {
                void *r = cTSMotiveCurveAdapters::DeletingDestructor(curve, nullptr, 0u);
                d.push_back(r == curve ? 1u : 0u);
                ::new (curve) cTSMotiveCurve();
                delete curve;
            }
            return d;
        };

        if (!Same(ctx, run(true), run(false), "MotiveCurve_BothFacesAndSlots", seed)) break;
    }
}

DIFF_TEST(MotiveCurve_VectorResizeAndDestroy, 0x47e2f0)
{
    // Compares std::vector<cTSMotiveCurve> resize (0x47eb80 -> 0x47dd60 / 0x47df80) and destroy (0x47e260).
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t n1 = 1u + (rng() % 5);
        const uint32_t n2 = 1u + (rng() % 12);
        const uint32_t n3 = rng() % 4;

        auto run = [&](bool original) {
            std::vector<uint32_t> d;
            alignas(4) uint8_t vecStorage[sizeof(std::vector<cTSMotiveCurve>)]{};
            auto *vec = reinterpret_cast<std::vector<cTSMotiveCurve> *>(vecStorage);
            if (original) {
                ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x47eb80)(vec, n1);
            } else {
                ::new (vec) std::vector<cTSMotiveCurve>();
                vec->resize(n1);
            }
            for (uint32_t i = 0; i < n1; ++i) {
                cTSMotiveCurve *c = &(*vec)[i];
                c->mMotiveIndex = int32_t(i) + 10;
                cTSPiecewiseFunction::Point pt{float(i), float(i * 2)};
                VirtualCall<void(__thiscall *)(void *, void *), 5>(c, &pt);
            }
            if (original) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x47eb80)(vec, n2);
            else vec->resize(n2);
            d.push_back(uint32_t(vec->size()));
            for (size_t i = 0; i < vec->size(); ++i) {
                d.push_back(uint32_t((*vec)[i].mMotiveIndex));
                d.push_back(uint32_t((*vec)[i].mPoints.size()));
            }
            if (original) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x47eb80)(vec, n3);
            else vec->resize(n3);
            d.push_back(uint32_t(vec->size()));
            if (original) ctx.Original<void(__thiscall *)(void *)>(0x47e260)(vec);
            else std::destroy_at(vec);
            return d;
        };

        if (!Same(ctx, run(true), run(false), "MotiveCurve_VectorResizeAndDestroy", seed)) break;
    }
}
