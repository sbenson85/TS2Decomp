#include "hook/hooks.h"
#include "gz/PixelFormatsManager.h"
#include "gz/PixelFormatStore.h"
#include "hook/tables/PixelFormatsManagerAdapters.h"

using namespace nGZGraphic4;

namespace {

using A = cPixelFormatsManagerDXAdapters;

template <class F> void *Addr(F fn) { return reinterpret_cast<void *>(fn); }

// In-game the 56 static formats live in the image's own storage (the image's static initialisers call
// our hooked constructors on them), so the manager takes its table, unknown format and CreateIterator
// from the image store (gz/PixelFormatStore.h). The default store (our own objects) is for the
// standalone check and the tests. This one line is the whole choice.
const bool kUseImageStore = (SetPixelFormatStoreProvider(&ImageStore), true);

// Slots 1/2 (0x15e510) are shared_vf (folded with unrelated classes) and slot 3 (0x15e860) is
// cPixelFormatIteratorAdapters::CreateRange (src/hook/tables/cPixelFormatIterator.cpp).
const HookSpec kHooks[] = {
    // The getter (lane RB): the switch, the manager is ours.
    {"cPixelFormatsManagerDX_Instance", 0x15eb10, 32, 0x875822a3, Addr(&cPixelFormatsManagerDX::Instance)},
    {"cPixelFormatsManagerDX_Construct", 0x15d4b0, 32, 0xc71ed9f2, Addr(&A::Construct)},
    {"cPixelFormatsManagerDX_Destruct", 0x15db70, 32, 0x12c5cc5b, Addr(&A::Destruct)},
    {"cPixelFormatsManagerDX_QueryInterface", 0x15fc70, 32, 0xfd4f9cb6, Addr(&A::QueryInterface)},
    {"cPixelFormatsManagerDX_GetFormat", 0x15e980, 32, 0xbcdd6eca, Addr(&A::GetFormat)},
    {"cPixelFormatsManagerDX_GetUnknownFormat", 0x15f800, 6, 0x06a02e54, Addr(&A::GetUnknownFormat)},
    {"cPixelFormatsManagerDX_GetARGB", 0x15f480, 32, 0xdb9398eb, Addr(&A::GetARGB)},
    {"cPixelFormatsManagerDX_GetAlphaLuminance", 0x15f560, 32, 0x70cc203f, Addr(&A::GetAlphaLuminance)},
    {"cPixelFormatsManagerDX_GetABGRFloat", 0x15f3a0, 32, 0xa7b84263, Addr(&A::GetABGRFloat)},
    {"cPixelFormatsManagerDX_DeletingDestructor", 0x15e3d0, 32, 0xc311baa3, Addr(&A::DeletingDestructor)},
    {"cPixelFormatsManagerDX_GetYUV", 0x15f810, 32, 0x9ff44b96, Addr(&A::GetYUV)},
    {"cPixelFormatsManagerDX_GetDXT", 0x15f640, 32, 0xeb1da7f3, Addr(&A::GetDXT)},
    {"cPixelFormatsManagerDX_GetDepthStencil", 0x15f720, 32, 0xf57d8a64, Addr(&A::GetDepthStencil)},
    {"cPixelFormatsManagerDX_EqualRange", 0x15b4a0, 32, 0x900b70dd, Addr(&cPixelFormatsManagerDX::EqualRange)},
};
REGISTER_HOOKS(kHooks);

} // namespace
