#include "rz/cRZFastCompression3.h"

#include "rz/RefPack.h"
#include "rz/cRZString.h"

#include <windows.h>

#include <new>

// Our vtable under a C name (cRZFastCompression3::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cRZFastCompression3_vftable=??_7cRZFastCompression3@@6B@")

namespace {

// The original wraps these in catch(...) and returns false/0 if anything goes wrong. This module was
// built with /EHa (tools/ehinfo.py: FuncInfo flags 0), where that also catches access violations
// from malformed data, so SEH is used here.
bool Decompress(const uint8_t *src, uint32_t *consumed, uint8_t *dst, int32_t capacity, int32_t &result)
{
    __try {
        result = RefPack::Decompress(src, consumed, dst, capacity);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool Compress(const uint8_t *src, int32_t length, uint8_t *dst, const int32_t *flags, int32_t &result)
{
    __try {
        result = RefPack::Compress(src, length, dst, flags);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadDecompressedSize(const uint8_t *src, uint32_t &result)
{
    __try {
        result = RefPack::GetDecompressedSize(src);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool ReadPrefix(const void *src, uint32_t &result)
{
    __try {
        result = *static_cast<const uint32_t *>(src);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

} // namespace

cIGZCompressor *__cdecl cRZFastCompression3::Create() { return new cRZFastCompression3; }

bool cRZFastCompression3::QueryInterface(uint32_t riid, void **ppvObj)
{
    if (riid != kGZIID_cIGZUnknown && riid != kGZIID_cIGZCompressor) return false;
    *ppvObj = this;
    AddRef();
    return true;
}

// Slot 1 (0x148fb0, folded with about 600 unrelated classes): a plain, unlocked increment.
uint32_t cRZFastCompression3::AddRef()
{
    return ++mRefCount;
}

uint32_t cRZFastCompression3::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

bool cRZFastCompression3::CompressData(const void *src, uint32_t srcLength, void *dst, uint32_t *dstLength)
{
    int32_t quick = mFlag ? 1 : 0;
    int32_t result = 0;
    if (Compress(static_cast<const uint8_t *>(src), static_cast<int32_t>(srcLength), static_cast<uint8_t *>(dst) + 4, &quick, result)) {
        // Total size including the 4-byte length prefix, which is also written to the front of dst.
        *dstLength = static_cast<uint32_t>(result) + 4;
        *static_cast<uint32_t *>(dst) = *dstLength;
    } else {
        *dstLength = 0;
    }
    return *dstLength != 0;
}

bool cRZFastCompression3::DecompressData(const void *src, uint32_t srcLength, void *dst, uint32_t dstCapacity,
                                         uint32_t *dstLength)
{
    int32_t result = 0;
    // The original passes &srcLength as the "consumed" output, overwriting its own argument.
    if (!Decompress(static_cast<const uint8_t *>(src) + 4, &srcLength, static_cast<uint8_t *>(dst),
                    static_cast<int32_t>(dstCapacity), result))
        return false;
    if (result < 0) return false;
    *dstLength = static_cast<uint32_t>(result);
    if (result != 0) return true;
    // Empty output: fine only if the header says the data really is empty (a virtual call, as the game's).
    return GetLengthOfDecompressedData(src) == 0;
}

uint32_t cRZFastCompression3::GetMaxLengthRequiredForCompressedData(uint32_t length)
{
    return length * 15 / 10 + 0x400;
}

uint32_t cRZFastCompression3::GetLengthOfCompressedData(const void *src)
{
    uint32_t result = 0;
    return ReadPrefix(src, result) ? result : 0;
}

uint32_t cRZFastCompression3::GetLengthOfDecompressedData(const void *src)
{
    uint32_t result = 0;
    return ReadDecompressedSize(static_cast<const uint8_t *>(src) + 4, result) ? result : 0;
}

void cRZFastCompression3::GetCompressionVersionString(cIGZString &out)
{
    cRZString version("0.90");
    out.Copy(version);
}

// 0x9cc320 (thiscall, 2 stack arguments): whether a buffer plausibly holds a compressed block. At least 7 bytes, a
// RefPack header after the 4-byte length prefix, and both lengths (slots 6 and 7, virtual calls asked of the buffer in
// that order) at most 16 MB.
bool cRZFastCompression3::HasValidHeader(const void *src, uint32_t size)
{
    constexpr uint32_t kMaxLength = 0x1000000;
    if (size < 7) return false;
    if (RefPack::RecognizeHeader(static_cast<const uint8_t *>(src) + 4) == 0) return false;
    uint32_t compressed = GetLengthOfCompressedData(src);
    uint32_t decompressed = GetLengthOfDecompressedData(src);
    return compressed <= kMaxLength && decompressed <= kMaxLength;
}

// The game's RVAs (the header): each runs the member qualified.
using A = cRZFastCompression3Adapters;

bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **ppvObj)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(riid, ppvObj);
}
uint32_t __fastcall A::Release(Self *self, void *) { [[msvc::forceinline_calls]] return self->Self::Release(); }
bool __fastcall A::CompressData(Self *self, void *, const void *src, uint32_t srcLength, void *dst, uint32_t *dstLength)
{
    [[msvc::forceinline_calls]] return self->Self::CompressData(src, srcLength, dst, dstLength);
}
bool __fastcall A::DecompressData(Self *self, void *, const void *src, uint32_t srcLength, void *dst, uint32_t dstCapacity,
                                  uint32_t *dstLength)
{
    [[msvc::forceinline_calls]] return self->Self::DecompressData(src, srcLength, dst, dstCapacity, dstLength);
}
uint32_t __fastcall A::GetMaxLengthRequiredForCompressedData(Self *self, void *, uint32_t length)
{
    [[msvc::forceinline_calls]] return self->Self::GetMaxLengthRequiredForCompressedData(length);
}
uint32_t __fastcall A::GetLengthOfCompressedData(Self *self, void *, const void *src)
{
    [[msvc::forceinline_calls]] return self->Self::GetLengthOfCompressedData(src);
}
uint32_t __fastcall A::GetLengthOfDecompressedData(Self *self, void *, const void *src)
{
    [[msvc::forceinline_calls]] return self->Self::GetLengthOfDecompressedData(src);
}
void __fastcall A::GetCompressionVersionString(Self *self, void *, cIGZString &out)
{
    [[msvc::forceinline_calls]] self->Self::GetCompressionVersionString(out);
}
void __fastcall A::Destructor(Self *self) { self->Self::~Self(); }
A::Self *__fastcall A::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
