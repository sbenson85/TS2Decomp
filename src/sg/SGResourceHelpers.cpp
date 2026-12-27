#include "sg/SGResourceHelpers.h"

#include "rz/StaticGetters2.h"

namespace SGResourceHelpers {

uint32_t cSignBitBeforeThis::SignBit()
{
    // The full 32-bit eax is the result (callers use all of it); shr by 31 leaves only bit 31.
    const uint32_t word = *reinterpret_cast<const uint32_t *>(reinterpret_cast<const uint8_t *>(this) - 8);
    return word >> 31;
}

void *cSGSecondary::VirtualBase()
{
    uint8_t *const vbptr = *reinterpret_cast<uint8_t **>(Bytes() - 0x14);
    const int32_t displacement = *reinterpret_cast<const int32_t *>(vbptr + 4);
    return Bytes() + displacement - 0x14;
}

void *cSGSecondary::VirtualBaseIfObject()
{
    // lea eax,[ecx-0x30]; test; a null object returns that null in eax without reading the vbptr.
    if (Bytes() - 0x30 == nullptr) return nullptr;
    return VirtualBase();
}

const char *cSGSecondary::GetName()
{
    return reinterpret_cast<const ServiceCell *>(Bytes() - 0x10)->GetText();
}

} // namespace SGResourceHelpers
