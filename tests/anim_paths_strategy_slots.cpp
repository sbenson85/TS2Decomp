// The slots test for nGZSceneDBAnim::cPathStrategyLinear, cPathStrategyInPlace and cPathStrategyCubic (with their base
// cPathStrategy; lane 261123a, real C++ inheritance): every slot of every table each kind's object carries, called
// through the object's own vtables on an object each side builds itself: the original side with the image's
// constructor (the image's tables: its vtordisp thunks and bodies run), ours with our compiler's constructor (the hook
// row's entry; our tables: our compiler's thunks and our overrides run). The other strategy tests call the bodies
// through copies of the image's tables; here the slots the bodies call back through (the primary's StartDirection and
// EndDirection, the face's slots 5-8 from slots 1-4) are the object's own, as in the game, and the shared AddRef and
// Release (0x9f57f0 / 0x9f61b0) run behind the kinds' thunks.
//
// Per trial a script (the same on both sides): AddRef, QueryInterface (each iid the kind answers, others, no out
// pointer), Release while the count stays above 0, the primary's slots 1 and 2, the face's nine slots (Prepare on no
// path or a prepared one; 1-4 at a time over a scripted cIPath; 5-8 on a scripted item or none); then the end: Releases
// until the object is deleted (through its deleting destructor, flag 1), or primary slot 0 called directly with flag 1
// (deleted) or 0 (kept). Compared after each call: the answer (eax; al for the bools; st0 for heading and curvature),
// the out words, the object's words (our tables recorded as the image's: StrategyVtWord in tests/anim_paths_fixture.h),
// the singleton's global, and the events (every fake call with its arguments) and the allocator's deletes.
#include "anim_paths_fixture.h"
#include "sg/cPathStrategyCubic.h"
#include "sg/cPathStrategyInPlace.h"
#include "sg/cPathStrategyLinear.h"

