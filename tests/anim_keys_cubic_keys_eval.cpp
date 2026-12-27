// Differential tests for nGZSceneDBAnim::cSharedChannelCubicKeys (lane 261117k, row AN-1h part 2): face 2's key search
// (slots 50, 51), evaluators (54, 55, 56) and key-time edits (42, 43) (src/sg/cSharedChannelCubicKeys.eval.cpp; fixture
// tests/cubic_keys_fixture.h). Each runs through the side's own copy of face 2's vtable (the image's entry on A, ours on
// B), the slots it calls logged and forwarded to the image's, in all eight x87 modes (24 and 53 bits, every rounding),
// with NaNs (quiet, signalling, negative), infinities, -0 and denormals among keys and arguments. Floats are passed as
// their bits (a signalling NaN reaches the slot as it is); out words start as a sentinel and are recorded after.
#include "cubic_keys_fixture.h"

using namespace ckfx;

namespace {

Shape WithList(std::mt19937 &rng, ListShape l, uint32_t &channel)
{
    Shape sh = RandomShape(rng, 3, 4);
    channel = uint32_t(rng() % (sh.lists.size() + 1));
    sh.lists.insert(sh.lists.begin() + channel, std::move(l));
    if (sh.outerCap < sh.lists.size()) sh.outerCap = uint32_t(sh.lists.size());
    if (rng() % 6) sh.maxTime = LatestOf(sh);
    return sh;
}
// A time near the list's keys: one of them, between two, before the first, after the last, or special.
float TimeNear(std::mt19937 &rng, const ListShape &l)
{
    const uint32_t r = rng() % 10;
    const size_t n = l.keys.size();
    if (n && r < 4) return l.keys[rng() % n].time;
    if (n > 1 && r < 7) {
        const size_t i = rng() % (n - 1);
        return l.keys[i].time + (l.keys[i + 1].time - l.keys[i].time) * float(rng() % 9) / 8.0f;
    }
    if (n && r == 7) return l.keys[0].time - float(1 + rng() % 8);
    if (n && r == 8) return l.keys[n - 1].time + float(rng() % 8);
    return SpecialOr(rng, float(int(rng() % 400) - 100) / 4.0f, 3);
}
uint32_t StartHint(std::mt19937 &rng, size_t n)
{
    const uint32_t r = rng() % 8;
    if (r == 0) return 0x80000000u | rng();
    if (r == 1) return uint32_t(n) + rng() % 4;
    return n ? uint32_t(rng() % n) : rng() % 3;
}
constexpr uint32_t kUnset = 0x5e5e5e5e;

} // namespace

