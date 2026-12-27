#include "hook/hooks.h"
#include "ts/cTSUserToolUndoable.h"

namespace {

const HookSpec kHooks[] = {
    {"cTSUserToolUndoable_ctor", 0x78ecab, 32, 0xfcebce48,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Construct)},
    {"cTSUserToolUndoable_dtor", 0x78ed0b, 32, 0xbcdb6fc3,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Destruct)},
    {"cTSUserToolUndoable_QueryInterface", 0x78f110, 32, 0xd7d48e9e,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::QueryInterface)},
    {"cTSUserToolUndoable_Release", 0x78f218, 32, 0x9bccf507,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Release)},
    {"cTSUserToolUndoable_vf3", 0x78f080, 32, 0x6e93e463,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Init)},
    {"cTSUserToolUndoable_vf4", 0x78f377, 32, 0xf8818fdc,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Shutdown)},
    {"cTSUserToolUndoable_vf5", 0x78ef38, 32, 0x091d9373,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Do)},
    {"cTSUserToolUndoable_vf6", 0x78f494, 32, 0xd75dda02,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Undo)},
    {"cTSUserToolUndoable_vf7", 0x78f178, 32, 0x1acad387,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Redo)},
    {"cTSUserToolUndoable_vf8", 0x78f27f, 32, 0x80928d9b,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::Commit)},
    {"cTSUserToolUndoable_vf9", 0x78f360, 23, 0x8526a16f,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::SetCost)},
    {"cTSUserToolUndoable_vf12", 0x78efdb, 32, 0x3bfe5224,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::FlooredValue)},
    {"cTSUserToolUndoable_vf13", 0x78f403, 32, 0x9c9995c7,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::GetTotalCost)},
    {"cTSUserToolUndoable_vf18", 0x78ed3c, 31, 0x63320d85,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::DeletingDestructor)},
    {"cTSUserToolUndoable_vf19", 0x78f558, 32, 0xd3dea026,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::PostWorldChangedMessage)},
    {"cTSUserToolUndoable_vf23", 0x55e183, 5, 0x0fcbdb5c,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::CommitSelf)},
    {"cTSUserToolUndoable_vf24", 0x78ee8a, 32, 0x1ff43655,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::AdjustFunds)},
    {"cTSUserToolUndoable_DoMessage", 0x78f02c, 32, 0x4edf2940,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::DoMessage)},
    {"cTSUserToolUndoable_ClearChildren", 0x78f250, 32, 0xf6a021c2,
     reinterpret_cast<void *>(&cTSUserToolUndoableAdapters::ClearChildren)},
};
REGISTER_HOOKS(kHooks);

} // namespace
