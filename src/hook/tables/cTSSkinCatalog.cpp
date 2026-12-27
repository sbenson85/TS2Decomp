#include "hook/hooks.h"
#include "cas/cTSSkinCatalog.h"

// Standalone shape (docs/standalone-shape.md): the game creates the catalog only through Create (0xb7a0e0, the class
// factory function the COM director registers), which calls the constructor (0xb72310); with these two hooks every
// catalog carries our vtables. The slots, the destructors and the +4 thunk are reached only through the game's vtables,
// which no live object carries any more: their status entries say "in_effect": "callers" and the host traps the
// originals.
namespace {

using nTSCASCore::cTSSkinCatalog;
using nTSCASCore::cTSSkinCatalogAdapters;

const HookSpec kHooks[] = {
    {"nTSCASCore_cTSSkinCatalog_Construct", 0xb72310, 32, 0xe6a5a760, reinterpret_cast<void *>(&cTSSkinCatalogAdapters::Construct)},
    {"nTSCASCore_cTSSkinCatalog_InsertType8", 0xb736e0, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType8>()},
    {"nTSCASCore_cTSSkinCatalog_InsertType10", 0xb73810, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType10>()},
    {"nTSCASCore_cTSSkinCatalog_InsertType9", 0xb73940, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType9>()},
    {"nTSCASCore_cTSSkinCatalog_InsertType7", 0xb73a70, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType7>()},
    {"nTSCASCore_cTSSkinCatalog_InsertType3", 0xb73ba0, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType3>()},
    {"nTSCASCore_cTSSkinCatalog_InsertType5", 0xb73cd0, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType5>()},
    {"nTSCASCore_cTSSkinCatalog_InsertType6", 0xb73e00, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType6>()},
    {"nTSCASCore_cTSSkinCatalog_LoadDirectorySource", 0xb741a0, 32, 0x2909a206, reinterpret_cast<void *>(&cTSSkinCatalogAdapters::LoadDirectorySource)},
    {"nTSCASCore_cTSSkinCatalog_InsertType1", 0xb742b0, 32, 0x60d172c0, MemberAddress<&cTSSkinCatalog::InsertType1>()},
    {"nTSCASCore_cTSSkinCatalog_InsertType2", 0xb74690, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType2>()},
    {"nTSCASCore_cTSSkinCatalog_InsertType4", 0xb747c0, 32, 0x9033c6cb, MemberAddress<&cTSSkinCatalog::InsertType4>()},
    {"nTSCASCore_cTSSkinCatalog_EnsureLoaded", 0xb74910, 32, 0x4e64f62a, reinterpret_cast<void *>(&cTSSkinCatalogAdapters::EnsureLoaded)},
    {"nTSCASCore_cTSSkinCatalog_IndexOfSourceNamed", 0xb79f50, 32, 0x1634db03, MemberAddress<&cTSSkinCatalog::IndexOfSourceNamed>()},
    {"nTSCASCore_cTSSkinCatalog_Create", 0xb7a0e0, 32, 0x327916ab, reinterpret_cast<void *>(&cTSSkinCatalog::Create)},
    {"nTSCASCore_CollectSkinDirectories", 0xb7a160, 32, 0x91a05802, reinterpret_cast<void *>(&nTSCASCore::CollectSkinDirectories)},
    {"nTSCASCore_cTSSkinCatalog_IsSourceOpenAt", 0xb7ae10, 32, 0x16b332e2, reinterpret_cast<void *>(&cTSSkinCatalogAdapters::IsSourceOpenAt)},
    {"nTSCASCore_cTSSkinCatalog_LoadSource", 0xb7b2d0, 32, 0xf65980b9, MemberAddress<&cTSSkinCatalog::LoadSource>()},
    {"nTSCASCore_cTSSkinCatalog_SelectSourceAt", 0xb81820, 32, 0x968caa07, reinterpret_cast<void *>(&cTSSkinCatalogAdapters::SelectSourceAt)},
    {"nTSCASCore_ConfigureDirectorySegment", 0xb81d30, 32, 0x84365398, reinterpret_cast<void *>(&nTSCASCore::ConfigureDirectorySegment)},
    {"nTSCASCore_DeleteUnusedKeyList", 0xb8feb0, 32, 0x33b6b84e, reinterpret_cast<void *>(&nTSCASCore::DeleteUnusedKeyList)},
};
REGISTER_HOOKS(kHooks);

} // namespace
