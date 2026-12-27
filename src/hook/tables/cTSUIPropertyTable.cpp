#include "hook/hooks.h"
#include "ui/cTSUIPropertyTable.h"

// ts2core is a static library: name the class's constructor so its object is pulled in (the rows use the C aliases).
#pragma comment(linker, "/include:??0cTSUIPropertyTable@@QAE@XZ")

namespace {

// cTSUIPropertyTable whole (a real class: its constructor and destructor by C names; the two slots run as ours).
const HookSpec kHooks[] = {
    {"cTSUIPropertyTable_cTSUIPropertyTable", 0x744927, 32, 0x9e3252ee,
     const_cast<uint8_t *>(&cTSUIPropertyTable_Constructor)},
    {"cTSUIPropertyTable_Destruct", 0x744954, 31, 0x85dc438a, const_cast<uint8_t *>(&cTSUIPropertyTable_Destructor)},
    {"cTSUIPropertyTable_Has", 0x744a5b, 32, 0xf10870b2, reinterpret_cast<void *>(&cTSUIPropertyTableAdapters::Has)},
    {"cTSUIPropertyTable_GetText", 0x744cd6, 32, 0x7690fd0b, reinterpret_cast<void *>(&cTSUIPropertyTableAdapters::GetText)},
    {"cTSUIPropertyTable_GetInt", 0x744cbb, 27, 0xe516c68e, reinterpret_cast<void *>(&cTSUIPropertyTableAdapters::GetInt)},
    {"cTSUIPropertyTable_GetFloat", 0x744c97, 32, 0xad030715, reinterpret_cast<void *>(&cTSUIPropertyTableAdapters::GetFloat)},
    {"cTSUIPropertyTable_GetNumber", 0x744e3c, 32, 0xe09bd94f, reinterpret_cast<void *>(&cTSUIPropertyTableAdapters::GetNumber)},
    {"cTSUIPropertyTable_GetBool", 0x744b68, 32, 0xb01997f4, reinterpret_cast<void *>(&cTSUIPropertyTableAdapters::GetBool)},
    {"cTSUIPropertyTable_LoadFromWindow", 0x744e65, 32, 0xc14fbf5a, reinterpret_cast<void *>(&cTSUIPropertyTableAdapters::LoadFromWindow)},
    {"cTSUIPropertyTable_LoadFromChild", 0x744e87, 32, 0x739aaaed, reinterpret_cast<void *>(&cTSUIPropertyTableAdapters::LoadFromChild)},
    {"cTSUIPropertyTable_AddCaptionProperty", 0x74499a, 32, 0xec70f903, reinterpret_cast<void *>(&cTSUIPropertyTable::AddCaptionProperty)},
};
REGISTER_HOOKS(kHooks);

} // namespace
