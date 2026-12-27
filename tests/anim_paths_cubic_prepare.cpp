// Differential test of cPathStrategyCubic's Prepare (0x9f4400 behind the thunk 0x9f43ea; lane 261119i, row AN-4f).
// Fixture: tests/anim_paths_fixture.h. Prepare is called through this file's copy of the face vtable 0xe646cc (the
// image's thunk on the original side, ours behind the same adjustment on ours), this = the face at +0x24, its slot 5
// (the self call through the vbtable) this file's wrapper on both sides.
//   - fake 0 is a scripted cIPath: slot 8 the waypoint at an index (fakes 1-4, by a drawn table; the 401st call
//     throws, cutting the 2^31 loops), 9 the positions by index (the fixture's PathPosition), 16 the counts (the first
//     call's and the later calls'), 24 prepared (junk above the low byte);
//   - fakes 1-4 are the path's waypoints (slots 3 the time, logged as float bits, 5 the item, 6 remove an item, 8 the
//     position in call order, 10 the time on the x87, 15 the item count); fake 5 the waypoint the framework hands out,
//     or fakes 5 and 10 in turn (their cIGZUnknown fake 9), so the order of the position reads on the points shows;
//     in some cases the path's slot 9 swaps their vtable words to second tables whose slot 1 logs apart (the inner
//     waypoint's vtable is read before the path is asked); fakes 6 and 7 the data (its cIPathDataCubic and cIPathData
//     faces);
//   - fake 11 is the director's framework (GZCOM stood in): its GetClassObject counts the
//     requests, throws (an int or bad_alloc) at a chosen one, and hands out the fakes or our real cWayPoint and
//     cPathDataCubic (the pools' elements in this file's buffers);
//   - the wrapper of slot 5 logs each call (its `this` as an offset in the object: the vbtable's word 2 is moved in
//     some cases, a second face table there) and answers our Position (real data) or a script per segment: absolute
//     positions or the last accepted one plus a delta at the 0.005 edge, then small steps so the sampling ends;
//   - every case draws a throw at a fake call, a failure at an operator new, the counts and positions (signed zeros,
//     denormals, infinities, NaNs, the 0.03 / 0.005 / 0.01 edges), and changes between calls.
#include "anim_paths_fixture.h"
#include "rz/StaticGetters.h"
#include "sg/cPathStrategyCubic.h"

#include <cmath>

namespace {

using namespace ptfx;
using namespace nGZSceneDBAnim;

using PrepareFn = void(__fastcall *)(void *, void *, void *);
constexpr uint32_t kVbt = 0xe646f0, kFaceVt = 0xe646cc;
constexpr uint32_t kWayPointClass = 0xdc1d30cb, kDataClass = 0x5c38d2d4;
constexpr unsigned kPath = 0, kMember = 5, kCubic = 6, kData = 7, kOld = 8, kMemberUnknown = 9, kMember2 = 10;
constexpr unsigned kWpElements = 64, kDataElements = 24;

alignas(16) uint8_t gWpPool[kWpElements][cWayPoint::kSize];
alignas(16) uint8_t gDataPool[kDataElements][cPathDataCubic::kSize];

struct PrepareScope : PathScope {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandFramework};
    // The log grows past the fixture's reservation (5000 self calls): a reallocation inside a side is a delete there.
    PrepareScope() { svcfx::gEv.reserve(1 << 19); }
};

// Ours: the hook rows' adapters, behind the vtordisp adjustment the image's thunks make.
using A = cPathStrategyCubicAdapters;
void __fastcall OurPrepare(void *s, void *, void *path) { A::Prepare(blfx::Adjust(s), nullptr, path); }

