#include "hook/hooks.h"
#include "ui/cGZWinGen.h"

#include <cstdint>
#include <new>

namespace {

// The game's windows (cTSWinGenTransl, cTSWinGenTransp and cGZWinIMECandidateList keep the game's vtables) reach our
// members through these: virtual members are hooked through qualified calls, never their member pointers.
struct cGZWinGenAdapters {
    static cGZWinGen *__fastcall Construct(void *memory, void *) { return ::new (memory) cGZWinGen; }
    static void __fastcall Destruct(cGZWinGen *self, void *) { self->cGZWinGen::~cGZWinGen(); }
    static void *__fastcall DeletingDestruct(cGZWinGen *self, void *, uint32_t flags)
    {
        self->cGZWinGen::~cGZWinGen();
        if (flags & 1) ::operator delete(self, sizeof(cGZWinGen));
        return self;
    }

    static bool __fastcall QueryInterface(cGZWin *self, void *, uint32_t riid, void **ppv)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::QueryInterface(riid, ppv);
    }
    static bool __fastcall DoMessage(cGZWin *self, void *, cGZMessage *message)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::DoMessage(message);
    }
    static bool __fastcall Activate(cGZWin *self, void *)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::Activate();
    }
    static bool __fastcall Teardown(cGZWin *self, void *)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::Teardown();
    }
    static void __fastcall SetArea(cGZWin *self, void *, int32_t left, int32_t top, int32_t right, int32_t bottom)
    {
        static_cast<cGZWinGen *>(self)->cGZWinGen::SetArea(left, top, right, bottom);
    }
    static bool __fastcall ContainsScreenPoint(cGZWin *self, void *, int32_t x, int32_t y)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::ContainsScreenPoint(x, y);
    }
    static bool __fastcall SetCaption(cGZWin *self, void *, const cIGZString *text)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::SetCaption(text);
    }
    static void __fastcall SetCursor(cGZWin *self, void *, cIGZCursor *cursor, bool apply)
    {
        static_cast<cGZWinGen *>(self)->cGZWinGen::SetCursor(cursor, apply);
    }
    static bool __fastcall Draw(cGZWin *self, void *) { return static_cast<cGZWinGen *>(self)->cGZWinGen::Draw(); }
    static bool __fastcall ContainsPoint(cGZWin *self, void *, uint32_t x, uint32_t y)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::ContainsPoint(x, y);
    }
    static bool __fastcall OnKeyDown(cGZWin *self, void *, uint32_t key, uint32_t modifiers)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::OnKeyDown(key, modifiers);
    }
    static bool __fastcall OnKeyUp(cGZWin *self, void *, uint32_t key, uint32_t modifiers)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::OnKeyUp(key, modifiers);
    }
    static bool __fastcall OnMouseDown(cGZWin *self, void *, int32_t x, int32_t y, uint32_t keys)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::OnMouseDown(x, y, keys);
    }
    static bool __fastcall OnMouseUp(cGZWin *self, void *, int32_t x, int32_t y, uint32_t keys)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::OnMouseUp(x, y, keys);
    }
    static bool __fastcall OnMouseMove(cGZWin *self, void *, int32_t x, int32_t y, uint32_t keys)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::OnMouseMove(x, y, keys);
    }
    static bool __fastcall OnCommand(cGZWin *self, void *, uint32_t commandId, uint32_t buttonId)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::OnCommand(commandId, buttonId);
    }
    static bool __fastcall InstallWinProc(cGZWin *self, void *, cIGZWinProc *proc)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::InstallWinProc(proc);
    }
    static uint32_t __fastcall GetWindowClassID(cIGZWinGen *self, void *)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetWindowClassID();
    }
    static bool __fastcall SetGenFlag(cIGZWinGen *self, void *, uint32_t mask, bool on)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::SetGenFlag(mask, on);
    }
    static bool __fastcall SetWinProc(cIGZWinGen *self, void *, cIGZWinProc *proc)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::SetWinProc(proc);
    }
    static bool __fastcall GetWinProcInterface(cIGZWinGen *self, void *, uint32_t iid, void **out)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetWinProcInterface(iid, out);
    }
    static bool __fastcall GetClientArea(cIGZWinGen *self, void *, cGZRect *out)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetClientArea(out);
    }
    static bool __fastcall SetClientArea(cIGZWinGen *self, void *, const cGZRect *area)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::SetClientArea(area);
    }
    static bool __fastcall ReplaceBackImage(cIGZWinGen *self, void *, cIGZLegacyImage *image)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::ReplaceBackImage(image);
    }
    static bool __fastcall SetBackImage(cIGZWinGen *self, void *, int32_t type, cIGZLegacyImage *image)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::SetBackImage(type, image);
    }
    static bool __fastcall GetBackImage(cIGZWinGen *self, void *, cIGZLegacyImage **out)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetBackImage(out);
    }
    static bool __fastcall GetBackImageInfo(cIGZWinGen *self, void *, int32_t *type, cIGZLegacyImage **image)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetBackImageInfo(type, image);
    }
    static bool __fastcall GetBackImageType(cIGZWinGen *self, void *, int32_t *out)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetBackImageType(out);
    }
    static void __fastcall SetAttachment(cIGZWinGen *self, void *, uint32_t id, cIGZUnknown *object)
    {
        static_cast<cGZWinGen *>(self)->cGZWinGen::SetAttachment(id, object);
    }
    static bool __fastcall SetKeyedUserData(cIGZWinGen *self, void *, uint32_t key, uint32_t value)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::SetKeyedUserData(key, value);
    }
    static bool __fastcall GetAttachment(cIGZWinGen *self, void *, uint32_t id, uint32_t iid, void **out)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetAttachment(id, iid, out);
    }
    static bool __fastcall GetKeyedUserData(cIGZWinGen *self, void *, uint32_t key, uint32_t *out)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetKeyedUserData(key, out);
    }
    static void __fastcall RemoveAttachment(cIGZWinGen *self, void *, uint32_t id)
    {
        static_cast<cGZWinGen *>(self)->cGZWinGen::RemoveAttachment(id);
    }
    static bool __fastcall SetGutterRect(cIGZWinGen *self, void *, int32_t left, int32_t top, int32_t right,
                                         int32_t bottom)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::SetGutterRect(left, top, right, bottom);
    }
    static bool __fastcall SetGutters(cIGZWinGen *self, void *, int32_t x, int32_t y)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::SetGutters(x, y);
    }
    static bool __fastcall GetGutterRect(cIGZWinGen *self, void *, int32_t *left, int32_t *top, int32_t *right,
                                         int32_t *bottom)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetGutterRect(left, top, right, bottom);
    }
    static bool __fastcall GetGutters(cIGZWinGen *self, void *, int32_t *x, int32_t *y)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::GetGutters(x, y);
    }
    static bool __fastcall AddBar(cIGZWinGen *self, void *, uint32_t id, uint8_t fitMode, uint8_t style,
                                  const cGZRect *area)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::AddBar(id, fitMode, style, area);
    }
    static bool __fastcall AddDivider(cIGZWinGen *self, void *, uint32_t id, int32_t y)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::AddDivider(id, y);
    }
    static bool __fastcall DestroyChildWithID(cIGZWinGen *self, void *, uint32_t id)
    {
        return static_cast<cGZWinGen *>(self)->cGZWinGen::DestroyChildWithID(id);
    }
    static cGZWinGen::Region __fastcall RegionAt(cGZWinGen *self, void *, int32_t x, int32_t y)
    {
        return self->RegionAt(x, y);
    }
    static bool __fastcall ComputeClientArea(cGZWinGen *self, void *, int32_t width, int32_t height, cGZRect *out)
    {
        return self->ComputeClientArea(width, height, out);
    }
    static bool __fastcall AreaAroundClient(cGZWinGen *self, void *, const cGZRect *client, cGZRect *out)
    {
        return self->AreaAroundClient(client, out);
    }
    static bool __fastcall CreateSideBar(cGZWinGen *self, void *) { return self->CreateSideBar(); }
    static bool __fastcall CreateTitleBar(cGZWinGen *self, void *) { return self->CreateTitleBar(); }
    static bool __fastcall DestroySideBar(cGZWinGen *self, void *) { return self->DestroySideBar(); }
    static bool __fastcall DestroyTitleBar(cGZWinGen *self, void *) { return self->DestroyTitleBar(); }
    static bool __fastcall Close(cGZWinGen *self, void *, uint32_t result) { return self->Close(result); }
    static bool __fastcall UpdateLayout(cGZWinGen *self, void *) { return self->UpdateLayout(); }
    static bool __fastcall UpdateDividers(cGZWinGen *self, void *) { return self->UpdateDividers(); }
};

