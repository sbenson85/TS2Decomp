// Differential tests for cChoreoRequest (src/sg/cChoreoRequest.cpp, lane 261124s, row AN-CHOREO-REQ base). Fixture:
// tests/anim_choreo_fx.h (namespace chorq). The base's bodies run direct (their `this` the base layout's places) on a
// request built on its own (flag 0 on the base layout's vbptr); ChoreoRequest_Slots calls every slot of the base's own
// tables (all but the face's pure slots 27, 36-38) through both sides' tables.
#include "anim_choreo_fx.h"

namespace {

using namespace chorq;
using A = cChoreoRequestAdapters;

const Op kQuery{"QueryInterface", 0x9d6c50, Code(&A::QueryInterface), 'u', 0, 2, aQuery, 'b'};
const Op kAddRef{"AddRef", 0x9d62a0, Code(&A::AddRef), 'u', 1, 0, aNone, 'd'};
const Op kRelease{"Release", 0x9d6cd0, Code(&A::Release), 'u', 2, 0, aNone, 'd'};
const Op kDestruct{"Destruct", 0x9d6070, Code(&A::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kDeleting{"DeletingDestructor", 0x9d61f0, Code(&A::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};
const Op kRead{"Read", 0x9d68a0, Code(&A::Read), 'f', 0, 1, aIn, 'b'};
const Op kWrite{"Write", 0x9d6d20, Code(&A::Write), 'f', 1, 1, aOut, 'b'};
const Op kUpdate{"Update", 0x9d62c0, Code(&A::Update), 'f', 2, 1, aNow, 'v'};
const Op kUpdateEvents{"UpdateEvents", 0x9d7320, Code(&A::UpdateEvents), 'f', 3, 1, aNow, 'v'};
const Op kShift{"ShiftTimes", 0x9d72c0, Code(&A::ShiftTimes), 'f', 4, 1, aDelta, 'v'};
const Op kCancel{"Cancel", 0x9d6be0, Code(&A::Cancel), 'f', 6, 0, aNone, 'v'};
const Op kSetState{"SetState", 0x9d6220, Code(&A::SetState), 'f', 7, 3, aState, 'v'};
const Op kIsDone{"IsDone", 0x9d66b0, Code(&A::IsDone), 'f', 60, 0, aNone, 'b'};
const Op kRepeats{"Repeats", 0x9d6850, Code(&A::Repeats), 'f', 48, 0, aNone, 'b'};
const Op kIsRunning{"IsRunning", 0x9d6830, Code(&A::IsRunning), 'f', 32, 0, aNone, 'b'};

// The counted setters (an old value released, a new one counted) and the plain ones (a word stored).
const Op kCounted[] = {
    {"SetSource", 0x9d6f90, Code(&A::SetSource), 'f', 8, 1, aSource, 'v'},
    {"SetAnimation", 0x9d6f20, Code(&A::SetAnimation), 'f', 9, 1, aAnimation, 'v'},
    {"SetEventHandler", 0x9d7020, Code(&A::SetEventHandler), 'f', 24, 1, aHandler, 'v'},
    {"SetTransform54", 0x9d7110, Code(&A::SetAttachment), 'f', 21, 2, aTransformObj, 'v'},
};
const Op kPlain[] = {
    {"SetNode", 0x9d6f70, Code(&A::SetNode), 'f', 5, 1, aNode, 'v'},
    {"SetStartTick", 0x9d7210, Code(&A::SetStartTick), 'f', 10, 1, aTick, 'v'},
    {"SetProgress", 0x9d7170, Code(&A::SetProgress), 'f', 11, 1, aFloat, 'v'},
    {"SetProgressEnd", 0x9d7000, Code(&A::SetProgressEnd), 'f', 12, 1, aFloat, 'v'},
    {"SetWeight", 0x9d7230, Code(&A::SetWeight), 'f', 15, 1, aFloat, 'v'},
    {"SetMirrored", 0x9d70d0, Code(&A::SetMirrored), 'f', 17, 1, aBool, 'v'},
    {"SetTransform74", 0x9d71e0, Code(&A::SetPlacedTransform), 'f', 22, 1, aTransform, 'v'},
    {"SetTransform90", 0x9d71b0, Code(&A::SetSkeletonLocalTransform), 'f', 23, 1, aTransform, 'v'},
    {"SetFlagBC", 0x9d7090, Code(&A::SetTopLevel), 'f', 25, 1, aBool, 'v'},
    {"State", 0x9d72b0, Code(&A::State), 'f', 30, 0, aNone, 'd'},
    {"StateWasSet", 0x9d66a0, Code(&A::StateWasSet), 'f', 31, 0, aNone, 'b'},
    {"StartTick", 0x9d72a0, Code(&A::StartTick), 'f', 35, 0, aNone, 'd'},
    {"Progress", 0x9d6c40, Code(&A::Progress), 'f', 40, 0, aNone, 'f'},
    {"ProgressEnd", 0x9d6650, Code(&A::ProgressEnd), 'f', 41, 0, aNone, 'f'},
    {"Weight", 0x9d7480, Code(&A::Weight), 'f', 44, 0, aNone, 'f'},
    {"IsMirrored", 0x9d6890, Code(&A::IsMirrored), 'f', 46, 0, aNone, 'b'},
    {"EventHandler", 0x9d6660, Code(&A::EventHandler), 'f', 55, 0, aNone, 'p'},
};
// The slots with no hook row (bodies of under 5 bytes, or folded with other classes): only through the tables.
// Folded bodies verified through these slots, no hook (each reached through a thunk shared with other families),
// by slot: 13 SetEndMode 0x9d7070, 14 SetRank 0x9d7190, 16 SetBlend 0x9d7250, 18 SetLoopCount 0x9d70f0,
// 19 SetRate 0x2b6ba0, 20 SetAngle 0x9d70b0, 26 SetAnimTime 0x9d6fe0, 43 Rank 0x2b6310, 45 Blend 0x9d7490,
// 47 LoopCount 0x9d6c20, 49 Rate 0x2b6350, 50 Angle 0x9d6690, 63 EndTick 0x9d6270. InheritedSlots also runs each
// through the derived requests' tables.
const Op kShared[] = {
    {"SetStateWord", 0, nullptr, 'm', 1, 1, aState, 'v'},
    {"SetEndTickWord", 0, nullptr, 'm', 2, 1, aTick, 'v'},
    {"SetEndMode", 0, nullptr, 'f', 13, 1, aWord, 'v'},
    {"SetWord38", 0, nullptr, 'f', 14, 1, aWord, 'v'},
    {"SetBlend", 0, nullptr, 'f', 16, 1, aBlend, 'v'},
    {"SetLoopCount", 0, nullptr, 'f', 18, 1, aLoops, 'v'},
    {"SetRate", 0, nullptr, 'f', 19, 1, aFloat, 'v'},
    {"SetFloat50", 0, nullptr, 'f', 20, 1, aFloat, 'v'},
    {"SetAnimTime", 0, nullptr, 'f', 26, 1, aFloat, 'v'},
    {"Node", 0, nullptr, 'f', 28, 0, aNone, 'p'},
    {"IsCancelled", 0, nullptr, 'f', 29, 0, aNone, 'b'},
    {"Source", 0, nullptr, 'f', 33, 0, aNone, 'p'},
    {"Animation", 0, nullptr, 'f', 34, 0, aNone, 'p'},
    {"CurrentTick", 0, nullptr, 'f', 39, 0, aNone, 'd'},
    {"EndMode", 0, nullptr, 'f', 42, 0, aNone, 'd'},
    {"Word38", 0, nullptr, 'f', 43, 0, aNone, 'd'},
    {"Blend", 0, nullptr, 'f', 45, 0, aNone, 'p'},
    {"LoopCount", 0, nullptr, 'f', 47, 0, aNone, 'd'},
    {"Rate", 0, nullptr, 'f', 49, 0, aNone, 'f'},
    {"Float50", 0, nullptr, 'f', 50, 0, aNone, 'f'},
    {"Transform54", 0, nullptr, 'f', 51, 0, aNone, 'p'},
    {"Object70", 0, nullptr, 'f', 52, 0, aNone, 'p'},
    {"Transform74", 0, nullptr, 'f', 53, 0, aNone, 'p'},
    {"Transform90", 0, nullptr, 'f', 54, 0, aNone, 'p'},
    {"HasStarted", 0, nullptr, 'f', 56, 0, aNone, 'b'},
    {"IsSynced", 0, nullptr, 'f', 57, 0, aNone, 'b'},
    {"SyncTick", 0, nullptr, 'f', 58, 0, aNone, 'd'},
    {"SyncedStartTime", 0, nullptr, 'f', 59, 0, aNone, 'f'},
    {"FlagBC", 0, nullptr, 'f', 61, 0, aNone, 'b'},
    {"AnimTime", 0, nullptr, 'f', 62, 0, aNone, 'f'},
    {"EndTick", 0, nullptr, 'f', 63, 0, aNone, 'd'},
};

int32_t I(uint32_t w) { return int32_t(w); }
bool Synced(const World &w) { return M(w, 0xb0) >> 8 & 0xff; }
bool Repeats(const World &w) { return M(w, 0x48) > 1; }

void Plain(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"called"};
    RunReq(ctx, test, op, slots, names, NoTweak, [](const World &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}
// EndMode (slot 42: the vtordisp thunk 0x2b6327 into the folded body 0x2b6330) returns the whole word at +0x34; the
// world keeps modes 0-6, so this run stores any word there to show no narrower read.
void EndModeWord(difftest::Context &ctx, const char *test, const Op &op)
{
    static const char *const names[] = {"called"};
    RunReq(ctx, test, op, true, names, [](World &w, uint32_t *, std::mt19937 &rng) { M(w, 0x34) = rng(); },
           [](const World &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}
void Counted(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"null", "the same", "another"};
    const unsigned off = op.slot == 8 ? 0x18 : op.slot == 9 ? 0x1c : op.slot == 24 ? 0x20 : 0x70;
    RunReq(ctx, test, op, slots, names, NoTweak, [&op, off](const World &w, const uint32_t *a, auto &p) {
        const uint32_t v = op.args == aTransformObj ? a[1] : a[0];
        p.Hit(!v ? 0 : v == M(w, off) ? 1 : 2);
    }, 40, 600);
}
void Query(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"null out", "iid 1", "request iid", "other"};
    RunReq(ctx, test, kQuery, slots, names, NoTweak, [](const World &, const uint32_t *a, auto &p) {
        p.Hit(!a[1] ? 0 : a[0] == 1 ? 1 : a[0] == kIid ? 2 : 3);
    });
}
void Refs(difftest::Context &ctx, const char *test, bool slots, bool release)
{
    static const char *const names[] = {"to zero", "held"};
    RunReq(ctx, test, release ? kRelease : kAddRef, slots, names, NoTweak,
           [release](const World &w, const uint32_t *, auto &p) { p.Hit(release && M(w, 0x08) == 1 ? 0 : 1); },
           release ? 40 : 0);
}
void Destroy(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"blend", "no blend", "deleting"};
    static const char *const kept[] = {"blend", "no blend"};
    auto classify = [](const World &w, const uint32_t *a, auto &p) {
        p.Hit(M(w, 0x40) ? 0 : 1);
        if (a[0] & 1) p.Hit(2);
    };
    if (op.args == aFlags) RunReq(ctx, test, op, slots, names, NoTweak, classify);
    else RunReq(ctx, test, op, slots, kept, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        p.Hit(M(w, 0x40) ? 0 : 1);
    });
}
void Read(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"blend read", "no blend", "a blend replaced"};
    RunReq(ctx, test, kRead, slots, names, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        p.Hit(w.script[11] ? 0 : 1);
        if (w.script[11] && M(w, 0x40)) p.Hit(2);
    });
}
void Write(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"blend", "no blend"};
    RunReq(ctx, test, kWrite, slots, names, NoTweak,
           [](const World &w, const uint32_t *, auto &p) { p.Hit(M(w, 0x40) ? 0 : 1); });
}
void Shift(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"start set", "start unset", "end set", "end unset"};
    RunReq(ctx, test, kShift, slots, names, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        p.Hit(M(w, 0x24) == kNoTick ? 1 : 0);
        p.Hit(M(w, 0x28) == kNoEnd ? 3 : 2);
    });
}
void Cancel(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"blend", "no blend"};
    RunReq(ctx, test, kCancel, slots, names, NoTweak,
           [](const World &w, const uint32_t *, auto &p) { p.Hit(M(w, 0x40) ? 0 : 1); });
}

