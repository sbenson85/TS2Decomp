// The slots test for nGZSceneDBAnim::cPathData, cPathDataLinear and cPathDataCubic (lane 261123a, real C++
// inheritance): every slot of every table each kind's object carries, called through the object's own vtables on an
// object each side builds itself: the original side with the image's constructor (the image's tables: its vtordisp
// thunks and bodies run), ours with our compiler's constructor (the hook row's entry; our tables: our compiler's
// thunks and our overrides run). The slots the other tests reach only as bodies (AddRef and Release 0x9f57f0 / 0x9f61b0,
// SetWayPoint, SetStart, WayPoint and Start, the image's shared bodies; the kinds' face slots through their vtordisp
// thunks; the primary slot 0, the deleting destructor) are called here as the game calls them.
//
// Per trial a script (the same on both sides): AddRef, QueryInterface (each iid the kind answers, others, no out
// pointer), Release while the count stays above 0, the cIPathData face's nine slots (pairs appended until the vector
// grows, cleared, read back both ways), the cubic face's two; then the end: Releases until the object is deleted
// (through its deleting destructor, flag 1), or primary slot 0 called directly with flag 1 (deleted) or 0 (kept).
// Compared after each call: the answer (eax; al for QueryInterface; st0 for the float slots), the out pointer, the
// object's words (our tables recorded as the image's: PathDataVtWord in tests/anim_paths_fixture.h), the pairs, the
// cubic pool, and at the end the allocator's events and deletes.
#include "anim_paths_fixture.h"

namespace {

using namespace ptfx;
using nGZSceneDBAnim::cPathData;
using nGZSceneDBAnim::cPathDataCubic;
using nGZSceneDBAnim::cPathDataLinear;

struct SlotKind {
    const char *name;
    uint32_t size, ctor, unknownAt, faceAt, cubicAt; // cubicAt 0: no cubic face
    uint32_t iid;                                     // the kind's own interface (0: none)
    const uint8_t *ours;                              // our compiler's constructor (the hook row's entry)
};
const SlotKind kSlotKinds[] = {
    {"path data", cPathData::kSize, 0xa28590, 0x24, 0x2c, 0, 0, &nGZSceneDBAnim::AN_cPathData_Constructor},
    {"linear path data", cPathDataLinear::kSize, 0x9f6460, 0x24, 0x2c, 0, 0x1c38b79b,
     &nGZSceneDBAnim::AN_cPathDataLinear_Constructor},
    {"cubic path data", cPathDataCubic::kSize, 0x9f6690, 0x54, 0x5c, 0x68, 0xbc38d2c6,
     &nGZSceneDBAnim::AN_cPathDataCubic_Constructor},
};
constexpr uint32_t kIidUnknown = 1, kIidData = 0x3c3878c7;

// A slot of the vtable at `face` with 0-2 stack words: eax, or st0 for the float slots (as a double, both halves).
uint32_t Call(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(face, slot, args, a);
}
double CallFloat(void *face, unsigned slot, unsigned args, uint32_t a0 = 0)
{
    void *const fn = vtfaces::SlotOf(face, slot);
    if (args) return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t)>(fn)(face, nullptr, a0);
    return reinterpret_cast<double(__fastcall *)(void *, void *)>(fn)(face, nullptr);
}

enum Op : uint8_t { kAddRef, kQuery, kRelease, kSetWayPoint, kSetStart, kClear, kAppend, kWayPoint, kStart, kLastX,
                    kXAtY, kYAtX, kSetControl, kGetControl, kOps };

