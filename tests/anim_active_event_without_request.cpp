// Differential test for nGZSceneDBAnim::cActiveAnimEvent's update without a choreography request (lane 261124j, row
// AN-6c): primary slot 9, 0xa09540, through the class's vtable copy. Fixture: tests/anim_active_event_fx.h. The
// object's slots 1, 3 and 8 (the event key list's pushback, erase and count) are each side's (the base's, verified);
// slot 5 (the key list) is a logging stub on both sides. The FP environment is the game's default (x87 53 bits, round
// to nearest; MXCSR 0x1f80): the float steps are checked at that mode only (notes/decisions.md, 2026-11-21).
//
// The fakes' answers follow their image producers: the owner is a choreography request (cIChoreoRequest: 28 the node,
// 31 WasAdvanced, 34 Animation, 35 StartTick, 41 Float30 in st0, 47, 49 the rate in st0, 55 the handler, 56, 57, 59
// st0, 60, 62 the time in st0, 63), the animation answers its duration in st0 (36) and its event-key list (16), the
// list its keys (6), its count (13) and the indices of a time (18, 19) as cEventKeyList does (ints), a key its time in
// st0 (11), the node its handler count (56) and handler i (4).
#include "anim_active_event_fx.h"

namespace {

using namespace aefx;

constexpr float kMarkForward = 2147483392.0f, kMarkBackward = -2147483392.0f;

// The key list's slots (gF[fKeys]): 8 pushback (the count up), 10 erase from (the count set), 13 the count.
uint32_t KeysPush(Fake *self, unsigned, const uint32_t *)
{
    ++self->word[0];
    return 0;
}
uint32_t KeysErase(Fake *self, unsigned, const uint32_t *a)
{
    self->word[0] = a[0];
    return 0;
}
uint32_t KeysCount(Fake *self, unsigned, const uint32_t *) { return self->word[0]; }

// The event-key list (the animation's or the channel): the first index asked (18 or 19) word 0, later ones word 1; 6:
// key (index & 7), the next one on every second ask with word 2.
uint32_t ListIndex(XFake *self, unsigned, const uint32_t *)
{
    return self->asked[18] + self->asked[19] == 1 ? self->word[0] : self->word[1];
}
unsigned gAim;
uint32_t gAimValue;
uint32_t ListKey(XFake *self, unsigned, const uint32_t *a)
{
    // Narrowing (docs/verification.md): aim 2 (list slot 6 swapping this's vtable in 0xa09540) tested a
    // compiler-codegen evaluation-order artifact that no real cEventKeyList::KeyAt implementation relies on.
    const uint32_t next = self->word[2] && self->asked[6] % 2 == 0 ? 1 : 0;
    return P(&gX[xKeyIn0 + ((a[0] + next) & 7)]);
}
// aim 4: the window's end asked stores a time at +0x38 (the current time is read again after it)
uint32_t AimedIndex(XFake *self, unsigned slot, const uint32_t *a)
{
    const uint32_t r = ListIndex(self, slot, a);
    if (gAim == 4 && self->asked[18] + self->asked[19] == 2) Put(gSelf + 0x38, gAimValue);
    return r;
}
// The node's handler list: 4 the handler at (word i % 8).
uint32_t HandlerAt(XFake *self, unsigned, const uint32_t *a) { return self->word[a[0] & 7]; }
// aim 1: the owner's slot 56 stores the +0x50 flag byte (read after it).
uint32_t OwnerLooping(XFake *self, unsigned slot, const uint32_t *)
{
    if (gAim == 1) gSelf[0x50] = uint8_t(gAimValue);
    return gXAgain ? self->ret2[slot] : self->ret[slot];
}
// Narrowing (docs/verification.md): aim 3 (this's slot 5 swapping every handler's vtable in 0xa09540) tested a
// compiler-codegen evaluation-order artifact that no real cActiveAnim::EventKeyList implementation relies on.
uint32_t AimedKeys(XFake *self, unsigned slot, const uint32_t *)
{
    return self->ret[slot];
}
// aim 5: the owner's slot 57 (whether a mark is wanted) stores +0x58 (the window's tests read it after).
uint32_t OwnerMarkAim(XFake *self, unsigned slot, const uint32_t *)
{
    if (gAim == 5) Put(gSelf + 0x58, gAimValue % 4);
    return gXAgain ? self->ret2[slot] : self->ret[slot];
}

// A double that is the float's value.
uint64_t D(float f) { return std::bit_cast<uint64_t>(double(f)); }
float F(uint64_t d) { return float(std::bit_cast<double>(d)); }

struct Draw {
    int32_t time, start, ownerStart;
    bool animation, list;     // the owner's slot 34, the animation's slot 16 (else the channel)
    uint64_t duration;        // the animation's slot 36
    uint32_t prev;            // +0x38 (float bits)
    uint64_t now, nowAgain;   // the owner's slot 62
    uint64_t rate;            // slot 49 (below zero: backwards)
    uint64_t fraction;        // slot 41
    uint64_t mark;            // slot 59
    uint32_t s31, s31Again, s56, s57, s60, s63, s63Again, value;
    uint32_t flags50, end, ownerValue, flag5c;
    uint64_t keyTimes[kKeysIn], keyAgain[kKeysIn];
    bool keySwap;
    int32_t index0, index1, listCount;
    bool handler;
    uint32_t handlerCount;
    unsigned seq[8];
    uint32_t keysCount;
    unsigned aim;
    uint32_t aimValue;
    uint32_t throwAt;
    bool countsThrow;
    unsigned pokeCount;
    uint32_t pokeAfter[3], pokeWhat[3], pokeValue[3];
    float limit; // what the image computes (for the draws at the limit and the paths)
};

// A byte answer in al with drawn upper bytes (the image reads al only).
uint32_t ByteAnswer(std::mt19937 &rng)
{
    static const uint32_t kBytes[] = {0, 0, 1, 1, 0x80, 0xff};
    return kBytes[rng() % 6] | (rng() % 3 == 0 ? rng() << 8 : 0);
}

Draw DrawOne(std::mt19937 &rng)
{
    Draw d{};
    d.time = rng() % 5 == 0 ? int32_t(rng()) : int32_t(rng() % 3000);
    d.start = rng() % 3 == 0 ? kNoStart : rng() % 5 == 0 ? int32_t(rng()) : int32_t(rng() % 3000);
    d.ownerStart = rng() % 4 == 0 ? int32_t(rng()) : int32_t(rng() % 3000);
    d.animation = rng() % 12 != 0;
    d.list = rng() % 6 != 0;
    // times mostly in a small range (the window's cases), sometimes anything
    const auto nearTime = [&] { return D(float(int(rng() % 41) - 10) * 0.5f); };
    d.duration = rng() % 4 ? D(float(1 + rng() % 20)) : DrawDouble(rng);
    const float dur = F(d.duration);
    d.prev = rng() % 5 ? std::bit_cast<uint32_t>(F(nearTime())) : DrawFloatBits(rng);
    switch (rng() % 6) {
    case 0: case 5: d.now = D(std::bit_cast<float>(d.prev)); break; // equal
    case 1: d.now = DrawDouble(rng); break;
    default: d.now = nearTime(); break;
    }
    if (rng() % 8 == 0) d.now = D(F(d.now)) + (rng() % 2 ? 1 : 0); // a double that rounds to the float
    d.nowAgain = rng() % 4 == 0 ? DrawDouble(rng) : d.now;
    switch (rng() % 7) {
    case 0: d.rate = DrawDouble(rng); break;
    case 1: d.rate = rng() % 2 ? 0 : 0x8000000000000000ull; break;
    case 2: case 3: case 4: d.rate = std::bit_cast<uint64_t>(-1.0); break;
    default: d.rate = std::bit_cast<uint64_t>(1.0); break;
    }
    static const double kFractions[] = {0.0, 0.25, 0.5, 0.75, 1.0, 1.5, -0.25};
    d.fraction = rng() % 4 ? std::bit_cast<uint64_t>(kFractions[rng() % 7]) : DrawDouble(rng);
    const bool reverse = 0.0f > F(d.rate);
    const double fr = std::bit_cast<double>(d.fraction);
    d.limit = float((reverse ? 1.0 - fr : fr) * double(dur)); // the x87's at 53 bits, round to nearest
    switch (rng() % 6) {
    case 0: d.mark = D(kMarkForward); break;
    case 1: d.mark = D(kMarkBackward); break;
    case 2: d.mark = rng() % 2 ? D(rng() % 2 ? 2147483648.0f : -2147483648.0f) : DrawDouble(rng); break; // (next to the marks)
    default: d.mark = nearTime(); break;
    }
    d.s31 = ByteAnswer(rng), d.s31Again = rng() % 3 ? d.s31 : ByteAnswer(rng);
    d.s56 = ByteAnswer(rng), d.s57 = ByteAnswer(rng), d.s60 = ByteAnswer(rng);
    d.s63 = rng() % 3 == 0 ? uint32_t(kNoEnd) : rng() % 4 == 0 ? rng() : rng() % 3000;
    d.s63Again = rng() % 3 ? d.s63 : rng() % 3000;
    d.value = rng() % 3 == 0 ? rng() : rng() % 4;
    // +0x50 the searched flag, +0x51 the mark flag (and two bytes of nothing)
    static const uint32_t kFlag[] = {0, 0, 1, 1, 0x80, 0xff};
    d.flags50 = kFlag[rng() % 6] | (rng() % 2 ? 0 : kFlag[rng() % 6] << 8) | (rng() & 0xffff0000u);
    if (rng() % 2 == 0) d.s56 = (d.s56 & ~0xffu) | (d.flags50 & 0xff); // the flag equal: no search
    d.end = rng() % 4 ? uint32_t(kNoEnd) : rng() % 3000;
    static const uint32_t kOv[] = {0, 1, 1, 2, 0xffffffff, 0x80000000};
    d.ownerValue = rng() % 5 ? kOv[rng() % 6] : rng();
    d.flag5c = (rng() % 2 ? 0 : kFlag[rng() % 6]) | (rng() & 0xffffff00u);
    // the keys: at the previous or the current time, the limit and a step either side, the mark, the ends, the
    // sentinels, a NaN, an earlier key's time, or small or anything
    for (unsigned i = 0; i < kKeysIn; ++i) {
        uint64_t t;
        switch (rng() % 16) {
        case 0: t = D(std::bit_cast<float>(d.prev)); break;
        case 1: t = D(F(d.now)); break;
        case 2: t = D(d.limit); break;
        case 3: t = D(std::nextafter(d.limit, rng() % 2 ? INFINITY : -INFINITY)); break;
        case 4: t = D(F(d.mark)); break;
        case 5: t = d.duration; break;
        case 6: t = rng() % 2 ? 0 : 0x8000000000000000ull; break;
        case 7: t = D(rng() % 2 ? kMarkForward : kMarkBackward); break;
        case 8: t = DrawDouble(rng); break;
        case 9: t = i ? d.keyTimes[rng() % i] : nearTime(); break;
        default: t = nearTime(); break;
        }
        d.keyTimes[i] = t;
        d.keyAgain[i] = rng() % 6 == 0 ? DrawDouble(rng) : t;
    }
    d.keySwap = rng() % 6 == 0;
    d.index0 = rng() % 6 == 0 ? -1 - int32_t(rng() % 2) : int32_t(rng() % 9);
    d.index1 = rng() % 5 == 0 ? d.index0 : int32_t(rng() % 12) - 2;
    d.listCount = rng() % 4 == 0 ? (rng() % 2 ? 0 : int32_t(0x80000000u | rng())) : int32_t(rng() % 11);
    const unsigned who = rng() % 4;
    d.handler = who == 0;
    d.handlerCount = who == 1 ? (rng() % 2 ? 0 : uint32_t(-int32_t(1 + rng() % 3))) : 1 + rng() % 6;
    if (rng() % 9 == 0) d.handlerCount = 0x80000000u | rng();
    for (unsigned &s : d.seq) s = rng() % 4 == 0 ? kHandlers : rng() % kHandlers;
    if (rng() % 3 == 0)
        for (unsigned i = 1; i < 8; ++i) d.seq[i] = rng() % 2 ? d.seq[i - 1] : d.seq[i]; // runs of the same handler
    static const uint32_t kCounts[] = {0, 0, 1, 3, 7, 0x7fffffff, 0xffffffff, 0x80000000};
    d.keysCount = rng() % 2 ? kCounts[rng() % 8] : rng() % 12;
    d.aim = rng() % 6;
    d.aimValue = rng() % 2 ? std::bit_cast<uint32_t>(F(nearTime())) : rng();
    d.throwAt = rng() % 4 == 0 ? 1 + rng() % 60 : 0;
    d.countsThrow = rng() % 5 == 0;
    d.pokeCount = rng() % 3 == 0 ? 1 + rng() % 3 : 0;
    for (unsigned i = 0; i < d.pokeCount; ++i)
        d.pokeAfter[i] = 1 + rng() % 40, d.pokeWhat[i] = rng() % 12, d.pokeValue[i] = rng();
    return d;
}

void Lay(std::mt19937 &fill, const Draw &d)
{
    LayEvent(fill, 0, true);
    XFake &owner = gX[xOwner], &anim = gX[xClip], &list = gX[xList], &channel = gX[xChannel];
    Put(gSelf + 0x10, P(&owner));
    Put(gSelf + 0x34, uint32_t(d.start));
    Put(gSelf + 0x38, d.prev);
    PutP(gSelf + 0x3c, &channel);
    for (unsigned i = 0; i < 4; ++i) PutP(gSelf + 0x40 + 4 * i, &gX[xKey0 + i]);
    Put(gSelf + 0x50, d.flags50);
    Put(gSelf + 0x54, d.end);
    Put(gSelf + 0x58, d.ownerValue);
    Put(gSelf + 0x5c, d.flag5c);
    Fake &keys = gF[fKeys];
    keys.Set(8, "p", 0, &KeysPush), keys.Set(10, "d", 0, &KeysErase), keys.Set(13, "", 0, &KeysCount);
    keys.word[0] = d.keysCount;
    for (unsigned i = 0; i < 4; ++i) gX[xKey0 + i].Set(7, "d");
    gX[xExtra].Set(7, "d");
    XFake &handlers = gX[xHandlers];
    owner.Set(28, "", P(&handlers));
    owner.Set(31, "", d.s31), owner.ret2[31] = d.s31Again;
    owner.Set(34, "", d.animation ? P(&anim) : 0);
    owner.Set(35, "", uint32_t(d.ownerStart));
    owner.SetD(41, d.fraction, d.fraction);
    owner.Set(47, "", d.value);
    owner.SetD(49, d.rate, d.rate);
    owner.Set(55, "", d.handler ? P(&gX[xHandler0 + d.seq[7] % kHandlers]) : 0);
    owner.Set(56, "", d.s56, &OwnerLooping);
    owner.Set(57, "", d.s57);
    owner.SetD(59, d.mark, d.mark);
    owner.Set(60, "", d.s60);
    owner.SetD(62, d.now, d.nowAgain);
    owner.Set(63, "", d.s63), owner.ret2[63] = d.s63Again;
    if (d.aim == 5) owner.Set(57, "", d.s57, &OwnerMarkAim), owner.ret2[57] = d.s57;
    anim.SetD(36, d.duration, d.duration);
    anim.Set(16, "", d.list ? P(&list) : 0);
    for (XFake *l : {&list, &channel}) {
        l->Set(13, "", uint32_t(d.listCount)), l->Set(18, "dd", 0, &AimedIndex), l->Set(19, "dd", 0, &AimedIndex);
        l->Set(6, "d", 0, &ListKey);
        l->word[0] = uint32_t(d.index0), l->word[1] = uint32_t(d.index1), l->word[2] = d.keySwap;
    }
    for (unsigned i = 0; i < kKeysIn; ++i) gX[xKeyIn0 + i].SetD(11, d.keyTimes[i], d.keyAgain[i]);
    handlers.Set(56, "", d.handlerCount), handlers.Set(4, "d", 0, &HandlerAt);
    for (unsigned i = 0; i < 8; ++i) handlers.word[i] = d.seq[i] < kHandlers ? P(&gX[xHandler0 + d.seq[i]]) : 0;
    for (unsigned i = 0; i < kHandlers; ++i) {
        XFake &h = gX[xHandler0 + i];
        h.Set(0, "dddddbpdp"); // (time, elapsed, the time, delta, duration, backwards, the keys, the first, the owner)
        // (AddRef may throw; a Release, in a held pointer's destructor, terminates the image if it throws)
        h.noThrow[1] = !d.countsThrow;
    }
    gX[xSelf].Set(5, "p", 0, &AimedKeys); // (after StartEvent's)
    gAim = d.aim, gAimValue = d.aimValue;
    // pokes: the time, the flags, the start, the end, +0x58, the mark key, the object's table, the list's, a
    // handler's, the owner's, the animation's
    for (unsigned i = 0; i < d.pokeCount; ++i) {
        const uint32_t v = d.pokeValue[i];
        void *at = nullptr;
        uint32_t value = 0;
        switch (d.pokeWhat[i]) {
        case 0: at = gSelf + 0x38, value = std::bit_cast<uint32_t>(float(int(v % 50) - 10) * 0.5f); break;
        case 1: at = gSelf + 0x50, value = Word(gSelf + 0x50) ^ (v % 2 ? 0x1u : 0x100u); break;
        case 2: at = gSelf + 0x34, value = v % 2 ? uint32_t(kNoStart) : v % 4000; break;
        case 3: at = gSelf + 0x58, value = v % 4; break;
        case 4: at = gSelf + 0x48, value = P(&gX[xExtra]); break;
        case 5: at = gSelf + 0x54, value = v % 2 ? uint32_t(kNoEnd) : v % 4000; break;
        case 6: at = gSelf, value = P(gEvVtAlt); break;
        case 7: at = &list.vt, value = Swapped(list); break;
        case 8: at = &gX[xHandler0 + v % kHandlers].vt, value = Swapped(gX[xHandler0 + v % kHandlers]); break;
        case 9: at = &owner.vt, value = Swapped(owner); break;
        case 10: at = &gX[xKey0 + 1].vt, value = Swapped(gX[xKey0 + 1]); break;
        default: at = &anim.vt, value = Swapped(anim); break;
        }
        AddPoke(d.pokeAfter[i], at, value);
    }
}

// The log's calls of fake `id`'s slot (any table).
unsigned CallCount(uint32_t id, uint32_t slot)
{
    const std::vector<uint32_t> &ev = svcfx::gEv;
    unsigned n = 0;
    for (size_t i = 0; i + 2 < ev.size(); ++i)
        if (ev[i] == evCall && ev[i + 1] == id && (ev[i + 2] & 0xff) == slot) ++n;
    return n;
}
// Whether a pushback (the key list's slot 8) had fake `key`'s record as its argument.
bool Pushed(const XFake &key)
{
    const std::vector<uint32_t> &ev = svcfx::gEv;
    const uint32_t rec = Rec(P(&key));
    for (size_t i = 0; i + 5 < ev.size(); ++i)
        if (ev[i] == evCall && ev[i + 1] == gF[fKeys].id && (ev[i + 2] & 0xff) == 8 && ev[i + 5] == rec) return true;
    return false;
}

DIFF_TEST(ActiveAnimEvent_UpdateWithoutRequest, 0xa09540)
{
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {
        "no animation",           "the channel's list",       "no handlers",              "a handler",
        "a handler list",         "searched now",             "not searched (flag clear)", "backwards wrapped",
        "backwards",              "backwards, no time passed", "backwards, outside the window", "forwards wrapped",
        "forwards",               "forwards, no time passed", "forwards, outside the window", "an end pending",
        "+0x58 above 1, end pending", "the advanced key (+0x4c)", "a mark (+0x48 timed)",  "the mark key pushed",
        "the end key (+0x44)",    "throws",                   "poked",                    "a NaN key",
        "a key at the limit, end pending", "handler changes", "handler the same",         "a null handler",
        "the flag set by the owner's 56",
        "a count throws",         "the time stored by the end's index", "a key past the limit skipped",
        "the end key (+0x40)",    "+0x58 set by the owner's 57", "the mark ahead on a wrap", "the count negative"};
    Paths<std::size(names)> paths{names};
    const FpEnv fp{kDefaultCw, 0x1f80};
    for (uint32_t seed = 0; seed < 6000; ++seed) {
        std::mt19937 rng(seed + 26000);
        const Draw d = DrawOne(rng);
        Blob out[2];
        int how = 0;
        unsigned keysAsked = 0, pushes = 0, indexAsks = 0;
        bool counted = false, handled = false, listed = false, erased = false, endPending = false;
        bool advancedKey = false, markKey = false, endKey = false, ownerEndKey = false, markSet = false;
        uint8_t flagAfter = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartEvent(side, false, true);
            std::mt19937 fill(seed * 3 + 5);
            Lay(fill, d);
            Blob &b = out[side];
            gProbe[0] = gSelf + 0x34 + 4 * (seed % 3), gProbe[1] = gSelf + 0x50 + 4 * (seed % 3);
            const int ended = UnderFp(b, fp, [&] {
                gThrowAt = d.throwAt;
                reinterpret_cast<void(__fastcall *)(void *, void *, int32_t)>(gEvVt[9])(gSelf, nullptr, d.time);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) {
                how = ended;
                flagAfter = gSelf[0x50];
                const XFake &list = d.list ? gX[xList] : gX[xChannel];
                indexAsks = CallCount(list.id, 18) + CallCount(list.id, 19);
                counted = CallCount(list.id, 13) != 0;
                for (unsigned i = 0; i < kKeysIn; ++i) keysAsked += CallCount(gX[xKeyIn0 + i].id, 11);
                pushes = CallCount(gF[fKeys].id, 8) + CallCount(gX[xSelf].id, 1);
                for (unsigned i = 0; i < kHandlers; ++i) handled |= CallCount(gX[xHandler0 + i].id, 0) != 0;
                listed = CallCount(gX[xHandlers].id, 4) != 0;
                erased = CallCount(gF[fKeys].id, 10) != 0;
                endPending = CallCount(gX[xOwner].id, 63) != 0;
                advancedKey = Pushed(gX[xKey0 + 3]);
                markKey = Pushed(gX[xKey0 + 2]);
                endKey = Pushed(gX[xKey0 + 1]);
                ownerEndKey = Pushed(gX[xKey0]);
                markSet = CallCount(gX[xKey0 + 2].id, 7) != 0;
            }
            DumpObject(b);
            DumpX(b);
            Events(b);
            EndSide(b);
        }
        if (how) paths.Hit(d.countsThrow ? 29 : 21);
        if (d.pokeCount) paths.Hit(22);
        const bool working = d.animation && (d.handler || int32_t(d.handlerCount) > 0);
        if (!how && !d.animation) paths.Hit(0);
        if (!how && d.animation && !(d.handler || int32_t(d.handlerCount) > 0)) paths.Hit(2);
        if (!how && working) {
            if (!d.list) paths.Hit(1);
            paths.Hit(d.handler ? 3 : 4);
            if (indexAsks && (d.s56 & 0xff) != (d.flags50 & 0xff) && d.aim != 1) paths.Hit(5);
            if (!flagAfter) paths.Hit(6);
            if (endPending) paths.Hit(15);
            if (endPending && d.ownerValue > 1 && keysAsked) paths.Hit(16);
            if (advancedKey) paths.Hit(17);
            if (markSet) paths.Hit(18);
            if (markKey) paths.Hit(19);
            if (endKey) paths.Hit(20);
            if (ownerEndKey) paths.Hit(32);
            if (keysAsked > pushes) paths.Hit(31);
            if (listed) {
                const unsigned n = int32_t(d.handlerCount) < 8 ? d.handlerCount : 8;
                for (unsigned i = 0; i < n; ++i) {
                    if (d.seq[i] == kHandlers) paths.Hit(27);
                    else if (i && d.seq[i] == d.seq[i - 1]) paths.Hit(26);
                    else paths.Hit(25);
                }
            }
            // the window's cases, from the draws (no pokes, no aims on the times)
            if (flagAfter && !d.pokeCount && d.aim != 4 && d.aim != 1) {
                const bool reverse = 0.0f > F(d.rate);
                const float prev = std::bit_cast<float>(d.prev), now = F(d.now);
                const bool searchedNow = (d.s56 & 0xff) != (d.flags50 & 0xff);
                const bool outside = reverse ? !(prev > d.limit) : !(d.limit > prev);
                if (outside && d.ownerValue <= 1 && !searchedNow) paths.Hit(reverse ? 10 : 14);
                else if (counted) paths.Hit(reverse ? 7 : 11);
                else if (keysAsked || indexAsks >= 2) paths.Hit(reverse ? 8 : 12);
                else if (prev == now) paths.Hit(reverse ? 9 : 13);
                if (counted && d.listCount < 0) paths.Hit(35);
                if (counted && markSet && (reverse ? now > F(d.mark) : F(d.mark) > now)) paths.Hit(34);
            }
            bool nan = false;
            for (unsigned i = 0; i < kKeysIn; ++i) nan |= std::isnan(std::bit_cast<double>(d.keyTimes[i]));
            if (nan && keysAsked) paths.Hit(23);
            if (endPending && keysAsked)
                for (unsigned i = 0; i < kKeysIn; ++i)
                    if (F(d.keyTimes[i]) == d.limit) paths.Hit(24);
            if (d.aim == 1 && CallCount(gX[xOwner].id, 56)) paths.Hit(28);
            if (d.aim == 4 && indexAsks >= 2) paths.Hit(30);
            if (d.aim == 5 && markSet) paths.Hit(33);
        }
        (void)handled;
        if (!svcfx::Same(ctx, out[0], out[1], "update without request", seed)) return;
    }
    paths.Check(ctx, "update without request");
}

} // namespace
