// The slots test for nGZSceneDBAnim::cLocoSet (lane 261123c, real C++ inheritance): every slot of every table the
// object carries, called through the object's own vtables on an object each side builds itself: the original side with
// the image's constructor (the image's tables: its vtordisp thunks and bodies run, and the bodies' calls of their own
// slots 5, 7, 14 and 15 go through the image's tables), ours with our compiler's constructor (the hook row's entry; our
// tables: our compiler's thunks and our overrides run, their own calls through our tables). The other tests call the
// bodies directly and the face's own slots through the fixture's copies; here they are called as the game calls them.
//
// Per trial a script (the same on both sides): an AddRef, then drawn calls: QueryInterface (iid 1, the set's, others,
// no out pointer), Release while the count stays above 0, and the face's 18 slots with drawn arguments (Add with the
// fixture's cycles, fakes 0..9, their kinds and float slots drawn; indices inside the vector for Erase, At and ValueAt,
// which do not check; the searches' bounds from just before the first to just past the last; IndexOf with a cycle or
// the fake face, never listed; WeightedTime's twenty weights in the area); then the end: Releases until the object is
// deleted (its deleting destructor), or primary slot 0 called directly with flag 1 (freed) or 0 (kept). Compared after
// each call: the answer (eax; al for the bools; st0 for the float slots, both halves; none for the void slots 0-3,
// whose eax the original leaves as its body happened to: not a narrowing, there is no output to compare), the out
// words, the object's words (our tables recorded as the image's: lcfx::VtWordTorn), the entries, the cycles' counts; at
// the end the object (when kept), the counts, the events (the cycles' calls, the allocator's).
#include "anim_loco_fixture.h"

namespace {

using namespace lcfx;

// A float slot: st0 as it comes back.
double CallFloat(void *face, unsigned slot, unsigned args, const uint32_t *a)
{
    void *const fn = vtfaces::SlotOf(face, slot);
    switch (args) {
    case 0: return reinterpret_cast<double(__fastcall *)(void *, void *)>(fn)(face, nullptr);
    case 1: return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t)>(fn)(face, nullptr, a[0]);
    default:
        return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t)>(fn)(
            face, nullptr, a[0], a[1], a[2], a[3]);
    }
}
uint32_t Call(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(face, slot, args, a);
}

constexpr unsigned kFaceSlots = 18;
constexpr unsigned kFloatSlots = (1u << 6) | (1u << 10) | (1u << 12) | (1u << 15) | (1u << 16);
enum Op : uint8_t { kAddRef, kQuery, kRelease, kSlot0, kOps = kSlot0 + kFaceSlots };
enum Extra : unsigned { kOwnIid = kOps, kNoOut, kListed, kEndRelease, kEndFreed, kEndKept, kPaths };

struct Step {
    Op op;
    uint32_t a[4];
};

void DrawStep(std::mt19937 &rng, Step &s)
{
    for (uint32_t &w : s.a) w = 0;
    uint32_t *const a = s.a;
    switch (unsigned(s.op)) {
    case kQuery: {
        const uint32_t iids[] = {1, nGZSceneDBAnim::cILocoSet::kIid, 0, 2, nGZSceneDBAnim::cILocoSet::kIid ^ 1, cLocoSet::kClassId};
        a[0] = rng() % 5 ? iids[rng() % std::size(iids)] : rng();
        a[1] = rng() % 6 == 0; // no out pointer
        break;
    }
    case kSlot0 + 0: a[0] = Drawn(rng()); break;                            // SetWord (stored in the object, dumped)
    case kSlot0 + 1: a[0] = rng() % 10, a[1] = DrawBits(rng, 3); break;     // Add: a cycle, a value
    case kSlot0 + 2: case kSlot0 + 5: case kSlot0 + 6: a[0] = rng(); break; // Erase, At, ValueAt: the index later
    case kSlot0 + 7: case kSlot0 + 8: a[0] = DrawKind(rng), a[1] = rng(); break; // FindNext, FindPrevious
    case kSlot0 + 9: // FindPose: the kind, heading, phase, the bound later
        // The heading within +-10 (quarter turns one in three) and the phase within 0..20, as in tests/anim_loco_set_add
        // .cpp's ranges: both bodies turn a heading by whole turns one at a time, so a huge one takes minutes.
        a[0] = rng() % 3 ? 6 + rng() % 2 : DrawKind(rng);
        a[1] = rng() % 3 ? Bits(float(int32_t(rng() % 20001) - 10000) / 1000.0f)
                         : Bits(float(int(rng() % 25) - 12) * 0.785398185f);
        a[2] = rng() % 3 ? Bits(float(rng() % 20001) / 1000.0f) : Bits(float(rng() % 41) * 0.5f);
        a[3] = rng();
        break;
    case kSlot0 + 10: a[0] = DrawKind(rng), a[1] = DrawBits(rng); break;              // Bracket
    case kSlot0 + 11: a[0] = rng() % 2 ? DrawKind(rng) : rng() % 8; break;            // FirstTwo (kind + 200)
    case kSlot0 + 13: a[0] = rng() % 11; break;                                       // IndexOf: a fake
    default: break;
    }
}

