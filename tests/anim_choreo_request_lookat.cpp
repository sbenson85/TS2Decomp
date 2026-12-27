// Differential tests of nGZSceneDBAnim::cChoreoRequestLookAt (lane 261125a): every hooked body direct against the image's,
// and every slot of the object's own tables through both sides' tables. Fixture: tests/anim_choreo_request_lookat_fx.h.
#include "anim_choreo_request_lookat_fx.h"

#include <cmath>

namespace {

using namespace chorql;
using LA = cChoreoRequestLookAtAdapters;

const Op kDestruct{"Destruct", 0xa22870, Code(&LA::Destruct), 'm', -1, 0, aNone, 'v'};
const Op kDeleting{"DeletingDestructor", 0xa22960, Code(&LA::DeletingDestructor), 'm', 0, 1, aFlags, 'p'};
const Op kQuery{"QueryInterface", 0xa22e50, Code(&LA::QueryInterface), 'u', 0, 2, aIid, 'b'};
const Op kRead{"Read", 0xa22cf0, Code(&LA::Read), 'f', 0, 1, aIn, 'b'};
const Op kWrite{"Write", 0xa230c0, Code(&LA::Write), 'f', 1, 1, aOut, 'b'};
const Op kUpdate{"Update", 0xa229e0, Code(&LA::Update), 'f', 2, 1, aNow, 'v'};
const Op kSetLoops{"SetLoopCount", 0xa23260, Code(&LA::SetLoopCount), 'f', 18, 1, aLoops, 'v'};
const Op kSetRate{"SetRate", 0xa232d0, Code(&LA::SetRate), 'f', 19, 1, aFloat, 'v'};
const Op kEstimate{"EndTickEstimate", 0xa22b10, Code(&LA::EndTickEstimate), 'f', 36, 1, aBool, 'd'};
const Op kTicksTo{"TicksToTime", 0xa22ed0, Code(&LA::TicksToTime), 'f', 37, 1, aTime, 'd'};
const Op kDuration{"DurationTicks", 0xa22f90, Code(&LA::DurationTicks), 'f', 38, 1, aBool, 'd'};
const Op kSetName{"SetName", 0xa23230, Code(&LA::SetName), 'l', 0, 1, aName, 'p'};
const Op kSetFlag125{"SetFlag125", 0xa23210, Code(&LA::SetShowBoxes), 'l', 8, 1, aBool, 'v'};
const Op kName{"Name", 0xa22de0, Code(&LA::Name), 'l', 9, 0, aNone, 'p'};
// The slots with no hook (folded with other classes' bodies or under 5 bytes): through the tables only. The
// cIChoreoRequestLookAt setters and getters, the kind, and the cIChoreoRequestAnim face's (cChoreoRequestAnim's bodies).
const Op kShared[] = {
    {"SetLookSpeed", 0, nullptr, 'l', 1, 1, aFloat, 'v'},
    {"SetReturnSpeed", 0, nullptr, 'l', 2, 1, aFloat, 'v'},
    {"SetWord114", 0, nullptr, 'l', 3, 1, aWord, 'v'},
    {"SetFlag118", 0, nullptr, 'l', 4, 1, aBool, 'v'},
    {"SetLookState", 0, nullptr, 'l', 5, 1, aWord, 'v'},
    {"SetWord120", 0, nullptr, 'l', 6, 1, aWord, 'v'},
    {"SetFlag124", 0, nullptr, 'l', 7, 1, aBool, 'v'},
    {"LookSpeed", 0, nullptr, 'l', 10, 0, aNone, 'f'},
    {"ReturnSpeed", 0, nullptr, 'l', 11, 0, aNone, 'f'},
    {"Word114", 0, nullptr, 'l', 12, 0, aNone, 'd'},
    {"Flag118", 0, nullptr, 'l', 13, 0, aNone, 'b'},
    {"LookState", 0, nullptr, 'l', 14, 0, aNone, 'd'},
    {"Word120", 0, nullptr, 'l', 15, 0, aNone, 'd'},
    {"Flag124", 0, nullptr, 'l', 16, 0, aNone, 'b'},
    {"Flag125", 0, nullptr, 'l', 17, 0, aNone, 'b'},
    {"Kind", 0, nullptr, 'f', 27, 0, aNone, 'd'},
    // cChoreoRequest's bodies behind the face's vtordisp thunks 0xa23155, 0xa22dc8, 0xa22c8f (ours: our compiler's)
    {"SetNode", 0, nullptr, 'f', 5, 1, aNode, 'v'},
    // cChoreoRequest::SetAttachment (0x9d7110) behind the face's vtordisp thunk 0xa23270 (ours: our compiler's)
    {"SetTransform54", 0, nullptr, 'f', 21, 2, aTransformObj, 'v'},
    {"Cancel", 0, nullptr, 'f', 6, 0, aNone, 'v'},
    {"IsDone", 0, nullptr, 'f', 60, 0, aNone, 'b'},
    {"SetWordE0", 0, nullptr, 'a', 2, 1, aWord, 'v'},
    {"SetHoldTime", 0, nullptr, 'a', 3, 1, aBool, 'v'},
    {"SetPhase", 0, nullptr, 'a', 4, 1, aFloat, 'v'},
    {"TargetCount", 0, nullptr, 'a', 7, 0, aNone, 'd'},
    {"WordE0", 0, nullptr, 'a', 8, 0, aNone, 'd'},
    {"HoldTime", 0, nullptr, 'a', 9, 0, aNone, 'b'},
    {"Phase", 0, nullptr, 'a', 10, 0, aNone, 'f'},
};
const Op kAdd{"AddTarget", 0, nullptr, 'a', 0, 2, aTarget, 'v'};
const Op kIndexed[] = {
    {"RemoveTarget", 0, nullptr, 'a', 1, 1, aIndex, 'v'},
    {"Target", 0, nullptr, 'a', 5, 1, aIndex, 'p'},
    {"TargetTransform", 0, nullptr, 'a', 6, 1, aIndex, 'p'},
};

int32_t I(uint32_t w) { return int32_t(w); }
float Fv(uint32_t w) { return AsFloat(w); }
float Length(const AWorld &a) { return M(a.w, 0x1c) ? Fv(a.w.animLength) : 0.0f; }
bool Started(const World &w) { return M(w, 0xb0) & 0xff; }
auto None() { return [](LWorld &, uint32_t *, std::mt19937 &) {}; }

void Plain(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"called"};
    RunLook(ctx, test, op, slots, names, None(), [](const LWorld &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}

// An inherited cChoreoRequest slot through both sides' tables, under the base's narrowing for the slots that sync
// (SyncSafe, as its own tests run SetState and UpdateEvents) and, with no length to wrap into, the animation time 0.
void Inherited(difftest::Context &ctx, const Op &op)
{
    static const char *const names[] = {"called"};
    RunLook(ctx, op.name, op, true, names, [](LWorld &l, uint32_t *, std::mt19937 &rng) {
        World &w = l.a.w;
        SyncSafe(w, rng);
        if (CanSync(w) && !(Length(l.a) > 0.0f)) M(w, 0xc0) = 0;
    }, [](const LWorld &, const uint32_t *, auto &p) { p.Hit(0); }, 40, 300);
}

// ---- the lifetime ----
void Destroy(difftest::Context &ctx, const char *test, const Op &op, bool slots)
{
    static const char *const names[] = {"name inline", "name in a block", "targets", "deleting", "kept"};
    static const char *const kept[] = {"name inline", "name in a block", "targets"};
    auto classify = [](const LWorld &l, const uint32_t *, auto &p) {
        p.Hit(l.heap ? 1 : 0);
        if (l.a.count) p.Hit(2);
    };
    auto deleting = [&classify](const LWorld &l, const uint32_t *args, auto &p) {
        classify(l, args, p);
        p.Hit(args[0] & 1 ? 3 : 4);
    };
    if (op.args == aFlags) RunLook(ctx, test, op, slots, names, None(), deleting, 40, 600);
    else RunLook(ctx, test, op, slots, kept, None(), classify, 40, 600);
}

void Query(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"null out", "iid 1", "request iid", "anim iid", "look-at iid", "other"};
    RunLook(ctx, test, kQuery, slots, names, None(), [](const LWorld &, const uint32_t *a, auto &p) {
        p.Hit(!a[1]               ? 0
              : a[0] == 1         ? 1
              : a[0] == kIid      ? 2
              : a[0] == kIidAnim  ? 3
              : a[0] == kIidLook  ? 4
                                  : 5);
    });
}

// ---- the stream ----
// The version (the stream's second word) picks the fields: 2 also a point, 4 on keep looking, 5 on the speed back.
// Narrowing: the fake stream's Gets always write their word (the image's scratch word for the counts is not set first, so
// a Get that writes nothing leaves a word the original does not determine).
void Read(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"version 0", "version 1", "version 2", "version 3", "version 4", "version 5",
                                        "later", "name read", "name not read", "name in a block"};
    RunLook(ctx, test, kRead, slots, names,
            [](LWorld &l, uint32_t *, std::mt19937 &rng) { l.a.w.script[1] = Pick(rng, {0, 1, 2, 3, 4, 5, 6, rng()}); },
            [](const LWorld &l, const uint32_t *, auto &p) {
                const uint32_t v = l.a.w.script[1];
                p.Hit(v < 6 ? v : 6);
                p.Hit(l.readOk ? 7 : 8);
                if (l.readOk && std::strlen(kNames[l.readName]) > 15) p.Hit(9);
            });
}

