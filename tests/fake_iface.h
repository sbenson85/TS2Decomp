#pragma once
// A test's own drawfx slot table for an interface, from the slots the code under test calls:
//
//   FAKE_IFACE(kPerson, 12, {8, "GetSimObject", ""}, {10, "GetPersonData", "uu", drawfx::Ret::Byte});
//   person.Reset<kPerson>(3);
//
// Slots 0..2 are cIGZUnknown's; a slot that is not listed fails the test when it is called. The kinds are drawfx_core.h's.
#include "drawfx_core.h"

#include <array>
#include <cstring>
#include <initializer_list>

namespace fakeiface {

struct Used {
    unsigned slot;
    const char *name;
    const char *kinds;
    drawfx::Ret ret = drawfx::Ret::Int;
};

constexpr unsigned CountWords(const char *kinds)
{
    unsigned n = 0;
    for (; *kinds; ++kinds)
        if (*kinds < '0' || *kinds > '9') ++n;
    return n;
}

template <size_t N> constexpr std::array<drawfx::Slot, N> Slots(std::initializer_list<Used> used)
{
    using drawfx::Ret;
    using drawfx::Slot;
    std::array<Slot, N> out{};
    for (Slot &s : out) s = Slot{0, Ret::Int, false, "", ""};
    out[0] = Slot{2, Ret::Byte, true, "QueryInterface", "ua"};
    out[1] = Slot{0, Ret::Int, true, "AddRef", ""};
    out[2] = Slot{0, Ret::Int, true, "Release", ""};
    for (const Used &u : used) out[u.slot] = Slot{uint8_t(CountWords(u.kinds)), u.ret, true, u.name, u.kinds};
    return out;
}

} // namespace fakeiface

// What a slot hands out through an out-parameter: `a[2]` of a QueryInterface, say. Counting the reference is the caller's.
inline void GiveOut(uint32_t out, const drawfx::Fake &fake)
{
    const void *const object = &fake;
    std::memcpy(reinterpret_cast<void *>(uintptr_t(out)), &object, sizeof(object));
}

#define FAKE_IFACE(id, count, ...)                                                                                   \
    constexpr auto id##Slots = fakeiface::Slots<count>({__VA_ARGS__});                                               \
    constexpr drawfx::Iface id = {#id, count, id##Slots.data(), false, drawfx::kTestTable}
