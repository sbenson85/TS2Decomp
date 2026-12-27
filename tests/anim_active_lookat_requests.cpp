// Differential tests for Advance's helpers over cActiveAnimLookAt's look-at list (src/sg/cActiveAnimLookAt.cpp, lane
// 261124b): UpdateRequests (0xa04a10) and LatestRequest (0xa04cc0). Fixture: tests/anim_active_lookat_fx.h (the
// object on gBuf, its vbtable's word 5 leading to kLook, the look-at requests kTarget + i with their word-2 faces).
//
// The fakes this file sets, each from the real object it stands for:
//   kLook        the object's cIActiveAnimLookAt face (cActiveAnimLookAt's): 6 RequestCount answers the drawn count (the
//                list's size); 4 RequestAt(i) answers a request, gFirst[i] the first time i is asked and gAgain[i] after
//                (UpdateRequests asks twice: the answers differ so the second ask shows); 1 RemoveRequestAt logged (the list
//                is not changed: the helpers read the count once).
//   kTarget+i    the look-at request's cIChoreoRequestLookAt face (cChoreoRequestLookAt): 14 LookState answers value[6]
//                (the getter of +0x11c, 0x262980).
//   kTargetFace+i  the request's cIChoreoRequest face (cChoreoRequest): 28 Node answers value[4] (kNode or null: the
//                getter of +0x0c), 2 Update(now) logged, 56 CanFade answers value[0] (a byte: the getter of +0xb0; the
//                words above it drawn), 35 StartTick value[3], 13 SetMode logged, 60 IsBusy value[4] (LatestRequest only).
//   kTargetUnk+i the request's cIGZUnknown (counted: LatestRequest's answer holds one reference).
// Narrowing (written down in the status entries): RequestAt never answers null. The image calls the answer's faces unchecked
// (a null element crashes it), and the list only ever holds the requests AddRequest was given (Advance's callers add the
// look's requests).
#include "anim_active_lookat_fx.h"

#include <cstring>

namespace {

using namespace lookfx;

constexpr unsigned kMaxList = 6;
int gFirst[kMaxList], gAgain[kMaxList];
unsigned gAsks[kMaxList];
uint32_t ListAt(svcfx::Obj *, uint32_t *a)
{
    const unsigned i = a[0] % kMaxList;
    const int request = gAsks[i]++ ? gAgain[i] : gFirst[i];
    return P(TargetPtr(request));
}

struct ListWorld {
    int32_t count;
    int first[kMaxList], again[kMaxList];
    bool node[kTargets];
    uint32_t canFade[kTargets], state[kTargets], startTick[kTargets], busy[kTargets];
};

ListWorld DrawList(std::mt19937 &rng)
{
    ListWorld w{};
    w.count = rng() % 10 == 0 ? -int32_t(rng() % 4) : int32_t(rng() % (kMaxList + 1));
    for (unsigned i = 0; i < kMaxList; ++i) w.first[i] = int(rng() % kTargets), w.again[i] = int(rng() % kTargets);
    for (unsigned t = 0; t < kTargets; ++t) {
        w.node[t] = rng() % 3 != 0;
        const uint32_t low = rng() % 3 ? rng() % 2 : rng() & 0xff;
        w.canFade[t] = (rng() % 2 ? rng() & 0xffffff00u : 0u) | low;
        w.state[t] = rng() % 6 ? uint32_t(cActiveAnimLookAt::kIdleState + int32_t(rng() % 9) - 1) : rng();
        // Start ticks: close together (ties), or any (the comparison is signed).
        w.startTick[t] = rng() % 3 ? rng() % 4 : rng();
        w.busy[t] = rng() % 2 ? rng() : 0;
    }
    return w;
}

void BuildListFakes(const ListWorld &w)
{
    std::memcpy(gFirst, w.first, sizeof(gFirst)), std::memcpy(gAgain, w.again, sizeof(gAgain));
    std::memset(gAsks, 0, sizeof(gAsks));
    F(kLook).Set(6, "", 0u, &Answer<6>);
    F(kLook).value[6] = uint32_t(w.count);
    F(kLook).Set(4, "d", 0u, &ListAt);
    F(kLook).Set(1, "d");
    for (unsigned t = 0; t < kTargets; ++t) {
        svcfx::Obj &look = F(kTarget + t);
        look.Set(14, "", 0u, &Answer<14>);
        look.value[6] = w.state[t];
        svcfx::Obj &request = F(kTargetFace + t);
        request.Set(2, "d"), request.Set(13, "d");
        request.Set(28, "", 0u, &Answer<28>), request.Set(56, "", 0u, &Answer<56>);
        request.Set(35, "", 0u, &Answer<35>), request.Set(60, "", 0u, &Answer<60>);
        request.value[0] = w.canFade[t], request.value[3] = w.startTick[t];
    }
}

void TestUpdateRequests(difftest::Context &ctx)
{
    using Fn = void(__thiscall *)(void *, int32_t);
    const Fn fns[2] = {ctx.Original<Fn>(0xa04a10), reinterpret_cast<Fn>(&cActiveAnimLookAtAdapters::UpdateRequests)};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"taken out", "updated", "an empty list", "taken out, then updated"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed);
        const Scene s = DrawScene(rng);
        const ListWorld w = DrawList(rng);
        const int32_t now = DrawTime(rng);
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            BuildListFakes(w);
            for (unsigned t = 0; t < kTargets; ++t) F(kTargetFace + t).value[4] = w.node[t] ? P(&F(kNode)) : 0;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { fns[side](gBuf, now); })));
            for (unsigned i = 0; i < kMaxList; ++i) b.push_back(gAsks[i]);
            Outcome(b);
            EndSide(b);
        }
        if (w.count <= 0) paths.Hit(2);
        bool removed = false;
        for (int32_t i = w.count - 1; i >= 0; --i) {
            if (!w.node[w.first[i]]) paths.Hit(0), removed = true;
            else paths.Hit(removed ? 3 : 1);
        }
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "update requests", seed)) return;
    }
    paths.Check(ctx, "update requests", 30);
}

