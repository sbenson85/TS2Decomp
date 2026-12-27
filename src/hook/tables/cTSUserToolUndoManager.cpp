#include "hook/hooks.h"
#include "ts/cTSUserToolUndoManager.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolUndoManager_ctor", 0x7746ed, 32, 0xe5ba999d,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::Construct)},
    {"cTSUserToolUndoManager_dtor", 0x774712, 32, 0x3aa275ea,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::Destruct)},
    {"cTSUserToolUndoManager_QueryInterface", 0x774861, 32, 0x72d54b5c,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::QueryInterface)},
    {"cTSUserToolUndoManager_vf3", 0x77478d, 32, 0xdc54ceb0,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::CreateUndoable)},
    {"cTSUserToolUndoManager_vf4", 0x774994, 32, 0x20b0486b,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::PushAndDo)},
    {"cTSUserToolUndoManager_vf5", 0x774aa7, 32, 0x0ca0f45d,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::Undo)},
    {"cTSUserToolUndoManager_vf6", 0x774893, 32, 0xde735396,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::Redo)},
    {"cTSUserToolUndoManager_vf7", 0x7747b3, 16, 0x2431f9ab,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::ClearAll)},
    {"cTSUserToolUndoManager_vf8", 0x774783, 10, 0x26df7d18,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::CanUndo)},
    {"cTSUserToolUndoManager_vf9", 0x774779, 10, 0x98ab683e,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::CanRedo)},
    {"cTSUserToolUndoManager_vf10", 0x77475a, 31, 0x4b6f9bb9,
     reinterpret_cast<void *>(&cTSUserToolUndoManagerAdapters::DeletingDestructor)},
    {"cTSUserToolUndoManager_PostUndoMessage", 0x7747c3, 32, 0xc3e185a7,
     MemberAddress(&cTSUserToolUndoManager::PostUndoMessage)},
    {"cTSUserToolUndoManager_ClearRedoStack", 0x774914, 32, 0xb7a42a15,
     MemberAddress(&cTSUserToolUndoManager::ClearRedoStack)},
    {"cTSUserToolUndoManager_ClearUndoStack", 0x774954, 32, 0x73c4f7c9,
     MemberAddress(&cTSUserToolUndoManager::ClearUndoStack)},
};
REGISTER_HOOKS(kHooks);

} // namespace
