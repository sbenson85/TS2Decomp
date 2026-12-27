// Differential tests for cAnimResourceConst's face slots over the target records (lane 261120a, row AN-5a): the
// searches and counts (slots 22-25, 50, 52, 55), the target's index (49), the key's group and instance (32), the
// header's property (35), its word +0 (36) and the phase (43). Fixture: tests/anim_res_fixture.h.
//   The face's vtable is a copy of the image's with slots 20 / 21 (GetTarget), 51 (TargetCount) and 45 (the angle)
//   replaced by logging stand-ins; the targets are eight stand-in records whose slots 28 (Kind), 29 (IsValidKind) and
//   34 (AnyChainMatches) answer in turn from a drawn list (bools with random upper bytes, kinds with near misses in
//   their upper bytes).
#include "anim_res_fixture.h"

namespace {

using namespace arfx;
using Sub = RA;

// ---- the face's and the targets' stand-ins ----
uint32_t gCount = 0;   // TargetCount's answer
unsigned gGets = 0;    // GetTarget calls (the target handed out cycles through the eight)
unsigned gAsks = 0;    // the targets' answers given
uint32_t gAnswers[64]; // their answers in turn
double gAngle = 0;     // slot 45's answer (a double: the code rounds it to a float)
uint8_t *gAngleStore = nullptr; // when set, slot 45 also stores gAngleStoreValue there (the header float it re-reads)
uint32_t gAngleStoreValue = 0;

void *__fastcall Get20(void *face, void *, uint32_t i)
{
    Ev(0x720), Ev(Rec(P(face))), Ev(i);
    MayThrow();
    return &gTargets[gGets++ & 7];
}
void *__fastcall Get21(void *face, void *, uint32_t i)
{
    Ev(0x721), Ev(Rec(P(face))), Ev(i);
    MayThrow();
    return &gTargets[gGets++ & 7];
}
uint32_t gCountMovesRecords = 0; // when set, slot 51 also repoints the records base (+0x48) there
uint32_t __fastcall Count51(void *face, void *)
{
    Ev(0x733), Ev(Rec(P(face)));
    MayThrow();
    if (gCountMovesRecords) Put(gObj + 0x48, gCountMovesRecords);
    return gCount;
}
double __fastcall Angle45(void *face, void *)
{
    Ev(0x745), Ev(Rec(P(face)));
    MayThrow();
    if (gAngleStore) Put(gAngleStore, gAngleStoreValue);
    return gAngle;
}
uint32_t __fastcall Kind28(Target *t, void *)
{
    Ev(0x828), Ev(t->index);
    MayThrow();
    return gAnswers[gAsks++ % 64];
}
uint32_t __fastcall Valid29(Target *t, void *)
{
    Ev(0x829), Ev(t->index);
    MayThrow();
    return gAnswers[gAsks++ % 64];
}
uint32_t __fastcall Chain34(Target *t, void *, uint32_t v)
{
    Ev(0x834), Ev(t->index), Ev(v);
    MayThrow();
    return gAnswers[gAsks++ % 64];
}
void __fastcall TargetUnexpected(Target *t, void *)
{
    std::fprintf(stderr, "anim_res_slots: unexpected target slot call (target %u)\n", t->index);
    std::abort();
}

// The object in gObj: the primary vtable (the image's: slot 3 GetKey reads the key at +0xc), the key drawn, the face's
// vtable copy, the header in gArea (name2 at gText), the records base `records`.
void Lay(std::mt19937 &fill, uint32_t records)
{
    Start();
    std::memset(gObj, 0, sizeof(gObj));
    PutP(gObj, GameAddress<void>(0xe66434));
    for (uint32_t off = 0xc; off < 0x1c; off += 4) Put(gObj + off, Drawn(fill()));
    void *const *const image = GameAddress<void *>(0xe66470);
    for (unsigned i = 0; i < 66; ++i) gFaceVt[i] = image[i];
    gFaceVt[20] = reinterpret_cast<void *>(&Get20);
    gFaceVt[21] = reinterpret_cast<void *>(&Get21);
    gFaceVt[51] = reinterpret_cast<void *>(&Count51);
    gFaceVt[45] = reinterpret_cast<void *>(&Angle45);
    PutP(gObj + 0x2c, gFaceVt);
    for (uint32_t off = 0; off < 0x40; off += 4) Put(gArea + off, Drawn(fill()));
    PutP(gArea + 0x18, gText);
    PutP(gObj + 0x44, gArea);
    Put(gObj + 0x48, records);
    for (unsigned i = 0; i < 40; ++i) gTargetVt[i] = reinterpret_cast<void *>(&TargetUnexpected);
    gTargetVt[28] = reinterpret_cast<void *>(&Kind28);
    gTargetVt[29] = reinterpret_cast<void *>(&Valid29);
    gTargetVt[34] = reinterpret_cast<void *>(&Chain34);
    for (unsigned i = 0; i < 8; ++i) gTargets[i] = Target{reinterpret_cast<void **>(gTargetVt), i, {0, 0}};
    gGets = gAsks = 0;
    gProbe[0] = gObj + 0x44, gProbe[1] = gObj + 0x40;
}
void *Face() { return gObj + cAnimResourceConst::kFaceOffset; }

// ---- the searches and counts (slots 22-25, 50, 52, 55) ----
enum class Ask { kind, valid, chain };
enum class Walks { search, count, any };
struct Variant {
    const char *name;
    uint32_t rva;
    const void *ours;
    Ask ask;
    Walks walks;
    bool start; // takes a start index
    bool kindArg;
};

uint32_t CallVariant(const Variant &v, const void *fn, uint32_t arg, int32_t start)
{
    void *const face = Face();
    if (v.kindArg && v.start)
        return P(reinterpret_cast<void *(__fastcall *)(void *, void *, uint32_t, int32_t)>(fn)(face, nullptr, arg, start));
    if (v.start) return P(reinterpret_cast<void *(__fastcall *)(void *, void *, int32_t)>(fn)(face, nullptr, start));
    if (v.kindArg || v.ask == Ask::chain)
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fn)(face, nullptr, arg);
    return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fn)(face, nullptr);
}

