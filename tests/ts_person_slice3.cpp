// Differential tests for cTSPerson slice 3 (src/ts/cTSPersonSlice3.cpp): the interaction queues and slots, the reaction
// stack, the inventories and object records, the learned behaviours, pet scale and the extra bit words. Each case
// builds the personworld (tests/ts_person_world.h) twice from one seed, then BuildSlice3 plants the slice's state in
// it: the pending and action queues (deques of 8 blocks of 4, the start offset anywhere, so the live range wraps), 8
// fake interactions that answer their priority, flag 8 and extra object from their own bytes (so the queue entries
// differ), the reaction vector over 4 fake objects that answer their own ids, an inventory's token list (null entries
// included) and the object chains the record slots walk, each link sometimes null where the original checks it. It runs
// the original on one copy and ours on the other and compares the return value, every call the fakes recorded (slot,
// object, arguments) and every changed byte.
//
// Arguments that are caller locals (out pointers, the placement words, the tree parameters, the property key and any)
// are recorded by content, not address. Game statics the slots read (the TS globals cache 0x10cc288, the game state
// controller cache 0x10cc2a8, the framework 0x10c9378 and the rank tables 0x10dac2b / 0x10dac50 / 0x10dac5c) are
// planted per case and restored after each test; the rank tables are compared after the call.
//
// Callees stood in for on both sides (shape::StandIn): GetBconValue (0x54a6b0, verified) answers from a per-case table,
// and cTSLearnedBehaviors::Collect (0x55cce0, verified) records its object and arguments.
//
// Return values are compared as wide as the original defines them: the low byte for bool and uint8 answers, the low
// word for the queue count and int16 answers, the full eax for counts, ranks, record stores and the extra words, and
// objects as world offsets (Rel).
//
// Narrowing (also in the status rows' notes): the bodies that index the queues or the reaction vector see in-range
// entries that are never null (the original dereferences them unchecked, as ours does); the context's neighbourhood
// (slot 145), the game state controller (slot 160) and the learned behaviours (slot 162) are present, as the original
// does not check them; FindModelInterface answers al 1 exactly when it hands out an object.
#include "code_patch.h"
#include "difftest.h"
#include "ts_person_ours.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts_person_slice3_world.h"

#include "app/AppServices2.h"
#include "simantics/BconTable.h"

#include <cstdint>
#include <cstring>
#include <iterator>
#include <random>

using namespace personworld;
using tsworld::Rel;
using tsworld::World;

using namespace personslice3;

// ---- the interaction queues ----

DIFF_TEST(TSPerson_CanCancelInteraction, 0x512a30)
{
    Statics statics(ctx);
    const auto orig = ctx.Original<Fn1>(0x512a30);
    uint32_t id = 0;
    Run(ctx, "0x512a30", kByte, [&](World &w) { return orig(w.At(kSub), id); },
        [&](OurFace *face) { return face->CanCancelInteraction(id); },
        [&](World &w, std::mt19937 &rng) {
            id = rng();
            *ctx.image.At<void *>(kFrameworkCell) = (rng() >> 8) % 6 == 0 ? nullptr : w.At(kFramework);
        });
}

DIFF_TEST(TSPerson_GetActionQueueCount, 0x512e70)
{
    RunFace(ctx, "0x512e70", 0x512e70, kWord, [](OurFace *face) { return face->GetActionQueueCount(); },
            [](World &w, std::mt19937 &rng) {
                // The count is the low word of the size.
                static constexpr uint32_t kSizes[] = {0x10000u, 0x1ffffu, 0xffffffffu, 0x8000u};
                if ((rng() >> 8) % 3 == 0)
                    w.Put<uint32_t>(kActionCell + 0x10, kSizes[(rng() >> 8) % std::size(kSizes)]);
            });
}

DIFF_TEST(TSPerson_HasPendingBelowPriority, 0x5127d0)
{
    RunFace1(ctx, "0x5127d0", 0x5127d0, kByte,
             [](OurFace *face, uint32_t p) { return face->HasPendingBelowPriority(static_cast<int32_t>(p)); },
             [](World &, std::mt19937 &rng) {
                 static constexpr uint32_t kEdges[] = {0x80000000u, 0x7fffffffu, 0};
                 if ((rng() >> 8) % 4 == 0) return kEdges[(rng() >> 8) % std::size(kEdges)];
                 return static_cast<uint32_t>(gPivot + static_cast<int32_t>((rng() >> 8) % 3) - 1);
             });
}

