// Differential tests for cTSInteractionContainer (lane 261226q), each container made by the side's own factory and called
// through its own table: 0x450b00 the factory, 0x4515a0 QueryInterface, 0x44f6b0 the deleting destructor, 0x44f6e0 Add,
// 0x4514b0 Get, 0x451da0 Sort, and the folded 0x148fb0 AddRef, 0x1a84c0 Release and 0x153ad0 GetCount.
// The interactions are real ones of ours (cTSInteraction), the same objects on both sides.
// Narrowed:
//   0x451da0: which of two interactions the sort asks first is not compared: 0x44ebf0 asks the one already in place first,
//     0x44ece5 the one being placed. The getters (slots 22 and 76) only read a field.
//   0x4514b0: Get is asked only for an index below the count: 0x4514b7 reads the vector's block unchecked.
#include "ts_sim_com_director_fx.h"

#include "simantics/cTSInteraction.h"
#include "ts/cTSInteractionContainer.h"

#include <iterator>
#include <memory>
#include <vector>

using namespace simcomfx;

namespace {

const void *OurTable()
{
    static const cTSInteractionContainer container;
    const void *table;
    std::memcpy(&table, &container, sizeof(table));
    return table;
}
const vtpair::Entry kTables[] = {{"cTSInteractionContainer", cTSInteractionContainer::kVTable, &OurTable}};
REGISTER_VT_PAIRS(kTables);

constexpr Face kFace = {0, cTSInteractionContainer::kVTable};

void *MakeContainer(int side) { return Make<cTSInteractionContainer>(side, 0x450b00, 0); }

// Interactions the test holds one count of each, so that a container never frees one.
class Interactions {
public:
    explicit Interactions(size_t count)
    {
        for (size_t i = 0; i < count; ++i) {
            mAll.emplace_back(cTSInteraction::Create());
            mAll.back()->mRefCount = 1;
            mAll.back()->mSerial = uint32_t(i) + 1;
        }
    }
    cTSInteraction *operator[](size_t i) const { return mAll[i].get(); }
    size_t Count() const { return mAll.size(); }
    // The container's state: its count, every element by its number (0 for none) and how often each interaction is held.
    void AddState(Blob &b, const void *object) const
    {
        const auto *const container = static_cast<const cTSInteractionContainer *>(object);
        b.push_back(container->mRefCount);
        b.push_back(uint32_t(container->mInteractions.capacity()));
        for (const auto &held : container->mInteractions) b.push_back(NumberOf(held.Get()));
        for (const auto &interaction : mAll) b.push_back(interaction->mRefCount);
    }
    // Its number, from 1 on (kept as its serial); 0 for none.
    static uint32_t NumberOf(cITSInteraction *interaction) { return interaction ? interaction->GetSerial() : 0; }

private:
    std::vector<std::unique_ptr<cTSInteraction>> mAll;
};

// Few values, so that many are equal, and the ends of both ranges.
void DrawKeys(std::mt19937 &rng, const Interactions &interactions)
{
    static constexpr int16_t kOrders[] = {0, 1, -1, 2, 0x7fff, -0x8000};
    static constexpr uint32_t kPriorities[] = {0, 1, 0xffffffff, 0x10000, 0x7fffffff, 0x80000000};
    const bool few = rng() % 2;
    for (size_t i = 0; i < interactions.Count(); ++i) {
        interactions[i]->SetWord34(few ? kOrders[rng() % std::size(kOrders)] : int16_t(rng() % 200 - 100));
        interactions[i]->mPriority = few ? kPriorities[rng() % std::size(kPriorities)] : uint32_t(rng() % 200) - 100;
    }
}

void DropContainer(Blob &b, void *object)
{
    const uint32_t one = 1;
    std::memcpy(At(object, 4), &one, sizeof(one));
    Destroy(b, object);
}

} // namespace

DIFF_TEST(InteractionContainer_Create, 0x450b00)
{
    AllocatorScope allocator;
    Compare(ctx, "a new object", 0, [&](int side, Blob &b) {
        difftest::AllocationCounter heap;
        void *const object = MakeContainer(side);
        b.push_back(uint32_t(heap.Allocations()));
        b.push_back(uint32_t(heap.Bytes()));
        TableWord(b, side, object, kFace);
        for (uint32_t offset = 4; offset < sizeof(cTSInteractionContainer); offset += 4) b.push_back(vtpair::WordAt(object, offset));
        DropContainer(b, object);
        b.push_back(uint32_t(heap.Blocks()));
    });
}

DIFF_TEST(InteractionContainer_UnknownSlots, 0x4515a0)
{
    AllocatorScope allocator;
    sided::UnknownSlots(ctx, {sizeof(cTSInteractionContainer), 4, {kFace}, {0, 0}, 7,
                              {0, 1, 2, cITSInteractionContainer::kIid, cITSInteractionContainer::kIid + 1}, &MakeContainer});
    for (const uint32_t id : {0u, 1u, cITSInteractionContainer::kIid})
        Compare(ctx, "QueryInterface into null", id, [&](int side, Blob &b) {
            void *const object = MakeContainer(side);
            b.push_back(CallSlot<uint8_t>(object, 0, id, static_cast<void **>(nullptr)));
            b.push_back(vtpair::WordAt(object, 4));
            DropContainer(b, object);
        });
}

