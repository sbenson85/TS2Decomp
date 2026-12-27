// Differential tests for cRZMessage2NetStandard (src/rz/cRZMessage2NetStandard.h): every slot of its three tables, called
// through the tables, and its constructor and destructors.
//
// Both sides build the message in the same static memory over the same random bytes, with their own constructor, so what
// they leave is compared word by word (our tables counted as the game's, tests/vt_pairs.h). Everything it holds or talks to
// is a fake that logs its calls and their arguments in order: the held objects, the streams, the COM object. RZMemory's two
// functions are stand-ins on both sides, which log too; the string Read makes is a real one, shown by its text.
#include "code_patch.h"
#include "difftest.h"
#include "fuzz_helpers.h"
#include "vt_pairs.h"

#include "gz/cIGZString.h"
#include "ifaces/cIGZCOMStub.h"
#include "ifaces/cIGZIStreamStub.h"
#include "ifaces/cIGZOStreamStub.h"
#include "rz/RZMemory.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2NetStandard.h"
#include "rz/cRZString.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using Self = cRZMessage2NetStandard;
using vtpair::Side;

constexpr vtpair::Entry kPairs[] = {
    {"cRZMessage2NetStandard", Self::kVTable, &Self::OwnVTable},
    {"cRZMessage2NetStandard (cIGZSerializable)", Self::kSerializableVTable, &Self::OwnSerializableVTable},
    {"cRZMessage2NetStandard (cRZMessage2Standard)", Self::kMessageVTable, &Self::OwnMessageVTable},
};
REGISTER_VT_PAIRS(kPairs);

// ---- the log ----

std::vector<uint32_t> gLog;

void Note(std::initializer_list<uint32_t> words)
{
    const difftest::NotCounted bookkeeping;
    gLog.insert(gLog.end(), words);
}
uint32_t P(const void *pointer) { return uint32_t(reinterpret_cast<uintptr_t>(pointer)); }

[[noreturn]] void Stop(const char *iface, const char *slot)
{
    std::fprintf(stderr, "rz_message2_net_standard: %s::%s was not expected\n", iface, slot);
    std::abort();
}

// What the fakes answer, from the run's seed: the same on both sides as long as they ask the same.
std::mt19937 gAnswers;
uint32_t DirtyBool(bool value) { return (gAnswers() & ~0xffu) | (value ? 1 + gAnswers() % 255 : 0); }

// ---- the fakes ----

// A held object: the extra object or, for its first three slots, the counted object or the string.
class Held : public cIGZSerializable {
public:
    bool QueryInterface(uint32_t riid, void **out) override
    {
        const bool known = riid & 1;
        Note({'Q', P(this), riid});
        if (known) *out = this;
        return known;
    }
    uint32_t AddRef() override { return Note({'A', P(this)}), 7; }
    uint32_t Release() override { return Note({'R', P(this)}), 7; }
    bool Write(ifaces::cIGZOStream *stream) override { return Note({'W', P(this), P(stream)}), gAnswers() & 1; }
    bool Read(ifaces::cIGZIStream *stream) override { return Note({'r', P(this), P(stream)}), gAnswers() & 1; }
    uint32_t GetGZCLSID() override { return Note({'C', P(this)}), gAnswers(); }
};
Held gHeld[3];

Held *PickHeld(std::mt19937 &rng)
{
    const uint32_t pick = rng() % 4;
    return pick == 3 ? nullptr : &gHeld[pick];
}

class OutStream : public ifaces::cIGZOStreamStub<OutStream> {
public:
    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Stop(iface, slot); }
    uint8_t SetUint8(uint8_t value) override { return Note({'1', value}), uint8_t(gAnswers() & 1); }
    uint8_t SetUint32(uint32_t value) override { return Note({'4', value}), uint8_t(gAnswers() & 1); }
    uint8_t SetGZStr(void *text) override { return Note({'S', P(text)}), uint8_t(gAnswers() & 1); }
} gOut;

alignas(16) uint8_t gMemory[sizeof(Self)];