DIFF_TEST(AnimKeys_CubicKeys_FindKey, 0x9e4520)
{
    Init(ctx);
    std::mt19937 rng(0xc0e4520);
    static const char *const kNames[] = {"empty list", "forward", "backward, found", "backward, none", "a NaN time",
                                         "start past the end", "one key", "a NaN key time", "equal times"};
    unsigned hits[9] = {};
    for (int t = 0; t < 2400; ++t) {
        uint32_t ch;
        ListShape l = rng() % 2 ? SortedList(rng, 1, 8) : RandomList(rng, 8);
        if (!l.keys.empty() && rng() % 10 == 0) l.keys[rng() % l.keys.size()].time = BitsFloat(rng() % 2 ? kQNaN : kNegNaN);
        if (rng() % 12 == 0) l.keys.clear();
        Shape sh = WithList(rng, l, ch);
        const ListShape &k = sh.lists[ch];
        const float time = TimeNear(rng, k);
        const uint32_t start = StartHint(rng, k.keys.size());
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[50] = side ? Addr(&Face::FindKey) : gImgKeys[50]; },
                             [&](Side &sd, Blob &out) {
                                 out.push_back(uint32_t(Slot<int32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t)>(
                                     sd.Face2(), 50)(sd.Face2(), FloatBits(time), start, ch)));
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "FindKey", uint32_t(t));
        const size_t n = k.keys.size();
        if (!n) {
            ++hits[0];
            continue;
        }
        const size_t at = start < n ? start : n - 1;
        const int32_t r = int32_t(res[0][1]);
        if (time >= k.keys[at].time) ++hits[1];
        else ++hits[r >= 0 ? 2 : 3];
        if (std::isnan(time)) ++hits[4];
        if (start >= n) ++hits[5];
        if (n == 1) ++hits[6];
        bool nanKey = false, equal = false;
        for (size_t i = 0; i < n; ++i) {
            nanKey |= std::isnan(k.keys[i].time);
            if (i) equal |= k.keys[i].time == k.keys[i - 1].time;
        }
        if (nanKey) ++hits[7];
        if (equal) ++hits[8];
    }
    CheckPaths(ctx, "FindKey", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_FindKeyRange, 0x9e45b0)
{
    Init(ctx);
    std::mt19937 rng(0xc0e45b0);
    static const char *const kNames[] = {"empty list", "forward", "backward, found", "backward, none", "a NaN time",
                                         "start past the end", "the same out word", "first after last",
                                         "a NaN key time"};
    unsigned hits[9] = {};
    for (int t = 0; t < 2400; ++t) {
        uint32_t ch;
        ListShape l = rng() % 2 ? SortedList(rng, 1, 8) : RandomList(rng, 8);
        if (!l.keys.empty() && rng() % 10 == 0) l.keys[rng() % l.keys.size()].time = BitsFloat(rng() % 2 ? kQNaN : kNegNaN);
        if (rng() % 12 == 0) l.keys.clear();
        Shape sh = WithList(rng, l, ch);
        const ListShape &k = sh.lists[ch];
        float t1 = TimeNear(rng, k), t2 = TimeNear(rng, k);
        if (rng() % 2 && t2 < t1) std::swap(t1, t2);
        const uint32_t start = StartHint(rng, k.keys.size());
        const bool alias = rng() % 5 == 0;
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[51] = side ? Addr(&Face::FindKeyRange) : gImgKeys[51]; },
                             [&](Side &sd, Blob &out) {
                                 uint32_t w[2] = {kUnset, kUnset};
                                 auto *first = reinterpret_cast<int32_t *>(&w[0]);
                                 auto *last = reinterpret_cast<int32_t *>(alias ? &w[0] : &w[1]);
                                 const uint32_t r = Slot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t,
                                                                               uint32_t, int32_t *, int32_t *)>(
                                     sd.Face2(), 51)(sd.Face2(), FloatBits(t1), FloatBits(t2), start, ch, first, last);
                                 out.push_back(r & 0xff), out.push_back(w[0]), out.push_back(w[1]);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "FindKeyRange", uint32_t(t));
        const size_t n = k.keys.size();
        if (alias) ++hits[6];
        if (!n) {
            ++hits[0];
            continue;
        }
        const size_t at = start < n ? start : n - 1;
        if (t1 >= k.keys[at].time) ++hits[1];
        else if (!alias) ++hits[int32_t(res[0][2]) >= 0 ? 2 : 3];
        if (std::isnan(t1) || std::isnan(t2)) ++hits[4];
        if (start >= n) ++hits[5];
        if (!alias && int32_t(res[0][2]) > int32_t(res[0][3])) ++hits[7];
        for (const CubicKey &key : k.keys)
            if (std::isnan(key.time)) {
                ++hits[8];
                break;
            }
    }
    CheckPaths(ctx, "FindKeyRange", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_Evaluate, 0x9e40d0)
{
    Init(ctx);
    std::mt19937 rng(0xc0e40d0);
    static const char *const kNames[] = {"before the first key", "at or after the last", "between keys", "equal times",
                                         "a NaN time", "one key", "the out word is the index", "a special key",
                                         "slot 50 answers a step"};
    unsigned hits[9] = {};
    for (int t = 0; t < 2400; ++t) {
        uint32_t ch;
        // (never an empty list: the original reads its first key)
        ListShape l = rng() % 3 ? SortedList(rng, 1, 8) : RandomList(rng, 8);
        if (l.keys.empty()) l.keys.push_back({RandomValue(rng), RandomValue(rng), RandomValue(rng), RandomValue(rng)});
        if (l.cap < l.keys.size()) l.cap = uint32_t(l.keys.size());
        Shape sh = WithList(rng, l, ch);
        const ListShape &k = sh.lists[ch];
        const float time = TimeNear(rng, k);
        const uint32_t start = StartHint(rng, k.keys.size());
        const bool alias = rng() % 5 == 0;
        bool step = false;
        gPick50 = PickIndex(rng, k.keys, 4, step);
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) {
                                 sd.vt2[56] = side ? Addr(&Face::Evaluate) : gImgKeys[56];
                                 sd.vt2[50] = reinterpret_cast<void *>(&K50Pick);
                             },
                             [&](Side &sd, Blob &out) {
                                 uint32_t w[2] = {start, kUnset};
                                 auto *index = reinterpret_cast<int32_t *>(&w[0]);
                                 uint32_t *o = alias ? &w[0] : &w[1];
                                 const uint32_t r = Slot<uint32_t(__thiscall *)(void *, uint32_t, int32_t *, uint32_t, uint32_t *)>(
                                     sd.Face2(), 56)(sd.Face2(), FloatBits(time), index, ch, o);
                                 out.push_back(r & 0xff), out.push_back(w[0]), out.push_back(w[1]);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "Evaluate", uint32_t(t));
        const size_t n = k.keys.size();
        // (the index slot 50 answered is in the log: the call's own result word says which path)
        const bool ok = (res[0][1] & 0xff) != 0;
        if (ok) {
            ++hits[2];
            for (size_t i = 1; i < n; ++i)
                if (k.keys[i].time == k.keys[i - 1].time || !(k.keys[i].time > k.keys[i - 1].time)) {
                    ++hits[3];
                    break;
                }
        } else if (!alias) {
            ++hits[res[0][2] == 0 && !(time >= k.keys[0].time) ? 0 : 1];
        }
        if (std::isnan(time)) ++hits[4];
        if (n == 1) ++hits[5];
        if (alias) ++hits[6];
        for (const CubicKey &key : k.keys)
            if (!std::isfinite(key.value) || !std::isfinite(key.outTangent) || !std::isfinite(key.inTangent)) {
                ++hits[7];
                break;
            }
        if (step) ++hits[8];
    }
    gPick50 = -2;
    CheckPaths(ctx, "Evaluate", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_Hermite, 0x9e3e50)
{
    Init(ctx);
    std::mt19937 rng(0xc0e3e50);
    static const char *const kNames[] = {"before the first key", "at or after the last", "between keys", "equal times",
                                         "a NaN time", "one key", "value and slope the same word", "index aliased",
                                         "slot 50 answers a step"};
    unsigned hits[9] = {};
    for (int t = 0; t < 2400; ++t) {
        uint32_t ch;
        // (never an empty list, nor no target: slot 47 would read the first key of an empty list, and the key before the
        // first when slot 52 answers 0 for no target)
        gK.target = P(&F(kTarget));
        ListShape l = rng() % 3 ? SortedList(rng, 1, 8) : RandomList(rng, 8);
        if (l.keys.empty()) l.keys.push_back({RandomValue(rng), RandomValue(rng), RandomValue(rng), RandomValue(rng)});
        if (l.cap < l.keys.size()) l.cap = uint32_t(l.keys.size());
        Shape sh = WithList(rng, l, ch);
        const ListShape &k = sh.lists[ch];
        const float time = TimeNear(rng, k);
        const uint32_t start = StartHint(rng, k.keys.size());
        const uint32_t alias = rng() % 6;
        bool step = false;
        gPick50 = PickIndex(rng, k.keys, 4, step);
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) {
                                 sd.vt2[55] = side ? Addr(&Face::Hermite) : gImgKeys[55];
                                 sd.vt2[50] = reinterpret_cast<void *>(&K50Pick);
                                 LogSlot(sd, 45);
                             },
                             [&](Side &sd, Blob &out) {
                                 uint32_t w[3] = {start, kUnset, kUnset};
                                 auto *index = reinterpret_cast<int32_t *>(&w[0]);
                                 float *value = reinterpret_cast<float *>(&w[1]);
                                 float *slope = reinterpret_cast<float *>(alias == 1 ? &w[1] : &w[2]);
                                 if (alias == 2) value = reinterpret_cast<float *>(&w[0]);
                                 if (alias == 3) slope = reinterpret_cast<float *>(&w[0]);
                                 const uint32_t r = Slot<uint32_t(__thiscall *)(void *, uint32_t, int32_t *, uint32_t, float *,
                                                                               float *)>(sd.Face2(), 55)(
                                     sd.Face2(), FloatBits(time), index, ch, value, slope);
                                 out.push_back(r & 0xff), out.push_back(w[0]), out.push_back(w[1]), out.push_back(w[2]);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "Hermite", uint32_t(t));
        const size_t n = k.keys.size();
        if (res[0][1] & 0xff) {
            ++hits[2];
            for (size_t i = 1; i < n; ++i)
                if (!(k.keys[i].time > k.keys[i - 1].time)) {
                    ++hits[3];
                    break;
                }
        } else if (alias < 2) {
            ++hits[res[0][2] == 0 && !(time >= k.keys[0].time) ? 0 : 1];
        }
        if (std::isnan(time)) ++hits[4];
        if (n == 1) ++hits[5];
        if (alias == 1) ++hits[6];
        if (alias == 2 || alias == 3) ++hits[7];
        if (step) ++hits[8];
    }
    gPick50 = -2;
    CheckPaths(ctx, "Hermite", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_EvaluateRange, 0x9e4200)
{
    Init(ctx);
    std::mt19937 rng(0xc0e4200);
    static const char *const kNames[] = {"first at or after the last key", "last before the first key", "curve",
                                         "a step held", "a step passed", "first before the first key", "a NaN time",
                                         "a NaN hold", "both points the same word", "start aliased", "one key"};
    unsigned hits[11] = {};
    for (int t = 0; t < 3200; ++t) {
        uint32_t ch;
        // (sorted finite times and t1 <= t2: the original walks past the list when slot 51's first index is past its
        // last, and reads before an empty list)
        ListShape l = SortedList(rng, 1, 9);
        // One case in four: NaNs of different payloads among the values and tangents (the curve's operand order).
        if (rng() % 4 == 0) {
            static const uint32_t kNaNs[] = {0x7fc00000, 0x7fc00111, 0xffc00123, 0x7fa00001, 0x7fc00222, 0xffc00333};
            for (CubicKey &key : l.keys) {
                if (rng() % 2) key.value = BitsFloat(kNaNs[rng() % 6]);
                if (rng() % 2) key.inTangent = BitsFloat(kNaNs[rng() % 6]);
                if (rng() % 2) key.outTangent = BitsFloat(kNaNs[rng() % 6]);
            }
        }
        Shape sh = WithList(rng, l, ch);
        const ListShape &k = sh.lists[ch];
        float t1 = TimeNear(rng, k), t2 = TimeNear(rng, k);
        if (std::isnan(t1)) t1 = k.keys[0].time - 1.0f;
        if (t2 < t1) std::swap(t1, t2);
        float hold = rng() % 4 ? TimeNear(rng, k) : RandomValue(rng);
        const uint32_t start = StartHint(rng, k.keys.size());
        const uint32_t alias = rng() % 6;
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) {
                                 sd.vt2[54] = side ? Addr(&Face::EvaluateRange) : gImgKeys[54];
                                 LogSlot(sd, 51);
                             },
                             [&](Side &sd, Blob &out) {
                                 uint32_t w[3] = {start, kUnset, kUnset};
                                 auto *st = &w[0];
                                 float *v1 = reinterpret_cast<float *>(&w[1]);
                                 float *v2 = reinterpret_cast<float *>(alias == 1 ? &w[1] : &w[2]);
                                 if (alias == 2) v1 = reinterpret_cast<float *>(&w[0]);
                                 const uint32_t r = Slot<uint32_t(__thiscall *)(void *, uint32_t, uint32_t, uint32_t,
                                                                               uint32_t *, uint32_t, float *, float *)>(
                                     sd.Face2(), 54)(sd.Face2(), FloatBits(t1), FloatBits(t2), FloatBits(hold), st, ch, v1,
                                                     v2);
                                 out.push_back(r == P(v2)), out.push_back(w[0]), out.push_back(w[1]), out.push_back(w[2]);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "EvaluateRange", uint32_t(t));
        const size_t n = k.keys.size();
        // where the keys before t1 and t2 are (as slot 51 finds them on sorted keys)
        int32_t first = -1, last = -1;
        for (size_t i = 0; i < n; ++i) {
            if (t1 >= k.keys[i].time) first = int32_t(i);
            if (!(k.keys[i].time > t2)) last = int32_t(i);
        }
        if (std::isnan(t1)) first = -1;
        if (first >= int32_t(n) - 1) ++hits[0];
        else if (last <= -1) ++hits[1];
        else {
            ++hits[2];
            for (int32_t i = first < 0 ? 0 : first; i < last; ++i)
                if (k.keys[i + 1].time == k.keys[i].time) {
                    ++hits[hold >= k.keys[i].time ? 4 : 3];
                    break;
                }
            if (first <= -1) ++hits[5];
        }
        if (std::isnan(t2)) ++hits[6];
        if (std::isnan(hold)) ++hits[7];
        if (alias == 1) ++hits[8];
        if (alias == 2) ++hits[9];
        if (n == 1) ++hits[10];
    }
    CheckPaths(ctx, "EvaluateRange", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_ShiftKeyTimes, 0x9e53d0)
{
    Init(ctx);
    std::mt19937 rng(0xc0e53d0);
    static const char *const kNames[] = {"mode 33", "another mode", "moved", "kept (the one before is a second less)",
                                         "a NaN or huge time", "a negative time", "no components", "an empty list"};
    unsigned hits[8] = {};
    for (int t = 0; t < 1600; ++t) {
        Shape sh = RandomShape(rng, 4, 0);
        sh.lists.clear();
        const uint32_t lists = 1 + rng() % 4;
        bool moved = false, kept = false, nan = false, negative = false, empty = false;
        for (uint32_t i = 0; i < lists; ++i) {
            ListShape l;
            const uint32_t n = rng() % 9;
            for (uint32_t j = 0; j < n; ++j) {
                const float base = float(int(rng() % 7) * 100 - 200);
                const uint32_t r = rng() % 10;
                float time = r < 3 ? base + 67.0f : r < 5 ? base + 34.0f : r < 7 ? base + 66.0f : r == 7 ? base + 67.5f
                             : r == 8 ? base + 33.0f : SpecialOr(rng, float(rng() % 1000) / 4.0f, 3);
                if (rng() % 16 == 0) time = 3.0e9f;
                if (j && rng() % 3 == 0) time = l.keys.back().time + 1.0f; // (a second after the one before)
                l.keys.push_back({time, RandomValue(rng), RandomValue(rng), RandomValue(rng)});
                nan |= std::isnan(time) || std::fabs(time) > 2.1e9f;
                negative |= time < 0.0f;
            }
            l.cap = n + rng() % 3;
            empty |= n == 0;
            sh.lists.push_back(l);
        }
        sh.outerCap = lists;
        gK.components = int32_t(rng() % (lists + 1));
        gK.target = P(&F(kTarget));
        const uint32_t mode = rng() % 2 ? 33 : rng() % 3 ? 34 : rng();
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[42] = side ? Addr(&Face::ShiftKeyTimes) : gImgKeys[42]; },
                             [&](Side &sd, Blob &) {
                                 Slot<void(__thiscall *)(void *, uint32_t)>(sd.Face2(), 42)(sd.Face2(), mode);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "ShiftKeyTimes", uint32_t(t));
        ++hits[mode == 33 ? 0 : 1];
        // moved / kept: compare the lists before and after on side A
        for (uint32_t c = 0; c < uint32_t(gK.components); ++c)
            for (const CubicKey &key : sh.lists[c].keys) {
                const int32_t r = std::isnan(key.time) || std::fabs(key.time) > 2.1e9f ? -48 : int32_t(key.time) % 100;
                if (r == 67 || (mode != 33 && r == 34)) {
                    moved = true;
                    if (&key != &sh.lists[c].keys[0] && (&key - 1)->time == key.time - 1.0f) kept = true;
                }
            }
        if (moved) ++hits[2];
        if (kept) ++hits[3];
        if (nan) ++hits[4];
        if (negative) ++hits[5];
        if (gK.components == 0) ++hits[6];
        if (empty) ++hits[7];
    }
    CheckPaths(ctx, "ShiftKeyTimes", kNames, hits);
}

