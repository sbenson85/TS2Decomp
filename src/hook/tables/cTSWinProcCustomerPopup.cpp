#include "hook/hooks.h"
#include "ui/cTSWinProcCustomerPopup.h"

// ts2core is a static library: name the constructor so its object (with its /alternatename: aliases) is pulled in.
#pragma comment(linker, "/include:??0cTSWinProcCustomerPopup@@QAE@I@Z")

namespace {

// cTSWinProcCustomerPopup (RVAs 1.18.0.187): concrete popup created only via its constructor (0x6f0bfe, called by
// factory 0x6f3b3f). Once the constructor is hooked, our vtables replace 0xdef924 / 0xdef9a0 / 0xdef9f8, making
// the destructor body (0x6f1015), deleting destructor (0x6f13fd), and QueryInterface (0x6f2dd5 + thunks) unreachable
// and trapped. Folded slot 3 on +0x90 (0x5d723b, shared across 18 popup classes) is never hooked.
const HookSpec kHooks[] = {
    {"cTSWinProcCustomerPopup_Construct", 0x6f0bfe, 32, 0xec1e9b4e,
     const_cast<uint8_t *>(&cTSWinProcCustomerPopup_Constructor)},
};
REGISTER_HOOKS(kHooks);

} // namespace