// A getter that fails leaves its target alone and answers 0, as the game's streams do at the end of the data.
class InStream : public ifaces::cIGZIStreamStub<InStream> {
public:
    uint8_t flags = 0;
    uint32_t extraClass = 0;
    bool failExtraClass = false;
    int failures = 0;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Stop(iface, slot); }
    uint8_t GetUint8(uint8_t *out) override
    {
        Note({'1', P(out)});
        if (Fails()) return 0;
        *out = flags;
        return 1;
    }
    uint8_t GetUint32(uint32_t *out) override
    {
        const bool local = P(out) < P(gMemory) || P(out) >= P(gMemory) + sizeof(gMemory);
        Note({'4', local ? 1 : P(out)});
        if (local ? failExtraClass : Fails()) return 0;
        *out = local ? extraClass : gAnswers();
        return 1;
    }
    bool GetGZStr(void *text) override
    {
        auto *const string = static_cast<cRZString *>(static_cast<cIGZString *>(text));
        Note({'S', string->Strlen(), string->mRefCount}); // no reference yet: the message takes it once it is read
        if (Fails()) return false;
        char line[64];
        std::snprintf(line, sizeof(line), gAnswers() & 1 ? "text %u" : "a longer text, past the short buffer: %u", gAnswers());
        string->FromChar(line);
        return true;
    }

private:
    bool Fails()
    {
        const bool fails = gAnswers() % 8 == 0;
        failures += fails;
        return fails;
    }
} gIn;

class Com : public ifaces::cIGZCOMStub<Com> {
public:
    int made = 0, refused = 0;

    [[noreturn]] void Unasked(const char *iface, const char *slot) const { Stop(iface, slot); }
    uint32_t GetClassObject(uint32_t clsid, uint32_t iid, void *out) override
    {
        Note({'G', clsid, iid, *static_cast<uint32_t *>(out)});
        const bool makes = gAnswers() % 3 != 0;
        ++(makes ? made : refused);
        if (makes) *static_cast<void **>(out) = &gHeld[gAnswers() % 3];
        return DirtyBool(makes);
    }
} gCom;
void *__cdecl StandCom() { return static_cast<ifaces::cIGZCOM *>(&gCom); }

// RZMemory: one block at a time, static, so both sides have it at the same address.
alignas(16) uint8_t gBlock[sizeof(Self)];
bool gNoMemory;
void *__cdecl TestMalloc(uint32_t size)
{
    Note({'M', size});
    std::memset(gBlock, 0x5b, sizeof(gBlock));
    return gNoMemory ? nullptr : gBlock;
}
void __cdecl TestFree(void *block) { Note({'F', P(block)}); }

struct World {
    shape::StandIn framework{0x1ae18d, &GZCOM, &StandCom};
    shape::CodePatch imageMalloc{0x1be3b0u, reinterpret_cast<const void *>(&TestMalloc)};
    shape::CodePatch imageFree{0x1be3a1u, reinterpret_cast<const void *>(&TestFree)};
    shape::CodePatch ourMalloc{reinterpret_cast<void *>(&RZMemory::Malloc), reinterpret_cast<const void *>(&TestMalloc)};
    shape::CodePatch ourFree{reinterpret_cast<void *>(&RZMemory::Free), reinterpret_cast<const void *>(&TestFree)};
};

// ---- the message ----

enum Face : uint32_t { kOwn = 0, kSerializable = 4, kMessage = 8 };
constexpr uint32_t kFaces[] = {kOwn, kSerializable, kMessage};

// Slot `slot` of the face, through the table the message carries.
template <class R, class... Args> R Call(uint32_t face, int slot, Args... args)
{
    uint8_t *const at = gMemory + face;
    void **table;
    std::memcpy(&table, at, 4);
    return reinterpret_cast<R(__thiscall *)(void *, Args...)>(table[slot])(at, args...);
}

Self *Message() { return reinterpret_cast<Self *>(gMemory); }

void Construct(difftest::Context &ctx, Side side)
{
    if (side == Side::Original)
        ctx.Original<void *(__thiscall *)(void *)>(0x1c0307)(gMemory);
    else
        ::new (static_cast<void *>(gMemory)) Self;
}

// A constructed message over random bytes, with random fields: the flags agree with the pointers for the extra object, as the
// class keeps them, since the code goes through it.
void Build(difftest::Context &ctx, Side side, std::mt19937 rng)
{
    for (uint8_t &byte : gMemory) byte = uint8_t(rng());
    Construct(ctx, side);
    Self &message = *Message();
    message.mRefCount = 5 + rng() % 4;
    message.mFlags = uint8_t(rng());
    message.mType = rng();
    for (uint32_t &word : message.mData) word = rng();
    message.mString = reinterpret_cast<cIGZString *>(PickHeld(rng));
    message.mObject = PickHeld(rng);
    message.mExtra = PickHeld(rng);
    const auto agree = [&message](uint8_t flag, const void *held) {
        message.mFlags = uint8_t(held ? message.mFlags | flag : message.mFlags & ~flag);
    };
    agree(Self::kFlagExtra, message.mExtra);
    agree(Self::kFlagString, message.mString);
    agree(Self::kFlagObject, message.mObject);
    message.mUnidentified34 = uint8_t(rng());
}

