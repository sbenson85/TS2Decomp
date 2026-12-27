// cChoreoRequestLoco (lane 261125a) against the image: the constructor and factory, every hooked body direct, and every
// slot of the object's own tables through the tables. Fixture: anim_choreo_request_loco_fx.h.
//
// Narrowings (each one what the game ensures, or what the original does not determine):
//   - Update's path is set (ORIGINAL-BUG: Update reads through a null path; every request the locomotion helpers make
//     has one), and so are the estimates' wherever they read it (DurationTicks's, and EndTickEstimate's through it).
//   - A source walking a path has a length (at least 0.5: Update divides by it, ORIGINAL-BUG).
//   - Where Update, EndWalk or Cancel can reach the base's sync: chorq's SyncSafe, now and the current tick one of
//     [0, 400), the request counted at least once (the sync's QueryInterface reaches this object: a count of 0 would
//     free it), no animation resource (a locomotion request's length is its path's).
//   - Where the time can wrap (the sync, or a repeating walk) with no length to wrap into: the animation time 0, no speed
//     and no speed blend (ORIGINAL-BUG: a time out of range never wraps; the loops never end); a repeating walk's start
//     and current ticks in [0, 400) (the wrap's loop count stays small).
//   - The headings finite (ORIGINAL-BUG in Update: an infinite turn never wraps); the slot index below the count; the
//     size of the speed (+0xec) the speed's (SetSpeed keeps them so).
//   - PlanFromRequest's bools by their byte (the image pushes the caller's whole argument words; the plan reads bytes).
#include "anim_choreo_request_loco_fx.h"

#include <cmath>

