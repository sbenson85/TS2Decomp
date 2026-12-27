// Differential tests of nGZSceneDBAnim::cChoreoRequestAnim (lane 261124s, row CH-3): every hooked body direct against the
// image's, and every slot of the object's own tables through both sides' tables. Fixture: tests/anim_choreo_request_anim_fx.h.
#include "anim_choreo_request_anim_fx.h"

namespace {

using namespace chorqa;
using A = cChoreoRequestAnimAdapters;

const Op kDestruct{"Destruct", 0x9d7750, Code(&A::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kDeleting{"DeletingDestructor", 0x9d7810, Code(&A::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};
const Op kQuery{"QueryInterface", 0x9d84f0, Code(&A::QueryInterface), 'u', 0, 2, aIid, 'b'};
const Op kRead{"Read", 0x9d8450, Code(&A::Read), 'f', 0, 1, aIn, 'b'};
const Op kWrite{"Write", 0x9d8bf0, Code(&A::Write), 'f', 1, 1, aOut, 'b'};
const Op kUpdate{"Update", 0x9d7980, Code(&A::Update), 'f', 2, 1, aNow, 'v'};
const Op kEstimate{"EndTickEstimate", 0x9d8290, Code(&A::EndTickEstimate), 'f', 36, 1, aBool, 'd'};
const Op kTicksTo{"TicksToTime", 0x9d8550, Code(&A::TicksToTime), 'f', 37, 1, aTime, 'd'};
const Op kDuration{"DurationTicks", 0x9d87d0, Code(&A::DurationTicks), 'f', 38, 1, aBool, 'd'};
const Op kAdd{"AddTarget", 0x9d7840, Code(&A::AddTarget), 'a', 0, 2, aTarget, 'v'};
const Op kRemove{"RemoveTarget", 0x9d8b10, Code(&A::RemoveTarget), 'a', 1, 1, aIndex, 'v'};
const Op kTarget{"Target", 0x9d84d0, Code(&A::Target), 'a', 5, 1, aIndex, 'p'};
const Op kTargetTransform{"TargetTransform", 0x9d84b0, Code(&A::TargetTransform), 'a', 6, 1, aIndex, 'p'};
const Op kCount{"TargetCount", 0x9d84a0, Code(&A::TargetCount), 'a', 7, 0, aNone, 'd'};
const Op kSetHold{"SetHoldTime", 0x9d8c40, Code(&A::SetHoldTime), 'a', 3, 1, aBool, 'v'};
// The slots with no hook (folded or under 5 bytes): through the tables only.
const Op kShared[] = {
    {"Kind", 0, nullptr, 'f', 27, 0, aNone, 'd'},
    // cChoreoRequest's bodies behind the face's vtordisp thunks 0x2bc4e6, 0x2bc3dc, 0x2bc0e2, 0x2bc392 (ours: our
    // compiler's)
    {"SetNode", 0, nullptr, 'f', 5, 1, aNode, 'v'},
    // cChoreoRequest::SetAttachment (0x9d7110) behind the face's vtordisp thunk 0x2bc564 (ours: our compiler's)
    {"SetTransform54", 0, nullptr, 'f', 21, 2, aTransformObj, 'v'},
    {"Cancel", 0, nullptr, 'f', 6, 0, aNone, 'v'},
    {"Animation", 0, nullptr, 'f', 34, 0, aNone, 'p'},
    {"IsDone", 0, nullptr, 'f', 60, 0, aNone, 'b'},
    // cChoreoRequest::IsRunning (0x9d6830) behind the face's vtordisp thunk 0x2bc3a8 (ours: our compiler's)
    {"IsRunning", 0, nullptr, 'f', 32, 0, aNone, 'b'},
    {"SetWordE0", 0, nullptr, 'a', 2, 1, aWord, 'v'},
    // cChoreoRequestAnim::SetPhase, the folded body 0x9d8c50 behind the shared thunk 0x2bc5b1
    {"SetPhase", 0, nullptr, 'a', 4, 1, aFloat, 'v'},
    {"WordE0", 0, nullptr, 'a', 8, 0, aNone, 'd'},
    {"HoldTime", 0, nullptr, 'a', 9, 0, aNone, 'b'},
    {"Phase", 0, nullptr, 'a', 10, 0, aNone, 'f'},
};

int32_t I(uint32_t w) { return int32_t(w); }
float Fv(uint32_t w) { return AsFloat(w); }
float LoopsF(uint32_t loops) { return float(double(loops)); }
float EndAt(const World &w) { return float(double(Fv(M(w, 0x30))) - double(1e-6f)); }
float Length(const AWorld &a) { return M(a.w, 0x1c) ? Fv(a.w.animLength) : 0.0f; }
bool Started(const World &w) { return M(w, 0xb0) & 0xff; }

void Plain(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"called"};
    RunAnim(ctx, test, op, slots, names, [](AWorld &, uint32_t *, std::mt19937 &) {},
            [](const AWorld &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}

void Destroy(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"no targets", "targets", "a null target", "deleting", "kept"};
    static const char *const kept[] = {"no targets", "targets", "a null target"};
    auto classify = [](const AWorld &a, const uint32_t *, auto &p) {
        p.Hit(a.count ? 1 : 0);
        for (unsigned i = 0; i < a.count; ++i)
            if (!a.target[i]) p.Hit(2);
    };
    auto deleting = [&classify](const AWorld &a, const uint32_t *args, auto &p) {
        classify(a, args, p);
        p.Hit(args[0] & 1 ? 3 : 4);
    };
    auto none = [](AWorld &, uint32_t *, std::mt19937 &) {};
    if (op.args == aFlags) RunAnim(ctx, test, op, slots, names, none, deleting, 40, 600);
    else RunAnim(ctx, test, op, slots, kept, none, classify, 40, 600);
}

void Query(difftest::Context &ctx, const char *test, bool slots, const Op &op = kQuery)
{
    static const char *const names[] = {"null out", "iid 1", "request iid", "anim iid", "other", "camera iid"};
    RunAnim(ctx, test, op, slots, names, [](AWorld &, uint32_t *, std::mt19937 &) {},
            [](const AWorld &, const uint32_t *a, auto &p) {
                p.Hit(!a[1]                                             ? 0
                      : a[0] == 1                                       ? 1
                      : a[0] == kIid                                    ? 2
                      : a[0] == kIidAnim                                ? 3
                      : a[0] == nTSSG::cIChoreoRequestAnimFromCamera::kIid ? 5
                                                                        : 4);
            });
}

// The version (the stream's second word): the phase is read after the base's members from version 2 on.
void Read(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"version 0", "version 1", "version 2", "later", "blend read"};
    RunAnim(ctx, test, kRead, slots, names,
            [](AWorld &a, uint32_t *, std::mt19937 &rng) { a.w.script[1] = Pick(rng, {0, 1, 2, 3, rng()}); },
            [](const AWorld &a, const uint32_t *, auto &p) {
                const uint32_t v = a.w.script[1];
                p.Hit(v < 3 ? v : 3);
                if (a.w.script[13]) p.Hit(4);
            });
}

void Write(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"blend", "no blend"};
    RunAnim(ctx, test, kWrite, slots, names, [](AWorld &, uint32_t *, std::mt19937 &) {},
            [](const AWorld &a, const uint32_t *, auto &p) { p.Hit(M(a.w, 0x40) ? 0 : 1); });
}

// ---- Update ----
constexpr const char *kUpdatePaths[] = {
    "current is now", "held", "source", "source phase", "source rate scaled", "before start", "no length counted",
    "no length endless", "repeats", "once", "clamped to end", "blend", "now at start", "loops left exactly 1",
    "time at length", "time at 0", "progress at threshold", "ran out", "negative rate", "source length 0",
    "source progress wraps to 1", "rate 0"};

void ClassifyUpdate(const AWorld &a, int32_t now, auto &p)
{
    const World &w = a.w;
    if (I(M(w, 0xac)) == now) return p.Hit(0);
    const int32_t start = I(M(w, 0x24));
    if (now == start) p.Hit(12);
    if (M(w, 0x40)) p.Hit(11);
    if (a.hold & 0xff) return p.Hit(1);
    const float rate = Fv(M(w, 0x4c));
    if (M(w, 0x18)) {
        p.Hit(2);
        if (!(Fv(a.phase) == 0.0f)) {
            p.Hit(3);
            if (Fv(a.phase) + Fv(a.srcProgress) == 1.0f) p.Hit(20);
        }
        if (a.srcAnim) p.Hit(Fv(a.srcLength) > 0.0f ? 4 : 19);
        return;
    }
    if (float(now - start) < 0.0f) return p.Hit(5);
    if (rate < 0.0f) p.Hit(18);
    if (rate == 0.0f) p.Hit(21);
    const int32_t from = Started(w) ? I(M(w, 0xac)) : start;
    const float length = Length(a);
    if (!(0.0f < length)) {
        if (I(M(w, 0x48)) == -1) return p.Hit(7);
        p.Hit(6);
        const float speed = rate < 0.0f ? -rate : rate;
        if (LoopsF(M(w, 0x48)) - float(now - from) * speed == 1.0f) p.Hit(13);
        return;
    }
    float t = Fv(M(w, 0xc0)) + rate * float(now - from);
    if (t == length) p.Hit(14);
    if (t == 0.0f) p.Hit(15);
    bool once = !(M(w, 0x48) > 1);
    bool ranOut = false;
    if (!once) {
        p.Hit(8);
        int32_t left = I(M(w, 0x48));
        while (0.0f > t) t += length, --left;
        while (t > length) t -= length, --left;
        if (I(M(w, 0x48)) != -1) {
            ranOut = left < 1;
            once = !(uint32_t(left < 1 ? 1 : left) > 1);
        }
        if (ranOut) p.Hit(17);
    } else {
        p.Hit(9);
    }
    float progress = 1.0f;
    if (rate < 0.0f) {
        if (t > 0.0f) progress = float((double(length) - double(t)) / double(length));
    } else if (length > t) {
        progress = t / length;
    }
    if (progress == EndAt(w)) p.Hit(16);
    if (once && (progress >= EndAt(w) || ranOut)) p.Hit(10);
}

// Steering to the compares at equality (all reachable in game: whole ticks, whole clip lengths and times), then the
// narrowings: the base's (SyncSafe) and, where the clip time walks and wraps with no source, a start and current tick of
// [0, 300] (now is of [0, 400]: the queue's ticks), so the wrap loops end (ORIGINAL-BUG in Update: a time too large to
// change by a length never wraps).
void SteerUpdate(AWorld &a, uint32_t *args, std::mt19937 &rng)
{
    World &w = a.w;
    const uint32_t pick = rng() % 10;
    if (pick == 0 && M(w, 0xac) != kNoTick) args[0] = M(w, 0xac);
    if (pick == 1 && M(w, 0x24) != kNoTick) args[0] = M(w, 0x24);
    if (pick >= 3 && pick <= 6) {
        a.hold &= ~0xffu;
        M(w, 0x18) = 0;
        M(w, 0x1c) = P(&F(kAnimRes));
        w.animLength = Pick(rng, {Fl(1.0f), Fl(2.0f), Fl(4.0f)});
        M(w, 0x4c) = Pick(rng, {Fl(1.0f), Fl(-1.0f), Fl(2.0f), Fl(-2.0f), Fl(0.0f)});
        M(w, 0x24) = rng() % 100;
        M(w, 0xac) = M(w, 0x24) + rng() % 50;
        const int32_t from = Started(w) ? I(M(w, 0xac)) : I(M(w, 0x24));
        args[0] = uint32_t(from + int32_t(rng() % 5));
        M(w, 0xc0) = Fl(float(int32_t(rng() % 13) - 4));
        M(w, 0x48) = Pick(rng, {uint32_t(-1), 0, 1, 2, 3});
        if (pick == 5) { // the progress at its end threshold
            w.animLength = Fl(1.0f), M(w, 0x4c) = Fl(0.0f), M(w, 0x48) = rng() % 2;
            M(w, 0xc0) = Fl(EndAt(w));
        }
        if (pick == 6) { // no length: the loops left at exactly 1
            if (rng() % 2) w.animLength = Fl(0.0f);
            else M(w, 0x1c) = 0;
            M(w, 0x4c) = Pick(rng, {Fl(1.0f), Fl(-1.0f)});
            M(w, 0x48) = rng() % 3 ? 2 + rng() % 3 : uint32_t(-1);
            args[0] = uint32_t(from + int32_t(M(w, 0x48)) - 1 + int32_t(rng() % 3) - 1);
        }
    }
    if (pick == 7) {
        a.hold &= ~0xffu;
        M(w, 0x18) = P(&F(kSource));
        a.phase = Pick(rng, {Fl(0.0f), Fl(1.0f), Fl(-1.0f), Fl(0.5f), Fl(-0.5f)});
        a.srcProgress = Pick(rng, {Fl(0.0f), Fl(1.0f), Fl(0.5f)});
        a.srcLength = Pick(rng, {Fl(0.0f), Fl(1.0f), Fl(2.0f)});
        a.srcAnim = rng() % 4;
    }
    SyncSafe(w, rng);
    if (CanSync(w)) {
        if (args[0] >= 400) args[0] = rng() % 400; // the base's narrowing: the queue's ticks (picks 0 and 1)
        // SyncSafe's no-length case for this class: the length is the clip's only (this request answers no loco view)
        if (!(Length(a) > 0.0f)) M(w, 0xc0) = 0;
    }
    const bool walks = !M(w, 0x18) && !(a.hold & 0xff) && Length(a) > 0.0f;
    if (walks) {
        if (I(M(w, 0x24)) < 0 || I(M(w, 0x24)) >= 300) M(w, 0x24) = rng() % 300;
        if (Started(w) && (I(M(w, 0xac)) < 0 || I(M(w, 0xac)) >= 300)) M(w, 0xac) = rng() % 300;
        // The same narrowing for the time the loops wrap: under 1000 lengths away (an infinite or huge clip time or
        // rate never wraps in either build).
        const int32_t from = Started(w) ? I(M(w, 0xac)) : I(M(w, 0x24));
        const float length = Length(a);
        const auto tooFar = [&] {
            const float t = Fv(M(w, 0xc0)) + Fv(M(w, 0x4c)) * float(I(args[0]) - from);
            return t > 1000.0f * length || t < -1000.0f * length;
        };
        if (tooFar()) M(w, 0xc0) = Fl(float(int32_t(rng() % 13) - 4));
        if (tooFar()) M(w, 0x4c) = Pick(rng, {Fl(1.0f), Fl(-1.0f), Fl(0.5f)});
        if (tooFar()) args[0] = uint32_t(from + int32_t(rng() % 5));
    }
}

void Update(difftest::Context &ctx, const char *test, bool slots)
{
    RunAnim(ctx, test, kUpdate, slots, kUpdatePaths, SteerUpdate,
            [](const AWorld &a, const uint32_t *args, auto &p) { ClassifyUpdate(a, I(args[0]), p); }, 20, 3000);
}

// An inherited cChoreoRequest slot through both sides' tables, under the base's narrowing for the slots that sync
// (SyncSafe, as its own tests run SetState and UpdateEvents) with this class's no-length case and, where the clip time
// walks, Update's start and current ticks of [0, 300]: a sync's wrap loops end.
void Inherited(difftest::Context &ctx, const Op &op)
{
    static const char *const names[] = {"called"};
    RunAnim(ctx, op.name, op, true, names, [](AWorld &a, uint32_t *, std::mt19937 &rng) {
        World &w = a.w;
        SyncSafe(w, rng);
        if (CanSync(w) && !(Length(a) > 0.0f)) M(w, 0xc0) = 0;
        if (!M(w, 0x18) && !(a.hold & 0xff) && Length(a) > 0.0f) {
            if (I(M(w, 0x24)) < 0 || I(M(w, 0x24)) >= 300) M(w, 0x24) = rng() % 300;
            if (Started(w) && (I(M(w, 0xac)) < 0 || I(M(w, 0xac)) >= 300)) M(w, 0xac) = rng() % 300;
        }
    }, [](const AWorld &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}

// ---- the estimates (slots 36..38) ----
// Their compares at equality: rate 0, the current tick unset, the current tick at the start, the progress at its end,
// one loop or endless, no clip length; for TicksToTime the time 0 and the time exactly what is left.
void SteerEstimates(AWorld &a, uint32_t *, std::mt19937 &rng)
{
    World &w = a.w;
    switch (rng() % 9) {
    case 0: M(w, 0x4c) = Fl(0.0f); break;
    case 1: M(w, 0xac) = kNoTick; break;
    case 2: M(w, 0xac) = M(w, 0x24); break;
    case 3: M(w, 0x2c) = M(w, 0x30), M(w, 0x48) = 1; break;
    case 4: M(w, 0x48) = Pick(rng, {1, uint32_t(-1)}); break;
    case 5: w.animLength = Fl(0.0f); break;
    case 6: M(w, 0x28) = kNoEnd, M(w, 0x48) = Pick(rng, {1, 2, 3}); break;
    case 7: // nothing left: no loops, or the last one with the progress past its end
        M(w, 0x28) = kNoEnd, M(w, 0x48) = rng() % 2, M(w, 0x2c) = Fl(Fv(M(w, 0x30)) + 0.25f);
        break;
    }
    if (rng() % 2) M(w, 0x28) = kNoEnd;
    if (rng() % 2 && M(w, 0x24) != kNoTick && M(w, 0xac) != kNoTick) // whole progress so that sums come out exact
        M(w, 0x2c) = Pick(rng, {Fl(0.0f), Fl(0.5f), M(w, 0x30)});
}
void SteerTime(AWorld &a, uint32_t *args, std::mt19937 &rng)
{
    SteerEstimates(a, args, rng);
    World &w = a.w;
    if (args[0] == Fl(0.0f) || args[0] == Fl(-0.0f) || args[0] == 0x7fc00000 || rng() % 4) return;
    // TicksToTime: the time exactly what is left (as the body works it out)
    if (!M(w, 0x1c) || M(w, 0x48) == uint32_t(-1)) return;
    const float rest = float(double(Fv(M(w, 0x30))) - double(Fv(M(w, 0x2c))));
    float left = (LoopsF(M(w, 0x48)) + rest) - 1.0f;
    if (Fv(w.animLength) > 0.0f) left = Fv(w.animLength) * left;
    if (left > 0.0f) args[0] = Fl(left);
}

void Estimate(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"end tick set", "no rate", "no current", "endless", "no animation",
                                        "estimated", "forever"};
    RunAnim(ctx, test, kEstimate, slots, names, SteerEstimates, [](const AWorld &a, const uint32_t *args, auto &p) {
        const World &w = a.w;
        if (args[0] & 0xff) p.Hit(6);
        if (M(w, 0x28) != kNoEnd) return p.Hit(0);
        if (Fv(M(w, 0x4c)) == 0.0f) return p.Hit(1);
        if (M(w, 0xac) == kNoTick) return p.Hit(2);
        if (!(args[0] & 0xff) && M(w, 0x48) == uint32_t(-1)) return p.Hit(3);
        p.Hit(M(w, 0x1c) ? 5 : 4);
    });
}

void Duration(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"ended", "no rate", "no current", "endless", "no animation", "forever span",
                                        "forever none", "counted no length", "counted span", "counted none",
                                        "behind start", "current at start", "one loop", "progress at end"};
    RunAnim(ctx, test, kDuration, slots, names, SteerEstimates, [](const AWorld &a, const uint32_t *args, auto &p) {
        const World &w = a.w;
        const bool forever = args[0] & 0xff;
        if (M(w, 0x28) != kNoEnd) return p.Hit(0);
        const float rate = Fv(M(w, 0x4c));
        if (rate == 0.0f) return p.Hit(1);
        if (M(w, 0xac) == kNoTick) return p.Hit(2);
        if (!forever && M(w, 0x48) == uint32_t(-1)) return p.Hit(3);
        const float behind = float(I(M(w, 0xac)) - I(M(w, 0x24)));
        if (0.0f > behind) p.Hit(10);
        if (behind == 0.0f) p.Hit(11);
        if (!M(w, 0x1c)) return p.Hit(4);
        if (M(w, 0x48) == 1) p.Hit(12);
        if (M(w, 0x2c) == M(w, 0x30)) p.Hit(13);
        const float length = Fv(w.animLength);
        const float end = M(w, 0x48) == 1 ? Fv(M(w, 0x30)) : 1.0f;
        const float speed = std::fabs(rate);
        if (forever) return p.Hit(((end - Fv(M(w, 0x2c))) / speed) * length > 0.0f ? 5 : 6);
        if (length == 0.0f) return p.Hit(7);
        const float rest = float(double(Fv(M(w, 0x30))) - double(Fv(M(w, 0x2c))));
        p.Hit(((LoopsF(M(w, 0x48)) + rest) - 1.0f) * length > 0.0f ? 8 : 9);
    });
}

void TicksTo(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"time not positive", "ended", "no rate", "no current", "no animation",
                                        "nothing left", "capped", "uncapped", "endless", "no length", "time is left",
                                        "nothing left exactly", "ahead", "current at start"};
    RunAnim(ctx, test, kTicksTo, slots, names, SteerTime, [](const AWorld &a, const uint32_t *args, auto &p) {
        const World &w = a.w;
        const float time = Fv(args[0]);
        if (0.0f >= time) return p.Hit(0);
        if (M(w, 0x28) != kNoEnd) return p.Hit(1);
        if (Fv(M(w, 0x4c)) == 0.0f) return p.Hit(2);
        if (M(w, 0xac) == kNoTick) return p.Hit(3);
        const float ahead = float(I(M(w, 0x24)) - I(M(w, 0xac)));
        if (ahead > 0.0f) p.Hit(12);
        if (ahead == 0.0f) p.Hit(13);
        if (!M(w, 0x1c)) return p.Hit(4);
        const float rest = float(double(Fv(M(w, 0x30))) - double(Fv(M(w, 0x2c))));
        float left = (LoopsF(M(w, 0x48)) + rest) - 1.0f;
        if (left == 0.0f) p.Hit(11);
        if (0.0f > left) return p.Hit(5);
        const float length = Fv(w.animLength);
        if (length > 0.0f) left = length * left;
        else p.Hit(9);
        if (M(w, 0x48) == uint32_t(-1)) return p.Hit(8);
        if (left == time) p.Hit(10);
        p.Hit(left < time ? 6 : 7);
    });
}

// ---- the targets ----
void Add(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"null object", "object", "null transform", "grows", "fits", "empty"};
    RunAnim(ctx, test, kAdd, slots, names, [](AWorld &, uint32_t *, std::mt19937 &) {},
            [](const AWorld &a, const uint32_t *args, auto &p) {
                p.Hit(args[0] ? 1 : 0);
                if (!args[1]) p.Hit(2);
                p.Hit(a.count == a.cap || a.count == a.tfCap ? 3 : 4);
                if (!a.count) p.Hit(5);
            });
}

