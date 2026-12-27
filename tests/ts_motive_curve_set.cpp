// Differential tests for cTSMotiveCurveSet (src/ts/cTSMotiveCurveSet.{h,cpp}).
//
// Exercises ConstructWithCount (0x47e000), Create (0x47e390), Destruct (0x47e2e0), DeletingDestructor (0x47e320),
// QueryInterface (0x47eae0), AddRef (0x146a40, +0x10), Release (0x47eb20), WriteDebugTable (0x47e8a0),
// LoadFromStringSet (0x47e490), LoadFromObject (0x47e710), LoadPreset (0x47e740), LoadDefaultGroup (0x47e470),
// GetCurveCount (0x47e430), and GetCurve/GetCurveConst (0x47e3e0).
#include "code_patch.h"
#include "difftest.h"
#include "game/game.h"
#include "game/vtable.h"
#include "ts/cTSMotiveCurveSet.h"
#include "ts/cTSString.h"
#include "ts/cTSStringSet.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace mcstest {

using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;

const void *OwnVTable()
{
    static const void *const table = [] {
        cTSMotiveCurveSet obj;
        const void *word = nullptr;
        std::memcpy(&word, &obj, sizeof(word));
        return word;
    }();
    return table;
}

const vtpair::Entry kPairs[] = {
    {"cTSMotiveCurveSet", cTSMotiveCurveSet::kVTable, &OwnVTable},
};
REGISTER_VT_PAIRS(kPairs);

enum : unsigned {
    kPersist = 0,
    kFramework = 1,
    kStringSet = 2,
    kPersistRes = 3,
    kSourceObj = 4,
    kStaleSet = 5,
};

struct LoadPlan {
    bool getResOk;
    bool setStaleOut;
    std::vector<std::string> strings;
    uint32_t objGroup;
    uint32_t initCount;
};
LoadPlan gPlan;

uint32_t PersistGetResource(Obj *, uint32_t *args)
{
    const auto *key = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    for (int i = 0; i < 4; ++i) Ev(key[i]);
    void *out = nullptr;
    if (gPlan.getResOk) out = &F(kStringSet);
    else if (gPlan.setStaleOut) out = &F(kStaleSet);
    if (out) std::memcpy(reinterpret_cast<void *>(uintptr_t(args[2])), &out, sizeof(out));
    return gPlan.getResOk ? 1u : 0u;
}

uint32_t FrameworkGetClass(Obj *, uint32_t *args)
{
    void *out = &F(kStringSet);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(args[2])), &out, sizeof(out));
    return 1u;
}

uint32_t SetKeyRecorder(Obj *, uint32_t *args)
{
    const auto *key = reinterpret_cast<const uint32_t *>(uintptr_t(args[0]));
    for (int i = 0; i < 4; ++i) Ev(key[i]);
    return 1u;
}

uint32_t GetStringIntoRecorder(Obj *, uint32_t *args)
{
    auto *out = reinterpret_cast<cRZString *>(uintptr_t(args[0]));
    const uint32_t index = args[1];
    if (index >= 1 && index <= gPlan.strings.size()) out->mString = gPlan.strings[index - 1];
    return 1u;
}

void SetupLoadFakes()
{
    svcfx::ResetAll();
    F(kPersist).Set(5, "pdpdd", 0, &PersistGetResource);
    F(kFramework).Set(3, "ddp", 0, &FrameworkGetClass);
    F(kStringSet).Set(2, 0);
    F(kStringSet).Set(3, 0, &F(kPersistRes));
    F(kStringSet).Set(5, "d", uint32_t(gPlan.strings.size()));
    F(kStringSet).Set(7, "pdd", 0, &GetStringIntoRecorder);
    F(kPersistRes).Set(4, "p", 0, &SetKeyRecorder);
    F(kSourceObj).Set(11, 0, gPlan.objGroup);
    F(kStaleSet).Set(2, 0);
}

cTSMotiveCurveSet *BuildSet(difftest::Context &ctx, bool original, uint32_t count)
{
    if (original) {
        void *mem = ctx.Original<void *(__cdecl *)(size_t)>(0x824632)(sizeof(cTSMotiveCurveSet));
        std::memset(mem, 0xaa, sizeof(cTSMotiveCurveSet));
        return ctx.Original<cTSMotiveCurveSet *(__thiscall *)(void *, uint32_t)>(0x47e000)(mem, count);
    }
    return new cTSMotiveCurveSet(count);
}

