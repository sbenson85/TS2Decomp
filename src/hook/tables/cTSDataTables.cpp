#include "hook/hooks.h"
#include "ts/DataTableValue.h"
#include "ts/cTSDataTables.h"

// Standalone shape (docs/standalone-shape.md): the game creates every data table object through the factory 0xb62a80
// (operator new + the constructor inline), so that hook gives every object our vtables. The class's slots are reached only
// through those vtables (no adapter, trapped under Hooks.cTSDataTables_Create=1) except GetGZCLSID (a direct call of the
// cTSCommonCOMDirector constructor) and QueryInterface (the game's +4 / +8 thunks jump to it).
// The values and tables of the cells (DataTableValue) are used by the game's code too (stack values, other tables of the
// same type): its entry points keep adapters.
namespace {

using A = cTSDataTablesAdapters;
using V = DataTableValueAdapters;

const HookSpec kHooks[] = {
    {"cTSDataTables_Create", 0xb62a80, 32, 0x979f5a65, reinterpret_cast<void *>(&cTSDataTables::Create)},
    {"cTSDataTables_GetGZCLSID", 0xb62ae0, 6, 0xd6f6bdf4, reinterpret_cast<void *>(&A::GetGZCLSID)},
    {"cTSDataTables_QueryInterface", 0xb63200, 32, 0xb766c493, reinterpret_cast<void *>(&A::QueryInterface)},
    {"DataTableValue_Construct", 0xb61fd0, 13, 0xcb05dc4f, reinterpret_cast<void *>(&V::Construct)},
    {"DataTableValue_ConstructInt", 0xb61fa0, 15, 0x9f5d3839, reinterpret_cast<void *>(&V::ConstructInt)},
    {"DataTableValue_ConstructString", 0xb61fb0, 28, 0xdb742ce9, reinterpret_cast<void *>(&V::ConstructString)},
    {"DataTableValue_ConstructCopy", 0xb61f80, 29, 0x60918165, reinterpret_cast<void *>(&V::ConstructCopy)},
    {"DataTableValue_Assign", 0xb624c0, 19, 0xaf46d4fd, reinterpret_cast<void *>(&V::Assign)},
    {"DataTableValue_Destruct", 0xb62340, 32, 0x428cf902, reinterpret_cast<void *>(&V::Destruct)},
    {"DataTableValue_AsFloat", 0xb62840, 32, 0x22492420, reinterpret_cast<void *>(&V::AsFloat)},
    {"DataTableValue_AsInt", 0xb62890, 32, 0x07eae554, reinterpret_cast<void *>(&V::AsInt)},
    {"DataTableValue_SetFloat", 0xb638e0, 26, 0x7e6c139f, reinterpret_cast<void *>(&V::SetFloat)},
    {"DataTableValue_SetInt", 0xb63900, 22, 0x278d234b, reinterpret_cast<void *>(&V::SetInt)},
    {"DataTableValue_SetUint", 0xb63b80, 22, 0xf3c72ea5, reinterpret_cast<void *>(&V::SetUint)},
    {"DataTableValue_SetBool", 0xb638c0, 22, 0xe45dbe94, reinterpret_cast<void *>(&V::SetBool)},
    {"DataTableValue_SetString", 0xb63920, 32, 0xf92c643b, reinterpret_cast<void *>(&V::SetString)},
    {"DataTableValue_SetTable", 0xb63950, 32, 0x7e2e300c, reinterpret_cast<void *>(&V::SetTable)},
    {"DataTableValue_Equals", 0xb624e0, 32, 0x927bffe4, reinterpret_cast<void *>(&V::Equals)},
    {"DataTableValue_Hash", 0xb62690, 32, 0x0882dbf2, reinterpret_cast<void *>(&V::Hash)},
    {"DataTableValue_Write", 0xb63c10, 32, 0xdd798966, reinterpret_cast<void *>(&V::Write)},
    {"DataTableValue_Read", 0xb63340, 32, 0x46af1b31, reinterpret_cast<void *>(&V::Read)},
    {"DataTableValue_WriteEntries", 0xb63eb0, 32, 0xee62327d, reinterpret_cast<void *>(&V::WriteEntries)},
    {"DataTableValue_ReadEntries", 0xb63540, 32, 0x18e42005, reinterpret_cast<void *>(&V::ReadEntries)},
};
REGISTER_HOOKS(kHooks);

} // namespace