// The index below the count (narrowing: RemoveTarget and the getters are not bounds-checked; every caller keeps below
// TargetCount, cActiveAnimSkeletal and cActiveAnimIKUpdate as the destructor do).
void SomeIndex(AWorld &a, uint32_t *args, std::mt19937 &rng)
{
    if (!a.count) a.count = 1 + rng() % (kMaxTargets - 1), a.cap = a.count, a.tfCap = a.count + rng() % 2;
    args[0] = rng() % a.count;
}

void Indexed(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"first", "last", "middle", "only", "null element"};
    RunAnim(ctx, test, op, slots, names, SomeIndex, [](const AWorld &a, const uint32_t *args, auto &p) {
        if (a.count == 1) p.Hit(3);
        else p.Hit(args[0] == 0 ? 0 : args[0] + 1 == a.count ? 1 : 2);
        if (!a.target[args[0]]) p.Hit(4);
    }, 20, 600);
}

void Count(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"empty", "some"};
    RunAnim(ctx, test, kCount, slots, names, [](AWorld &, uint32_t *, std::mt19937 &) {},
            [](const AWorld &a, const uint32_t *, auto &p) { p.Hit(a.count ? 1 : 0); }, 40, 300);
}

// The factory 0x9d83c0 (lane 261126h): a new request (its words, our tables as the image's) or the allocator's failure
// (both sides' stand-ins throw on even seeds). The bytes no constructor writes (padding after flags and shorts, read as
// kSideFill: the set the LookAt factory test found under the TS2_HEAP_FILL sweep, the ones inside this class's 0x10c
// bytes) are not determined by the original (rechecked here under the sweep: it passes with this set and fails at the
// first padding byte with the set emptied).
// (the factories' class is gShape's: its size and tables)
using CreateFn = void *(__cdecl *)();
void Create(difftest::Context &ctx, const char *test, uint32_t rva = 0x9d83c0, CreateFn ours = &cChoreoRequestAnim::Create)
{
    const CreateFn fns[2] = {ctx.Original<CreateFn>(rva), ours};
    Scope scope;
    for (uint32_t seed = 0; seed < 40; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            gFailAt = seed % 2;
            Blob &b = outcome[side];
            void *r = nullptr;
            b.push_back(uint32_t(Ended([&] { r = fns[side](); })));
            b.push_back(Norm(P(r)));
            b.push_back(gBlockCount);
            if (r && gBlockCount) {
                // The answer is the new block's cIGZUnknown (at +0xf0), not the block itself.
                b.push_back(uint32_t(static_cast<uint8_t *>(r) - static_cast<uint8_t *>(gBlocks[0])));
                for (uint32_t i = 0; i < gShape.bytes; i += 4) {
                    uint32_t w;
                    std::memcpy(&w, static_cast<uint8_t *>(gBlocks[0]) + i, 4);
                    b.push_back(gShape.mapped(Unwritten(
                        w, i, {0x15, 0x16, 0x17, 0x45, 0x46, 0x47, 0xb2, 0xb3, 0xbd, 0xbe, 0xbf, 0xc5, 0xc6, 0xc7, 0xe5, 0xe6, 0xe7})));
                }
            }
            b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
            EndSide(b);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], test, seed)) return;
    }
}

