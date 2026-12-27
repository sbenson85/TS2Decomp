#pragma once
// A user tool, or an undo record, made and destroyed by its own side in the object tool's world
// (tests/user_tool_object_fx.h), and slots of its table replaced for the length of a test.
#include "user_tool_object_fx.h"

#include "fuzz_helpers.h"
#include "vt_pairs.h"

#include <cstdint>
#include <cstring>
#include <new>

namespace madefx {

using namespace toolfx;

inline vtpair::Side VtSide() { return gSide ? vtpair::Side::Ours : vtpair::Side::Original; }
inline bool HasTable(const void *object, uint32_t offset, uint32_t gameTable)
{
    return vtpair::IsTableOf(vtpair::WordAt(object, offset), VtSide(), gameTable);
}

// CompareSides with the number of trials and the draws moved by the environment (tests/fuzz_helpers.h).
template <class Body> void CompareSeeded(difftest::Context &ctx, size_t outcomes, uint32_t trials, Body body)
{
    CompareSides(ctx, outcomes, fuzz::SeedCount(trials), [&](Rng &rng) {
        rng.state += fuzz::SeedOffset() * 2246822519u;
        body(rng);
    });
}

// An object of class T of the current side's: the original's constructor and destructor are at the RVAs. It lies at the same
// address on both sides.
template <class T> class Made {
public:
    static constexpr int kSlots = 80;

    Made(difftest::Context &ctx, uint32_t constructor, uint32_t destructor)
        : mDestroy(ctx.Original<void(__thiscall *)(void *)>(destructor))
    {
        std::memset(sBytes, 0xcd, sizeof(sBytes));
        void *const made = gSide ? ::new (sBytes) T : ctx.Original<void *(__thiscall *)(void *)>(constructor)(sBytes);
        if (made != sBytes) Log("the constructor returned another block");
        std::memcpy(&mTable, sBytes, sizeof(mTable));
    }
    ~Made()
    {
        std::memcpy(sBytes, &mTable, sizeof(mTable));
        if (gSide) Get()->T::~T();
        else mDestroy(sBytes);
    }
    Made(const Made &) = delete;
    Made &operator=(const Made &) = delete;

    T *Get() { return reinterpret_cast<T *>(sBytes); }
    T *operator->() { return Get(); }

    // Calls the slot of the object's table, as the game does.
    template <class R, class... A> R Slot(int slot, A... arguments)
    {
        return reinterpret_cast<R(__thiscall *)(void *, A...)>(TableOf()[slot])(sBytes, arguments...);
    }
    // From now on the slot answers with the lambda (self, edx, arguments...).
    template <class L> void Replace(int slot, int slots, L lambda)
    {
        static_assert(sizeof(T) >= 4);
        if (TableOf() != mCopy) {
            std::memcpy(mCopy, mTable, size_t(slots) * sizeof(void *));
            void **const copy = mCopy;
            std::memcpy(sBytes, &copy, sizeof(copy));
        }
        mCopy[slot] = CodeOf(lambda, &L::operator());
    }

private:
    void **TableOf() const
    {
        void **table;
        std::memcpy(&table, sBytes, sizeof(table));
        return table;
    }
    template <class L, class R, class... A> static void *CodeOf(L lambda, R (L::*)(A...) const)
    {
        R(__fastcall *const code)(A...) = lambda;
        return reinterpret_cast<void *>(code);
    }

    alignas(8) static inline uint8_t sBytes[sizeof(T)];
    void(__thiscall *mDestroy)(void *);
    void **mTable;
    void *mCopy[kSlots];
};

} // namespace madefx