DIFF_TEST(TSPerson_GetPendingAt, 0x5196f0)
{
    RunPointer1(ctx, "0x5196f0", 0x5196f0, [](OurFace *face, uint32_t i) { return face->GetPendingAt(i); });
}

DIFF_TEST(TSPerson_GetActionAt, 0x519740)
{
    RunPointer1(ctx, "0x519740", 0x519740, [](OurFace *face, uint32_t i) { return face->GetActionAt(i); });
}

DIFF_TEST(TSPerson_GetPreviousInteraction, 0x519bf0)
{
    RunPointer(ctx, "0x519bf0", 0x519bf0, [](OurFace *face) { return face->GetPreviousInteraction(); });
}

DIFF_TEST(TSPerson_GetCurrentInteraction, 0x518d80)
{
    RunPointer(ctx, "0x518d80", 0x518d80, [](OurFace *face) { return face->GetCurrentInteraction(); });
}

DIFF_TEST(TSPerson_GetSelectedInteraction, 0x518da0)
{
    RunPointer(ctx, "0x518da0", 0x518da0, [](OurFace *face) { return face->GetSelectedInteraction(); });
}

DIFF_TEST(TSPerson_HasPendingInterrupt, 0x5212f0)
{
    RunFace(ctx, "0x5212f0", 0x5212f0, kByte, [](OurFace *face) { return face->HasPendingInterrupt(); },
            [](World &w, std::mt19937 &rng) {
                // Person Data 0x47 (no interruptions) mostly clear; the floor 0x21 near the case's pivot.
                static constexpr uint16_t kNoInterrupt[] = {0, 0, 0, 1, 0x100, 0x8000};
                w.Put<uint16_t>(PersonDataAt(0x47), kNoInterrupt[(rng() >> 8) % std::size(kNoInterrupt)]);
                const int32_t nearPivot = gPivot + static_cast<int32_t>((rng() >> 8) % 3) - 1;
                w.Put<uint16_t>(PersonDataAt(0x21), static_cast<uint16_t>(nearPivot));
                if ((rng() >> 8) % 5 == 0) w.Put<uint16_t>(PersonDataAt(0x21), static_cast<uint16_t>(rng()));
            });
}

DIFF_TEST(TSPerson_SetUnidentified2EC, 0x520a00)
{
    RunFace1(ctx, "0x520a00", 0x520a00, 0,
             [](OurFace *face, uint32_t v) { face->SetUnidentified2EC(v); return 0u; },
             [](World &, std::mt19937 &rng) { return rng(); });
}

DIFF_TEST(TSPerson_UpdateUnidentified2EC, 0x51bd70)
{
    RunFace1(ctx, "0x51bd70", 0x51bd70, 0,
             [](OurFace *face, uint32_t v) {
                 face->UpdateUnidentified2EC(static_cast<uint8_t>(v) != 0); // a bool argument: its low byte
                 return 0u;
             },
             [](World &, std::mt19937 &rng) {
                 static constexpr uint32_t kFollow[] = {0, 1, 0x100, 0xffffffffu};
                 return kFollow[(rng() >> 8) % std::size(kFollow)];
             });
}

// ---- the reaction stack ----

DIFF_TEST(TSPerson_GetStackObjectCount, 0x512e50)
{
    RunFace(ctx, "0x512e50", 0x512e50, kDword, [](OurFace *face) { return face->GetStackObjectCount(); });
}

DIFF_TEST(TSPerson_GetStackObjectAt, 0x51a8d0)
{
    RunPointer1(ctx, "0x51a8d0", 0x51a8d0,
                [](OurFace *face, uint32_t i) { return face->GetStackObjectAt(static_cast<int32_t>(i)); });
}

DIFF_TEST(TSPerson_GetStackObjectWordAt, 0x51a910)
{
    RunFace1(ctx, "0x51a910", 0x51a910, kWord,
             [](OurFace *face, uint32_t i) { return face->GetStackObjectWordAt(static_cast<int32_t>(i)); },
             [](World &, std::mt19937 &rng) { return PickIndex(rng); });
}

