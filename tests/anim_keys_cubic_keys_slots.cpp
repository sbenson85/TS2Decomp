// Differential tests for nGZSceneDBAnim::cSharedChannelCubicKeys (lane 261117h, row AN-1h), part 2: the key lists'
// small face 2 slots (src/sg/cSharedChannelCubicKeys.cpp; fixture tests/cubic_keys_fixture.h). Each runs through the
// side's own copy of face 2's vtable (the image's entry on A, ours on B), over lists empty, filled and at capacity, some
// of them big (the vector's big-block allocation). The float bodies run in all eight x87 modes (24 and 53 bits, every
// rounding) with NaNs (quiet, signalling, negative), infinities, -0 and denormals among the keys and arguments.
#include "cubic_keys_fixture.h"

using namespace ckfx;

namespace {

// A shape with at least one list, the latest time as the class keeps it.
Shape ListsShape(std::mt19937 &rng, uint32_t maxLists, uint32_t maxKeys, unsigned bigOneIn = 0)
{
    Shape sh = RandomShape(rng, maxLists, maxKeys, bigOneIn);
    while (sh.lists.empty()) sh.lists.push_back(RandomList(rng, maxKeys));
    if (sh.outerCap < sh.lists.size()) sh.outerCap = uint32_t(sh.lists.size());
    if (rng() % 6) sh.maxTime = LatestOf(sh);
    return sh;
}
uint32_t AnyList(std::mt19937 &rng, const Shape &sh) { return rng() % uint32_t(sh.lists.size()); }
// A list with keys (one is made when none has).
uint32_t KeyedList(std::mt19937 &rng, Shape &sh)
{
    std::vector<uint32_t> keyed;
    for (uint32_t i = 0; i < sh.lists.size(); ++i)
        if (!sh.lists[i].keys.empty()) keyed.push_back(i);
    if (keyed.empty()) {
        const uint32_t i = AnyList(rng, sh);
        sh.lists[i].keys.push_back({1.0f, 2.0f, 3.0f, 4.0f});
        if (sh.lists[i].cap < 1) sh.lists[i].cap = 1;
        return i;
    }
    return keyed[rng() % keyed.size()];
}
float RandomArg(std::mt19937 &rng) { return SpecialOr(rng, float(int(rng() % 4001) - 2000) / 16.0f, 6); }
float Bits(uint32_t u) { return BitsFloat(u); }

} // namespace

