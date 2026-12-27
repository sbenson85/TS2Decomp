#pragma once
// Shared by the tests of the HIT audio classes (hit_audio_property_sets.cpp, hit_audio_objects.cpp; lane 261223o). Each test runs
// the same steps on the image's object, built by its original constructor and called through the game's vtables, and on ours,
// built by the constructor's hook and called through our vtables (tests/cas_data_fixture.h says how the sides are compared).
#include "cas_data_fixture.h"
#include "test_helpers.h"

#include "rz/cRZString.h"

#include <cstdint>
#include <direct.h>
#include <new>
#include <string>

namespace hitfx {

using namespace casdata;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

constexpr uint32_t kUntouched = 0xcdcdcdcd; // an out-parameter before the call

// Our class's vtable at `offset`, from an object built with `args` on a scratch buffer.
template <class T, uint32_t kOffset, class... Args> const void *OurTable(const Args &...args)
{
    alignas(8) uint8_t buffer[sizeof(T)];
    T *const object = ::new (buffer) T(args...);
    const void *const table = shape::VTableAt(buffer, kOffset);
    object->T::~T();
    return table;
}

// A block of the heap both sides free from, not zero.
inline void *RawBlock(size_t size)
{
    void *const block = ::operator new(size);
    std::memset(block, 0xcd, size);
    return block;
}

struct Slot {
    unsigned slot;
    unsigned args;
    char answer; // 'b' al, 'w' the whole eax, 'v' nothing
};

// Calls a slot with `count` argument words; `left` gets what the callee did not pop.
inline uint32_t CallWords(void *face, unsigned slot, unsigned count, const uint32_t *args, int32_t *left)
{
    uint32_t answer;
    int32_t rest;
    __asm {
        push esi
        push edi
        mov edi, esp
        mov ecx, count
        mov edx, args
    next:
        test ecx, ecx
        jz ready
        push dword ptr [edx + ecx * 4 - 4]
        dec ecx
        jmp next
    ready:
        mov ecx, face
        mov eax, [ecx]
        mov edx, slot
        call dword ptr [eax + edx * 4]
        mov answer, eax
        mov eax, edi
        sub eax, esp
        mov rest, eax
        mov esp, edi
        pop edi
        pop esi
    }
    *left = rest;
    return answer;
}

// The slots that answer a constant or a word of the object: called with random words, the answer and the stack logged.
template <size_t N> void CallPlainSlots(void *face, const Slot (&slots)[N], std::mt19937 &rng)
{
    for (const Slot &s : slots) {
        uint32_t args[8];
        for (uint32_t &a : args) a = rng();
        int32_t left = 0;
        const uint32_t answer = CallWords(face, s.slot, s.args, args, &left);
        Ev(s.slot);
        Ev(uint32_t(left));
        if (s.answer == 'b') Ev(answer & 0xff);
        if (s.answer == 'w') Ev(answer);
    }
}

// A call in the image sent to another function (a call the C runtime of the image cannot serve).
struct CallSite {
    uint8_t *site;
    uint8_t saved[5];
    CallSite(uint32_t rva, const void *target) : site(GameAddress<uint8_t>(rva))
    {
        std::memcpy(saved, site, 5);
        DWORD old;
        VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
        const int32_t rel = int32_t(P(target) - (P(site) + 5));
        site[0] = 0xe8;
        std::memcpy(site + 1, &rel, 4);
        FlushInstructionCache(GetCurrentProcess(), site, 5);
    }
    ~CallSite()
    {
        std::memcpy(site, saved, 5);
        FlushInstructionCache(GetCurrentProcess(), site, 5);
    }
    CallSite(const CallSite &) = delete;
    CallSite &operator=(const CallSite &) = delete;
};
// The current directory, for the image's MakeAbsolutePath (0x1c1655): the runner's C runtime asked on both sides.
struct CurrentDirectory {
    CallSite drive{0x1c16c8, shape::CodeOf(&::_getdrive)};
    CallSite directory{0x1c16f2, shape::CodeOf(&::_getdcwd)};
};

} // namespace hitfx
