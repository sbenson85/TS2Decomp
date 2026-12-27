#pragma once
#include <cstddef>
#include <cstdint>
#include <new>
#include <string>

#include "game/owned.h"
#include "gz/cIPixelFormat.h"

// The nGZGraphic4 pixel format objects: cPixelFormat (the generic format) and its seven concrete descriptions.
// Each format is a small object that names a texel layout and answers questions about it (bits per pixel,
// bytes per row, per-channel bit counts); the manager (cPixelFormatsManagerDX, gz/PixelFormatsManager.h) keeps
// them in a sorted vector ordered by Less and looks formats up by building a temporary object on the stack.
// RVAs are 1.18.0.187.
//
// The classes are the original's: each concrete class derives from cPixelFormatBaseT<Interface, Iid>, which
// derives from the class's interface (gz/cIPixelFormat.h), and none of them derives from cPixelFormat (the
// generic one is the base template's instantiation for cIPixelFormat). The base template is the first 0x20
// bytes of every format: the vtable at +0, the format id at +4 (a D3DFORMAT value or FOURCC; 0 for lookup
// keys) and the name, a std::string, at +8. The concrete classes append plain 32-bit fields from +0x20.
// Interface ids (the "class id" of slot 5) are the ids QueryInterface answers to besides cIGZUnknown (1) and
// the base id.
//
// The objects are static, so AddRef and Release return 1 and keep no count. Callers hold them as
// cIPixelFormat * (or the concrete interface) and never see the classes.
//
// Our objects carry our compiler's tables (OwnVTable(); a vtable pair with the original's, tests/vt_pairs.cpp).
// What the image's code reaches by RVA (constructors, deleting destructors, the slots of game-built objects) is
// hooked through PixelFormatAdapters (src/hook/tables/PixelFormatAdapters.h, PixelFormat.cpp).
//
// Slots shared by several classes in the image (one body folded across them) are one member here per class
// that reads its own field; the RVA comments name the image's body.
namespace nGZGraphic4 {

// Interface ids accepted by QueryInterface (compared directly).
constexpr uint32_t kIidUnknown = 1;               // cIGZUnknown
constexpr uint32_t kIidPixelFormat = 0xbac3896f;  // cIPixelFormat (also the base class id)
constexpr uint32_t kIidRgbColorSpace = 0x4c96818d; // cIPixelFormatRGBColorSpace (the four colour classes)
constexpr uint32_t kIidABGRFloat = 0x2b3f3457;
constexpr uint32_t kIidARGB = 0x9ac38991;
constexpr uint32_t kIidAlphaLuminance = 0x2cb4c095;
constexpr uint32_t kIidDXT = 0xbac3f24f;
constexpr uint32_t kIidDepthStencil = 0x5ac389b6;
constexpr uint32_t kIidUnknownFormat = 0x5b672736; // cIPixelFormatUnknown
constexpr uint32_t kIidYUV = 0x9ac3899e;

// cPixelFormatBaseT<Interface, Iid>: the common first 0x20 bytes and the slots every format shares (0-5 and
// Less); the deleting destructor is the slot after the interface's last. Abstract: the slots 6-9 (and the
// interface's own) are the concrete class's.
template <class Interface, uint32_t Iid> class cPixelFormatBaseT : public Interface {
public:
    // Slot 0: answers Iid, cIGZUnknown and the base id (the image has one body per instantiation).
    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (!ppv) return false;
        if (riid != Iid && riid != kIidUnknown && riid != kIidPixelFormat) return false;
        *ppv = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return 1; }  // slot 1, 0x15e510 (shared)
    uint32_t Release() override { return 1; } // slot 2
    uint32_t GetFormatId() const override { return mFormatId; } // slot 3, 0x147a30 (shared)
    const char *GetName() const override { return mName.c_str(); } // slot 4, 0x15e820 (shared)
    uint32_t GetClassId() const override { return Iid; }        // slot 5, 0x15fd30..0x15fda0
    // slot 10, 0x15eba0 (shared by every instantiation): ordering by class id, then (unless `strict`) by format
    // id. `strict` makes equal class ids compare as not-less.
    bool Less(const cIPixelFormat *other, bool strict) const override;
    virtual ~cPixelFormatBaseT() = default; // the slot after the interface's: frees the name