bool Matches(Ask ask, uint32_t answer, uint32_t arg) { return ask == Ask::kind ? answer == arg : (answer & 0xff) != 0; }
bool NearMiss(Ask ask, uint32_t answer, uint32_t arg)
{
    return ask == Ask::kind ? answer != arg && (answer & 0xff) == (arg & 0xff) : (answer & 0xff) == 0 && answer != 0;
}
uint32_t DrawAnswer(std::mt19937 &rng, Ask ask, uint32_t arg)
{
    if (ask == Ask::kind) {
        switch (rng() % 6) {
        case 0: return arg;
        case 1: return arg ^ 1u << (8 + rng() % 24); // the low byte equal, an upper bit flipped
        case 2: return arg ^ (1 + rng() % 0xff);
        case 3: return rng() % 8;
        default: return rng();
        }
    }
    const uint32_t upper = rng() % 3 ? rng() & 0xffffff00u : 0;
    return upper | (rng() % 2 ? 0 : 1 + rng() % 0xff);
}
uint32_t MatchingAnswer(std::mt19937 &rng, Ask ask, uint32_t arg)
{
    return ask == Ask::kind ? arg : (rng() & 0xffffff00u) | (1 + rng() % 0xff);
}

void RunVariant(difftest::Context &ctx, const Variant &v, uint32_t seeds)
{
    using Fn = const void *;
    const Fn fns[2] = {ctx.Original<const void *>(v.rva), v.ours};
    arfx::Scope scope;
    static const char *const kSearch[] = {"empty range", "a match", "no match", "throws",
                                          "near miss", "negative start", "huge range", "later match"};
    static const char *const kCount[] = {"empty range", "a match", "no match",       "throws",
                                         "near miss",   "several matches", "negative count", "all match"};
    static const char *const kAny[] = {"empty range", "a match", "no match",       "throws",
                                       "near miss",   "huge range", "negative count", "later match"};
    const auto &names = v.walks == Walks::search ? kSearch : v.walks == Walks::count ? kCount : kAny;
    Paths<8> paths{names};
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        std::mt19937 rng(seed * 31 + v.rva);
        const uint32_t arg = rng() % 3 ? rng() % 16 : rng();
        uint32_t count;
        switch (rng() % 8) {
        case 0: count = 0; break;
        case 1: count = 0x80000000u | rng(); break;
        case 2: count = v.walks == Walks::count ? rng() % 500 : 0x7fffffffu - rng() % 4; break;
        case 3: count = rng() % 200; break;
        default: count = 1 + rng() % 10; break;
        }
        int32_t start = 0;
        if (v.start) switch (rng() % 10) {
            case 0: start = INT32_MIN + int32_t(rng() % 3); break;
            case 1: start = -1 - int32_t(rng() % 5); break;
            case 2: start = int32_t(count) - int32_t(rng() % 3); break;
            case 3: start = int32_t(count) + int32_t(rng() % 3); break;
            case 4: start = INT32_MAX; break;
            case 5:
            case 6: start = int32_t(rng() % 6); break;
            default: break;
            }
        uint32_t answers[64];
        for (uint32_t &a : answers) a = DrawAnswer(rng, v.ask, arg);
        if (rng() % 5 == 0) {
            for (uint32_t &a : answers) // a list without matches
                if (Matches(v.ask, a, arg)) a = v.ask == Ask::kind ? a ^ 0x100 : a & 0xffffff00u;
        } else if (rng() % 6 == 0)
            for (uint32_t &a : answers) a = MatchingAnswer(rng, v.ask, arg); // every target matches
        // The walk: its length, where it stops, what it saw.
        const int64_t span = v.walks == Walks::count || v.walks == Walks::any
                                 ? (std::max<int64_t>)(0, int32_t(count))
                                 : (std::max<int64_t>)(0, int64_t(int32_t(count)) - start);
        if (span > 600) answers[rng() % 20] = MatchingAnswer(rng, v.ask, arg); // a long walk stops early
        int64_t first = -1, matches = 0, asks = 0;
        bool nearMiss = false;
        for (int64_t k = 0; k < span; ++k) {
            const uint32_t a = answers[k % 64];
            ++asks;
            if (Matches(v.ask, a, arg)) {
                ++matches;
                if (first < 0) first = k;
                if (v.walks != Walks::count) break;
            } else nearMiss |= NearMiss(v.ask, a, arg);
        }
        const int64_t calls = 1 + 2 * asks + (first >= 0 && v.walks == Walks::search ? 1 : 0);
        const uint32_t throwAt = rng() % 6 == 0 ? 1 + rng() % uint32_t((std::min<int64_t>)(calls, 40)) : 0;
        const unsigned layout = rng();
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(layout);
            Lay(fill, Drawn(fill()));
            gCount = count;
            std::memcpy(gAnswers, answers, sizeof(answers));
            gThrowAt = throwAt;
            Blob &b = out[side];
            uint32_t r = 0x5e5e5e5e;
            Ended(b, [&] { r = CallVariant(v, fns[side], arg, start); });
            if (v.walks == Walks::search) b.push_back(Rec(r));
            else if (v.walks == Walks::any) b.push_back(r & 0xff);
            else b.push_back(r);
            b.push_back(gGets), b.push_back(gAsks);
            Events(b);
            EndSide(b);
        }
        const bool threw = throwAt && throwAt <= calls;
        if (threw) paths.Hit(3);
        else {
            if (span == 0) paths.Hit(0);
            else paths.Hit(first >= 0 ? 1 : 2);
            if (nearMiss) paths.Hit(4);
            if (v.walks == Walks::search) {
                if (start < 0 && span) paths.Hit(5);
                if (span > 600) paths.Hit(6);
                if (first > 0) paths.Hit(7);
            } else if (v.walks == Walks::count) {
                if (matches > 1) paths.Hit(5);
                if (int32_t(count) < 0) paths.Hit(6);
                if (span > 1 && matches == span) paths.Hit(7);
            } else {
                if (span > 600) paths.Hit(5);
                if (int32_t(count) < 0) paths.Hit(6);
                if (first > 0) paths.Hit(7);
            }
        }
        if (!svcfx::Same(ctx, out[0], out[1], v.name, seed)) return;
    }
    paths.Check(ctx, v.name);
}

