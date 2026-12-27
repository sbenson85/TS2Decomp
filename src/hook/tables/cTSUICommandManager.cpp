#include "hook/hooks.h"
#include "ui/cTSLuaWindow.h"
#include "ui/cTSUICommandManager.h"

#include <cstdint>
#include <new>

namespace {

cTSUICommandManager *__fastcall Construct(cTSUICommandManager *self, void *)
{
    return ::new (self) cTSUICommandManager();
}

void __fastcall Destruct(cTSUICommandManager *self, void *)
{
    self->cTSUICommandManager::~cTSUICommandManager();
}

bool __fastcall QueryInterface(cTSUICommandManager *self, void *, uint32_t riid, void **out)
{
    return self->cTSUICommandManager::QueryInterface(riid, out);
}

bool __fastcall Init(cTSUICommandManager *self, void *)
{
    return self->cTSUICommandManager::Init();
}

bool __fastcall Shutdown(cTSUICommandManager *self, void *)
{
    return self->cTSUICommandManager::Shutdown();
}

bool __fastcall OnTick(cTSUICommandManager *self, void *, uint32_t counter)
{
    return self->cTSUICommandManager::OnTick(counter);
}

cITSUICommandTarget *__fastcall FindOrCreateWindowTarget(cTSUICommandManager *self, void *, const cIGZString &name)
{
    return self->cTSUICommandManager::FindOrCreateWindowTarget(name);
}

bool __fastcall QueryWindowTarget(cTSUICommandManager *self, void *, cIGZWin *window, uint32_t riid, void **out)
{
    return self->cTSUICommandManager::QueryWindowTarget(window, riid, out);
}

bool __fastcall RegisterWindowTarget(cTSUICommandManager *self, void *, cITSUICommandTarget *target)
{
    return self->cTSUICommandManager::RegisterWindowTarget(target);
}

bool __fastcall HasPendingCommands(cITSUICommandManager *self, void *)
{
    return static_cast<cTSUICommandManager *>(self)->cTSUICommandManager::HasPendingCommands();
}

bool __fastcall RegisterTarget(cITSUICommandManager *self, void *, cITSUICommandTarget *target)
{
    return static_cast<cTSUICommandManager *>(self)->cTSUICommandManager::RegisterTarget(target);
}

bool __fastcall UnregisterTarget(cITSUICommandManager *self, void *, cITSUICommandTarget *target)
{
    return static_cast<cTSUICommandManager *>(self)->cTSUICommandManager::UnregisterTarget(target);
}

cITSUICommandTarget *__fastcall GetFirstTarget(cITSUICommandManager *self, void *)
{
    return static_cast<cTSUICommandManager *>(self)->cTSUICommandManager::GetFirstTarget();
}

cITSUICommandTarget *__fastcall GetNextTarget(cITSUICommandManager *self, void *)
{
    return static_cast<cTSUICommandManager *>(self)->cTSUICommandManager::GetNextTarget();
}

cITSUICommandTarget *__fastcall FindTargetById(cITSUICommandManager *self, void *, uint32_t targetId)
{
    return static_cast<cTSUICommandManager *>(self)->cTSUICommandManager::FindTargetById(targetId);
}

cITSUICommandTarget *__fastcall FindTargetByName(cITSUICommandManager *self, void *, const cIGZString &name)
{
    return static_cast<cTSUICommandManager *>(self)->cTSUICommandManager::FindTargetByName(name);
}

bool __fastcall DoMessage(cIGZMessageTarget2 *self, void *, void *message)
{
    return static_cast<cTSUICommandManager *>(self)->cTSUICommandManager::DoMessage(message);
}

void __fastcall RegisterLuaBindings(cTSUICommandManager *self, void *)
{
    self->RegisterLuaBindings();
}

bool __fastcall InsertTarget(cTSUICommandManager *self, void *, cTSUICommandManager::TargetMap *map,
                             cITSUICommandTarget *target)
{
    return self->InsertTarget(*map, target);
}

const HookSpec kHooks[] = {
    {"cTSUICommandManager_Create", 0x73d03b, 32, 0xd0287c62, reinterpret_cast<void *>(&cTSUICommandManager::Create)},
    {"cTSUICommandManager_Ctor", 0x73c9a0, 32, 0x8933140a, reinterpret_cast<void *>(&Construct)},
    {"cTSUICommandManager_Dtor", 0x73caac, 32, 0x1360e169, reinterpret_cast<void *>(&Destruct)},
    {"cTSUICommandManager_DeletingDtor", 0x73cb2f, 31, 0x8bf2c88a,
     reinterpret_cast<void *>(&cTSUICommandManager::DeletingDestructor)},
    {"cTSUICommandManager_QueryInterface", 0x73dafd, 32, 0x65f7a99b, reinterpret_cast<void *>(&QueryInterface)},
    {"cTSUICommandManager_Init", 0x73d845, 32, 0xdf750866, reinterpret_cast<void *>(&Init)},
    {"cTSUICommandManager_Shutdown", 0x73dfa2, 32, 0xc78ab7e8, reinterpret_cast<void *>(&Shutdown)},
    {"cTSUICommandManager_OnTick", 0x73d92e, 32, 0x13ccb4b1, reinterpret_cast<void *>(&OnTick)},
    {"cTSUICommandManager_FindOrCreateWindowTarget", 0x73d216, 32, 0x13fc4312,
     reinterpret_cast<void *>(&FindOrCreateWindowTarget)},
    {"cTSUICommandManager_QueryWindowTarget", 0x73cf2e, 32, 0xe20e1e18,
     reinterpret_cast<void *>(&QueryWindowTarget)},
    {"cTSUICommandManager_RegisterWindowTarget", 0x73dd87, 16, 0x16cd08db,
     reinterpret_cast<void *>(&RegisterWindowTarget)},
    {"cTSUICommandManager_HasPendingCommands", 0x73d632, 32, 0xc2fb828d,
     reinterpret_cast<void *>(&HasPendingCommands)},
    {"cTSUICommandManager_RegisterTarget", 0x73dccb, 19, 0x7c9178db, reinterpret_cast<void *>(&RegisterTarget)},
    {"cTSUICommandManager_UnregisterTarget", 0x73dfd7, 32, 0xee4595e4,
     reinterpret_cast<void *>(&UnregisterTarget)},
    {"cTSUICommandManager_GetFirstTarget", 0x73d199, 29, 0xce376d3b, reinterpret_cast<void *>(&GetFirstTarget)},
    {"cTSUICommandManager_GetNextTarget", 0x73d1fc, 26, 0xba99c412, reinterpret_cast<void *>(&GetNextTarget)},
    {"cTSUICommandManager_FindTargetById", 0x73d07e, 32, 0xba7e0bdf, reinterpret_cast<void *>(&FindTargetById)},
    {"cTSUICommandManager_FindTargetByName", 0x73d0fc, 32, 0xd04dc796, reinterpret_cast<void *>(&FindTargetByName)},
    {"cTSUICommandManager_DoMessage", 0x73cba6, 32, 0xe47f1e1f, reinterpret_cast<void *>(&DoMessage)},
    {"cTSUICommandManager_RegisterLuaBindings", 0x73dcde, 32, 0x222d00a3,
     reinterpret_cast<void *>(&RegisterLuaBindings)},
    {"nTSUICommand_RegisterWindowClass", 0x73db4a, 32, 0xccddf076,
     reinterpret_cast<void *>(&nTSUICommand::RegisterWindowClass)},
    {"cTSUICommandManager_InsertTarget", 0x73dc41, 32, 0xfed09203, reinterpret_cast<void *>(&InsertTarget)},
    {"IsWindowVisibleInHierarchy", 0x743745, 32, 0x593362c3,
     reinterpret_cast<void *>(&IsWindowVisibleInHierarchy)},
    {"cTSUICommandManager_CommandLuaErrorHandler", 0x73ddc2, 32, 0x9c579a5f,
     reinterpret_cast<void *>(&cTSUICommandManager::CommandLuaErrorHandler)},
};
REGISTER_HOOKS(kHooks);

} // namespace
