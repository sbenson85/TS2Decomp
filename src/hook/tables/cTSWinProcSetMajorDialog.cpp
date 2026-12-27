#include "hook/hooks.h"
#include "ui/cTSWinProcSetMajorDialog.h"

namespace {

using A = cTSWinProcSetMajorDialogAdapters;

// The dialog whole: constructor, destructors, factory and every slot body of its own on all faces. The bodies folded with
// other classes' are overridden in our tables and not hooked: 0x6de199 and 0x5d6cc9 (slots 3 and 13), 0x1f9910 (+8, slot 3),
// 0x145520 and 0x169f60 (+0xc, slots 7 and 12).
const HookSpec kHooks[] = {
    {"cTSWinProcSetMajorDialog_Construct", 0x6de055, 32, 0x87674839,
     const_cast<uint8_t *>(&cTSWinProcSetMajorDialog_Constructor)},
    {"cTSWinProcSetMajorDialog_Destruct", 0x6de0d0, 32, 0xbe897e02,
     const_cast<uint8_t *>(&cTSWinProcSetMajorDialog_Destructor)},
    {"cTSWinProcSetMajorDialog_vf5", 0x6de166, 31, 0xbafe4050, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcSetMajorDialog_Create", 0x6de1b3, 32, 0xabf4114a,
     reinterpret_cast<void *>(&cTSWinProcSetMajorDialog::Create)},
    {"cTSWinProcSetMajorDialog_QueryInterface", 0x6de896, 32, 0x4285ccfa, reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcSetMajorDialog_vf6", 0x6df04d, 32, 0x7dea1bf0, reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcSetMajorDialog_vf7", 0x6df1cd, 32, 0xceb4e42f, reinterpret_cast<void *>(&A::OnGenMessage6)},
    {"cTSWinProcSetMajorDialog_vf24", 0x6df207, 32, 0xa9dd046f, reinterpret_cast<void *>(&A::OnTick)},
    {"cTSWinProcSetMajorDialog_vf25", 0x6df183, 32, 0x924e75ac, reinterpret_cast<void *>(&A::OnButtonClick)},
    {"cTSWinProcSetMajorDialog_vf26", 0x6de340, 32, 0x6ac2b560, reinterpret_cast<void *>(&A::AcceptMajor)},
    {"cTSWinProcSetMajorDialog_vf27", 0x6de31c, 32, 0xa7636846, reinterpret_cast<void *>(&A::CancelChoice)},
    {"cTSWinProcSetMajorDialog_vf28", 0x6de446, 32, 0xdfde5ac6, reinterpret_cast<void *>(&A::FillWindow)},
    {"cTSWinProcSetMajorDialog_vf29", 0x6de437, 15, 0xf7d5ccbc, reinterpret_cast<void *>(&A::TeardownWindow)},
    {"cTSWinProcSetMajorDialog_vf30", 0x6de250, 32, 0x15e345d4, reinterpret_cast<void *>(&A::LoadWindow)},
    {"cTSWinProcSetMajorDialog_vf31", 0x6de8fa, 32, 0x2473000d, reinterpret_cast<void *>(&A::ShowMajor)},
    {"cTSWinProcSetMajorDialog_vf12_5", 0x6deea2, 14, 0x0cd16f0b, reinterpret_cast<void *>(&A::SetTarget)},
    {"cTSWinProcSetMajorDialog_vf12_6", 0x6deeb0, 32, 0xf22116ca, reinterpret_cast<void *>(&A::Bind)},
    {"cTSWinProcSetMajorDialog_vf12_8", 0x6def01, 32, 0xfc2cda09, reinterpret_cast<void *>(&A::Show)},
    {"cTSWinProcSetMajorDialog_vf12_9", 0x6de185, 20, 0x249f0443, reinterpret_cast<void *>(&A::Accept)},
    {"cTSWinProcSetMajorDialog_vf12_10", 0x6de8f2, 8, 0xdebb7bf1, reinterpret_cast<void *>(&A::MarkClosed)},
    {"cTSWinProcSetMajorDialog_vf12_11", 0x6de1f6, 32, 0x19e95008, reinterpret_cast<void *>(&A::GetName)},
};
REGISTER_HOOKS(kHooks);

} // namespace