namespace {

using namespace ptfx;
using namespace nGZSceneDBAnim;

struct SlotKind {
    const char *name;
    uint32_t size, ctor, unknownAt, faceAt, iid, global;
    bool cubic;
    const uint8_t *ours; // our compiler's constructor (the hook row's entry)
};
const SlotKind kSlotKinds[] = {
    {"linear strategy", cPathStrategyLinear::kSize, 0x9f3230, 0x10, 0x18, cPathStrategyLinear::kIid, 0x10f5d04, false,
     &AN_cPathStrategyLinear_Constructor},
    {"in place strategy", cPathStrategyInPlace::kSize, 0x9f4f60, 0x10, 0x18, cPathStrategyInPlace::kIid, 0x10f5d0c, false,
     &AN_cPathStrategyInPlace_Constructor},
    {"cubic strategy", cPathStrategyCubic::kSize, 0x9f3aa0, 0x1c, 0x24, cPathStrategyCubic::kIid, 0x10f5d08, true,
     &AN_cPathStrategyCubic_Constructor},
};
constexpr uint32_t kIidUnknown = 1, kIidStrategy = 0xbc1e2fea;

// The singletons' globals, restored after the test.
struct SlotScope : PathScope {
    uint32_t globals[3] = {*GameAddress<uint32_t>(0x10f5d04), *GameAddress<uint32_t>(0x10f5d0c),
                           *GameAddress<uint32_t>(0x10f5d08)};
    ~SlotScope()
    {
        *GameAddress<uint32_t>(0x10f5d04) = globals[0], *GameAddress<uint32_t>(0x10f5d0c) = globals[1];
        *GameAddress<uint32_t>(0x10f5d08) = globals[2];
    }
};

// ---- the fakes: the cIPath 0, its one waypoint 1, the waypoint's item 2 (a cIPathData face, its own cIGZUnknown
// through its vbptr), the item's cIPathDataCubic 3 (the cubic kind's slots ask the item for it) ----
constexpr unsigned kPath = 0, kWp = 1, kItem = 2, kData = 3;
double gLast = 0;
double __fastcall PathLast(Fake *self, void *)
{
    Dispatch(self, 22, nullptr, 0);
    return gLast;
}
double __fastcall ItemFraction(Fake *self, void *, uint32_t t)
{
    const uint32_t a[] = {t};
    Dispatch(self, 8, a, 1);
    return std::bit_cast<double>(uint64_t(self->word[3]) << 32 | self->word[2]);
}
// The item's QI: the data written and true for the cubic data's iid, else false (nothing written).
uint32_t ItemQuery(Fake *, unsigned, const uint32_t *a)
{
    if (a[0] != 0xbc38d2c6) return 0;
    *static_cast<void **>(Ptr(a[1])) = &gFakes[kData];
    return 1;
}
uint32_t gRec[3][4];
const float *__fastcall GetControl(Fake *self, void *, float *out, int32_t axis)
{
    const uint32_t a[] = {uint32_t(axis)};
    Dispatch(self, 1, a, 1);
    std::memcpy(out, gRec[uint32_t(axis) % 3], 16);
    return out;
}
void MakeSlotFakes(std::mt19937 &rng, int32_t count)
{
    MakeItems();
    Fake &path = gFakes[kPath], &wp = gFakes[kWp], &item = gFakes[kItem], &data = gFakes[kData];
    path.Set(16, "", uint32_t(count));
    path.table[9] = reinterpret_cast<void *>(&PathPosition);
    path.Set(7, "d", P(&wp));
    const int32_t befores[] = {-1, 0, 1, int32_t(uint32_t(count) - 1u)};
    path.Set(14, "dd", uint32_t(befores[rng() % 4]));
    path.table[22] = reinterpret_cast<void *>(&PathLast);
    path.Set(13, "p", rng() % 3);
    path.Set(24, "", 1); // prepared: Prepare's first test
    wp.Set(14, "dd", rng() % 3 ? 0u : 0xffffffffu);
    wp.Set(12, "d", P(&item));
    wp.Set(7, "", P(&path));
    wp.table[8] = reinterpret_cast<void *>(&WpGetPosition);
    item.Set(0, "dp", 0, &ItemQuery);
    item.Set(4, "", P(&wp));
    item.table[8] = reinterpret_cast<void *>(&ItemFraction);
    SetWide(item, WideNear(rng, DrawBits(rng)));
    const uint64_t fraction = std::bit_cast<uint64_t>(WideNear(rng, Bits(float(rng() % 1001) / 1000.0f)));
    item.word[2] = uint32_t(fraction), item.word[3] = uint32_t(fraction >> 32);
    data.table[1] = reinterpret_cast<void *>(&GetControl);
    data.Set(2, ""), data.noThrow[2] = true;
    for (auto &r : gRec)
        for (uint32_t &w : r) w = DrawBits(rng, 5);
    gPosN = 0, gPosCalls = 0;
}

// Path positions whose consecutive steps are never zero or NaN: x grows by 1/8 to 4 each waypoint, y and z drawn finite.
void StepPositions(std::mt19937 &rng)
{
    float x = float(int32_t(rng() % 200) - 100);
    for (unsigned i = 0; i < 64; ++i) {
        x += float(1 + rng() % 32) / 8.0f;
        gPathPos[i][0] = Bits(x);
        for (unsigned j = 1; j < 3; ++j) gPathPos[i][j] = Bits(float(int32_t(rng() % 4001) - 2000) / 16.0f);
    }
}

uint32_t Call(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0, uint32_t a2 = 0)
{
    const uint32_t a[3] = {a0, a1, a2};
    return vtfaces::CallSlot(face, slot, args, a);
}
double CallWide(void *face, unsigned slot, uint32_t a0, uint32_t a1)
{
    return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t, uint32_t)>(vtfaces::SlotOf(face, slot))(
        face, nullptr, a0, a1);
}

enum Op : uint8_t { kAddRef, kQuery, kRelease, kStart, kEnd, kPrepare, kPosition, kDirection, kHeading, kCurvature,
                    kItemPosition, kItemDirection, kItemSecond, kItemCurvature, kOps };