DIFF_TEST(TSPerson_IsInteractingWith, 0x51b7f0)
{
    RunFace1(ctx, "0x51b7f0", 0x51b7f0, kByte,
             [](OurFace *face, uint32_t id) { return face->IsInteractingWith(id); },
             [](World &, std::mt19937 &rng) { return PickId(rng, gIdPivot); });
}

DIFF_TEST(TSPerson_GetAnimDefSource, 0x518d40)
{
    RunPointer(ctx, "0x518d40", 0x518d40, [](OurFace *face) { return face->GetAnimDefSource(); });
}

// ---- the inventories and object records ----

DIFF_TEST(TSPerson_GetInventory, 0x5197a0)
{
    RunPointer(ctx, "0x5197a0", 0x5197a0, [](OurFace *face) { return face->GetInventory(); });
}

// Slot 146 shares 0x5197a0's body with slot 145; ours answers through its own override.
DIFF_TEST(TSPerson_GetSimInventory, 0x5197a0)
{
    RunPointer(ctx, "0x5197a0 slot 146", 0x5197a0, [](OurFace *face) { return face->GetSimInventory(); });
}

DIFF_TEST(TSPerson_GetActionParameters, 0x519c00)
{
    const auto orig = ctx.Original<Fn3>(0x519c00);
    // The three outputs are world cells, so the bytes they receive are compared.
    Run(ctx, "0x519c00", 0,
        [&](World &w) {
            return orig(w.At(kSub), reinterpret_cast<uint32_t>(w.At(0x1210)),
                        reinterpret_cast<uint32_t>(w.At(0x1214)), reinterpret_cast<uint32_t>(w.At(0x1218)));
        },
        [&](OurFace *face) {
            uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kSub;
            face->GetActionParameters(reinterpret_cast<uint32_t *>(base + 0x1210),
                                      reinterpret_cast<uint32_t *>(base + 0x1214),
                                      reinterpret_cast<int32_t *>(base + 0x1218));
            return 0u;
        },
        NoTweak);
}

DIFF_TEST(TSPerson_SetTemporaryObject, 0x5126f0)
{
    RunFace1(ctx, "0x5126f0", 0x5126f0, 0,
             [](OurFace *face, uint32_t id) { face->SetTemporaryObject(id); return 0u; },
             [](World &, std::mt19937 &rng) { return rng(); });
}

DIFF_TEST(TSPerson_SetMirroredDataB2, 0x520880)
{
    RunFace1(ctx, "0x520880", 0x520880, 0,
             [](OurFace *face, uint32_t v) { face->SetMirroredDataB2(v); return 0u; },
             [](World &, std::mt19937 &rng) { return rng(); });
}

DIFF_TEST(TSPerson_SetMirroredDataB0, 0x520860)
{
    RunFace1(ctx, "0x520860", 0x520860, 0,
             [](OurFace *face, uint32_t v) { face->SetMirroredDataB0(v); return 0u; },
             [](World &, std::mt19937 &rng) { return rng(); });
}

DIFF_TEST(TSPerson_CanPutInPersonalInventory, 0x512b50)
{
    RunFace1(ctx, "0x512b50", 0x512b50, kByte,
             [](OurFace *face, uint32_t id) { return face->CanPutInPersonalInventory(static_cast<int32_t>(id)); },
             [](World &, std::mt19937 &rng) {
                 // The first tree's answer: al zero (with garbage above) or not.
                 gAnswer[kTableFake][86] = (rng() & 0xffffff00u) | PickFlagByte(rng);
                 return rng();
             });
}

DIFF_TEST(TSPerson_StoreObjectRecords, 0x512df0)
{
    RunFace1(ctx, "0x512df0", 0x512df0, kDword,
             [](OurFace *face, uint32_t id) { return face->StoreObjectRecords(id); },
             [](World &, std::mt19937 &rng) { return rng(); });
}

DIFF_TEST(TSPerson_LoadFromSimInventory, 0x512e80)
{
    RunFace1(ctx, "0x512e80", 0x512e80, kWord,
             [](OurFace *face, uint32_t id) { return face->LoadFromSimInventory(static_cast<int32_t>(id)); },
             [](World &, std::mt19937 &rng) { return PickId(rng, gIdPivot); });
}

