// The slots test for nGZSceneDBAnim::cEventKeyList (lane 261123k, real C++ inheritance): every slot of both tables the
// object carries, called through the object's own vtables on an object each side builds itself in a heap block: the
// original side with the image's constructor 0x9e1a30 (the image's tables: its vtordisp thunks and bodies run), ours
// with our compiler's constructor (the hook row's entry; our tables: our compiler's thunks and our overrides run). The
// slots the other tests reach only as the image's shared bodies (AddRef 0x9e0c84, Release 0x9e0ef2, GetAt 0x9e1b70 as
// slots 6 and 7, Count 0x9e1c82), the vtordisp thunks of every face slot, and the primary slot 0 (the deleting
// destructor) are called here as the game calls them. slotaudit lists no slot of the class's own; every slot of both
// tables is called anyway. The vbtable's words are compared too (ours must equal the image's).
//
// Per trial a script (the same on both sides): AddRef first (the count from 0 to 1), then drawn slots: QueryInterface
// (the iids it answers, others, no out pointer), AddRef, Release while the count stays above 1, Read (a fake reader of
// 0-4 keys, some null; a record string or none), GetTypeInfo, Write (a fake writer), slots 6 and 7 (an index in range),
// PushBack (a key fake or null), RemoveAt (in range), EraseFrom (0 to the count), Clear, Find (a key fake or null, a
// start), Count, and the primary's Append and Insert (0 to the count). The end: Releases until the object is deleted
// (the deleting destructor, flag 1: a sized delete), or primary slot 0 called directly with flag 1 or 0 (kept).
// Compared after each call: how it ended, the answer (eax; al for the bool; not for the slots the interface declares
// void: RemoveAt, EraseFrom, Clear), the out words, the object's words (our tables recorded as the image's:
// evfx::EventVtWord) and keys, the fakes' counts, and at the end the deletes and the allocator's events. One answer is
// left out (narrowing (b), an output the original does not determine): Insert's eax with a null key (the insert's
// leftover register; with a key it is the key's Release, compared). Fixture buffers start each side cleared.
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using nGZSceneDBAnim::cEventKeyList;

constexpr unsigned kFirstKey = 4, kKeyFakes = 8;
Fake *KeyFake(unsigned i) { return &gFakes[kFirstKey + i % kKeyFakes]; }

uint32_t Call(void *self, unsigned slot, unsigned args, uint32_t a0 = 0, uint32_t a1 = 0)
{
    const uint32_t a[2] = {a0, a1};
    return vtfaces::CallSlot(self, slot, args, a);
}

// The reader's slots (as tests/anim_events_list.cpp): 26 ReadTypeInfo, 10 the count, 24 ReadObject (scripted keys).
uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return 0x1234;
}
inline std::mt19937 gKeys;
uint32_t ReadObject(Fake *self, unsigned, const uint32_t *a)
{
    const uint32_t r = gKeys();
    Fake *const key = r % 5 == 0 ? nullptr : KeyFake(r);
    if (key) ++key->refs;
    PutP(Ptr(a[1]), key);
    return self->word[4];
}
// The writer's slots: 28 WriteTypeInfo (the record logged), 10 WriteUint32, 25 WriteObject.
uint32_t WriteInfo(Fake *self, unsigned, const uint32_t *a)
{
    const uint8_t *const record = static_cast<const uint8_t *>(Ptr(a[0]));
    const uint32_t s = Word(record);
    Ev(Rec(s)), Ev(Word(record + 4)), Ev(Word(record + 8));
    if (s) LogString(Ptr(s)), Ev(Word(static_cast<const uint8_t *>(Ptr(s)) + 0x1c));
    return self->word[0];
}

void DumpRecord(Blob &b, const uint8_t *record)
{
    b.push_back(Rec(Word(record))), b.push_back(Word(record + 4)), b.push_back(Word(record + 8));
    const uint32_t s = Word(record);
    if (s && Rec(s) != s)
        for (uint32_t i = 0; i < 0x20; i += 4) b.push_back(i == 0 ? Rec(Word(Ptr(s))) : Word(Ptr(s + i)));
}
// The vbtable the object carries: its words (ours must be the image's).
void DumpVbt(Blob &b, const uint8_t *self)
{
    const uint8_t *const vbt = static_cast<const uint8_t *>(Ptr(Word(self + 4)));
    b.push_back(Word(vbt)), b.push_back(Word(vbt + 4));
}

enum Op : uint8_t { kQuery, kAddRef, kRelease, kRead, kTypeInfo, kWrite, kKeyAt, kGetAt, kPushBack, kRemoveAt,
                    kEraseFrom, kClear, kFind, kCount, kAppend, kInsert, kOps };