DIFF_TEST(AnimKeys_CubicKeys_RecomputeMaxTime, 0x9e3590)
{
    Init(ctx);
    std::mt19937 rng(0xc0e3590);
    auto orig = ctx.Original<void(__thiscall *)(void *)>(0x9e3590);
    auto ours = reinterpret_cast<void(__thiscall *)(void *)>(Addr(&Face::RecomputeMaxTime));
    static const char *const kNames[] = {"no lists", "empty lists among them", "a NaN last time", "all times negative"};
    unsigned hits[4] = {};
    for (int t = 0; t < 1200; ++t) {
        Shape sh = RandomShape(rng, 5, 4);
        bool empty = false, nan = false, negative = !sh.lists.empty();
        for (ListShape &l : sh.lists) {
            if (rng() % 4 == 0)
                for (CubicKey &k : l.keys) k.time = -std::fabs(k.time) - 1.0f;
            if (!l.keys.empty() && rng() % 12 == 0) l.keys.back().time = BitsFloat(rng() % 2 ? kQNaN : kNegNaN);
            empty |= l.keys.empty();
            if (!l.keys.empty()) nan |= std::isnan(l.keys.back().time), negative &= l.keys.back().time < 0.0f;
        }
        sh.maxTime = RandomValue(rng);
        Blob r[2];
        for (int s = 0; s < 2; ++s)
            r[s] = RunSide(s, sh, int(t % 8), [] {}, [](Side &, int) {},
                           [&](Side &sd, Blob &out) {
                               (s ? ours : orig)(sd.obj);
                               out.push_back(0x3590);
                           });
        ++ctx.cases;
        Same(ctx, r[0], r[1], "RecomputeMaxTime", uint32_t(t));
        if (sh.lists.empty()) ++hits[0];
        if (empty) ++hits[1];
        if (nan) ++hits[2];
        if (negative) ++hits[3];
    }
    CheckPaths(ctx, "RecomputeMaxTime", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_ReserveKeys, 0x9e5210)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e5210);
    static const char *const kNames[] = {"within the capacity", "grows", "grows to a big block", "from a big block",
                                         "allocation fails", "empty list"};
    unsigned hits[6] = {};
    for (int t = 0; t < 1200; ++t) {
        Shape sh = ListsShape(rng, 3, 5, 12);
        const uint32_t ch = AnyList(rng, sh);
        const ListShape &l = sh.lists[ch];
        const uint32_t r = rng() % 6;
        const uint32_t count = r == 0 ? l.cap : r == 1 ? uint32_t(rng() % (l.cap + 1)) : r == 2 ? 256 + rng() % 64
                               : r == 3 ? 0 : l.cap + 1 + rng() % 12;
        gFailAt = rng() % 5 == 0 ? 1 : 0;
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, -1, [] {},
                             [](Side &sd, int side) { sd.vt2[29] = side ? Addr(&Face::ReserveKeys) : gImgKeys[29]; },
                             [&](Side &sd, Blob &out) {
                                 Slot<void(__thiscall *)(void *, uint32_t, uint32_t)>(sd.Face2(), 29)(sd.Face2(), count, ch);
                                 out.push_back(0x5210);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "ReserveKeys", uint32_t(t));
        const bool grows = count > l.cap;
        ++hits[grows ? 1 : 0];
        if (grows && count * 16 >= 0x1000) ++hits[2];
        if (l.cap * 16 >= 0x1000) ++hits[3];
        if (grows && gFailAt) ++hits[4];
        if (l.keys.empty()) ++hits[5];
    }
    gFailAt = 0;
    CheckPaths(ctx, "ReserveKeys", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_AddKey, 0x9e31d0)
{
    Init(ctx);
    NewPatch patch;
    std::mt19937 rng(0xc0e31d0);
    static const char *const kNames[] = {"fewer than two keys", "replaces", "same time, not replacing",
                                         "another time", "a NaN time", "grows", "allocation fails", "no target",
                                         "new latest time", "junk above the bool"};
    unsigned hits[10] = {};
    for (int t = 0; t < 2400; ++t) {
        Shape sh = ListsShape(rng, 3, 5, 30);
        const uint32_t ch = AnyList(rng, sh);
        ListShape &l = sh.lists[ch];
        if (rng() % 4 == 0) l.cap = uint32_t(l.keys.size()); // at capacity: the push grows the block
        const uint32_t n = uint32_t(l.keys.size());
        gK.target = rng() % 8 == 0 ? 0 : P(&F(kTarget));
        const uint32_t r = rng() % 8;
        float time;
        if (n >= 2 && r < 4) time = l.keys[n - 2].time; // (the one before the last: the replace check's)
        else if (r == 4) time = BitsFloat(rng() % 2 ? kQNaN : kSNaN);
        else if (r == 5) time = sh.maxTime;
        else time = RandomArg(rng);
        const float v = RandomArg(rng), in = RandomArg(rng), o = RandomArg(rng);
        const uint32_t replace = rng() % 3 == 0 ? rng() & ~0xffu : rng() % 3 == 0 ? (rng() | 1) : rng() % 2;
        gFailAt = rng() % 6 == 0 ? 1 : 0;
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[30] = side ? Addr(&Face::AddKey) : gImgKeys[30]; },
                             [&](Side &sd, Blob &out) {
                                 // (the floats as their bits: a signalling NaN reaches the slot as it is)
                                 Slot<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t)>(
                                     sd.Face2(), 30)(sd.Face2(), FloatBits(time), FloatBits(v), FloatBits(in), FloatBits(o), ch,
                                                     replace);
                                 out.push_back(0x31d0);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "AddKey", uint32_t(t));
        const bool counted = gK.target && n >= 2;
        const bool same = counted && time == l.keys[n - 2].time;
        if (!counted) ++hits[0];
        if (same && (replace & 0xff)) ++hits[1];
        if (same && !(replace & 0xff)) ++hits[2];
        if (counted && !same) ++hits[3];
        if (std::isnan(time)) ++hits[4];
        if (n == l.cap && !(same && (replace & 0xff))) ++hits[5];
        if (res[0][0] == 2) ++hits[6];
        if (!gK.target) ++hits[7];
        if (time > sh.maxTime) ++hits[8];
        if (replace > 0xff) ++hits[9];
    }
    gFailAt = 0;
    CheckPaths(ctx, "AddKey", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_EraseKey, 0x9e51b0)
{
    Init(ctx);
    std::mt19937 rng(0xc0e51b0);
    static const char *const kNames[] = {"the latest time", "not the latest", "the last key", "a middle key", "NaN time"};
    unsigned hits[5] = {};
    for (int t = 0; t < 1600; ++t) {
        Shape sh = ListsShape(rng, 3, 5, 30);
        const uint32_t ch = KeyedList(rng, sh);
        ListShape &l = sh.lists[ch];
        const uint32_t n = uint32_t(l.keys.size());
        const uint32_t index = rng() % 2 ? n - 1 : rng() % n;
        if (rng() % 16 == 0) l.keys[index].time = BitsFloat(rng() % 2 ? kQNaN : kNegNaN);
        if (rng() % 3 == 0) sh.maxTime = l.keys[index].time;
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[32] = side ? Addr(&Face::EraseKey) : gImgKeys[32]; },
                             [&](Side &sd, Blob &out) {
                                 Slot<void(__thiscall *)(void *, uint32_t, uint32_t)>(sd.Face2(), 32)(sd.Face2(), index, ch);
                                 out.push_back(0x51b0);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "EraseKey", uint32_t(t));
        ++hits[l.keys[index].time == sh.maxTime ? 0 : 1];
        ++hits[index == n - 1 ? 2 : 3];
        if (std::isnan(l.keys[index].time)) ++hits[4];
    }
    CheckPaths(ctx, "EraseKey", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_ClearKeys, 0x9e3530)
{
    Init(ctx);
    std::mt19937 rng(0xc0e3530);
    static const char *const kNames[] = {"empty already", "keys", "other lists keyed"};
    unsigned hits[3] = {};
    for (int t = 0; t < 800; ++t) {
        Shape sh = ListsShape(rng, 4, 5, 30);
        const uint32_t ch = AnyList(rng, sh);
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[33] = side ? Addr(&Face::ClearKeys) : gImgKeys[33]; },
                             [&](Side &sd, Blob &out) {
                                 Slot<void(__thiscall *)(void *, uint32_t)>(sd.Face2(), 33)(sd.Face2(), ch);
                                 out.push_back(0x3530);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "ClearKeys", uint32_t(t));
        ++hits[sh.lists[ch].keys.empty() ? 0 : 1];
        for (uint32_t i = 0; i < sh.lists.size(); ++i)
            if (i != ch && !sh.lists[i].keys.empty()) {
                ++hits[2];
                break;
            }
    }
    CheckPaths(ctx, "ClearKeys", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_ClearAllKeys, 0x9e3560)
{
    Init(ctx);
    std::mt19937 rng(0xc0e3560);
    static const char *const kNames[] = {"no lists", "lists"};
    unsigned hits[2] = {};
    for (int t = 0; t < 400; ++t) {
        Shape sh = RandomShape(rng, 4, 5, 30);
        sh.maxTime = RandomValue(rng);
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[34] = side ? Addr(&Face::ClearAllKeys) : gImgKeys[34]; },
                             [&](Side &sd, Blob &out) {
                                 Slot<void(__thiscall *)(void *)>(sd.Face2(), 34)(sd.Face2());
                                 out.push_back(0x3560);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "ClearAllKeys", uint32_t(t));
        ++hits[sh.lists.empty() ? 0 : 1];
    }
    CheckPaths(ctx, "ClearAllKeys", kNames, hits);
}