template <class F> const void *Our(F pmf) { return reinterpret_cast<const void *>(anfx::Addr(pmf)); }

} // namespace

DIFF_TEST(AnimResourceConst_FindTargetByKind, 0xa10e10)
{
    RunVariant(ctx, {"find kind", 0xa10e10, Our(&Sub::FindTargetByKind), Ask::kind, Walks::search, true, true}, 3000);
}
DIFF_TEST(AnimResourceConst_FindTargetByKindConst, 0xa10dc0)
{
    RunVariant(ctx, {"find kind const", 0xa10dc0, Our(&Sub::FindTargetByKindConst), Ask::kind, Walks::search, true, true},
               3000);
}
DIFF_TEST(AnimResourceConst_FindValidTarget, 0xa17720)
{
    RunVariant(ctx, {"find valid", 0xa17720, Our(&Sub::FindValidTarget), Ask::valid, Walks::search, true, false}, 3000);
}
DIFF_TEST(AnimResourceConst_FindValidTargetConst, 0xa176d0)
{
    RunVariant(ctx, {"find valid const", 0xa176d0, Our(&Sub::FindValidTargetConst), Ask::valid, Walks::search, true, false},
               3000);
}
DIFF_TEST(AnimResourceConst_CountTargetsOfKind, 0xa164e0)
{
    RunVariant(ctx, {"count kind", 0xa164e0, Our(&Sub::CountTargetsOfKind), Ask::kind, Walks::count, false, true}, 2000);
}
DIFF_TEST(AnimResourceConst_CountValidTargets, 0xa16540)
{
    RunVariant(ctx, {"count valid", 0xa16540, Our(&Sub::CountValidTargets), Ask::valid, Walks::count, false, false}, 2000);
}
DIFF_TEST(AnimResourceConst_AnyTargetChainMatches, 0xa11140)
{
    RunVariant(ctx, {"any chain", 0xa11140, Our(&Sub::AnyTargetChainMatches), Ask::chain, Walks::any, false, false},
               2500);
}

