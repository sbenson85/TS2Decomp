#include "hook/hooks.h"
#include "ui/SimEditorData.h"
#include "ui/WindowCollector.h"
#include "ui/cTSUISimEditor.h"
#include "ui/cTSUIWinHandler.h"

namespace {

using D = SimEditorDataAdapters;

const HookSpec kHooks[] = {
    {"cTSUITabGroup_SetHandlers", 0x5dce79, 32, 0xd786fc3d,
     reinterpret_cast<void *>(&cTSUITabGroupAdapters::SetHandlers)},
    {"SimEditorData_CopyConstruct", 0x5ddad8, 32, 0x20e3840d, reinterpret_cast<void *>(&D::CopyConstruct)},
    {"SimEditorData_MoveAssign", 0x5de4db, 32, 0xaab5b44c, reinterpret_cast<void *>(&D::MoveAssign)},
    {"WindowCollector_Visit", 0x5dff9c, 32, 0x048851a6, reinterpret_cast<void *>(&WindowCollector::Visit)},
    {"SimEditorData_CopyStateFrom", 0x7534a5, 32, 0x66838305, reinterpret_cast<void *>(&D::CopyStateFrom)},
    {"SimEditorData_MadeOutfit", 0x753fbb, 32, 0x20d7040e, reinterpret_cast<void *>(&D::MadeOutfit)},
    {"SimEditorData_GetSpecies", 0x7540fe, 32, 0x17b6cc8f, reinterpret_cast<void *>(&D::GetSpecies)},
    {"SimEditorData_SetFirstName", 0x754a7c, 32, 0x62fa675c, reinterpret_cast<void *>(&D::SetFirstName)},
    {"SimEditorData_SetLastName", 0x754f7d, 29, 0x21a30cea, reinterpret_cast<void *>(&D::SetLastName)},
    {"cTSUISimEditor_Create", 0x5e0021, 32, 0x6531abe8, reinterpret_cast<void *>(&cTSUISimEditor::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
