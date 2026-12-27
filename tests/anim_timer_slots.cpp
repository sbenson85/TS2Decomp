// The slots tests for nGZSceneDBAnim::cAnimTimer and nTSSG::cCustomAnimTimer2 (lane 261123c, real C++ inheritance):
// every slot of every table the object carries, called through the object's own vtables on an object each side builds itself: the original side with
// the image's constructor (the image's tables: its vtordisp thunks and bodies run, and the bodies' calls of their own
// slots go through the image's tables), ours with our compiler's constructor (the hook row's
// entry; our tables: our compiler's thunks and our overrides run, their own calls through our tables). The other timer
// tests lay the object out with the fixture's fake tables and call the bodies directly; here they are called as the
// game calls them, on the real object.
//
// Per trial a script (the same on both sides): an AddRef, then drawn calls: QueryInterface (iid 1, the face's, others,
// no out pointer), Release while the count stays above 0, and the face's 19 slots with drawn arguments (listeners the
// fixture's four, callbacks its four; indices inside the vectors for RemoveListenerAt, RemoveCallbackAt, GetListener and
// GetCallback, which do not check; Reset's ticks near the wrap count one time in two, so that Update wraps and tells
// the listeners and callbacks; rates the fixture's; the stopwatch's times scripted, mostly rising by under 150 ms), and
// for cCustomAnimTimer2 the cICustomAnimTimer2 face's 8 slots (max step and max delta mostly near their defaults, the
// clamp 0, 1 or a drawn word, the override time 0 one time in two); then
// the end: Releases until the object is deleted (its deleting destructor, which tells each listener), or primary slot 0
// called directly with flag 1 (freed) or 0 (kept). Compared after each call: the answer (eax; al for the bools; st0 for
// GetRate, both halves; none for the void slots 0-3 and 5-8, whose eax the original leaves as its body happened to: not
// a narrowing, there is no output to compare), the out word, the object's words (our tables recorded as the image's:
// atfx::RangeRec), the vectors' items; at the end the object (when kept) and the events (the stopwatch's calls, the
// listeners', the callbacks', the deletes).
#include "anim_timer_fixture.h"