void Write(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"name inline", "name in a block", "empty name", "keep looking"};
    RunLook(ctx, test, kWrite, slots, names, None(), [](const LWorld &l, const uint32_t *, auto &p) {
        p.Hit(l.heap ? 1 : 0);
        if (!*kNames[l.name]) p.Hit(2);
        if (l.flag118 & 0xff) p.Hit(3);
    });
}

// ---- Update ----
// The base's update after the weight; its narrowing (SyncSafe), and with no length to wrap into (this request answers
// no loco view, so the length is the clip's only) the animation time 0 (ORIGINAL-BUG in the base's Update).
void SteerUpdate(LWorld &l, uint32_t *args, std::mt19937 &rng)
{
    World &w = l.a.w;
    switch (rng() % 6) {
    case 0: if (M(w, 0xac) != kNoTick) args[0] = M(w, 0xac); break;
    case 1: if (M(w, 0x24) != kNoTick) args[0] = M(w, 0x24); break;
    case 2: M(w, 0x40) = 0; break;
    case 3: M(w, 0xac) = kNoTick; break;
    }
    SyncSafe(w, rng);
    if (CanSync(w)) {
        if (args[0] >= 400) args[0] = rng() % 400; // the base's narrowing: the queue's ticks
        if (!(Length(l.a) > 0.0f)) M(w, 0xc0) = 0;
    }
}

