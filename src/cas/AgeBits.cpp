#include "cas/AgeBits.h"

uint32_t __cdecl AgeIndexBit(uint32_t ageIndex)
{
    switch (ageIndex) {
    case 1: return 2;
    case 2: return 4;
    case 3: return 8;
    default: return 1;
    }
}

uint32_t __cdecl AgeFlagsToCode(uint32_t ageFlags)
{
    const uint8_t low = static_cast<uint8_t>(ageFlags);
    if ((low & 0x20u) != 0u) return 5u;
    if ((low & 0x01u) != 0u) return 0u;
    if ((low & 0x02u) != 0u) return 1u;
    if ((low & 0x04u) != 0u) return 2u;
    if ((low & 0x40u) != 0u) return 7u;
    if ((low & 0x08u) != 0u) return 3u;
    return (low & 0x10u) != 0u ? 4u : 3u;
}

uint32_t __cdecl GenderFlagsToCode(uint32_t genderFlags)
{
    return genderFlags & 1u;
}

uint32_t __cdecl SpeciesFlagsToCode(uint32_t flags)
{
    const uint8_t low = static_cast<uint8_t>(flags);
    if ((low & 0x01u) != 0u) return 0u;
    if ((low & 0x02u) != 0u) return 1u;
    if ((low & 0x04u) != 0u) return 2u;
    return (low & 0x08u) != 0u ? 3u : 0u;
}