    uint32_t mFormatId; // +0x04
    std::string mName;  // +0x08 (0x18 bytes: buffer, size, capacity)

protected:
    explicit cPixelFormatBaseT(uint32_t formatId) : mFormatId(formatId) {}
};

template <class Interface, uint32_t Iid>
bool cPixelFormatBaseT<Interface, Iid>::Less(const cIPixelFormat *other, bool strict) const
{
    // Class ids first (the slot is called again for the second comparison, as the original does).
    uint32_t theirs = other->GetClassId();
    uint32_t mine = GetClassId();
    if (mine < theirs) return true;
    theirs = other->GetClassId();
    mine = GetClassId();
    if (mine > theirs) return false;
    if (strict) return false;
    theirs = other->GetFormatId();
    mine = GetFormatId();
    return mine < theirs;
}

// The generic format (cPixelFormatBaseT<cIPixelFormat, kIidPixelFormat>'s only user, the base of nothing).
// Vtable 0xd9d130 (BaseT 0xd9d0fc).
class cPixelFormat : public cPixelFormatBaseT<cIPixelFormat, kIidPixelFormat> {
public:
    static constexpr uint32_t kVTable = 0xd9d130;
    static constexpr uint32_t kSize = 0x20;
    static const void *OwnVTable();

    // 0x15b840, ret 4: records the id and names the format "Unimplemented:<id>".
    explicit cPixelFormat(uint32_t formatId);

    int32_t GetBitsPerPixel() const override { return 1; }  // slot 6, 0x15e510 (shared)
    uint32_t GetBlockHeight() const override { return 1; }  // slot 7
    uint32_t GetBlockWidth() const override { return 1; }   // slot 8
    uint32_t GetRowBytes(uint32_t width) const override { return width; } // slot 9, 0x147140 (shared)
    ~cPixelFormat() override = default;                      // slot 11, 0x15dcb0
};
static_assert(offsetof(cPixelFormat, mFormatId) == 4, "cPixelFormat: format id at +4");
static_assert(offsetof(cPixelFormat, mName) == 8, "cPixelFormat: name at +8");
static_assert(sizeof(cPixelFormat) == cPixelFormat::kSize, "cPixelFormat: 0x20 bytes");

// 0x30 bytes. Channels in memory order A, B, G, R as floats ("A32B32G32R32F"). Slots 11-14 are the colour
// space channel bit counts: 11 alpha, 12 red, 13 green, 14 blue. Vtable 0xd9d344 (BaseT 0xd9d2fc).
class cPixelFormatABGRFloat : public cPixelFormatBaseT<cIPixelFormatABGRFloat, kIidABGRFloat> {
public:
    using Base = cPixelFormatBaseT<cIPixelFormatABGRFloat, kIidABGRFloat>;
    static constexpr uint32_t kVTable = 0xd9d344;
    static constexpr uint32_t kSize = 0x30;
    static const void *OwnVTable();

    // 0x15ba30, ret 0x14. The name is the non-zero channels "A<n>B<n>G<n>R<n>" then "F".
    cPixelFormatABGRFloat(uint32_t formatId, uint32_t alphaBits, uint32_t blueBits, uint32_t greenBits, uint32_t redBits);

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x15fb00: also answers kIidRgbColorSpace
    int32_t GetBitsPerPixel() const override;  // slot 6, 0x15e540: the sum of the four channels
    uint32_t GetBlockHeight() const override { return 1; }   // slot 7, 0x15e510 (shared)
    uint32_t GetBlockWidth() const override { return 1; }    // slot 8
    uint32_t GetRowBytes(uint32_t width) const override;     // slot 9, 0x15e620: (slot 6 * width + 7) / 8
    bool Less(const cIPixelFormat *other, bool strict) const override; // slot 10, 0x15ec10
    uint32_t GetAlphaBits() const override { return mAlphaBits; } // slot 11, 0x15e550 (shared)
    uint32_t GetRedBits() const override { return mRedBits; }     // slot 12, 0x147770 (shared)
    uint32_t GetGreenBits() const override { return mGreenBits; } // slot 13, 0x15f390 (shared)
    uint32_t GetBlueBits() const override { return mBlueBits; }   // slot 14, 0x15e970 (shared)
    uint32_t GetChannelBitsOr() const override;                   // slot 15, 0x15f900
    ~cPixelFormatABGRFloat() override = default;                  // slot 16, 0x15e060

