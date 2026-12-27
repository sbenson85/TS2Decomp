// Scope guard for state a test overwrites (an image global, a vtable slot, a thread's static epoch, one of our own
// pointers): copies its bytes when made and writes them back when the scope ends, whether the test returns or throws a C++
// exception. (A crash the harness catches with SEH runs no destructor, so this guard cannot help there.) Make it before
// the first write.
#pragma once

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <memory>
#include <type_traits>
#include <vector>

class ScopedRestore {
public:
    ScopedRestore(void *at, std::size_t size)
        : mAt(static_cast<std::uint8_t *>(at)), mSaved(mAt, mAt + size)
    {
    }
    template <typename T> explicit ScopedRestore(T &state) : ScopedRestore(std::addressof(state), sizeof(state))
    {
        static_assert(std::is_trivially_copyable_v<T>);
    }
    ScopedRestore(const ScopedRestore &) = delete;
    ScopedRestore &operator=(const ScopedRestore &) = delete;
    ~ScopedRestore() { std::memcpy(mAt, mSaved.data(), mSaved.size()); }

private:
    std::uint8_t *mAt;
    std::vector<std::uint8_t> mSaved;
};
