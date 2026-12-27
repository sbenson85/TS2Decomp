// The slots test for nGZSceneDBAnim::cEventKey (lane 261123k, real C++ inheritance): every slot of both tables the
// object carries, called through the object's own vtables on an object each side builds itself: the original side with
// the image's constructor 0x9e12f0 (the image's tables: its vtordisp thunks and bodies run), ours with our compiler's
// constructor (the hook row's entry; our tables: our compiler's thunks and our overrides run). The face slots the other
// tests reach only as the image's shared bodies (AddRef 0x9e14c4, Release 0x9e169a, SetTime 0x9e1735, SetValue
// 0x2f472c, GetTime 0x9e1769, GetValue 0x2b6357), the vtordisp thunks of every face slot, and the primary slot 0 (the
// deleting destructor) are called here as the game calls them. slotaudit lists no slot of the class's own (both faces are
// new, their interface slots pure); every slot of both tables is called anyway.
// Narrowing: the fake GetGZStr answers a bool (ours returns bool, the original the whole eax); unobservable, since
// ReadKey
// overwrites the result with Release() when a name exists and Read is void.
//
// Per trial a script (the same on both sides): AddRef first (the count from 0 to 1), then drawn face slots: QueryInterface
// (the three iids it answers, others, no out pointer), AddRef, Release while the count stays above 1, Read (a fake
// reader; a record string or none), GetTypeInfo, Write (a fake writer), Clone (the copy dumped, then released through
// its own table: back to the pool), SetTime, SetValue, SetName (short, long, null), SetProperty, GetTime, GetValue,
// GetName and GetProperty (a fake out string). The end: Releases until the object is deleted (the deleting destructor,
// flag 1: back to the pool), or primary slot 0 called directly with flag 1 (pooled) or 0 (kept). Not the flag 4 (no
// caller passes it to this class; the hook row's adapter keeps the image's answer, tested in tests/anim_events_key.cpp).
// Compared after each call: how it ended, the answer (eax; al for the bool; st0 for GetTime, both halves), the out words,
// the object's words (our tables recorded as the image's: evfx::EventVtWord), the fakes' counts, the pool, and at the
// end the allocator's events. Fixture buffers start each side cleared (StartSide, then the drawn fill, alike).
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using nGZSceneDBAnim::cEventKey;

void PushDouble(Blob &b, double v)
{
    uint32_t w[2];
    std::memcpy(w, &v, 8);
    b.push_back(w[1]), b.push_back(w[0]);
}

double CallFloat(void *self, unsigned slot)
{
    return reinterpret_cast<double(__fastcall *)(void *, void *)>(vtfaces::SlotOf(self, slot))(self, nullptr);
}
uint32_t Call(void *self, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(self, slot, args, a);
}

// The reader's slots (as tests/anim_events_key.cpp): 26 ReadTypeInfo (the record from the fake's words), 11 ReadFloat,
// 9 ReadInt32, 22 ReadString (the text given to the string's FromChar, slot 4).
uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return self->word[3];
}
uint32_t ReadString(Fake *self, unsigned, const uint32_t *a)
{
    Slot<void>(Ptr(a[0]), 4, static_cast<const char *>(Ptr(self->word[4])));
    return self->word[5];
}
// The writer's slots: 28 WriteTypeInfo (the record logged), 11, 9, 24 WriteString (the string's text).
uint32_t WriteInfo(Fake *self, unsigned, const uint32_t *a)
{
    const uint8_t *const record = static_cast<const uint8_t *>(Ptr(a[0]));
    const uint32_t s = Word(record);
    Ev(Rec(s)), Ev(Word(record + 4)), Ev(Word(record + 8));
    if (s) LogString(Ptr(s)), Ev(Word(static_cast<const uint8_t *>(Ptr(s)) + 0x1c));
    return self->word[0];
}
uint32_t WriteString(Fake *self, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return self->word[1];
}
uint32_t OutCopy(Fake *, unsigned, const uint32_t *a)
{
    LogString(Ptr(a[0]));
    return 0;
}

// GetTypeInfo's record and its string block (a new cRZString).
void DumpRecord(Blob &b, const uint8_t *record)
{
    b.push_back(Rec(Word(record))), b.push_back(Word(record + 4)), b.push_back(Word(record + 8));
    const uint32_t s = Word(record);
    if (s && Rec(s) != s)
        for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(i == 0 ? Rec(Word(Ptr(s))) : Word(Ptr(s + i)));
}

