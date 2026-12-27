// Differential tests for a cTSObject's alarms (slots 301-306, src/ts/cTSObjectAlarms.cpp). Each case builds the same
// random world twice (tests/ts_object_world.h) with a real std::vector of alarms at +0x2cc, a recording simulator at
// +0x2c8 handing out ids, a recording tree-sim context and recording fakes for the object's own GetTreeOwner, RunTree
// and RemoveAlarm. After the call the list (size, capacity and every defined field) is recorded with the fakes' calls,
// the vector is destroyed and its three pointer cells restored, so the world's bytes compare without heap addresses.
//
// Stand-ins: the RemoveAlarm fake and RunTree's "a tree adds or removes an alarm" choices call our AddAlarm /
// RemoveAlarm, verified by their own cases here, so the list changes under TickAlarms exactly as in game.
// Narrowings (docs/verification.md): an added alarm's argument words past argCount are left unset by the original (its
// stack record is not cleared), so only the copied words of the new alarm are compared; ReadAlarms' count starts as
// whatever the original's stack held, so the reader always answers the count read; counts stay small (a huge one
// throws on both sides).
#include "ts_object_world.h"
#include "vt_pairs.h"
#include "shape.h"

#include "hook/hooks.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <random>
#include <vector>

namespace {

using tsworld::Note;
using tsworld::Rel;
using tsworld::World;
using Alarms = std::vector<TSObjectAlarm>;

constexpr size_t kAlarms = 0x2cc;     // cTSObject::mAlarms
constexpr size_t kSimulator = 0x1000; // the simulator handing out ids
constexpr size_t kGlobals = 0x1010;   // the tree sim's context
constexpr size_t kOwner = 0x1020;     // the tree owner GetTreeOwner answers
constexpr size_t kStream = 0x1030;    // the stream WriteAlarms / ReadAlarms are handed
constexpr size_t kArgs = 0x1100;      // AddAlarm's argument words

// What the fakes answer, chosen per case.
uint32_t gNextId = 0;    // the simulator's next id (high bits random: the answer is a word)
uint32_t gRunAnswer = 0; // one bit per RunTree call, rotated, under random high bytes
uint32_t gRunActions = 0; // two bits per RunTree call, rotated: 1 adds an alarm, 2 and 3 remove one
uint32_t gRandom = 0;    // the reader's values and the actions' arguments
uint32_t gReadCount = 0; // the count the reader answers first
bool gCountRead = false;
uint8_t gSavedCells[sizeof(Alarms)];

uint32_t NextRandom()
{
    gRandom = gRandom * 1664525u + 1013904223u;
    return gRandom;
}

Alarms &AlarmsOf(World &w)
{
    return *std::launder(reinterpret_cast<Alarms *>(w.At(kAlarms)));
}

uint32_t __fastcall NextLinkIdFake(void *self, void *)
{
    Note(43, self);
    const uint32_t id = gNextId;
    gNextId = (gNextId & 0xffff0000u) | ((gNextId + 1) & 0xffffu);
    return id;
}

void *__fastcall GetObjectDefTableFake(void *self, void *)
{
    Note(3024, self);
    return nullptr;
}

void *__fastcall GetObjectTableFake(void *self, void *)
{
    Note(3026, self);
    return nullptr;
}

void *__fastcall GetTreeOwnerFake(void *self, void *)
{
    Note(89, self);
    return tsworld::gWorld->At(kOwner);
}

uint32_t __fastcall RemoveAlarmFake(void *self, void *, uint32_t id)
{
    Note(303, self, id);
    static_cast<cTSObject *>(self)->cTSObject::RemoveAlarm(id);
    return NextRandom();
}

uint32_t __fastcall RunTreeFake(void *self, void *, void *owner, uint32_t subjectId, uint32_t treeId, uint16_t *args,
                                uint32_t result, uint32_t flag, uint32_t keepTemps)
{
    auto *const object = static_cast<cTSObject *>(self);
    Alarms &alarms = object->mAlarms;
    // The arguments are the alarm's own words: recorded as the alarm's index and the words themselves.
    const auto at = reinterpret_cast<uint8_t *>(args) - reinterpret_cast<uint8_t *>(alarms.data());
    Note(240, self, Rel(owner), subjectId, treeId, static_cast<uint32_t>(at), result, flag, keepTemps & 0xffu);
    for (int i = 0; i < TSObjectAlarm::kMaxArgs; ++i) tsworld::gTrace.push_back(args[i]);

    const uint32_t action = gRunActions & 3;
    gRunActions = (gRunActions >> 2) | (action << 30);
    if (action == 1) {
        const int16_t words[2] = {static_cast<int16_t>(NextRandom()), static_cast<int16_t>(NextRandom())};
        object->cTSObject::AddAlarm(static_cast<int32_t>((NextRandom() >> 16) % 4), NextRandom(),
                                    (NextRandom() >> 16) % 4, NextRandom(), 2, words);
    } else if (action == 2 && !alarms.empty()) {
        object->cTSObject::RemoveAlarm(alarms[NextRandom() % alarms.size()].mId);
    } else if (action == 3) {
        const uint32_t index = static_cast<uint32_t>(at) / sizeof(TSObjectAlarm);
        if (index < alarms.size()) object->cTSObject::RemoveAlarm(alarms[index].mId);
    }

    const uint32_t bit = gRunAnswer & 1;
    gRunAnswer = (gRunAnswer >> 1) | (bit << 31);
    return (NextRandom() & 0xffffff00u) | bit;
}

// The output stream: each value recorded at its width.
uint32_t __fastcall SetSint16Fake(void *self, void *, uint32_t value) { return Note(6, self, value & 0xffffu), NextRandom(); }
uint32_t __fastcall SetUint16Fake(void *self, void *, uint32_t value) { return Note(7, self, value & 0xffffu), NextRandom(); }
uint32_t __fastcall SetSint32Fake(void *self, void *, uint32_t value) { return Note(8, self, value), NextRandom(); }
uint32_t __fastcall SetUint32Fake(void *self, void *, uint32_t value) { return Note(9, self, value), NextRandom(); }

// The input stream: fills every value it is asked for; the first 32-bit read is the list's count.
uint32_t ReadAnswer(void *self, uint32_t slot)
{
    Note(slot, self);
    return (NextRandom() & 0xffffff00u) | (NextRandom() & 1u);
}
uint32_t __fastcall GetSint16Fake(void *self, void *, int16_t *value) { return *value = static_cast<int16_t>(NextRandom()), ReadAnswer(self, 106); }
uint32_t __fastcall GetUint16Fake(void *self, void *, uint16_t *value) { return *value = static_cast<uint16_t>(NextRandom()), ReadAnswer(self, 107); }
uint32_t __fastcall GetSint32Fake(void *self, void *, int32_t *value) { return *value = static_cast<int32_t>(NextRandom()), ReadAnswer(self, 108); }
uint32_t __fastcall GetUint32Fake(void *self, void *, uint32_t *value)
{
    *value = gCountRead ? NextRandom() : gReadCount;
    gCountRead = true;
    return ReadAnswer(self, 109);
}

void *gObjectVt[360];
void *gSimulatorVt[44];
void *gGlobalsVt[27];
void *gOutVt[10];
void *gInVt[10];

template <typename Fn> void Set(void **vtable, size_t slot, Fn fn)
{
    vtable[slot] = reinterpret_cast<void *>(fn);
}

struct VtableSetup {
    VtableSetup()
    {
        Set(gObjectVt, 89, &GetTreeOwnerFake);
        Set(gObjectVt, 240, &RunTreeFake);
        Set(gObjectVt, 303, &RemoveAlarmFake);
        Set(gSimulatorVt, 43, &NextLinkIdFake);
        Set(gGlobalsVt, 24, &GetObjectDefTableFake);
        Set(gGlobalsVt, 26, &GetObjectTableFake);
        Set(gOutVt, 6, &SetSint16Fake);
        Set(gOutVt, 7, &SetUint16Fake);
        Set(gOutVt, 8, &SetSint32Fake);
        Set(gOutVt, 9, &SetUint32Fake);
        Set(gInVt, 6, &GetSint16Fake);
        Set(gInVt, 7, &GetUint16Fake);
        Set(gInVt, 8, &GetSint32Fake);
        Set(gInVt, 9, &GetUint32Fake);
    }
} const gVtableSetup;

// An id from a small set, so lookups hit, now and then with high bits set.
uint32_t PickId(std::mt19937 &r)
{
    const uint32_t id = r() % 6;
    return r() % 5 ? id : id | (r() << 16);
}

// The world, with an alarm list of up to seven records (spare capacity or not) built in place at +0x2cc.
void Build(World &w, uint32_t seed, bool output)
{
    std::mt19937 r = tsworld::Randomize(w, seed);
    w.Put<void *>(0x000, gObjectVt);
    w.Link(0x040, kGlobals); // mTreeSim.mContext
    w.Link(0x2c8, kSimulator);
    w.Put<void *>(kSimulator, gSimulatorVt);
    w.Put<void *>(kGlobals, gGlobalsVt);
    w.Put<void *>(kStream, output ? gOutVt : gInVt);

    Alarms &alarms = *::new (w.At(kAlarms)) Alarms;
    const uint32_t count = r() % 5 ? r() % 6 : r() % 8;
    alarms.reserve(count + r() % 3);
    for (uint32_t i = 0; i < count; ++i) {
        TSObjectAlarm alarm{};
        alarm.mCountdown = r() % 4 ? static_cast<int32_t>(r() % 5) - 1 : static_cast<int32_t>(r());
        alarm.mTreeId = r();
        alarm.mInterval = r() % 4 ? static_cast<int32_t>(r() % 4) : static_cast<int32_t>(r());
        alarm.mFlags = r() % 4 ? r() % 4 : r();
        alarm.mId = PickId(r);
        alarm.mSubjectId = static_cast<uint16_t>(r());
        for (int16_t &arg : alarm.mArgs) arg = static_cast<int16_t>(r());
        alarms.push_back(alarm);
    }
    std::memcpy(gSavedCells, w.At(kAlarms), sizeof(gSavedCells));

    for (size_t at = kArgs; at < kArgs + 0x20; at += 2) w.Put<int16_t>(at, static_cast<int16_t>(r()));
    gNextId = r();
    gRunAnswer = r() % 3 ? ~0u : r();
    gRunActions = r() % 3 ? 0 : r();
    gRandom = r();
    gReadCount = r() % 7;
    gCountRead = false;
}

// After the call: the list into the trace (every field; the last alarm's argument words only up to `lastArgs`), then
// the vector destroyed and its cells put back as they were before the call.
void Finish(World &w, int32_t lastArgs = TSObjectAlarm::kMaxArgs)
{
    Alarms &alarms = AlarmsOf(w);
    auto &trace = tsworld::gTrace;
    trace.push_back(0xa1a);
    trace.push_back(static_cast<uint32_t>(alarms.size()));
    trace.push_back(static_cast<uint32_t>(alarms.capacity()));
    for (size_t i = 0; i < alarms.size(); ++i) {
        const TSObjectAlarm &a = alarms[i];
        trace.insert(trace.end(), {static_cast<uint32_t>(a.mCountdown), a.mTreeId, static_cast<uint32_t>(a.mInterval),
                                   a.mFlags, a.mId, a.mSubjectId});
        const int32_t words = i + 1 == alarms.size() ? lastArgs : TSObjectAlarm::kMaxArgs;
        for (int32_t k = 0; k < words; ++k) trace.push_back(static_cast<uint16_t>(a.mArgs[k]));
    }
    alarms.~Alarms();
    std::memcpy(w.At(kAlarms), gSavedCells, sizeof(gSavedCells));
}

template <typename Fn, typename Member> Fn Ours(Member member)
{
    void *code = shape::MemberCodeWord(member);
    uint32_t offset = 0;
    if (shape::VcallThunkOffset(code, &offset)) {
        auto *const vt = vtpair::OurTable(cTSObject::kVTablePrimary);
        return reinterpret_cast<Fn>(vt[offset / 4]);
    }
    return reinterpret_cast<Fn>(code);
}

void BuildOut(World &w, uint32_t seed) { Build(w, seed, true); }
void BuildIn(World &w, uint32_t seed) { Build(w, seed, false); }

uint32_t Address(World &w, size_t at)
{
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(w.At(at)));
}