namespace {

using namespace chorqlo;
using LA = cChoreoRequestLocoAdapters;

const Op kDestruct{"Destruct", 0xa20140, Code(&LA::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kDeleting{"DeletingDestructor", 0xa202b0, Code(&LA::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};
const Op kQuery{"QueryInterface", 0xa216d0, Code(&LA::QueryInterface), 'u', 0, 2, aIid, 'b'};
const Op kRead{"Read", 0xa214e0, Code(&LA::Read), 'f', 0, 1, aIn, 'b'};
const Op kWrite{"Write", 0xa22010, Code(&LA::Write), 'f', 1, 1, aOut, 'b'};
const Op kUpdate{"Update", 0xa20330, Code(&LA::Update), 'f', 2, 1, aNow, 'v'};
// Face slot 6: in the image's table behind the vtordisp thunk 0xa21513 (ours: our compiler's), run by the Slots test.
const Op kCancel{"Cancel", 0xa21520, Code(&LA::Cancel), 'f', 6, 0, aNone, 'v'};
const Op kSetMirrored{"SetMirrored", 0xa221e0, Code(&LA::SetMirrored), 'f', 17, 1, aBool, 'v'};
const Op kEstimate{"EndTickEstimate", 0xa20fa0, Code(&LA::EndTickEstimate), 'f', 36, 1, aBool, 'd'};
const Op kTicksTo{"TicksToTime", 0xa21750, Code(&LA::TicksToTime), 'f', 37, 1, aTime, 'd'};
const Op kDuration{"DurationTicks", 0xa21b60, Code(&LA::DurationTicks), 'f', 38, 1, aBool, 'd'};
// Face slot 60: in the image's table behind the vtordisp thunk 0xa2120e (ours: our compiler's), run by the Slots test.
const Op kIsDone{"IsDone", 0xa21220, Code(&LA::IsDone), 'f', 60, 0, aNone, 'b'};
const Op kSetStartHeading{"SetStartHeading", 0xa22260, Code(&LA::SetStartHeading), 'l', 1, 1, aFloat, 'v'};
const Op kSetDurationMs{"SetDurationMs", 0xa222e0, Code(&LA::SetDurationMs), 'l', 5, 1, aFloat, 'v'};
const Op kSetSpeed{"SetSpeed", 0xa22320, Code(&LA::SetSpeed), 'l', 6, 1, aFloat, 'v'};
const Op kSetSpeedBlend{"SetSpeedBlend", 0xa22290, Code(&LA::SetSpeedBlend), 'l', 7, 1, aSpeedBlend, 'v'};
const Op kSetStartKey{"SetStartKey", 0xa220a0, Code(&LA::SetStartKey), 'l', 8, 1, aFloat, 'v'};
const Op kSetTurnTicks{"SetTurnTicks", 0xa22080, Code(&LA::SetTurnTicks), 'l', 12, 1, aWord, 'v'};
const Op kSetSlotWeight{"SetSlotWeight", 0xa221b0, Code(&LA::SetSlotWeight), 'l', 14, 2, aSlotWeight, 'v'};
const Op kSetObjectCC{"SetObjectCC", 0xa22140, Code(&LA::SetObjectCC), 'l', 15, 1, aObject, 'v'};
const Op kSetDisplayNode{"SetDisplayNode", 0xa220c0, Code(&LA::SetDisplayNode), 'l', 16, 1, aObject, 'v'};
const Op kEndWalk{"EndWalk", 0xa223b0, Code(&LA::EndWalk), 'l', 17, 3, aEndWalk, 'v'};
const Op kStartHeading{"StartHeading", 0xa22380, Code(&LA::StartHeading), 'l', 19, 0, aNone, 'f'};
const Op kDurationMs{"DurationMs", 0xa22640, Code(&LA::DurationMs), 'l', 23, 0, aNone, 'D'};
const Op kStartKey{"StartKey", 0xa20f80, Code(&LA::StartKey), 'l', 26, 0, aNone, 'f'};
const Op kSlotWeight{"SlotWeight", 0xa21140, Code(&LA::SlotWeight), 'l', 32, 1, aSlot, 'f'};
const Op kPathTurn{"PathTurn", 0xa20e40, Code(&LA::PathTurn), 'l', 38, 2, aTurn, 'f'};

// The plain hooked bodies (setters and getters).
const Op *const kPlain[] = {&kSetMirrored, &kSetStartHeading, &kSetDurationMs, &kSetSpeed, &kSetSpeedBlend,
                            &kSetStartKey, &kSetTurnTicks, &kSetSlotWeight, &kSetObjectCC, &kStartHeading,
                            &kDurationMs, &kStartKey, &kSlotWeight};

// The slots with no hook (folded with other classes' bodies, or shared): through the tables only.
const Op kShared[] = {
    {"SetPath", 0, nullptr, 'l', 0, 1, aPath, 'v'},
    {"SetEndHeading", 0, nullptr, 'l', 2, 1, aFloat, 'v'},
    {"SetTurn", 0, nullptr, 'l', 3, 1, aFloat, 'v'},
    {"SetLocoState", 0, nullptr, 'l', 4, 1, aWord, 'v'},
    {"SetStartPhase", 0, nullptr, 'l', 9, 1, aFloat, 'v'},
    {"SetEndKey", 0, nullptr, 'l', 10, 1, aFloat, 'v'},
    {"SetStartWeight", 0, nullptr, 'l', 11, 1, aFloat, 'v'},
    {"SetEndPhase", 0, nullptr, 'l', 13, 1, aFloat, 'v'},
    {"Path", 0, nullptr, 'l', 18, 0, aNone, 'p'},
    {"EndHeading", 0, nullptr, 'l', 20, 0, aNone, 'f'},
    {"Turn", 0, nullptr, 'l', 21, 0, aNone, 'f'},
    {"LocoState", 0, nullptr, 'l', 22, 0, aNone, 'd'},
    {"Speed", 0, nullptr, 'l', 24, 0, aNone, 'f'},
    {"SpeedBlend", 0, nullptr, 'l', 25, 0, aNone, 'p'},
    {"StartPhase", 0, nullptr, 'l', 27, 0, aNone, 'f'},
    {"StartWeight", 0, nullptr, 'l', 28, 0, aNone, 'f'},
    {"TurnTicks", 0, nullptr, 'l', 29, 0, aNone, 'd'},
    {"EndKey", 0, nullptr, 'l', 30, 0, aNone, 'f'},
    {"EndPhase", 0, nullptr, 'l', 31, 0, aNone, 'f'},
    {"ObjectCC", 0, nullptr, 'l', 33, 0, aNone, 'p'},
    {"DisplayNode", 0, nullptr, 'l', 34, 0, aNone, 'p'},
    {"Position", 0, nullptr, 'l', 35, 0, aNone, 'p'},
    {"Heading", 0, nullptr, 'l', 36, 0, aNone, 'f'},
    {"FinalHeading", 0, nullptr, 'l', 37, 0, aNone, 'f'},
    {"Kind", 0, nullptr, 'f', 27, 0, aNone, 'd'},
    // cChoreoRequest's SetNode behind the face's vtordisp thunk 0xa2204c (ours: our compiler's)
    {"SetNode", 0, nullptr, 'f', 5, 1, aNode, 'v'},
    // cChoreoRequest::SetAttachment (0x9d7110) behind the face's vtordisp thunk 0xa22201 (ours: our compiler's)
    {"SetTransform54", 0, nullptr, 'f', 21, 2, aTransformObj, 'v'},
};

int32_t I(uint32_t w) { return int32_t(w); }
float Fv(uint32_t w) { return AsFloat(w); }
bool Started(const World &w) { return M(w, 0xb0) & 0xff; }
bool Repeats(const World &w) { return M(w, 0x48) > 1; }
float PathLength(const LoWorld &l) { return Mem(l, 0xc8) == P(&F(kAlt)) ? Fv(l.otherLength) : Fv(l.a.w.pathLength); }
// The image's end threshold: the progress end less 1e-6, subtracted in double and stored as a float.
float Threshold(float end) { return static_cast<float>(double(end) - double(1e-6f)); }
auto None() { return [](LoWorld &, uint32_t *, std::mt19937 &) {}; }

void Plain(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"called"};
    RunLoco(ctx, test, op, slots, names, None(), [](const LoWorld &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}

// The walks that reach the base's update or state (Update, EndWalk, Cancel): the narrowings above.
void SafeLoco(LoWorld &l, uint32_t *args, std::mt19937 &rng)
{
    World &w = l.a.w;
    w.loco = true, w.path = Mem(l, 0xc8) != 0;
    SyncSafe(w, rng);
    const bool sync = CanSync(w);
    if (sync) {
        if (args[0] >= 400) args[0] = rng() % 400;
        M(w, 0xac) = rng() % 400;
        if (!M(w, 0x08)) M(w, 0x08) = 1;
        M(w, 0x1c) = 0;
    }
    if (Repeats(w)) {
        if (args[0] >= 400) args[0] = rng() % 400;
        M(w, 0x24) = rng() % 300, M(w, 0xac) = rng() % 400;
    }
    if ((sync || Repeats(w)) && !(w.path && PathLength(l) > 0.0f)) {
        M(w, 0xc0) = 0;
        Mem(l, 0xe8) = Mem(l, 0xec) = 0;
        Mem(l, 0xd4) = 0;
    }
}

// An inherited cChoreoRequest slot through both sides' tables, under the narrowings of the walks that reach the base's
// sync (SafeLoco: its tick clamp only on an op whose first argument is a time) and Update's set path (the base's
// UpdateEvents calls this class's Update). The base's second object (kAlt) is a path here, with no vbptr: the setters
// that take an object get the drawn first one or none.
void Inherited(difftest::Context &ctx, const Op &op)
{
    static const char *const names[] = {"called"};
    const bool timed = op.args == aNow || op.args == aTick || op.args == aState;
    RunLoco(ctx, op.name, op, true, names, [timed](LoWorld &l, uint32_t *args, std::mt19937 &rng) {
        if (args[0] == P(&F(kAlt))) args[0] = 0;
        if (!Mem(l, 0xc8)) Mem(l, 0xc8) = P(&F(kPath));
        uint32_t scratch[3] = {args[0], args[1], args[2]};
        SafeLoco(l, timed ? args : scratch, rng);
    }, [](const LoWorld &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}

// ---- the lifetime ----
void Destroy(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"display node", "parent", "no display node", "path", "speed blend",
                                        "deleting", "kept"};
    auto classify = [](const LoWorld &l, const uint32_t *, auto &p) {
        p.Hit(Mem(l, 0xd0) ? 0 : 2);
        if (Mem(l, 0xd0) && l.parent) p.Hit(1);
        if (Mem(l, 0xc8)) p.Hit(3);
        if (Mem(l, 0xd4)) p.Hit(4);
    };
    if (op.args == aFlags) {
        RunLoco(ctx, test, op, slots, names, None(), [&classify](const LoWorld &l, const uint32_t *a, auto &p) {
            classify(l, a, p);
            p.Hit(a[0] & 1 ? 5 : 6);
        }, 40, 600);
    } else {
        static const char *const kept[] = {"display node", "parent", "no display node", "path", "speed blend"};
        RunLoco(ctx, test, op, slots, kept, None(), classify, 40, 600);
    }
}

void Query(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"null out", "iid 1", "request iid", "loco iid", "other"};
    RunLoco(ctx, test, kQuery, slots, names, None(), [](const LoWorld &, const uint32_t *a, auto &p) {
        p.Hit(!a[1] ? 0 : a[0] == 1 ? 1 : a[0] == kIid ? 2 : a[0] == kIidLoco ? 3 : 4);
    });
}

// ---- the stream: the magic and version, then the base's ----
void Read(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"called"};
    RunLoco(ctx, test, kRead, slots, names, None(), [](const LoWorld &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}
void Write(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"called"};
    RunLoco(ctx, test, kWrite, slots, names, None(), [](const LoWorld &, const uint32_t *, auto &p) { p.Hit(0); }, 40,
            300);
}

// ---- Update ----
void SteerUpdate(LoWorld &l, uint32_t *args, std::mt19937 &rng)
{
    World &w = l.a.w;
    switch (rng() % 6) {
    case 0: if (M(w, 0xac) != kNoTick) args[0] = M(w, 0xac); break;
    case 1: if (M(w, 0x24) != kNoTick) args[0] = M(w, 0x24); break;
    case 2: M(w, 0x18) = 0; break;
    case 3: M(w, 0xac) = kNoTick; break;
    }
    if (!Mem(l, 0xc8) || rng() % 2) Mem(l, 0xc8) = P(&F(kPath)); // narrowing: Update's path is set
    // Boundaries: a rate of +-0 (the progress's sign test), and a heading turn of exactly -pi from a start of +-0 with
    // the update at the start tick (the turn's wrap bound, the share's sign; an end before the start makes it -0).
    if (rng() % 6 == 0) M(w, 0x4c) = rng() % 2 ? 0x80000000u : 0u;
    if (rng() % 3 == 0) {
        Mem(l, 0xd8) = rng() % 2 ? 0x80000000u : 0u;
        Mem(l, 0xdc) = Fl(-3.1415927f);
        if (M(w, 0x24) != kNoTick) args[0] = M(w, 0x24);
        if (rng() % 2) w.pathLength = Fl(0.0f); // the turn is the no-length branch's
        if (rng() % 2) M(w, 0x28) = M(w, 0x24) - 1 - rng() % 50;
    }
    SafeLoco(l, args, rng);
    // Planted: a single walk that does not move (no source, no speed blend, speed 0), its time on a length of 4 so that
    // time / length is exact, landing the progress exactly on the end threshold or one float below it (the snap's
    // bound). The end 0.5 keeps the time under the length's wrap slack, so the progress is time / length.
    if (M(w, 0xac) != args[0] && rng() % 5 == 0) { // (not over the "current is now" draws)
        M(w, 0x18) = 0, Mem(l, 0xd4) = 0, Mem(l, 0xe4) = 0;
        Mem(l, 0xe8) = Mem(l, 0xec) = 0;
        Mem(l, 0xc8) = P(&F(kPath)), w.pathLength = Fl(4.0f);
        M(w, 0x48) = rng() % 2, M(w, 0x4c) = Fl(1.0f), M(w, 0x30) = Fl(0.5f);
        M(w, 0x24) = rng() % 300;
        args[0] = M(w, 0x24) + 1 + rng() % 50, M(w, 0xac) = args[0] - 1;
        const float at = Threshold(0.5f);
        M(w, 0xc0) = Fl((rng() % 2 ? at : std::nextafter(at, 0.0f)) * 4.0f);
    }
}

void Update(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"current is now", "source walking", "source walking, turn", "source not walking",
                                        "before start", "speed blend", "plain speed", "turn in place", "repeats",
                                        "once", "blend", "path length", "no length", "end heading", "walking, rate 0",
                                        "no length, turn -pi at the start tick", "progress at the threshold",
                                        "progress one below the threshold"};
    RunLoco(ctx, test, kUpdate, slots, names, SteerUpdate, [](const LoWorld &l, const uint32_t *args, auto &p) {
        const World &w = l.a.w;
        if (I(M(w, 0xac)) == I(args[0])) return p.Hit(0);
        if (M(w, 0x18)) {
            p.Hit(!l.srcLoco ? 3 : Mem(l, 0xe4) == 1 ? 2 : 1);
        } else if (float(I(args[0]) - I(M(w, 0x24))) >= 0.0f) {
            p.Hit(Mem(l, 0xd4) ? 5 : 6);
            p.Hit(Mem(l, 0xe4) == 1 ? 7 : Repeats(w) ? 8 : 9);
            if (Mem(l, 0xe4) != 1 && !(M(w, 0x4c) & 0x7fffffffu)) p.Hit(14);
            // A once-walk standing still: its progress is time / length, checked against the threshold here.
            if (Mem(l, 0xe4) != 1 && !Repeats(w) && !Mem(l, 0xd4) && Fv(Mem(l, 0xec)) == 0.0f &&
                Fv(M(w, 0x4c)) > 0.0f && PathLength(l) == 4.0f) {
                const float progress = Fv(M(w, 0xc0)) / 4.0f, at = Threshold(Fv(M(w, 0x30)));
                if (progress == at) p.Hit(16);
                if (progress == std::nextafter(at, 0.0f)) p.Hit(17);
            }
        } else {
            p.Hit(4);
        }
        if (M(w, 0x40)) p.Hit(10);
        if (PathLength(l) > 0.0f) {
            p.Hit(11);
        } else {
            p.Hit(12);
            if (Fv(Mem(l, 0xdc)) - Fv(Mem(l, 0xd8)) == -3.1415927f && args[0] == M(w, 0x24)) p.Hit(15);
        }
        if (Mem(l, 0xe4) == 2 || Mem(l, 0xe4) == 3) p.Hit(13);
    }, 40, 1500);
}

// ---- the estimates (slots 36..38) ----
// Steered to each guard (ended, rate 0, no speed, no current tick, endless) and both speeds.
void SteerEstimate(LoWorld &l, uint32_t *, std::mt19937 &rng)
{
    World &w = l.a.w;
    M(w, 0x28) = rng() % 5 ? kNoEnd : rng() % 1000;
    if (rng() % 6 == 0) M(w, 0xac) = kNoTick;
    else if (M(w, 0xac) == kNoTick || rng() % 2) M(w, 0xac) = rng() % 300;
    if (rng() % 8 == 0) M(w, 0x4c) = 0;
    if (rng() % 6 == 0) Mem(l, 0xe8) = Mem(l, 0xec) = 0;
    if (rng() % 3 == 0) Mem(l, 0xd4) = P(&F(kSpeed));
}
void SteerDuration(LoWorld &l, uint32_t *args, std::mt19937 &rng)
{
    SteerEstimate(l, args, rng);
    Mem(l, 0xc8) = P(&F(kPath)); // narrowing: DurationTicks reads its path unchecked; every walk has one
}

// The guards DurationTicks and TicksToTime share, in order: 0 ended, 1 rate 0, 2 no speed, 3 no current, else -1.
int Guard(const LoWorld &l)
{
    const World &w = l.a.w;
    if (M(w, 0x28) != kNoEnd) return 0;
    if (std::fabs(Fv(M(w, 0x4c))) == 0.0f) return 1;
    if (!Mem(l, 0xd4) && Fv(Mem(l, 0xec)) == 0.0f) return 2;
    if (M(w, 0xac) == kNoTick) return 3;
    return -1;
}

void Duration(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"ended", "rate 0", "no speed", "no current", "endless", "turn in place",
                                        "blend forever, solved", "blend forever, not solved", "blend", "plain forever",
                                        "plain", "before start"};
    RunLoco(ctx, test, kDuration, slots, names, SteerDuration, [](const LoWorld &l, const uint32_t *args, auto &p) {
        const World &w = l.a.w;
        const bool forever = args[0] & 0xff;
        const int guard = Guard(l);
        if (guard >= 0) return p.Hit(unsigned(guard));
        if (!forever && M(w, 0x48) == uint32_t(-1)) return p.Hit(4);
        if (I(M(w, 0xac)) < I(M(w, 0x24))) p.Hit(11);
        if (Mem(l, 0xe4) == 1) return p.Hit(5);
        if (Mem(l, 0xd4)) return p.Hit(forever ? (l.solveOk & 0xff ? 6 : 7) : 8);
        p.Hit(forever ? 9 : 10);
    }, 40, 3000);
}

void Estimate(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"end set", "rate 0", "no speed", "no current", "endless", "duration",
                                        "turn with ticks", "turn without ticks"};
    RunLoco(ctx, test, kEstimate, slots, names, SteerDuration, [](const LoWorld &l, const uint32_t *args, auto &p) {
        const World &w = l.a.w;
        if (M(w, 0x28) != kNoEnd) return p.Hit(0);
        if (Fv(M(w, 0x4c)) == 0.0f) return p.Hit(1);
        if (!Mem(l, 0xd4) && Fv(Mem(l, 0xe8)) == 0.0f) return p.Hit(2);
        if (M(w, 0xac) == kNoTick) return p.Hit(3);
        if (!(args[0] & 0xff) && M(w, 0x48) == uint32_t(-1)) return p.Hit(4);
        if (Mem(l, 0xe4) != 1) return p.Hit(5);
        p.Hit(Mem(l, 0xfc) != kNoEnd ? 6 : 7);
    }, 40, 3000);
}

void SteerTime(LoWorld &l, uint32_t *args, std::mt19937 &rng)
{
    SteerEstimate(l, args, rng);
    if (rng() % 3 == 0) args[0] = Fl(Uni(rng, 0.0f, 20.0f));
    if (rng() % 4 == 0) Mem(l, 0xc8) = Pick(rng, {0, P(&F(kAlt))});
}

void TicksTo(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"distance not positive", "ended", "rate 0", "no speed", "no current",
                                        "turn in place", "no path", "nothing left", "solved", "not solved", "plain",
                                        "capped", "before start"};
    RunLoco(ctx, test, kTicksTo, slots, names, SteerTime, [](const LoWorld &l, const uint32_t *args, auto &p) {
        const World &w = l.a.w;
        const float distance = Fv(args[0]);
        if (0.0f >= distance) return p.Hit(0);
        const int guard = Guard(l);
        if (guard >= 0) return p.Hit(unsigned(guard) + 1);
        if (I(M(w, 0xac)) < I(M(w, 0x24))) p.Hit(12);
        if (Mem(l, 0xe4) == 1) return p.Hit(5);
        if (!Mem(l, 0xc8) || !(distance > 0.0f)) return p.Hit(6);
        float left = Fv(M(w, 0x30)) - Fv(M(w, 0x2c));
        left = float(M(w, 0x48)) + left - 1.0f;
        if (0.0f > left) return p.Hit(7);
        const float length = PathLength(l);
        if (length > 0.0f) left *= length;
        if (M(w, 0x48) != uint32_t(-1) && left + 0.01f < distance) p.Hit(11);
        if (Mem(l, 0xd4)) return p.Hit(l.solveOk & 0xff ? 8 : 9);
        p.Hit(10);
    }, 40, 3000);
}

// ---- the end ----
void IsDone(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"done", "repeats", "mode 2", "mode 3", "mode 4", "mode 5", "other mode",
                                        "turn in place", "ends now"};
    RunLoco(ctx, test, kIsDone, slots, names,
            [](LoWorld &l, uint32_t *, std::mt19937 &rng) {
                if (rng() % 3 == 0) M(l.a.w, 0x48) = rng() % 2;
                if (rng() % 4 == 0) Mem(l, 0xf8) = Fl(rng() % 2 ? 0.0f : 0.5f);
                if (rng() % 5 == 0) M(l.a.w, 0x34) = 2, M(l.a.w, 0x28) = kNoEnd; // to the end tick it takes
            },
            [](const LoWorld &l, const uint32_t *, auto &p) {
                const World &w = l.a.w;
                if (M(w, 0x10) == L::kDone) return p.Hit(0);
                if (Repeats(w)) return p.Hit(1);
                const uint32_t mode = M(w, 0x34);
                p.Hit(mode >= 2 && mode <= 5 ? mode : 6);
                if (Mem(l, 0xe4) == 1 && mode >= 3 && mode <= 5) p.Hit(7);
                if (mode == 2 && M(w, 0x28) == kNoEnd && M(w, 0xac) != kNoTick) p.Hit(8);
            }, 40, 1500);
}