// ---- the case's state (reset for each side) ----
struct Script {
    bool absolute;
    uint32_t w[3];
};
struct State {
    int32_t first = 0, second = 0; // the path's counts (slot 16: the first call, the later ones)
    unsigned countCalls = 0, atCalls = 0;
    uint8_t pick[16] = {};
    bool timeEcho = false, keep = false, realWayPoints = false, realData = false, realPosition = false;
    unsigned requests = 0, failRequest = 0;
    bool failBad = false, failFired = false;
    uint32_t answer = 1;
    // the fake waypoints handed out: two of them in turn; their vtable words swapped at each path slot 9 call
    bool twoMembers = false, swapVt = false;
    unsigned handed = 0, swaps = 0;
    // the self call's script
    float *last = nullptr;
    unsigned selfCalls = 0, segments = 0, segmentCalls = 0, k = 0;
    Script script[8] = {};
    uint32_t start[8][3] = {};
    uint32_t tail[3] = {};
    // the shadow (paths only)
    float arc = 0, mark = 0, t = 0, dt0 = 0;
    unsigned halvings = 0, halved = 0, accepted = 0, marks = 0, pastOne = 0, zeroSteps = 0, removes = 0, appends = 0;
    // changes between calls
    unsigned mutRate = 0;
};
State gS;
std::mt19937 gMut;
uint8_t *gObjAt = nullptr; // the case's object

float F(uint32_t w) { return Float(w); }

// A position word: mostly k * 0.01 (k in -2..2, zeros of either sign), else an edge.
uint32_t PosBits(std::mt19937 &rng, unsigned edge = 8)
{
    if (rng() % edge) {
        const int k = int(rng() % 5) - 2;
        return k ? Bits(float(k) * 0.01f) : Sign(rng);
    }
    switch (rng() % 8) {
    case 0: return NaNBits(rng);
    case 1: return Sign(rng) | 0x7f800000u;
    case 2: return Sign(rng) | (1 + rng() % 0x7fffffu);
    case 3: return Sign(rng) | Bits(1e10f);
    case 4: return Bits(0.005f) + rng() % 3 - 1;
    case 5: return Bits(0.03f) + rng() % 3 - 1;
    case 6: return Bits(0.01f) + rng() % 3 - 1;
    default: return Sign(rng);
    }
}
double TimeDraw(std::mt19937 &rng)
{
    switch (rng() % 6) {
    case 0: return double(F(NaNBits(rng)));
    case 1: return double(F(DrawBits(rng, 2)));
    case 2: return double(F(PosBits(rng, 3))) * (1.0 + 0x1p-40); // a double no float holds (slot 10 returns st0)
    default: return double(F(PosBits(rng, 3)));
    }
}

void Mutate()
{
    if (!gS.mutRate || gMut() % gS.mutRate) return;
    Ev(evMutate);
    switch (gMut() % 7) {
    case 0: gPathPos[gMut() % 64][gMut() % 3] = PosBits(gMut); break;
    case 1: gPosSeq[gMut() % 64][gMut() % 3] = PosBits(gMut); break;
    case 2: gS.second = int32_t(gMut() % 4); break;
    case 3: gFakes[1 + gMut() % 4].word[0] = gMut() % 3; break;
    case 4: gTimeOf[1 + gMut() % 4] = TimeDraw(gMut); break;
    case 5: gS.pick[gMut() % 16] = uint8_t(gMut() % 4); break;
    default: gPosAway = !gPosAway, gAway = !gAway; break;
    }
}

// ---- the path (fake 0) ----
uint32_t PathWayPoint(Fake *, unsigned, const uint32_t *a)
{
    if (++gS.atCalls > 400) Ev(evThrow), throw 7;
    return P(&gFakes[1 + gS.pick[a[0] % 16]]);
}
uint32_t PathCounts(Fake *, unsigned, const uint32_t *) { return uint32_t(++gS.countCalls == 1 ? gS.first : gS.second); }

// The fake waypoints' second tables: their own slots, slot 1 a set-position that logs apart. With swapVt the path's
// slot 9 moves each handed-out fake's vtable word to the other table, so a slot 1 call through a vtable read before the
// path is asked is told from one read after.
void *gAltVt[2][kFakeSlots];
uint32_t __fastcall AltSetPosition(Fake *self, void *, const uint32_t *p)
{
    Ev(evStub), Ev(0x5e71), Ev(self->id), Ev(p[0]), Ev(p[1]), Ev(p[2]);
    return 0;
}
uint32_t *__fastcall PathPositionSwap(Fake *self, void *, uint32_t *out, int32_t index)
{
    uint32_t *const r = PathPosition(self, nullptr, out, index);
    if (gS.swapVt) {
        ++gS.swaps;
        for (unsigned i = 0; i < 2; ++i) {
            Fake &m = gFakes[i ? kMember2 : kMember];
            m.vt = m.vt == m.table ? gAltVt[i] : m.table;
        }
    }
    return r;
}

