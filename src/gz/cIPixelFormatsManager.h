#pragma once
#include <cstdint>

#include "gz/cIGZUnknown.h"
#include "gz/cIPixelFormat.h"

// nGZGraphic4::cIPixelFormatsManager (iid 0xdac38a6f): the registry of the static pixel formats, as the graphics
// code asks for it (cIGraphicSystemDX slot 16, GetPixelFormatsManagerCached). The one implementation is
// cPixelFormatsManagerDX (gz/PixelFormatsManager.h, original vtable 0xd9d0c4, 13 slots). Slots 0-2 are cIGZUnknown's.
namespace nGZGraphic4 {

constexpr uint32_t kIidPixelFormatsManager = 0xdac38a6f;

class cIPixelFormatsManager : public cIGZUnknown {
public:
    // Slot 3: fills `out` (a cPixelFormatRange, gz/cDeviceEnum.h: {begin, cursor, end} iterators over the formats
    // whose class id is `filter`, 0 for all) and returns it.
    virtual void *CreateIterator(void *out, uint32_t filter) = 0;
    virtual cIPixelFormat *GetFormat(uint32_t formatId) = 0; // slot 4: the unknown format when no format has the id
    virtual cIPixelFormat *GetUnknownFormat() = 0;          // slot 5
    // Slots 6-11: the format with exactly these parameters, or null.
    virtual cIPixelFormat *GetARGB(uint32_t totalBits, uint32_t alphaBits, uint32_t redBits, uint32_t greenBits,
                                   uint32_t blueBits) = 0;                                                    // slot 6
    virtual cIPixelFormat *GetAlphaLuminance(uint32_t totalBits, uint32_t alphaBits, uint32_t luminanceBits) = 0; // slot 7
    virtual cIPixelFormat *GetABGRFloat(uint32_t alphaBits, uint32_t blueBits, uint32_t greenBits,
                                        uint32_t redBits) = 0;                                                // slot 8
    virtual cIPixelFormat *GetYUV(const uint8_t *fourcc) = 0;                                                 // slot 9
    virtual cIPixelFormat *GetDXT(uint32_t version) = 0;                                                      // slot 10
    virtual cIPixelFormat *GetDepthStencil(uint32_t totalBits, uint32_t depthBits, uint32_t stencilBits,
                                           uint32_t floatDepth) = 0;                                          // slot 11
    virtual ~cIPixelFormatsManager() = default;                                                               // slot 12
};

} // namespace nGZGraphic4