void TestSlots(difftest::Context &ctx, const SlotKind &k)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(k.ctor), reinterpret_cast<Ctor>(const_cast<uint8_t *>(k.ours))};
    PathScope scope;
    static const char *const names[] = {"AddRef",       "QueryInterface", "Release (kept)", "SetWayPoint", "SetStart",
                                        "Clear",        "Append",         "WayPoint",       "Start",       "LastX",
                                        "XAtY",         "YAtX",           "SetControl",     "GetControl",  "grown",
                                        "own iid",      "no out pointer", "deleted by Release", "slot 0 (1)",
                                        "slot 0 (0)"};
    Paths<std::size(names)> paths{names};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        std::mt19937 rng(seed * 3 + k.ctor);
        // The script: ops and their words, drawn once for both sides.
        struct Step {
            Op op;
            uint32_t a, b;
        } steps[48];
        const unsigned count = 8 + rng() % 40;
        for (unsigned i = 0; i < count; ++i) {
            Op op = i == 0 ? kAddRef : Op(rng() % kOps); // the first an AddRef: the count from 0 to 1
            if (!k.cubicAt && (op == kSetControl || op == kGetControl)) op = kAppend;
            uint32_t a = 0, b = 0;
            switch (op) {
            case kQuery: {
                const uint32_t iids[] = {kIidUnknown, kIidData, k.iid ? k.iid : kIidData, 0, 2, kIidData ^ 1,
                                         0x1c38b79b, 0xbc38d2c6};
                a = rng() % 5 ? iids[rng() % std::size(iids)] : rng();
                b = rng() % 6 == 0; // no out pointer
                break;
            }
            case kSetWayPoint: a = normwords::Drawn(rng()); break; // stored in the object and dumped
            case kSetStart: case kXAtY: case kYAtX: a = rng() % 4 ? DrawBits(rng) : EdgeBits(rng); break;
            case kAppend: a = rng() % 6 ? DrawBits(rng) : EdgeBits(rng), b = rng() % 6 ? DrawBits(rng) : EdgeBits(rng); break;
            case kSetControl: case kGetControl: a = rng() % 3, b = rng(); break;
            default: break;
            }
            steps[i] = {op, a, b};
        }
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        const uint32_t record[4] = {DrawBits(rng), DrawBits(rng), EdgeBits(rng), DrawBits(rng)};
        Blob out[2];
        bool grown = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::mt19937 fill(seed * 7 + 9);
            FillArea(fill);
            SetPathPool(kCubicPool, 0x70, 0x1000, nullptr, nullptr);
            uint8_t *const obj = PlaceObject(fill, k.size);
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](obj, nullptr, 1); });
            DumpObject(b);
            uint8_t *const unknown = obj + k.unknownAt, *const face = obj + k.faceAt;
            uint32_t capacity = 0;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                uint32_t r = 0;
                double f = 0;
                Op op = s.op;
                if (op == kRelease && Word(obj + 8) < 2) op = kAddRef;
                b.push_back(0x5100u | op);
                Ended(b, [&] {
                    switch (op) {
                    case kAddRef: r = Call(unknown, 1, 0); break;
                    case kQuery:
                        Put(gArea, 0x5a5a5a5a);
                        r = Call(unknown, 0, 2, s.a, s.b ? 0 : P(gArea)) & 0xff;
                        break;
                    case kRelease: r = Call(unknown, 2, 0); break;
                    case kSetWayPoint: Call(face, 0, 1, s.a); break;
                    case kSetStart: Call(face, 1, 1, s.a); break;
                    case kClear: Call(face, 2, 0); break;
                    case kAppend: Call(face, 3, 2, s.a, s.b); break;
                    case kWayPoint: r = Call(face, 4, 0); break;
                    case kStart: f = CallFloat(face, 5, 0); break;
                    case kLastX: f = CallFloat(face, 6, 0); break;
                    case kXAtY: f = CallFloat(face, 7, 1, s.a); break;
                    case kYAtX: f = CallFloat(face, 8, 1, s.a); break;
                    case kSetControl: Call(obj + k.cubicAt, 0, 2, s.a, P(record)); break;
                    case kGetControl: r = Call(obj + k.cubicAt, 1, 2, P(gArea), s.a); break;
                    default: break;
                    }
                });
                b.push_back(op == kGetControl ? Rec(r) : r);
                PushDouble(b, f);
                if (op == kQuery) b.push_back(AreaWord(0));
                if (op == kGetControl)
                    for (uint32_t w = 0; w < 16; w += 4) b.push_back(Word(gArea + w));
                DumpObject(b);
                DumpVector(b, obj + 0x14, false);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && k.iid && s.a == k.iid) paths.Hit(15);
                    if (op == kQuery && s.b) paths.Hit(16);
                    const uint32_t now = Word(obj + 0x1c) - Word(obj + 0x14);
                    if (op == kAppend && capacity && now != capacity) grown = true;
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
            DumpPathPool(b, kCubicPool);
            Events(b);
            EndSide(b);
        }
        if (grown) paths.Hit(14);
        paths.Hit(17 + end);
        if (!svcfx::Same(ctx, out[0], out[1], k.name, seed)) return;
    }
    if (!k.cubicAt) paths.hits[12] = paths.hits[13] = 40;
    if (!k.iid) paths.hits[15] = 40;
    paths.Check(ctx, k.name);
}

} // namespace

DIFF_TEST(PathData_Slots, 0x9f57f0) { TestSlots(ctx, kSlotKinds[0]); }
DIFF_TEST(PathDataLinear_Slots, 0x9f61b0) { TestSlots(ctx, kSlotKinds[1]); }
DIFF_TEST(PathDataCubic_Slots, 0x9f6690) { TestSlots(ctx, kSlotKinds[2]); }
