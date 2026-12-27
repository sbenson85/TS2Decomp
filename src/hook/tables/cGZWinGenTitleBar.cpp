#include "hook/hooks.h"
#include "ui/cGZWinGenTitleBar.h"

#include <cstdint>
#include <new>

namespace {

struct cGZWinGenTitleBarAdapters {
    static cGZWinGenTitleBar *__fastcall Construct(void *memory, void *) { return ::new (memory) cGZWinGenTitleBar; }
    static void __fastcall Destruct(cGZWinGenTitleBar *self, void *) { self->cGZWinGenTitleBar::~cGZWinGenTitleBar(); }
    static void *__fastcall DeletingDestruct(cGZWinGenTitleBar *self, void *, uint32_t flags)
    {
        self->cGZWinGenTitleBar::~cGZWinGenTitleBar();
        if (flags & 1) ::operator delete(self, sizeof(cGZWinGenTitleBar));
        return self;
    }

    static bool __fastcall QueryInterface(cGZWin *self, void *, uint32_t riid, void **ppv)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinGenTitleBar *>(self)->cGZWinGenTitleBar::QueryInterface(
            riid, ppv);
    }
    static bool __fastcall Activate(cGZWin *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinGenTitleBar *>(self)->cGZWinGenTitleBar::Activate();
    }
    static bool __fastcall Teardown(cGZWin *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinGenTitleBar *>(self)->cGZWinGenTitleBar::Teardown();
    }
    static void __fastcall SetArea(cGZWin *self, void *, int32_t left, int32_t top, int32_t right, int32_t bottom)
    {
        [[msvc::forceinline_calls]] static_cast<cGZWinGenTitleBar *>(self)->cGZWinGenTitleBar::SetArea(left, top, right,
                                                                                                       bottom);
    }
    static bool __fastcall SetCaption(cGZWin *self, void *, const cIGZString *text)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinGenTitleBar *>(self)->cGZWinGenTitleBar::SetCaption(text);
    }
    static bool __fastcall Draw(cGZWin *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinGenTitleBar *>(self)->cGZWinGenTitleBar::Draw();
    }
    static bool __fastcall FitToArea(cIGZWinFlatRect *self, void *, const cGZRect *area)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinGenTitleBar *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinGenTitleBar::FitToArea(area);
    }
    static bool __fastcall GetDisplayCaption(cIGZWinGenTitleBar *self, void *, cIGZString **out)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinGenTitleBar *>(self)
            ->cGZWinGenTitleBar::GetDisplayCaption(out);
    }
    static bool __fastcall GetMargins(cIGZWinGenTitleBar *self, void *, int32_t *left, int32_t *top, int32_t *right,
                                      int32_t *bottom)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinGenTitleBar *>(self)->cGZWinGenTitleBar::GetMargins(
            left, top, right, bottom);
    }

    static bool __fastcall GetMinSize(cGZWinGenTitleBar *self, void *, int32_t *minWidth, int32_t *minHeight)
    {
        [[msvc::forceinline_calls]] return self->GetMinSize(minWidth, minHeight);
    }
    static bool __fastcall IsTitleFlagSet(cGZWinGenTitleBar *self, void *, uint32_t mask)
    {
        [[msvc::forceinline_calls]] return self->IsTitleFlagSet(mask);
    }
    static bool __fastcall SetButtonFlags(cGZWinGenTitleBar *self, void *, uint32_t flag, bool on)
    {
        [[msvc::forceinline_calls]] return self->SetButtonFlags(flag, on);
    }
    static bool __fastcall SetFont(cGZWinGenTitleBar *self, void *, cIGZFont *font)
    {
        [[msvc::forceinline_calls]] return self->SetFont(font);
    }
    static bool __fastcall UpdateDisplayCaption(cGZWinGenTitleBar *self, void *)
    {
        [[msvc::forceinline_calls]] return self->UpdateDisplayCaption();
    }
    static bool __fastcall CreateButton(cGZWinGenTitleBar *self, void *, uint32_t buttonId, cIGZBuffer *image,
                                        cGZRect *imageRect, cIGZWinBtn **outBtn)
    {
        [[msvc::forceinline_calls]] return self->CreateButton(buttonId, image, imageRect, outBtn);
    }
    static bool __fastcall LayoutButtons(cGZWinGenTitleBar *self, void *)
    {
        [[msvc::forceinline_calls]] return self->LayoutButtons();
    }
};

const HookSpec kHooks[] = {
    {"cGZWinGenTitleBar_Construct", 0x937be9, 32, 0xcd9b28d1,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::Construct)},
    {"cGZWinGenTitleBar_Destruct", 0x937cd3, 32, 0x419cd9de,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::Destruct)},
    {"cGZWinGenTitleBar_DeletingDestruct", 0x937d2e, 32, 0x3d26bb2c,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::DeletingDestruct)},
    {"cGZWinGenTitleBar_QueryInterface", 0x938d2f, 32, 0x70ee63b7,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::QueryInterface)},
    {"cGZWinGenTitleBar_Activate", 0x93893c, 32, 0xc76ac38d,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::Activate)},
    {"cGZWinGenTitleBar_Teardown", 0x939582, 32, 0xae4eab8f,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::Teardown)},
    {"cGZWinGenTitleBar_SetArea", 0x938fc0, 32, 0x24c43110,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::SetArea)},
    {"cGZWinGenTitleBar_SetCaption", 0x9390a5, 23, 0x26347c3b,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::SetCaption)},
    {"cGZWinGenTitleBar_Draw", 0x938609, 32, 0xc6d96302, reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::Draw)},
    {"cGZWinGenTitleBar_FitToArea", 0x937f0d, 32, 0x06b82d6c,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::FitToArea)},
    {"cGZWinGenTitleBar_GetDisplayCaption", 0x9386d5, 27, 0x43ee1478,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::GetDisplayCaption)},
    {"cGZWinGenTitleBar_GetMargins", 0x93873a, 32, 0x0966c0bb,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::GetMargins)},
    {"cGZWinGenTitleBar_GetMinSize", 0x93875a, 32, 0x067a3bb3,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::GetMinSize)},
    {"cGZWinGenTitleBar_IsTitleFlagSet", 0x9387ba, 16, 0xa1e4bab0,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::IsTitleFlagSet)},
    {"cGZWinGenTitleBar_SetButtonFlags", 0x93910d, 32, 0xcffde78d,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::SetButtonFlags)},
    {"cGZWinGenTitleBar_SetFont", 0x9391c9, 32, 0x5418902f,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::SetFont)},
    {"cGZWinGenTitleBar_UpdateDisplayCaption", 0x93962a, 32, 0x6d32bf0a,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::UpdateDisplayCaption)},
    {"cGZWinGenTitleBar_CreateButton", 0x9399f2, 32, 0x299942c5,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::CreateButton)},
    {"cGZWinGenTitleBar_LayoutButtons", 0x93a1e9, 32, 0x006ae143,
     reinterpret_cast<void *>(&cGZWinGenTitleBarAdapters::LayoutButtons)},
};

REGISTER_HOOKS(kHooks);

} // namespace