DIFF_TEST(AnimKeys_CubicKeys_FitTangents, 0x9e55c0)
{
    Init(ctx);
    std::mt19937 rng(0xc0e55c0);
    static const char *const kNames[] = {"distinct times", "equal times", "a special value", "at the list's start",
                                         "not at the start"};
    unsigned hits[5] = {};
    for (int t = 0; t < 1600; ++t) {
        uint32_t ch;
        ListShape l = SortedList(rng, 4, 10);
        Shape sh = WithList(rng, l, ch);
        const ListShape &k = sh.lists[ch];
        const uint32_t index = rng() % uint32_t(k.keys.size() - 3);
        Blob res[2];
        for (int s = 0; s < 2; ++s)
            res[s] = RunSide(s, sh, int(t % 8), [] {},
                             [](Side &sd, int side) { sd.vt2[43] = side ? Addr(&Face::FitTangents) : gImgKeys[43]; },
                             [&](Side &sd, Blob &) {
                                 Slot<void(__thiscall *)(void *, uint32_t, uint32_t)>(sd.Face2(), 43)(sd.Face2(), index, ch);
                             });
        ++ctx.cases;
        Same(ctx, res[0], res[1], "FitTangents", uint32_t(t));
        bool equal = false, special = false;
        for (uint32_t i = index; i < index + 4; ++i) {
            if (i > index && k.keys[i].time == k.keys[i - 1].time) equal = true;
            if (!std::isfinite(k.keys[i].value)) special = true;
        }
        if (k.keys[index + 3].time == k.keys[index].time) equal = true;
        ++hits[equal ? 1 : 0];
        if (special) ++hits[2];
        ++hits[index == 0 ? 3 : 4];
    }
    CheckPaths(ctx, "FitTangents", kNames, hits);
}
