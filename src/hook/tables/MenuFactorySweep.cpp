#include "hook/hooks.h"
#include "rz/MenuFactorySweep.h"
#include "ui/cTSWinGenTransp.h"

namespace {

// COM class factories (each hook target is what tools/gen_com_factories.py wires to our director) and the UI service
// base's constructor. cTSWinGenTransp's own members are trapped behind its factory, the only code that builds one.
const HookSpec kHooks[] = {
    {"cTSTreeTableEntry_Create", 0x432880, 32, 0xb1b4ad4c, reinterpret_cast<void *>(&CreateTreeTableEntry)},
    {"cGZWinGen_Create", 0x937f90, 32, 0x0ad1d1e3, reinterpret_cast<void *>(&CreateWinGen)},
    {"cGZWinText_Create", 0x92f81e, 25, 0x4640e393, reinterpret_cast<void *>(&CreateWinText)},
    {"cGZWinBtn_Create", 0x935599, 32, 0x177166ec, reinterpret_cast<void *>(&CreateWinBtn)},
    {"cGZWinScrollbar2_Create", 0x959b50, 25, 0x98fe2485, reinterpret_cast<void *>(&CreateWinScrollbar2)},
    {"cGZDBSerialRecordAsIGZFile_Create", 0x9b3100, 27, 0xbcdaa101,
     reinterpret_cast<void *>(&CreateSerialRecordAsFile)},
    {"cGZDBSegmentPackedFile_Create", 0x9b30d0, 32, 0x7e51f502, reinterpret_cast<void *>(&CreateSegmentPackedFile)},
    {"cGZDBSegmentDirectoryFiles_Create", 0x9b3090, 27, 0x6a660542,
     reinterpret_cast<void *>(&CreateSegmentDirectoryFiles)},
    {"cBaseParser_Create", 0xb027e0, 32, 0xe8e9381d, reinterpret_cast<void *>(&nGZCommandParser::CreateBaseParser)},
    {"cRZFile_Create", 0x1c1834, 25, 0x6d867ddc, reinterpret_cast<void *>(&CreateRZFile)},
    {"cTSPersistContext_Create", 0x1fa840, 32, 0x45105f9a, reinterpret_cast<void *>(&CreatePersistContext)},
    {"cTSWinGenTransp_Create", 0x62a36b, 32, 0x4528f66d, reinterpret_cast<void *>(&cTSWinGenTransp::Create)},
    {"cTSUIService_Construct", 0x75f30d, 13, 0x9be6b801,
     reinterpret_cast<void *>(&ConstructUIService)},
};
REGISTER_HOOKS(kHooks);

} // namespace