void Update(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"current is now", "blend", "no blend", "now at start", "before start",
                                        "no current"};
    RunLook(ctx, test, kUpdate, slots, names, SteerUpdate, [](const LWorld &l, const uint32_t *args, auto &p) {
        const World &w = l.a.w;
        if (M(w, 0xac) == kNoTick) p.Hit(5);
        if (I(M(w, 0xac)) == I(args[0])) return p.Hit(0);
        p.Hit(M(w, 0x40) ? 1 : 2);
        if (M(w, 0x24) == args[0]) p.Hit(3);
        if (I(args[0]) - I(M(w, 0x24)) < 0) p.Hit(4);
    }, 40, 1500);
}

// ---- the estimates (slots 36..38): what the look-at animation's weight says is left ----
// Steered to each guard (ended, no current tick, not started, no node, each owner) and the rounding's edges (the weight
// at .5 either side, negative, NaN, past the int range).
void SteerLook(LWorld &l, uint32_t *, std::mt19937 &rng)
{
    World &w = l.a.w;
    M(w, 0x28) = rng() % 5 ? kNoEnd : rng() % 1000;
    if (rng() % 6 == 0) M(w, 0xac) = kNoTick;
    else if (M(w, 0xac) == kNoTick || rng() % 2) M(w, 0xac) = rng() % 300;
    M(w, 0xb0) = (M(w, 0xb0) & ~0xffu) | (rng() % 5 ? 1 : 0);
    M(w, 0x0c) = rng() % 6 ? P(&F(kNode)) : 0;
    if (rng() % 2) l.owner = 3;
    if (rng() % 5 == 0) l.weight = Pick(rng, {Fl(3e9f), Fl(2147483648.0f), Fl(std::nextafter(2147483648.0f, 0.0f)), kNaN});
}
void SteerTime(LWorld &l, uint32_t *args, std::mt19937 &rng)
{
    SteerLook(l, args, rng);
    if (rng() % 3) return;
    // the time exactly what is left (the weight rounded), or the left at .5
    const float left = float(int32_t(Fv(l.weight) + 0.5f));
    if (rng() % 2 && left > 0.0f && left < 1e6f) args[0] = Fl(left);
    else l.weight = Fl(float(rng() % 20) + 0.5f), args[0] = Fl(float(rng() % 25) + (rng() % 2 ? 0.5f : 0.0f));
}