void DestroySet(cTSMotiveCurveSet *set, bool original)
{
    if (original) VirtualCall<void *(__thiscall *)(void *, uint32_t), 11>(set, 1u);
    else delete set;
}

int __cdecl LibSscanf(const char *buf, const char *fmt, float *x, float *y)
{
    return std::sscanf(buf, fmt, x, y);
}

uint32_t Bits(float f)
{
    uint32_t b = 0;
    std::memcpy(&b, &f, 4);
    return b;
}

void DigestSet(Blob &d, cTSMotiveCurveSet *set, bool original)
{
    const auto side = original ? vtpair::Side::Original : vtpair::Side::Ours;
    d.push_back(vtpair::IsTableOf(vtpair::WordAt(set, 0), side, cTSMotiveCurveSet::kVTable) ? 1u : 0u);
    d.push_back(set->mRefCount);
    const int32_t count = VirtualCall<int32_t(__thiscall *)(void *), 8>(set);
    d.push_back(uint32_t(count));
    for (int32_t i = 0; i < count; ++i) {
        void *face = VirtualCall<void *(__thiscall *)(void *, int32_t), 9>(set, i);
        d.push_back(face ? 1u : 0u);
        if (!face) continue;
        void *pw = VirtualCall<void *(__thiscall *)(void *), 3>(face);
        const int32_t ptCount = VirtualCall<int32_t(__thiscall *)(void *), 9>(pw);
        d.push_back(uint32_t(ptCount));
        for (int32_t p = 0; p < ptCount; ++p) {
            cTSPiecewiseFunction::Point pt{};
            VirtualCall<void *(__thiscall *)(void *, void *, int32_t), 10>(pw, &pt, p);
            d.push_back(Bits(pt.x));
            d.push_back(Bits(pt.y));
        }
        d.push_back(Bits(VirtualCall<float(__thiscall *)(void *, float), 6>(face, 0.5f)));
    }
}

FILE *__cdecl LibFopen(const char *path, const char *mode)
{
    return std::fopen(path, mode);
}

int __cdecl LibFclose(FILE *file)
{
    return std::fclose(file);
}

int __cdecl LibFprintf(FILE *file, const char *fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    const int ret = std::vfprintf(file, fmt, args);
    va_end(args);
    return ret;
}

uint32_t HashFile(const char *path)
{
    std::ifstream in(path, std::ios::binary);
    if (!in) return 0xdead0001u;
    std::ostringstream ss;
    ss << in.rdbuf();
    const std::string s = ss.str();
    uint32_t h = 2166136261u;
    for (unsigned char c : s) h = (h ^ c) * 16777619u;
    return h ^ uint32_t(s.size());
}

cTSString *__fastcall FakeTSStringCtor(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group,
                                        uint32_t resourceType)
{
    Ev(0x700), Ev(table), Ev(entry), Ev(group), Ev(resourceType);
    self->ConstructEmpty();
    if (entry % 2 == 1) {
        self->mLoaded = 1;
        char buf[32];
        std::snprintf(buf, sizeof(buf), "Motive_%u", unsigned(entry));
        self->mString.mString = buf;
    } else {
        self->mLoaded = 0;
    }
    return self;
}

} // namespace mcstest

using namespace mcstest;