// Every word of the message. A string that Read made is on the heap: its text and count instead of its address.
void NoteMessage(Side side)
{
    uint32_t words[sizeof(Self) / 4];
    std::memcpy(words, gMemory, sizeof(words));
    if (side == Side::Ours)
        for (int i = 0; i < 3; ++i) words[i] = vtpair::ToGame(words[i]); // only the three vtable slots, never random mData words
    constexpr uint32_t kString = offsetof(Self, mString) / 4;
    const uint32_t text = words[kString];
    if (text && text != P(&gHeld[0]) && text != P(&gHeld[1]) && text != P(&gHeld[2])) {
        const char *const chars = Message()->mString->ToChar();
        words[kString] = 0x7e;
        Note({uint32_t(std::strlen(chars)), static_cast<cRZString *>(Message()->mString)->mRefCount});
        for (const char *c = chars; *c; ++c) Note({uint32_t(uint8_t(*c))});
    }
    for (const uint32_t word : words) Note({word});
}

// Runs `run` on both sides from the same random state and compares what was logged.
template <class Run> bool Same(difftest::Context &ctx, const char *what, uint32_t seed, Run &&run)
{
    const World world;
    std::vector<uint32_t> logs[2];
    for (const Side side : {Side::Original, Side::Ours}) {
        gLog.clear();
        gAnswers.seed(seed ^ 0x51ed);
        difftest::AllocationCounter heap;
        run(side, std::mt19937(seed));
        heap.Stop();
        if (heap.Blocks() != 0)
            ctx.Fail("%s, seed %u: %s leaves %lld blocks", what, seed, side == Side::Original ? "original" : "ours", heap.Blocks());
        logs[side == Side::Ours] = gLog;
    }
    ++ctx.cases;
    if (logs[0] == logs[1]) return true;
    size_t at = 0;
    while (at < logs[0].size() && at < logs[1].size() && logs[0][at] == logs[1][at]) ++at;
    ctx.Fail("%s, seed %u: word %u of %u / %u: %08x / %08x", what, seed, unsigned(at), unsigned(logs[0].size()),
             unsigned(logs[1].size()), at < logs[0].size() ? logs[0][at] : 0, at < logs[1].size() ? logs[1][at] : 0);
    return false;
}

// The function the game's table has in a slot: the RVA a test names is the one it runs.
bool SlotIs(difftest::Context &ctx, uint32_t table, int slot, uint32_t rva)
{
    const uint32_t word = vtpair::WordAt(ctx.image.At(table), slot * 4);
    if (word == P(ctx.image.At(rva))) return true;
    ctx.Fail("table %x slot %d is not %x", table, slot, rva);
    return false;
}

constexpr uint32_t kIids[] = {cIGZMessage2NetStandard::kIid, Self::kSerializableIid, 1, 0x65297976, 0xa52294b4, 0, 0xfa198bb2};

} // namespace

DIFF_TEST(cRZMessage2NetStandard_ConstructFields, 0x1c0307)
{
    for (const uint32_t seed : fuzz::Seeds(200))
        if (!Same(ctx, "construct", seed, [&](Side side, std::mt19937 rng) {
                for (uint8_t &byte : gMemory) byte = uint8_t(rng());
                Construct(ctx, side);
                NoteMessage(side);
            }))
            return;
}

// All three faces answer the same: the class's own id and cIGZSerializable's here, the rest by the standard message.
DIFF_TEST(cRZMessage2NetStandard_QueryInterface, 0x1c060e)
{
    if (!SlotIs(ctx, Self::kVTable, 0, 0x1c060e) || !SlotIs(ctx, Self::kMessageVTable, 0, 0x1c0658) ||
        !SlotIs(ctx, Self::kSerializableVTable, 0, 0x1c0650))
        return;
    int answered = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(400))
        for (const uint32_t face : kFaces)
            if (!Same(ctx, "QueryInterface", seed, [&](Side side, std::mt19937 rng) {
                    const uint32_t iid = rng() % 8 ? kIids[rng() % std::size(kIids)] : rng();
                    Build(ctx, side, rng);
                    void *out = &out;
                    const bool known = Call<uint8_t>(face, 0, iid, &out) != 0;
                    ++(known ? answered : refused);
                    Note({known, out == &out ? 0x5e : P(out)});
                    NoteMessage(side);
                }))
                return;
    fuzz::RequireOccurred(ctx, "an interface was given", answered);
    fuzz::RequireOccurred(ctx, "an interface was refused", refused);
}

