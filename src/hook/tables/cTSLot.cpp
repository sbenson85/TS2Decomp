#include "hook/hooks.h"
#include "ts/cTSLot.h"

namespace {

// cTSLot (lane 261212z, world-lot WL-P2a): only the COM factory 0x499e60 is externally referenced (cTSSimCOMDirector
// 0x415d85). Every slot body and destructor of cTSLot (0xdcb6bc / 0xdcb6f4) and cTSLotStats (0xdcb708) is reached only
// through our compiler-emitted vtables (in_effect: "callers", trapped). Adjustor thunks (0x49a102, 0x49a2a7) are
// compiler-emitted and unhooked (docs/verification.md row 27); folded shared_vf_* bodies shared across unrelated
// classes (cTSLot: 0x145260 AddRef, 0x1448e9 +4 AddRef thunk, 0x158f90 GetName; cTSLotStats: 0x148fb0 AddRef, 0x44cc60
// Release, and the 16 trivial getter/setter bodies including 0x1eeb80, 0x229f50, 0x458280) are overridden inline
// without hooking (docs/verification.md row 30).
const HookSpec kHooks[] = {
    {"cTSLot_Create", 0x499e60, 32, 0x72a766da, reinterpret_cast<void *>(&cTSLot::Create)},
};
REGISTER_HOOKS(kHooks);

} // namespace