// The arguments a case hands AddAlarm / UpdateAlarm, from the case's seed.
struct AddArgs {
    int32_t interval;
    uint32_t treeId, flags, subjectId;
    int32_t argCount;
};
AddArgs PickAdd(uint32_t seed)
{
    std::mt19937 r(seed * 40503u + 11);
    AddArgs a;
    a.interval = r() % 4 ? static_cast<int32_t>(r() % 6) - 1 : static_cast<int32_t>(r());
    a.treeId = r();
    a.flags = r() % 4 ? r() % 4 : r();
    a.subjectId = r();
    static constexpr int32_t kCounts[] = {0, 1, 2, 7, 8, 9, 15, -1, -8, INT32_MIN};
    a.argCount = r() % 4 ? static_cast<int32_t>(r() % 9) : kCounts[r() % 10];
    return a;
}

uint32_t gSeed = 0;
void BuildAdd(World &w, uint32_t seed) { gSeed = seed, Build(w, seed, true); }

} // namespace

// 0x52dcf0: AddAlarm, slot 301.
DIFF_TEST(TSObject_AddAlarm, 0x52dcf0)
{
    using Fn = uint32_t(__thiscall *)(void *, int32_t, uint32_t, uint32_t, uint32_t, int32_t, uint32_t);
    const Fn original = ctx.Original<Fn>(0x52dcf0);
    const Fn ours = Ours<Fn>(&cTSObject::AddAlarm);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const AddArgs a = PickAdd(gSeed);
            const uint32_t id = fn(w.data, a.interval, a.treeId, a.flags, a.subjectId, a.argCount, Address(w, kArgs));
            Finish(w, a.argCount < 0 ? 0 : a.argCount > TSObjectAlarm::kMaxArgs ? TSObjectAlarm::kMaxArgs : a.argCount);
            return id;
        };
    };
    tsworld::Compare(ctx, "AddAlarm", 1500, BuildAdd, run(original), run(ours));
}

