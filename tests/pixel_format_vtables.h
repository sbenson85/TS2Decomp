#pragma once
// The one place the pixel format tests relate our vtables to the original's.
//
// Our objects carry the compiler's vtables of the real classes (gz/PixelFormat.h, OwnVTable(); the pairs are also
// registered in vt_pairs.cpp); the original's carry the image's. A comparison of an original object with ours
// therefore differs in exactly one word, the vtable pointer, and nowhere else. That word is normalised here, and
// only here: kVTableMap lists the 17 vtables (8 class, 8 cPixelFormatBaseT<>, the manager) with their original RVA,
// and VTablesCorrespond asserts that the pointer found in the original object is exactly the mapped original vtable
// of that class and the pointer found in ours is exactly our vtable of that class. Every other byte is compared as
// before.
//
// The cPixelFormatBaseT<> instantiations are abstract in our source (the concrete class supplies slots 6-9), so no
// compiler table exists for them: an object our destructor has run on is not asked to carry one (a destructor
// chain's intermediate vtable stores are not observable and the optimiser drops them). Entries marked baseT keep the
// original's pointer checked and expect no particular word in ours.
#include "difftest.h"
#include "gz/PixelFormat.h"
#include "gz/PixelFormatsManager.h"

#include <cstring>
#include <new>

