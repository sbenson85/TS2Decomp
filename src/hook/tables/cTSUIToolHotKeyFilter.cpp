#include "hook/hooks.h"
#include "ui/cTSUIToolHotKeyFilter.h"

namespace {

// Sole creator of cTSUIToolHotKeyFilter (called only from cTSUICOMDirector::PreFrameWorkInit 0x5b7722). All five
// virtual/thunk bodies (0x5b794a, 0x5b639f, 0x5b61c3, 0x5b61e5, 0x5b7988) are reachable only through its game vtables
// (0xdd87d8 / 0xdd87ec) and are trapped under Hooks.COMDirectors_TSUI_Construct=1&Hooks.COMDirectors_TSUI_DestructorBody=1.
const HookSpec kHooks[] = {
    {"FUN_a05b7a9c", 0x5b7a9c, 32, 0xad605194, reinterpret_cast<void *>(&RegisterUIToolHotKeyFilter)},
};
REGISTER_HOOKS(kHooks);

} // namespace