// DurationTicks as the classifier sees it: the path, then the result.
int OwnPath(const LWorld &l)
{
    const World &w = l.a.w;
    if (M(w, 0x28) != kNoEnd) return 0;
    if (M(w, 0xac) == kNoTick) return 1;
    if (!Started(w)) return 2;
    if (!M(w, 0x0c)) return 3;
    return 4 + int(l.owner); // 4 no owner, 5 another target, 6 null target, 7 this face, 8 the request face, 9 unknown
}
void HitWeight(const LWorld &l, auto &p, unsigned base)
{
    const float x = Fv(l.weight);
    if (std::isnan(x)) return p.Hit(base);
    if (x + 0.5f >= 2147483648.0f) return p.Hit(base + 1);
    if (x < 0.0f) p.Hit(base + 2);
    if (x + 0.5f == std::floor(x + 0.5f)) p.Hit(base + 3);
}

void Duration(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"ended", "no current", "not started", "no node", "no owner", "another target",
                                        "null target", "this face", "the request face", "the unknown", "weight NaN",
                                        "weight past int", "weight negative", "weight at .5", "forever"};
    RunLook(ctx, test, kDuration, slots, names, SteerLook, [](const LWorld &l, const uint32_t *args, auto &p) {
        if (args[0] & 0xff) p.Hit(14);
        const int path = OwnPath(l);
        p.Hit(unsigned(path));
        if (path == 7) HitWeight(l, p, 10);
    }, 40, 2000);
}

void Estimate(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"end tick set", "no current", "not started", "no node", "no owner",
                                        "another face", "this face", "weight NaN", "weight past int", "weight negative",
                                        "weight at .5"};
    RunLook(ctx, test, kEstimate, slots, names, SteerLook, [](const LWorld &l, const uint32_t *, auto &p) {
        const int path = OwnPath(l);
        p.Hit(path < 4 ? unsigned(path) : path == 4 ? 4u : path == 7 ? 6u : 5u);
        if (path == 7) HitWeight(l, p, 7);
    }, 40, 2000);
}

void TicksTo(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"time not positive", "ended", "no current", "not started", "nothing left",
                                        "time below left", "left below time", "time is left", "rounds at .5",
                                        "weight NaN"};
    RunLook(ctx, test, kTicksTo, slots, names, SteerTime, [](const LWorld &l, const uint32_t *args, auto &p) {
        const float time = Fv(args[0]);
        if (0.0f >= time) return p.Hit(0);
        const int path = OwnPath(l);
        if (path < 3) return p.Hit(unsigned(path) + 1);
        if (path != 7) return p.Hit(4);
        if (std::isnan(Fv(l.weight))) p.Hit(9);
        const float left = float(int32_t(Fv(l.weight) + 0.5f));
        p.Hit(time < left ? 5 : time == left ? 7 : 6);
        const float t = time < left ? time : left;
        if (t + 0.5f == std::floor(t + 0.5f)) p.Hit(8);
    }, 40, 3000);
}

// ---- the name ----
unsigned NameIndex(uint32_t arg)
{
    for (unsigned i = 0; i < kNameCount; ++i)
        if (arg == P(kNames[i])) return i;
    return kNameCount; // null
}

