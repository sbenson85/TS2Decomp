#pragma once
// operator new failing one chosen allocation (cProxyManager's null checks). The image's 0x824632 and our nothrow form
// answer null; our throwing form throws, as the real one does, so a `new` that lost its nothrow shows.
#include "code_patch.h"

#include <cstdlib>
#include <new>

namespace proxyfx {

inline int gNews, gFailNew;
inline void *__cdecl NewOrNull(size_t bytes) { return gNews++ == gFailNew ? nullptr : std::malloc(bytes ? bytes : 1); }
inline void *__cdecl NewNothrow(size_t bytes, const std::nothrow_t &) { return NewOrNull(bytes); }
inline void *__cdecl NewThrowing(size_t bytes)
{
    void *const block = NewOrNull(bytes);
    if (!block) throw std::bad_alloc();
    return block;
}

// Fails allocation number `fail` (from 0) while alive.
struct FailNew {
    shape::CodePatch image{0x824632u, reinterpret_cast<const void *>(&NewOrNull)};
    shape::CodePatch ours{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                          reinterpret_cast<const void *>(&NewThrowing)};
    shape::CodePatch oursNothrow{
        reinterpret_cast<void *>(static_cast<void *(*)(size_t, const std::nothrow_t &) noexcept>(&::operator new)),
        reinterpret_cast<const void *>(&NewNothrow)};
    explicit FailNew(int fail) { gNews = 0, gFailNew = fail; }
};

} // namespace proxyfx