// ---- nTSSG::cChoreoRequestAnimFromCamera (the same world, kCameraShape) ----
using C = nTSSG::cChoreoRequestAnimFromCameraAdapters;
const Op kCamDestruct{"Destruct", 0x2bc010, Code(&C::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kCamDeleting{"DeletingDestructor", 0x2bc080, Code(&C::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};
const Op kCamQuery{"QueryInterface", 0x2bc440, Code(&C::QueryInterface), 'u', 0, 2, aIid, 'b'};
const Op kCamUpdate{"Update", 0x2bc100, Code(&C::Update), 'f', 2, 1, aNow, 'v'};

// Steering to each length case (none, 0, -0, NaN, negative, whole) with a source or the request's own progress at 0, a
// half and 1; then the base's narrowings (SyncSafe, now of [0, 400) where the sync can run) and, where it can, no
// negative clip length (a clip's length is never negative: the base's sync loop would walk up from 0 forever).
void SteerCamera(AWorld &a, uint32_t *args, std::mt19937 &rng)
{
    World &w = a.w;
    switch (rng() % 6) {
    case 0: M(w, 0x1c) = 0; break;
    case 1:
        M(w, 0x1c) = P(&F(kAnimRes));
        w.animLength = Pick(rng, {Fl(0.0f), Fl(-0.0f), 0x7fc00000, Fl(-1.0f)});
        break;
    case 2:
    case 3:
        M(w, 0x1c) = P(&F(kAnimRes)), M(w, 0x18) = P(&F(kSource));
        w.animLength = Pick(rng, {Fl(1.0f), Fl(2.0f), Fl(4.0f)});
        a.srcProgress = Pick(rng, {Fl(0.0f), Fl(0.5f), Fl(1.0f), a.srcProgress});
        break;
    case 4:
        M(w, 0x1c) = P(&F(kAnimRes)), M(w, 0x18) = 0;
        M(w, 0x2c) = Pick(rng, {Fl(0.0f), Fl(0.5f), Fl(1.0f)});
        break;
    }
    if (rng() % 4 == 0 && M(w, 0x24) != kNoTick) args[0] = M(w, 0x24);
    SyncSafe(w, rng);
    if (CanSync(w)) {
        if (args[0] >= 400) args[0] = rng() % 400;
        if (M(w, 0x1c) && Fv(w.animLength) < 0.0f) w.animLength = Fl(0.0f);
    }
}

void CameraUpdate(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"no animation", "length 0", "length NaN", "length negative", "source",
                                        "own progress", "progress 1", "progress 0", "base syncs"};
    RunAnim(ctx, test, kCamUpdate, slots, names, SteerCamera, [](const AWorld &a, const uint32_t *args, auto &p) {
        const World &w = a.w;
        const float length = Length(a);
        if (!M(w, 0x1c)) p.Hit(0);
        else if (0.0f >= length) p.Hit(length == 0.0f ? 1 : 3);
        else {
            if (length != length) p.Hit(2); // NaN takes the clip's path (0 >= NaN is false)
            p.Hit(M(w, 0x18) ? 4 : 5);
            const float progress = Fv(M(w, 0x18) ? a.srcProgress : M(w, 0x2c));
            if (progress == 1.0f) p.Hit(6);
            if (progress == 0.0f) p.Hit(7);
        }
        if (CanSync(w) && I(args[0]) >= I(M(w, 0x24))) p.Hit(8);
    }, 20, 1500);
}

} // namespace

DIFF_TEST(ChoreoRequestAnimFromCamera_Construct, 0x2bbed0)
{
    ShapeScope shape(kCameraShape);
    TestAnimConstructor(ctx, "camera construct");
}
// The factory: the class's own object, answered as its cIGZUnknown (+0xf0); a failed allocation answers null.
DIFF_TEST(ChoreoRequestAnimFromCamera_Create, 0x2bc2e0)
{
    ShapeScope shape(kCameraShape);
    Create(ctx, "camera create", 0x2bc2e0, reinterpret_cast<CreateFn>(&nTSSG::cChoreoRequestAnimFromCamera::Create));
}
DIFF_TEST(ChoreoRequestAnimFromCamera_Destruct, 0x2bc010)
{
    ShapeScope shape(kCameraShape);
    Destroy(ctx, "camera destruct", kCamDestruct, false);
}
DIFF_TEST(ChoreoRequestAnimFromCamera_DeletingDestructor, 0x2bc080)
{
    ShapeScope shape(kCameraShape);
    Destroy(ctx, "camera deleting", kCamDeleting, false);
}
DIFF_TEST(ChoreoRequestAnimFromCamera_QueryInterface, 0x2bc440)
{
    ShapeScope shape(kCameraShape);
    Query(ctx, "camera query", false, kCamQuery);
}
DIFF_TEST(ChoreoRequestAnimFromCamera_Update, 0x2bc100)
{
    ShapeScope shape(kCameraShape);
    CameraUpdate(ctx, "camera update", false);
}
// Every slot of the camera request's tables (each a vtordisp thunk to its body or the bases'), both sides through their
// tables: its own bodies with its tests' worlds, the inherited cChoreoRequestAnim ones with that class's.
DIFF_TEST(ChoreoRequestAnimFromCamera_Slots, 0x2bbed0)
{
    ShapeScope shape(kCameraShape);
    Destroy(ctx, "camera slots deleting", kCamDeleting, true);
    Query(ctx, "camera slots query", true, kCamQuery);
    CameraUpdate(ctx, "camera slots update", true);
    Read(ctx, "camera slots read", true);
    Write(ctx, "camera slots write", true);
    Estimate(ctx, "camera slots end tick estimate", true);
    TicksTo(ctx, "camera slots ticks to time", true);
    Duration(ctx, "camera slots duration ticks", true);
    Add(ctx, "camera slots add target", true);
    Indexed(ctx, "camera slots remove target", kRemove, true);
    Indexed(ctx, "camera slots target", kTarget, true);
    Indexed(ctx, "camera slots target transform", kTargetTransform, true);
    Count(ctx, "camera slots target count", true);
    Plain(ctx, "camera slots set hold time", kSetHold, true);
    for (const Op &op : kShared) Plain(ctx, op.name, op, true);
}

DIFF_TEST(ChoreoRequestAnim_Construct, 0x9d7600) { TestAnimConstructor(ctx, "construct"); }
DIFF_TEST(ChoreoRequestAnim_Create, 0x9d83c0) { Create(ctx, "create"); }
DIFF_TEST(ChoreoRequestAnim_Destruct, 0x9d7750) { Destroy(ctx, "destruct", kDestruct, false); }
DIFF_TEST(ChoreoRequestAnim_DeletingDestructor, 0x9d7810) { Destroy(ctx, "deleting", kDeleting, false); }
DIFF_TEST(ChoreoRequestAnim_QueryInterface, 0x9d84f0) { Query(ctx, "query", false); }
DIFF_TEST(ChoreoRequestAnim_Read, 0x9d8450) { Read(ctx, "read", false); }
DIFF_TEST(ChoreoRequestAnim_Write, 0x9d8bf0) { Write(ctx, "write", false); }
DIFF_TEST(ChoreoRequestAnim_Update, 0x9d7980) { Update(ctx, "update", false); }
DIFF_TEST(ChoreoRequestAnim_EndTickEstimate, 0x9d8290) { Estimate(ctx, "end tick estimate", false); }
DIFF_TEST(ChoreoRequestAnim_TicksToTime, 0x9d8550) { TicksTo(ctx, "ticks to time", false); }
DIFF_TEST(ChoreoRequestAnim_DurationTicks, 0x9d87d0) { Duration(ctx, "duration ticks", false); }
DIFF_TEST(ChoreoRequestAnim_AddTarget, 0x9d7840) { Add(ctx, "add target", false); }
DIFF_TEST(ChoreoRequestAnim_RemoveTarget, 0x9d8b10) { Indexed(ctx, "remove target", kRemove, false); }
DIFF_TEST(ChoreoRequestAnim_SetHoldTime, 0x9d8c40) { Plain(ctx, "set hold time", kSetHold, false); }
DIFF_TEST(ChoreoRequestAnim_Target, 0x9d84d0) { Indexed(ctx, "target", kTarget, false); }
DIFF_TEST(ChoreoRequestAnim_TargetTransform, 0x9d84b0) { Indexed(ctx, "target transform", kTargetTransform, false); }
DIFF_TEST(ChoreoRequestAnim_TargetCount, 0x9d84a0) { Count(ctx, "target count", false); }

// Every slot of the object's own tables (its primary, the cIGZUnknown's QueryInterface, the cIChoreoRequest face's
// overrides, the cIChoreoRequestAnim face), both sides through their tables. The base's slots are the base's tests'.
DIFF_TEST(ChoreoRequestAnim_Slots, 0x9d7600)
{
    Destroy(ctx, "slots deleting", kDeleting, true);
    Query(ctx, "slots query", true);
    Read(ctx, "slots read", true);
    Write(ctx, "slots write", true);
    Update(ctx, "slots update", true);
    Estimate(ctx, "slots end tick estimate", true);
    TicksTo(ctx, "slots ticks to time", true);
    Duration(ctx, "slots duration ticks", true);
    Add(ctx, "slots add target", true);
    Indexed(ctx, "slots remove target", kRemove, true);
    Indexed(ctx, "slots target", kTarget, true);
    Indexed(ctx, "slots target transform", kTargetTransform, true);
    Count(ctx, "slots target count", true);
    Plain(ctx, "slots set hold time", kSetHold, true);
    for (const Op &op : kShared) Plain(ctx, op.name, op, true);
    // cChoreoRequest's slots behind this class's vtordisp thunks (sub ecx,[ecx-4]; sub ecx,0x24: face +0xf8 to the
    // base's +0xd4; the unknown +0xf0 to +0xcc): AddRef 0x2bc0d7 and Release 0x2bc49a, and the face's 0x2bc603 (3),
    // 0x2bc5f8 (4), 0x2bc0a3 (7), 0x2bc4f9 (8), 0x2bc4db (9), 0x2bc5a6 (10), 0x2bc56f (11), 0x2bc50f (12), 0x2bc5b9
    // (15), 0x2bc54e (17), 0x2bc590 (22), 0x2bc585 (23), 0x2bc51a (24), 0x2bc530 (25), 0x2bc271 (28), 0x2bc3be (29),
    // 0x2bc5e5 (30), 0x2bc387 (31), 0x2bc284 (33), 0x2bc5da (35), 0x2bc2a2 (39), 0x2bc420 (40), 0x2bc2ad (41),
    // 0x2bc2cb (42), 0x2bc60e (44), 0x2bc3c9 (46), 0x2bc3e7 (47), 0x2bc3b3 (48), 0x2bc5cf (49), 0x2bc3fa (51),
    // 0x2bc405 (52), 0x2bc4c8 (53), 0x2bc4bd (54), 0x2bc2c0 (55), 0x2bc371 (56), 0x2bc366 (57), 0x2bc0c4 (58),
    // 0x2bc0b9 (59), 0x2bc39d (61), 0x2bc297 (62), 0x2bc0ae (63); ours: our compiler's.
    // Folded base bodies behind the same thunks: 0x2bc525 (13), 0x2bc57a (14), 0x2bc5c4 (16), 0x2bc559 (18), 0x2bc59b
    // (19), 0x2bc543 (20), 0x2bc504 (26), 0x2bc42b (43), 0x2bc619 (45), 0x2bc37c (50). This class's own bodies behind
    // adjustor-0 thunks, reached by the table calls above: face +0xf0 QueryInterface 0x9d84dd; face +0xf8 Read 0x2bc3d4,
    // Write 0x2bc4d3, Update 0x9d7975, EndTickEstimate 0x2bc2b8, TicksToTime 0x2bc4a5, DurationTicks 0x2bc4ad; face +0x104
    // AddTarget 0x2bc0cf, RemoveTarget 0x2bc4b5, Target 0x2bc418, TargetTransform 0x2bc410, TargetCount 0x2bc3f2.
    InheritedSlots({0, 1, 2, 5, 6, 21, 32, 34, 36, 37, 38, 60}, [&](const Op &op) { Inherited(ctx, op); });
}