void SetName(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"null", "empty", "inline to inline", "to 15", "to 16", "grows the block",
                                        "fits the block", "from a block", "shrinks"};
    RunLook(ctx, test, kSetName, slots, names, None(), [](const LWorld &l, const uint32_t *args, auto &p) {
        const unsigned i = NameIndex(args[0]);
        if (i == kNameCount) return p.Hit(0);
        const size_t length = std::strlen(kNames[i]), was = std::strlen(kNames[l.name]);
        if (!length) p.Hit(1);
        if (length == 15) p.Hit(3);
        if (length == 16) p.Hit(4);
        if (l.heap) {
            p.Hit(7);
            const size_t cap = (was < 16 ? 16 : was) + l.extra;
            p.Hit(length > cap ? 5 : 6);
        } else if (length < 16) {
            p.Hit(2);
        }
        if (length < was) p.Hit(8);
    }, 40, 1500);
}

void Name(difftest::Context &ctx, const char *test, bool slots)
{
    static const char *const names[] = {"inline", "in a block", "empty"};
    RunLook(ctx, test, kName, slots, names, None(), [](const LWorld &l, const uint32_t *, auto &p) {
        p.Hit(l.heap ? 1 : 0);
        if (!*kNames[l.name]) p.Hit(2);
    }, 40, 300);
}

// ---- the inherited cIChoreoRequestAnim face (cChoreoRequestAnim's bodies) ----
// The index below the count (as chorqa's tests: the getters are not bounds-checked; every caller keeps below the count).
void SomeIndex(LWorld &l, uint32_t *args, std::mt19937 &rng)
{
    AWorld &a = l.a;
    if (!a.count) a.count = 1 + rng() % (kMaxTargets - 1), a.cap = a.count, a.tfCap = a.count + rng() % 2;
    args[0] = rng() % a.count;
}
void Indexed(difftest::Context &ctx, const char *test, const Op &op)
{
    static const char *const names[] = {"first", "later"};
    RunLook(ctx, test, op, true, names, SomeIndex,
            [](const LWorld &, const uint32_t *args, auto &p) { p.Hit(args[0] ? 1 : 0); }, 20, 300);
}
void Add(difftest::Context &ctx, const char *test)
{
    static const char *const names[] = {"null object", "object", "grows", "fits"};
    RunLook(ctx, test, kAdd, true, names, None(), [](const LWorld &l, const uint32_t *args, auto &p) {
        p.Hit(args[0] ? 1 : 0);
        p.Hit(l.a.count == l.a.cap || l.a.count == l.a.tfCap ? 2 : 3);
    }, 20, 300);
}

} // namespace

DIFF_TEST(ChoreoRequestLookAt_Construct, 0xa22690)
{
    ShapeScope shape(kLookAtShape);
    TestAnimConstructor(ctx, "construct");
}
DIFF_TEST(ChoreoRequestLookAt_Create, 0xa22bd0) { TestLookCreate(ctx, "create"); }
DIFF_TEST(ChoreoRequestLookAt_Destruct, 0xa22870) { Destroy(ctx, "destruct", kDestruct, false); }
DIFF_TEST(ChoreoRequestLookAt_DeletingDestructor, 0xa22960) { Destroy(ctx, "deleting", kDeleting, false); }
DIFF_TEST(ChoreoRequestLookAt_QueryInterface, 0xa22e50) { Query(ctx, "query", false); }
DIFF_TEST(ChoreoRequestLookAt_Read, 0xa22cf0) { Read(ctx, "read", false); }
DIFF_TEST(ChoreoRequestLookAt_Write, 0xa230c0) { Write(ctx, "write", false); }
DIFF_TEST(ChoreoRequestLookAt_Update, 0xa229e0) { Update(ctx, "update", false); }
DIFF_TEST(ChoreoRequestLookAt_SetLoopCount, 0xa23260) { Plain(ctx, "set loop count", kSetLoops, false); }
DIFF_TEST(ChoreoRequestLookAt_SetRate, 0xa232d0) { Plain(ctx, "set rate", kSetRate, false); }
DIFF_TEST(ChoreoRequestLookAt_EndTickEstimate, 0xa22b10) { Estimate(ctx, "end tick estimate", false); }
DIFF_TEST(ChoreoRequestLookAt_TicksToTime, 0xa22ed0) { TicksTo(ctx, "ticks to time", false); }
DIFF_TEST(ChoreoRequestLookAt_DurationTicks, 0xa22f90) { Duration(ctx, "duration ticks", false); }
DIFF_TEST(ChoreoRequestLookAt_SetName, 0xa23230) { SetName(ctx, "set name", false); }
DIFF_TEST(ChoreoRequestLookAt_SetFlag125, 0xa23210) { Plain(ctx, "set flag 125", kSetFlag125, false); }
DIFF_TEST(ChoreoRequestLookAt_Name, 0xa22de0) { Name(ctx, "name", false); }