// 0x533ed0: UpdateAlarm, slot 302.
DIFF_TEST(TSObject_UpdateAlarm, 0x533ed0)
{
    using Fn = uint32_t(__thiscall *)(void *, int32_t, uint32_t, uint32_t, uint32_t);
    const Fn original = ctx.Original<Fn>(0x533ed0);
    const Fn ours = Ours<Fn>(&cTSObject::UpdateAlarm);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const AddArgs a = PickAdd(gSeed);
            std::mt19937 r(gSeed + 77);
            const uint32_t ret = fn(w.data, a.interval, a.treeId, a.flags, PickId(r)) & 0xffu;
            Finish(w);
            return ret;
        };
    };
    tsworld::Compare(ctx, "UpdateAlarm", 1500, BuildAdd, run(original), run(ours));
}

// 0x52edb0: RemoveAlarm, slot 303 (always answers false).
DIFF_TEST(TSObject_RemoveAlarm, 0x52edb0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x52edb0);
    const Fn ours = Ours<Fn>(&cTSObject::RemoveAlarm);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            std::mt19937 r(gSeed + 99);
            const uint32_t ret = fn(w.data, PickId(r)) & 0xffu;
            Finish(w);
            return ret;
        };
    };
    tsworld::Compare(ctx, "RemoveAlarm", 1500, BuildAdd, run(original), run(ours));
}