const HookSpec kHooks[] = {
    {"cGZWinGen_Construct", 0x937b4c, 32, 0x36bf40c7, reinterpret_cast<void *>(&cGZWinGenAdapters::Construct)},
    {"cGZWinGen_Destruct", 0x937c98, 32, 0x881d7ca1, reinterpret_cast<void *>(&cGZWinGenAdapters::Destruct)},
    {"cGZWinGen_DeletingDestruct", 0x937d0c, 32, 0xcdbe80b2,
     reinterpret_cast<void *>(&cGZWinGenAdapters::DeletingDestruct)},
    {"cGZWinGen_QueryInterface", 0x938d02, 32, 0x8d7aefea,
     reinterpret_cast<void *>(&cGZWinGenAdapters::QueryInterface)},
    {"cGZWinGen_DoMessage", 0x937fb7, 32, 0x7ffc9e46, reinterpret_cast<void *>(&cGZWinGenAdapters::DoMessage)},
    {"cGZWinGen_Activate", 0x938841, 32, 0xcd2b4975, reinterpret_cast<void *>(&cGZWinGenAdapters::Activate)},
    {"cGZWinGen_Teardown", 0x9394a0, 32, 0xd0d7a815, reinterpret_cast<void *>(&cGZWinGenAdapters::Teardown)},
    {"cGZWinGen_SetArea", 0x938dc9, 32, 0x5127a00c, reinterpret_cast<void *>(&cGZWinGenAdapters::SetArea)},
    {"cGZWinGen_ContainsScreenPoint", 0x938c51, 32, 0xa11c71ed,
     reinterpret_cast<void *>(&cGZWinGenAdapters::ContainsScreenPoint)},
    {"cGZWinGen_SetCaption", 0x939083, 32, 0xb49da1ae, reinterpret_cast<void *>(&cGZWinGenAdapters::SetCaption)},
    {"cGZWinGen_SetCursor", 0x9390bc, 32, 0xc04c5a5d, reinterpret_cast<void *>(&cGZWinGenAdapters::SetCursor)},
    {"cGZWinGen_Draw", 0x938397, 32, 0x08d0b98f, reinterpret_cast<void *>(&cGZWinGenAdapters::Draw)},
    {"cGZWinGen_ContainsPoint", 0x938c7e, 32, 0xb14ea050, reinterpret_cast<void *>(&cGZWinGenAdapters::ContainsPoint)},
    {"cGZWinGen_OnKeyDown", 0x9380d2, 32, 0xb22eca7a, reinterpret_cast<void *>(&cGZWinGenAdapters::OnKeyDown)},
    {"cGZWinGen_OnKeyUp", 0x938132, 32, 0xb4021afc, reinterpret_cast<void *>(&cGZWinGenAdapters::OnKeyUp)},
    {"cGZWinGen_OnMouseDown", 0x938167, 32, 0xd0dff12e, reinterpret_cast<void *>(&cGZWinGenAdapters::OnMouseDown)},
    {"cGZWinGen_OnMouseUp", 0x938379, 30, 0xef3ff2cc, reinterpret_cast<void *>(&cGZWinGenAdapters::OnMouseUp)},
    {"cGZWinGen_OnMouseMove", 0x9381ad, 32, 0xf61c4c30, reinterpret_cast<void *>(&cGZWinGenAdapters::OnMouseMove)},
    {"cGZWinGen_OnCommand", 0x9380a0, 32, 0x42041114, reinterpret_cast<void *>(&cGZWinGenAdapters::OnCommand)},
    {"cGZWinGen_InstallWinProc", 0x939288, 11, 0xd655ba4d,
     reinterpret_cast<void *>(&cGZWinGenAdapters::InstallWinProc)},
    {"cGZWinGen_GetWindowClassID", 0x9386cf, 6, 0x85f0f3cc,
     reinterpret_cast<void *>(&cGZWinGenAdapters::GetWindowClassID)},
    {"cGZWinGen_SetGenFlag", 0x939293, 32, 0x3dcb4487, reinterpret_cast<void *>(&cGZWinGenAdapters::SetGenFlag)},
    {"cGZWinGen_SetWinProc", 0x939392, 32, 0x085d8c87, reinterpret_cast<void *>(&cGZWinGenAdapters::SetWinProc)},
    {"cGZWinGen_GetWinProcInterface", 0x938831, 16, 0xa31a4eca,
     reinterpret_cast<void *>(&cGZWinGenAdapters::GetWinProcInterface)},
    {"cGZWinGen_GetClientArea", 0x9387ca, 20, 0xe1c8c62d, reinterpret_cast<void *>(&cGZWinGenAdapters::GetClientArea)},
    {"cGZWinGen_SetClientArea", 0x93920a, 20, 0xa33b52ba, reinterpret_cast<void *>(&cGZWinGenAdapters::SetClientArea)},
    {"cGZWinGen_ReplaceBackImage", 0x939017, 32, 0xb6c16ca9,
     reinterpret_cast<void *>(&cGZWinGenAdapters::ReplaceBackImage)},
    {"cGZWinGen_SetBackImage", 0x939045, 32, 0xc1d949c8, reinterpret_cast<void *>(&cGZWinGenAdapters::SetBackImage)},
    {"cGZWinGen_GetBackImage", 0x9386a7, 26, 0xecee8cce, reinterpret_cast<void *>(&cGZWinGenAdapters::GetBackImage)},
    {"cGZWinGen_GetBackImageInfo", 0x938690, 23, 0xd811c379,
     reinterpret_cast<void *>(&cGZWinGenAdapters::GetBackImageInfo)},
    {"cGZWinGen_GetBackImageType", 0x9386c1, 14, 0x230b6329,
     reinterpret_cast<void *>(&cGZWinGenAdapters::GetBackImageType)},
    {"cGZWinGen_SetAttachment", 0x93921e, 32, 0x9a5f6f92, reinterpret_cast<void *>(&cGZWinGenAdapters::SetAttachment)},
    {"cGZWinGen_SetKeyedUserData", 0x939271, 23, 0xcb214de3,
     reinterpret_cast<void *>(&cGZWinGenAdapters::SetKeyedUserData)},
    {"cGZWinGen_GetAttachment", 0x9387de, 32, 0xb74fba19, reinterpret_cast<void *>(&cGZWinGenAdapters::GetAttachment)},
    {"cGZWinGen_GetKeyedUserData", 0x938809, 27, 0x24ba012d,
     reinterpret_cast<void *>(&cGZWinGenAdapters::GetKeyedUserData)},
    {"cGZWinGen_RemoveAttachment", 0x938da9, 32, 0x448b6aac,
     reinterpret_cast<void *>(&cGZWinGenAdapters::RemoveAttachment)},
    {"cGZWinGen_SetGutterRect", 0x9390ea, 16, 0xcb8d715f, reinterpret_cast<void *>(&cGZWinGenAdapters::SetGutterRect)},
    {"cGZWinGen_SetGutters", 0x9390fa, 19, 0xfc083528, reinterpret_cast<void *>(&cGZWinGenAdapters::SetGutters)},
    {"cGZWinGen_GetGutterRect", 0x938709, 32, 0x18e1caea, reinterpret_cast<void *>(&cGZWinGenAdapters::GetGutterRect)},
    {"cGZWinGen_GetGutters", 0x9386f0, 25, 0x0c855d52, reinterpret_cast<void *>(&cGZWinGenAdapters::GetGutters)},
    {"cGZWinGen_AddBar", 0x937d50, 32, 0x4d093da5, reinterpret_cast<void *>(&cGZWinGenAdapters::AddBar)},
    {"cGZWinGen_AddDivider", 0x937ea5, 32, 0x3e793029, reinterpret_cast<void *>(&cGZWinGenAdapters::AddDivider)},
    {"cGZWinGen_DestroyChildWithID", 0x938d7e, 32, 0xcd7738be,
     reinterpret_cast<void *>(&cGZWinGenAdapters::DestroyChildWithID)},
    {"cGZWinGen_RegionAt", 0x9397d0, 32, 0x9c0695c8, reinterpret_cast<void *>(&cGZWinGenAdapters::RegionAt)},
    {"cGZWinGen_ComputeClientArea", 0x9398c1, 32, 0xfcfa4dd1,
     reinterpret_cast<void *>(&cGZWinGenAdapters::ComputeClientArea)},
    {"cGZWinGen_AreaAroundClient", 0x93994b, 32, 0xaead06c4,
     reinterpret_cast<void *>(&cGZWinGenAdapters::AreaAroundClient)},
    {"cGZWinGen_CreateSideBar", 0x939a9e, 32, 0xeab9aa0f, reinterpret_cast<void *>(&cGZWinGenAdapters::CreateSideBar)},
    {"cGZWinGen_CreateTitleBar", 0x939b93, 32, 0x67d6f315,
     reinterpret_cast<void *>(&cGZWinGenAdapters::CreateTitleBar)},
    {"cGZWinGen_DestroySideBar", 0x939ec3, 32, 0xc8019b89,
     reinterpret_cast<void *>(&cGZWinGenAdapters::DestroySideBar)},
    {"cGZWinGen_DestroyTitleBar", 0x939ee3, 32, 0x7a9405e6,
     reinterpret_cast<void *>(&cGZWinGenAdapters::DestroyTitleBar)},
    {"cGZWinGen_Close", 0x939fd8, 32, 0x20135d5c, reinterpret_cast<void *>(&cGZWinGenAdapters::Close)},
    {"cGZWinGen_UpdateLayout", 0x93a030, 32, 0x6a9fd535, reinterpret_cast<void *>(&cGZWinGenAdapters::UpdateLayout)},
    {"cGZWinGen_UpdateDividers", 0x93a1b2, 32, 0x143b7373,
     reinterpret_cast<void *>(&cGZWinGenAdapters::UpdateDividers)},
};
REGISTER_HOOKS(kHooks);

} // namespace