// ---- slot 49: the target's index among the records ----
DIFF_TEST(AnimResourceConst_TargetIndex, 0xa12600)
{
    using Fn = int32_t(__fastcall *)(void *, void *, const void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa12600), reinterpret_cast<Fn>(anfx::Addr(&Sub::TargetIndex))};
    arfx::Scope scope;
    static const char *const names[] = {"found first", "found later", "not found", "count zero",
                                        "misaligned",  "huge count",  "throws",    "below the base",
                                        "records repointed by the count"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        std::mt19937 rng(seed);
        const uint32_t base = rng() % 3 ? P(gArea + 0x100) : rng() % 2 ? 0xfffffff0u - rng() % 0x100 : rng();
        uint32_t count;
        switch (rng() % 6) {
        case 0: count = 0; break;
        case 1: count = 0x8000 + rng() % 0x8001; break;
        case 2: count = rng() % 2 ? 0xffffffffu : 0x80000000u + rng() % 8; break;
        default: count = 1 + rng() % 12; break;
        }
        const bool huge = count > 0x10000;
        uint32_t target, k = 0;
        unsigned kind = rng() % 6;
        if (huge && kind >= 2) kind = 0;
        switch (kind) {
        case 0: k = rng() % 3 ? rng() % 4 : 0, target = base + 0x1c * k; break;
        case 1: k = rng() % (std::max)(1u, (std::min)(count, 0x10000u)), target = base + 0x1c * k; break;
        case 2: target = base + 0x1c * (rng() % 8) + 1 + rng() % 3; break;
        case 3: target = base - 0x1c * (1 + rng() % 2); break;
        case 4: target = count == 0 ? base : base + 0x1c * count; break; // one past the last
        default: target = rng() % 2 ? 0 : rng(); break;
        }
        const uint32_t throwAt = rng() % 10 == 0 ? 1 : 0;
        const unsigned layout = rng();
        // TargetCount repoints the records base: the base read after it is the one searched
        const uint32_t moved = rng() % 4 == 0 ? base - 0x1c * (1 + rng() % 3) : 0;
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(layout);
            Lay(fill, base);
            gCount = count;
            gThrowAt = throwAt;
            gCountMovesRecords = moved;
            Blob &b = out[side];
            int32_t r = 0x5e5e5e5e;
            Ended(b, [&] { r = fns[side](Face(), nullptr, Ptr(target)); });
            gCountMovesRecords = 0;
            b.push_back(uint32_t(r));
            Events(b);
            EndSide(b);
        }
        // Expected (for the paths only): the first i < count with base + 0x1c i == target.
        const auto expect = [&](uint32_t from) {
            int64_t at = -1;
            if ((target - from) % 0x1c == 0 && (target - from) / 0x1c < count) at = (target - from) / 0x1c;
            return at;
        };
        const int64_t found = expect(moved ? moved : base);
        if (moved && !throwAt && count && expect(base) != found) paths.Hit(8);
        if (throwAt) paths.Hit(6);
        else if (count == 0) paths.Hit(3);
        else {
            paths.Hit(found == 0 ? 0 : found > 0 ? 1 : 2);
            if (found < 0 && (target - base) % 0x1c) paths.Hit(4);
            if (huge && found >= 0) paths.Hit(5);
            if (found < 0 && kind == 3) paths.Hit(7);
        }
        if (!svcfx::Same(ctx, out[0], out[1], "target index", seed)) return;
    }
    paths.Check(ctx, "target index");
}

