#include "hook/hooks.h"
#include "ui/cTSWinZoomConePyramid.h"

namespace {

using A = cTSWinZoomConePyramidAdapters;

// cTSWinZoomConePyramid whole (real class with compiler-emitted vtable). Inherited cGZWin slots are not hooked here.
const HookSpec kHooks[] = {
    {"cTSWinZoomConePyramid_Construct", 0x7b29ae, 32, 0xf54b316c, reinterpret_cast<void *>(&A::Construct)},
    {"cTSWinZoomConePyramid_Destruct", 0x7b2b7e, 11, 0x3d3508e4, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSWinZoomConePyramid_vf170", 0x7b2bca, 32, 0x9a90a5d1, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"cTSWinZoomConePyramid_QueryInterface", 0x7b6f3b, 30, 0x416b1e80, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinZoomConePyramid_vf101", 0x7b5d76, 32, 0x2bff8705, reinterpret_cast<void *>(&A::Draw)},
};
REGISTER_HOOKS(kHooks);

} // namespace
