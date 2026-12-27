#pragma once
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <vector>

#include "game/owned.h"
#include "gz/PixelFormat.h"
#include "gz/PixelFormatStore.h"
#include "gz/cIPixelFormatsManager.h"

// nGZGraphic4::cPixelFormatsManagerDX (cIPixelFormatsManager, original vtable 0xd9d0c4, 13 slots, 0x30
// bytes): the registry of the 56 static pixel formats. The constructor reads the format pointers from
// the current store (gz/PixelFormatStore.h: the original's table at RVA 0xd9cf78 holds the same 56
// pointers, in the same order, each a static object), indexes them by format id in an
// unordered_map and keeps them sorted (by Less, non-strict) in a vector, which the lookups
// binary-search with a temporary format built from the wanted parameters. RVAs are 1.18.0.187.
//
// Layout: +0 vtable; +4 std::unordered_map<format id, format> (0x20 bytes); +0x24 std::vector of the
// formats, sorted (first/last/end, 0x0c bytes).
//
// Our objects carry our compiler's table (OwnVTable(); paired with the original's in tests/vt_pairs.cpp). The
// image's entry points are hooked to the forwarders in src/hook/tables/PixelFormatsManagerAdapters.h.
namespace nGZGraphic4 {

class cPixelFormatsManagerDX : public cIPixelFormatsManager {
public:
    static constexpr uint32_t kVTable = 0xd9d0c4;
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kFormatCount = nGZGraphic4::kFormatCount;

    // A half-open range of the sorted vector, as std::equal_range returns it.
    struct Range {
        cIPixelFormat *const *first;
        cIPixelFormat *const *last;
    };

    // 0x15eb10 (cdecl; lane RB): the one manager, a function-local static built on the first call and destroyed at
    // exit. Hooked: the switch (the image's static 0x10ca018 and its guard 0x10ca048 are no longer used).
    static cPixelFormatsManagerDX *Instance();

    cPixelFormatsManagerDX();                   // 0x15d4b0: the formats of the current store, indexed and sorted
    ~cPixelFormatsManagerDX() override;         // 0x15db70; slot 12, the deleting version, is 0x15e3d0
    cPixelFormatsManagerDX(const cPixelFormatsManagerDX &) = delete;
    cPixelFormatsManagerDX &operator=(const cPixelFormatsManagerDX &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x15fc70: 1 and 0xdac38a6f
    uint32_t AddRef() override { return 1; }                 // slot 1, 0x15e510 (shared): the manager is a static
    uint32_t Release() override { return 1; }                // slot 2, 0x15e510 (shared)
    // Slot 3, 0x15e860, ret 8: runs the store's createIterator (in game the image's 0x15e860, itself hooked to
    // cPixelFormatIteratorAdapters::CreateRange), a store without one (the standalone store) gets ours directly.
    void *CreateIterator(void *out, uint32_t filter) override;
    cIPixelFormat *GetFormat(uint32_t formatId) override; // slot 4, 0x15e980, ret 4: never null
    cIPixelFormat *GetUnknownFormat() override;           // slot 5, 0x15f800
    // Slots 6-11: a temporary format is built from the parameters and binary-searched; the match is asked for the
    // class's interface and released again.
    cIPixelFormat *GetARGB(uint32_t totalBits, uint32_t alphaBits, uint32_t redBits, uint32_t greenBits,
                           uint32_t blueBits) override;                                                    // slot 6, 0x15f480
    cIPixelFormat *GetAlphaLuminance(uint32_t totalBits, uint32_t alphaBits, uint32_t luminanceBits) override; // slot 7, 0x15f560
    cIPixelFormat *GetABGRFloat(uint32_t alphaBits, uint32_t blueBits, uint32_t greenBits,
                                uint32_t redBits) override;                                                // slot 8, 0x15f3a0
    cIPixelFormat *GetYUV(const uint8_t *fourcc) override;                                                 // slot 9, 0x15f810
    cIPixelFormat *GetDXT(uint32_t version) override;                                                      // slot 10, 0x15f640
    cIPixelFormat *GetDepthStencil(uint32_t totalBits, uint32_t depthBits, uint32_t stencilBits,
                                   uint32_t floatDepth) override;                                          // slot 11, 0x15f720

    // 0x15b030 (cdecl): std::sort of formats by a->Less(b, false) (class id, then format id: a total order).
    // 0x15b4a0 (cdecl): std::equal_range of *key in [first, last) by a->Less(b, true) (the strict ordering by contents).
    // `unused` is a stack slot the caller fills with junk.
    static Range *EqualRange(Range *result, cIPixelFormat *const *first, cIPixelFormat *const *last,
                             cIPixelFormat *const *key, uint32_t unused);

    static const void *OwnVTable();

    std::unordered_map<uint32_t, cIPixelFormat *> mById; // +0x04
    std::vector<cIPixelFormat *> mSorted;                // +0x24

private:
    template <typename Format, uint32_t Iid, typename... Args> cIPixelFormat *Lookup(Args... args) const;
};

static_assert(offsetof(cPixelFormatsManagerDX, mById) == 4, "manager: map at +4");
static_assert(offsetof(cPixelFormatsManagerDX, mSorted) == 0x24, "manager: vector at +0x24");
static_assert(sizeof(cPixelFormatsManagerDX) == cPixelFormatsManagerDX::kSize, "manager: 0x30 bytes");

// Our table under a C name (defined as an alias of the compiler's in PixelFormatsManager.cpp).
extern "C" const OwnedVTable ts2_cPixelFormatsManagerDX_vftable;
inline const void *cPixelFormatsManagerDX::OwnVTable() { return &ts2_cPixelFormatsManagerDX_vftable; }

} // namespace nGZGraphic4