// ---- slot 32: the key's group and instance ----
DIFF_TEST(AnimResourceConst_InstanceAndResource, 0xa10d70)
{
    using Fn = uint32_t *(__fastcall *)(void *, void *, uint32_t *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa10d70), reinterpret_cast<Fn>(anfx::Addr(&Sub::InstanceAndResource))};
    arfx::Scope scope;
    static const char *const names[] = {"key", "out in the area", "out on the stack"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed);
        const unsigned layout = rng(), where = rng() % 2;
        const uint32_t sentinel = Drawn(rng());
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(layout);
            Lay(fill, P(gArea + 0x100));
            uint32_t local[4] = {sentinel, sentinel, sentinel, sentinel};
            uint32_t *const at = where ? local + 1 : reinterpret_cast<uint32_t *>(gArea + 0x200);
            if (!where) at[-1] = at[0] = at[1] = at[2] = sentinel;
            Blob &b = out[side];
            uint32_t *r = nullptr;
            Ended(b, [&] { r = fns[side](Face(), nullptr, at); });
            b.push_back(r == at), b.push_back(at[-1]), b.push_back(at[0]), b.push_back(at[1]), b.push_back(at[2]);
            Events(b);
            EndSide(b);
        }
        paths.Hit(0), paths.Hit(1 + where);
        if (!svcfx::Same(ctx, out[0], out[1], "instance and resource", seed)) return;
    }
    paths.Check(ctx, "instance and resource");
}