namespace {
template <unsigned SlotN> void SetFieldTest(difftest::Context &ctx, void *ours, const char *what, uint32_t seed)
{
    Init(ctx);
    std::mt19937 rng(seed);
    static const char *const kNames[] = {"a NaN", "a signalling NaN", "a number"};
    unsigned hits[3] = {};
    for (int t = 0; t < 640; ++t) {
        Shape sh = ListsShape(rng, 3, 5, 30);
        const uint32_t ch = KeyedList(rng, sh);
        const uint32_t index = rng() % uint32_t(sh.lists[ch].keys.size());
        const uint32_t r = rng() % 4;
        const float value = r == 0 ? Bits(kSNaN) : r == 1 ? Bits(rng() % 2 ? kQNaN : kNegNaN) : RandomArg(rng);
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [&](Side &sd, int side) { sd.vt2[SlotN] = side ? ours : gImgKeys[SlotN]; },
                             [&](Side &sd, Blob &out) {
                                 // (the float as its bits: a signalling NaN reaches the slot as it is)
                                 Slot<void(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(sd.Face2(), SlotN)(
                                     sd.Face2(), FloatBits(value), index, ch);
                                 out.push_back(SlotN);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], what, uint32_t(t));
        ++hits[r == 0 ? 1 : std::isnan(value) ? 0 : 2];
    }
    CheckPaths(ctx, what, kNames, hits);
}
} // namespace

