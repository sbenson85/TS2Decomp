#pragma once
// Undo records made and destroyed by their own side (over tests/user_tool_made_fx.h): their tables as registered pairs, the
// base's fields in the log, the factory and the deleting destructor compared, and objects with slots of a test's own.
#include "user_tool_made_fx.h"
#include "user_tool_record_fx.h"

#include "ts/cTSUserToolUndoable.h"

#include <cstdint>
#include <cstring>

namespace undofx {

using namespace madefx;

// The compiler's table of T's face.
template <class T, size_t FaceOffset> const void *OwnVTable()
{
    static const T probe;
    const void *table;
    std::memcpy(&table, reinterpret_cast<const uint8_t *>(&probe) + FaceOffset, sizeof(table));
    return table;
}

inline nTSWorld::cIWorldDB *WorldOfTests() { return reinterpret_cast<nTSWorld::cIWorldDB *>(&W().worldDb); }

template <class T> void LogBase(T *record)
{
    auto *const base = static_cast<cTSUserToolUndoable *>(record);
    Log("tables %d %d", HasTable(record, 0, T::kVTable), HasTable(record, 4, T::kMessageVTable));
    Log("base %u %d %u %s %d %08x %u %u, listens for %zu", base->mRefCount, base->mListenForMessages, base->mState,
        Name(base->mWorldDB).c_str(), base->mFlag, Bits(base->mValueToFloor), base->mActionType, base->mSubType,
        base->mMessageIds.size());
    Log("children %zu %zu %zu", base->mPreChildren.size(), base->mMidChildren.size(), base->mPostChildren.size());
}

// A record as Init leaves it.
template <class T> struct MadeRecord : Made<T> {
    MadeRecord(difftest::Context &ctx, uint32_t constructor, uint32_t destructor) : Made<T>(ctx, constructor, destructor)
    {
        this->Get()->mWorldDB = WorldOfTests();
    }
};

inline void LogLeft(const difftest::AllocationCounter &allocations)
{
    Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
}

// Makes an object with the factory and destroys it through its table: with each flag; bit 0 alone says whether the block
// goes. `prepare` fills it.
template <class T, class Prepare>
void CompareCreateAndDelete(difftest::Context &ctx, uint32_t create, int slot, uint32_t baseTable, Prepare prepare)
{
    const auto original = ctx.Original<void *(__cdecl *)()>(create);
    CompareSides(ctx, 4, 400, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(T::Create()) : original();
        Log("holds %llu", static_cast<unsigned long long>(allocations.Blocks()));
        prepare(static_cast<T *>(block), rng);
        const uint32_t flags = rng.Below(4);
        void **const table = *static_cast<void ***>(block);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[slot])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) {
            Log("base table %d", HasTable(block, 0, baseTable));
            ::operator delete(block, sizeof(T));
        }
        LogLeft(allocations);
    });
}

// The table of the world's objects with some slots of a test's own; Use() after each Reset.
class ObjectTable {
public:
    static constexpr size_t kSlots = 359;

    template <class L> ObjectTable &On(int slot, L lambda)
    {
        mOwn.On(int(mCount), lambda);
        mWhere[mCount++] = slot;
        return *this;
    }
    void Use()
    {
        for (FakeObject &object : W().object) {
            if (!mFilled) {
                std::memcpy(mSlots, *static_cast<void *const *>(static_cast<const void *>(&object)), sizeof(mSlots));
                for (size_t i = 0; i < mCount; ++i) mSlots[mWhere[i]] = mOwn.Slots()[i];
                mFilled = true;
            }
            void **const table = mSlots;
            std::memcpy(static_cast<void *>(&object), &table, sizeof(table));
        }
    }

private:
    Table mOwn;
    int mWhere[16] = {};
    size_t mCount = 0;
    bool mFilled = false;
    void *mSlots[kSlots] = {};
};

} // namespace undofx
