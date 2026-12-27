// Differential tests for nGZSceneDBAnim::cSharedChannelCubicKeys (lane 261117k, row AN-1h part 2): the handler
// forwarders (face 2 slots 14, 17, 18), the constant-component checks (0x9e4b00, slots 12 and 13), key insertion (slot
// 31) and the step merge (primary slot 3) (src/sg/cSharedChannelCubicKeys.copy.cpp; fixture tests/cubic_keys_fixture.h).
// Same scheme as tests/anim_keys_cubic_keys_eval.cpp: the image's entry on A, ours on B, the slots they call logged and
// forwarded to the image's, all eight x87 modes, special floats among keys and arguments.
#include "cubic_keys_fixture.h"

using namespace ckfx;

namespace {

float RandomArg(std::mt19937 &rng) { return SpecialOr(rng, float(int(rng() % 4001) - 2000) / 16.0f, 6); }

// A list that is constant (one value, zero tangents) unless one field is spoiled: `spoil` 0 none, 1 the first key's
// in-tangent, 2 its out-tangent, 3 a later key's value, 4 its in-tangent, 5 its out-tangent.
ListShape ConstantList(std::mt19937 &rng, uint32_t n, uint32_t spoil)
{
    ListShape l;
    const float v = rng() % 8 == 0 ? BitsFloat(rng() % 2 ? kQNaN : kSNaN) : RandomValue(rng);
    float t = 0.0f;
    for (uint32_t i = 0; i < n; ++i) {
        t += float(rng() % 8) / 4.0f;
        l.keys.push_back({t, v, rng() % 4 ? 0.0f : -0.0f, rng() % 4 ? 0.0f : -0.0f});
    }
    l.cap = n + rng() % 3;
    if (!n || !spoil) return l;
    const float bad = rng() % 5 == 0 ? BitsFloat(kQNaN) : float(1 + rng() % 9) / 8.0f;
    if (spoil <= 2) {
        (&l.keys[0].inTangent)[spoil - 1] = bad;
    } else if (n > 1) {
        CubicKey &k = l.keys[1 + rng() % (n - 1)];
        (&k.value)[spoil - 3] = spoil == 3 ? k.value + bad : bad;
    }
    return l;
}
// A shape of `count` lists (the target's components), each constant or spoiled now and then.
Shape ConstantShape(std::mt19937 &rng, uint32_t count, unsigned spoilOneIn)
{
    Shape sh = RandomShape(rng, 0, 0);
    sh.lists.clear();
    for (uint32_t i = 0; i < count; ++i)
        sh.lists.push_back(ConstantList(rng, rng() % 6, rng() % spoilOneIn == 0 ? 1 + rng() % 5 : 0));
    sh.outerCap = count + rng() % 2;
    return sh;
}
bool Constant(const ListShape &l)
{
    if (l.keys.empty()) return true;
    for (const CubicKey &k : l.keys)
        if (k.value != l.keys[0].value || k.inTangent != 0.0f || k.outTangent != 0.0f) return false;
    return true;
}

} // namespace