DIFF_TEST(AnimKeys_CubicKeys_SetKeyTime, 0x9e5370)
{
    SetFieldTest<35>(ctx, Addr(&Face::SetKeyTime), "SetKeyTime", 0xc0e5370);
}
DIFF_TEST(AnimKeys_CubicKeys_SetKeyValue, 0x9e52e0)
{
    SetFieldTest<36>(ctx, Addr(&Face::SetKeyValue), "SetKeyValue", 0xc0e52e0);
}
DIFF_TEST(AnimKeys_CubicKeys_SetKeyInTangent, 0x9e5310)
{
    SetFieldTest<37>(ctx, Addr(&Face::SetKeyInTangent), "SetKeyInTangent", 0xc0e5310);
}
DIFF_TEST(AnimKeys_CubicKeys_SetKeyOutTangent, 0x9e5340)
{
    SetFieldTest<38>(ctx, Addr(&Face::SetKeyOutTangent), "SetKeyOutTangent", 0xc0e5340);
}

DIFF_TEST(AnimKeys_CubicKeys_SetFlag89, 0x9e53c0)
{
    Init(ctx);
    std::mt19937 rng(0xc0e53c0);
    static const char *const kNames[] = {"clear", "set", "junk"};
    unsigned hits[3] = {};
    for (int t = 0; t < 240; ++t) {
        Shape sh = RandomShape(rng, 2, 2);
        sh.flag89 = uint8_t(t % 3 == 2 ? 2 + rng() % 250 : t % 3);
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, -1, [] {},
                             [](Side &sd, int side) { sd.vt2[40] = side ? Addr(&Face::MarkSteps) : gImgKeys[40]; },
                             [&](Side &sd, Blob &out) {
                                 Slot<void(__thiscall *)(void *)>(sd.Face2(), 40)(sd.Face2());
                                 out.push_back(0x53c0);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "MarkSteps", uint32_t(t));
        ++hits[t % 3];
    }
    CheckPaths(ctx, "MarkSteps", kNames, hits);
}

namespace {
template <unsigned SlotN> void CountTest(difftest::Context &ctx, void *ours, const char *what, uint32_t seed)
{
    Init(ctx);
    std::mt19937 rng(seed);
    static const char *const kNames[] = {"no target", "empty", "keys", "a big block"};
    unsigned hits[4] = {};
    for (int t = 0; t < 600; ++t) {
        Shape sh = ListsShape(rng, 3, 6, 8);
        const uint32_t ch = AnyList(rng, sh);
        gK.target = rng() % 4 == 0 ? 0 : P(&F(kTarget));
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, -1, [] {},
                             [&](Side &sd, int side) { sd.vt2[SlotN] = side ? ours : gImgKeys[SlotN]; },
                             [&](Side &sd, Blob &out) {
                                 out.push_back(Slot<uint32_t(__thiscall *)(void *, uint32_t)>(sd.Face2(), SlotN)(sd.Face2(), ch));
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], what, uint32_t(t));
        if (!gK.target) ++hits[0];
        else ++hits[sh.lists[ch].keys.empty() ? 1 : 2];
        if (gK.target && sh.lists[ch].cap * 16 >= 0x1000) ++hits[3];
    }
    CheckPaths(ctx, what, kNames, hits);
}
} // namespace

DIFF_TEST(AnimKeys_CubicKeys_KeyCapacity, 0x9e3310)
{
    CountTest<44>(ctx, Addr(&Face::KeyCapacity), "KeyCapacity", 0xc0e3310);
}
DIFF_TEST(AnimKeys_CubicKeys_KeyCount, 0x9e4dd0)
{
    CountTest<52>(ctx, Addr(&Face::KeyCount), "KeyCount", 0xc0e4dd0);
}