// Update's paths (the world after SyncSafe; `now` the argument).
constexpr const char *kUpdatePaths[] = {"before start", "synced already", "no fade-out", "fade-out ahead", "past end",
                                        "sync animation", "sync loco speed", "sync loco speed blend",
                                        "sync loco no length", "sync no loco", "end tick unset", "now at start",
                                        "fade-out starting now", "fade-out tick at end", "progress at end"};
void ClassifyUpdate(const World &w, int32_t now, auto &p)
{
    if (M(w, 0x28) == kNoEnd) p.Hit(10);
    if (now < I(M(w, 0x24))) return p.Hit(0);
    if (Synced(w)) return p.Hit(1);
    if (!CanSync(w)) return p.Hit(2);
    const float since = float(double(float(now - I(M(w, 0x24)))) - double(AsFloat(w.fadeOutStart)));
    if (!(since >= 0.0f)) return p.Hit(3);
    if (int32_t(float(now) - since) >= I(M(w, 0x28))) return p.Hit(4);
    if (M(w, 0x1c)) return p.Hit(5);
    if (!w.loco) return p.Hit(9);
    if (!w.path || !(AsFloat(w.pathLength) > 0.0f)) return p.Hit(8);
    p.Hit(w.speedBlend ? 7 : 6);
}
void SyncTweak(World &w, uint32_t *, std::mt19937 &rng) { SyncSafe(w, rng); }

