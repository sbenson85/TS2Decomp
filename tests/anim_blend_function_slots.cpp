// The slots test for nGZSceneDBAnim::cBlendFunction2 (lane 261123c, real C++ inheritance): every slot of every table
// the object carries, called through the object's own vtables on an object each side builds itself: the original side
// with the image's constructor (the image's tables: its vtordisp thunks and bodies run, and the bodies' calls of their
// own slots go through the image's tables), ours with our compiler's constructor (the hook row's entry; our tables: our
// compiler's thunks and our overrides run, their own calls through our tables). The other tests call the face slots
// through the fixture's copies (the image's thunks, or stand-ins of them into the hook rows' adapters) and the bodies'
// own calls through logging pass-throughs; here the face's own slots (SetStart 4, GetWord 9, GetStart 10, GetPiece 27,
// Count 30: the image's shared bodies), the cIGZUnknown's AddRef and Release, and the primary slot 0 (the deleting
// destructor) are called as the game calls them too.
//
// Per trial a script (the same on both sides): an AddRef, then drawn calls: QueryInterface (iid 1, the function's,
// others, no out pointer), Release while the count stays above 0, and the face's 31 slots with drawn arguments (Read
// and Write on evfx fakes 0 and 1, Build with drawn parameters (its pieces from the stood-in framework), the list's
// setters with pieces of the fixture (never null: the queries call every listed piece), indices inside the vector); then
// the end: the object copied into a block of the case, and Releases until it is deleted (its deleting destructor, flag
// 1), or primary slot 0 called directly with flag 1 (freed) or 0 (kept). Not flag 4 (as tests/anim_blend_interval_slots
// .cpp: no caller passes it). Compared after each call: the answer (eax; al for the bools; st0 for the float slots, both
// halves; none for the void slots 3-8, whose eax the original leaves as its body happened to: not a narrowing, there is
// no output to compare), the out words, the object's words (our tables recorded as the image's: blfx::VtWord), the vector, the
// pieces; at the end the object (when kept), the pieces, the events (the pieces' and the streams' calls, the
// allocator's).
#include "anim_blend_function_fixture.h"

namespace {

using namespace bffx;

uint32_t Call(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0, uint32_t a2 = 0)
{
    void *const fn = vtfaces::SlotOf(face, slot);
    switch (args) {
    case 0: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *)>(fn)(face, nullptr);
    case 1: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t)>(fn)(face, nullptr, a0);
    case 2: return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t)>(fn)(face, nullptr, a0, a1);
    default:
        return reinterpret_cast<uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t)>(fn)(face, nullptr, a0,
                                                                                                        a1, a2);
    }
}
// A float slot: st0 as it comes back.
double CallFloat(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    void *const fn = vtfaces::SlotOf(face, slot);
    switch (args) {
    case 0: return reinterpret_cast<double(__fastcall *)(void *, void *)>(fn)(face, nullptr);
    case 1: return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t)>(fn)(face, nullptr, a0);
    default: return reinterpret_cast<double(__fastcall *)(void *, void *, uint32_t, uint32_t)>(fn)(face, nullptr, a0, a1);
    }
}
using BuildFn = uint32_t(__fastcall *)(void *, void *, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t,
                                       uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t);
void PushDouble(Blob &b, double v) { b.push_back(Hi(v)), b.push_back(Lo(v)); }

// Read's stream: fake 0's GetSint32 / GetUint32 / GetFloat32 store the script's next word.
uint32_t gScript[64];
unsigned gPos = 0;
uint32_t ReadWord(Fake *, unsigned, const uint32_t *a)
{
    Put(Ptr(a[0]), gScript[gPos++ % 64]);
    return 1;
}

constexpr unsigned kFloatSlots = (1u << 10) | (1u << 11) | (1u << 12) | (1u << 13) | (1u << 14) | (1u << 15) |
                                 (1u << 16) | (1u << 17) | (1u << 18) | (1u << 19) | (1u << 20) | (1u << 21) |
                                 (1u << 22) | (1u << 23) | (1u << 24);
enum Op : uint8_t { kAddRef, kQuery, kRelease, kSlot0, kOps = kSlot0 + kFunctionSlots };
enum Extra : unsigned { kOwnIid = kOps, kNoOut, kListed, kEndRelease, kEndFreed, kEndKept, kPaths };

struct Step {
    Op op;
    uint32_t a[13];
};

