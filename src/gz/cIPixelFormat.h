#pragma once
// The pixel format interfaces (nGZGraphic4::cIPixelFormat and the interfaces of its concrete classes), in the
// original's slot order. The formats themselves are in gz/PixelFormat.h. cIGZUnknown is slots 0-2.
//
//   cIPixelFormat                  3 GetFormatId   4 GetName   5 GetClassId   6 GetBitsPerPixel   7 GetBlockHeight
//                                  8 GetBlockWidth   9 GetRowBytes   10 Less
//   cIPixelFormatRGBColorSpace     11 alpha bits   12 red   13 green   14 blue   (the four colour classes)
//   cIPixelFormatABGRFloat         15 GetChannelBitsOr
//   cIPixelFormatARGB              15 GetUnusedBits   16 PackColor   17 UnpackColor
//   cIPixelFormatAlphaLuminance    15 GetLuminanceBits
//   cIPixelFormatDXT               15 GetVersion   16 GetBlockBytes
//   cIPixelFormatDepthStencil      11 GetDepthBits   12 IsFloatDepth   13 GetStencilBits
//   cIPixelFormatUnknown           (nothing more)
//   cIPixelFormatYUV               11 GetFourCC
// The concrete classes put their deleting destructor in the slot after their interface's last one.
#include <cstdint>

#include "gz/cIGZUnknown.h"

namespace nGZGraphic4 {

class cIPixelFormat : public cIGZUnknown {
public:
    virtual uint32_t GetFormatId() const = 0;     // slot 3: the D3DFORMAT (or FOURCC)
    virtual const char *GetName() const = 0; // slot 4
    virtual uint32_t GetClassId() const = 0;      // slot 5: the id QueryInterface answers to for this kind of format
    virtual int32_t GetBitsPerPixel() const = 0;  // slot 6 (CreateDevice compares it signed)
    virtual uint32_t GetBlockHeight() const = 0;  // slot 7 (a guess)
    virtual uint32_t GetBlockWidth() const = 0;   // slot 8 (a guess)
    virtual uint32_t GetRowBytes(uint32_t width) const = 0; // slot 9
    // slot 10: the formats' order (class id first, then the class's fields); the pixel format and display mode sets
    // sort with strict false (lane NK).
    virtual bool Less(const cIPixelFormat *other, bool strict) const = 0;
};

// The colour classes: one value per channel, in bits.
class cIPixelFormatRGBColorSpace : public cIPixelFormat {
public:
    virtual uint32_t GetAlphaBits() const = 0; // slot 11
    virtual uint32_t GetRedBits() const = 0;   // slot 12
    virtual uint32_t GetGreenBits() const = 0; // slot 13
    virtual uint32_t GetBlueBits() const = 0;  // slot 14
};

class cIPixelFormatABGRFloat : public cIPixelFormatRGBColorSpace {
public:
    virtual uint32_t GetChannelBitsOr() const = 0; // slot 15: the four counts OR-ed
};

class cIPixelFormatARGB : public cIPixelFormatRGBColorSpace {
public:
    virtual uint32_t GetUnusedBits() const = 0;                       // slot 15: total minus the four channels
    virtual uint32_t PackColor(const uint8_t *bgra) const = 0;        // slot 16
    virtual uint8_t *UnpackColor(uint8_t *bgra, uint32_t pixel) const = 0; // slot 17: returns bgra
};

class cIPixelFormatAlphaLuminance : public cIPixelFormatRGBColorSpace {
public:
    virtual uint32_t GetLuminanceBits() const = 0; // slot 15 (slots 12-14 answer the same)
};

class cIPixelFormatDXT : public cIPixelFormatRGBColorSpace {
public:
    virtual uint32_t GetVersion() const = 0;    // slot 15
    virtual uint32_t GetBlockBytes() const = 0; // slot 16
};

class cIPixelFormatDepthStencil : public cIPixelFormat {
public:
    virtual uint32_t GetDepthBits() const = 0;   // slot 11
    virtual uint8_t IsFloatDepth() const = 0;    // slot 12: only al is defined
    virtual uint32_t GetStencilBits() const = 0; // slot 13
};

class cIPixelFormatUnknown : public cIPixelFormat {};

class cIPixelFormatYUV : public cIPixelFormat {
public:
    virtual uint32_t GetFourCC() const = 0; // slot 11
};

} // namespace nGZGraphic4
