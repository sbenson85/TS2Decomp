#include "hook/hooks.h"
#include "ui/cGZWinFlatRect.h"

#include <cstdint>
#include <new>

namespace {

struct cGZWinFlatRectAdapters {
    static cGZWinFlatRect *__fastcall Construct(void *memory, void *) { return ::new (memory) cGZWinFlatRect; }
    static void __fastcall Destruct(cGZWinFlatRect *self, void *) { self->cGZWinFlatRect::~cGZWinFlatRect(); }
    static void *__fastcall DeletingDestruct(cGZWinFlatRect *self, void *, uint32_t flags)
    {
        self->cGZWinFlatRect::~cGZWinFlatRect();
        if (flags & 1) ::operator delete(self, sizeof(cGZWinFlatRect));
        return self;
    }

    static bool __fastcall QueryInterface(cGZWin *self, void *, uint32_t riid, void **ppv)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(self)->cGZWinFlatRect::QueryInterface(riid,
                                                                                                               ppv);
    }
    static bool __fastcall DoMessage(cGZWin *self, void *, cGZMessage *message)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(self)->cGZWinFlatRect::DoMessage(message);
    }
    static bool __fastcall Draw(cGZWin *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(self)->cGZWinFlatRect::Draw();
    }

    static void __fastcall SetNativeBorderColor(cIGZWinFlatRect *self, void *, uint32_t native)
    {
        [[msvc::forceinline_calls]] static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::SetNativeBorderColor(native);
    }
    static void __fastcall SetBorderColor(cIGZWinFlatRect *self, void *, uint8_t red, uint8_t green, uint8_t blue)
    {
        [[msvc::forceinline_calls]] static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::SetBorderColor(red, green, blue);
    }
    static void __fastcall SetColor(cIGZWinFlatRect *self, void *, uint32_t index, uint8_t red, uint8_t green,
                                    uint8_t blue)
    {
        [[msvc::forceinline_calls]] static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::SetColor(index, red, green, blue);
    }
    static void __fastcall GetColor(cIGZWinFlatRect *self, void *, uint32_t index, uint8_t *red, uint8_t *green,
                                    uint8_t *blue)
    {
        [[msvc::forceinline_calls]] static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::GetColor(index, red, green, blue);
    }
    static bool __fastcall SetStyle(cIGZWinFlatRect *self, void *, uint32_t bits)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::SetFlatRectStyle(bits);
    }
    static uint8_t __fastcall GetStyle(cIGZWinFlatRect *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::GetFlatRectStyle();
    }
    static bool __fastcall IsStyleSet(cIGZWinFlatRect *self, void *, uint32_t mask)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::IsStyleSet(mask);
    }
    static void __fastcall SetNativeBorderColors(cIGZWinFlatRect *self, void *, uint32_t left, uint32_t top,
                                                 uint32_t right, uint32_t bottom)
    {
        [[msvc::forceinline_calls]] static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::SetNativeBorderColors(left, top, right, bottom);
    }
    static void __fastcall GetNativeBorderColors(cIGZWinFlatRect *self, void *, uint32_t *left, uint32_t *top,
                                                 uint32_t *right, uint32_t *bottom)
    {
        [[msvc::forceinline_calls]] static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::GetNativeBorderColors(left, top, right, bottom);
    }
    static bool __fastcall FitToArea(cIGZWinFlatRect *self, void *, const cGZRect *area)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::FitToArea(area);
    }
    static bool __fastcall SetFitMode(cIGZWinFlatRect *self, void *, uint8_t mode)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::SetFitMode(mode);
    }
    static uint8_t __fastcall GetFitMode(cIGZWinFlatRect *self, void *)
    {
        [[msvc::forceinline_calls]] return static_cast<cGZWinFlatRect *>(static_cast<cGZWinFlatRectFace *>(self))
            ->cGZWinFlatRect::GetFitMode();
    }
};

const HookSpec kHooks[] = {
    {"cGZWinFlatRect_Create", 0x92f793, 25, 0x2a6d02bf, reinterpret_cast<void *>(&cGZWinFlatRect::Create)},
    {"cGZWinFlatRect_Construct", 0x93a3f9, 32, 0x6be7de93, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::Construct)},
    {"cGZWinFlatRect_Destruct", 0x93a436, 32, 0xfa682e53, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::Destruct)},
    {"cGZWinFlatRect_DeletingDestruct", 0x93a456, 32, 0xd5d62ecb,
     reinterpret_cast<void *>(&cGZWinFlatRectAdapters::DeletingDestruct)},
    {"cGZWinFlatRect_QueryInterface", 0x93a7f2, 32, 0x318e120e,
     reinterpret_cast<void *>(&cGZWinFlatRectAdapters::QueryInterface)},
    {"cGZWinFlatRect_DoMessage", 0x93a51c, 32, 0xb4ddf033, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::DoMessage)},
    {"cGZWinFlatRect_Draw", 0x93a56e, 32, 0x51ee430e, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::Draw)},
    {"cGZWinFlatRect_SetNativeBorderColor", 0x93a8fd, 32, 0xea2b670c,
     reinterpret_cast<void *>(&cGZWinFlatRectAdapters::SetNativeBorderColor)},
    {"cGZWinFlatRect_SetBorderColor", 0x93a829, 32, 0xf8ec62e6,
     reinterpret_cast<void *>(&cGZWinFlatRectAdapters::SetBorderColor)},
    {"cGZWinFlatRect_SetColor", 0x93a857, 32, 0x37ba53c8, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::SetColor)},
    {"cGZWinFlatRect_GetColor", 0x93a6d2, 32, 0x03e7fbe1, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::GetColor)},
    {"cGZWinFlatRect_SetStyle", 0x93aa2d, 32, 0xc1f6bd17, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::SetStyle)},
    {"cGZWinFlatRect_GetStyle", 0x93a7e8, 5, 0x7229f132, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::GetStyle)},
    {"cGZWinFlatRect_IsStyleSet", 0x93a7db, 13, 0x7d861a1d,
     reinterpret_cast<void *>(&cGZWinFlatRectAdapters::IsStyleSet)},
    {"cGZWinFlatRect_SetNativeBorderColors", 0x93a939, 32, 0x02b34a49,
     reinterpret_cast<void *>(&cGZWinFlatRectAdapters::SetNativeBorderColors)},
    {"cGZWinFlatRect_GetNativeBorderColors", 0x93a749, 32, 0xcacab251,
     reinterpret_cast<void *>(&cGZWinFlatRectAdapters::GetNativeBorderColors)},
    {"cGZWinFlatRect_FitToArea", 0x93a478, 32, 0xb481a60e, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::FitToArea)},
    {"cGZWinFlatRect_SetFitMode", 0x93ab40, 12, 0x2be193ca,
     reinterpret_cast<void *>(&cGZWinFlatRectAdapters::SetFitMode)},
    {"cGZWinFlatRect_GetFitMode", 0x93a7ed, 5, 0x6b32c073, reinterpret_cast<void *>(&cGZWinFlatRectAdapters::GetFitMode)},
};

REGISTER_HOOKS(kHooks);

} // namespace
