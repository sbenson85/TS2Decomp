#pragma once
// The framework's word fill: `count` copies of `value` from `dst` on (0x1b2d0a). Buffers, device-state tables and the
// animation outlets zero their arrays with it.
#include <cstdint>

void __cdecl GZFillDwords(void *dst, uint32_t value, uint32_t count);
