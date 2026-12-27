#pragma once
#include "gz/cIGZSerializable.h"

#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <vector>

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

namespace nTSWorld {
// nTSWorld::cWorldTerrain::tVertPaintInfo: a terrain vertex's paint, three layer bytes (0xff: unused) and a flag. The
// default (Resize's fill, 0x801020 / 0x800c20) is {ff, ff, ff, 1}. Lane VP.
struct tVertPaintInfo {
    uint8_t mPaint[3] = {0xff, 0xff, 0xff};
    uint8_t mFlag = 1;
};
static_assert(sizeof(tVertPaintInfo) == 4);

// The version of the terrain record being read: cWorldTerrain::Read stores it before it reads the paint (the original's
// global 0x10df504).
inline uint32_t gTerrainReadVersion = 0;

// nTSWorld::c2DArray<T> (cIGZSerializable only; 0x1c bytes; refcounted, built with new 0x1c and assigned with
// AddRef/Release). Record: u32 clsid 0x6b943b43, u32 version 1, GZStr "c2DArray", s32 width, s32 height,
// then the elements in storage order (f32 or u8). The count written and read is the vector's size, not
// width * height. Shared with nTSWorld::cWorldTerrain (lot terrain) and embedded by value in the terrain-type
// table nodes (+0x6c). Lane DF: persistence and Resize; lane DD found the layout.
//
// A real class (docs/standalone-shape.md), as c3DArray: the arrays we build carry our vtable; the game still has arrays
// with its own (0xdcc260 float, 0xdcc124 u8, 0xe0464c paint), so the slot bodies are hooked through c2DArrayAdapters.
// Slots 0-2 are bodies folded across unrelated classes (QueryInterface 0x178b20: riid 1 only; AddRef 0x148fb0; Release
// 0x4b1d00: deletes through slot 6 at zero): ours only in our vtable. Slot 5 (0x4af570) is shared by the three copies.
template <class T> struct c2DArray : cIGZSerializable {
    static constexpr uint32_t kClassId = 0x6b943b43;
    static constexpr uint32_t kVersion = 1;
    static constexpr uint32_t kFloatVTable = 0xdcc260;
    static constexpr uint32_t kByteVTable = 0xdcc124;
    static constexpr uint32_t kPaintVTable = 0xe0464c;
    static constexpr uint32_t kVTable = std::is_same_v<T, float> ? kFloatVTable
        : std::is_same_v<T, tVertPaintInfo>                     ? kPaintVTable
                                                                : kByteVTable; // the game's vtable of this copy

    uint32_t mRefCount = 0; // +0x04
    uint32_t mWidth = 0;    // +0x08 (vertices: terrain width + 1)
    uint32_t mHeight = 0;   // +0x0c
    std::vector<T> mData;   // +0x10 row-major, mData[mWidth * y + x]

    c2DArray() = default;

    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;
    bool Write(ifaces::cIGZOStream *stream) override; // slot 3: float 0x4b2e90, u8 0x4b2d80, paint 0x804d40
    bool Read(ifaces::cIGZIStream *stream) override;  // slot 4: float 0x4b0870, u8 0x4b0770, paint 0x803340
    uint32_t GetGZCLSID() override;                   // slot 5: 0x4af570
    virtual ~c2DArray() = default; // slot 6 (deleting): float 0x4ad220, u8 0x4ad200, paint 0x801730; body 0x801440

    void Resize(uint32_t width, uint32_t height); // float 0x4b1db0, u8 0x4b1d20, paint 0x8040b0 (ret 8)
};
static_assert(sizeof(c2DArray<float>) == 0x1c, "new 0x1c at 0x4b0b37");
static_assert(sizeof(c2DArray<uint8_t>) == 0x1c);
static_assert(offsetof(c2DArray<float>, mData) == 0x10);
static_assert(sizeof(c2DArray<tVertPaintInfo>) == 0x1c);

// The hooks' entry points (docs/standalone-shape.md step 6): `this` is an array with the game's vtable or ours; each calls
// our member without virtual dispatch.
template <class T> struct c2DArrayAdapters {
    using Self = c2DArray<T>;
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream);
    static uint32_t __fastcall GetGZCLSID(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static void __fastcall Destruct(Self *self, void *);
};

// The paint array's record (Write 0x804d40 / Read 0x803340): u32 clsid, u32 version 1, GZStr "c2DArray", s32 width,
// s32 height, then per element a u8 count n (the leading paint bytes before the first 0xff, at most 3) and n u8 bytes.
// Read takes each byte as a u16 when the terrain record being read (gTerrainReadVersion) is
// older than version 4.
template <> bool c2DArray<tVertPaintInfo>::Write(ifaces::cIGZOStream *stream);
template <> bool c2DArray<tVertPaintInfo>::Read(ifaces::cIGZIStream *stream);
} // namespace nTSWorld
