#pragma once
// Hook-table glue of the pixel formats: the forwarders the table points the old RVAs at.
#include "gz/PixelFormat.h"

#include <new>

namespace nGZGraphic4 {

// What the image reaches by RVA, as __fastcall forwarders the hook table points at (a __thiscall member and a
// __fastcall function with a dummy second parameter take `this` in ecx and pop their stack arguments alike). Each
// calls its class's own member, not through the object's table: the object may carry the game's.
struct PixelFormatAdapters {
    // Constructors (0x15b840 .. 0x15d230).
    template <class C, class... Args> static C *__fastcall Construct(C *self, void *, Args... args)
    {
        return ::new (self) C(args...);
    }

    // The deleting destructor of C (the BaseT instantiations' frees only their 0x20 bytes).
    template <class C> static C *__fastcall DeletingDestructor(C *self, void *, uint32_t flags)
    {
        self->C::~C();
        if (flags & 1) ::operator delete(self, sizeof(C));
        return self;
    }

    template <class C> static bool __fastcall QueryInterface(C *self, void *, uint32_t riid, void **ppv)
    {
        [[msvc::forceinline_calls]] return self->C::QueryInterface(riid, ppv);
    }
    template <class C> static uint32_t __fastcall GetClassId(C *self, void *)
    {
        [[msvc::forceinline_calls]] return self->C::GetClassId();
    }
    template <class C> static int32_t __fastcall GetBitsPerPixel(C *self, void *)
    {
        [[msvc::forceinline_calls]] return self->C::GetBitsPerPixel();
    }
    template <class C> static uint32_t __fastcall GetRowBytes(C *self, void *, uint32_t width)
    {
        [[msvc::forceinline_calls]] return self->C::GetRowBytes(width);
    }
    template <class C> static bool __fastcall Less(C *self, void *, const cIPixelFormat *other, bool strict)
    {
        [[msvc::forceinline_calls]] return self->C::Less(other, strict);
    }
    template <class C> static uint32_t __fastcall GetBlockBytes(C *self, void *)
    {
        [[msvc::forceinline_calls]] return self->C::GetBlockBytes();
    }
    template <class C> static uint32_t __fastcall GetChannelBitsOr(C *self, void *)
    {
        [[msvc::forceinline_calls]] return self->C::GetChannelBitsOr();
    }
    template <class C> static uint32_t __fastcall GetUnusedBits(C *self, void *)
    {
        [[msvc::forceinline_calls]] return self->C::GetUnusedBits();
    }
};

// The forwarders of members defined in PixelFormat.cpp are instantiated there (explicitly), where the member bodies
// are visible and the optimiser folds them into the forwarder, as the original's slot bodies were: one definition
// for the hook table and the tests alike.
extern template bool __fastcall PixelFormatAdapters::QueryInterface<cPixelFormatABGRFloat>(cPixelFormatABGRFloat *, void *, uint32_t, void **);
extern template bool __fastcall PixelFormatAdapters::QueryInterface<cPixelFormatARGB>(cPixelFormatARGB *, void *, uint32_t, void **);
extern template bool __fastcall PixelFormatAdapters::QueryInterface<cPixelFormatAlphaLuminance>(cPixelFormatAlphaLuminance *, void *, uint32_t, void **);
extern template bool __fastcall PixelFormatAdapters::QueryInterface<cPixelFormatDXT>(cPixelFormatDXT *, void *, uint32_t, void **);
extern template int32_t __fastcall PixelFormatAdapters::GetBitsPerPixel<cPixelFormatABGRFloat>(cPixelFormatABGRFloat *, void *);
extern template uint32_t __fastcall PixelFormatAdapters::GetRowBytes<cPixelFormatABGRFloat>(cPixelFormatABGRFloat *, void *, uint32_t);
extern template uint32_t __fastcall PixelFormatAdapters::GetRowBytes<cPixelFormatDXT>(cPixelFormatDXT *, void *, uint32_t);
extern template uint32_t __fastcall PixelFormatAdapters::GetRowBytes<cPixelFormatYUV>(cPixelFormatYUV *, void *, uint32_t);
extern template uint32_t __fastcall PixelFormatAdapters::GetBlockBytes<cPixelFormatDXT>(cPixelFormatDXT *, void *);
extern template uint32_t __fastcall PixelFormatAdapters::GetChannelBitsOr<cPixelFormatABGRFloat>(cPixelFormatABGRFloat *, void *);
extern template uint32_t __fastcall PixelFormatAdapters::GetUnusedBits<cPixelFormatARGB>(cPixelFormatARGB *, void *);

} // namespace nGZGraphic4