namespace {

using namespace atfx;

double CallFloat(void *face, unsigned slot)
{
    return reinterpret_cast<double(__fastcall *)(void *, void *)>(vtfaces::SlotOf(face, slot))(face, nullptr);
}
uint32_t Call(void *face, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(face, slot, args, a);
}

constexpr unsigned kFaceSlots = 19, kCustomSlots = 8;
enum Op : uint8_t { kAddRef, kQuery, kRelease, kSlot0, kCustom0 = kSlot0 + kFaceSlots, kAllOps = kCustom0 + kCustomSlots };
// The paths after the ops (cAnimTimer's ops end at kCustom0, cCustomAnimTimer2's at kAllOps).
enum Extra : unsigned { kOwnIid, kNoOut, kWrapped, kWrapTold, kEndRelease, kEndFreed, kEndKept, kExtras };
constexpr const char *kOpNames[kAllOps] = {
    "AddRef", "QueryInterface", "Release (kept)", "Start", "Stop", "Reset", "SetRate", "Update", "AddListener",
    "RemoveListenerAt", "AddCallback", "RemoveCallbackAt", "IsRunning", "GetRate", "GetTicks", "GetTime", "GetListener",
    "FindListener", "ListenerCount", "GetCallback", "FindCallback", "CallbackCount", "SetMaxStep", "SetMaxDelta",
    "SetClamp", "SetOverrideTime", "GetTotal", "GetCarry", "GetMaxStep", "GetMaxDelta"};
constexpr const char *kExtraNames[kExtras] = {"own iid",           "no out pointer",   "Update wrapped",
                                              "a wrap told listeners and callbacks", "deleted by Release", "slot 0 (1)",
                                              "slot 0 (0)"};
template <unsigned kOps> struct PathNames {
    const char *names[kOps + kExtras];
    PathNames()
    {
        for (unsigned i = 0; i < kOps; ++i) names[i] = kOpNames[i];
        for (unsigned i = 0; i < kExtras; ++i) names[kOps + i] = kExtraNames[i];
    }
};

struct Step {
    Op op;
    uint32_t a[2];
};

void DrawStep(std::mt19937 &rng, Step &s, int kind)
{
    s.a[0] = s.a[1] = 0;
    uint32_t *const a = s.a;
    switch (unsigned(s.op)) {
    case kQuery: {
        const uint32_t iids[] = {1, kTimerIid, 0, 2, kTimerIid ^ 1, kCustomIid};
        a[0] = kind && rng() % 4 == 0 ? kCustomIid : rng() % 5 ? iids[rng() % std::size(iids)] : rng();
        a[1] = rng() % 6 == 0; // no out pointer
        break;
    }
    case kSlot0 + 2: a[0] = rng() % 2 ? uint32_t(kWrap - 1 - int32_t(rng() % 300)) : uint32_t(SomeTicks(rng)); break;
    case kSlot0 + 3: a[0] = Bits(SomeRate(rng)); break;
    case kSlot0 + 5: case kSlot0 + 14: a[0] = rng() % 4; break;          // AddListener, FindListener: gLis[i]
    case kSlot0 + 7: case kSlot0 + 17: a[0] = rng() % 4; break;          // AddCallback, FindCallback: gCbs[i]
    case kSlot0 + 6: case kSlot0 + 8: case kSlot0 + 13: case kSlot0 + 16: a[0] = rng(); break; // the index later
    case kCustom0 + 0: a[0] = rng() % 2 ? 42 : rng() % 8 ? uint32_t(int32_t(rng() % 120) - 10) : rng(); break;
    case kCustom0 + 1: a[0] = rng() % 2 ? 200 : rng() % 8 ? uint32_t(int32_t(rng() % 300) - 10) : rng(); break;
    case kCustom0 + 2: a[0] = rng() % 3 ? rng() % 2 : rng(); break;
    case kCustom0 + 3: a[0] = rng() % 2 ? 0 : rng() % 2 ? rng() % 5000 : rng(); break;
    default: break;
    }
}

// kind 0 cAnimTimer, 1 cCustomAnimTimer2.
template <int kind> void TestSlots(difftest::Context &ctx)
{
    constexpr unsigned kOps = kind ? kAllOps : kCustom0;
    constexpr unsigned kPaths = kOps + kExtras;
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {
        ctx.Original<Ctor>(kind ? 0x2b7080 : 0xa24cf0),
        reinterpret_cast<Ctor>(const_cast<uint8_t *>(kind ? &nTSSG::AN_cCustomAnimTimer2_Constructor
                                                          : &nGZSceneDBAnim::AN_cAnimTimer_Constructor))};
    const Kind &k = kKinds[kind];
    const char *const test = kind ? "custom timer slots" : "timer slots";
    Scope scope;
    Stands stands;
    static const PathNames<kOps> names;
    Paths<kPaths> paths{names.names};
    static uint32_t outWord[2];
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed * 5 + 3);
        Step steps[64];
        const unsigned count = 8 + rng() % 56;
        for (unsigned i = 0; i < count; ++i) {
            // The first an AddRef (the count from 0 to 1); Update one in five after it, so the wraps come.
            steps[i].op = i == 0 ? kAddRef : rng() % 5 == 0 ? Op(kSlot0 + 4) : Op(rng() % kOps);
            DrawStep(rng, steps[i], kind);
        }
        Script s;
        uint32_t t = rng() % 3 ? 0 : rng();
        for (uint32_t &w : s.times) w = t = rng() % 6 ? t + rng() % 150 : rng();
        for (uint8_t &r : s.running) r = uint8_t(rng() % 3 ? rng() % 2 : rng());
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        unsigned wraps[2] = {};
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            BeginSide(k, gObj, s);
            svcfx::AddRange(outWord, sizeof(outWord), 0x13000000);
            gArmed = true;
            uint8_t *const obj = static_cast<uint8_t *>(NewStub(k.size)); // block 0
            gArmed = false;
            std::memset(obj, 0x5c, k.size); // the words no constructor writes: the same on both sides
            gSelf = obj;
            Blob &b = out[side];
            b.push_back(uint32_t(Ended([&] { ctors[side](obj, nullptr, 1); })));
            Dump(b, obj, k.size, k);
            uint8_t *const unknown = obj + k.unknown, *const face = obj + k.face, *const custom = obj + 0x88;
            for (unsigned i = 0; i < count; ++i) {
                const Step &st = steps[i];
                const uint32_t *const a = st.a;
                const uint32_t listeners = Count(obj + k.listeners), callbacks = Count(obj + k.callbacks);
                Op op = st.op;
                if (op == kRelease && Word(obj + kRefs) < 2) op = kAddRef;
                // The index slots take an index inside the vector (they do not check): none in an empty one.
                if ((op == kSlot0 + 6 || op == kSlot0 + 13) && listeners == 0) op = Op(kSlot0 + 15);
                if ((op == kSlot0 + 8 || op == kSlot0 + 16) && callbacks == 0) op = Op(kSlot0 + 18);
                // The allocator stub gives a side 8 blocks: the object's, the listeners' 4 (capacities 1 to 4) and the
                // callbacks' 3 (1 to 3); a removal keeps the capacity, so an Add after it may reuse the room.
                if ((op == kSlot0 + 5 && listeners >= 4) || (op == kSlot0 + 7 && callbacks >= 3)) op = Op(kSlot0 + 11);
                const unsigned slot = op - kSlot0;
                const unsigned wrapsBefore = gWraps;
                const int32_t ticksBefore = int32_t(Word(obj + k.ticks));
                uint32_t r = 0;
                double f = 0;
                outWord[0] = outWord[1] = 0x5a5a5a5a;
                const int how = Ended([&] {
                    switch (unsigned(op)) {
                    case kAddRef: r = Call(unknown, 1, 0); break;
                    case kQuery: r = Call(unknown, 0, 2, a[0], a[1] ? 0 : P(&outWord[0])) & 0xff; break;
                    case kRelease: r = Call(unknown, 2, 0); break;
                    case kSlot0 + 2: case kSlot0 + 3: Call(face, slot, 1, a[0]); break;
                    case kSlot0 + 5: case kSlot0 + 14: r = Call(face, slot, 1, P(&gLis[a[0]])); break;
                    case kSlot0 + 7: case kSlot0 + 17: r = Call(face, slot, 1, P(gCbs[a[0]])); break;
                    case kSlot0 + 6: case kSlot0 + 13: r = Call(face, slot, 1, a[0] % listeners); break;
                    case kSlot0 + 8: case kSlot0 + 16: r = Call(face, slot, 1, a[0] % callbacks); break;
                    case kSlot0 + 9: r = Call(face, 9, 0) & 0xff; break;
                    case kSlot0 + 10: f = CallFloat(face, 10); break;
                    case kCustom0 + 0: case kCustom0 + 1: case kCustom0 + 2: case kCustom0 + 3:
                        Call(custom, op - kCustom0, 1, a[0]);
                        break;
                    case kCustom0 + 4: case kCustom0 + 5: case kCustom0 + 6: case kCustom0 + 7:
                        r = Call(custom, op - kCustom0, 0);
                        break;
                    default: r = Call(face, slot, 0); break;
                    }
                });
                // The void slots (the face's 0-3 and 5-8, the custom face's 0-3): eax as they left it.
                if ((op >= kSlot0 && op <= kSlot0 + 8 && op != kSlot0 + 4) || (op >= kCustom0 && op < kCustom0 + 4)) r = 0;
                uint64_t fw;
                std::memcpy(&fw, &f, 8);
                b.push_back(0x5300u | op), b.push_back(uint32_t(how));
                b.push_back(Rec(r)), b.push_back(uint32_t(fw)), b.push_back(uint32_t(fw >> 32));
                b.push_back(Rec(outWord[0])), b.push_back(outWord[1]);
                Dump(b, obj, k.size, k);
                DumpVector(b, obj + k.listeners), DumpVector(b, obj + k.callbacks);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && a[0] == (kind ? kCustomIid : kTimerIid)) paths.Hit(kOps + kOwnIid);
                    if (op == kQuery && a[1]) paths.Hit(kOps + kNoOut);
                    const int32_t after = int32_t(Word(obj + k.ticks));
                    if (op == kSlot0 + 4 && ticksBefore >= kWrap - 400 && ticksBefore < kWrap && after >= 0 && after < 1000)
                        paths.Hit(kOps + kWrapped);
                    if (gWraps != wrapsBefore) paths.Hit(kOps + kWrapTold);
                }
            }
            wraps[side] = gWraps;
            if (end == 0) {
                uint32_t last = 0;
                const int how = Ended([&] {
                    while (Word(obj + kRefs) > 1) Call(unknown, 2, 0);
                    last = Call(unknown, 2, 0);
                });
                b.push_back(uint32_t(how)), b.push_back(last);
            } else {
                uint32_t r = 0;
                const int how = Ended([&] { r = Call(obj, 0, 1, end == 1 ? 1 : 0); });
                b.push_back(uint32_t(how)), b.push_back(Rec(r));
                if (end == 2) {
                    Dump(b, obj, k.size, k);
                    DumpVector(b, obj + k.listeners), DumpVector(b, obj + k.callbacks);
                }
            }
            Events(b);
            EndSide(b);
        }
        paths.Hit(kOps + kEndRelease + end);
        if (wraps[0] != wraps[1]) ctx.Fail("%s: seed %u: %u wraps against %u", test, seed, wraps[0], wraps[1]);
        if (!svcfx::Same(ctx, out[0], out[1], test, seed)) return;
    }
    paths.Check(ctx, test);
}

DIFF_TEST(AnimTimer_Slots, 0xa24cf0) { TestSlots<0>(ctx); }

DIFF_TEST(CustomAnimTimer2_Slots, 0x2b7080) { TestSlots<1>(ctx); }

} // namespace