DIFF_TEST(EventKeyList_Slots, 0x9e1a30)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(0x9e1a30),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventKeyList_Constructor))};
    Scope scope;
    static const char *const names[] = {"QueryInterface", "AddRef", "Release (kept)", "Read", "GetTypeInfo", "Write",
                                        "KeyAt (6)", "GetAt (7)", "PushBack", "RemoveAt", "EraseFrom", "Clear",
                                        "Find", "Count", "Append", "Insert", "own iid", "no out pointer", "null key",
                                        "found", "deleted by Release", "slot 0 (1)", "slot 0 (0)"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {1, 0x5b0aaa74, 0xbb427bfe, 0x5b42776d, 0, 0xbb427bff};
    for (uint32_t seed = 0; seed < 400; ++seed) {
        std::mt19937 rng(seed * 5 + 11);
        struct Step {
            Op op;
            uint32_t a, b, c;
            bool flag;
        } steps[48];
        const unsigned count = 6 + rng() % 42;
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            s.op = i == 0 ? kAddRef : Op(rng() % kOps);
            s.a = rng(), s.b = rng(), s.c = rng(), s.flag = rng() % 6 == 0;
        }
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::memset(gObj, 0, sizeof(gObj)), std::memset(gSrc, 0, sizeof(gSrc));
            std::memset(gArea, 0, sizeof(gArea)), std::memset(gText, 0, sizeof(gText));
            std::mt19937 fill(seed * 7 + 19);
            for (uint32_t i = 0; i < 0x200; i += 4) Put(gArea + i, Drawn(fill()));
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(0x80)); });
            for (uint32_t i = 0; i < 0x80; i += 4) Put(self + i, Drawn(fill()));
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](self, nullptr, 1); });
            DumpList(b, self);
            DumpVbt(b, self);
            void *const face = self + cEventKeyList::kFaceOffset;
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                Op op = s.op;
                const unsigned n = ListCount(self);
                if (op == kRelease && Word(self + 8) < 2) op = kAddRef;
                if ((op == kKeyAt || op == kGetAt || op == kRemoveAt) && !n) op = kCount;
                b.push_back(0x5100u | op);
                uint32_t r = 0;
                bool answer = true;
                Fake &other = gFakes[0], &string = gFakes[1];
                Fake *const key = s.flag ? nullptr : KeyFake(s.b);
                switch (op) {
                case kRead:
                    other.word[0] = s.c % 3 ? P(&string) : 0, other.word[1] = s.a, other.word[2] = s.a % 8;
                    other.word[4] = s.c;
                    other.Set(26, "p", 0, &ReadInfo);
                    other.Set(10, "", s.a % 5);
                    other.Set(24, "dp", 0, &ReadObject);
                    gKeys.seed(s.b);
                    break;
                case kWrite:
                    other.word[0] = s.a;
                    other.Set(28, "p", 0, &WriteInfo);
                    other.Set(10, "d", s.b);
                    other.Set(25, "p", s.c);
                    break;
                default: break;
                }
                Put(gArea + 0x1f0, 0x5a5a5a5a), Put(gArea + 0x1e0, 0x5a5a5a5a);
                Put(gArea + 0x1e4, 0x5a5a5a5a), Put(gArea + 0x1e8, 0x5a5a5a5a);
                Ended(b, [&] {
                    switch (op) {
                    case kQuery:
                        r = Call(face, 0, 2, iids[s.a % 6] ^ (s.a % 7 ? 0 : s.b), s.c % 6 ? P(gArea + 0x1f0) : 0) & 0xff;
                        break;
                    case kAddRef: r = Call(face, 1, 0); break;
                    case kRelease: r = Call(face, 2, 0); break;
                    case kRead: r = Call(face, 3, 1, P(&other)); break;
                    case kTypeInfo: r = Call(face, 4, 1, P(gArea + 0x1e0)); break;
                    case kWrite: r = Call(face, 5, 1, P(&other)); break;
                    case kKeyAt: r = Call(face, 6, 1, s.a % n); break;
                    case kGetAt: r = Call(face, 7, 1, s.a % n); break;
                    case kPushBack: r = Call(face, 8, 1, P(key)); break;
                    case kRemoveAt: Call(face, 9, 1, s.a % n), answer = false; break;
                    case kEraseFrom: Call(face, 10, 1, s.a % (n + 1)), answer = false; break;
                    case kClear: Call(face, 11, 0), answer = false; break;
                    case kFind: r = Call(face, 12, 2, P(key), s.c % 4 ? s.a % (n + 2) : 0); break;
                    case kCount: r = Call(face, 13, 0); break;
                    case kAppend: r = Call(self, 1, 1, P(key)); break;
                    case kInsert:
                        r = Call(self, 2, 2, P(key), s.a % (n + 1));
                        answer = key != nullptr; // narrowing (b): a null key's leftover eax
                        break;
                    default: break;
                    }
                });
                b.push_back(answer ? Rec(r) : 0);
                if (op == kQuery) b.push_back(Rec(Word(gArea + 0x1f0)));
                if (op == kTypeInfo) DumpRecord(b, gArea + 0x1e0);
                DumpList(b, self);
                DumpRefs(b);
                if (side == 0) {
                    paths.Hit(op);
                    if (op == kQuery && iids[s.a % 6] == 0xbb427bfe && s.a % 7) paths.Hit(16);
                    if (op == kQuery && !(s.c % 6)) paths.Hit(17);
                    if ((op == kPushBack || op == kAppend || op == kInsert || op == kFind) && !key) paths.Hit(18);
                    if (op == kFind && int32_t(r) >= 0) paths.Hit(19);
                }
            }
            if (end == 0) {
                Ended(b, [&] {
                    while (Word(self + 8) > 1) b.push_back(Call(face, 2, 0));
                    b.push_back(Call(face, 2, 0));
                });
            } else {
                uint32_t r = 0;
                Ended(b, [&] { r = Call(self, 0, 1, end == 1 ? 1 : 0); });
                b.push_back(Rec(r));
            }
            DumpRefs(b);
            for (uint32_t i = 0; i < 0x20; i += 4) // the vector's words are freed state
                if (i < 0xc || i >= 0x18) b.push_back(Rec(EventVtWord(Word(self + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(20 + end);
        if (!svcfx::Same(ctx, out[0], out[1], "list slots", seed)) return;
    }
    paths.Check(ctx, "list slots");
}

} // namespace
