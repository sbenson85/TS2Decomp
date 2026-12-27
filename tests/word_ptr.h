#pragma once
// A test's random or recorded word handed to a typed pointer parameter. The slots take pointers (a sender, an
// attribute value, a bound, a frame); the original is called with the same word, so both sides see the same bits.
// `AsPtr(word)` converts to whatever pointer the parameter wants; it is never dereferenced here.
#include <cstdint>

struct cWordPtr {
    uintptr_t word;
    template <class T> operator T *() const { return reinterpret_cast<T *>(word); }
};

inline cWordPtr AsPtr(uint32_t word) { return {word}; }
inline cWordPtr AsPtr(const void *p) { return {reinterpret_cast<uintptr_t>(p)}; }