// The updates' compares at equality, all reachable in game (whole tick counts, whole fade-out starts): now at the start
// tick, the fade-out starting this very tick (sinceFade 0), the fade-out's tick at the end tick, and the progress at
// its end threshold. Drawn after SyncSafe; `now` stays in its [0, 400] (or the start plus at most 99).
float EndAt(const World &w) { return float(double(AsFloat(M(w, 0x30))) - double(1e-6f)); }
float SinceFade(const World &w, int32_t now)
{
    return float(double(float(now - I(M(w, 0x24)))) - double(AsFloat(w.fadeOutStart)));
}
void Boundary(World &w, uint32_t *a, std::mt19937 &rng)
{
    const uint32_t pick = rng() % 8;
    if (pick == 0 && M(w, 0x24) != kNoTick) a[0] = M(w, 0x24);
    if ((pick == 1 || pick == 2) && CanSync(w) && I(M(w, 0x24)) >= 0 && I(M(w, 0x24)) < 300) {
        const int32_t k = int32_t(rng() % 70);
        w.fadeOutStart = Fl(float(k));
        a[0] = uint32_t(I(M(w, 0x24)) + k + (pick == 2 ? int32_t(rng() % 30) : 0));
        M(w, 0x28) = pick == 1 ? kNoEnd : uint32_t(int32_t(float(I(a[0])) - SinceFade(w, I(a[0]))));
    }
    if (pick == 3) M(w, 0x2c) = Fl(EndAt(w));
}
void BoundaryHits(const World &w, int32_t now, auto &p, unsigned base)
{
    if (M(w, 0x24) != kNoTick && now == I(M(w, 0x24))) p.Hit(base);
    if (now >= I(M(w, 0x24)) && !Synced(w) && CanSync(w)) {
        const float since = SinceFade(w, now);
        if (since == 0.0f) p.Hit(base + 1);
        if (since >= 0.0f && int32_t(float(now) - since) == I(M(w, 0x28))) p.Hit(base + 2);
    }
    if (AsFloat(M(w, 0x2c)) == EndAt(w)) p.Hit(base + 3);
}
// Half the worlds steered to a sync (a blend fading out from early on, not yet synced, no end), more of them walks; a
// sixth of them given an end at or before the fade-out's start (past end).
void SteerSync(World &w, uint32_t *a, std::mt19937 &rng)
{
    const uint32_t pick = rng() % 6;
    if (pick < 3) {
        M(w, 0x40) = P(&F(kBlend));
        M(w, 0xb0) &= ~0xff00u;
        w.fadeOut = Fl(Uni(rng, 0.5f, 50.0f));
        w.fadeOutStart = Fl(Uni(rng, pick == 0 ? 0.0f : -50.0f, 100.0f));
        M(w, 0x28) = kNoEnd;
        if (rng() % 3) M(w, 0x1c) = 0;
    }
    SyncSafe(w, rng);
    if (pick == 0 && M(w, 0x24) != kNoTick)
        M(w, 0x28) = uint32_t(I(M(w, 0x24)) + int32_t(AsFloat(w.fadeOutStart)) - int32_t(rng() % 10));
    Boundary(w, a, rng);
}
void Update(difftest::Context &ctx, const char *test, bool slots)
{
    RunReq(ctx, test, kUpdate, slots, kUpdatePaths, SteerSync,
           [](const World &w, const uint32_t *a, auto &p) {
               ClassifyUpdate(w, I(a[0]), p);
               BoundaryHits(w, I(a[0]), p, 11);
           }, 20, 3000);
}
void UpdateEvents(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"no node", "no handler", "no animation", "animation advanced", "now at start",
                                        "fade-out starting now", "fade-out tick at end", "progress at end"};
    RunReq(ctx, test, kUpdateEvents, slots, names, SteerSync,[](const World &w, const uint32_t *a, auto &p) {
        p.Hit(!M(w, 0x0c) ? 0 : !w.find ? 1 : !w.found ? 2 : 3);
        BoundaryHits(w, I(a[0]), p, 4);
    });
}
void SetState(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"raised", "raised to done", "not raised", "notify"};
    RunReq(ctx, test, kSetState, slots, names, SyncTweak, [](const World &w, const uint32_t *a, auto &p) {
        p.Hit(I(M(w, 0x10)) < I(a[1]) ? (I(a[1]) == 3 ? 1 : 0) : 2);
        if (a[2] & 0xff) p.Hit(3);
    });
}
void IsDone(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"done already", "repeats", "mode 2", "mode 3", "mode 4", "mode 5",
                                        "other mode", "end tick unset", "end tick from current"};
    RunReq(ctx, test, op, slots, names, NoTweak, [](const World &w, const uint32_t *, auto &p) {
        if (M(w, 0x28) == kNoEnd) p.Hit(7);
        if (M(w, 0x28) == kNoEnd && M(w, 0xac) != kNoTick && (I(M(w, 0x10)) == 3 || M(w, 0x34) == 2)) p.Hit(8);
        if (I(M(w, 0x10)) == 3) return p.Hit(0);
        if (Repeats(w)) return p.Hit(1);
        const uint32_t mode = M(w, 0x34);
        p.Hit(mode >= 2 && mode <= 5 ? mode : 6);
    });
}
void Bools(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"true", "false"};
    RunReq(ctx, test, op, slots, names, NoTweak, [&op](const World &w, const uint32_t *, auto &p) {
        p.Hit(op.slot == 48 ? (Repeats(w) ? 0 : 1) : (I(M(w, 0x10)) == 2 ? 0 : 1));
    }, 40, 600);
}

} // namespace

