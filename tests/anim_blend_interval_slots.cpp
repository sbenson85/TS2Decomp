// The slots test for nGZSceneDBAnim::cBlendInterval (lane 261123a, real C++ inheritance): every slot of every table
// the object carries, called through the object's own vtables on an object each side builds itself: the original side
// with the image's constructor (the image's tables: its vtordisp thunks and bodies run), ours with our compiler's
// constructor (the hook row's entry; our tables: our compiler's thunks and our overrides run). The slots the other
// tests reach only as bodies (AddRef and Release 0x9d8e10 / 0x9d8ee0 and the face's SetMode, SetEnd, SetDuration, Mode,
// Start, End and Duration, the image's shared bodies; the face slots through their vtordisp thunks; Solve's call of
// its own slot 11 through our table; the primary slot 0, the deleting destructor) are called here as the game calls
// them.
//
// Per trial a script (the same on both sides): AddRef, QueryInterface (iid 1, the interval's, others, no out pointer),
// Release while the count stays above 0, the face's thirteen slots with drawn values; then the end: Releases until the
// object is deleted (its deleting destructor, flag 1: back to the pool), or primary slot 0 called directly with flag 1
// (pooled) or 0 (kept). Not the flag 4 (the image's global sized delete a bare ret; no caller passes it to this class,
// and our compiler's table would free through ours: the hook row's adapter keeps the image's answer, tested in
// tests/anim_blend_interval.cpp). Compared after each call: the answer (eax; al for the bools; st0 for the float slots,
// both halves), the out word, the object's words (our tables recorded as the image's: blfx::VtWord), the pool, and at
// the end the allocator's events.
#include "anim_blend_fixture.h"

namespace {

using namespace blfx;

// A slot of the vtable at `face` with 0-3 stack words: eax, or st0 for the float slots (as a double).
uint32_t Call(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(face, slot, args, a);
}
double CallFloat(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0, void *a2 = nullptr)
{
    void *const fn = vtfaces::SlotOf(face, slot);
    switch (args) {
    case 0: return reinterpret_cast<double(__fastcall *)(void *, void *)>(fn)(face, nullptr);
    case 1: return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t)>(fn)(face, nullptr, a0);
    case 2: return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t, uint32_t)>(fn)(face, nullptr, a0, a1);
    default:
        return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t, uint32_t, void *)>(fn)(face, nullptr, a0, a1,
                                                                                                    a2);
    }
}
void PushDouble(Blob &b, double v) { b.push_back(Hi(v)), b.push_back(Lo(v)); }

enum Op : uint8_t { kAddRef, kQuery, kRelease, kSetMode, kSetStart, kSetEnd, kSetDuration, kMode, kStart, kEnd,
                    kDuration, kIsConstant, kAnyNegative, kEvaluate, kIntegral, kSolve, kOps };

DIFF_TEST(BlendInterval_Slots, 0x9d8ee0)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(0xa1f9b0),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cBlendInterval_Constructor))};
    BlendScope scope;
    static const char *const names[] = {"AddRef",     "QueryInterface", "Release (kept)", "SetMode",  "SetStart",
                                        "SetEnd",     "SetDuration",    "Mode",           "Start",    "End",
                                        "Duration",   "IsConstant",     "AnyNegative",    "Evaluate", "Integral",
                                        "Solve",      "own iid",        "no out pointer", "Solve past D",
                                        "deleted by Release", "slot 0 (1)", "slot 0 (0)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 3 + 11);
        struct Step {
            Op op;
            uint32_t a, b;
        } steps[48];
        const unsigned count = 8 + rng() % 40;
        for (unsigned i = 0; i < count; ++i) {
            const Op op = i == 0 ? kAddRef : Op(rng() % kOps); // the first an AddRef: the count from 0 to 1
            uint32_t a = 0, b = 0;
            switch (op) {
            case kQuery: {
                const uint32_t iids[] = {kIidUnknown, kIidInterval, 0, 2, kIidInterval ^ 1, 0x4b96aa16};
                a = rng() % 5 ? iids[rng() % std::size(iids)] : rng();
                b = rng() % 6 == 0; // no out pointer
                break;
            }
            // drawn (normwords::Drawn): the mode word it sets is laid data, raw on both sides even when it falls inside a
            // live heap block on one side only (lane 261126ah: seed 300's 0x1846d7af, logged 0x80000807 on one side)
            case kSetMode: a = rng() % 3 ? rng() % 4 : Drawn(rng()); break;
            case kSetStart: case kSetEnd: case kSetDuration: case kEvaluate: a = DrawBits(rng); break;
            case kIntegral: case kSolve: a = DrawBits(rng), b = DrawBits(rng); break;
            default: break;
            }
            steps[i] = {op, a, b};
        }
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        bool pastD = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 9);
            FillObjects(fill);
            FillArea(fill);
            SetBlendPool(0x30, 0x1800, nullptr, MakeFreeList(fill, 1 + fill() % 2, 0x30));
            uint8_t *const obj = Obj();
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](obj, nullptr, 1); });
            DumpObjects(b);
            uint8_t *const unknown = obj + cBlendInterval::kUnknownOffset, *const face = obj + cBlendInterval::kFaceOffset;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                uint32_t r = 0;
                double f = 0;
                Op op = s.op;
                if (op == kRelease && Word(obj + 8) < 2) op = kAddRef;
                b.push_back(0x5100u | op);
                Put(gArea + 0x10, 0x5a5a5a5a);
                Ended(b, [&] {
                    switch (op) {
                    case kAddRef: r = Call(unknown, 1, 0); break;
                    case kQuery:
                        Put(gArea, 0x5a5a5a5a);
                        r = Call(unknown, 0, 2, s.a, s.b ? 0 : P(gArea)) & 0xff;
                        break;
                    case kRelease: r = Call(unknown, 2, 0); break;
                    case kSetMode: Call(face, 0, 1, s.a); break;
                    case kSetStart: Call(face, 1, 1, s.a); break;
                    case kSetEnd: Call(face, 2, 1, s.a); break;
                    case kSetDuration: Call(face, 3, 1, s.a); break;
                    case kMode: r = Call(face, 4, 0); break;
                    case kStart: f = CallFloat(face, 5, 0); break;
                    case kEnd: f = CallFloat(face, 6, 0); break;
                    case kDuration: f = CallFloat(face, 7, 0); break;
                    case kIsConstant: r = Call(face, 8, 0) & 0xff; break;
                    case kAnyNegative: r = Call(face, 9, 0) & 0xff; break;
                    case kEvaluate: f = CallFloat(face, 10, 1, s.a); break;
                    case kIntegral: f = CallFloat(face, 11, 2, s.a, s.b); break;
                    case kSolve: f = CallFloat(face, 12, 3, s.a, s.b, gArea + 0x10); break;
                    default: break;
                    }
                });
                b.push_back(r);
                PushDouble(b, f);
                if (op == kQuery) b.push_back(AreaWord(0));
                if (op == kSolve) b.push_back(Word(gArea + 0x10));
                DumpObjects(b);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && s.a == kIidInterval) paths.Hit(16);
                    if (op == kQuery && s.b) paths.Hit(17);
                    if (op == kSolve && f != 0) pastD = true;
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
            }
            DumpObjects(b);
            DumpBlendPool(b);
            Events(b);
            EndSide(b);
        }
        if (pastD) paths.Hit(18);
        paths.Hit(19 + end);
        if (!svcfx::Same(ctx, out[0], out[1], "interval slots", seed)) return;
    }
    paths.Check(ctx, "interval slots");
}

} // namespace
