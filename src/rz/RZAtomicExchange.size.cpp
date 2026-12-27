#include "rz/RZAtomicExchange.h"

#include <windows.h>

void *__cdecl RZAtomicExchange(void *volatile *cell, void *value)
{
    return InterlockedExchangePointer(cell, value);
}
