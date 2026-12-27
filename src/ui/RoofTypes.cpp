// The types of roof as the build catalogue groups them (src/ui/RoofTypes.h). Built /O2 as the game's.
#include "ui/RoofTypes.h"

bool __cdecl IsApartmentRoofType(uint32_t roofType) { return roofType >= 0x17 && roofType <= 0x19; }

bool __cdecl IsBasicRoofType(uint32_t roofType)
{
    return roofType <= 5 || (roofType >= 0xc && roofType <= 0x16) || (roofType >= 0x1a && roofType <= 0x20) ||
           IsApartmentRoofType(roofType);
}
