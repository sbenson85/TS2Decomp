#include "ts/cTSProductInfo.h"

uint32_t __cdecl cTSProductInfo::RunningProduct() { return kRunningProduct; }

uint32_t __cdecl cTSProductInfo::RunningProductMask() { return 1u << kRunningProduct; }
