#pragma once
// Hook-table glue of the pixel formats manager: the forwarders the table points the old RVAs at (a __thiscall member
// and a __fastcall function with a dummy second parameter take `this` in ecx and pop their stack arguments alike).
// The hooked constructor builds the object with our table; each forwarder still calls the manager's own member by
// qualified name, so a hooked RVA runs exactly our member whatever table the object carries.
#include "gz/PixelFormatsManager.h"

#include <new>

namespace nGZGraphic4 {

struct cPixelFormatsManagerDXAdapters {
    using Manager = cPixelFormatsManagerDX;

    static Manager *__fastcall Construct(Manager *self, void *) { return ::new (self) Manager(); } // 0x15d4b0
    static void __fastcall Destruct(Manager *self, void *) { self->Manager::~Manager(); }         // 0x15db70
    static Manager *__fastcall DeletingDestructor(Manager *self, void *, uint32_t flags)          // 0x15e3d0
    {
        self->Manager::~Manager();
        if (flags & 1) ::operator delete(self, sizeof(Manager));
        return self;
    }

    static bool __fastcall QueryInterface(Manager *self, void *, uint32_t riid, void **ppv)
    {
        return self->Manager::QueryInterface(riid, ppv);
    }
    static cIPixelFormat *__fastcall GetFormat(Manager *self, void *, uint32_t formatId)
    {
        return self->Manager::GetFormat(formatId);
    }
    static cIPixelFormat *__fastcall GetUnknownFormat(Manager *self, void *) { return self->Manager::GetUnknownFormat(); }
    static cIPixelFormat *__fastcall GetARGB(Manager *self, void *, uint32_t totalBits, uint32_t alphaBits, uint32_t redBits,
                                            uint32_t greenBits, uint32_t blueBits)
    {
        return self->Manager::GetARGB(totalBits, alphaBits, redBits, greenBits, blueBits);
    }
    static cIPixelFormat *__fastcall GetAlphaLuminance(Manager *self, void *, uint32_t totalBits, uint32_t alphaBits,
                                                      uint32_t luminanceBits)
    {
        return self->Manager::GetAlphaLuminance(totalBits, alphaBits, luminanceBits);
    }
    static cIPixelFormat *__fastcall GetABGRFloat(Manager *self, void *, uint32_t alphaBits, uint32_t blueBits,
                                                 uint32_t greenBits, uint32_t redBits)
    {
        return self->Manager::GetABGRFloat(alphaBits, blueBits, greenBits, redBits);
    }
    static cIPixelFormat *__fastcall GetYUV(Manager *self, void *, const uint8_t *fourcc) { return self->Manager::GetYUV(fourcc); }
    static cIPixelFormat *__fastcall GetDXT(Manager *self, void *, uint32_t version) { return self->Manager::GetDXT(version); }
    static cIPixelFormat *__fastcall GetDepthStencil(Manager *self, void *, uint32_t totalBits, uint32_t depthBits,
                                                    uint32_t stencilBits, uint32_t floatDepth)
    {
        return self->Manager::GetDepthStencil(totalBits, depthBits, stencilBits, floatDepth);
    }
};

} // namespace nGZGraphic4