DIFF_TEST(MotiveCurveSet_LifecycleAndQI, 0x47eae0)
{
    // Covers 0x47e000, 0x47e2e0, 0x47e390, 0x47e320, 0x47eae0, 0x47eb20, 0x47e430, 0x47e3e0.
    for (uint32_t seed = 1; seed <= 40; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t count = rng() % 18;
        auto run = [&](bool original) {
            Blob d;
            // Create (0x47e390).
            cTSMotiveCurveSet *created = original
                                             ? ctx.Original<cTSMotiveCurveSet *(__cdecl *)()>(0x47e390)()
                                             : cTSMotiveCurveSet::Create();
            DigestSet(d, created, original);
            created->mRefCount = 1u;
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 2>(created));

            // ConstructWithCount (0x47e000).
            cTSMotiveCurveSet *set = BuildSet(ctx, original, count);
            for (uint32_t iid : {1u, cTSMotiveCurveSet::kIid, 0u, 0x7bcdf303u, rng()}) {
                void *out = reinterpret_cast<void *>(uintptr_t(0xdeadbeefu));
                const bool ok = VirtualCall<bool(__thiscall *)(void *, uint32_t, void **), 0>(set, iid, &out);
                d.push_back(ok ? 1u : 0u);
                d.push_back(out == set ? 1u : (out == reinterpret_cast<void *>(uintptr_t(0xdeadbeefu)) ? 2u : 3u));
                d.push_back(set->mRefCount);
            }
            // GetCurve / GetCurveConst bounds.
            for (int32_t idx : {-2, -1, 0, 1, int32_t(count) - 1, int32_t(count), int32_t(count) + 5}) {
                void *c9 = VirtualCall<void *(__thiscall *)(void *, int32_t), 9>(set, idx);
                void *c10 = VirtualCall<void *(__thiscall *)(void *, int32_t), 10>(set, idx);
                d.push_back(c9 != nullptr ? 1u : 0u);
                d.push_back(c9 == c10 ? 1u : 0u);
            }
            // Non-deleting destructor (flags=0), then deleting free.
            cTSMotiveCurveSet *tmp = BuildSet(ctx, original, count % 4);
            if (original) {
                void *r = VirtualCall<void *(__thiscall *)(void *, uint32_t), 11>(tmp, 0u);
                d.push_back(r == tmp ? 1u : 0u);
                ctx.Original<void(__cdecl *)(void *, size_t)>(0x824624)(tmp, sizeof(cTSMotiveCurveSet));
            } else {
                void *r = cTSMotiveCurveSetAdapters::DeletingDestructor(tmp, nullptr, 0u);
                d.push_back(r == tmp ? 1u : 0u);
                ::operator delete(tmp, sizeof(cTSMotiveCurveSet));
            }
            // Destruct (0x47e2e0) on stack buffer.
            cTSMotiveCurveSet *tmp2 = BuildSet(ctx, original, count % 3);
            if (original) ctx.Original<void(__thiscall *)(void *)>(0x47e2e0)(tmp2);
            else cTSMotiveCurveSetAdapters::Destruct(tmp2, nullptr);
            if (original) ctx.Original<void(__cdecl *)(void *, size_t)>(0x824624)(tmp2, sizeof(cTSMotiveCurveSet));
            else ::operator delete(tmp2, sizeof(cTSMotiveCurveSet));

            // Release down to zero.
            set->mRefCount = 2u;
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 2>(set));
            d.push_back(set->mRefCount);
            d.push_back(VirtualCall<uint32_t(__thiscall *)(void *), 2>(set));
            return d;
        };
        if (!svcfx::Same(ctx, run(true), run(false), "MotiveCurveSet_LifecycleAndQI", seed)) break;
    }
}