// AddRef and Release on each face. At a count of one or less the message is destroyed, once, and its block freed.
DIFF_TEST(cRZMessage2NetStandard_Release, 0x1c07ec)
{
    if (!SlotIs(ctx, Self::kVTable, 2, 0x1c07ec) || !SlotIs(ctx, Self::kSerializableVTable, 2, 0x1c07f4) ||
        !SlotIs(ctx, Self::kMessageVTable, 2, 0x1c07fc))
        return;
    int destroyed = 0;
    for (const uint32_t seed : fuzz::Seeds(200))
        for (const uint32_t face : kFaces)
            if (!Same(ctx, "AddRef, Release", seed, [&](Side side, std::mt19937 rng) {
                    const uint32_t count = rng() % 5;
                    const bool add = rng() & 1;
                    Build(ctx, side, rng);
                    Message()->mRefCount = count;
                    if (add) Note({Call<uint32_t>(face, 1)});
                    NoteMessage(side);
                    destroyed += count + add <= 1;
                    Note({Call<uint32_t>(face, 2)});
                    if (count + add > 1) NoteMessage(side);
                }))
                return;
    fuzz::RequireOccurred(ctx, "the message was destroyed", destroyed);
}

// The deleting destructor (the message face's slot 37): the block goes back with flag 1, unless flag 4 is set too.
DIFF_TEST(cRZMessage2NetStandard_DeletingDestructor, 0x1c03fc)
{
    if (!SlotIs(ctx, Self::kMessageVTable, 37, 0x1c03f4)) return; // the thunk to it
    for (const uint32_t seed : fuzz::Seeds(200))
        if (!Same(ctx, "delete", seed, [&](Side side, std::mt19937 rng) {
                const uint32_t flags = rng() % 8;
                Build(ctx, side, rng);
                Note({P(Call<void *>(kMessage, 37, flags))});
            }))
            return;
}

DIFF_TEST(cRZMessage2NetStandard_Destruct, 0x1c036d)
{
    for (const uint32_t seed : fuzz::Seeds(200))
        if (!Same(ctx, "destroy", seed, [&](Side side, std::mt19937 rng) {
                Build(ctx, side, rng);
                if (side == Side::Original)
                    ctx.Original<void(__thiscall *)(void *)>(0x1c036d)(gMemory);
                else
                    Message()->Self::~cRZMessage2NetStandard();
            }))
            return;
}

// cIGZMessage2NetStandard's own three slots and the class id.
DIFF_TEST(cRZMessage2NetStandard_OwnSlots, 0x1c0576)
{
    if (!SlotIs(ctx, Self::kVTable, 3, 0x1c04e0) || !SlotIs(ctx, Self::kVTable, 4, 0x1c05f0) ||
        !SlotIs(ctx, Self::kVTable, 5, 0x148300) || !SlotIs(ctx, Self::kSerializableVTable, 5, 0x1c0576))
        return;
    for (const uint32_t seed : fuzz::Seeds(200))
        if (!Same(ctx, "own slots", seed, [&](Side side, std::mt19937 rng) {
                const uint32_t value = rng();
                Build(ctx, side, rng);
                Note({P(Call<void *>(kOwn, 3)), Call<uint8_t>(kOwn, 4), Call<uint32_t>(kSerializable, 5)});
                Call<void>(kOwn, 5, value);
                Note({Call<uint8_t>(kOwn, 4)});
                NoteMessage(side);
            }))
            return;
}