DIFF_TEST(ChoreoRequest_Construct, 0x9d5e80) { TestConstructor(ctx, "construct"); }
DIFF_TEST(ChoreoRequest_Destruct, 0x9d6070) { Destroy(ctx, "destruct", kDestruct, false); }
DIFF_TEST(ChoreoRequest_DeletingDestructor, 0x9d61f0) { Destroy(ctx, "deleting", kDeleting, false); }
DIFF_TEST(ChoreoRequest_QueryInterface, 0x9d6c50) { Query(ctx, "query", false); }
DIFF_TEST(ChoreoRequest_AddRef, 0x9d62a0) { Refs(ctx, "addref", false, false); }
DIFF_TEST(ChoreoRequest_Release, 0x9d6cd0) { Refs(ctx, "release", false, true); }
DIFF_TEST(ChoreoRequest_Read, 0x9d68a0) { Read(ctx, "read", false); }
DIFF_TEST(ChoreoRequest_Write, 0x9d6d20) { Write(ctx, "write", false); }
DIFF_TEST(ChoreoRequest_Update, 0x9d62c0) { Update(ctx, "update", false); }
DIFF_TEST(ChoreoRequest_UpdateEvents, 0x9d7320) { UpdateEvents(ctx, "update events", false); }
DIFF_TEST(ChoreoRequest_ShiftTimes, 0x9d72c0) { Shift(ctx, "shift", false); }
DIFF_TEST(ChoreoRequest_Cancel, 0x9d6be0) { Cancel(ctx, "cancel", false); }
DIFF_TEST(ChoreoRequest_SetState, 0x9d6220) { SetState(ctx, "set state", false); }
DIFF_TEST(ChoreoRequest_IsDone, 0x9d66b0) { IsDone(ctx, "is done", kIsDone, false); }
DIFF_TEST(ChoreoRequest_Repeats, 0x9d6850) { Bools(ctx, "repeats", kRepeats, false); }
DIFF_TEST(ChoreoRequest_IsRunning, 0x9d6830) { Bools(ctx, "is running", kIsRunning, false); }
DIFF_TEST(ChoreoRequest_SetSource, 0x9d6f90) { Counted(ctx, "set source", kCounted[0], false); }
DIFF_TEST(ChoreoRequest_SetAnimation, 0x9d6f20) { Counted(ctx, "set animation", kCounted[1], false); }
DIFF_TEST(ChoreoRequest_SetEventHandler, 0x9d7020) { Counted(ctx, "set event handler", kCounted[2], false); }
DIFF_TEST(ChoreoRequest_SetTransform54, 0x9d7110) { Counted(ctx, "set transform 54", kCounted[3], false); }
DIFF_TEST(ChoreoRequest_SetNode, 0x9d6f70) { Plain(ctx, "set node", kPlain[0], false); }
DIFF_TEST(ChoreoRequest_SetStartTick, 0x9d7210) { Plain(ctx, "set start tick", kPlain[1], false); }
DIFF_TEST(ChoreoRequest_SetProgress, 0x9d7170) { Plain(ctx, "set progress", kPlain[2], false); }
DIFF_TEST(ChoreoRequest_SetProgressEnd, 0x9d7000) { Plain(ctx, "set progress end", kPlain[3], false); }
DIFF_TEST(ChoreoRequest_SetWeight, 0x9d7230) { Plain(ctx, "set weight", kPlain[4], false); }
DIFF_TEST(ChoreoRequest_SetMirrored, 0x9d70d0) { Plain(ctx, "set mirrored", kPlain[5], false); }
DIFF_TEST(ChoreoRequest_SetTransform74, 0x9d71e0) { Plain(ctx, "set transform 74", kPlain[6], false); }
DIFF_TEST(ChoreoRequest_SetTransform90, 0x9d71b0) { Plain(ctx, "set transform 90", kPlain[7], false); }
DIFF_TEST(ChoreoRequest_SetFlagBC, 0x9d7090) { Plain(ctx, "set flag bc", kPlain[8], false); }
DIFF_TEST(ChoreoRequest_State, 0x9d72b0) { Plain(ctx, "state", kPlain[9], false); }
DIFF_TEST(ChoreoRequest_StateWasSet, 0x9d66a0) { Plain(ctx, "state was set", kPlain[10], false); }
DIFF_TEST(ChoreoRequest_StartTick, 0x9d72a0) { Plain(ctx, "start tick", kPlain[11], false); }
DIFF_TEST(ChoreoRequest_Progress, 0x9d6c40) { Plain(ctx, "progress", kPlain[12], false); }
DIFF_TEST(ChoreoRequest_ProgressEnd, 0x9d6650) { Plain(ctx, "progress end", kPlain[13], false); }
DIFF_TEST(ChoreoRequest_Weight, 0x9d7480) { Plain(ctx, "weight", kPlain[14], false); }
DIFF_TEST(ChoreoRequest_IsMirrored, 0x9d6890) { Plain(ctx, "is mirrored", kPlain[15], false); }
DIFF_TEST(ChoreoRequest_EventHandler, 0x9d6660) { Plain(ctx, "event handler", kPlain[16], false); }

// Every slot of the base's own tables (a request built on its own: flag 0), both sides through their tables.
DIFF_TEST(ChoreoRequest_Slots, 0x9d5e80)
{
    Destroy(ctx, "slots deleting", kDeleting, true);
    Query(ctx, "slots query", true);
    Refs(ctx, "slots addref", true, false);
    Refs(ctx, "slots release", true, true);
    Read(ctx, "slots read", true);
    Write(ctx, "slots write", true);
    Update(ctx, "slots update", true);
    UpdateEvents(ctx, "slots update events", true);
    Shift(ctx, "slots shift", true);
    Cancel(ctx, "slots cancel", true);
    SetState(ctx, "slots set state", true);
    IsDone(ctx, "slots is done", kIsDone, true);
    Bools(ctx, "slots repeats", kRepeats, true);
    Bools(ctx, "slots is running", kIsRunning, true);
    for (const Op &op : kCounted) Counted(ctx, op.name, op, true);
    for (const Op &op : kPlain) Plain(ctx, op.name, op, true);
    for (const Op &op : kShared) Plain(ctx, op.name, op, true);
    for (const Op &op : kShared)
        if (op.slot == 42) EndModeWord(ctx, "end mode word", op);
}
