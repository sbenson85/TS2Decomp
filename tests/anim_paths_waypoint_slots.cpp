// The slots test for nGZSceneDBAnim::cWayPoint (lane 261123k, real C++ inheritance): every slot of every table the
// object carries, called through the object's own vtables on an object each side builds itself: the original side with
// the image's constructor (the image's tables: its vtordisp thunks and bodies run), ours with our compiler's
// constructor (the hook row's entry; our tables: our compiler's thunks and our overrides run). The slots the other tests
// reach only as bodies or not at all (AddRef and Release, the image's shared 0x9e14c4 / 0x9e169a; the face's getters and
// setters, shared bodies behind vtordisp thunks; ItemAt and Count; the primary slot 0, the deleting destructor) are
// called here as the game calls them, and ItemBefore reaches the object's own ItemAt and Count.
//
// Per trial a script (the same on both sides): AddRef, QueryInterface (iid 1, the waypoint's, others, no out pointer),
// Release while the count stays above 0, the face's sixteen slots (items added from eight counted fakes, removed, found,
// read back; ItemBefore against the items' wide floats); then the end: Releases until the object is deleted (through
// its deleting destructor, flag 1: the items released, the element back to the pool), or primary slot 0 called directly
// with flag 1 (pooled) or 0 (kept).
// Compared after each call: the answer (eax; al for QueryInterface; st0 for Time), the out words, the object's words
// (our tables recorded as the image's: WayPointVtWord in tests/anim_paths_fixture.h), the items, and at the end the
// pool, the fakes' calls (their AddRef / Release, SetWayPoint and Start) and the allocator's events.
// The script's indexes stay inside the items (RemoveItem and ItemAt with an index below the count; ItemBefore with a
// start of 0 or more): neither body checks them, and outside it reads past the vector into whatever the heap holds,
// which the original does not determine (tests/anim_paths_waypoint.cpp covers ItemBefore's negative start with stub
// items before the vector). An input range of this new test, stated here; no output is left out and no older test
// changed. Fixture buffers start each side cleared.
#include "anim_paths_fixture.h"

