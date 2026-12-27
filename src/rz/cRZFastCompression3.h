#pragma once
#include "game/owned.h"
#include "gz/cIGZCompressor.h"
#include "gz/cIGZString.h"

#include <cstdint>
#include <new>

// cIGZCompressor implementation using RefPack (src/rz/RefPack.h). Compressed buffers carry a 4-byte
// little-endian prefix holding their total length, followed by the RefPack stream.
// Original vtable: RVA 0xe61b48 (1.18.0.187). Twelve bytes: the vtable word, the reference count and the quick flag.
//
// A real class: our objects carry our compiler's table (OwnVTable(); a vtable pair with 0xe61b48, tests/vt_pairs.cpp;
// tools/matchcheck.py ties the two by the RTTI name). The game's slot RVAs and its destructors are hooked through
// cRZFastCompression3Adapters (src/hook/tables/RefPack.cpp), which run these members qualified on compressors built
// with either table.
class cRZFastCompression3 : public cIGZCompressor {
public:
    static constexpr uint32_t kVTable = 0xe61b48; // the game's
    static const void *OwnVTable();               // ours: the word our constructor stores
    static constexpr uint32_t kGZIID_cIGZUnknown = 0x00000001;
    static constexpr uint32_t kGZIID_cIGZCompressor = 0x8359908e;

    // 0x9cc0c2 (17 bytes): the table, a count of 0 and the quick flag clear. The game's callers build compressors on
    // the stack and destroy them there.
    cRZFastCompression3() : mRefCount(0), mFlag(false) {}
    // The game's constructor RVA is hooked to this (thiscall, `this` returned): placement new on the game's storage,
    // as its factory (0x9b31c0) and its stack builders run it.
    cRZFastCompression3 *Construct() { return ::new (this) cRZFastCompression3(); }
    static cIGZCompressor *__cdecl Create(); // 0x9b31c0: a new one, not counted (the COM director's class 0x035990a3)
    // Slot 9 is the deleting destructor (0x9cc0da); the destructor (0x9cc0d3) only restores the table.
    virtual ~cRZFastCompression3() {}
    cRZFastCompression3(const cRZFastCompression3 &) = delete;
    cRZFastCompression3 &operator=(const cRZFastCompression3 &) = delete;

    bool QueryInterface(uint32_t riid, void **ppvObj) override;                 // slot 0, 0x9cc2d1
    uint32_t AddRef() override;                                                 // slot 1, 0x148fb0 (folded; not hooked)
    uint32_t Release() override;                                                // slot 2, 0x9cc309
    bool CompressData(const void *src, uint32_t srcLength, void *dst, uint32_t *dstLength) override; // slot 3, 0x9cc0f9
    bool DecompressData(const void *src, uint32_t srcLength, void *dst, uint32_t dstCapacity,
                        uint32_t *dstLength) override;                          // slot 4, 0x9cc174
    uint32_t GetMaxLengthRequiredForCompressedData(uint32_t length) override;   // slot 5, 0x9cc2bd
    uint32_t GetLengthOfCompressedData(const void *src) override;               // slot 6, 0x9cc229
    uint32_t GetLengthOfDecompressedData(const void *src) override;             // slot 7, 0x9cc26f
    void GetCompressionVersionString(cIGZString &out) override;                 // slot 8, 0x9cc1ed
    bool HasValidHeader(const void *src, uint32_t size);                        // 0x9cc320 (thiscall, ret 8)

    uint32_t mRefCount; // +4
    bool mFlag;         // +8, passed to the compressor
};

static_assert(sizeof(cRZFastCompression3) == 12, "cRZFastCompression3 layout");

// The game's RVAs for the virtual members and the destructors (src/hook/tables/RefPack.cpp): `this` in ecx, each
// running the member qualified, never through the object's vtable.
struct cRZFastCompression3Adapters {
    using Self = cRZFastCompression3;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall CompressData(Self *self, void *, const void *src, uint32_t srcLength, void *dst,
                                        uint32_t *dstLength);
    static bool __fastcall DecompressData(Self *self, void *, const void *src, uint32_t srcLength, void *dst,
                                          uint32_t dstCapacity, uint32_t *dstLength);
    static uint32_t __fastcall GetMaxLengthRequiredForCompressedData(Self *self, void *, uint32_t length);
    static uint32_t __fastcall GetLengthOfCompressedData(Self *self, void *, const void *src);
    static uint32_t __fastcall GetLengthOfDecompressedData(Self *self, void *, const void *src);
    static void __fastcall GetCompressionVersionString(Self *self, void *, cIGZString &out);
    static void __fastcall Destructor(Self *self);                                  // 0x9cc0d3
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags); // 0x9cc0da (ret 4)
};

extern "C" const OwnedVTable ts2_cRZFastCompression3_vftable;
inline const void *cRZFastCompression3::OwnVTable() { return &ts2_cRZFastCompression3_vftable; }