    uint32_t mAlphaBits; // +0x20
    uint32_t mBlueBits;  // +0x24
    uint32_t mGreenBits; // +0x28
    uint32_t mRedBits;   // +0x2c
};
static_assert(offsetof(cPixelFormatABGRFloat, mAlphaBits) == 0x20, "ABGRFloat: alpha at +0x20");
static_assert(offsetof(cPixelFormatABGRFloat, mRedBits) == 0x2c, "ABGRFloat: red at +0x2c");
static_assert(sizeof(cPixelFormatABGRFloat) == cPixelFormatABGRFloat::kSize, "ABGRFloat: 0x30 bytes");

// 0x34 bytes. Integer channels packed A (top), R, G, B (bottom). Vtable 0xd9d21c (BaseT 0xd9d1cc).
class cPixelFormatARGB : public cPixelFormatBaseT<cIPixelFormatARGB, kIidARGB> {
public:
    using Base = cPixelFormatBaseT<cIPixelFormatARGB, kIidARGB>;
    static constexpr uint32_t kVTable = 0xd9d21c;
    static constexpr uint32_t kSize = 0x34;
    static const void *OwnVTable();

    // 0x15bf40, ret 0x18. The name is "BPP<total>" then "A<n>R<n>G<n>B<n>" for the non-zero channels.
    cPixelFormatARGB(uint32_t formatId, uint32_t totalBits, uint32_t alphaBits, uint32_t redBits, uint32_t greenBits, uint32_t blueBits);

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x15fb50: also answers kIidRgbColorSpace
    int32_t GetBitsPerPixel() const override { return static_cast<int32_t>(mTotalBits); } // slot 6, 0x15e550 (shared)
    uint32_t GetBlockHeight() const override { return 1; }   // slot 7, 0x15e510 (shared)
    uint32_t GetBlockWidth() const override { return 1; }    // slot 8
    uint32_t GetRowBytes(uint32_t width) const override;     // slot 9, 0x15e640 (shared): (bits * width + 7) / 8
    bool Less(const cIPixelFormat *other, bool strict) const override; // slot 10, 0x15ed40
    uint32_t GetAlphaBits() const override { return mAlphaBits; } // slot 11, 0x15e970 (shared)
    uint32_t GetRedBits() const override { return mRedBits; }     // slot 12, 0x15f390 (shared)
    uint32_t GetGreenBits() const override { return mGreenBits; } // slot 13, 0x147770 (shared)
    uint32_t GetBlueBits() const override { return mBlueBits; }   // slot 14, 0x1457d0 (shared)
    uint32_t GetUnusedBits() const override;                      // slot 15, 0x15fdb0: total minus the four channels
    // slot 16, 0x15e6a0: packs B, G, R, A bytes (bgra[0..3]) scaled to the channel widths: round(v * (2^n - 1) / 255).
    uint32_t PackColor(const uint8_t *bgra) const override;
    // slot 17, 0x15e790, ret 8: splits a pixel into B, G, R, A at bgra[0..3] (channel bits, not rescaled); returns bgra.
    uint8_t *UnpackColor(uint8_t *bgra, uint32_t pixel) const override;
    ~cPixelFormatARGB() override = default;                       // slot 18, 0x15e0d0

    uint32_t mTotalBits; // +0x20
    uint32_t mAlphaBits; // +0x24
    uint32_t mRedBits;   // +0x28
    uint32_t mGreenBits; // +0x2c
    uint32_t mBlueBits;  // +0x30
};
static_assert(offsetof(cPixelFormatARGB, mTotalBits) == 0x20, "ARGB: total at +0x20");
static_assert(offsetof(cPixelFormatARGB, mBlueBits) == 0x30, "ARGB: blue at +0x30");
static_assert(sizeof(cPixelFormatARGB) == cPixelFormatARGB::kSize, "ARGB: 0x34 bytes");