namespace {

using namespace ptfx;
using nGZSceneDBAnim::cWayPoint;

constexpr uint32_t kCtor = 0x9f2c60, kUnknownAt = 0x38, kFaceAt = 0x40;
constexpr uint32_t kIidUnknown = 1, kIidWayPoint = 0x3c1d30c7;
constexpr unsigned kItems = 8; // the fakes 0..7

uint32_t Call(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(face, slot, args, a);
}
double CallFloat(void *face, unsigned slot)
{
    return reinterpret_cast<double(__fastcall *)(void *, void *)>(vtfaces::SlotOf(face, slot))(face, nullptr);
}

enum Op : uint8_t { kAddRef, kQuery, kRelease, kSetOwner, kSetPosition, kSetKind, kSetTime, kSetWord, kAddItem,
                    kRemoveItem, kOwner, kGetPosition, kKind, kTime, kWord, kItemAt, kFindItem, kItemBefore, kCount,
                    kOps };

DIFF_TEST(WayPoint_Slots, 0x9f2c60)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(kCtor),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cWayPoint_Constructor))};
    PathScope scope;
    static const char *const names[] = {"AddRef",      "QueryInterface", "Release (kept)", "SetOwner",   "SetPosition",
                                        "SetKind",     "SetTime",        "SetWord",        "AddItem",    "RemoveItem",
                                        "Owner",       "GetPosition",    "Kind",           "Time",       "Word",
                                        "ItemAt",      "FindItem",       "ItemBefore",     "Count",      "own iid",
                                        "no out pointer", "found before the end", "grown", "deleted by Release",
                                        "slot 0 (1)",  "slot 0 (0)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed * 3 + kCtor);
        struct Step {
            Op op;
            uint32_t a, b;
        } steps[48];
        const unsigned count = 8 + rng() % 40;
        for (unsigned i = 0; i < count; ++i) {
            Op op = i == 0 ? kAddRef : Op(rng() % kOps); // the first an AddRef: the count from 0 to 1
            if (rng() % 4 == 0) op = kAddItem;           // items more often, so that the vector grows
            uint32_t a = 0, b = 0;
            switch (op) {
            case kQuery: {
                const uint32_t iids[] = {kIidUnknown, kIidWayPoint, 0, 2, kIidWayPoint ^ 1, 0x3c3878c7};
                a = rng() % 5 ? iids[rng() % std::size(iids)] : rng();
                b = rng() % 6 == 0; // no out pointer
                break;
            }
            case kSetOwner: case kSetKind: case kSetWord: a = normwords::Drawn(rng()); break; // stored in the object and dumped
            case kSetTime: a = rng() % 4 ? DrawBits(rng) : EdgeBits(rng); break;
            case kSetPosition: a = rng(); break; // the seed of the three words
            case kAddItem: a = rng() % kItems; break;
            case kRemoveItem: case kItemAt: a = rng(); break; // reduced below the count when called
            case kFindItem: a = rng() % (kItems + 2); break;  // kItems: null, kItems + 1: a fake never added (8)
            case kItemBefore: a = rng() % 3 ? DrawBits(rng) : EdgeBits(rng), b = rng() % 4 ? 0 : rng() % 6; break;
            default: break;
            }
            steps[i] = {op, a, b};
        }
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        double wide[kItems + 1];
        for (unsigned i = 0; i <= kItems; ++i) wide[i] = WideNear(rng, rng() % 5 ? DrawBits(rng) : EdgeBits(rng));
        Blob out[2];
        bool grown = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            MakeItems();
            for (unsigned i = 0; i <= kItems; ++i) SetWide(gFakes[i], wide[i]);
            std::mt19937 fill(seed * 7 + 9);
            FillArea(fill);
            SetPathPool(kWayPointPool, cWayPoint::kSize, 0x1000, nullptr, nullptr);
            uint8_t *const obj = PlaceObject(fill, cWayPoint::kSize);
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](obj, nullptr, 1); });
            DumpObject(b);
            uint8_t *const unknown = obj + kUnknownAt, *const face = obj + kFaceAt;
            uint32_t capacity = 0;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                uint32_t r = 0;
                double f = 0;
                Op op = s.op;
                const uint32_t items = (Word(obj + 0x2c) - Word(obj + 0x28)) / 4;
                if (op == kRelease && Word(obj + 8) < 2) op = kAddRef;
                if (!items && (op == kRemoveItem || op == kItemAt)) op = kAddItem;
                b.push_back(0x5100u | op);
                uint32_t position[3] = {normwords::Drawn(s.a), normwords::Drawn(s.a * 0x9e3779b9u), normwords::Drawn(~s.a)};
                Ended(b, [&] {
                    switch (op) {
                    case kAddRef: r = Call(unknown, 1, 0); break;
                    case kQuery:
                        Put(gArea, 0x5a5a5a5a);
                        r = Call(unknown, 0, 2, s.a, s.b ? 0 : P(gArea)) & 0xff;
                        break;
                    case kRelease: r = Call(unknown, 2, 0); break;
                    case kSetOwner: Call(face, 0, 1, s.a); break;
                    case kSetPosition: Call(face, 1, 1, P(position)); break;
                    case kSetKind: Call(face, 2, 1, s.a); break;
                    case kSetTime: Call(face, 3, 1, s.a); break;
                    case kSetWord: Call(face, 4, 1, s.a); break;
                    case kAddItem: Call(face, 5, 1, P(&gFakes[s.a % kItems])); break; // (a turned RemoveItem's too)
                    case kRemoveItem: Call(face, 6, 1, s.a % items); break;
                    case kOwner: r = Call(face, 7, 0); break;
                    case kGetPosition:
                        for (uint32_t w = 0; w < 16; w += 4) Put(gArea + w, 0x5a5a5a5a);
                        r = Call(face, 8, 1, P(gArea)) == P(gArea);
                        break;
                    case kKind: r = Call(face, 9, 0); break;
                    case kTime: f = CallFloat(face, 10); break;
                    case kWord: r = Call(face, 11, 0); break;
                    case kItemAt: r = Rec(Call(face, 12, 1, s.a % items)); break;
                    case kFindItem:
                        r = Call(face, 13, 1, s.a == kItems ? 0 : P(&gFakes[s.a]));
                        break;
                    case kItemBefore: r = Call(face, 14, 2, s.a, s.b); break;
                    case kCount: r = Call(face, 15, 0); break;
                    default: break;
                    }
                });
                b.push_back(r);
                PushDouble(b, f);
                if (op == kQuery) b.push_back(AreaWord(0));
                if (op == kGetPosition)
                    for (uint32_t w = 0; w < 16; w += 4) b.push_back(Word(gArea + w));
                DumpObject(b);
                DumpVector(b, obj + 0x28, true);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && s.a == kIidWayPoint) paths.Hit(19);
                    if (op == kQuery && s.b) paths.Hit(20);
                    if (op == kItemBefore && int32_t(r) + 1 < int32_t(items)) paths.Hit(21);
                    const uint32_t now = Word(obj + 0x30) - Word(obj + 0x28);
                    if (op == kAddItem && capacity && now != capacity) grown = true;
                    capacity = now;
                }
            }
            // The end.
            if (end == 0) {
                Ended(b, [&] {
                    while (Word(obj + 8) > 1) b.push_back(Call(unknown, 2, 0));
                    b.push_back(Call(unknown, 2, 0));
                });
            } else {
                const uint32_t flag = end == 1 ? 1 : 0;
                uint32_t r = 0;
                Ended(b, [&] { r = Call(obj, 0, 1, flag); });
                b.push_back(Rec(r));
            }
            DumpObject(b);
            DumpPathPool(b, kWayPointPool);
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        if (grown) paths.Hit(22);
        paths.Hit(23 + end);
        if (!svcfx::Same(ctx, out[0], out[1], "waypoint slots", seed)) return;
    }
    paths.Check(ctx, "waypoint slots");
}

} // namespace
