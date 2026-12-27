#pragma once
#include <type_traits>

// 0x1bdbbe (__cdecl; RZAtomicAdd's neighbour, rz/cRZRefCount.h): stores `value` in the cell and returns what was there, in one
// step for the other threads.
void *__cdecl RZAtomicExchange(void *volatile *cell, void *value);

// The same for a pointer that has a type.
template <class T> T *RZAtomicExchange(T *&cell, std::type_identity_t<T> *value)
{
    return static_cast<T *>(RZAtomicExchange(reinterpret_cast<void *volatile *>(&cell), static_cast<void *>(value)));
}
