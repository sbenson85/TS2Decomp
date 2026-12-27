#pragma once
// Shared by tests/gz_lua5_command_generator.cpp and tests/ts_simulator_lua_*.cpp: what they add to the Lua fixture
// (gz_lua5_fixture.h, which says how the two sides run): new objects word by word, deleting destructors, and the globals of
// an interpreter.
#include "gz_lua5_fixture.h"
#include "vt_pairs.h"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <string>
#include <vector>

namespace luasim {

using namespace luafx;

inline vtpair::Side PairSide()
{
    return gSide == Side::Original ? vtpair::Side::Original : vtpair::Side::Ours;
}

// The words of a new object of `size` bytes: its tables by RVA, small values and constants as they are, any other word as
// "a block" (its address says nothing).
inline void LogWords(const void *object, unsigned size, std::initializer_list<uint32_t> tables)
{
    for (unsigned at = 0; at < size; at += 4) {
        uint32_t word;
        std::memcpy(&word, static_cast<const char *>(object) + at, 4);
        const auto table = std::find_if(tables.begin(), tables.end(),
                                        [word](uint32_t rva) { return vtpair::IsTableOf(word, PairSide(), rva); });
        if (table != tables.end())
            Log("+%x: the table %x", at, *table);
        else if (word < 0x10000 || word >= 0xf0000000 || word == 0x3f800000)
            Log("+%x: %x", at, word);
        else
            Log("+%x: a block", at);
    }
}

// Calls slot `slot` of the table at `face`, a deleting destructor of an object whose block starts at `block`.
inline void DeleteThrough(void *face, unsigned slot, uint32_t flags, shape::DeleteRecorder &deletes, void *block, uint32_t size)
{
    using DeletingDestructor = void *(__thiscall *)(void *object, uint32_t flags);
    DeletingDestructor const destroy = (*static_cast<DeletingDestructor **>(face))[slot];
    deletes.Begin();
    void *const answer = destroy(face, flags);
    deletes.End();
    int ofBlock = 0;
    for (int i = 0; i < deletes.Count(); ++i) ofBlock += deletes.Is(i, block, size);
    Log("destroyed with %u: answers block + %d, deletes of the block %d, any %d", flags,
        int(static_cast<char *>(answer) - static_cast<char *>(block)), ofBlock, deletes.Deleted(block));
    if (!deletes.Deleted(block)) deletes.Begin(), ::operator delete(block), deletes.End();
    deletes.Release();
}

// Asks a face for others, with the counts each answer leaves.
inline void LogInterfaces(cIGZUnknown *face, std::initializer_list<uint32_t> iids)
{
    for (const uint32_t iid : iids) {
        void *out = &gKeep;
        const bool found = face->QueryInterface(iid, &out);
        Log("QueryInterface(%x): %d, %s, at %+d", iid, found, !out ? "null" : out == &gKeep ? "untouched" : "set",
            found ? int(static_cast<char *>(out) - reinterpret_cast<char *>(face)) : 0);
        if (!found) continue;
        LogCountsOf(static_cast<cIGZUnknown *>(out));
        Log("Release %u", face->Release());
    }
}

// Lua code registered by the functions under test: `replaced` by the RVA it had on either side, anything else in the image by
// its own (both sides register the same original there).
struct Code {
    uint32_t rva;
    const void *ours;
};
inline std::string CodeName(const void *code, const std::vector<Code> &replaced)
{
    char text[32];
    for (const Code &entry : replaced) {
        if (code != (gSide == Side::Original ? GameAddress<void>(entry.rva) : entry.ours)) continue;
        std::snprintf(text, sizeof text, "function %x", entry.rva);
        return text;
    }
    const uintptr_t offset = reinterpret_cast<uintptr_t>(code) - reinterpret_cast<uintptr_t>(GameAddress<void>(0));
    if (offset >= 0x1400000) return "test function";
    std::snprintf(text, sizeof text, "function %x", unsigned(offset));
    return text;
}

} // namespace luasim