// The answer's slot (the caller's local): drawn words before the call, the request after.
uint32_t gOutSlot[2];
void TestLatestRequest(difftest::Context &ctx)
{
    using Fn = void *(__thiscall *)(void *, void *);
    const Fn fns[2] = {ctx.Original<Fn>(0xa04cc0), reinterpret_cast<Fn>(&cActiveAnimLookAtAdapters::LatestRequest)};
    Scope scope;
    Stands stands;
    static const char *const names[] = {"cannot fade", "ending", "the first", "started later", "started earlier",
                                        "a tie", "none"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        std::mt19937 rng(seed + 50000);
        const Scene s = DrawScene(rng);
        const ListWorld w = DrawList(rng);
        const uint32_t junk = rng();
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartScene(s);
            BuildListFakes(w);
            for (unsigned t = 0; t < kTargets; ++t) F(kTargetFace + t).value[4] = w.busy[t];
            svcfx::AddRange(gOutSlot, sizeof(gOutSlot), kOutTag);
            gOutSlot[0] = junk, gOutSlot[1] = junk;
            void *result = nullptr;
            Blob &b = outcome[side];
            b.push_back(uint32_t(Ended([&] { result = fns[side](gBuf, gOutSlot); })));
            b.push_back(Norm(P(result))), b.push_back(Norm(gOutSlot[0])), b.push_back(gOutSlot[1]);
            for (unsigned i = 0; i < kMaxList; ++i) b.push_back(gAsks[i]);
            Outcome(b);
            EndSide(b);
        }
        int latest = -1;
        for (int32_t i = 0; i < w.count; ++i) {
            const int t = w.first[i];
            if (!(w.canFade[t] & 0xff)) {
                paths.Hit(0);
            } else if (int32_t(w.state[t]) >= cActiveAnimLookAt::kEndingState) {
                paths.Hit(1);
            } else if (latest < 0) {
                paths.Hit(2), latest = t;
            } else {
                const int32_t a = int32_t(w.startTick[t]), b = int32_t(w.startTick[latest]);
                if (t != latest) paths.Hit(a > b ? 3 : a < b ? 4 : 5);
                if (a >= b) latest = t;
            }
        }
        if (latest < 0) paths.Hit(6);
        if (!svcfx::Same(ctx, outcome[0], outcome[1], "latest request", seed)) return;
    }
    paths.Check(ctx, "latest request", 30);
}

} // namespace

DIFF_TEST(ActiveAnimLookAt_UpdateRequests, 0xa04a10) { TestUpdateRequests(ctx); }
DIFF_TEST(ActiveAnimLookAt_LatestRequest, 0xa04cc0) { TestLatestRequest(ctx); }