void DrawStep(std::mt19937 &rng, Step &s)
{
    for (uint32_t &w : s.a) w = 0;
    uint32_t *const a = s.a;
    switch (unsigned(s.op)) {
    case kQuery: {
        const uint32_t iids[] = {1, kIidFunction, 0, 2, kIidFunction ^ 1, 0x4b96aa0d};
        a[0] = rng() % 5 ? iids[rng() % std::size(iids)] : rng();
        a[1] = rng() % 6 == 0; // no out pointer
        break;
    }
    case kSlot0 + 0: // Read: the type, version, word, start, count (0..3), each piece's mode and three floats
        a[0] = rng() % 4 ? 1 : rng();
        a[1] = rng() % 4 ? 1 : rng();
        a[2] = rng() % 4;
        break;
    case kSlot0 + 2: // Build
        a[0] = rng() % 3 ? rng() % 8 : rng();
        a[1] = rng() % 3;
        for (unsigned i = 2; i < 5; ++i) a[i] = Bits(float(rng() % 200) / 100.0f);
        a[5] = Bits(float(1 + rng() % 400) / 50.0f), a[6] = Bits(float(1 + rng() % 400) / 50.0f);
        a[7] = rng() % 5 ? Bits(Float(a[5]) + Float(a[6]) + float(rng() % 400) / 20.0f) : kSentinel;
        a[8] = rng() % 2;
        a[9] = rng() % 2 ? 0 : Bits(float(1 + rng() % 100) / 50.0f), a[10] = rng() % 2 ? 0 : Bits(float(1 + rng() % 100) / 50.0f);
        a[11] = DrawBits(rng, 5), a[12] = DrawBits(rng, 5);
        break;
    case kSlot0 + 3: a[0] = rng(); break;                                                   // SetWord
    case kSlot0 + 4: case kSlot0 + 19: a[0] = DrawBits(rng); break;                         // SetStart, Evaluate
    case kSlot0 + 5: case kSlot0 + 29: a[0] = rng() % kPieces; break;                       // PushBack, IndexOf: a piece
    case kSlot0 + 6: a[0] = rng() % kPieces, a[1] = rng(); break;                           // Insert: the index later
    case kSlot0 + 7: case kSlot0 + 27: a[0] = rng(); break;                                 // Erase, GetPiece: likewise
    case kSlot0 + 24: case kSlot0 + 25: a[0] = DrawBits(rng), a[1] = DrawBits(rng); break; // Integral, Solve
    case kSlot0 + 26: a[0] = DrawMode(rng); break;                                          // FindMode
    case kSlot0 + 28: a[0] = DrawBits(rng), a[1] = rng(); break;                            // IndexAt
    default: break;
    }
}