// 0x2c bytes. Alpha plus one luminance channel (slots 12-15 all report the luminance bits). Vtable 0xd9d2b4
// (BaseT 0xd9d26c).
class cPixelFormatAlphaLuminance : public cPixelFormatBaseT<cIPixelFormatAlphaLuminance, kIidAlphaLuminance> {
public:
    using Base = cPixelFormatBaseT<cIPixelFormatAlphaLuminance, kIidAlphaLuminance>;
    static constexpr uint32_t kVTable = 0xd9d2b4;
    static constexpr uint32_t kSize = 0x2c;
    static const void *OwnVTable();

    // 0x15c5b0, ret 0x10. The name is "BPP<total>", "A<n>" if alpha is non-zero, then "L<n>".
    cPixelFormatAlphaLuminance(uint32_t formatId, uint32_t totalBits, uint32_t alphaBits, uint32_t luminanceBits);

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x15fba0: also answers kIidRgbColorSpace
    int32_t GetBitsPerPixel() const override { return static_cast<int32_t>(mTotalBits); } // slot 6, 0x15e550 (shared)
    uint32_t GetBlockHeight() const override { return 1; }   // slot 7, 0x15e510 (shared)
    uint32_t GetBlockWidth() const override { return 1; }    // slot 8
    uint32_t GetRowBytes(uint32_t width) const override;     // slot 9, 0x15e640 (shared)
    bool Less(const cIPixelFormat *other, bool strict) const override; // slot 10, 0x15eee0
    uint32_t GetAlphaBits() const override { return mAlphaBits; }           // slot 11, 0x15e970 (shared)
    uint32_t GetRedBits() const override { return mLuminanceBits; }         // slots 12-15, 0x15f390 (shared)
    uint32_t GetGreenBits() const override { return mLuminanceBits; }
    uint32_t GetBlueBits() const override { return mLuminanceBits; }
    uint32_t GetLuminanceBits() const override { return mLuminanceBits; }
    ~cPixelFormatAlphaLuminance() override = default;                       // slot 16, 0x15e140

    uint32_t mTotalBits;     // +0x20
    uint32_t mAlphaBits;     // +0x24
    uint32_t mLuminanceBits; // +0x28
};
static_assert(offsetof(cPixelFormatAlphaLuminance, mTotalBits) == 0x20, "AlphaLuminance: total at +0x20");
static_assert(sizeof(cPixelFormatAlphaLuminance) == cPixelFormatAlphaLuminance::kSize, "AlphaLuminance: 0x2c bytes");

// 0x2c bytes. Block-compressed formats: "DXT<version>". Vtable 0xd9d3d8 (BaseT 0xd9d38c).
class cPixelFormatDXT : public cPixelFormatBaseT<cIPixelFormatDXT, kIidDXT> {
public:
    using Base = cPixelFormatBaseT<cIPixelFormatDXT, kIidDXT>;
    static constexpr uint32_t kVTable = 0xd9d3d8;
    static constexpr uint32_t kSize = 0x2c;
    static const void *OwnVTable();

    // 0x15c9c0, ret 8. Versions 1-5 set the bits per pixel (4 for DXT1, else 8) and alpha bits (1, 4 for
    // DXT2/3, 8 for DXT4/5); anything else leaves 1 and 0. The name is "DXT<version>".
    cPixelFormatDXT(uint32_t formatId, uint32_t version);

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x15fbf0: also answers kIidRgbColorSpace
    int32_t GetBitsPerPixel() const override { return static_cast<int32_t>(mBitsPerPixel); } // slot 6, 0x15e550 (shared)
    uint32_t GetBlockHeight() const override { return 4; }   // slots 7, 8, 0x155a00 (shared): in pixels
    uint32_t GetBlockWidth() const override { return 4; }
    uint32_t GetRowBytes(uint32_t width) const override;     // slot 9, 0x15e660: whole 4-pixel blocks * bits * 2, ret 4
    bool Less(const cIPixelFormat *other, bool strict) const override; // slot 10, 0x15f000
    uint32_t GetAlphaBits() const override { return mAlphaBits; } // slot 11, 0x15e970 (shared)
    uint32_t GetRedBits() const override { return 8; }            // slots 12-14, 0x1559c0 (shared)
    uint32_t GetGreenBits() const override { return 8; }
    uint32_t GetBlueBits() const override { return 8; }
    uint32_t GetVersion() const override { return mVersion; }     // slot 15, 0x15f390 (shared)
    uint32_t GetBlockBytes() const override;                      // slot 16, 0x15e560: bits per pixel * 2
    ~cPixelFormatDXT() override = default;                        // slot 17, 0x15e1b0

