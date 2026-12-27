#include "hook/hooks.h"
#include "ts/cTSBaseLotInfo.h"

// cTSBaseLotInfo in the standalone shape (docs/standalone-shape.md): the constructors, Clone and the class factory 0x4c9120
// build our class, so the game reaches our slots directly; the slot entries are adapters for direct calls and for records
// still carrying the game's vtables.
namespace {

using A = cTSBaseLotInfoAdapters;
#define ADAPTER(f) reinterpret_cast<void *>(&A::f)

const HookSpec kHooks[] = {
    {"cTSBaseLotInfo_Construct", 0x4c86c0, 32, 0x17def1f6, ADAPTER(Construct)},
    {"cTSBaseLotInfo_ConstructFrom", 0x4c83d0, 32, 0x137ae510, ADAPTER(ConstructFrom)},
    {"cTSBaseLotInfo_CopyConstruct", 0x4c8120, 32, 0x2dbe3590, ADAPTER(CopyConstruct)},
    {"cTSBaseLotInfo_DeletingDestructor", 0x4c8dc0, 32, 0x8677dd98, ADAPTER(DeletingDestructor)},
    {"cTSBaseLotInfo_Create", 0x4c9120, 32, 0x1c06cbaa, reinterpret_cast<void *>(&cTSBaseLotInfo::Create)},
    {"cTSBaseLotInfo_QueryInterface", 0x4ca000, 32, 0x3c625369, ADAPTER(QueryInterface)},
    {"cTSBaseLotInfo_Clone", 0x4c9050, 32, 0xdbaf2e99, ADAPTER(Clone)},
    {"cTSBaseLotInfo_SetSize", 0x4cb7a0, 21, 0x2f61cfeb, ADAPTER(SetSize)},
    {"cTSBaseLotInfo_GetInnerSize", 0x4c97e0, 32, 0x62cefef8, ADAPTER(GetInnerSize)},
    {"cTSBaseLotInfo_SetLotType", 0x4cb7d0, 14, 0x94b9973a, ADAPTER(SetLotType)},
    {"cTSBaseLotInfo_GetLotType", 0x4c9c20, 32, 0x50a53273, ADAPTER(GetLotType)},
    {"cTSBaseLotInfo_SetRotation", 0x4cb200, 14, 0xf53455db, ADAPTER(SetRotation)},
    {"cTSBaseLotInfo_GetRotation", 0x4c9390, 5, 0xf032696b, ADAPTER(GetRotation)},
    {"cTSBaseLotInfo_SetRoadHeight", 0x4cb210, 21, 0x9ecf4679, ADAPTER(SetRoadHeight)},
    {"cTSBaseLotInfo_GetRoadHeight", 0x4c93a0, 7, 0x30d0dbcd, ADAPTER(GetRoadHeight)},
    {"cTSBaseLotInfo_SetRoadOnSide", 0x4cb5f0, 32, 0x77e84bff, ADAPTER(SetRoadOnSide)},
    {"cTSBaseLotInfo_HasRoadOnSide", 0x4c9c60, 19, 0x6105608b, ADAPTER(HasRoadOnSide)},
    {"cTSBaseLotInfo_SetHeights", 0x4cb270, 32, 0xbf2bac70, ADAPTER(SetHeights)},
    {"cTSBaseLotInfo_GetHeights", 0x4c9400, 32, 0x2ae1e4cd, ADAPTER(GetHeights)},
    {"cTSBaseLotInfo_SetName", 0x4cb4a0, 24, 0x4ad6cc0d, ADAPTER(SetName)},
    {"cTSBaseLotInfo_SetNameText", 0x4cb4c0, 32, 0x4662cac4, ADAPTER(SetNameText)},
    {"cTSBaseLotInfo_SetDescription", 0x4cb3f0, 24, 0x20bae5e6, ADAPTER(SetDescription)},
    {"cTSBaseLotInfo_MarkChanged", 0x4cb250, 13, 0xf2c7051a, ADAPTER(MarkChanged)},
    {"cTSBaseLotInfo_ClearFlags", 0x4c8ff0, 28, 0xe47a5f64, ADAPTER(ClearFlags)},
    {"cTSBaseLotInfo_HasFlags", 0x4c9c80, 17, 0x3e12ee94, ADAPTER(HasFlags)},
    {"cTSBaseLotInfo_SetExtraFlags", 0x4cb350, 20, 0x05206d24, ADAPTER(SetExtraFlags)},
    {"cTSBaseLotInfo_ClearExtraFlags", 0x4c9010, 32, 0xdb552de2, ADAPTER(ClearExtraFlags)},
    {"cTSBaseLotInfo_HasExtraFlags", 0x4c9ca0, 17, 0xb46e8bf7, ADAPTER(HasExtraFlags)},
    {"cTSBaseLotInfo_ResetExtraFlags", 0x4c8fe0, 15, 0xcce13a86, ADAPTER(ResetExtraFlags)},
    {"cTSBaseLotInfo_SetApartmentCount", 0x4cb520, 23, 0xaec7c762, ADAPTER(SetApartmentCount)},
    {"cTSBaseLotInfo_SetRentHigh", 0x4cb550, 23, 0x13177b0d, ADAPTER(SetRentHigh)},
    {"cTSBaseLotInfo_SetRentLow", 0x4cb580, 23, 0x915e8a21, ADAPTER(SetRentLow)},
    {"cTSBaseLotInfo_SetLotClass", 0x4cb3b0, 32, 0x53376219, ADAPTER(SetLotClass)},
    {"cTSBaseLotInfo_ResetLotClass", 0x4c9030, 18, 0x9d237253, ADAPTER(ResetLotClass)},
    {"cTSBaseLotInfo_Write", 0x4cb7e0, 32, 0x7596d036, ADAPTER(Write)},
    {"cTSBaseLotInfo_Read", 0x4ca120, 32, 0x0e0435c3, ADAPTER(Read)},
    {"cTSBaseLotInfo_GetGZCLSID", 0x4c91e0, 6, 0x482774db, ADAPTER(GetGZCLSID)},
    {"cTSBaseLotInfo_Describe", 0x4c9670, 22, 0xe8e094f6, ADAPTER(Describe)},
};
REGISTER_HOOKS(kHooks);

#undef ADAPTER

} // namespace