// ---- slot 35: a property of the header's second string ----
uint32_t OutCopy(Fake *, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return 0;
}
bool HasKey(const std::string &list, const std::string &key)
{
    const std::string prefix = key + "=";
    size_t i = 0;
    while (i <= list.size()) {
        if (_strnicmp(list.c_str() + i, prefix.c_str(), prefix.size()) == 0) return true;
        const size_t end = list.find('\n', i);
        if (end == std::string::npos) return false;
        i = end + 1;
    }
    return false;
}
DIFF_TEST(AnimResourceConst_GetProperty, 0xa115e0)
{
    using Fn = void(__fastcall *)(void *, void *, const char *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa115e0), reinterpret_cast<Fn>(anfx::Addr(&Sub::GetProperty))};
    arfx::Scope scope;
    static const char *const names[] = {"found", "not found", "empty text", "copy throws", "alloc fails"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 2500; ++seed) {
        std::mt19937 rng(seed);
        const std::string list = DrawList(rng, '\n');
        std::string key = DrawKey(rng);
        if (rng() % 2 && !list.empty()) { // a key the list holds
            const size_t eq = list.find('='), at = eq == std::string::npos ? 0 : list.rfind('\n', eq);
            const size_t from = at == std::string::npos || eq == std::string::npos ? 0 : at + 1;
            if (eq != std::string::npos) key = list.substr(from, eq - from);
        }
        const unsigned how = rng() % 6;
        const uint32_t throwAt = how == 0 ? 1 + rng() % 2 : 0;
        const int failAt = how == 1 || how == 2 ? int(1 + rng() % 2) : 0;
        const unsigned layout = rng();
        Blob out[2];
        unsigned news = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(layout);
            Lay(fill, P(gArea + 0x100));
            PutText(gText, 0x300, list, '\n');
            std::memcpy(gText + 0x300, key.c_str(), key.size() + 1);
            gFakes[0].Set(17, "p", 0, &OutCopy);
            gThrowAt = throwAt;
            Blob &b = out[side];
            Ended(b, [&] {
                gFailAt = failAt;
                fns[side](Face(), nullptr, gText + 0x300, &gFakes[0]);
            });
            news = unsigned(gNews);
            Events(b);
            EndSide(b);
        }
        const bool found = HasKey(list, key);
        if (throwAt && found) paths.Hit(3);
        else if (failAt && int(news) >= failAt) paths.Hit(4);
        else paths.Hit(found ? 0 : 1);
        if (list.empty()) paths.Hit(2);
        if (!svcfx::Same(ctx, out[0], out[1], "property", seed)) return;
    }
    paths.Check(ctx, "property");
}

// ---- slot 36: the header's word +0 as a float ----
DIFF_TEST(AnimResourceConst_RecordWord0AsFloat, 0xa11190)
{
    using Fn = double(__fastcall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa11190), reinterpret_cast<Fn>(anfx::Addr(&Sub::Word0AsFloat))};
    arfx::Scope scope;
    static const char *const names[] = {"under 0x8000", "0x8000 and up", "upper half set"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        Rounding rounding(mode.rc, mode.pc == difftest::X87Pc::Bits53 ? (mode.rc + _RC_DOWN) & _MCW_RC : mode.rc);
        for (uint32_t seed = 0; seed < 60; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            static const uint32_t kEdges[] = {0, 1, 0x7fff, 0x8000, 0xffff, 0xfffe, 0x1000001 & 0xffff};
            const uint32_t low = rng() % 2 ? kEdges[rng() % std::size(kEdges)] : rng() & 0xffff;
            const uint32_t word = (rng() % 2 ? rng() & 0xffff0000u : 0) | low;
            const unsigned layout = rng();
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(layout);
                Lay(fill, P(gArea + 0x100));
                Put(gArea, word);
                Blob &b = out[side];
                double r = 0;
                Ended(b, [&] { r = fns[side](Face(), nullptr); });
                b.push_back(Hi(r)), b.push_back(Lo(r));
                Events(b);
                EndSide(b);
            }
            paths.Hit(low < 0x8000 ? 0 : 1);
            if (word >> 16) paths.Hit(2);
            if (!svcfx::Same(ctx, out[0], out[1], "word 0", seed)) return;
        }
    }
    paths.Check(ctx, "word 0");
}