void SteerWalk(LoWorld &l, uint32_t *args, std::mt19937 &rng)
{
    World &w = l.a.w;
    if (rng() % 2) M(w, 0x0c) = P(&F(kNode)), w.find = true, w.found = rng() % 4;
    SafeLoco(l, args, rng);
}
// WithLocoAnimation's stages: no node, no handler, no animation, not the walking one, found.
unsigned Stage(const LoWorld &l)
{
    const World &w = l.a.w;
    if (!M(w, 0x0c)) return 0;
    if (!w.find) return 1;
    if (!w.found) return 2;
    return l.animLoco ? 4 : 3;
}

void EndWalk(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"no node", "no handler", "no animation", "not walking", "planned",
                                        "not started", "weightless"};
    RunLoco(ctx, test, kEndWalk, slots, names, SteerWalk, [](const LoWorld &l, const uint32_t *, auto &p) {
        const World &w = l.a.w;
        if (!Started(w)) return p.Hit(5);
        if (0.001f >= Fv(M(w, 0x3c))) return p.Hit(6);
        p.Hit(Stage(l));
    }, 40, 1500);
}

void Cancel(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"no node", "no handler", "no animation", "not walking", "cleared"};
    RunLoco(ctx, test, kCancel, slots, names, SteerWalk,
            [](const LoWorld &l, const uint32_t *, auto &p) { p.Hit(Stage(l)); }, 40, 1500);
}