DIFF_TEST(AnimKeys_CubicKeys_GetKey, 0x9e4d30)
{
    Init(ctx);
    std::mt19937 rng(0xc0e4d30);
    static const char *const kNames[] = {"distinct", "all three the same", "value and in tangent the same",
                                         "in and out tangents the same", "into the key itself", "a special field"};
    unsigned hits[6] = {};
    for (int t = 0; t < 1200; ++t) {
        Shape sh = ListsShape(rng, 3, 5);
        const uint32_t ch = KeyedList(rng, sh);
        const uint32_t index = rng() % uint32_t(sh.lists[ch].keys.size());
        const uint32_t alias = rng() % 5;
        uint32_t into[3];
        for (uint32_t &w : into) w = rng() % 4;
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[45] = side ? Addr(&Face::GetKey) : gImgKeys[45]; },
                             [&](Side &sd, Blob &out) {
                                 float outs[4] = {Bits(0x5e5e5e5e), Bits(0x5e5e5e5e), Bits(0x5e5e5e5e), Bits(0x5e5e5e5e)};
                                 float *p[3] = {&outs[0], &outs[1], &outs[2]};
                                 if (alias == 1) p[1] = p[2] = &outs[0];
                                 else if (alias == 2) p[1] = &outs[0];
                                 else if (alias == 3) p[2] = &outs[1];
                                 else if (alias == 4) {
                                     auto *key = reinterpret_cast<float *>(sd.lists[ch]->data() + index);
                                     for (int i = 0; i < 3; ++i) p[i] = key + into[i];
                                 }
                                 const float ret = Slot<float(__thiscall *)(void *, uint32_t, uint32_t, float *, float *, float *)>(
                                     sd.Face2(), 45)(sd.Face2(), index, ch, p[0], p[1], p[2]);
                                 out.push_back(FloatBits(ret));
                                 for (float f : outs) out.push_back(FloatBits(f));
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "GetKey", uint32_t(t));
        ++hits[alias];
        const CubicKey &k = sh.lists[ch].keys[index];
        for (float f : {k.time, k.value, k.inTangent, k.outTangent})
            if (!std::isfinite(f) || f == 0.0f) {
                ++hits[5];
                break;
            }
    }
    CheckPaths(ctx, "GetKey", kNames, hits);
}

namespace {
template <unsigned SlotN> void FieldTest(difftest::Context &ctx, void *ours, const char *what, uint32_t seed)
{
    Init(ctx);
    std::mt19937 rng(seed);
    static const char *const kNames[] = {"a number", "a special"};
    unsigned hits[2] = {};
    for (int t = 0; t < 800; ++t) {
        Shape sh = ListsShape(rng, 3, 5);
        const uint32_t ch = KeyedList(rng, sh);
        const uint32_t index = rng() % uint32_t(sh.lists[ch].keys.size());
        if (rng() % 3 == 0) {
            float &f = (&sh.lists[ch].keys[index].time)[SlotN - 46];
            f = SpecialOr(rng, f, 1);
        }
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [&](Side &sd, int side) { sd.vt2[SlotN] = side ? ours : gImgKeys[SlotN]; },
                             [&](Side &sd, Blob &out) {
                                 const float f = Slot<float(__thiscall *)(void *, uint32_t, uint32_t)>(sd.Face2(), SlotN)(
                                     sd.Face2(), index, ch);
                                 out.push_back(FloatBits(f));
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], what, uint32_t(t));
        const float f = (&sh.lists[ch].keys[index].time)[SlotN - 46];
        ++hits[std::isfinite(f) && f != 0.0f && std::fabs(f) >= FLT_MIN ? 0 : 1];
    }
    CheckPaths(ctx, what, kNames, hits);
}
} // namespace

DIFF_TEST(AnimKeys_CubicKeys_KeyTime, 0x9e4d10) { FieldTest<46>(ctx, Addr(&Face::KeyTime), "KeyTime", 0xc0e4d10); }
DIFF_TEST(AnimKeys_CubicKeys_KeyValue, 0x9e4c80) { FieldTest<47>(ctx, Addr(&Face::KeyValue), "KeyValue", 0xc0e4c80); }
DIFF_TEST(AnimKeys_CubicKeys_KeyInTangent, 0x9e4cb0)
{
    FieldTest<48>(ctx, Addr(&Face::KeyInTangent), "KeyInTangent", 0xc0e4cb0);
}
DIFF_TEST(AnimKeys_CubicKeys_KeyOutTangent, 0x9e4ce0)
{
    FieldTest<49>(ctx, Addr(&Face::KeyOutTangent), "KeyOutTangent", 0xc0e4ce0);
}