// ---- slot 43: the phase ----
DIFF_TEST(AnimResourceConst_Phase, 0xa163b0)
{
    using Fn = double(__fastcall *)(void *, void *, uint32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa163b0), reinterpret_cast<Fn>(anfx::Addr(&Sub::Phase))};
    arfx::Scope scope;
    static const char *const names[] = {"value returned", "fraction returned", "value zero",        "value half",
                                        "value NaN",      "sum past int",      "flag set",          "flag clear",
                                        "angle NaN",      "angle extra bits",  "slot 45 throws",    "SSE rounding apart",
                                        "flag byte past 1", "slot 45 changes the value"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 700; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes));
            const bool apart = rng() % 3 == 0;
            const unsigned sseRc = apart ? (mode.rc + 0x100 * (1 + rng() % 3)) & _MCW_RC : mode.rc;
            Rounding rounding(mode.rc, sseRc);
            uint32_t v;
            switch (rng() % 8) {
            case 0: v = 0; break;
            case 1: v = 0x80000000u; break;
            case 2: v = 0x3f000000u; break;                                        // 0.5
            case 3: v = blfx::Sign(rng) | (0x4f000000u + rng() % 0x1000000u); break; // |v| about 2^31 and up
            case 4: v = EdgeBits(rng); break;
            default: v = blfx::PlainBits(rng); break;
            }
            double angle;
            switch (rng() % 6) {
            case 0: { // nearMiss an octant edge: pi/8 - 4a/pi = n
                const int n = int(rng() % 12) - 4;
                angle = (0.39269908169872414 - n) * 3.14159265358979 / 4 + (int(rng() % 5) - 2) * 1e-7;
                break;
            }
            case 1: angle = std::bit_cast<float>(EdgeBits(rng)); break;
            case 2: angle = double(std::bit_cast<float>(blfx::FullBits(rng))) * (1 + 1e-9 * (rng() % 7)); break;
            default: angle = (double(rng() % 20001) - 10000) / 1250.0; break;
            }
            const uint32_t low = rng() % 5 == 0 ? 2 + rng() % 254 : rng() % 2; // a byte, not only 0 / 1
            const uint32_t flag = (rng() % 3 ? rng() & 0xffffff00u : 0) | low;
            // slot 45 sometimes changes the header float between the two reads
            static const uint32_t kStored[] = {0, 0x80000000u, 0x3f000000u, 0x3f800000u, 0x7fc00000u};
            const bool restore = rng() % 4 == 0;
            const uint32_t stored = kStored[rng() % std::size(kStored)];
            const uint32_t throwAt = rng() % 12 == 0 ? 1 : 0;
            const unsigned layout = rng();
            Blob out[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(layout);
                Lay(fill, P(gArea + 0x100));
                Put(gArea + 0x24, v);
                gAngle = angle;
                gAngleStore = restore ? gArea + 0x24 : nullptr;
                gAngleStoreValue = stored;
                gThrowAt = throwAt;
                Blob &b = out[side];
                double r = 0;
                Ended(b, [&] { r = fns[side](Face(), nullptr, flag); });
                b.push_back(Hi(r)), b.push_back(Lo(r));
                Events(b);
                EndSide(b);
            }
            if (throwAt) paths.Hit(10);
            else {
                const double r = std::bit_cast<double>(uint64_t(out[0][2]) << 32 | out[0][3]);
                const bool same = std::bit_cast<uint64_t>(r) == std::bit_cast<uint64_t>(double(std::bit_cast<float>(v)));
                paths.Hit(same ? 0 : 1);
            }
            const float vf = std::bit_cast<float>(v);
            if (vf == 0) paths.Hit(2);
            if (vf == 0.5f) paths.Hit(3);
            if (vf != vf) paths.Hit(4);
            if (std::fabs(double(vf) + 0.5) >= 2147483648.0) paths.Hit(5);
            paths.Hit(flag & 1 ? 6 : 7);
            if (angle != angle) paths.Hit(8);
            if (double(float(angle)) != angle) paths.Hit(9);
            if (apart) paths.Hit(11);
            if (low > 1) paths.Hit(12);
            if (restore && !throwAt && stored != v) paths.Hit(13);
            if (!svcfx::Same(ctx, out[0], out[1], "phase", seed)) return;
        }
    }
    paths.Check(ctx, "phase");
}
