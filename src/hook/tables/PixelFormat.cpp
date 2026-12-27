#include "hook/hooks.h"
#include "gz/PixelFormat.h"
#include "hook/tables/PixelFormatAdapters.h"

using namespace nGZGraphic4;

namespace {

using A = PixelFormatAdapters;

// The cPixelFormatBaseT<> instantiations the image has code for (their bodies are the base template's).
using BaseABGRFloat = cPixelFormatBaseT<cIPixelFormatABGRFloat, kIidABGRFloat>;
using BaseARGB = cPixelFormatBaseT<cIPixelFormatARGB, kIidARGB>;
using BaseAlphaLuminance = cPixelFormatBaseT<cIPixelFormatAlphaLuminance, kIidAlphaLuminance>;
using BaseDXT = cPixelFormatBaseT<cIPixelFormatDXT, kIidDXT>;
using BaseDepthStencil = cPixelFormatBaseT<cIPixelFormatDepthStencil, kIidDepthStencil>;
using BaseYUV = cPixelFormatBaseT<cIPixelFormatYUV, kIidYUV>;

template <class F> void *Addr(F fn) { return reinterpret_cast<void *>(fn); }

// Shared slots (shared_vf_*: 0x15e510, 0x147a30, 0x15e820, 0x147140, 0x15eba0, 0x15e550, 0x15e970,
// 0x15f390, 0x147770, 0x1457d0, 0x15e850, 0x15e640, 0x15e570, 0x155a00, 0x1559c0, 0x6c6b0, 0x12e40) are
// folded with unrelated classes and are not hooked; they are verified in tests/pixel_format.cpp.
const HookSpec kHooks[] = {
    // Constructors
    {"cPixelFormat_Construct", 0x15b840, 32, 0x29cf10b7, Addr(&A::Construct<cPixelFormat, uint32_t>)},
    {"cPixelFormatABGRFloat_Construct", 0x15ba30, 32, 0x2a59f2a1, Addr(&A::Construct<cPixelFormatABGRFloat, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t>)},
    {"cPixelFormatARGB_Construct", 0x15bf40, 32, 0x1ce2a5dc, Addr(&A::Construct<cPixelFormatARGB, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t>)},
    {"cPixelFormatAlphaLuminance_Construct", 0x15c5b0, 32, 0xc1f2dd6a, Addr(&A::Construct<cPixelFormatAlphaLuminance, uint32_t, uint32_t, uint32_t, uint32_t>)},
    {"cPixelFormatDXT_Construct", 0x15c9c0, 32, 0x206f52b8, Addr(&A::Construct<cPixelFormatDXT, uint32_t, uint32_t>)},
    {"cPixelFormatDepthStencil_Construct", 0x15cc10, 32, 0xb96935d2, Addr(&A::Construct<cPixelFormatDepthStencil, uint32_t, uint32_t, uint32_t, uint32_t, uint8_t>)},
    {"cPixelFormatYUV_Construct", 0x15d230, 32, 0x0d982ef3, Addr(&A::Construct<cPixelFormatYUV, uint32_t, uint32_t, uint32_t, uint32_t, uint32_t>)},

    // QueryInterface (slot 0): the base, the cPixelFormatBaseT<> versions, and the derived classes
    {"cPixelFormat_QueryInterface", 0x15f980, 32, 0xce11fc98, Addr(&A::QueryInterface<cPixelFormat>)},
    {"cPixelFormatBaseT_ABGRFloat_QueryInterface", 0x15f9b0, 32, 0x98c4e4d4, Addr(&A::QueryInterface<BaseABGRFloat>)},
    {"cPixelFormatBaseT_ARGB_QueryInterface", 0x15f9e0, 32, 0x9d711de1, Addr(&A::QueryInterface<BaseARGB>)},
    {"cPixelFormatBaseT_AlphaLuminance_QueryInterface", 0x15fa10, 32, 0x5929d502, Addr(&A::QueryInterface<BaseAlphaLuminance>)},
    {"cPixelFormatBaseT_DXT_QueryInterface", 0x15fa40, 32, 0x293320ee, Addr(&A::QueryInterface<BaseDXT>)},
    {"cPixelFormatDepthStencil_QueryInterface", 0x15fa70, 32, 0x9471e389, Addr(&A::QueryInterface<cPixelFormatDepthStencil>)},
    {"cPixelFormatUnknown_QueryInterface", 0x15faa0, 32, 0x448e3e9e, Addr(&A::QueryInterface<cPixelFormatUnknown>)},
    {"cPixelFormatYUV_QueryInterface", 0x15fad0, 32, 0xcbe5a917, Addr(&A::QueryInterface<cPixelFormatYUV>)},
    {"cPixelFormatABGRFloat_QueryInterface", 0x15fb00, 32, 0xfd59796c, Addr(&A::QueryInterface<cPixelFormatABGRFloat>)},
    {"cPixelFormatARGB_QueryInterface", 0x15fb50, 32, 0xfd59796c, Addr(&A::QueryInterface<cPixelFormatARGB>)},
    {"cPixelFormatAlphaLuminance_QueryInterface", 0x15fba0, 32, 0xfd59796c, Addr(&A::QueryInterface<cPixelFormatAlphaLuminance>)},
    {"cPixelFormatDXT_QueryInterface", 0x15fbf0, 32, 0xfd59796c, Addr(&A::QueryInterface<cPixelFormatDXT>)},

    // GetClassId (slot 5)
    {"cPixelFormat_GetClassId", 0x15fd30, 6, 0x43c6d4b7, Addr(&A::GetClassId<cPixelFormat>)},
    {"cPixelFormatABGRFloat_GetClassId", 0x15fd40, 6, 0xe90b8058, Addr(&A::GetClassId<cPixelFormatABGRFloat>)},
    {"cPixelFormatARGB_GetClassId", 0x15fd50, 6, 0x21461e29, Addr(&A::GetClassId<cPixelFormatARGB>)},
    {"cPixelFormatAlphaLuminance_GetClassId", 0x15fd60, 6, 0xd1fbd8b5, Addr(&A::GetClassId<cPixelFormatAlphaLuminance>)},
    {"cPixelFormatDXT_GetClassId", 0x15fd70, 6, 0x3e39dc2e, Addr(&A::GetClassId<cPixelFormatDXT>)},
    {"cPixelFormatDepthStencil_GetClassId", 0x15fd80, 6, 0x995d3a73, Addr(&A::GetClassId<cPixelFormatDepthStencil>)},
    {"cPixelFormatUnknown_GetClassId", 0x15fd90, 6, 0x4265202a, Addr(&A::GetClassId<cPixelFormatUnknown>)},
    {"cPixelFormatYUV_GetClassId", 0x15fda0, 6, 0xa31689f8, Addr(&A::GetClassId<cPixelFormatYUV>)},

    // Deleting destructors: the cPixelFormatBaseT<> versions (0x20 bytes), then the derived classes. Lane GT: the ABGRFloat,
    // ARGB, AlphaLuminance, DepthStencil and YUV deleting destructors and Less, and ARGB's PackColor / UnpackColor, are in effect
    // through their callers (only the game's vtable reaches them, and no format carries it while that format's constructor
    // hook is in; the host traps them under it). Our classes' own destructors sit in our vtables.
    {"cPixelFormat_DeletingDestructor", 0x15dcb0, 32, 0x5266f76f, Addr(&A::DeletingDestructor<cPixelFormat>)},
    {"cPixelFormatBaseT_ABGRFloat_DeletingDestructor", 0x15dd20, 32, 0x472cbc00, Addr(&A::DeletingDestructor<BaseABGRFloat>)},
    {"cPixelFormatBaseT_ARGB_DeletingDestructor", 0x15dd90, 32, 0x57e6ac07, Addr(&A::DeletingDestructor<BaseARGB>)},
    {"cPixelFormatBaseT_AlphaLuminance_DeletingDestructor", 0x15de00, 32, 0x876e473e, Addr(&A::DeletingDestructor<BaseAlphaLuminance>)},
    {"cPixelFormatBaseT_DXT_DeletingDestructor", 0x15de70, 32, 0xe00f4c7d, Addr(&A::DeletingDestructor<BaseDXT>)},
    {"cPixelFormatBaseT_DepthStencil_DeletingDestructor", 0x15dee0, 32, 0xa43a4a84, Addr(&A::DeletingDestructor<BaseDepthStencil>)},
    {"cPixelFormatUnknown_DeletingDestructor", 0x15df50, 32, 0xb7bb7c4c, Addr(&A::DeletingDestructor<cPixelFormatUnknown>)},
    {"cPixelFormatBaseT_YUV_DeletingDestructor", 0x15dfc0, 32, 0xd891e710, Addr(&A::DeletingDestructor<BaseYUV>)},
    {"cPixelFormatDXT_DeletingDestructor", 0x15e1b0, 32, 0xe00f4c7d, Addr(&A::DeletingDestructor<cPixelFormatDXT>)},

    // Less (slot 10)
    {"cPixelFormatDXT_Less", 0x15f000, 32, 0x75324704, Addr(&A::Less<cPixelFormatDXT>)},
    {"cPixelFormatUnknown_Less", 0x15f210, 32, 0x2b3346df, Addr(&A::Less<cPixelFormatUnknown>)},

    // ARGB pack / unpack, and the per-class sizes
    {"cPixelFormatABGRFloat_GetBitsPerPixel", 0x15e540, 13, 0x52735a3c, Addr(&A::GetBitsPerPixel<cPixelFormatABGRFloat>)},
    {"cPixelFormatABGRFloat_GetRowBytes", 0x15e620, 19, 0xf6b46269, Addr(&A::GetRowBytes<cPixelFormatABGRFloat>)},
    {"cPixelFormatDXT_GetRowBytes", 0x15e660, 19, 0x2e07ce8e, Addr(&A::GetRowBytes<cPixelFormatDXT>)},
    {"cPixelFormatYUV_GetRowBytes", 0x15e680, 18, 0x5adc3f3e, Addr(&A::GetRowBytes<cPixelFormatYUV>)},
    {"cPixelFormatDXT_GetBlockBytes", 0x15e560, 6, 0xcbc56162, Addr(&A::GetBlockBytes<cPixelFormatDXT>)},
    {"cPixelFormatABGRFloat_GetChannelBitsOr", 0x15f900, 13, 0xb7ff7c40, Addr(&A::GetChannelBitsOr<cPixelFormatABGRFloat>)},
    {"cPixelFormatARGB_GetUnusedBits", 0x15fdb0, 16, 0x5e8ee4f0, Addr(&A::GetUnusedBits<cPixelFormatARGB>)},
};
REGISTER_HOOKS(kHooks);

} // namespace