// ---- the path's waypoints (fakes 1-4) ----
uint32_t WpSetTime(Fake *self, unsigned, const uint32_t *a)
{
    if (gS.timeEcho) gTimeOf[self - gFakes] = double(F(a[0]));
    return 0;
}
bool InData(const void *p) { return p >= gDataPool && p < gDataPool + kDataElements; }
void *UnknownOf(void *p)
{
    uint8_t *const b = static_cast<uint8_t *>(p) + 4;
    return b + (*reinterpret_cast<const int32_t *const *>(b))[1];
}
// The item: a real data's records and pairs logged; kept (AddRef'd through its cIGZUnknown) when the case says so.
uint32_t WpAddItem(Fake *, unsigned, const uint32_t *a)
{
    void *const item = Ptr(a[0]);
    if (item && InData(item)) {
        const uint8_t *const data = static_cast<const uint8_t *>(item) - 0x5c;
        for (uint32_t i = 0x20; i < 0x50; i += 4) Ev(Word(data + i));
        const uint32_t first = Word(data + 0x14), end = Word(data + 0x18);
        Ev(Rec(first)), Ev((end - first) / 8);
        if (first && end > first && end - first < 0x4000)
            for (uint32_t p = first; p < end; p += 4) Ev(Word(Ptr(p)));
    }
    if (item && gS.keep) Slot(UnknownOf(item), 1);
    return 0;
}
uint32_t WpRemove(Fake *self, unsigned, const uint32_t *)
{
    ++gS.removes;
    const int32_t c = int32_t(self->word[0]);
    self->word[0] = uint32_t(c < 0 ? 0 : c - 1);
    return 0;
}
uint32_t WpItems(Fake *self, unsigned, const uint32_t *) { return self->word[0]; }

// ---- the data fakes ----
void __fastcall CubicSetControl(Fake *self, void *, int32_t axis, const uint32_t *record)
{
    const uint32_t a[] = {uint32_t(axis), P(record)};
    Dispatch(self, 0, a, 2);
    for (unsigned j = 0; j < 4; ++j) Ev(record[j]);
}
uint32_t DataAppend(Fake *, unsigned, const uint32_t *)
{
    ++gS.appends;
    return 0;
}

// ---- the framework (fake 11) ----
uint32_t Framework(Fake *, unsigned, const uint32_t *a)
{
    if (++gS.requests == gS.failRequest) {
        gS.failFired = true;
        Ev(evThrow);
        if (gS.failBad) throw std::bad_alloc();
        throw 7;
    }
    void **const out = static_cast<void **>(Ptr(a[2]));
    const bool wayPoint = a[0] == kWayPointClass;
    if (wayPoint ? gS.realWayPoints : gS.realData) {
        void *const unknown = wayPoint ? cWayPoint::Create() : cPathDataCubic::Create();
        Slot(unknown, 0, a[1], out);
    } else if (wayPoint) {
        ++gFakes[kMemberUnknown].refs;
        *out = &gFakes[gS.twoMembers && gS.handed++ % 2 ? kMember2 : kMember];
    } else {
        ++gFakes[kCubic].refs;
        *out = &gFakes[kCubic];
    }
    return gS.answer;
}