DIFF_TEST(TSPerson_LoadFromLotInventory, 0x512fd0)
{
    Statics statics(ctx);
    RunFace1(ctx, "0x512fd0", 0x512fd0, kWord,
             [](OurFace *face, uint32_t id) { return face->LoadFromLotInventory(static_cast<int32_t>(id)); },
             [&](World &w, std::mt19937 &rng) {
                 // The TS globals: cached (the fake), or not cached with no framework to acquire them from (null).
                 const bool globals = (rng() >> 8) % 5 != 0;
                 *ctx.image.At<void *>(kGlobalsCache) = globals ? w.At(kGlobals) : nullptr;
                 *ctx.image.At<void *>(kFrameworkCell) = nullptr;
                 LinkAnswer(kGlobalsFake, 23, kController, (rng() >> 8) % 5 != 0);
                 LinkAnswer(kGlobalsFake, 6, kHood, (rng() >> 8) % 5 != 0);
                 return PickId(rng, gIdPivot);
             });
}

DIFF_TEST(TSPerson_ReadObjectRecordIds, 0x519430)
{
    const auto orig = ctx.Original<Fn2>(0x519430);
    uint32_t id = 0, out = 0;
    Run(ctx, "0x519430", kByte, [&](World &w) { return orig(w.At(kSub), id, out); },
        [&](OurFace *face) {
            return face->ReadObjectRecordIds(static_cast<int32_t>(id), reinterpret_cast<void *>(out));
        },
        [&](World &, std::mt19937 &rng) {
            id = rng();
            out = rng(); // recorded as a word: the fake does not write through it
        });
}

DIFF_TEST(TSPerson_DeleteObjectRecords, 0x520080)
{
    RunFace1(ctx, "0x520080", 0x520080, kByte,
             [](OurFace *face, uint32_t id) { return face->DeleteObjectRecords(id); },
             [](World &, std::mt19937 &rng) { return rng(); });
}

// ---- Person Data, learned behaviours, pet scale ----

DIFF_TEST(TSPerson_DecayPersonDataAC, 0x51e7f0)
{
    Statics statics(ctx);
    RunFace(ctx, "0x51e7f0", 0x51e7f0, 0, [](OurFace *face) { face->DecayPersonDataAC(); return 0u; },
            [&](World &w, std::mt19937 &rng) {
                *ctx.image.At<void *>(kControllerCache) = w.At(kController);
                static constexpr uint32_t kKinds[] = {2, 2, 2, 0, 1, 3, 0x102, 0xffffff02u};
                gAnswer[kHoodInfoFake][18] = kKinds[(rng() >> 8) % std::size(kKinds)];
                static constexpr uint16_t kValues[] = {0xfff5, 0xfff6, 0xfff7, 0, 1, 0x7fff, 0x8000, 0xff00};
                w.Put<uint16_t>(PersonDataAt(0xac), (rng() >> 8) % 4 == 0 ? static_cast<uint16_t>(rng())
                                                                          : kValues[(rng() >> 8) % std::size(kValues)]);
            });
}

DIFF_TEST(TSPerson_CollectLearnedBehaviors, 0x519c40)
{
    shape::StandIn collect(0x55cce0, &cTSLearnedBehaviors::Collect, &CollectStandIn);
    const auto orig = ctx.Original<Fn3>(0x519c40);
    uint32_t kinds = 0, score = 0;
    Run(ctx, "0x519c40", 0,
        [&](World &w) { return orig(w.At(kSub), reinterpret_cast<uint32_t>(w.At(0x1220)), kinds, score); },
        [&](OurFace *face) {
            uint8_t *const base = reinterpret_cast<uint8_t *>(face) - kSub;
            face->CollectLearnedBehaviors(reinterpret_cast<ServiceRefVector *>(base + 0x1220), kinds,
                                          static_cast<int32_t>(score));
            return 0u;
        },
        [&](World &, std::mt19937 &rng) {
            kinds = rng();
            score = rng();
        });
}