// 0x531090: TickAlarms, slot 304.
DIFF_TEST(TSObject_TickAlarms, 0x531090)
{
    using Fn = void(__thiscall *)(void *);
    const Fn original = ctx.Original<Fn>(0x531090);
    const Fn ours = Ours<Fn>(&cTSObject::TickAlarms);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            fn(w.data);
            Finish(w);
            return 0u;
        };
    };
    tsworld::Compare(ctx, "TickAlarms", 2000, BuildOut, run(original), run(ours));
}

// 0x53f6b0: WriteAlarms, slot 305.
DIFF_TEST(TSObject_WriteAlarms, 0x53f6b0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x53f6b0);
    const Fn ours = Ours<Fn>(&cTSObject::WriteAlarms);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const uint32_t ret = fn(w.data, Address(w, kStream)) & 0xffu;
            Finish(w);
            return ret;
        };
    };
    tsworld::Compare(ctx, "WriteAlarms", 800, BuildOut, run(original), run(ours));
}

// 0x53caf0: ReadAlarms, slot 306.
DIFF_TEST(TSObject_ReadAlarms, 0x53caf0)
{
    using Fn = uint32_t(__thiscall *)(void *, uint32_t);
    const Fn original = ctx.Original<Fn>(0x53caf0);
    const Fn ours = Ours<Fn>(&cTSObject::ReadAlarms);
    auto run = [](Fn fn) {
        return [fn](World &w) {
            const uint32_t ret = fn(w.data, Address(w, kStream)) & 0xffu;
            Finish(w);
            return ret;
        };
    };
    tsworld::Compare(ctx, "ReadAlarms", 800, BuildIn, run(original), run(ours));
}
