#include "hook/hooks.h"
#include "app/AppDebugger.h"
#include "app/cTSWinCheatConsole.h"
#include "rz/cRZThread.h"

namespace {

using namespace appdebugger;

// The log setup of AddApplicationServicesHere (0xc29d5a) and what it calls. Not run in-game yet. 0x1b4fab
// (the cRZTextOStream constructor) is matched to libconcrt by name in db/names.jsonl, so it is not hooked;
// ours is cRZTextOStream's (rz/RZFileStreams.h). 0x1b4f60 (cRZOStream's constructor) is hooked by the
// cRZOStream table.
const HookSpec kHooks[] = {
    {"LogServiceHolder_Acquire", 0x1bf8fb, 32, 0x1a582073, MemberAddress(&LogServiceHolder::Acquire)},
    // 0xc9c2e2 (nGZLog::cRZStdAdapter), 0xc9f372 and 0xc9b998 (the caption back end) are hooked by the
    // nGZLog table; SetupLogging uses those classes. 0x1b9cad is too, and the console constructor still
    // calls the copy here (StoreCurrentThreadId). TODO: call nGZLog::StoreCurrentThreadId instead.
    {"cTSWinCheatConsole_Construct", 0xca9bf0, 32, 0x05ae0beb, reinterpret_cast<void *>(&cTSWinCheatConsoleAdapters::Construct)},
    {"AllocateListNodes", 0x1e7190, 32, 0x5c93ffe2, reinterpret_cast<void *>(&AllocateListNodes)},
    {"FreeStringBuffer", 0x152b80, 32, 0xd7d77435, reinterpret_cast<void *>(&FreeStringBuffer)},
    {"DestroyStringListNodes", 0x1d5ea0, 32, 0x5b36c1bf, reinterpret_cast<void *>(&DestroyStringListNodes)},
    {"LogCheatGlobal_SetLogService", 0xcb0640, 13, 0x6425ee03, MemberAddress(&nGZCommandParser::cGZLogParser::SetLogService)},
    {"LogCheatGlobal_SetWindowService", 0xcb0650, 13, 0x2ef351bb, MemberAddress(&nGZCommandParser::cGZLogParser::SetWindowService)},
    {"LogCheatGlobal_SetName", 0xcb0660, 32, 0xb966f11d, MemberAddress(&nGZCommandParser::cGZLogParser::SetName)},
    {"LogCheatGlobal_LoadServices", 0xcb0760, 32, 0xd2258f6b, MemberAddress(&nGZCommandParser::cGZLogParser::LoadServices)},
    {"PrepareCheatGlobal", 0xcb0690, 32, 0x086cefc1, reinterpret_cast<void *>(&PrepareCheatGlobal)},
    {"LogCheatGlobal_RunFile", 0xcaf560, 32, 0xac44abb2, MemberAddress(&nGZCommandParser::cGZLogParser::RunFile)},
    {"LoadCheatFile", 0xcaf060, 32, 0x09ea0210, reinterpret_cast<void *>(&LoadCheatFile)},
    {"LoadLogSettingsCheats", 0xcaf090, 32, 0x7acfaafe, reinterpret_cast<void *>(&LoadLogSettingsCheats)},
    {"SetupLogging", 0xc29d5a, 32, 0x9e6e8f62, reinterpret_cast<void *>(&SetupLogging)},
    // The cRZThread destructor chain (0x1b9b71 is 14 bytes, a tail jump into 0x1b9e7b).
    {"cRZThread_Destroy", 0x1b9b71, 14, 0x6ea43238, reinterpret_cast<void *>(&cRZThreadAdapters::Destroy)},
    {"cRZThreadState_Release", 0x1b9e7b, 32, 0x835ba53f, reinterpret_cast<void *>(&cRZThreadAdapters::ReleaseState)},
    {"cRZThreadState_Destroy", 0x1b9b47, 32, 0xbe711878, reinterpret_cast<void *>(&cRZThreadAdapters::DestroyState)},
    {"cTSWinCheatConsole_Create", 0xcaaaf0, 32, 0xe1844257, reinterpret_cast<void *>(&cTSWinCheatConsole::Create)},
    {"AcquireCheatSystem", 0x1d0979, 32, 0x60d1cb61, reinterpret_cast<void *>(&cTSWinCheatConsoleAdapters::AcquireCheatSystemAdapter)},
    {"cRZTextFile_WriteLineGZString", 0x1c4323, 32, 0x03f411cb, reinterpret_cast<void *>(&cTSWinCheatConsoleAdapters::WriteTextFileLineAdapter)},
};
REGISTER_HOOKS(kHooks);

} // namespace