// ---- the self call (slot 5): logged; our Position, or the script ----
void ShadowSample(const float *out)
{
    const float *const last = gS.last;
    double s = 0;
    for (unsigned j = 0; j < 3; ++j) {
        const double d = double(out[j]) - double(last[j]);
        s += d * d;
    }
    const float d = float(std::sqrt(s));
    if (d >= 0.005f) {
        ++gS.halved, ++gS.halvings;
        return;
    }
    ++gS.accepted;
}
void ShadowAccepted(float d, float tn)
{
    const float dt = std::ldexp(gS.dt0, -int(gS.halvings));
    const float e = d + gS.arc;
    for (unsigned guard = 0; e >= gS.mark && guard < 100000; ++guard) {
        const float along = ((gS.mark - gS.arc) / d) * dt + gS.t;
        if (1.0f > along) ++gS.marks;
        else ++gS.pastOne;
        gS.mark += 0.01f;
    }
    gS.arc = e, gS.t = tn, gS.halvings = 0;
}
uint32_t __fastcall SelfPosition(void *s, void *, void *item, uint32_t t, float *out)
{
    // `s` as its offset in the object: the face the vbtable's word 2 leads to (moved in some cases).
    Ev(evStub), Ev(5), Ev(uint32_t(static_cast<uint8_t *>(s) - gObjAt)), Ev(Rec(P(item))), Ev(t);
    LogOut(out);
    if (++gS.selfCalls > 5000) Ev(evThrow), throw 7;
    if (++gCalls == gThrowAt) Ev(evThrow), throw 7;
    if (!gS.last) gS.last = out;
    const bool start = out == gS.last;
    if (start) {
        if (gS.segments && !gS.segmentCalls) ++gS.zeroSteps;
        ++gS.segments, gS.segmentCalls = 0;
        gS.arc = 0, gS.mark = 0.01f, gS.t = 0, gS.halvings = 0;
    }
    if (gS.realPosition) A::Position(blfx::Adjust(s), nullptr, item, F(t), out);
    else if (start) {
        for (unsigned j = 0; j < 3; ++j) out[j] = F(gS.start[gS.segments % 8][j]);
    } else {
        const unsigned c = gS.segmentCalls;
        const Script *const e = c < gS.k ? &gS.script[(c + gS.segments) % 8] : nullptr;
        for (unsigned j = 0; j < 3; ++j)
            out[j] = e && e->absolute ? F(e->w[j]) : gS.last[j] + F(e ? e->w[j] : gS.tail[j]);
    }
    if (!start) {
        if (!gS.segmentCalls) gS.dt0 = F(t);
        ++gS.segmentCalls;
        const unsigned before = gS.halved;
        ShadowSample(out);
        if (gS.halved == before) {
            double sum = 0;
            for (unsigned j = 0; j < 3; ++j) sum += (double(out[j]) - gS.last[j]) * (double(out[j]) - gS.last[j]);
            ShadowAccepted(float(std::sqrt(sum)), F(t));
        }
    }
    if (gMutate) gMutate();
    return 0x5a5a0000u | gS.selfCalls;
}

// ---- the pools: this file's buffers, filler drawn, every element free (linked in drawn order) ----
void LayPools(std::mt19937 &fill)
{
    svcfx::AddRange(gWpPool, sizeof(gWpPool), 0x17000000);
    svcfx::AddRange(gDataPool, sizeof(gDataPool), 0x18000000);
    for (auto &e : gWpPool)
        for (uint32_t i = 0; i < sizeof(e); i += 4) Put(e + i, Drawn(fill()));
    for (auto &e : gDataPool)
        for (uint32_t i = 0; i < sizeof(e); i += 4) Put(e + i, Drawn(fill()));
    for (unsigned i = 0; i + 1 < kWpElements; ++i) PutP(gWpPool[i], gWpPool[i + 1]);
    PutP(gWpPool[kWpElements - 1], nullptr);
    for (unsigned i = 0; i + 1 < kDataElements; ++i) PutP(gDataPool[i], gDataPool[i + 1]);
    PutP(gDataPool[kDataElements - 1], nullptr);
    SetPathPool(kWayPointPool, cWayPoint::kSize, cWayPoint::kSize * 4, nullptr, gWpPool[0]);
    SetPathPool(kCubicPool, cPathDataCubic::kSize, cPathDataCubic::kSize * 4, nullptr, gDataPool[0]);
}
void DumpPools(Blob &b)
{
    DumpPathPool(b, kWayPointPool);
    DumpPathPool(b, kCubicPool);
    for (const auto &e : gWpPool) {
        for (uint32_t i = 0; i < sizeof(e); i += 4) {
            const bool value = (i >= 0x10 && i < 0x1c) || i == 0x20;
            b.push_back(value ? Word(e + i) : Rec(Word(e + i)));
        }
        DumpVector(b, e + 0x28, true);
    }
    for (const auto &e : gDataPool) {
        for (uint32_t i = 0; i < sizeof(e); i += 4) {
            // +0x0c/+0x10 hold the start float in a made data (filler in an unused element), the records +0x20..+0x4f
            const bool value = i == 0x0c || i == 0x10 || (i >= 0x20 && i < 0x50);
            b.push_back(value ? Word(e + i) : Rec(Word(e + i)));
        }
        DumpVector(b, e + 0x14, false);
    }
}

