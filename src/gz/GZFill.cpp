#include "gz/GZFill.h"

void __cdecl GZFillDwords(void *dst, uint32_t value, uint32_t count)
{
    uint32_t *out = static_cast<uint32_t *>(dst);
    for (uint32_t i = 0; i < count; ++i) out[i] = value;
}