    uint32_t mBitsPerPixel; // +0x20
    uint32_t mAlphaBits;    // +0x24
    uint32_t mVersion;      // +0x28
};
static_assert(offsetof(cPixelFormatDXT, mBitsPerPixel) == 0x20, "DXT: bits at +0x20");
static_assert(sizeof(cPixelFormatDXT) == cPixelFormatDXT::kSize, "DXT: 0x2c bytes");

// 0x30 bytes. Depth and stencil. Vtable 0xd9d4d4 (BaseT 0xd9d494).
class cPixelFormatDepthStencil : public cPixelFormatBaseT<cIPixelFormatDepthStencil, kIidDepthStencil> {
public:
    using Base = cPixelFormatBaseT<cIPixelFormatDepthStencil, kIidDepthStencil>;
    static constexpr uint32_t kVTable = 0xd9d4d4;
    static constexpr uint32_t kSize = 0x30;
    static const void *OwnVTable();

    // 0x15cc10, ret 0x14 (the flag is the low byte of its argument). The name is "D<depth>", "F" if the depth
    // is floating point, "S<stencil>" if non-zero, "X<unused>" if the total exceeds both. The padding after the
    // flag (+0x2d..0x2f) is never written.
    cPixelFormatDepthStencil(uint32_t formatId, uint32_t totalBits, uint32_t depthBits, uint32_t stencilBits, uint8_t floatDepth);

    // slot 0, 0x15fa70: the base template's
    int32_t GetBitsPerPixel() const override { return static_cast<int32_t>(mTotalBits); } // slot 6, 0x15e550 (shared)
    uint32_t GetBlockHeight() const override { return 1; }   // slot 7, 0x15e510 (shared)
    uint32_t GetBlockWidth() const override { return 1; }    // slot 8
    uint32_t GetRowBytes(uint32_t width) const override;     // slot 9, 0x15e640 (shared)
    bool Less(const cIPixelFormat *other, bool strict) const override; // slot 10, 0x15f0b0
    uint32_t GetDepthBits() const override { return mDepthBits; }     // slot 11, 0x15e970 (shared)
    uint8_t IsFloatDepth() const override { return mFloatDepth; }     // slot 12, 0x15e850 (shared): the raw byte; only al is defined
    uint32_t GetStencilBits() const override { return mStencilBits; } // slot 13, 0x15f390 (shared)
    ~cPixelFormatDepthStencil() override = default;                   // slot 14, 0x15e220

    uint32_t mTotalBits;   // +0x20
    uint32_t mDepthBits;   // +0x24
    uint32_t mStencilBits; // +0x28
    uint8_t mFloatDepth;   // +0x2c (+0x2d..0x2f padding)
};
static_assert(offsetof(cPixelFormatDepthStencil, mTotalBits) == 0x20, "DepthStencil: total at +0x20");
static_assert(offsetof(cPixelFormatDepthStencil, mFloatDepth) == 0x2c, "DepthStencil: float flag at +0x2c");
static_assert(sizeof(cPixelFormatDepthStencil) == cPixelFormatDepthStencil::kSize, "DepthStencil: 0x30 bytes");

// 0x20 bytes, only the common part. The game has one static instance (constant-initialised, the initialiser
// 0x137cf0 names it). Vtable 0xd9d198 (BaseT 0xd9d164).
class cPixelFormatUnknown : public cPixelFormatBaseT<cIPixelFormatUnknown, kIidUnknownFormat> {
public:
    using Base = cPixelFormatBaseT<cIPixelFormatUnknown, kIidUnknownFormat>;
    static constexpr uint32_t kVTable = 0xd9d198;
    static constexpr uint32_t kSize = 0x20;
    static const void *OwnVTable();

    // Id 0, named "UNKNOWN" (what the image's start-up leaves in its static, which has no constructor).
    cPixelFormatUnknown();

