// A probe object for small slot tests (tests/small_virtuals_slots.cpp, tests/classes_slots.cpp): a fake vtable whose
// slots log their calls and answer from a seeded generator, so the original and ours can be run on the same object one
// after the other and their call logs and results compared.
//
//   probe::Table table;                       // every slot unset (a call to one would crash: none is expected)
//   table.Set<25, 1>();                       // slot 25 takes one stack argument (thiscall, ret 4)
//   probe::Reset(seed); r0 = original(...); auto log0 = probe::Log();
//   probe::Reset(seed); r1 = ours(...);     auto log1 = probe::Log();
//
// Each logged call is the slot, the receiver and the arguments. Answers: probe::Wanted() (a value the caller compares
// against), 0 or 1, garbage above al with 0 or 1 in al, or a random word, so bool and int callers both see every case.
#pragma once

#include <cstdint>
#include <random>
#include <vector>

namespace probe {

inline std::vector<uint32_t> &Log()
{
    static std::vector<uint32_t> log;
    return log;
}
inline std::mt19937 &Generator()
{
    static std::mt19937 gen;
    return gen;
}
inline uint32_t &Wanted()
{
    static uint32_t wanted = 0;
    return wanted;
}
// When set, every slot answers this value instead of a drawn one.
inline int64_t &Fixed()
{
    static int64_t fixed = -1;
    return fixed;
}

inline void Reset(uint32_t seed)
{
    Log().clear();
    Log().reserve(1024); // no growth (and free) inside a delete-recording window
    Generator().seed(seed);
}

inline uint32_t Answer()
{
    if (Fixed() >= 0) return uint32_t(Fixed());
    std::mt19937 &g = Generator();
    switch (g() % 4) {
    case 0: return Wanted();
    case 1: return g() & 1;
    case 2: return (g() & 0xffffff00u) | (g() & 1);
    default: return g();
    }
}

inline uint32_t Word(const void *p) { return uint32_t(uintptr_t(p)); }

template <int N> uint32_t __fastcall Slot0(void *self, void *)
{
    Log().insert(Log().end(), {uint32_t(N), Word(self)});
    return Answer();
}
template <int N> uint32_t __fastcall Slot1(void *self, void *, uint32_t a)
{
    Log().insert(Log().end(), {uint32_t(N), Word(self), a});
    return Answer();
}
template <int N> uint32_t __fastcall Slot2(void *self, void *, uint32_t a, uint32_t b)
{
    Log().insert(Log().end(), {uint32_t(N), Word(self), a, b});
    return Answer();
}

// A vtable of up to 128 slots; Set<N, Args>() fills slot N with a logging stub popping Args stack words.
struct Table {
    void *slots[128] = {};
    template <int N, int Args> void Set()
    {
        static_assert(Args >= 0 && Args <= 2, "zero to two stack arguments");
        if constexpr (Args == 0) slots[N] = reinterpret_cast<void *>(&Slot0<N>);
        else if constexpr (Args == 1) slots[N] = reinterpret_cast<void *>(&Slot1<N>);
        else slots[N] = reinterpret_cast<void *>(&Slot2<N>);
    }
};

// An object of the probe: its first word is the table; the rest is free for the test.
struct Object {
    const void *vtable;
    uint32_t words[15];
};

} // namespace probe
