#include "hook/hooks.h"
#include "sg/AnimTrackDump.h"
#include "sg/AnimTrackRecords.h"

namespace {

const HookSpec kHooks[] = {
    {"FUN_a0271b50", 0x271b50, 32, 0x9093127e, reinterpret_cast<void *>(&nTSSG::TraceNameMatches)},
    {"FUN_a026fc20", 0x26fc20, 32, 0x758a537e, reinterpret_cast<void *>(&nTSSG::CleanTrackObjectName)},
    {"RecordAnimationTrack", 0x26cbe0, 32, 0x8f8879a5, reinterpret_cast<void *>(&nTSSG::RecordAnimationTrack)},
    // Lane 261126ae: the dump-name list and the record dump.
    {"FUN_a0273350", 0x273350, 32, 0x0fd21ecd, reinterpret_cast<void *>(&nTSSG::SetDumpNames)},
    {"FUN_a0271ac0", 0x271ac0, 32, 0xac0419cc, reinterpret_cast<void *>(&nTSSG::DumpNameMatches)},
    {"FUN_a026fa70", 0x26fa70, 32, 0x22a5fca8, reinterpret_cast<void *>(&nTSSG::DumpTrackRecords)},
    // Lane 261213w: system track dump and trace-name setter.
    {"nTSSG_DumpSystemTracks", 0x26ef60, 32, 0x01acc656, reinterpret_cast<void *>(&nTSSG::DumpSystemTracks)},
    {"nTSSG_SetTraceNames", 0x273590, 32, 0xb4f8ed3a, reinterpret_cast<void *>(&nTSSG::SetTraceNames)},
};
REGISTER_HOOKS(kHooks);

} // namespace
