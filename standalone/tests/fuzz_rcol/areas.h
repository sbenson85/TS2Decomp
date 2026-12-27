#pragma once
// golden_fuzz_rcol's areas, one per file of this folder.
#include "tests/fuzz/fuzz.h" // golden's harness, fuzz::Random, fuzz::Bytes and fuzz::FaultFile

#include <windows.h>

namespace golden {

Area ResourceFuzz();
Area ImageFuzz();
Area StreamFuzz();
Area PackageStreamFuzz();
Area LuaChunkFuzz();

} // namespace golden

namespace golden::rcol {

using fuzz::Bytes;

// A buffer that ends where memory no one may touch begins: one byte written or read past it faults at once.
class Fenced {
public:
    explicit Fenced(size_t size)
    {
        SYSTEM_INFO system;
        GetSystemInfo(&system);
        const size_t page = system.dwPageSize;
        const size_t used = (size + page - 1) / page * page;
        mBase = static_cast<uint8_t *>(VirtualAlloc(nullptr, used + page, MEM_RESERVE, PAGE_NOACCESS));
        if (!mBase || (used && !VirtualAlloc(mBase, used, MEM_COMMIT, PAGE_READWRITE))) std::abort();
        mData = mBase + used - size;
    }
    ~Fenced() { VirtualFree(mBase, 0, MEM_RELEASE); }
    Fenced(const Fenced &) = delete;
    Fenced &operator=(const Fenced &) = delete;
    uint8_t *Data() const { return mData; }

private:
    uint8_t *mBase = nullptr;
    uint8_t *mData = nullptr;
};

inline void Put32(Bytes &bytes, size_t at, uint32_t value)
{
    if (at + 4 <= bytes.size()) std::memcpy(&bytes[at], &value, 4);
}
inline uint32_t Get32(const Bytes &bytes, size_t at)
{
    uint32_t value = 0;
    if (at + 4 <= bytes.size()) std::memcpy(&value, &bytes[at], 4);
    return value;
}
inline Bytes Cut(const Bytes &bytes, size_t length) { return Bytes(bytes.begin(), bytes.begin() + length); }

} // namespace golden::rcol