namespace pftest {

enum class FormatClass { Base, ABGRFloat, ARGB, AlphaLuminance, DXT, DepthStencil, Unknown, YUV };

// Our compiler's table of a concrete class.
inline const void *ClassVTable(FormatClass cls)
{
    using namespace nGZGraphic4;
    switch (cls) {
    case FormatClass::Base: return cPixelFormat::OwnVTable();
    case FormatClass::ABGRFloat: return cPixelFormatABGRFloat::OwnVTable();
    case FormatClass::ARGB: return cPixelFormatARGB::OwnVTable();
    case FormatClass::AlphaLuminance: return cPixelFormatAlphaLuminance::OwnVTable();
    case FormatClass::DXT: return cPixelFormatDXT::OwnVTable();
    case FormatClass::DepthStencil: return cPixelFormatDepthStencil::OwnVTable();
    case FormatClass::Unknown: return cPixelFormatUnknown::OwnVTable();
    case FormatClass::YUV: return cPixelFormatYUV::OwnVTable();
    }
    return nullptr;
}

// The cPixelFormatBaseT<> instantiations of the colour/depth/YUV classes (their bodies are the image's; ours exist
// only as the hook adapters' targets).
using BaseABGRFloat = nGZGraphic4::cPixelFormatBaseT<nGZGraphic4::cIPixelFormatABGRFloat, nGZGraphic4::kIidABGRFloat>;
using BaseARGB = nGZGraphic4::cPixelFormatBaseT<nGZGraphic4::cIPixelFormatARGB, nGZGraphic4::kIidARGB>;
using BaseAlphaLuminance = nGZGraphic4::cPixelFormatBaseT<nGZGraphic4::cIPixelFormatAlphaLuminance, nGZGraphic4::kIidAlphaLuminance>;
using BaseDXT = nGZGraphic4::cPixelFormatBaseT<nGZGraphic4::cIPixelFormatDXT, nGZGraphic4::kIidDXT>;
using BaseDepthStencil = nGZGraphic4::cPixelFormatBaseT<nGZGraphic4::cIPixelFormatDepthStencil, nGZGraphic4::kIidDepthStencil>;
using BaseYUV = nGZGraphic4::cPixelFormatBaseT<nGZGraphic4::cIPixelFormatYUV, nGZGraphic4::kIidYUV>;

using BaseGeneric = nGZGraphic4::cPixelFormatBaseT<nGZGraphic4::cIPixelFormat, nGZGraphic4::kIidPixelFormat>;
using BaseUnknown = nGZGraphic4::cPixelFormatBaseT<nGZGraphic4::cIPixelFormatUnknown, nGZGraphic4::kIidUnknownFormat>;

template <class B> struct BaseTag { using Type = B; };

// Calls f(BaseTag<B>{}) with the cPixelFormatBaseT<> instantiation of `cls`.
template <class F> decltype(auto) WithBaseT(FormatClass cls, F &&f)
{
    switch (cls) {
    case FormatClass::Base: return f(BaseTag<BaseGeneric>{});
    case FormatClass::ABGRFloat: return f(BaseTag<BaseABGRFloat>{});
    case FormatClass::ARGB: return f(BaseTag<BaseARGB>{});
    case FormatClass::AlphaLuminance: return f(BaseTag<BaseAlphaLuminance>{});
    case FormatClass::DXT: return f(BaseTag<BaseDXT>{});
    case FormatClass::DepthStencil: return f(BaseTag<BaseDepthStencil>{});
    case FormatClass::Unknown: return f(BaseTag<BaseUnknown>{});
    case FormatClass::YUV: break;
    }
    return f(BaseTag<BaseYUV>{});
}

// Placement construction of a format in raw memory (what the original's Construct did to `this`).
template <class C, class... Args> C *ConstructAt(void *memory, Args... args) { return ::new (memory) C(args...); }

struct VTableMapEntry {
    const char *name;
    int cls;           // FormatClass, or -1 for the manager
    bool baseT;        // the cPixelFormatBaseT<> instantiation of the class
    uint32_t originalRva; // 1.18.0.187
    int slots;
};

inline constexpr VTableMapEntry kVTableMap[] = {
    {"cPixelFormat", int(FormatClass::Base), false, 0xd9d130, 12},
    {"cPixelFormatABGRFloat", int(FormatClass::ABGRFloat), false, 0xd9d344, 17},
    {"cPixelFormatARGB", int(FormatClass::ARGB), false, 0xd9d21c, 19},
    {"cPixelFormatAlphaLuminance", int(FormatClass::AlphaLuminance), false, 0xd9d2b4, 17},
    {"cPixelFormatDXT", int(FormatClass::DXT), false, 0xd9d3d8, 18},
    {"cPixelFormatDepthStencil", int(FormatClass::DepthStencil), false, 0xd9d4d4, 15},
    {"cPixelFormatUnknown", int(FormatClass::Unknown), false, 0xd9d198, 12},
    {"cPixelFormatYUV", int(FormatClass::YUV), false, 0xd9d45c, 13},
    {"BaseT<cIPixelFormat>", int(FormatClass::Base), true, 0xd9d0fc, 12},
    {"BaseT<ABGRFloat>", int(FormatClass::ABGRFloat), true, 0xd9d2fc, 17},
    {"BaseT<ARGB>", int(FormatClass::ARGB), true, 0xd9d1cc, 19},
    {"BaseT<AlphaLuminance>", int(FormatClass::AlphaLuminance), true, 0xd9d26c, 17},
    {"BaseT<DXT>", int(FormatClass::DXT), true, 0xd9d38c, 18},
    {"BaseT<DepthStencil>", int(FormatClass::DepthStencil), true, 0xd9d494, 15},
    {"BaseT<Unknown>", int(FormatClass::Unknown), true, 0xd9d164, 12},
    {"BaseT<YUV>", int(FormatClass::YUV), true, 0xd9d424, 13},
    {"cPixelFormatsManagerDX", -1, false, 0xd9d0c4, 13},
};
inline constexpr int kVTableMapSize = int(sizeof(kVTableMap) / sizeof(kVTableMap[0]));

// Our vtable of an entry; null for a cPixelFormatBaseT<> entry (none is emitted).
inline const void *OursOf(const VTableMapEntry &e)
{
    if (e.cls < 0) return nGZGraphic4::cPixelFormatsManagerDX::OwnVTable();
    return e.baseT ? nullptr : ClassVTable(FormatClass(e.cls));
}

inline const VTableMapEntry &EntryFor(FormatClass cls, bool baseT)
{
    for (const VTableMapEntry &e : kVTableMap) {
        if (e.cls == int(cls) && e.baseT == baseT) return e;
    }
    return kVTableMap[0];
}

inline const VTableMapEntry &ManagerEntry() { return kVTableMap[kVTableMapSize - 1]; }

// The original vtable address that corresponds to one of ours, or null when `ours` is none of the 9 emitted.
inline const void *OriginalFor(const difftest::Context &ctx, const void *ours)
{
    for (const VTableMapEntry &e : kVTableMap) {
        if (OursOf(e) && OursOf(e) == ours) return ctx.image.At(e.originalRva);
    }
    return nullptr;
}

// The pointer found in the original object must be exactly the mapped original vtable of the entry, and
// the pointer found in ours exactly our vtable of the entry (a baseT entry: only the original's is checked).
inline bool VTablesCorrespond(const difftest::Context &ctx, const VTableMapEntry &e, const void *origFound, const void *oursFound)
{
    if (origFound != ctx.image.At(e.originalRva)) return false;
    if (e.baseT) return true;
    return oursFound == OursOf(e) && OriginalFor(ctx, oursFound) == origFound;
}

inline bool VTablesCorrespond(const difftest::Context &ctx, FormatClass cls, bool baseT, const void *origFound, const void *oursFound)
{
    return VTablesCorrespond(ctx, EntryFor(cls, baseT), origFound, oursFound);
}

// Our manager built in raw memory and destroyed again (what the image's 0x15d4b0 and 0x15db70 do to `this`).
inline nGZGraphic4::cPixelFormatsManagerDX *ConstructManagerAt(void *memory)
{
    return ::new (memory) nGZGraphic4::cPixelFormatsManagerDX();
}
inline void DestroyManagerAt(void *memory)
{
    using nGZGraphic4::cPixelFormatsManagerDX;
    static_cast<cPixelFormatsManagerDX *>(memory)->cPixelFormatsManagerDX::~cPixelFormatsManagerDX();
}

// The vtable word of an object.
inline const void *VTableOf(const void *object)
{
    const void *v;
    std::memcpy(&v, object, sizeof(v));
    return v;
}

} // namespace pftest
