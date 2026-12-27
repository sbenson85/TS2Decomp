#include "gz/cRAMWriteRecord.h"
#include "hook/hooks.h"

// The records are built by the thumbnail writer 0xb71120 (still the game's) with the game's vtables: the slots' functions are
// hooked to adapters.
namespace {

using A = cRAMWriteRecordAdapters;

const HookSpec kHooks[] = {
    {"AVcRAMWriteRecord_A0xf1cc72b3_DeletingDestructor", 0xb705c0, 32, 0xa57cc435, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"AVcRAMWriteRecord_A0xf1cc72b3_GetFieldVoid", 0xb70b80, 32, 0xa865f2c5, reinterpret_cast<void *>(&A::GetFieldVoid)},
    {"AVcRAMWriteRecord_A0xf1cc72b3_SetFieldVoid", 0xb70c40, 32, 0x3de872de, reinterpret_cast<void *>(&A::SetFieldVoid)},
    {"AVcRAMWriteRecord_A0xf1cc72b3_GetSize", 0xb70be0, 7, 0x2be97df4, reinterpret_cast<void *>(&A::GetSize)},
    {"AVcRAMWriteRecord_A0xf1cc72b3_SetSize", 0xb70d50, 32, 0xf1bead5f, reinterpret_cast<void *>(&A::SetSize)},
};
REGISTER_HOOKS(kHooks);

} // namespace
