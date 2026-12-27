#include "hook/hooks.h"
#include "ui/cTSWinProcTrackItem.h"

namespace {

using A = cTSWinProcTrackItemAdapters;

// cTSWinProcTrackItem whole (standalone shape: ctor, dtor, and own slots).
// cTSWinProcSongTrack::CreateCell (0x779fbd) makes the rows. Folded bodies (0x674378 vf7, 0x761dd3
// vf8_3, 0x76264c vf8_4, 0x147a30 vf8_8, 0x239740 vf8_9, 0x238f10 vf8_10, 0x231570 vf8_12) are overridden on our
// vtable and never hooked here.
const HookSpec kHooks[] = {
    {"cTSWinProcTrackItem_cTSWinProcTrackItem", 0x779b21, 32, 0x816b0347,
     const_cast<uint8_t *>(&cTSWinProcTrackItem_Constructor)},
    {"cTSWinProcTrackItem_Destruct", 0x779ccd, 32, 0x3c0dfcff,
     const_cast<uint8_t *>(&cTSWinProcTrackItem_Destructor)},
    {"cTSWinProcTrackItem_QueryInterface", 0x77a3ff, 32, 0x80f2829d,
     reinterpret_cast<void *>(&A::QueryInterface)},
    {"cTSWinProcTrackItem_vf5", 0x779e09, 32, 0x21881bc0,
     reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSWinProcTrackItem_vf6", 0x77acd3, 32, 0xb05aaef5,
     reinterpret_cast<void *>(&A::OnGenMessage5)},
    {"cTSWinProcTrackItem_vf13", 0x77b207, 32, 0xee486deb,
     reinterpret_cast<void *>(&A::OnCommand)},
    {"cTSWinProcTrackItem_OnButtonClick", 0x77af37, 32, 0x3ac862b2,
     reinterpret_cast<void *>(&A::OnButtonClick)},
    {"cTSWinProcTrackItem_vf8_5", 0x77a6b4, 32, 0x7f4b8a59,
     reinterpret_cast<void *>(&A::SetSelected)},
    {"cTSWinProcTrackItem_vf8_6", 0x77a680, 32, 0x3c31bdbe,
     reinterpret_cast<void *>(&A::SetHighlighted)},
    {"cTSWinProcTrackItem_vf8_7", 0x77a7ee, 32, 0x74c75a76,
     reinterpret_cast<void *>(&A::SetTrackInfo)},
    {"cTSWinProcTrackItem_vf8_11", 0x77a1ca, 32, 0x1a2652a2,
     reinterpret_cast<void *>(&A::HideControls)},
    {"cTSWinProcTrackItem_vf8_13", 0x77a211, 7, 0xea0da797,
     reinterpret_cast<void *>(&A::IsSelected)},
};
REGISTER_HOOKS(kHooks);

} // namespace
