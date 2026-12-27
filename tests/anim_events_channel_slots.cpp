// The slots test for nGZSceneDBAnim::cEventChannel (lane 261123k, real C++ inheritance): every slot of the four tables
// the object carries (primary, persist face +0x20, channel face +0x28, key list face +0x30), called through the
// object's own vtables on an object each side builds itself in a heap block: the original side with the image's
// constructor 0x9e2290 (the image's tables: its vtordisp thunks and bodies run), ours with our compiler's constructor
// (the hook row's entry; our tables: our compiler's thunks and our overrides run). slotaudit lists six slots of the
// class's own: primary 0 (the deleting destructor 0x9e2390) and the key list face's 0 (QueryInterface 0x9e2b00), 3
// (Read 0x9e2b90), 4 (GetTypeInfo 0x9e2ce0), 5 (Write 0x9e2db0) and 8 (AddKey 0x9e23d0): each is called here through
// the key list face as well as through the persist and channel faces. The slots the other tests reach only as the
// image's shared bodies (AddRef, Release, KeyAt/GetAt, Count, SetOwner 0x9d8f10, GetOwner 0x9d5513), the list's own
// bodies as a channel inherits them, and every vtordisp thunk are called here as the game calls them. The vbtable's
// words are compared too (ours must equal the image's).
//
// Per trial a script (the same on both sides): AddRef first (the count from 0 to 1), then drawn (face, slot) pairs:
// slots 0-5 on any of the three faces (QueryInterface with the iids it answers, others, no out pointer; AddRef; Release
// while the count stays above 1; Read of 0-4 keys, a record string or none; GetTypeInfo; Write), the persist face's 6
// (the owner's root), the channel and key list faces' 6-13 (indices in range, a key fake, a start), the channel face's
// 14-22 (the persist face, SetOwner to an owner or none, GetOwner, the five searches with drawn times, values, key
// names, texts, numbers, starts and reverse words), and the primary's Append and Insert (0 to the count). Keys are
// never null here (AddKey and the searches read each key). The end: Releases until the object is deleted (the deleting
// destructor, flag 1: a sized delete), or primary slot 0 called directly with flag 1 or 0 (kept). Compared after each
// call: how it ended, the answer (eax; al for the bool; not for the slots the interfaces declare void: RemoveAt,
// EraseFrom, Clear, SetOwner), the out words, the object's words (our tables recorded as the image's:
// evfx::EventVtWord) and keys, the fakes' counts, and at the end the deletes and the allocator's events. No output is
// left out. Fixture buffers start each side cleared.
#include "anim_events_fixture.h"