void TestSlots(difftest::Context &ctx, const SlotKind &k)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(k.ctor), reinterpret_cast<Ctor>(const_cast<uint8_t *>(k.ours))};
    SlotScope scope;
    static const char *const names[] = {"AddRef", "QueryInterface", "Release (kept)", "StartDirection", "EndDirection",
                                        "Prepare", "Position", "Direction", "Heading", "Curvature", "ItemPosition",
                                        "ItemDirection", "ItemSecondDerivative", "ItemCurvature", "own iid",
                                        "no out pointer", "deleted by Release", "slot 0 (1)", "slot 0 (0)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed * 3 + k.ctor);
        struct Step {
            Op op;
            uint32_t a, b;
        } steps[40];
        const unsigned count = 8 + rng() % 32;
        // Narrowing (b) for the Linear and InPlace kinds: their slot 6 answers false without writing for a path of
        // fewer than two waypoints or a zero (or NaN) step, and the base's Direction then copies its uninitialised
        // local out (Heading and Curvature read it too; Curvature also the second derivative's, false likewise): the
        // original's own answer follows its stack (shown by rerunning the original's side with the stack filled
        // otherwise: one waypoint, or a zero step, gave Heading -0, -0.785398 or 2.356194 and Curvature 0 or -0 by
        // fill pattern). This is narrowing (b) of the lane brief: outputs the original does not determine. Those kinds get two waypoints or more and steps never zero
        // (StepPositions); the other strategy tests cover the short paths and zero steps with scripted slots 5-8.
        const int32_t counts[] = {0, 1, 2, 3, 3, 5};
        const int32_t pathCount = k.cubic ? counts[rng() % std::size(counts)] : counts[2 + rng() % 4];
        const double last = WideNear(rng, Bits(float(1 + rng() % 400) / 8.0f));
        for (unsigned i = 0; i < count; ++i) {
            const Op op = i == 0 ? kAddRef : Op(rng() % kOps); // the first an AddRef: the count from 0 to 1
            uint32_t a = 0, b = 0;
            switch (op) {
            case kQuery: {
                const uint32_t iids[] = {kIidUnknown, kIidStrategy, k.iid, 0, 2, kIidStrategy ^ 1, 0x3c1e3416,
                                         0x3d110371, 0x7c27c50d};
                a = rng() % 5 ? iids[rng() % std::size(iids)] : rng();
                b = rng() % 6 == 0; // no out pointer
                break;
            }
            case kPrepare: a = rng() % 3 == 0; break; // no path
            case kPosition: case kDirection: case kHeading: case kCurvature:
                a = rng() % 4 ? Bits(float(last) * float(rng() % 1001) / 1000.0f) : DrawBits(rng);
                break;
            case kItemPosition: case kItemDirection: case kItemSecond: case kItemCurvature:
                a = rng() % 4 ? Bits(float(rng() % 1001) / 1000.0f) : DrawBits(rng);
                b = rng() % 6 == 0; // no item
                break;
            default: break;
            }
            steps[i] = {op, a, b};
        }
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 9), fakes(seed * 5 + 1), pos(seed * 11 + 3);
            FillArea(fill);
            if (k.cubic) DrawPathPositions(pos);
            else StepPositions(pos);
            DrawPositions(pos);
            MakeSlotFakes(fakes, pathCount);
            gLast = last;
            *GameAddress<uint32_t>(k.global) = 0;
            uint8_t *const obj = PlaceObject(fill, k.size);
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](obj, nullptr, 1); });
            DumpObject(b);
            uint8_t *const unknown = obj + k.unknownAt, *const face = obj + k.faceAt;
            float *const at = reinterpret_cast<float *>(gArea + 0x40);
            void *const path = &gFakes[kPath];
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                uint32_t r = 0;
                double f = 0;
                Op op = s.op;
                if (op == kRelease && Word(obj + 8) < 2) op = kAddRef;
                b.push_back(0x5200u | op);
                Ended(b, [&] {
                    switch (op) {
                    case kAddRef: r = Call(unknown, 1, 0); break;
                    case kQuery:
                        Put(gArea, 0x5a5a5a5a);
                        r = Call(unknown, 0, 2, s.a, s.b ? 0 : P(gArea)) & 0xff;
                        break;
                    case kRelease: r = Call(unknown, 2, 0); break;
                    case kStart: r = Rec(Call(obj, 1, 2, P(at), P(path))); break;
                    case kEnd: r = Rec(Call(obj, 2, 2, P(at), P(path))); break;
                    case kPrepare: Call(face, 0, 1, s.a ? 0 : P(path)); break;
                    case kPosition: r = Rec(Call(face, 1, 3, P(at), P(path), s.a)); break;
                    case kDirection: r = Rec(Call(face, 2, 3, P(at), P(path), s.a)); break;
                    case kHeading: f = CallWide(face, 3, P(path), s.a); break;
                    case kCurvature: f = CallWide(face, 4, P(path), s.a); break;
                    default: // the item slots 5-8
                        r = Call(face, 5 + (op - kItemPosition), 3, s.b ? 0 : P(&gFakes[kItem]), s.a, P(at)) & 0xff;
                        break;
                    }
                });
                b.push_back(r);
                PushDouble(b, f);
                if (op == kQuery) b.push_back(AreaWord(0));
                DumpArea(b, 0x40, 0x50);
                DumpObject(b);
                b.push_back(Rec(*GameAddress<uint32_t>(k.global)));
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && s.a == k.iid) paths.Hit(14);
                    if (op == kQuery && s.b) paths.Hit(15);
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
                if (!flag) DumpObject(b);
            }
            b.push_back(Rec(*GameAddress<uint32_t>(k.global)));
            Events(b);
            EndSide(b);
        }
        paths.Hit(16 + end);
        if (!svcfx::Same(ctx, out[0], out[1], k.name, seed)) return;
    }
    paths.Check(ctx, k.name);
}

} // namespace

DIFF_TEST(StrategyLinear_Slots, 0x9f3230) { TestSlots(ctx, kSlotKinds[0]); }
DIFF_TEST(StrategyInPlace_Slots, 0x9f4f60) { TestSlots(ctx, kSlotKinds[1]); }
DIFF_TEST(StrategyCubic_Slots, 0x9f3aa0) { TestSlots(ctx, kSlotKinds[2]); }