void SetDisplayNode(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"no old", "old without parent", "old in a node", "old in another node",
                                        "same node", "to none"};
    RunLoco(ctx, test, kSetDisplayNode, slots, names, None(), [](const LoWorld &l, const uint32_t *args, auto &p) {
        if (!args[0]) p.Hit(5);
        if (!Mem(l, 0xd0)) return p.Hit(0);
        p.Hit(1 + l.parent);
        if (Mem(l, 0xd0) == args[0]) p.Hit(4);
    }, 40, 1000);
}

void PathTurn(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"no path", "at the time", "smoothed", "limit NaN", "limit 0"};
    RunLoco(ctx, test, kPathTurn, slots, names, None(), [](const LoWorld &l, const uint32_t *args, auto &p) {
        if (!Mem(l, 0xc8)) return p.Hit(0);
        if (!(args[0] & 0xff)) return p.Hit(1);
        p.Hit(2);
        if (std::isnan(Fv(args[1]))) p.Hit(3);
        if (args[1] == 0) p.Hit(4);
    }, 30, 1000);
}

} // namespace

DIFF_TEST(ChoreoRequestLoco_Construct, 0xa1ff20)
{
    ShapeScope shape(kLocoShape);
    TestAnimConstructor(ctx, "construct");
}
DIFF_TEST(ChoreoRequestLoco_Create, 0xa21150) { TestLocoCreate(ctx, "create"); }
DIFF_TEST(ChoreoRequestLoco_Destruct, 0xa20140) { Destroy(ctx, "destruct", kDestruct, false); }
DIFF_TEST(ChoreoRequestLoco_DeletingDestructor, 0xa202b0) { Destroy(ctx, "deleting", kDeleting, false); }
DIFF_TEST(ChoreoRequestLoco_QueryInterface, 0xa216d0) { Query(ctx, "query", false); }
DIFF_TEST(ChoreoRequestLoco_Read, 0xa214e0) { Read(ctx, "read", false); }
DIFF_TEST(ChoreoRequestLoco_Write, 0xa22010) { Write(ctx, "write", false); }
DIFF_TEST(ChoreoRequestLoco_Update, 0xa20330) { Update(ctx, "update", false); }
DIFF_TEST(ChoreoRequestLoco_Cancel, 0xa21520) { Cancel(ctx, "cancel", false); }
DIFF_TEST(ChoreoRequestLoco_SetMirrored, 0xa221e0) { Plain(ctx, "set mirrored", kSetMirrored, false); }
DIFF_TEST(ChoreoRequestLoco_EndTickEstimate, 0xa20fa0) { Estimate(ctx, "end tick estimate", false); }
DIFF_TEST(ChoreoRequestLoco_TicksToTime, 0xa21750) { TicksTo(ctx, "ticks to time", false); }
DIFF_TEST(ChoreoRequestLoco_DurationTicks, 0xa21b60) { Duration(ctx, "duration ticks", false); }
DIFF_TEST(ChoreoRequestLoco_IsDone, 0xa21220) { IsDone(ctx, "is done", false); }
DIFF_TEST(ChoreoRequestLoco_SetStartHeading, 0xa22260) { Plain(ctx, "set start heading", kSetStartHeading, false); }
DIFF_TEST(ChoreoRequestLoco_SetDurationMs, 0xa222e0) { Plain(ctx, "set duration ms", kSetDurationMs, false); }
DIFF_TEST(ChoreoRequestLoco_SetSpeed, 0xa22320) { Plain(ctx, "set speed", kSetSpeed, false); }
DIFF_TEST(ChoreoRequestLoco_SetSpeedBlend, 0xa22290) { Plain(ctx, "set speed blend", kSetSpeedBlend, false); }
DIFF_TEST(ChoreoRequestLoco_SetStartKey, 0xa220a0) { Plain(ctx, "set start key", kSetStartKey, false); }
DIFF_TEST(ChoreoRequestLoco_SetTurnTicks, 0xa22080) { Plain(ctx, "set turn ticks", kSetTurnTicks, false); }
DIFF_TEST(ChoreoRequestLoco_SetSlotWeight, 0xa221b0) { Plain(ctx, "set slot weight", kSetSlotWeight, false); }
DIFF_TEST(ChoreoRequestLoco_SetObjectCC, 0xa22140) { Plain(ctx, "set object", kSetObjectCC, false); }
DIFF_TEST(ChoreoRequestLoco_SetDisplayNode, 0xa220c0) { SetDisplayNode(ctx, "set display node", false); }
DIFF_TEST(ChoreoRequestLoco_EndWalk, 0xa223b0) { EndWalk(ctx, "end walk", false); }
DIFF_TEST(ChoreoRequestLoco_StartHeading, 0xa22380) { Plain(ctx, "start heading", kStartHeading, false); }
DIFF_TEST(ChoreoRequestLoco_DurationMs, 0xa22640) { Plain(ctx, "duration ms", kDurationMs, false); }
DIFF_TEST(ChoreoRequestLoco_StartKey, 0xa20f80) { Plain(ctx, "start key", kStartKey, false); }
DIFF_TEST(ChoreoRequestLoco_SlotWeight, 0xa21140) { Plain(ctx, "slot weight", kSlotWeight, false); }
DIFF_TEST(ChoreoRequestLoco_PathTurn, 0xa20e40) { PathTurn(ctx, "path turn", false); }

