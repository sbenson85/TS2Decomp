#pragma once
#include <cstdint>

// The types of roof (cITSProductRoof::GetRoofId) as the build catalogue groups them (RVAs 1.18.0.187). The other group, the
// mansard to the diagonal tall gable, is thumbscene::IsMansardToDiagonalRoofType (ui/cTSUIThumbnailFactoryBuildScene.h).

// 0x7ffdf0 (__cdecl): the three types the catalogue only offers with the tools for apartment buildings.
bool __cdecl IsApartmentRoofType(uint32_t roofType);
// 0x7ffe00 (__cdecl): every other type there is, and those three.
bool __cdecl IsBasicRoofType(uint32_t roofType);