namespace {

using namespace evfx;
using namespace evfx::chan;

uint32_t Call(void *self, unsigned slot, unsigned args, std::initializer_list<uint32_t> words = {})
{
    uint32_t a[7] = {};
    unsigned i = 0;
    for (uint32_t w : words) a[i++] = w;
    return vtfaces::CallSlot(self, slot, args, a);
}

uint32_t ReadInfo(Fake *self, unsigned, const uint32_t *a)
{
    uint8_t *const info = static_cast<uint8_t *>(Ptr(a[0]));
    Put(info, self->word[0]), Put(info + 4, self->word[1]), Put(info + 8, self->word[2]);
    return 0x1234;
}
inline std::mt19937 gKeys;
uint32_t ReadObject(Fake *self, unsigned, const uint32_t *a)
{
    Fake *const key = KeyFake(gKeys());
    ++key->refs;
    PutP(Ptr(a[1]), key);
    return self->word[4];
}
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
// The channel's words (0x34 bytes; the rest of the block is never written), its keys, the fakes' counts.
void DumpChan(Blob &b, const uint8_t *self)
{
    DumpList(b, self);
    for (uint32_t i = 0x20; i < cEventChannel::kSize; i += 4) b.push_back(Rec(EventVtWord(Word(self + i))));
    DumpRefs(b);
}
void DumpVbt(Blob &b, const uint8_t *self)
{
    const uint8_t *const vbt = static_cast<const uint8_t *>(Ptr(Word(self + 4)));
    for (uint32_t i = 0; i < 0x10; i += 4) b.push_back(Word(vbt + i));
}

constexpr unsigned kFaceSlots[4] = {3, 7, 23, 14}; // primary, persist, channel, key list
constexpr uint32_t kFaceAt[4] = {0, 0x20, 0x28, 0x30};

DIFF_TEST(EventChannel_Slots, 0x9e2290)
{
    using Ctor = void *(__fastcall *)(void *, void *, uint32_t);
    const Ctor ctors[2] = {ctx.Original<Ctor>(0x9e2290),
                           reinterpret_cast<Ctor>(const_cast<uint8_t *>(&nGZSceneDBAnim::AN_cEventChannel_Constructor))};
    Scope scope;
    // paths 0-2 the primary's slots 0-2, 3-9 the persist face's, 10-32 the channel face's, 33-46 the key list face's
    static const char *const names[] = {
        "primary 0", "primary 1 Append", "primary 2 Insert", "persist 0", "persist 1", "persist 2", "persist 3",
        "persist 4", "persist 5", "persist 6 owner root", "channel 0", "channel 1", "channel 2", "channel 3",
        "channel 4", "channel 5", "channel 6", "channel 7", "channel 8 AddKey", "channel 9", "channel 10",
        "channel 11", "channel 12", "channel 13", "channel 14", "channel 15", "channel 16 SetOwner",
        "channel 17 GetOwner", "channel 18", "channel 19", "channel 20", "channel 21", "channel 22", "list 0",
        "list 1", "list 2", "list 3", "list 4", "list 5", "list 6", "list 7", "list 8 AddKey", "list 9", "list 10",
        "list 11", "list 12", "list 13", "deleted by Release", "slot 0 (1)", "slot 0 (0)", "an owner's root",
        "a search found"};
    Paths<std::size(names)> paths{names};
    static const uint32_t iids[] = {0xbb11a53e, 0xfb426c63, 1, 0x5b0aaa74, 0xbb427bfe, 0, 0xbb427bff};
    for (uint32_t seed = 0; seed < 500; ++seed) {
        std::mt19937 rng(seed * 3 + 23);
        KeyDraw keys;
        keys.Draw(rng);
        struct Step {
            uint8_t face, slot;
            uint32_t a, b, c, d;
            float time;
            std::string key, text;
        } steps[56];
        const unsigned count = 8 + rng() % 48;
        for (unsigned i = 0; i < count; ++i) {
            Step &s = steps[i];
            s.face = i == 0 ? 2 : uint8_t(rng() % 4);
            s.slot = i == 0 ? 1 : uint8_t(rng() % kFaceSlots[s.face]);
            if (s.face == 0 && s.slot == 0) s.slot = 1 + rng() % 2;
            s.a = rng(), s.b = rng(), s.c = rng(), s.d = rng();
            s.time = rng() % 3 ? keys.time[rng() % kKeyFakes] : kTimes[rng() % std::size(kTimes)];
            s.key = DrawKey(rng);
            s.text = kProps[rng() % std::size(kProps)];
        }
        const unsigned end = rng() % 3; // 0 Releases, 1 slot 0 with flag 1, 2 with flag 0
        const uint32_t root = rng(), lead = 4 * (rng() % 8);
        Blob out[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            StartSide();
            std::memset(gObj, 0, sizeof(gObj)), std::memset(gSrc, 0, sizeof(gSrc));
            std::memset(gArea, 0, sizeof(gArea)), std::memset(gText, 0, sizeof(gText));
            gChannelLaidAt = nullptr;
            std::mt19937 fill(seed * 7 + 29);
            for (uint32_t i = 0; i < 0x200; i += 4) Put(gArea + i, Drawn(fill()));
            // The owner gSrc (as tests/anim_events_channel_life.cpp): its vbptr to gVbt[3], whose word 1 leads to
            // fake 2 (slot 6 the root).
            for (uint32_t i = 0; i < 0x40; i += 4) Put(gSrc + i, Drawn(fill()));
            gVbt[3][0] = 0, gVbt[3][1] = int32_t(P(&gFakes[2]) - P(gSrc + 4)), gVbt[3][2] = int32_t(lead);
            PutP(gSrc + 4, gVbt[3]);
            gFakes[2].Set(6, "", root);
            keys.Set();
            uint8_t *self = nullptr;
            Building([&] { self = static_cast<uint8_t *>(NewStub(0x80)); });
            for (uint32_t i = 0; i < 0x80; i += 4) Put(self + i, Drawn(fill()));
            Blob &b = out[side];
            Ended(b, [&] { ctors[side](self, nullptr, 1); });
            DumpChan(b, self);
            DumpVbt(b, self);
            for (unsigned i = 0; i < count; ++i) {
                const Step &s = steps[i];
                unsigned face = s.face, slot = s.slot;
                const unsigned n = ListCount(self);
                if (face && slot == 2 && Word(self + 8) < 2) slot = 1;
                if (face >= 2 && (slot == 6 || slot == 7 || slot == 9) && !n) slot = 13;
                b.push_back(0x5100u | face << 5 | slot);
                void *const at = self + kFaceAt[face];
                const uint32_t key = P(KeyFake(s.b));
                Fake &other = gFakes[0], &string = gFakes[1];
                if (slot == 3 && face) {
                    other.word[0] = s.c % 3 ? P(&string) : 0, other.word[1] = s.a, other.word[2] = s.a % 8;
                    other.word[4] = s.c;
                    other.Set(26, "p", 0, &ReadInfo);
                    other.Set(10, "", s.a % 5);
                    other.Set(24, "dp", 0, &ReadObject);
                    gKeys.seed(s.b);
                } else if (slot == 5 && face) {
                    other.word[0] = s.a;
                    other.Set(28, "p", 0, &WriteInfo);
                    other.Set(10, "d", s.b);
                    other.Set(25, "p", s.c);
                }
                std::memcpy(gText, s.key.c_str(), s.key.size() + 1);
                std::memcpy(gText + 0x100, s.text.c_str(), s.text.size() + 1);
                Put(gArea + 0x1f0, 0x5a5a5a5a), Put(gArea + 0x1e0, 0x5a5a5a5a);
                Put(gArea + 0x1e4, 0x5a5a5a5a), Put(gArea + 0x1e8, 0x5a5a5a5a);
                const uint32_t value = s.c % 5 ? keys.value[s.c % kKeyFakes] : s.c % 4;
                const uint32_t rev = s.d % 3 ? s.d & 0xffffff00u : s.d | 1; // the bool's low byte only
                // FirstAfter and FirstAtOrAfter read the start as unsigned: in range or past the end only.
                const uint32_t timeStart = s.a % (n + 3);
                // A negative start only in reverse (forward, the original reads the keys before the vector: covered
                // by tests/anim_events_channel.cpp, whose vector has keys there).
                const int32_t start = s.d % 5 == 0 && (rev & 1) ? -1 - int32_t(s.a % 3) : int32_t(s.a % (n + 3));
                uint32_t r = 0;
                bool answer = true;
                Ended(b, [&] {
                    if (face == 0) {
                        r = slot == 1 ? Call(at, 1, 1, {key}) : Call(at, 2, 2, {key, s.a % (n + 1)});
                        return;
                    }
                    switch (slot) {
                    case 0: {
                        const uint32_t iid = s.a % 8 ? iids[s.a % std::size(iids)] : s.b;
                        r = Call(at, 0, 2, {iid, s.c % 6 ? P(gArea + 0x1f0) : 0}) & 0xff;
                        break;
                    }
                    case 1:
                    case 2: r = Call(at, slot, 0); break;
                    case 3:
                    case 5: r = Call(at, slot, 1, {P(&other)}); break;
                    case 4: r = Call(at, 4, 1, {P(gArea + 0x1e0)}); break;
                    case 6:
                    case 7: r = face == 1 ? Call(at, 6, 0) : Call(at, slot, 1, {s.a % n}); break;
                    case 8: r = Call(at, 8, 1, {key}); break;
                    case 9: Call(at, 9, 1, {s.a % n}), answer = false; break;
                    case 10: Call(at, 10, 1, {s.a % (n + 1)}), answer = false; break;
                    case 11: Call(at, 11, 0), answer = false; break;
                    case 12: r = Call(at, 12, 2, {key, s.c % 4 ? s.a % (n + 2) : 0}); break;
                    case 13: r = Call(at, 13, 0); break;
                    case 14:
                    case 15:
                    case 17: r = Call(at, slot, 0); break;
                    case 16: Call(at, 16, 1, {s.c % 3 ? P(gSrc) : 0}), answer = false; break;
                    case 18:
                    case 19: r = Call(at, slot, 2, {Bits(s.time), timeStart}); break;
                    case 20: r = Call(at, 20, 3, {value, uint32_t(start), rev}); break;
                    case 21: r = Call(at, 21, 5, {value, P(gText), P(gText + 0x100), uint32_t(start), rev}); break;
                    default:
                        r = Call(at, 22, 5, {value, P(gText), uint32_t(kNumbers[s.c % std::size(kNumbers)]),
                                             uint32_t(start), rev});
                        break;
                    }
                });
                b.push_back(answer ? Rec(r) : 0);
                if (face && slot == 0) b.push_back(Rec(Word(gArea + 0x1f0)));
                if (face && slot == 4) DumpRecord(b, gArea + 0x1e0);
                DumpChan(b, self);
                if (side == 0) {
                    paths.Hit(face == 0 ? slot : face == 1 ? 3 + slot : face == 2 ? 10 + slot : 33 + slot);
                    if (face == 1 && slot == 6 && Word(self + 0x18)) paths.Hit(50);
                    if (face == 2 && slot >= 18 && slot <= 22 && (slot < 20 ? r < n : int32_t(r) >= 0)) paths.Hit(51);
                }
            }
            if (end == 0) {
                Ended(b, [&] {
                    while (Word(self + 8) > 1) b.push_back(Call(self + 0x28, 2, 0));
                    b.push_back(Call(self + 0x30, 2, 0));
                });
            } else {
                uint32_t r = 0;
                Ended(b, [&] { r = Call(self, 0, 1, {end == 1 ? 1u : 0u}); });
                b.push_back(Rec(r));
            }
            DumpRefs(b);
            for (uint32_t i = 0; i < cEventChannel::kSize; i += 4) // the vector's words are freed state
                if (i < 0xc || i >= 0x18) b.push_back(Rec(EventVtWord(Word(self + i))));
            Events(b);
            EndSide(b);
        }
        paths.Hit(47 + end);
        paths.hits[0] = 40; // primary slot 0 is the end's (47-49)
        if (!svcfx::Same(ctx, out[0], out[1], "channel slots", seed)) return;
    }
    paths.Check(ctx, "channel slots");
}

} // namespace
