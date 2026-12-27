#include "gz/PixelFormatsManager.h"

#include <algorithm>
#include <new>

#include "gz/cPixelFormatIterator.h"

#pragma comment(linker, "/alternatename:_ts2_cPixelFormatsManagerDX_vftable=??_7cPixelFormatsManagerDX@nGZGraphic4@@6B@")

namespace nGZGraphic4 {

namespace {

// The ordering the registry keeps: a->Less(b, strict) through the vtable (slot 10).
template <bool Strict>
struct FormatLess {
    bool operator()(const cIPixelFormat *a, const cIPixelFormat *b) const { return a->Less(b, Strict); }
};

} // namespace

// Builds the temporary key, finds the matching format and returns it with the class's interface (null when absent).
// The key is destroyed as a bare base would be: its name freed.
template <typename Format, uint32_t Iid, typename... Args>
cIPixelFormat *cPixelFormatsManagerDX::Lookup(Args... args) const
{
    alignas(8) uint8_t storage[sizeof(Format)];
    Format *key = ::new (storage) Format(0, args...);
    cIPixelFormat *keyBase = key;
    Range range;
    EqualRange(&range, mSorted.data(), mSorted.data() + mSorted.size(), &keyBase, 0);
    cIPixelFormat *found = nullptr;
    if (range.first != range.last) {
        cIPixelFormat *candidate = *range.first;
        void *typed = nullptr;
        candidate->QueryInterface(Iid, &typed);
        found = static_cast<cIPixelFormat *>(typed);
        if (found) found->Release();
    }
    key->~Format();
    return found;
}

cPixelFormatsManagerDX::Range *cPixelFormatsManagerDX::EqualRange(Range *result, cIPixelFormat *const *first, cIPixelFormat *const *last,
                                                                  cIPixelFormat *const *key, uint32_t)
{
    auto range = std::equal_range(first, last, *key, FormatLess<true>());
    result->first = range.first;
    result->last = range.second;
    return result;
}

cPixelFormatsManagerDX *cPixelFormatsManagerDX::Instance()
{
    static cPixelFormatsManagerDX manager;
    return &manager;
}

cPixelFormatsManagerDX::cPixelFormatsManagerDX() : mSorted(kFormatCount)
{
    cIPixelFormat *const *table = CurrentStore().table;
    for (uint32_t i = 0; i < kFormatCount; ++i) {
        cIPixelFormat *format = table[i];
        mSorted[i] = format;
        mById[format->GetFormatId()] = format;
    }
    std::sort(mSorted.begin(), mSorted.end(), FormatLess<false>()); // the library's _Sort_unchecked, 0x15b030
}

cPixelFormatsManagerDX::~cPixelFormatsManagerDX() = default;

bool cPixelFormatsManagerDX::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != 1 && riid != kIidPixelFormatsManager) return false;
    *ppv = this;
    AddRef();
    return true;
}

cIPixelFormat *cPixelFormatsManagerDX::GetFormat(uint32_t formatId)
{
    auto it = mById.find(formatId);
    if (it == mById.end()) return CurrentStore().unknown;
    return it->second;
}

cIPixelFormat *cPixelFormatsManagerDX::GetUnknownFormat() { return CurrentStore().unknown; }

void *cPixelFormatsManagerDX::CreateIterator(void *out, uint32_t filter)
{
    if (auto create = CurrentStore().createIterator) return create(this, out, filter);
    return cPixelFormatIterator::CreateRange(this, static_cast<cPixelFormatRange *>(out), filter);
}

cIPixelFormat *cPixelFormatsManagerDX::GetARGB(uint32_t totalBits, uint32_t alphaBits, uint32_t redBits, uint32_t greenBits, uint32_t blueBits)
{
    return Lookup<cPixelFormatARGB, kIidARGB>(totalBits, alphaBits, redBits, greenBits, blueBits);
}

cIPixelFormat *cPixelFormatsManagerDX::GetAlphaLuminance(uint32_t totalBits, uint32_t alphaBits, uint32_t luminanceBits)
{
    return Lookup<cPixelFormatAlphaLuminance, kIidAlphaLuminance>(totalBits, alphaBits, luminanceBits);
}

cIPixelFormat *cPixelFormatsManagerDX::GetABGRFloat(uint32_t alphaBits, uint32_t blueBits, uint32_t greenBits, uint32_t redBits)
{
    return Lookup<cPixelFormatABGRFloat, kIidABGRFloat>(alphaBits, blueBits, greenBits, redBits);
}

cIPixelFormat *cPixelFormatsManagerDX::GetYUV(const uint8_t *fourcc)
{
    return Lookup<cPixelFormatYUV, kIidYUV>(uint32_t(fourcc[0]), uint32_t(fourcc[1]), uint32_t(fourcc[2]), uint32_t(fourcc[3]));
}

cIPixelFormat *cPixelFormatsManagerDX::GetDXT(uint32_t version)
{
    return Lookup<cPixelFormatDXT, kIidDXT>(version);
}

cIPixelFormat *cPixelFormatsManagerDX::GetDepthStencil(uint32_t totalBits, uint32_t depthBits, uint32_t stencilBits, uint32_t floatDepth)
{
    return Lookup<cPixelFormatDepthStencil, kIidDepthStencil>(totalBits, depthBits, stencilBits, uint8_t(floatDepth));
}

} // namespace nGZGraphic4