DIFF_TEST(BlendFunction_Slots, 0xa1e270)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(0xa1e270),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cBlendFunction2_Constructor))};
    FunctionScope scope;
    static const char *const names[kPaths] = {
        "AddRef", "QueryInterface", "Release (kept)", "Read", "Write", "Build", "SetWord", "SetStart", "PushBack",
        "Insert", "Erase", "Clear", "GetWord", "GetStart", "End", "FadeInEnd", "FadeOutStart", "Length", "FadeIn",
        "FadeOut", "Mode4Duration", "Mode5Duration", "Evaluate", "FirstStart", "Peak", "LastEnd", "Mode5Start",
        "Integral", "Solve", "FindMode", "GetPiece", "IndexAt", "IndexOf", "Count", "own iid", "no out pointer",
        "two pieces or more", "deleted by Release", "slot 0 (1)", "slot 0 (0)"};
    Paths<kPaths> paths{names};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 5 + 3);
        Step steps[48];
        const unsigned count = 8 + rng() % 40;
        for (unsigned i = 0; i < count; ++i) {
            steps[i].op = i == 0 ? kAddRef : Op(rng() % kOps); // the first an AddRef: the count from 0 to 1
            DrawStep(rng, steps[i]);
        }
        uint32_t script[64];
        for (unsigned i = 0; i < 64; ++i) script[i] = i >= 5 && (i - 5) % 4 == 0 ? DrawMode(rng) : DrawBits(rng);
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartCase(side);
            std::mt19937 fill(seed * 7 + 9);
            FillObjects(fill);
            FillArea(fill);
            LayPieces(fill);
            Fake &in = gFakes[0], &o = gFakes[1];
            in.Set(8, "p", 0, &ReadWord), in.Set(9, "p", 0, &ReadWord), in.Set(12, "p", 0, &ReadWord);
            o.Set(8, "d", fill()), o.Set(9, "d", fill()), o.Set(12, "d", fill());
            uint8_t *const obj = Obj();
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](obj, nullptr, 1); });
            DumpObjects(b);
            uint8_t *const unknown = obj + cBlendFunction2::kUnknownOffset, *const face = obj + cBlendFunction2::kFaceOffset;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                const uint32_t *const a = s.a;
                const uint32_t size = VectorSize();
                Op op = s.op;
                if (op == kRelease && Word(obj + 8) < 2) op = kAddRef;
                // The vector's indices: none to take from an empty one (Erase and GetPiece do not check), at most 12
                // pieces listed.
                if ((op == kSlot0 + 7 || op == kSlot0 + 27) && size == 0) op = Op(kSlot0 + 30);
                if ((op == kSlot0 + 5 || op == kSlot0 + 6 || op == kSlot0 + 0 || op == kSlot0 + 2) && size >= 12)
                    op = Op(kSlot0 + 8);
                const unsigned slot = op - kSlot0;
                uint32_t r = 0;
                double f = 0;
                b.push_back(0x5200u | op);
                Put(gArea + 0x10, 0x5a5a5a5a);
                if (op == kSlot0 + 0) {
                    script[0] = a[0], script[1] = a[1], script[4] = a[2]; // the type, the version, the count
                    std::memcpy(gScript, script, sizeof(script));
                    gPos = 0;
                }
                Ended(b, [&] {
                    switch (unsigned(op)) {
                    case kAddRef: r = Call(unknown, 1, 0); break;
                    case kQuery:
                        Put(gArea, 0x5a5a5a5a);
                        r = Call(unknown, 0, 2, a[0], a[1] ? 0 : P(gArea)) & 0xff;
                        break;
                    case kRelease: r = Call(unknown, 2, 0); break;
                    case kSlot0 + 0: r = Call(face, 0, 1, P(&in)) & 0xff; break;
                    case kSlot0 + 1: r = Call(face, 1, 1, P(&o)) & 0xff; break;
                    case kSlot0 + 2:
                        r = reinterpret_cast<BuildFn>(vtfaces::SlotOf(face, 2))(face, nullptr, a[0], a[1], a[2], a[3], a[4],
                                                                                a[5], a[6], a[7], a[8], a[9], a[10],
                                                                                a[11], a[12]) &
                            0xff;
                        break;
                    case kSlot0 + 5: Call(face, 5, 1, P(&gPieces[a[0]])); break;
                    case kSlot0 + 6: Call(face, 6, 2, P(&gPieces[a[0]]), a[1] % (size + 1)); break;
                    case kSlot0 + 7: case kSlot0 + 27: r = Call(face, slot, 1, a[0] % size); break;
                    case kSlot0 + 25: r = Call(face, 25, 3, a[0], a[1], P(gArea + 0x10)) & 0xff; break;
                    case kSlot0 + 28: r = Call(face, 28, 2, a[0], a[1] % (size + 2)); break;
                    case kSlot0 + 29: r = Call(face, 29, 1, P(&gPieces[a[0]])); break;
                    default:
                        if (kFloatSlots >> slot & 1) f = CallFloat(face, slot, slot == 24 ? 2 : slot == 19 ? 1 : 0, a[0], a[1]);
                        else r = Call(face, slot, slot == 3 || slot == 4 || slot == 26 ? 1 : 0, a[0]);
                        break;
                    }
                });
                if (op >= kSlot0 + 3 && op <= kSlot0 + 8) r = 0; // the setters are void: eax is whatever they left
                b.push_back(slot == 26 || slot == 27 ? Rec(r) : r);
                PushDouble(b, f);
                if (op == kQuery) b.push_back(AreaWord(0));
                if (op == kSlot0 + 25) b.push_back(AreaWord(0x10));
                DumpObjects(b);
                DumpVector(b);
                DumpPieces(b);
                b.push_back(gNext);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && a[0] == kIidFunction) paths.Hit(kOwnIid);
                    if (op == kQuery && a[1]) paths.Hit(kNoOut);
                    if (op >= kSlot0 && size >= 2) paths.Hit(kListed);
                }
            }
            // The end, in a block of the case (a delete of it is recorded and freed).
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(::operator new(cBlendFunction2::kSize)); });
            std::memcpy(self, obj, cBlendFunction2::kSize);
            if (end == 0) {
                Ended(b, [&] {
                    uint8_t *const u = self + cBlendFunction2::kUnknownOffset;
                    while (Word(self + 8) > 1) b.push_back(Call(u, 2, 0));
                    b.push_back(Call(u, 2, 0));
                });
            } else {
                uint32_t r = 0;
                Ended(b, [&] { r = Call(self, 0, 1, end == 1 ? 1 : 0); });
                b.push_back(Rec(r));
                if (end == 2)
                    for (uint32_t i = 0; i < cBlendFunction2::kSize; i += 4) b.push_back(Rec(VtWord(Word(self + i))));
            }
            DumpPieces(b);
            Events(b);
            EndSide(b);
        }
        paths.Hit(kEndRelease + end);
        if (!svcfx::Same(ctx, out[0], out[1], "function slots", seed)) return;
    }
    paths.Check(ctx, "function slots");
}

} // namespace