DIFF_TEST(LocoSet_Slots, 0xa0cd00)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(0xa0cd00),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cLocoSet_Constructor))};
    LocoScope scope;
    static const char *const names[kPaths] = {
        "AddRef", "QueryInterface", "Release (kept)", "SetWord", "Add", "Erase", "Clear", "GetWord", "At", "ValueAt",
        "FindNext", "FindPrevious", "FindPose", "Bracket", "FirstTwo", "WeightedTime", "IndexOf", "Count",
        "Longest100", "LongestStill", "AnyMoving", "own iid", "no out pointer", "two entries or more",
        "deleted by Release", "slot 0 (1)", "slot 0 (0)"};
    Paths<kPaths> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 5 + 1);
        Step steps[48];
        const unsigned count = 8 + rng() % 40;
        for (unsigned i = 0; i < count; ++i) {
            // The first an AddRef (the count from 0 to 1); Add one in three after it, so the vector fills.
            steps[i].op = i == 0 ? kAddRef : rng() % 3 == 0 ? Op(kSlot0 + 1) : Op(rng() % kOps);
            DrawStep(rng, steps[i]);
        }
        uint32_t weights[20];
        for (uint32_t &w : weights) w = rng() % 3 ? 0 : rng() % 2 ? Bits(float(rng() % 1000) / 500.0f) : DrawBits(rng);
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 fill(seed * 7 + 5), draw(seed * 3 + 2);
            StartLoco();
            MakeLocoFakes(draw, false);
            for (unsigned i = 0; i < kFakes; ++i) {
                SetKind(i, draw() % 4 ? DrawKind(draw) : 100 + draw() % 20);
                for (unsigned k = 0; k < 4; ++k) gLcSt[i][k] = DrawSt(draw);
            }
            ExtendSet();
            FillArea(fill);
            for (unsigned i = 0; i < 20; ++i) Put(gArea + 0x100 + 4 * i, weights[i]);
            uint8_t *const obj = PlaceObject(fill, kSetBytes);
            gSet = obj;
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](obj, nullptr, 1); });
            DumpSet(b, obj);
            uint8_t *const unknown = obj + cLocoSet::kUnknownOffset, *const face = obj + cLocoSet::kFaceOffset;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                const uint32_t *const a = s.a;
                const uint32_t size = SetSize();
                Op op = s.op;
                if (op == kRelease && Word(obj + 8) < 2) op = kAddRef;
                // Erase, At and ValueAt take an index inside the vector (they do not check): none in an empty one.
                if ((op == kSlot0 + 2 || op == kSlot0 + 5 || op == kSlot0 + 6) && size == 0) op = Op(kSlot0 + 14);
                if (op == kSlot0 + 1 && size >= 40) op = Op(kSlot0 + 3);
                const unsigned slot = op - kSlot0;
                uint32_t r = 0;
                double f = 0;
                b.push_back(0x5300u | op);
                for (uint32_t at = 0; at < 0x14; at += 4) Put(gArea + at, 0x5a5a5a5a);
                Ended(b, [&] {
                    switch (unsigned(op)) {
                    case kAddRef: r = Call(unknown, 1, 0); break;
                    case kQuery: r = Call(unknown, 0, 2, a[0], a[1] ? 0 : P(gArea + 0x10)) & 0xff; break;
                    case kRelease: r = Call(unknown, 2, 0); break;
                    case kSlot0 + 1: Call(face, 1, 2, P(&gFakes[a[0]]), a[1]); break;
                    case kSlot0 + 2: Call(face, 2, 1, a[0] % size); break;
                    case kSlot0 + 5: r = Rec(Call(face, 5, 1, a[0] % size)); break;
                    case kSlot0 + 6: {
                        const uint32_t w[1] = {a[0] % size};
                        f = CallFloat(face, 6, 1, w);
                        break;
                    }
                    case kSlot0 + 7: r = Call(face, 7, 2, a[0], a[1] % (size + 2) - 1); break;
                    case kSlot0 + 8: r = Call(face, 8, 2, a[0], a[1] % (size + 2)); break;
                    case kSlot0 + 9: {
                        const uint32_t w[6] = {a[0], a[1], a[2], P(gArea), P(gArea + 4), a[3] % (size + 2) - 1};
                        r = vtfaces::CallSlot(face, 9, 6, w);
                        break;
                    }
                    case kSlot0 + 10: {
                        const uint32_t w[4] = {a[0], a[1], P(gArea + 8), P(gArea + 0xc)};
                        f = CallFloat(face, 10, 4, w);
                        break;
                    }
                    case kSlot0 + 11: {
                        const uint32_t w[3] = {a[0], P(gArea + 8), P(gArea + 0xc)};
                        r = vtfaces::CallSlot(face, 11, 3, w) & 0xff;
                        break;
                    }
                    case kSlot0 + 12: {
                        const uint32_t w[1] = {P(gArea + 0x100)};
                        f = CallFloat(face, 12, 1, w);
                        break;
                    }
                    case kSlot0 + 13: r = Call(face, 13, 1, P(&gFakes[a[0]])); break;
                    case kSlot0 + 17: r = Call(face, 17, 0) & 0xff; break;
                    default:
                        if (kFloatSlots >> slot & 1) f = CallFloat(face, slot, 0, a);
                        else r = Call(face, slot, slot == 0 ? 1 : 0, a[0]);
                        break;
                    }
                });
                if (op >= kSlot0 && op <= kSlot0 + 3) r = 0; // the void slots: eax is whatever they left
                b.push_back(r);
                ptfx::PushDouble(b, f);
                DumpArea(b, 0, 0x14);
                DumpSet(b, obj);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && a[0] == nGZSceneDBAnim::cILocoSet::kIid) paths.Hit(kOwnIid);
                    if (op == kQuery && a[1]) paths.Hit(kNoOut);
                    if (op >= kSlot0 && size >= 2) paths.Hit(kListed);
                }
            }
            if (end == 0) {
                Ended(b, [&] {
                    while (Word(obj + 8) > 1) b.push_back(Call(unknown, 2, 0));
                    b.push_back(Call(unknown, 2, 0));
                });
            } else {
                uint32_t r = 0;
                Ended(b, [&] { r = Call(obj, 0, 1, end == 1 ? 1 : 0); });
                b.push_back(Rec(r));
                if (end == 2) DumpObject(b);
            }
            DumpRefs(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(kEndRelease + end);
        if (!svcfx::Same(ctx, out[0], out[1], "loco set slots", seed)) return;
    }
    paths.Check(ctx, "loco set slots");
}

} // namespace

// The status entries this test covers that the code above names only by slot (lane 261124t; guard.py looks for each
// RVA): 0xa0d2bd, face slot 10's vtordisp thunk fused with its body 0xa0d2d0, run on the original side.
