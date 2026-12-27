#include "hook/hooks.h"
#include "ui/cTSUIWinListBox.h"

namespace {

const HookSpec kHooks[] = {
    // ── cTSUIWinListBox ──────────────────────────────────────────────────────
    {"cTSUIWinListBox_Ctor",              0x7d58e8, 32, 0x5a6bd395, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::Ctor)},
    {"cTSUIWinListBox_Init",              0x7d59bd, 32, 0x0bd8b12b, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::Init)},
    {"cTSUIWinListBox_GetCellStyle",      0x7d590e,  6, 0x5548f7d5, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::GetCellStyle)},
    {"cTSUIWinListBox_IsListBoxEmpty",    0x7d59a7, 22, 0x8f1916ff, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::IsListBoxEmpty)},
    {"cTSUIWinListBox_GetNumericProperty",0x744ac0, 32, 0x4d9cb870, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::GetNumericProperty)},
    // Thunk at 0x744b34 (5B) is what most callers use; body at 0x744b8f is also called directly.
    {"cTSUIWinListBox_ParseColorProperty",0x744b34,  5, 0x0d8002cd, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::ParseColorProperty)},
    {"cTSUIWinListBox_ParseColorProperty_body",0x744b8f, 32, 0x05aaa15e, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::ParseColorProperty)},
    {"cTSUIWinListBox_Attach", 0x7d5914, 32, 0x0077b887, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::Attach)},
    {"cTSUIWinListBox_AttachWithProperties", 0x7d598a, 29, 0xbcaaa640,
     reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::AttachWithProperties)},
    {"cTSUIWinListBox_Detach", 0x7d5d8f, 11, 0x10172ef7, reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::Detach)},
    {"cTSUIWinListBox_SetShown", 0x7d5d65, 32, 0x5dbbb664,
     reinterpret_cast<void *>(&cTSUIWinListBoxAdapters::SetShown)},

    // ── cTSWinSimListBox ─────────────────────────────────────────────────────
    {"cTSWinSimListBox_Ctor", 0x7da30a, 32, 0x32337f4a, reinterpret_cast<void *>(&cTSWinSimListBoxAdapters::Ctor)},
    {"cTSWinSimListBox_Dtor", 0x7da367, 32, 0x91711721, reinterpret_cast<void *>(&cTSWinSimListBoxAdapters::Dtor)},
    {"cTSWinSimListBox_Init", 0x7da6c3, 32, 0xa92f80db, reinterpret_cast<void *>(&cTSWinSimListBoxAdapters::Init)},
    {"cTSWinSimListBox_SetPerson", 0x7da682, 32, 0x93152371,
     reinterpret_cast<void *>(&cTSWinSimListBoxAdapters::SetPerson)},
    {"cTSWinSimListBox_SetIds", 0x7c5f21, 32, 0xaa24bfc4, reinterpret_cast<void *>(&cTSWinSimListBoxAdapters::SetIds)},
    {"cTSWinSimListBox_GetSelectedNeighborId", 0x7da492, 18, 0x26745c8c,
     reinterpret_cast<void *>(&cTSWinSimListBoxAdapters::GetSelectedNeighborId)},
    {"cTSWinSimListBox_Refresh", 0x7da4a4, 32, 0x0df4cb61,
     reinterpret_cast<void *>(&cTSWinSimListBoxAdapters::Refresh)},
    {"cTSWinSimListBox_CompareNeighborsByName", 0x6ecdb8, 32, 0xd8a49c18, reinterpret_cast<void *>(&cTSWinSimListBox::CompareNeighborsByName)},
    // GetSimListIconKey (0x7da41a) is in effect through its hooked callers (Init); no direct callers outside.
    {"cTSWinLearnedBehaviorsListBox_FreeLocalServiceRefVector", 0x60d915, 32, 0x05ce44df, reinterpret_cast<void *>(&cTSWinLearnedBehaviorsListBoxAdapters::FreeLocalServiceRefVector)},

    // ── cTSWinLearnedBehaviorsListBox ────────────────────────────────────────
    {"cTSWinLearnedBehaviorsListBox_Ctor",        0x7d5d9a, 32, 0x3f107170, reinterpret_cast<void *>(&cTSWinLearnedBehaviorsListBoxAdapters::Ctor)},
    {"cTSWinLearnedBehaviorsListBox_Dtor",        0x7d5de4, 32, 0x958377da, reinterpret_cast<void *>(&cTSWinLearnedBehaviorsListBoxAdapters::Dtor)},
    {"cTSWinLearnedBehaviorsListBox_Init",        0x7d600c, 32, 0x2e58b73e, reinterpret_cast<void *>(&cTSWinLearnedBehaviorsListBoxAdapters::Init)},
    // DeletingDtor (0x7d5e3d) is at the secondary face; the vtable thunk adjusts by -8 before calling it.
    {"cTSWinLearnedBehaviorsListBox_DeletingDtor",0x7d5e3d, 31, 0x35b4eda8, reinterpret_cast<void *>(&cTSWinLearnedBehaviorsListBoxAdapters::DeletingDtor)},
    {"cTSWinLearnedBehaviorsListBox_Refresh",     0x7d5e5c, 32, 0xc5f4c03f, reinterpret_cast<void *>(&cTSWinLearnedBehaviorsListBoxAdapters::Refresh)},
    {"cTSWinLearnedBehaviorsListBox_QueryBehaviorListA", 0x7d4eaa, 32, 0x87339c5f, reinterpret_cast<void *>(&cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListA)},
    {"cTSWinLearnedBehaviorsListBox_QueryBehaviorListB", 0x7d4ef6, 32, 0x534b5be2, reinterpret_cast<void *>(&cTSWinLearnedBehaviorsListBoxAdapters::QueryBehaviorListB)},
};
REGISTER_HOOKS(kHooks);

} // namespace