void MakeFakes(uint32_t prepared)
{
    MakeItems();
    Fake &path = gFakes[kPath];
    path.Set(8, "d", 0, &PathWayPoint);
    path.Set(9, "d");
    path.table[9] = reinterpret_cast<void *>(&PathPositionSwap);
    path.Set(16, "", 0, &PathCounts);
    path.Set(24, "", prepared);
    for (unsigned i = 1; i <= 4; ++i) {
        Fake &w = gFakes[i];
        w.Set(3, "d", 0, &WpSetTime);
        w.Set(5, "p", 0, &WpAddItem);
        w.Set(6, "d", 0, &WpRemove);
        w.table[8] = reinterpret_cast<void *>(&WpGetPosition);
        w.table[10] = reinterpret_cast<void *>(&WpTime);
        w.Set(15, "", 0, &WpItems);
    }
    for (unsigned i = 0; i < 2; ++i) {
        const unsigned m = i ? kMember2 : kMember;
        Fake &member = gFakes[m];
        gItemVbt[m][1] = int32_t(P(&gFakes[kMemberUnknown]) - P(&member.id));
        member.Set(1, "p", 0, &WpSetPosition);
        member.noThrow[1] = false;
        member.table[8] = reinterpret_cast<void *>(&WpGetPosition);
        std::memcpy(gAltVt[i], member.table, sizeof(gAltVt[i]));
        gAltVt[i][1] = reinterpret_cast<void *>(&AltSetPosition);
    }
    Fake &cubic = gFakes[kCubic], &data = gFakes[kData];
    gItemVbt[kCubic][2] = int32_t(P(&data) - P(&cubic.id));
    gItemVbt[kData][1] = int32_t(P(&cubic) - P(&data.id));
    cubic.Set(0, "dp");
    cubic.table[0] = reinterpret_cast<void *>(&CubicSetControl);
    data.Set(1, "d");
    data.Set(2, "");
    data.Set(3, "dd", 0, &DataAppend);
    data.noThrow[1] = data.noThrow[2] = false;
    gFakes[kFramework].Set(3, "ddp", 0, &Framework);
}

constexpr int32_t kSecond[] = {0, 1, 2, 3, 4, 5, 8, 12, -1, -2, INT32_MIN, INT32_MIN + 3, INT32_MAX, 2, 3, 1};