// Every slot of the object's own tables (its primary, the cIGZUnknown's QueryInterface, the cIChoreoRequest face's
// overrides, the cIChoreoRequestLoco face), both sides through their tables. The base's slots are the base's tests'.
DIFF_TEST(ChoreoRequestLoco_Slots, 0xa1ff20)
{
    Destroy(ctx, "slots deleting", kDeleting, true);
    Query(ctx, "slots query", true);
    Read(ctx, "slots read", true);
    Write(ctx, "slots write", true);
    Update(ctx, "slots update", true);
    Cancel(ctx, "slots cancel", true);
    Estimate(ctx, "slots end tick estimate", true);
    TicksTo(ctx, "slots ticks to time", true);
    Duration(ctx, "slots duration ticks", true);
    IsDone(ctx, "slots is done", true);
    SetDisplayNode(ctx, "slots set display node", true);
    EndWalk(ctx, "slots end walk", true);
    PathTurn(ctx, "slots path turn", true);
    for (const Op *op : kPlain) Plain(ctx, op->name, *op, true);
    for (const Op &op : kShared) Plain(ctx, op.name, op, true);
    // cChoreoRequest's slots behind this class's vtordisp thunks (sub ecx,[ecx-4]; sub ecx,0xa4: face +0x178 to the
    // base's +0xd4; the unknown +0x170 to +0xcc): AddRef 0xa2030b and Release 0xa21730, and the face's 0xa22626 (3),
    // 0xa22618 (4), 0xa202d3 (7), 0xa2205a (8), 0xa2203e (9), 0xa22271 (10), 0xa2220f (11), 0xa22129 (12), 0xa22348
    // (15), 0xa22239 (22), 0xa2222b (23), 0xa22175 (24), 0xa22191 (25), 0xa20e02 (28), 0xa214ba (29), 0xa22395 (30),
    // 0xa21200 (31), 0xa2149e (32), 0xa20e10 (33), 0xa20319 (34), 0xa22387 (35), 0xa20f64 (39), 0xa2169f (40),
    // 0xa20f87 (41), 0xa21129 (42), 0xa22667 (44), 0xa214c8 (46), 0xa21675 (47), 0xa214ac (48), 0xa22364 (49),
    // 0xa21683 (51), 0xa21691 (52), 0xa21ff3 (53), 0xa21fe5 (54), 0xa2111b (55), 0xa211e4 (56), 0xa211d6 (57),
    // 0xa202fd (58), 0xa202ef (59), 0xa21490 (61), 0xa20e1e (62), 0xa202e1 (63); ours: our compiler's. 0xa202fd is
    // shared_vf_a202fd, folded across unrelated classes, so it has no entry; the slot is still called here.
    // Folded base bodies behind the same thunks: 0xa22183 (13), 0xa2221d (14), 0xa22356 (16), 0xa221f3 (18), 0xa22247
    // (19), 0xa221c3 (20), 0xa22068 (26), 0xa216ad (43), 0xa22675 (45), 0xa211f2 (50). Own bodies behind adjustor-0
    // thunks, reached by the table calls above: face +0x178 Update 0xa20327, TicksToTime 0xa2173e, DurationTicks 0xa21746.
    InheritedSlots({0, 1, 2, 5, 6, 17, 21, 36, 37, 38, 60}, [&](const Op &op) { Inherited(ctx, op); });
}