// The message face's slots 3 to 36 are cRZMessage2Standard's: sequences of them through this class's table.
DIFF_TEST(cRZMessage2NetStandard_MessageSlots, 0x1c04ea)
{
    int calls[37] = {};
    for (const uint32_t seed : fuzz::Seeds(600))
        if (!Same(ctx, "message slots", seed, [&](Side side, std::mt19937 rng) {
                Build(ctx, side, rng);
                for (int step = 0; step < 24; ++step) {
                    const int slot = 3 + int(rng() % 34);
                    const uint32_t a = rng();
                    ++calls[slot];
                    void *out = nullptr;
                    uint32_t result = 0;
                    switch (slot) {
                    case 4: case 9: case 10: case 14: case 15: case 19: case 20: case 24: case 25: case 32:
                        result = Call<uint32_t>(kMessage, slot);
                        break;
                    case 8: case 13: case 18: case 23: case 28: case 31: case 34:
                        result = Call<uint8_t>(kMessage, slot);
                        break;
                    case 5: // what 0x1c0915 leaves in eax isn't an answer
                        Call<void>(kMessage, slot, a % 3 ? a : 0);
                        break;
                    case 6: case 7: // against itself: equal and not less
                        result = Call<uint8_t>(kMessage, slot, static_cast<void *>(gMemory + kMessage));
                        break;
                    case 30: case 33: case 36:
                        Call<void>(kMessage, slot, PickHeld(rng));
                        break;
                    case 29: case 35:
                        result = Call<uint8_t>(kMessage, slot, a, &out);
                        break;
                    case 3: // a plain standard message, in the stand-in's block
                        result = Call<uint8_t>(kMessage, slot, kIids[a % std::size(kIids)], &out);
                        if (result) {
                            uint32_t made[sizeof(cRZMessage2Standard) / 4];
                            std::memcpy(made, gBlock, sizeof(made));
                            for (const uint32_t word : made) Note({side == Side::Ours ? vtpair::ToGame(word) : word});
                            Note({static_cast<cIGZUnknown *>(out)->Release()});
                        }
                        break;
                    default:
                        Call<void>(kMessage, slot, a);
                        break;
                    }
                    Note({uint32_t(slot), result, P(out)});
                    NoteMessage(side);
                }
            }))
            return;
    for (int slot = 3; slot < 37; ++slot) fuzz::RequireOccurred(ctx, "each slot was called", calls[slot]);
}

DIFF_TEST(cRZMessage2NetStandard_Write, 0x1c093d)
{
    if (!SlotIs(ctx, Self::kSerializableVTable, 3, 0x1c093d)) return;
    for (const uint32_t seed : fuzz::Seeds(1500))
        if (!Same(ctx, "Write", seed, [&](Side side, std::mt19937 rng) {
                Build(ctx, side, rng);
                Note({Call<uint8_t>(kSerializable, 3, static_cast<void *>(&gOut))});
                NoteMessage(side);
            }))
            return;
}

// 0x1c06a1: narrowed: the original's class id of the extra object is an uninitialised local (0x1c0736 tests it whatever the stream
// answered), so that one read doesn't fail here; the test after this one has it fail for ours.
DIFF_TEST(cRZMessage2NetStandard_Read, 0x1c06a1)
{
    if (!SlotIs(ctx, Self::kSerializableVTable, 4, 0x1c06a1)) return;
    gIn.failures = gCom.made = gCom.refused = 0;
    int noClass = 0, strings = 0;
    for (const uint32_t seed : fuzz::Seeds(3000))
        if (!Same(ctx, "Read", seed, [&](Side side, std::mt19937 rng) {
                gIn.flags = uint8_t(rng());
                gIn.extraClass = rng() % 4 ? rng() : 0;
                Build(ctx, side, rng);
                Note({Call<uint8_t>(kSerializable, 4, static_cast<void *>(&gIn))});
                NoteMessage(side);
                noClass += (gIn.flags & Self::kFlagExtra) && !gIn.extraClass;
                strings += Message()->mString != nullptr;
                Call<void>(kMessage, 30, static_cast<void *>(nullptr)); // SetString: the string goes
            }))
            return;
    fuzz::RequireOccurred(ctx, "a read failed", gIn.failures);
    fuzz::RequireOccurred(ctx, "the extra object was made", gCom.made);
    fuzz::RequireOccurred(ctx, "the extra object was refused", gCom.refused);
    fuzz::RequireOccurred(ctx, "the extra object had no class", noClass);
    fuzz::RequireOccurred(ctx, "a string was read", strings);
}

// Ours alone: a stream that ends before the extra object's class leaves the message without one.
DIFF_TEST(cRZMessage2NetStandard_ReadEndsBeforeExtra, 0x1c06a1)
{
    const World world;
    gIn.failExtraClass = true;
    int reached = 0;
    for (const uint32_t seed : fuzz::Seeds(100)) {
        gLog.clear();
        gAnswers.seed(seed);
        gIn.flags = Self::kFlagExtra;
        gCom.made = gCom.refused = 0;
        Build(ctx, Side::Ours, std::mt19937(seed));
        const uint8_t result = Call<uint8_t>(kSerializable, 4, static_cast<void *>(&gIn));
        ++ctx.cases;
        reached += Message()->mFlags == 0;
        if (!result || Message()->mExtra || (Message()->mFlags & Self::kFlagExtra) || gCom.made || gCom.refused)
            ctx.Fail("seed %u: result %u, extra %p, flags %02x", seed, result, static_cast<void *>(Message()->mExtra),
                     Message()->mFlags);
    }
    gIn.failExtraClass = false;
    fuzz::RequireOccurred(ctx, "the class was asked for", reached);
}