void TestPrepare(difftest::Context &ctx)
{
    const char *const what = "cubic prepare";
    PrepareScope scope;
    static const char *const names[] = {
        "null path", "prepared", "no waypoints", "negative count", "old elements released", "steps at most 0",
        "halved", "accepted", "mark appended", "mark at 1 or past", "segment past 3", "int throw", "bad_alloc",
        "framework throw", "real data", "fake data", "real waypoints", "fake waypoints", "room without reallocation",
        "Retime loop", "Retime cut", "MXCSR differs", "items removed", "C = 0", "NaN times", "vbtable moved",
        "kept data", "completed", "own position buffers", "framework answer junk", "real Position",
        "chord at a step edge", "mark at exactly 1", "inner waypoint's vtable swapped", "two fake waypoints sampled",
        "self face moved"};
    Paths<std::size(names)> paths{names};
    for (const FpMode &mode : kModes) {
        difftest::X87Precision precision(mode.pc);
        for (uint32_t seed = 0; seed < 240; ++seed) {
            std::mt19937 rng(seed * 8 + uint32_t(&mode - kModes) + 0x5eed);
            const unsigned sseRc = SseRc(rng, mode);
            Rounding rounding(mode.rc, sseRc);
            const bool nullPath = rng() % 20 == 0, prepared = rng() % 12 == 0;
            const uint32_t flag = (prepared ? 1u : 0u) | (rng() % 2 ? rng() & ~0xffu : 0);
            const int32_t first = rng() % 10 == 0 ? 0 : rng() % 2 ? int32_t(1 + rng() % 5) : int32_t(rng() | 1);
            const int32_t second = kSecond[rng() % std::size(kSecond)];
            const bool few = second >= 0 && second <= 2;
            const bool realData = few && rng() % 2 == 0;
            const bool realWayPoints = second >= 0 && second <= 5 && (second >= 4 ? rng() % 3 != 0 : rng() % 3 == 0);
            const bool realPosition = realData && rng() % 3 != 0;
            const uint32_t throwAt = rng() % 5 == 0 ? 1 + rng() % 300 : 0;
            const unsigned failRequest = rng() % 6 == 0 ? 1 + rng() % 12 : 0;
            const bool failBad = rng() % 2;
            const int failAt = rng() % 8 == 0 ? int(1 + rng() % 20) : 0;
            const unsigned mutRate = rng() % 3 == 0 ? 2 + rng() % 6 : 0;
            const bool moved = rng() % 4 == 0, samePositions = rng() % 5 == 0, keep = rng() % 3 == 0;
            const uint32_t answer = rng() % 3 ? 1 : (rng() & ~0xffu) | (rng() % 2);
            const bool posAway = rng() % 4 == 0, away = rng() % 4 == 0, echo = rng() % 2;
            const unsigned oldCount = rng() % 3 ? rng() % 4 : 0, room = rng() % 3;
            // Segment 3's control points on one axis, their chord length's two association orders on either side of a
            // step edge (L / 0.03f truncated): the original's (l0 + l1) + l2 is told from l0 + (l1 + l2).
            const bool chordEdge = realWayPoints && second >= 4 && !nullPath && !prepared && first && rng() % 2;
            // Segment 3 in two steps, a scripted Position reaching the mark exactly at along = 1 (no point appended).
            const bool exactMark = !chordEdge && realWayPoints && second >= 4 && !nullPath && !prepared && first;
            const bool clean = !chordEdge && !exactMark; // the edge cases run to the end
            const bool twoMembers = rng() % 2, swapVt = rng() % 3 == 0;
            bool nanTimes = false;
            Blob out[2];
            int how = 0;
            State seen;
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 fill(seed * 7 + 13), draw(seed * 5 + uint32_t(&mode - kModes));
                StartSide();
                FillArea(fill);
                LayPools(fill);
                MakeFakes(flag);
                CopyVt(3, kFaceVt, 9, side, {{0, reinterpret_cast<void *>(&OurPrepare)}});
                gVt[3][5] = reinterpret_cast<void *>(&SelfPosition);
                gS = State{};
                gS.first = first, gS.second = second;
                for (uint8_t &p : gS.pick) p = uint8_t(draw() % 4);
                gS.timeEcho = echo, gS.keep = keep, gS.realWayPoints = realWayPoints, gS.realData = realData;
                gS.realPosition = realPosition, gS.failRequest = clean ? failRequest : 0, gS.failBad = failBad, gS.answer = answer;
                gS.twoMembers = twoMembers, gS.swapVt = swapVt;
                gS.k = draw() % 9;
                for (Script &e : gS.script) {
                    e.absolute = draw() % 3 == 0;
                    static const float kEdge[] = {0.005f, 0.0025f, 0.001f, 0.0049f, 0.01f, 0.003f};
                    const unsigned axis = draw() % 3;
                    for (unsigned j = 0; j < 3; ++j) {
                        if (e.absolute) e.w[j] = PosBits(draw, 4);
                        else if (j == axis || draw() % 4 == 0)
                            e.w[j] = (Bits(kEdge[draw() % std::size(kEdge)]) + draw() % 3 - 1) | Sign(draw);
                        else e.w[j] = draw() % 6 ? 0 : PosBits(draw, 2);
                    }
                }
                for (auto &p : gS.start)
                    for (uint32_t &w : p) w = PosBits(draw);
                {
                    static const float kTail[] = {0.001f, 0.002f, 0.003f, 0.004f, 0.0049f, 0.0025f};
                    const unsigned axis = draw() % 3;
                    for (unsigned j = 0; j < 3; ++j)
                        gS.tail[j] = j == axis ? Bits(kTail[draw() % std::size(kTail)]) | Sign(draw) : Sign(draw);
                }
                // The path's positions, the waypoints' positions (in call order), times and item counts.
                for (auto &p : gPathPos)
                    for (uint32_t &w : p) w = PosBits(draw);
                for (auto &p : gPosSeq)
                    for (uint32_t &w : p) w = PosBits(draw);
                if (chordEdge) {
                    static const uint32_t kEdges[][3] = {
                        {0x3d48e079, 0x3e753c91, 0x3f199998}, {0x3d7212cc, 0x3df02471, 0x3e8a3d6f},
                        {0x3e0a9d87, 0x3e67cbd0, 0x3ec7ae13}, {0x3d0ac594, 0x3dac691c, 0x3eb851eb},
                        {0x3cb5d563, 0x3dbd6ce9, 0x3e199999}, {0x3da51523, 0x3e65390c, 0x3f199999},
                        {0x3e412037, 0x3ebd9175, 0x3ee66665}, {0x3de8b275, 0x3e5e1495, 0x3e75c28f}};
                    const uint32_t *const e = kEdges[seed % std::size(kEdges)];
                    for (unsigned i = 0; i < 4; ++i)
                        for (unsigned j = 0; j < 3; ++j) gPathPos[i][j] = j == seed % 3 && i ? e[i - 1] : 0;
                }
                if (exactMark) {
                    // Waypoints 0.025 apart on x (segment 3's chord 0.075: two steps). Its fourth start (segments 4): from 0,
                    // 0.5 rejected, then 2^-8 on x, 2^-8 on y (t 0.75), 2 (0.01f - 2^-7) on z at t 1: along (r / 2r) 0.5 + 0.75.
                    static const uint32_t kX[] = {0, 0x3ccccccd, 0x3d4ccccd, 0x3d99999a, 0x3d99999a};
                    for (unsigned i = 0; i < 5; ++i) gPathPos[i][0] = kX[i], gPathPos[i][1] = gPathPos[i][2] = 0;
                    gS.k = 8;
                    const uint32_t steps[4][3] = {{Bits(0.006f), 0, 0}, {0x3b800000, 0, 0}, {0, 0x3b800000, 0}, {0, 0, 0x3b8f5c28}};
                    for (unsigned i = 0; i < 4; ++i) {
                        gS.script[4 + i].absolute = false;
                        for (unsigned j = 0; j < 3; ++j) gS.script[4 + i].w[j] = steps[i][j];
                    }
                    for (uint32_t &w : gS.start[4]) w = 0;
                }
                if (samePositions)
                    for (unsigned i = 0; i < 64; ++i)
                        for (unsigned j = 0; j < 3; ++j) gPosSeq[i][j] = gPosSeq[0][j];
                gPosN = 0, gPosCalls = 0, gPosAway = posAway, gAway = away;
                for (unsigned i = 1; i <= 4; ++i) {
                    gTimeOf[i] = TimeDraw(draw);
                    if (gTimeOf[i] != gTimeOf[i]) nanTimes = true;
                    gFakes[i].word[0] = draw() % 3 ? 0 : draw() % 5 ? 1 + draw() % 2 : uint32_t(-1 - int32_t(draw() % 2));
                }
                // The object: the vbtable (the face's word moved past the class's words), the vector.
                uint8_t *const obj = PlaceObject(fill, 0x40, gObj);
                gObjAt = obj;
                int32_t *const vbt = const_cast<int32_t *>(ShiftedVbt(0, kVbt, 4, draw, false));
                if (moved) vbt[2] = 0x28 + 4 * int32_t(draw() % 5);
                LayP(obj + 4, vbt);
                Lay(obj + 8, draw() % 4);
                uint32_t words[4];
                for (unsigned i = 0; i < oldCount; ++i)
                    words[i] = draw() % 5 ? P(draw() % 3 ? &gFakes[kOld] : &gFakes[1 + draw() % 4]) : 0;
                LayVector(obj + 0xc, fill, oldCount, room, 4, true, [&](unsigned i, unsigned) { return words[i]; });
                Lay(obj + 0x20, 0), LayP(obj + 0x24, gVt[3]);
                if (moved) Lay(obj + vbt[2], 0), LayP(obj + 4 + vbt[2], gVt[3]);
                gThrowAt = clean ? throwAt : 0, gFailAt = clean ? failAt : 0;
                gMut.seed(seed * 11 + 3), gS.mutRate = clean ? mutRate : 0, gMutate = &Mutate;
                gProbe[0] = obj + 0xc, gProbe[1] = obj + 0x10;
                Blob &b = out[side];
                const PrepareFn fn = reinterpret_cast<PrepareFn>(gVt[3][0]);
                how = Ended(b, [&] { fn(obj + 0x24, nullptr, nullPath ? nullptr : &gFakes[kPath]); });
                gProbe[0] = gProbe[1] = nullptr, gMutate = nullptr;
                if (gS.segments && !gS.segmentCalls) ++gS.zeroSteps;
                if (side == 0) seen = gS;
                DumpObject(b);
                DumpVector(b, obj + 0xc, true);
                DumpPools(b);
                for (unsigned i = 1; i <= 4; ++i) b.push_back(gFakes[i].word[0]);
                DumpRefs(b);
                Events(b);
                EndSide(b);
            }
            const bool work = !nullPath && !prepared && first != 0;
            const bool done = work && how == 0;
            if (nullPath) paths.Hit(0);
            else if (prepared) paths.Hit(1);
            else if (!first) paths.Hit(2);
            if (work && second < 0) paths.Hit(3);
            if (work && oldCount) paths.Hit(4);
            if (seen.zeroSteps) paths.Hit(5);
            if (seen.halved) paths.Hit(6);
            if (seen.accepted) paths.Hit(7);
            if (seen.marks) paths.Hit(8);
            if (seen.pastOne) paths.Hit(9);
            if (seen.segments > 4) paths.Hit(10);
            if (how == 1) paths.Hit(11);
            if (how == 2) paths.Hit(12);
            if (seen.failFired) paths.Hit(13);
            if (work && realData && seen.segments) paths.Hit(14);
            if (work && !realData && seen.segments) paths.Hit(15);
            if (work && realWayPoints && seen.requests) paths.Hit(16);
            if (work && !realWayPoints && seen.requests) paths.Hit(17);
            if (work && room && seen.requests) paths.Hit(18);
            if (done && second >= 3) paths.Hit(19);
            if (work && second == INT32_MIN && seen.atCalls > 400) paths.Hit(20);
            if (sseRc != mode.rc) paths.Hit(21);
            if (seen.removes) paths.Hit(22);
            if (done && samePositions && second >= 3) paths.Hit(23);
            if (done && nanTimes && second >= 3) paths.Hit(24);
            if (moved && seen.segments) paths.Hit(25);
            if (keep && seen.segments && how == 0) paths.Hit(26);
            if (done) paths.Hit(27);
            if (work && (posAway || away)) paths.Hit(28);
            if (work && answer != 1 && seen.requests) paths.Hit(29);
            if (realPosition && done) paths.Hit(30);
            if (chordEdge && seen.segments > 3) paths.Hit(31);
            if (exactMark && seen.pastOne) paths.Hit(32);
            if (!realWayPoints && seen.swaps >= 3) paths.Hit(33); // a slot 9 call for an inner waypoint
            if (!realWayPoints && twoMembers && seen.handed >= 4 && seen.segments) paths.Hit(34);
            if (moved && seen.selfCalls) paths.Hit(35);
            if (!svcfx::Same(ctx, out[0], out[1], what, seed)) return;
        }
    }
    paths.Check(ctx, what, 40);
}
DIFF_TEST(CubicPrepare_Prepare, 0x9f4400) { TestPrepare(ctx); }

} // namespace
