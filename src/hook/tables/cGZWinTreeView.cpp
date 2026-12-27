#include <new>

#include "hook/hooks.h"
#include "ui/cGZWinTreeView.h"

namespace {

cGZWinTreeViewNodeInfo *__fastcall ConstructNodeInfo(cGZWinTreeViewNodeInfo *self, void *)
{
    return ::new (self) cGZWinTreeViewNodeInfo();
}

void __fastcall DestroyNodeInfo(cGZWinTreeViewNodeInfo *self, void *)
{
    self->~cGZWinTreeViewNodeInfo();
}

const HookSpec kHooks[] = {
    {"cGZWinTreeView_Create", 0x92f856, 32, 0x5470ead4, reinterpret_cast<void *>(&cGZWinTreeView::Create)},
    {"cGZWinTreeViewNodeInfo_Ctor", 0x93b0ca, 32, 0xa1835e5b, reinterpret_cast<void *>(&ConstructNodeInfo)},
    {"cGZWinTreeViewNodeInfo_Dtor", 0x93b30d, 22, 0x8d925d78, reinterpret_cast<void *>(&DestroyNodeInfo)},
};
REGISTER_HOOKS(kHooks);

} // namespace
