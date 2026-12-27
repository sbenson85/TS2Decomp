// Differential test for nGZSceneDBAnim::cSharedChannelCubicKeys face 2 slot 41 (0x9e3690, lane 261117k, row AN-1h
// part 2): the source merge, the 30 fps resample and the flat-key drop (src/sg/cSharedChannelCubicKeys.resample.cpp;
// fixture tests/cubic_keys_fixture.h). The image's entry on A, ours on B; slots 56 and 43 logged and forwarded to the
// image's, the object's slot 3 a logging fake, the source a fake object; all eight x87 modes.
#include "cubic_keys_fixture.h"

using namespace ckfx;

namespace {

// The test's own frame arithmetic, to count paths (truncation as the class does it).
int32_t FrameOf(float t) { return int32_t(t * 30.0f / 1000.0f); }
float BackOf(int32_t f) { return float(int32_t(float(f) * 33.333332f + 0.16666667f)); }

// A list for slot 41: times in milliseconds a few frames apart (dense, sparse or in between), values from a small set
// now and then with zero tangents (flat runs), specials now and then.
ListShape ResampleList(std::mt19937 &rng)
{
    ListShape l;
    const uint32_t count = rng() % 8 == 0 ? rng() % 3 : 3 + rng() % (rng() % 4 ? 8 : 20);
    l.cap = count + (rng() % 3 == 0 ? 0 : rng() % 4);
    if (rng() % 5 == 0) l.cap += 30 + rng() % 40; // (the resample reserves capacity / 0.33: 3x differs from 33 up)
    const uint32_t scale = rng() % 3 == 0 ? 10 : rng() % 2 ? 40 : 150;
    const bool flat = rng() % 3 == 0;
    const float a = RandomValue(rng), b = RandomValue(rng);
    float t = float(int(rng() % 801) - 300) + float(rng() % 4) / 4.0f;
    for (uint32_t i = 0; i < count; ++i) {
        if (i && rng() % 6) t += float(1 + rng() % scale) + float(rng() % 4) / 4.0f;
        CubicKey k{SpecialOr(rng, t, 60), RandomValue(rng), RandomValue(rng), RandomValue(rng)};
        if (flat) {
            k.value = rng() % 3 ? a : b;
            k.inTangent = rng() % 5 ? (rng() % 4 ? 0.0f : -0.0f) : SpecialOr(rng, 1.0f, 4);
            k.outTangent = rng() % 5 ? (rng() % 4 ? 0.0f : -0.0f) : SpecialOr(rng, 1.0f, 4);
        }
        l.keys.push_back(k);
    }
    return l;
}

} // namespace

DIFF_TEST(AnimKeys_CubicKeys_Optimize, 0x9e3690)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e3690);
    static const char *const kNames[] = {"no components",     "a source",         "resampled",
                                         "two keys or fewer", "three frames or fewer", "too few keys",
                                         "two runs or more",  "a flat key",       "a flat first key",
                                         "a NaN time",        "allocation fails", "many keys",
                                         "junk above the bools", "resampled from a capacity of 33 or more"};
    unsigned hits[14] = {};
    for (int t = 0; t < 3200; ++t) {
        Shape sh = RandomShape(rng, 0, 0);
        sh.lists.clear();
        const uint32_t count = 1 + rng() % 3;
        for (uint32_t i = 0; i < count; ++i) sh.lists.push_back(ResampleList(rng));
        sh.outerCap = count + rng() % 2;
        gK.target = P(&F(kTarget));
        gK.components = int32_t(rng() % 12 == 0 ? 0 : 1 + rng() % count);
        const bool withSource = rng() % 3 == 0;
        std::vector<CubicKey> src;
        if (withSource) {
            // (slot 56 on an empty list reads its null first key in both: a source only with keys everywhere)
            for (ListShape &l : sh.lists)
                while (l.keys.empty()) l = ResampleList(rng);
            const uint32_t m = rng() % 5;
            const auto &k0 = sh.lists[0].keys;
            for (uint32_t j = 0; j < m; ++j) {
                const float time = k0.empty() || rng() % 4 == 0 ? RandomValue(rng) : k0[rng() % k0.size()].time;
                src.push_back({time, RandomValue(rng), SpecialOr(rng, time - float(rng() % 40), 20), RandomValue(rng)});
            }
        }
        const uint32_t clean = rng() % 6 == 0 ? (rng() & ~0xffu) | (rng() % 2) : rng() % 2;
        const uint32_t resample = rng() % 6 == 0 ? (rng() & ~0xffu) | (rng() % 4 ? 1 : 0) : rng() % 4 ? 1 : 0;
        gFailAt = rng() % 12 == 0 ? 1 + int(rng() % 3) : 0;
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [&] { PrepareSource(src); },
                             [](Side &sd, int side) {
                                 sd.vt2[41] = side ? Addr(&Face::Optimize) : gImgKeys[41];
                                 LogSlot(sd, 56);
                                 LogSlot(sd, 43);
                                 LogPrimary(sd);
                             },
                             [&](Side &sd, Blob &out) {
                                 Slot<void(__thiscall *)(void *, uint32_t, uint32_t, void *)>(sd.Face2(), 41)(
                                     sd.Face2(), clean, resample, withSource ? &gSrc : nullptr);
                                 out.push_back(0x3690);
                                 SourceKeys(out);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "Optimize", uint32_t(t));
        if (gK.components == 0) ++hits[0];
        if (withSource && gK.components) ++hits[1];
        if (res[0][0] == 2) ++hits[10];
        if (clean > 0xff || resample > 0xff) ++hits[12];
        for (int32_t c = 0; c < gK.components; ++c) {
            const auto &k = sh.lists[c].keys;
            const size_t n = k.size();
            if (n > 8) ++hits[11];
            for (const CubicKey &key : k)
                if (std::isnan(key.time)) {
                    ++hits[9];
                    break;
                }
            if (resample & 0xff) {
                if (n <= 2) {
                    ++hits[3];
                } else {
                    int32_t first = FrameOf(k[0].time), last = FrameOf(k[n - 1].time);
                    if (BackOf(first) > k[0].time) first = int32_t(uint32_t(first) - 1u);
                    if (k[n - 1].time > BackOf(last)) last = int32_t(uint32_t(last) + 1u);
                    const uint32_t frames = uint32_t(last) - uint32_t(first) + 1u;
                    if (frames <= 3) ++hits[4];
                    else if (n < uint32_t(int64_t(float(double(frames)) * 0.33f))) ++hits[5];
                    else {
                        ++hits[2];
                        if (sh.lists[c].cap >= 33) ++hits[13];
                        if (frames >= 7) ++hits[6];
                    }
                }
            } else if (clean & 0xff) {
                for (size_t i = 1; i < n; ++i)
                    if (k[i].value == k[i - 1].value && k[i - 1].outTangent == 0.0f && k[i].inTangent == 0.0f &&
                        k[i].outTangent == 0.0f) {
                        ++hits[7];
                        break;
                    }
                if (n > 1 && k[0].value == k[1].value && k[0].outTangent == 0.0f && k[1].inTangent == 0.0f) ++hits[8];
            }
        }
    }
    gFailAt = 0;
    CheckPaths(ctx, "Optimize", kNames, hits);
}
