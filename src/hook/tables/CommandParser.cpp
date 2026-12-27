#include "hook/hooks.h"
#include "gz/CommandBase.h"
#include "gz/CommandParser.h"

namespace {

namespace cp = nGZCommandParser;

const HookSpec kHooks[] = {
    {"nGZCommandParser_cCommand_Construct", 0xaf7820, 23, 0x06172d51, const_cast<uint8_t *>(&gzcmd_cCommand_Constructor)},
    {"nGZCommandParser_cCommand_Destruct", 0xaf7990, 7, 0xe0ff073d, const_cast<uint8_t *>(&gzcmd_cCommand_Destructor)},
    {"nGZCommandParser_cCommand_vf9", 0xaf7a00, 32, 0x3f1266ef, reinterpret_cast<void *>(&gzcmd::cCommandAdapters::DeletingDestructor)},
    {"nGZCommandParser_cCommand_QueryInterface", 0xaf7c30, 32, 0x4871862e, reinterpret_cast<void *>(&gzcmd::cCommandAdapters::QueryInterface)},
    {"nGZCommandParser_cCommand_Release", 0x1d0be0, 21, 0x3a82d4ac, reinterpret_cast<void *>(&gzcmd::cCommandAdapters::Release)},
    {"nGZCommandParser_cMetaCommand_Destruct", 0xaf79b0, 7, 0x35c8e228, const_cast<uint8_t *>(&gzcmd_cMetaCommand_Destructor)},
    {"nGZCommandParser_cMetaCommand_vf11", 0xaf7a60, 32, 0x6fc48e5a, reinterpret_cast<void *>(&gzcmd::cMetaCommandAdapters::DeletingDestructor)},
    {"nGZCommandParser_cMetaCommand_QueryInterface", 0xaf7ca0, 32, 0xb227de58, reinterpret_cast<void *>(&gzcmd::cMetaCommandAdapters::QueryInterface)},
    {"nGZCommandParser_cBlockCommand_QueryInterface", 0xaf7c00, 32, 0x20da3fbf, reinterpret_cast<void *>(&gzcmd::cBlockCommandAdapters::QueryInterface)},
    {"nGZCommandParser_ThrowUnless", 0xace7d0, 32, 0x05e783c8, reinterpret_cast<void *>(&cp::ThrowUnless)},
    {"nGZCommandParser_ThrowIfNull", 0xafc340, 32, 0x5be29f23, reinterpret_cast<void *>(&cp::ThrowIfNull)},
    {"nGZCommandParser_FormatDecimal", 0x1b111e, 32, 0xda08cebf, reinterpret_cast<void *>(&cp::FormatDecimal)},
    {"nGZCommandParser_FormatGeneral", 0x1b128f, 32, 0xd582e38d, reinterpret_cast<void *>(&cp::FormatGeneral)},
    {"nGZCommandParser_PrintDoubles", 0xb02740, 32, 0x95b51839, reinterpret_cast<void *>(&cp::PrintDoubles)},
    {"nGZCommandParser_KeyRange_EntryBeforeKey", 0xaf6880, 32, 0xb08f2205, MemberAddress(&cp::KeyRange::EntryBeforeKey)},
    {"nGZCommandParser_KeyRange_KeyBeforeEntry", 0xaf68f0, 32, 0x804c9a35, MemberAddress(&cp::KeyRange::KeyBeforeEntry)},
    {"nGZCommandParser_FindEnumRange", 0xaf6300, 32, 0x8feecc4f, reinterpret_cast<void *>(&cp::FindEnumRange)},
    {"nGZCommandParser_EnumTable_Lookup", 0xaf6df0, 32, 0x6c710d9c, MemberAddress(&cp::EnumTable::Lookup)},
    {"nGZCommandParser_cBlockCommandBase_Construct", 0xaf7750, 32, 0x72e6a108, const_cast<uint8_t *>(&gzcmd_cBlockCommand_Constructor)},
    {"nGZCommandParser_cMetaCommand_Construct", 0xaf7860, 16, 0x9ca2e05b, const_cast<uint8_t *>(&gzcmd_cMetaCommand_Constructor)},
    {"nGZCommandParser_NamePool_Construct", 0xaf66b0, 32, 0x2525cde7, const_cast<uint8_t *>(&cp_NamePool_Constructor)},
    {"nGZCommandParser_NamePool_Store", 0xaf69b0, 32, 0xdfb3b7d6, MemberAddress(&cp::NamePool::Store)},
    {"nGZCommandParser_NamePool_Destruct", 0xaf6770, 32, 0x8853beec, const_cast<uint8_t *>(&cp_NamePool_Destructor)},
    {"nGZCommandParser_FoldName", 0xaf6be0, 28, 0xeed71dbf, reinterpret_cast<void *>(&cp::FoldName)},
    {"nGZCommandParser_CommandTable_Find", 0xaf7420, 32, 0x774981ac, MemberAddress(&cp::CommandTable::Find)},
    {"nGZCommandParser_CommandTable_Insert", 0xaf7560, 32, 0xa5d03cb1, MemberAddress(&cp::CommandTable::Insert)},
    {"nGZCommandParser_CommandTable_Rehash", 0xaf7da0, 32, 0x097fe1a1, MemberAddress(&cp::CommandTable::Rehash)},
    {"nGZCommandParser_CommandTable_ClearNodes", 0xaf74e0, 32, 0x9ed0cddc, reinterpret_cast<void *>(&cp::CommandTable::ClearNodes)},
    {"nGZCommandParser_CommandTable_Destruct", 0xaf7870, 32, 0xf40489c6, const_cast<uint8_t *>(&cp_CommandTable_Destructor)},
    {"nGZCommandParser_cBlockCommand_vf3", 0xaf7bd0, 32, 0x5c1db811, reinterpret_cast<void *>(&gzcmd::cBlockCommandAdapters::SetContext)},
    {"nGZCommandParser_cBlockCommand_vf10", 0xaf7cd0, 32, 0xa15358b3, reinterpret_cast<void *>(&gzcmd::cBlockCommandAdapters::AddCommand)},
    {"nGZCommandParser_cBlockCommand_vf11", 0xaf7a90, 32, 0x49b4f31f, reinterpret_cast<void *>(&gzcmd::cBlockCommandAdapters::FindCommand)},
    {"nGZCommandParser_cBlockCommand_Destruct", 0xaf7970, 26, 0xf61a075d, const_cast<uint8_t *>(&gzcmd_cBlockCommand_Destructor)},
    {"nGZCommandParser_cBlockCommand_vf12", 0xaf79c0, 32, 0x7cb38c54, reinterpret_cast<void *>(&gzcmd::cBlockCommandAdapters::DeletingDestructor)},
    {"nGZCommandParser_NextToken", 0xaf6b80, 32, 0x953c9679, reinterpret_cast<void *>(&cp::NextToken)},
    {"nGZCommandParser_EvalFloatInRange", 0xaf6f80, 32, 0x0cae1d17, reinterpret_cast<void *>(&cp::EvalFloatInRange)},
};
REGISTER_HOOKS(kHooks);

} // namespace