// Every slot of the object's own tables (its primary, the cIGZUnknown's QueryInterface, the cIChoreoRequest face's
// overrides, the cIChoreoRequestAnim and cIChoreoRequestLookAt faces), both sides through their tables. The base's slots
// are the base's tests'.
DIFF_TEST(ChoreoRequestLookAt_Slots, 0xa22690)
{
    Destroy(ctx, "slots deleting", kDeleting, true);
    Query(ctx, "slots query", true);
    Read(ctx, "slots read", true);
    Write(ctx, "slots write", true);
    Update(ctx, "slots update", true);
    Plain(ctx, "slots set loop count", kSetLoops, true);
    Plain(ctx, "slots set rate", kSetRate, true);
    Estimate(ctx, "slots end tick estimate", true);
    TicksTo(ctx, "slots ticks to time", true);
    Duration(ctx, "slots duration ticks", true);
    SetName(ctx, "slots set name", true);
    Plain(ctx, "slots set flag 125", kSetFlag125, true);
    Name(ctx, "slots name", true);
    Add(ctx, "slots add target");
    for (const Op &op : kIndexed) Indexed(ctx, op.name, op);
    for (const Op &op : kShared) Plain(ctx, op.name, op, true);
    // cChoreoRequest's slots behind this class's vtordisp thunks (sub ecx,[ecx-4]; sub ecx,0x60: face +0x134 to the
    // base's +0xd4; the unknown +0x12c to +0xcc): AddRef 0xa229ba and Release 0xa22ead, and the face's 0xa2335d (3),
    // 0xa23352 (4), 0xa22983 (7), 0xa2316b (8), 0xa2314a (9), 0xa232fa (10), 0xa2327b (11), 0xa23181 (12), 0xa23310
    // (15), 0xa2321a (17), 0xa232b5 (22), 0xa232aa (23), 0xa2318c (24), 0xa231a2 (25), 0xa22ac4 (28), 0xa22cbb (29),
    // 0xa2333c (30), 0xa22c84 (31), 0xa22ca5 (32), 0xa22ada (33), 0xa229c5 (34), 0xa23331 (35), 0xa22af0 (39),
    // 0xa22e2b (40), 0xa22afb (41), 0xa22bb9 (42), 0xa23368 (44), 0xa22cc6 (46), 0xa22de9 (47), 0xa22cb0 (48),
    // 0xa23326 (49), 0xa22dff (51), 0xa22e0a (52), 0xa230ad (53), 0xa230a2 (54), 0xa22bae (55), 0xa22c61 (56),
    // 0xa22c56 (57), 0xa229a4 (58), 0xa22999 (59), 0xa22c9a (61), 0xa22ae5 (62), 0xa2298e (63); ours: our compiler's.
    // Folded base bodies behind the same thunks: 0xa23197 (13), 0xa2331b (16), 0xa231b8 (20), 0xa23176 (26), 0xa22e36
    // (43), 0xa23373 (45), 0xa22c6c (50). Own bodies behind adjustor-0 thunks, reached by the table calls above: face
    // +0x134 Read 0xa22ce4, Update 0xa229d0, EndTickEstimate 0xa22b06, TicksToTime 0xa22eb8, DurationTicks 0xa22ec0.
    // cChoreoRequestAnim's bodies behind the +0x140 face (sub ecx,[ecx-4]; sub ecx,0x3c), reached by RunLook's face ops:
    // 0xa229af (0), 0xa23097 (1), 0xa23160 (2), 0xa231ad (3), 0xa23305 (4), 0xa22e20 (5), 0xa22e15 (6), 0xa22df4 (7),
    // 0xa22acf (8), 0xa22bc4 (9), 0xa23347 (10).
    InheritedSlots({0, 1, 2, 5, 6, 18, 19, 21, 36, 37, 38, 60}, [&](const Op &op) { Inherited(ctx, op); });
}