    // slot 0, 0x15faa0: the base template's
    int32_t GetBitsPerPixel() const override { return 0; } // slots 6-8, 0x6c6b0 (shared)
    uint32_t GetBlockHeight() const override { return 0; }
    uint32_t GetBlockWidth() const override { return 0; }
    uint32_t GetRowBytes(uint32_t) const override { return 0; } // slot 9, 0x12e40 (shared): 0, ret 4
    bool Less(const cIPixelFormat *other, bool strict) const override; // slot 10, 0x15f210
    ~cPixelFormatUnknown() override = default;                  // slot 11, 0x15df50
};
static_assert(sizeof(cPixelFormatUnknown) == cPixelFormatUnknown::kSize, "Unknown: 0x20 bytes");

// 0x28 bytes. Packed YUV formats named by their FOURCC. Vtable 0xd9d45c (BaseT 0xd9d424).
class cPixelFormatYUV : public cPixelFormatBaseT<cIPixelFormatYUV, kIidYUV> {
public:
    using Base = cPixelFormatBaseT<cIPixelFormatYUV, kIidYUV>;
    static constexpr uint32_t kVTable = 0xd9d45c;
    static constexpr uint32_t kSize = 0x28;
    static const void *OwnVTable();

    // 0x15d230, ret 0x14. The four arguments are the FOURCC characters (low byte used), first character in the
    // lowest byte; the name is the four characters. 16 bits per pixel for YUY2 and UYVY, otherwise 1.
    cPixelFormatYUV(uint32_t formatId, uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3);

    // slot 0, 0x15fad0: the base template's
    int32_t GetBitsPerPixel() const override { return static_cast<int32_t>(mBitsPerPixel); } // slot 6, 0x15e550 (shared)
    uint32_t GetBlockHeight() const override { return 1; }   // slot 7, 0x15e510 (shared)
    uint32_t GetBlockWidth() const override { return 2; }    // slot 8, 0x15e570 (shared)
    uint32_t GetRowBytes(uint32_t width) const override;     // slot 9, 0x15e680: width rounded up to even * bits / 8, ret 4
    bool Less(const cIPixelFormat *other, bool strict) const override; // slot 10, 0x15f2d0
    uint32_t GetFourCC() const override { return mFourCC; }  // slot 11, 0x15e970 (shared)
    ~cPixelFormatYUV() override = default;                   // slot 12, 0x15e360

    uint32_t mBitsPerPixel; // +0x20
    uint32_t mFourCC;       // +0x24
};
static_assert(offsetof(cPixelFormatYUV, mFourCC) == 0x24, "YUV: FOURCC at +0x24");
static_assert(sizeof(cPixelFormatYUV) == cPixelFormatYUV::kSize, "YUV: 0x28 bytes");

// Our tables under C names (the OwnVTable()s; defined as aliases of the compiler's in PixelFormat.cpp).
extern "C" const OwnedVTable ts2_cPixelFormat_vftable;
extern "C" const OwnedVTable ts2_cPixelFormatABGRFloat_vftable;
extern "C" const OwnedVTable ts2_cPixelFormatARGB_vftable;
extern "C" const OwnedVTable ts2_cPixelFormatAlphaLuminance_vftable;
extern "C" const OwnedVTable ts2_cPixelFormatDXT_vftable;
extern "C" const OwnedVTable ts2_cPixelFormatDepthStencil_vftable;
extern "C" const OwnedVTable ts2_cPixelFormatUnknown_vftable;
extern "C" const OwnedVTable ts2_cPixelFormatYUV_vftable;

inline const void *cPixelFormat::OwnVTable() { return &ts2_cPixelFormat_vftable; }
inline const void *cPixelFormatABGRFloat::OwnVTable() { return &ts2_cPixelFormatABGRFloat_vftable; }
inline const void *cPixelFormatARGB::OwnVTable() { return &ts2_cPixelFormatARGB_vftable; }
inline const void *cPixelFormatAlphaLuminance::OwnVTable() { return &ts2_cPixelFormatAlphaLuminance_vftable; }
inline const void *cPixelFormatDXT::OwnVTable() { return &ts2_cPixelFormatDXT_vftable; }
inline const void *cPixelFormatDepthStencil::OwnVTable() { return &ts2_cPixelFormatDepthStencil_vftable; }
inline const void *cPixelFormatUnknown::OwnVTable() { return &ts2_cPixelFormatUnknown_vftable; }
inline const void *cPixelFormatYUV::OwnVTable() { return &ts2_cPixelFormatYUV_vftable; }

} // namespace nGZGraphic4