DIFF_TEST(MotiveCurveSet_LoadersAndPresets, 0x47e490)
{
    // Covers 0x47e490, 0x47e710, 0x47e740, 0x47e470.
    svcfx::Globals globals;
    globals.Set(0x10faf6c, &F(kPersist));
    svcfx::gFrameworkIndex = kFramework;
    shape::CodePatch sscanfPatch(0x242ec5, reinterpret_cast<const void *>(&LibSscanf));

    for (uint32_t seed = 1; seed <= 80; ++seed) {
        std::mt19937 rng(seed);
        gPlan.getResOk = (rng() % 2 == 0);
        gPlan.setStaleOut = !gPlan.getResOk && (rng() % 2 == 0);
        gPlan.initCount = rng() % 5;
        gPlan.objGroup = 0x10000000u + rng();
        gPlan.strings.clear();
        const uint32_t strCount = rng() % 6;
        for (uint32_t i = 0; i < strCount; ++i) {
            if (rng() % 3 == 0) gPlan.strings.push_back("");
            else gPlan.strings.push_back("(0;0)(1;2)(2;1)");
        }
        const int32_t preset = int32_t(rng() % 18) - 2; // covers -2..-1, 0..13, 14..15
        const int32_t rawInst = (seed % 5 == 0) ? 0x00010000 : int32_t(rng() % 65536) - 32768;

        auto run = [&](bool original) {
            SetupLoadFakes();
            cTSMotiveCurveSet *set = BuildSet(ctx, original, gPlan.initCount);
            // Direct LoadFromStringSet.
            VirtualCall<void(__thiscall *)(void *, uint32_t, int32_t), 4>(set, 0x12345678u, rawInst);
            Blob d = svcfx::gEv;
            DigestSet(d, set, original);
            // LoadFromObject (null + valid).
            VirtualCall<void(__thiscall *)(void *, void *, int32_t), 5>(set, nullptr, 0x12);
            VirtualCall<void(__thiscall *)(void *, void *, int32_t), 5>(set, &F(kSourceObj), 0x34);
            // LoadPreset.
            VirtualCall<void(__thiscall *)(void *, int32_t), 6>(set, preset);
            // LoadDefaultGroup (0 and rawInst).
            VirtualCall<void(__thiscall *)(void *, int32_t), 7>(set, 0);
            VirtualCall<void(__thiscall *)(void *, int32_t), 7>(set, rawInst);
            d.insert(d.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            svcfx::CaptureFakes(d);
            DestroySet(set, original);
            return d;
        };
        if (!svcfx::Same(ctx, run(true), run(false), "MotiveCurveSet_LoadersAndPresets", seed)) break;
    }
}

DIFF_TEST(MotiveCurveSet_WriteDebugTable, 0x47e8a0)
{
    svcfx::ResetAll();
    shape::CodePatch fopenPatch(0x83aa0f, reinterpret_cast<const void *>(&LibFopen));
    shape::CodePatch fclosePatch(0x838ff4, reinterpret_cast<const void *>(&LibFclose));
    shape::CodePatch fprintfPatch(0x46f6a0, reinterpret_cast<const void *>(&LibFprintf));
    shape::StandIn tsStrCtor(0x1d0e90, shape::MemberCode(static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct)),
                             &FakeTSStringCtor);

    const char *pathA = "build/mcs_debug_orig.tsv";
    const char *pathB = "build/mcs_debug_ours.tsv";
    for (uint32_t count : {0u, 1u, 3u}) {
        auto run = [&](bool original, const char *path) {
            svcfx::gEv.clear();
            cTSMotiveCurveSet *set = BuildSet(ctx, original, count);
            for (uint32_t i = 0; i < count; ++i) {
                void *face = VirtualCall<void *(__thiscall *)(void *, int32_t), 9>(set, int32_t(i));
                VirtualCall<void(__thiscall *)(void *, int32_t), 4>(face, int32_t(i));
                void *pw = VirtualCall<void *(__thiscall *)(void *), 3>(face);
                cTSPiecewiseFunction::Point p0{-10.0f, float(i) - 1.0f};
                cTSPiecewiseFunction::Point p1{10.0f, float(i) + 2.0f};
                VirtualCall<void(__thiscall *)(void *, void *), 5>(pw, &p0);
                VirtualCall<void(__thiscall *)(void *, void *), 5>(pw, &p1);
            }
            VirtualCall<void(__thiscall *)(void *, const char *), 3>(set, path);
            Blob d = svcfx::gEv;
            d.push_back(HashFile(path));
            std::remove(path);
            DestroySet(set, original);
            return d;
        };
        if (!svcfx::Same(ctx, run(true, pathA), run(false, pathB), "MotiveCurveSet_WriteDebugTable", count)) break;
    }
    // Missing/unwritable path returns quietly.
    auto runBad = [&](bool original) {
        svcfx::gEv.clear();
        cTSMotiveCurveSet *set = BuildSet(ctx, original, 1);
        VirtualCall<void(__thiscall *)(void *, const char *), 3>(set, "build/nonexistent_dir_261219n/out.tsv");
        Blob d = svcfx::gEv;
        DestroySet(set, original);
        return d;
    };
    svcfx::Same(ctx, runBad(true), runBad(false), "MotiveCurveSet_WriteDebugTable_badpath", 0);
}