DIFF_TEST(TSPerson_RankPersonData14, 0x51b620)
{
    Statics statics(ctx);
    shape::StandIn bcon(0x54a6b0, &GetBconValue, &BconStandIn);
    const auto orig = ctx.Original<Fn0>(0x51b620);
    // After the call, the rank tables join the trace: 5 constants, a gap word and the 4 thresholds (10 words).
    const auto tables = [&] {
        tsworld::gTrace.push_back(*ctx.image.At<uint8_t>(kRankLoaded));
        for (uint32_t i = 0; i < 10; ++i) tsworld::gTrace.push_back(ctx.image.At<uint16_t>(kRankConstantsCell)[i]);
    };
    Run(ctx, "0x51b620", kDword,
        [&](World &w) {
            const uint32_t r = orig(w.At(kSub));
            tables();
            return r;
        },
        [&](OurFace *face) {
            const uint32_t r = static_cast<uint32_t>(face->RankPersonData14());
            tables();
            return r;
        },
        [&](World &w, std::mt19937 &rng) {
            static constexpr uint8_t kLoaded[] = {0, 0, 1, 1, 2, 0x80};
            *ctx.image.At<uint8_t>(kRankLoaded) = kLoaded[(rng() >> 8) % std::size(kLoaded)];
            for (uint32_t i = 0; i < 10; ++i) ctx.image.At<uint16_t>(kRankConstantsCell)[i] = PickRankWord(rng);
            for (auto &v : gBconValue) v = PickRankWord(rng);
            gBconFound = (rng() >> 8) % 3 == 0 ? (rng() >> 8) & 15 : 15;
            w.Put<uint16_t>(PersonDataAt(0x14), PickRankWord(rng));
        });
}

DIFF_TEST(TSPerson_ApplyPetScale, 0x523f40)
{
    RunFace(ctx, "0x523f40", 0x523f40, 0, [](OurFace *face) { face->ApplyPetScale(); return 0u; },
            [](World &w, std::mt19937 &rng) {
                w.Put<uint16_t>(PersonDataAt(0xba), PickSpecies(rng));
                static constexpr uint16_t kAges[] = {0, 1, 2, 50, 51, 52, 0xffff, 0x8000, 0x7fff, 0x101, 0x133};
                w.Put<uint16_t>(PersonDataAt(0x3a), (rng() >> 8) % 5 == 0 ? static_cast<uint16_t>(rng())
                                                                          : kAges[(rng() >> 8) % std::size(kAges)]);
            });
}

// ---- the extra bit words ----

namespace {
uint32_t PickBit(std::mt19937 &rng)
{
    static constexpr uint32_t kEdges[] = {0, 1, 31, 32, 33, 63, 64, 95,
                                          0xffffffffu, 0x80000000u, 0xffffffe0u, 0x7fffffffu};
    if ((rng() >> 8) % 4 == 0) return rng();
    return kEdges[(rng() >> 8) % std::size(kEdges)];
}
} // namespace

DIFF_TEST(TSPerson_SetExtraBit, 0x522430)
{
    RunFace1(ctx, "0x522430", 0x522430, 0, [](OurFace *face, uint32_t b) { face->SetExtraBit(b); return 0u; },
             [](World &, std::mt19937 &rng) { return PickBit(rng); });
}

DIFF_TEST(TSPerson_TestExtraBit, 0x51c1e0)
{
    RunFace1(ctx, "0x51c1e0", 0x51c1e0, kByte, [](OurFace *face, uint32_t b) { return face->TestExtraBit(b); },
             [](World &, std::mt19937 &rng) { return PickBit(rng); });
}

DIFF_TEST(TSPerson_GetExtraWord, 0x51b7a0)
{
    RunFace1(ctx, "0x51b7a0", 0x51b7a0, kDword,
             [](OurFace *face, uint32_t which) { return face->GetExtraWord(static_cast<int32_t>(which)); },
             [](World &, std::mt19937 &rng) {
                 static constexpr uint32_t kWhich[] = {0, 1, 2, 3, 0xffffffffu, 0x101, 0x102};
                 return kWhich[(rng() >> 8) % std::size(kWhich)];
             });
}

DIFF_TEST(TSPerson_SetExtraWord, 0x5212c0)
{
    const auto orig = ctx.Original<Fn2>(0x5212c0);
    uint32_t which = 0, value = 0;
    Run(ctx, "0x5212c0", 0, [&](World &w) { return orig(w.At(kSub), which, value); },
        [&](OurFace *face) { face->SetExtraWord(static_cast<int32_t>(which), value); return 0u; },
        [&](World &, std::mt19937 &rng) {
            static constexpr uint32_t kWhich[] = {0, 1, 2, 3, 0xffffffffu, 0x101, 0x102};
            which = kWhich[(rng() >> 8) % std::size(kWhich)];
            value = rng();
        });
}
