// Differential test for nGZSceneDBAnim::cActiveAnimEvent's update from a choreography request (lane 261121f, row
// AN-6c): primary slot 10, 0xa0a150, through the class's vtable copy. Fixture: tests/anim_active_event_fx.h. The
// object's slots 1, 3 and 8 (the event key list's pushback, erase and count) are each side's (the base's, verified);
// slot 5 (the key list) is a logging stub on both sides. Every float step runs under a drawn FP environment.
#include "anim_active_event_fx.h"

namespace {

using namespace aefx;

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

// The request's event-key list: 19 the index searched from the start (word 0); 18 the index from a time: word 0 on its
// first ask when 19 was not asked (the start), else word 1 (the end). 6: key (index & 7), the next one on every second
// ask with word 2.
uint32_t ListIndex(XFake *self, unsigned slot, const uint32_t *)
{
    if (slot == 19 || (self->asked[18] == 1 && !self->asked[19])) return self->word[0];
    return self->word[1];
}
uint32_t ListKey(XFake *self, unsigned, const uint32_t *a)
{
    const uint32_t next = self->word[2] && self->asked[6] % 2 == 0 ? 1 : 0;
    return P(&gX[xKeyIn0 + ((a[0] + next) & 7)]);
}
// The owner's handler list: 4 the handler at (word i % 8).
uint32_t HandlerAt(XFake *self, unsigned, const uint32_t *a) { return self->word[a[0] & 7]; }

// Aimed writes, so the order of a read against a call shows: 1 the owner's slot 56 stores the +0x50 flag byte.
// Narrowing (docs/verification.md):
//   - aim 2 (list slot 6 swapping this's vtable in 0xa0a150) and aim 3 (this's slot 5 swapping every handler's vtable
//     in 0xa0a150) tested a compiler-codegen evaluation-order artifact (vptr load before argument evaluation) that no
//     real cEventKeyList::KeyAt or cActiveAnim::EventKeyList implementation relies on.
unsigned gAim;
uint32_t gAimValue;
uint32_t OwnerLooping(XFake *self, unsigned slot, const uint32_t *)
{
    if (gAim == 1) gSelf[0x50] = uint8_t(gAimValue);
    return self->ret[slot];
}
uint32_t AimedKey(XFake *self, unsigned slot, const uint32_t *a)
{
    return ListKey(self, slot, a);
}
uint32_t AimedKeys(XFake *self, unsigned slot, const uint32_t *)
{
    return self->ret[slot];
}

// The limit as the image makes it: the clip's speed stored as a float, then the owner's slot 41 times it stored as a
// float, both on the x87 under the control word `cw`.
float X87Limit(uint64_t rate, uint64_t speed, uint16_t cw)
{
    double rateV = std::bit_cast<double>(rate), speedV = std::bit_cast<double>(speed);
    float speedF, out;
    uint16_t old, c = uint16_t(cw | 0x3f);
    __asm {
        fnstcw old
        fldcw c
        fld speedV
        fstp speedF
        fld rateV
        fmul speedF
        fstp out
        fnclex
        fldcw old
    }
    return out;
}

struct RequestDraw {
    int32_t time, start, ownerStart;
    uint32_t kind, listCount;
    bool clip, list;
    uint32_t prev;           // +0x38 (float bits)
    uint64_t now, nowAgain;  // the owner's slot 62
    uint64_t speed, rate;    // the clip's slot 22, the owner's slot 41
    uint64_t keyTimes[kKeysIn], keyAgain[kKeysIn];
    bool atLimit;            // a key laid at the limit (the x87's, under the drawn control word)
    bool aboveLimit;         // a key one float step above it
    bool keySwap;            // the list's slot 6 answers the next key when asked again
    bool handler;            // the owner's slot 55
    uint32_t handlerCount;   // the handler list's slot 56 (the queue's AttachedCount)
    unsigned seq[8];         // the handler list's entries (kHandlers: null)
    uint32_t searched, looping;
    int32_t index0, index1;
    uint32_t keysCount, value;
    FpEnv fp;
    unsigned aim;            // gAim
    uint32_t aimValue;
    uint32_t throwAt;
    bool countsThrow;
    unsigned pokeCount;
    uint32_t pokeAfter[3], pokeWhat[3], pokeValue[3];
};

RequestDraw DrawRequest(std::mt19937 &rng)
{
    RequestDraw d{};
    d.time = rng() % 5 == 0 ? int32_t(rng()) : int32_t(rng() % 3000);
    d.start = rng() % 3 == 0 ? kNoStart : rng() % 5 == 0 ? int32_t(rng()) : int32_t(rng() % 3000);
    d.ownerStart = rng() % 4 == 0 ? int32_t(rng()) : int32_t(rng() % 3000);
    const unsigned early = rng() % 10;
    d.clip = early != 0;
    d.kind = early == 1 ? 1 : rng() % 3 == 0 ? rng() : rng() % 4;
    if (d.kind == 1 && early != 1) d.kind = 2;
    d.list = early != 2;
    d.listCount = early == 3 ? 0 : rng() % 4 == 0 ? rng() : 1 + rng() % 8;
    d.prev = DrawFloatBits(rng);
    const unsigned nowPick = rng() % 6;
    d.now = nowPick == 0 ? std::bit_cast<uint64_t>(double(std::bit_cast<float>(d.prev))) : DrawDouble(rng);
    d.nowAgain = rng() % 4 == 0 ? DrawDouble(rng) : d.now;
    d.speed = rng() % 3 == 0 ? std::bit_cast<uint64_t>(1.0) : DrawDouble(rng);
    d.rate = rng() % 3 == 0 ? d.now : DrawDouble(rng);
    const bool nearFloat = rng() % 3 == 0;
    if (nearFloat) {
        // the product within a few double ulps of a float (speed 3) or of a midpoint between two: where rounding the
        // double product in the x87's direction first, rather than to odd, would move the 24-bit result a step
        const float f = std::ldexp(float(1 + rng() % 0xffffff) / float(1 << 24), int(rng() % 40) - 20);
        const double at = double(f) + (rng() % 3 == 0 ? double(std::nextafter(f, 2 * f) - f) / 2 : 0.0);
        d.speed = std::bit_cast<uint64_t>(3.0);
        d.rate = std::bit_cast<uint64_t>(at / 3) + int64_t(rng() % 5) - 3; // (-3 to +1 steps: under it, at it, over)
    }
    d.fp = DrawFp(rng);
    const float limit = X87Limit(d.rate, d.speed, d.fp.cw);
    for (unsigned i = 0; i < kKeysIn; ++i) {
        const unsigned pick = nearFloat && rng() % 2 ? (rng() % 2 ? 2 : 8) : rng() % 9;
        uint64_t t;
        if (pick == 0) t = std::bit_cast<uint64_t>(double(std::bit_cast<float>(d.prev)));
        else if (pick == 1) t = std::bit_cast<uint64_t>(double(float(std::bit_cast<double>(d.now))));
        else if (pick == 2) t = std::bit_cast<uint64_t>(double(limit)), d.atLimit = true;
        else if (pick == 8) t = std::bit_cast<uint64_t>(double(std::nextafter(limit, INFINITY))), d.aboveLimit = true;
        else if (pick == 3 && i) t = d.keyTimes[rng() % i];
        else t = DrawDouble(rng);
        d.keyTimes[i] = t;
        d.keyAgain[i] = rng() % 4 == 0 ? DrawDouble(rng) : t;
    }
    d.keySwap = rng() % 5 == 0;
    const unsigned who = rng() % 4;
    d.handler = who == 0;
    d.handlerCount = who == 1 ? (rng() % 2 ? 0 : uint32_t(-int32_t(1 + rng() % 3))) : 1 + rng() % 6;
    if (rng() % 9 == 0) d.handlerCount = 0x80000000u | rng();
    for (unsigned &s : d.seq) s = rng() % 4 == 0 ? kHandlers : rng() % kHandlers;
    if (rng() % 3 == 0)
        for (unsigned i = 1; i < 8; ++i) d.seq[i] = rng() % 2 ? d.seq[i - 1] : d.seq[i]; // runs of the same handler
    static const uint32_t kBytes[] = {0, 1, 1, 0x80, 0xff};
    d.searched = kBytes[rng() % 5] | (rng() % 2 ? (rng() & 0xff) << 8 : 0); // +0x50 and +0x51
    d.looping = kBytes[rng() % 5] | (rng() % 2 ? rng() << 8 : 0);
    if (rng() % 3 == 0) d.looping = (d.looping & ~0xffu) | (d.searched & 0xff); // the flag equal: no search
    d.index0 = rng() % 6 == 0 ? -1 : int32_t(rng() % 8);
    d.index1 = rng() % 5 == 0 ? d.index0 : d.index0 + int32_t(rng() % 10) - 2;
    static const uint32_t kCounts[] = {0, 0, 1, 3, 7, 0x7fffffff, 0xffffffff, 0x80000000};
    d.keysCount = rng() % 2 ? kCounts[rng() % 8] : rng() % 12;
    d.value = rng() % 3 == 0 ? rng() : rng() % 4;
    d.aim = rng() % 4;
    d.aimValue = rng();
    d.throwAt = rng() % 4 == 0 ? 1 + rng() % 45 : 0;
    d.countsThrow = rng() % 5 == 0;
    d.pokeCount = rng() % 3 == 0 ? 1 + rng() % 3 : 0;
    for (unsigned i = 0; i < d.pokeCount; ++i) d.pokeAfter[i] = 1 + rng() % 30, d.pokeWhat[i] = rng() % 9, d.pokeValue[i] = rng();
    if (rng() % 6 == 0) d.keysCount = 0x7fffffff; // (a push wraps the count)
    return d;
}

void LayRequest(std::mt19937 &fill, const RequestDraw &d)
{
    LayEvent(fill, 0, true);
    Put(gSelf + 0x34, uint32_t(d.start));
    Put(gSelf + 0x38, d.prev);
    Put(gSelf + 0x50, Drawn((Word(gSelf + 0x50) & 0xffff0000u) | (d.searched & 0xffff)));
    Fake &keys = gF[fKeys];
    keys.Set(8, "p", 0, &KeysPush), keys.Set(10, "d", 0, &KeysErase), keys.Set(13, "", 0, &KeysCount);
    keys.word[0] = d.keysCount;
    XFake &request = gX[xRequest], &owner = gX[xQOwner], &clip = gX[xClip], &list = gX[xList];
    request.Owner(&owner);
    request.Set(18, "", d.clip ? P(&clip) : 0), request.Set(22, "", d.kind), request.Set(33, "", d.list ? P(&list) : 0);
    clip.SetD(22, d.speed, d.speed);
    list.Set(13, "", d.listCount), list.Set(18, "dd", 0, &ListIndex), list.Set(19, "dd", 0, &ListIndex);
    list.Set(6, "d", 0, &AimedKey);
    list.word[0] = uint32_t(d.index0), list.word[1] = uint32_t(d.index1), list.word[2] = d.keySwap;
    for (unsigned i = 0; i < kKeysIn; ++i) gX[xKeyIn0 + i].SetD(11, d.keyTimes[i], d.keyAgain[i]);
    XFake &handlers = gX[xHandlers];
    owner.Set(28, "", P(&handlers)), owner.Set(35, "", uint32_t(d.ownerStart)), owner.SetD(41, d.rate, d.rate);
    owner.Set(47, "", d.value), owner.Set(55, "", d.handler ? P(&gX[xHandler0 + d.seq[7] % kHandlers]) : 0);
    owner.Set(56, "", d.looping, &OwnerLooping), owner.SetD(62, d.now, d.nowAgain);
    handlers.Set(56, "", d.handlerCount), handlers.Set(4, "d", 0, &HandlerAt);
    for (unsigned i = 0; i < 8; ++i) handlers.word[i] = d.seq[i] < kHandlers ? P(&gX[xHandler0 + d.seq[i]]) : 0;
    for (unsigned i = 0; i < kHandlers; ++i) {
        XFake &h = gX[xHandler0 + i];
        h.Set(0, "ddddddpdp");
        // (AddRef may throw; a Release, in the held handler's smart-pointer destructor, terminates the image if it throws)
        h.noThrow[1] = !d.countsThrow;
    }
    gX[xSelf].Set(5, "p", 0, &AimedKeys); // (after StartEvent's)
    gAim = d.aim, gAimValue = d.aimValue;
    // pokes: the time, the flag, the start, the object's table, the list's, a handler's, the owner's, the request's
    for (unsigned i = 0; i < d.pokeCount; ++i) {
        const uint32_t v = d.pokeValue[i];
        void *at = nullptr;
        uint32_t value = 0;
        switch (d.pokeWhat[i]) {
        case 0: at = gSelf + 0x38, value = std::bit_cast<uint32_t>(float(int(v % 50) - 10)); break;
        case 1: at = gSelf + 0x50, value = (Word(gSelf + 0x50) & ~0xffu) | (v % 3 == 0 ? 0x80 : v % 2); break;
        case 2: at = gSelf + 0x34, value = v % 2 ? uint32_t(kNoStart) : v % 4000; break;
        case 3: at = gSelf, value = P(gEvVtAlt); break;
        case 4: at = &list.vt, value = Swapped(list); break;
        case 5: at = &gX[xHandler0 + v % kHandlers].vt, value = Swapped(gX[xHandler0 + v % kHandlers]); break;
        case 6: at = &owner.vt, value = Swapped(owner); break;
        case 7: at = &request.vt, value = Swapped(request); break;
        default: at = &clip.vt, value = Swapped(clip); break;
        }
        AddPoke(d.pokeAfter[i], at, value);
    }
}

// Whether the log has a call of fake `id`'s slot (any table).
bool Called(uint32_t id, uint32_t slot)
{
    const std::vector<uint32_t> &ev = svcfx::gEv;
    for (size_t i = 0; i + 2 < ev.size(); ++i)
        if (ev[i] == evCall && ev[i + 1] == id && (ev[i + 2] & 0xff) == slot) return true;
    return false;
}
unsigned CallCount(uint32_t id, uint32_t slot)
{
    const std::vector<uint32_t> &ev = svcfx::gEv;
    unsigned n = 0;
    for (size_t i = 0; i + 2 < ev.size(); ++i)
        if (ev[i] == evCall && ev[i + 1] == id && (ev[i + 2] & 0xff) == slot) ++n;
    return n;
}

DIFF_TEST(ActiveAnimEvent_UpdateFromRequest, 0xa0a150)
{
    Scope scope;
    svcfx::Globals globals;
    static const char *const names[] = {
        "no clip",          "kind 1",        "no list",           "an empty list",       "no handlers",
        "a handler",        "a handler list", "searched (19)",    "not searched (18)",   "scanned",
        "not scanned",      "a key pushed",  "a key not pushed",  "a NaN",               "no new keys",
        "sentinel start",   "handler changes", "handler the same", "a null handler",     "throws",
        "24 bits",          "53 bits",       "a key at the limit", "a zero-length window", "the count wraps",
        "poked",            "a count throws", "the window's end at its start", "the flag set by the owner's 56",
        "a key above the limit"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 4000; ++seed) {
        std::mt19937 rng(seed + 19000);
        const RequestDraw d = DrawRequest(rng);
        Blob out[2];
        int how = 0;
        bool searched = false, scanned = false, handled = false, listed = false, erased = false;
        unsigned keysAsked = 0, pushes = 0;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartEvent(side, false, true);
            std::mt19937 fill(seed * 3 + 4);
            LayRequest(fill, d);
            Blob &b = out[side];
            gProbe[0] = gSelf + 0x34 + 4 * (seed % 3), gProbe[1] = gSelf + 0x50 + 4 * (seed % 3);
            const int ended = UnderFp(b, d.fp, [&] {
                gThrowAt = d.throwAt;
                reinterpret_cast<void(__fastcall *)(void *, void *, int32_t, void *)>(gEvVt[10])(gSelf, nullptr, d.time,
                                                                                                 &gX[xRequest]);
            });
            gProbe[0] = gProbe[1] = nullptr;
            if (!side) {
                how = ended;
                searched = Called(gX[xList].id, 19);
                for (unsigned i = 0; i < kKeysIn; ++i) keysAsked += CallCount(gX[xKeyIn0 + i].id, 11);
                scanned = keysAsked != 0 || CallCount(gX[xList].id, 18) > (searched ? 0u : 1u);
                pushes = CallCount(gF[fKeys].id, 8) + CallCount(gX[xSelf].id, 1);
                handled = false;
                for (unsigned i = 0; i < kHandlers; ++i) handled |= Called(gX[xHandler0 + i].id, 0);
                listed = Called(gX[xHandlers].id, 4);
                erased = Called(gF[fKeys].id, 10);
            }
            DumpObject(b);
            DumpX(b);
            Events(b);
            EndSide(b);
        }
        const bool early = !d.clip || d.kind == 1 || !d.list || !d.listCount;
        if (how) paths.Hit(d.countsThrow ? 26 : 19);
        if (!d.clip) paths.Hit(0);
        else if (d.kind == 1) paths.Hit(1);
        else if (!d.list) paths.Hit(2);
        else if (!d.listCount) paths.Hit(3);
        if (!early && !how) {
            if (!d.handler && int32_t(d.handlerCount) <= 0) paths.Hit(4);
            else {
                paths.Hit(d.handler ? 5 : 6);
                paths.Hit(searched ? 7 : 8);
                paths.Hit(scanned ? 9 : 10);
                if (pushes) paths.Hit(11);
                if (keysAsked > pushes) paths.Hit(12);
                if (!erased) paths.Hit(14);
                if (erased && d.start == kNoStart) paths.Hit(15);
                if (listed) {
                    const unsigned n = int32_t(d.handlerCount) < 8 ? d.handlerCount : 8;
                    for (unsigned i = 0; i < n; ++i) {
                        if (d.seq[i] == kHandlers) paths.Hit(18);
                        else if (i && d.seq[i] == d.seq[i - 1]) paths.Hit(17);
                        else paths.Hit(16);
                    }
                }
                if (scanned && d.atLimit) paths.Hit(22);
                if (int32_t(d.keysCount) == 0x7fffffff && pushes) paths.Hit(24);
                if (scanned && d.index1 == d.index0) paths.Hit(27);
            }
        }
        if (scanned) {
            bool nan = false;
            for (unsigned i = 0; i < kKeysIn; ++i) nan |= std::isnan(std::bit_cast<double>(d.keyTimes[i]));
            nan |= std::isnan(std::bit_cast<double>(d.rate)) || std::isnan(std::bit_cast<double>(d.speed));
            if (nan) paths.Hit(13);
            if (std::bit_cast<double>(d.now) == double(std::bit_cast<float>(d.prev))) paths.Hit(23);
        }
        if (!early) paths.Hit(PcPath(d.fp) ? 21 : 20);
        if (d.pokeCount) paths.Hit(25);
        if (!how && d.aim == 1 && Called(gX[xQOwner].id, 56)) paths.Hit(28);
        if (!early && !how && scanned && d.aboveLimit) paths.Hit(29);
        (void)handled;
        if (!svcfx::Same(ctx, out[0], out[1], "update from request", seed)) return;
    }
    paths.Check(ctx, "update from request");
}

} // namespace