// Covers all three handler slots through face 2's table: Apply 0x9e3370 (slot 18), ApplyCached 0x9e33d0
// (slot 17) and ForEachBetween 0x9e3470 (slot 14).
DIFF_TEST(AnimKeys_CubicKeys_Handlers, 0x9e3370)
{
    Init(ctx);
    std::mt19937 rng(0xc0e3370);
    static const char *const kNames[] = {"slot 17", "slot 18", "slot 14", "slot 14, no target", "slot 14, no handler"};
    unsigned hits[5] = {};
    void *const ours[3] = {Addr(&Face::ApplyCached), Addr(&Face::Apply), Addr(&Face::ForEachBetween)};
    const unsigned slots[3] = {17, 18, 14};
    for (int t = 0; t < 1200; ++t) {
        Shape sh = RandomShape(rng, 2, 3);
        const unsigned which = unsigned(t % 3);
        const unsigned slot = slots[which];
        const uint32_t r = rng() % 6;
        const bool noTarget = which == 2 && r == 0, noHandler = which == 2 && r == 1;
        gK.target = noTarget ? 0 : P(&F(kTarget));
        uint32_t a[4];
        for (uint32_t &w : a) w = rng() % 3 ? FloatBits(RandomArg(rng)) : rng();
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [&] { HandlerFakes(!noHandler); },
                             [&](Side &sd, int side) { sd.vt2[slot] = side ? ours[which] : gImgKeys[slot]; },
                             [&](Side &sd, Blob &out) {
                                 // (the floats as their bits; slot 18 takes three words, the others four)
                                 uint32_t ret;
                                 if (which == 1)
                                     ret = Slot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(sd.Face2(), slot)(
                                         sd.Face2(), a[0], a[1], a[2]);
                                 else
                                     ret = Slot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t)>(
                                         sd.Face2(), slot)(sd.Face2(), a[0], a[1], a[2], a[3]);
                                 out.push_back(ret);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "Handlers", uint32_t(t));
        ++hits[noTarget ? 3 : noHandler ? 4 : which];
    }
    CheckPaths(ctx, "Handlers", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_IsComponentConstant, 0x9e4b00)
{
    Init(ctx);
    std::mt19937 rng(0xc0e4b00);
    auto orig = ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x9e4b00);
    auto ours = reinterpret_cast<uint32_t(__thiscall *)(void *, uint32_t)>(Addr(&Face::IsComponentConstant));
    static const char *const kNames[] = {"empty", "first in-tangent", "first out-tangent", "a later value",
                                         "a later in-tangent", "a later out-tangent", "constant, one key",
                                         "constant, many keys", "a NaN value", "no target"};
    unsigned hits[10] = {};
    for (int t = 0; t < 2400; ++t) {
        const uint32_t spoil = rng() % 6;
        const uint32_t n = spoil >= 3 ? 2 + rng() % 5 : rng() % 6;
        Shape sh = RandomShape(rng, 2, 3);
        const uint32_t ch = uint32_t(rng() % (sh.lists.size() + 1));
        sh.lists.insert(sh.lists.begin() + ch, ConstantList(rng, n, spoil));
        if (sh.outerCap < sh.lists.size()) sh.outerCap = uint32_t(sh.lists.size());
        const bool noTarget = rng() % 10 == 0; // (slot 52 answers 0)
        gK.target = noTarget ? 0 : P(&F(kTarget));
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {}, [](Side &, int) {},
                             [&](Side &sd, Blob &out) { out.push_back((s ? ours : orig)(sd.obj, ch) & 0xff); });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "IsComponentConstant", uint32_t(t));
        const ListShape &l = sh.lists[ch];
        if (noTarget) ++hits[9];
        else if (l.keys.empty()) ++hits[0];
        else if (spoil) ++hits[spoil];
        else ++hits[l.keys.size() == 1 ? 6 : 7];
        if (!l.keys.empty() && std::isnan(l.keys[0].value)) ++hits[8];
    }
    CheckPaths(ctx, "IsComponentConstant", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_AllComponentsConstant, 0x9e3600)
{
    Init(ctx);
    std::mt19937 rng(0xc0e3600);
    static const char *const kNames[] = {"no components", "all constant", "one is not"};
    unsigned hits[3] = {};
    for (int t = 0; t < 1200; ++t) {
        const uint32_t count = 1 + rng() % 4;
        Shape sh = ConstantShape(rng, count, 4);
        gK.target = P(&F(kTarget));
        gK.components = int32_t(rng() % 8 == 0 ? 0 : 1 + rng() % count);
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) {
                                 sd.vt2[12] = side ? Addr(&Face::AllComponentsConstant) : gImgKeys[12];
                                 LogPrimary(sd);
                             },
                             [&](Side &sd, Blob &out) {
                                 out.push_back(Slot<uint32_t(__thiscall *)(void *)>(sd.Face2(), 12)(sd.Face2()) & 0xff);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "AllComponentsConstant", uint32_t(t));
        bool all = true;
        for (int32_t c = 0; c < gK.components; ++c) all &= Constant(sh.lists[c]);
        ++hits[gK.components == 0 ? 0 : all ? 1 : 2];
    }
    CheckPaths(ctx, "AllComponentsConstant", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_TrimConstantComponents, 0x9e4e20)
{
    Init(ctx);
    std::mt19937 rng(0xc0e4e20);
    static const char *const kNames[] = {"no components", "a constant list trimmed", "a constant list of one key",
                                         "a list kept"};
    unsigned hits[4] = {};
    for (int t = 0; t < 1200; ++t) {
        const uint32_t count = 1 + rng() % 4;
        Shape sh = ConstantShape(rng, count, 3);
        gK.target = P(&F(kTarget));
        gK.components = int32_t(rng() % 8 == 0 ? 0 : 1 + rng() % count);
        gW12 = rng() % 3 ? rng() % 2 : rng();
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) {
                                 sd.vt2[13] = side ? Addr(&Face::TrimConstantComponents) : gImgKeys[13];
                                 LogSlot(sd, 12);
                                 LogSlot(sd, 32);
                                 LogPrimary(sd);
                             },
                             [&](Side &sd, Blob &out) {
                                 Slot<void(__thiscall *)(void *)>(sd.Face2(), 13)(sd.Face2());
                                 out.push_back(0x4e20);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "TrimConstantComponents", uint32_t(t));
        if (gK.components == 0) ++hits[0];
        for (int32_t c = 0; c < gK.components; ++c) {
            const ListShape &l = sh.lists[c];
            if (!Constant(l)) ++hits[3];
            else if (l.keys.size() > 1) ++hits[1];
            else if (l.keys.size() == 1) ++hits[2];
        }
    }
    gW12 = 0;
    CheckPaths(ctx, "TrimConstantComponents", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_InsertKey, 0x9e49b0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e49b0);
    static const char *const kNames[] = {"replaces", "same time, not replacing", "another time", "a NaN time", "grows",
                                         "allocation fails", "new latest time", "junk above the bool", "at the start",
                                         "at the end", "fewer than two keys"};
    unsigned hits[11] = {};
    for (int t = 0; t < 3200; ++t) {
        uint32_t ch;
        Shape sh = RandomShape(rng, 2, 3, 40);
        ListShape l = rng() % 3 ? SortedList(rng, 0 + rng() % 2, 7) : RandomList(rng, 7, rng() % 40 == 0);
        ch = uint32_t(rng() % (sh.lists.size() + 1));
        sh.lists.insert(sh.lists.begin() + ch, std::move(l));
        if (sh.outerCap < sh.lists.size()) sh.outerCap = uint32_t(sh.lists.size());
        ListShape &k = sh.lists[ch];
        if (rng() % 4 == 0) k.cap = uint32_t(k.keys.size());
        const uint32_t n = uint32_t(k.keys.size());
        const uint32_t r = rng() % 8;
        float time;
        if (n && r < 4) time = k.keys[rng() % n].time;
        else if (r == 4) time = BitsFloat(rng() % 2 ? kQNaN : kSNaN);
        else if (r == 5) time = sh.maxTime + float(rng() % 3);
        else if (n && r == 6) time = k.keys[0].time - 1.0f;
        else time = RandomArg(rng);
        const float v = RandomArg(rng), in = RandomArg(rng), o = RandomArg(rng);
        const uint32_t replace = rng() % 4 == 0 ? rng() & ~0xffu : rng() % 4 == 0 ? (rng() | 1) : rng() % 2;
        gFailAt = rng() % 8 == 0 ? 1 : 0;
        gK.target = rng() % 8 == 0 ? 0 : P(&F(kTarget)); // (slot 52's answer is not used)
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[31] = side ? Addr(&Face::InsertKey) : gImgKeys[31]; },
                             [&](Side &sd, Blob &out) {
                                 Slot<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(
                                     sd.Face2(), 31)(sd.Face2(), FloatBits(time), FloatBits(v), FloatBits(in), FloatBits(o), ch,
                                                     replace);
                                 out.push_back(0x49b0);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "InsertKey", uint32_t(t));
        size_t at = 0;
        while (at < n && time >= k.keys[at].time) ++at;
        const bool same = at >= 2 && time == k.keys[at - 2].time;
        if (same) ++hits[(replace & 0xff) ? 0 : 1];
        else ++hits[2];
        if (std::isnan(time)) ++hits[3];
        if (n == k.cap && !(same && (replace & 0xff))) ++hits[4];
        if (res[0][0] == 2) ++hits[5];
        if (time > sh.maxTime) ++hits[6];
        if (replace > 0xff) ++hits[7];
        if (at == 0) ++hits[8];
        if (at == n && n) ++hits[9];
        if (n < 2) ++hits[10];
    }
    gFailAt = 0;
    CheckPaths(ctx, "InsertKey", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_MergeSteps, 0x9e4710)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e4710);
    auto orig = ctx.Original<void(__thiscall *)(void *, void *, uint32_t)>(0x9e4710);
    auto ours = reinterpret_cast<void(__thiscall *)(void *, void *, uint32_t)>(Addr(&Face::MergeSteps));
    static const char *const kNames[] = {"an empty source", "a source key before the keys", "keys erased",
                                         "none erased", "every key down erased", "a key after", "the last key",
                                         "a NaN in the source", "an empty list", "many source keys"};
    unsigned hits[10] = {};
    for (int t = 0; t < 2400; ++t) {
        uint32_t ch;
        Shape sh = RandomShape(rng, 2, 3);
        ListShape l = rng() % 4 ? SortedList(rng, 1, 8) : RandomList(rng, 6);
        ch = uint32_t(rng() % (sh.lists.size() + 1));
        sh.lists.insert(sh.lists.begin() + ch, std::move(l));
        if (sh.outerCap < sh.lists.size()) sh.outerCap = uint32_t(sh.lists.size());
        const ListShape &k = sh.lists[ch];
        const size_t n = k.keys.size();
        gK.target = P(&F(kTarget));
        // the source's keys: (time, value A, step start B, step value C), near the list's times
        std::vector<CubicKey> src;
        const uint32_t m = rng() % 6 == 0 ? 0 : 1 + rng() % (rng() % 4 ? 3 : 7);
        float base = n ? k.keys[0].time - 2.0f : 0.0f;
        bool nan = false;
        for (uint32_t j = 0; j < m; ++j) {
            base += float(rng() % 16) / 4.0f;
            const float time = n && rng() % 3 == 0 ? k.keys[rng() % n].time : SpecialOr(rng, base, 30);
            const float b = SpecialOr(rng, time - float(rng() % 12) / 4.0f, 30);
            src.push_back({time, RandomArg(rng), b, RandomArg(rng)});
            nan |= std::isnan(time) || std::isnan(b);
        }
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [&] { PrepareSource(src); },
                             [](Side &sd, int) {
                                 for (unsigned slot : {50u, 32u, 38u, 37u, 31u, 40u}) LogSlot(sd, slot);
                             },
                             [&](Side &sd, Blob &out) {
                                 (s ? ours : orig)(sd.obj, &gSrc, ch);
                                 SourceKeys(out);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "MergeSteps", uint32_t(t));
        if (m == 0) ++hits[0];
        if (m > 3) ++hits[9];
        if (nan) ++hits[7];
        if (n == 0) ++hits[8];
        // the first source key against the list as built (later ones see the list as merged)
        if (m && n) {
            const CubicKey &s0 = src[0];
            int32_t at = -1;
            for (size_t i = 0; i < n; ++i)
                if (s0.time >= k.keys[i].time) at = int32_t(i);
            if (at < 0) {
                ++hits[1];
            } else {
                int32_t down = at;
                while (down >= 0 && k.keys[down].time >= s0.inTangent) --down;
                ++hits[down == at ? 3 : down < 0 ? 4 : 2];
                ++hits[down + 1 < int32_t(n) - 0 && at + 1 < int32_t(n) ? 5 : 6];
            }
        }
    }
    CheckPaths(ctx, "MergeSteps", kNames, hits);
}