// Random runs of the slots; the state after every call.
DIFF_TEST(InteractionContainer_Runs, 0x44f6e0)
{
    AllocatorScope allocator;
    const Interactions interactions(24);
    uint32_t got = 0, none = 0;
    for (const uint32_t seed : fuzz::Seeds(400))
        Compare(ctx, "a run", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            DrawKeys(rng, interactions);
            void *const object = MakeContainer(side);
            for (int step = 0; step < 40; ++step) {
                const uint32_t count = CallSlot<uint32_t>(object, 5);
                b.push_back(count);
                if (rng() % 3) {
                    cITSInteraction *const added = rng() % 10 ? interactions[rng() % interactions.Count()] : nullptr;
                    CallSlot<void>(object, 3, added);
                } else if (count != 0) {
                    const uint32_t number = interactions.NumberOf(CallSlot<cITSInteraction *>(object, 4, uint32_t(rng() % count)));
                    b.push_back(number);
                    if (side == 1) number ? ++got : ++none;
                }
                interactions.AddState(b, object);
            }
            DropContainer(b, object);
            for (size_t i = 0; i < interactions.Count(); ++i) b.push_back(interactions[i]->mRefCount); // every count given back
        });
    fuzz::RequireOccurred(ctx, "an interaction", got, 200);
    fuzz::RequireOccurred(ctx, "an empty element", none, 20);
}

// Every length the sort treats differently: by insertion up to 32, merged above (runs of 32), with a buffer of its own
// above 2048.
DIFF_TEST(InteractionContainer_Sort, 0x451da0)
{
    AllocatorScope allocator;
    const Interactions interactions(5000);
    uint32_t moved[2] = {}, kept = 0, withNone = 0, large = 0;
    const auto sort = [&](uint32_t seed, size_t count, uint32_t key, uint32_t noneOneIn) {
        Compare(ctx, "Sort", seed, [&](int side, Blob &b) {
            std::mt19937 rng(seed);
            void *const object = MakeContainer(side);
            for (size_t i = 0; i < count; ++i) {
                interactions[i]->SetWord34(int16_t(rng() % 9 ? rng() % 30 - 15 : rng()));
                interactions[i]->mPriority = rng() % 9 ? uint32_t(rng() % 30) - 15 : uint32_t(rng());
                const bool none = noneOneIn != 0 && rng() % noneOneIn == 0;
                CallSlot<void>(object, 3, static_cast<cITSInteraction *>(none ? nullptr : interactions[i]));
            }
            CallSlot<void>(object, 6, key);
            const auto &sorted = static_cast<cTSInteractionContainer *>(object)->mInteractions;
            bool inOrder = true, hasNone = false;
            for (size_t i = 0; i < count; ++i) {
                const uint32_t number = Interactions::NumberOf(sorted[i].Get());
                b.push_back(number);
                b.push_back(number ? sorted[i].Get()->AddRef() : 0);
                if (number) sorted[i].Get()->Release();
                if (number == 0) hasNone = true;
                else if (number != i + 1) inOrder = false;
            }
            if (side == 1) {
                if (key < 2 && !inOrder) ++moved[key];
                if (key >= 2 && inOrder) ++kept;
                if (hasNone) ++withNone;
                if (count > 2048) ++large;
            }
            DropContainer(b, object);
            for (size_t i = 0; i < count; ++i) b.push_back(interactions[i]->mRefCount);
        });
    };
    static constexpr uint32_t kOtherKeys[] = {2, 0x100, 0x80000000, 0xffffffff};
    for (const uint32_t seed : fuzz::Seeds(900)) {
        std::mt19937 rng(seed ^ 0x51a37);
        static constexpr size_t kEdges[] = {0, 1, 2, 31, 32, 33, 34, 64, 65, 128, 129};
        const size_t count = rng() % 3 == 0 ? kEdges[rng() % std::size(kEdges)] : rng() % 200;
        const uint32_t key = rng() % 10 == 0 ? kOtherKeys[rng() % std::size(kOtherKeys)] : rng() % 2;
        sort(seed, count, key, rng() % 3 == 0 ? 2 + rng() % 20 : 0);
    }
    for (const uint32_t key : {0u, 1u})
        for (const size_t count : {size_t(2048), size_t(2049), size_t(5000)}) sort(uint32_t(count) + key, count, key, 0);
    fuzz::RequireOccurred(ctx, "sorted for the menu", moved[0], 100);
    fuzz::RequireOccurred(ctx, "sorted by priority", moved[1], 100);
    fuzz::RequireOccurred(ctx, "another key", kept, 10);
    fuzz::RequireOccurred(ctx, "a sort with empty elements", withNone, 50);
    fuzz::RequireOccurred(ctx, "a sort with a buffer of its own", large, 4);
}