enum Op : uint8_t { kQuery, kAddRef, kRelease, kRead, kTypeInfo, kWrite, kClone, kSetTime, kSetValue, kSetName,
                    kSetProperty, kGetTime, kGetValue, kGetName, kGetProperty, kOps };

std::string DrawName(std::mt19937 &rng) { return rng() % 4 ? DrawList(rng, 10) : DrawValue(rng); }

DIFF_TEST(EventKey_Slots, 0x9e12f0)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(0x9e12f0),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventKey_Constructor))};
    Scope scope;
    static const char *const names[] = {"QueryInterface", "AddRef", "Release (kept)", "Read", "GetTypeInfo", "Write",
                                        "Clone", "SetTime", "SetValue", "SetName", "SetProperty", "GetTime",
                                        "GetValue", "GetName", "GetProperty", "own iid", "no out pointer",
                                        "long name", "null name", "deleted by Release", "slot 0 (1)", "slot 0 (0)"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {1, 0x5b0aaa74, 0x5b42776d, 0xbb427bfe, 0, 0x5b42776c};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 3 + 17);
        struct Step {
            Op op;
            uint32_t a, b;
            bool flag;
            std::string text, text2;
        } steps[40];
        const unsigned count = 6 + rng() % 34;
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            s.op = i == 0 ? kAddRef : Op(rng() % kOps);
            s.a = s.b = 0, s.flag = false;
            switch (s.op) {
            case kQuery: s.a = rng() % 5 ? iids[rng() % std::size(iids)] : rng(), s.flag = rng() % 6 == 0; break;
            case kRead: s.a = normwords::Drawn(Bits(SomeFloat(rng))), s.b = normwords::Drawn(rng()), s.flag = rng() % 3 != 0, s.text = DrawName(rng); break;
            case kWrite: s.a = normwords::Drawn(rng()), s.b = normwords::Drawn(rng()); break;
            case kSetTime: s.a = normwords::Drawn(Bits(SomeFloat(rng))); break;
            case kSetValue: s.a = normwords::Drawn(rng() % 3 ? rng() % 200 - 100 : rng()); break; // GetValue returns it through Rec
            case kSetName: s.flag = rng() % 6 == 0, s.text = DrawName(rng); break;
            case kSetProperty: s.text = DrawKey(rng), s.text2 = DrawValue(rng), s.flag = rng() % 6 == 0; break;
            case kGetProperty: s.text = DrawKey(rng); break;
            default: break;
            }
        }
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        bool longName = false;
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::memset(gObj, 0, sizeof(gObj)), std::memset(gSrc, 0, sizeof(gSrc));
            std::memset(gArea, 0, sizeof(gArea)), std::memset(gText, 0, sizeof(gText));
            std::mt19937 fill(seed * 7 + 13);
            for (uint32_t i = 0; i < 0x80; i += 4) Put(gObj + i, Drawn(fill()));
            for (uint32_t i = 0; i < 0x200; i += 4) Put(gArea + i, Drawn(fill()));
            SetPool(0x3c, 0x3c * 3, nullptr, MakeFreeList(fill, 1 + fill() % 3, 0x3c));
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](gObj, nullptr, 1); });
            DumpKey(b, gObj);
            void *const face = gObj + cEventKey::kFaceOffset;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                Op op = s.op;
                if (op == kRelease && Word(gObj + 8) < 2) op = kAddRef;
                b.push_back(0x5100u | op);
                uint32_t r = 0;
                double f = 0;
                void *clone = nullptr;
                Fake &other = gFakes[1], &string = gFakes[2];
                switch (op) {
                case kRead:
                    std::memcpy(gText, s.text.c_str(), s.text.size() + 1);
                    other.word[0] = s.flag ? P(&string) : 0, other.word[1] = s.b, other.word[2] = s.b % 8;
                    other.word[3] = 0x1234, other.word[4] = P(gText),
                            other.word[5] = (s.b ^ 0x55) & 1; // GetGZStr answers a bool
                    other.Set(26, "p", 0, &ReadInfo);
                    other.SetFloat(11, Float(s.a));
                    other.Set(9, "", s.b);
                    other.Set(22, "p", 0, &ReadString);
                    break;
                case kWrite:
                    other.word[0] = s.a, other.word[1] = s.b;
                    other.Set(28, "p", 0, &WriteInfo);
                    other.Set(11, "d", s.a ^ 1);
                    other.Set(9, "d", s.b ^ 1);
                    other.Set(24, "p", 0, &WriteString);
                    break;
                case kGetProperty: other.Set(17, "p", 0, &OutCopy); break;
                case kSetName: std::memcpy(gText, s.text.c_str(), s.text.size() + 1); break;
                default: break;
                }
                Put(gArea + 0x1f0, 0x5a5a5a5a), Put(gArea + 0x1e0, 0x5a5a5a5a);
                Put(gArea + 0x1e4, 0x5a5a5a5a), Put(gArea + 0x1e8, 0x5a5a5a5a);
                Ended(b, [&] {
                    switch (op) {
                    case kQuery: r = Call(face, 0, 2, s.a, s.flag ? 0 : P(gArea + 0x1f0)) & 0xff; break;
                    case kAddRef: r = Call(face, 1, 0); break;
                    case kRelease: r = Call(face, 2, 0); break;
                    case kRead: r = Call(face, 3, 1, P(&other)); break;
                    case kTypeInfo: r = Call(face, 4, 1, P(gArea + 0x1e0)); break;
                    case kWrite: r = Call(face, 5, 1, P(&other)); break;
                    case kClone: r = Call(face, 6, 0), clone = Ptr(r); break;
                    case kSetTime: Call(face, 7, 1, s.a); break;
                    case kSetValue: Call(face, 8, 1, s.a); break;
                    case kSetName: Call(face, 9, 1, s.flag ? 0 : P(gText)); break;
                    case kSetProperty:
                        Call(face, 10, 2, P(s.text.c_str()), s.flag ? 0 : P(s.text2.c_str()));
                        break;
                    case kGetTime: f = CallFloat(face, 11); break;
                    case kGetValue: r = Call(face, 12, 0); break;
                    case kGetName: r = Call(face, 13, 0); break;
                    case kGetProperty: Call(face, 14, 2, P(s.text.c_str()), P(&other)); break;
                    default: break;
                    }
                });
                b.push_back(Rec(r));
                PushDouble(b, f);
                if (op == kQuery) b.push_back(Rec(Word(gArea + 0x1f0)));
                if (op == kTypeInfo) DumpRecord(b, gArea + 0x1e0);
                if (clone) {
                    // The copy, then through its own face table an AddRef and Releases until it is deleted (back to
                    // the pool).
                    DumpKey(b, static_cast<const uint8_t *>(clone) - cEventKey::kFaceOffset);
                    Ended(b, [&] {
                        b.push_back(Call(clone, 1, 0));
                        for (unsigned n = 0; n < 4; ++n) {
                            const uint32_t left = Call(clone, 2, 0);
                            b.push_back(left);
                            if (!left) break;
                        }
                    });
                }
                DumpKey(b, gObj);
                DumpRefs(b);
                DumpPool(b);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && s.a == 0x5b42776d) paths.Hit(15);
                    if (op == kQuery && s.flag) paths.Hit(16);
                    if (Word(gObj + 0x2c) > 15) longName = true;
                    if (op == kSetName && s.flag) paths.Hit(18);
                }
            }
            const bool stale = Word(gObj + 0x2c) > 15;
            if (end == 0) {
                Ended(b, [&] {
                    while (Word(gObj + 8) > 1) b.push_back(Call(face, 2, 0));
                    b.push_back(Call(face, 2, 0));
                });
            } else {
                uint32_t r = 0;
                Ended(b, [&] { r = Call(gObj, 0, 1, end == 1 ? 1 : 0); });
                b.push_back(Rec(r));
            }
            DumpKey(b, gObj, 0x3c, 0x38, stale);
            DumpRefs(b);
            DumpPool(b);
            Events(b);
            EndSide(b);
        }
        if (longName) paths.Hit(17);
        paths.Hit(19 + end);
        if (!svcfx::Same(ctx, out[0], out[1], "key slots", seed)) return;
    }
    paths.Check(ctx, "key slots");
}

} // namespace
