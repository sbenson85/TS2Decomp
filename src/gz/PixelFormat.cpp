#include "gz/PixelFormat.h"
#include "hook/tables/PixelFormatAdapters.h"

#include <utility>

// Our tables under the C names the header declares (the compiler's own, ?_7<class>@nGZGraphic4@@6B@).
#pragma comment(linker, "/alternatename:_ts2_cPixelFormat_vftable=??_7cPixelFormat@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPixelFormatABGRFloat_vftable=??_7cPixelFormatABGRFloat@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPixelFormatARGB_vftable=??_7cPixelFormatARGB@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPixelFormatAlphaLuminance_vftable=??_7cPixelFormatAlphaLuminance@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPixelFormatDXT_vftable=??_7cPixelFormatDXT@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPixelFormatDepthStencil_vftable=??_7cPixelFormatDepthStencil@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPixelFormatUnknown_vftable=??_7cPixelFormatUnknown@nGZGraphic4@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cPixelFormatYUV_vftable=??_7cPixelFormatYUV@nGZGraphic4@@6B@")

namespace nGZGraphic4 {

namespace {

// QueryInterface(iid) on `other` into a local, then Release of whatever it returned. The reference is dropped
// immediately and the pointer used afterwards, as the original does: the face found is `other` itself, which the
// caller holds a reference to, so the pointer stays valid. Null when the object doesn't implement the interface.
template <class Interface> Interface *QueryAndRelease(const cIPixelFormat *other, uint32_t iid)
{
    void *found = nullptr;
    const_cast<cIPixelFormat *>(other)->QueryInterface(iid, &found);
    if (!found) return nullptr;
    static_cast<cIGZUnknown *>(static_cast<Interface *>(found))->Release();
    return static_cast<Interface *>(found);
}

// The id comparison every Less ends with when the class ids already agree: other's id, then ours.
bool IdLess(const cIPixelFormat *format, const cIPixelFormat *other)
{
    uint32_t theirs = other->GetFormatId();
    uint32_t mine = format->GetFormatId();
    return mine < theirs;
}

// The original builds "<letter><n>" (insert into the printed number) and appends it in one call.
void AppendChannel(std::string &name, const char *letter, uint32_t bits)
{
    std::string text = std::to_string(bits);
    text.insert(0, letter, 1);
    name.append(text.data(), text.size());
}

// round(value * (2^bits - 1) / 255): the original adds 127 and divides (signed) by 255. Shift counts are
// masked to 5 bits as on x86.
uint32_t ScaleChannel(uint8_t value, uint32_t bits)
{
    uint32_t mask = (1u << (bits & 31)) - 1;
    int32_t scaled = static_cast<int32_t>(mask * value + 127);
    return static_cast<uint32_t>(scaled / 255);
}

uint8_t ChannelMask(uint32_t bits)
{
    // 8-bit shift of 1 by the count (masked to 5 bits): zero from bit 8 up, so the mask is then 0xff.
    return static_cast<uint8_t>(static_cast<uint8_t>(1u << (bits & 31)) - 1);
}

// The colour classes answer the colour space interface too.
template <class C> bool QueryColorInterface(C *format, uint32_t riid, void **ppv)
{
    // ORIGINAL-BUG: no null check on the out pointer for this id, unlike the base's (cPixelFormatBaseT): a null `ppv`
    // with the colour space id is a caller error the original would fault on. Every caller passes an out pointer.
    if (riid == kIidRgbColorSpace) {
        *ppv = format;
        format->AddRef();
        return true;
    }
    return format->C::Base::QueryInterface(riid, ppv);
}

} // namespace

// ---------------------------------------------------------------------------------------------------
// cPixelFormat

cPixelFormat::cPixelFormat(uint32_t formatId) : cPixelFormatBaseT(formatId)
{
    std::string number = std::to_string(formatId);
    mName = std::string("Unimplemented:") + std::move(number);
}

// ---------------------------------------------------------------------------------------------------
// cPixelFormatABGRFloat

cPixelFormatABGRFloat::cPixelFormatABGRFloat(uint32_t formatId, uint32_t alphaBits, uint32_t blueBits, uint32_t greenBits, uint32_t redBits)
    : Base(formatId), mAlphaBits(alphaBits), mBlueBits(blueBits), mGreenBits(greenBits), mRedBits(redBits)
{
    if (mAlphaBits) AppendChannel(mName, "A", mAlphaBits);
    if (mBlueBits) AppendChannel(mName, "B", mBlueBits);
    if (mGreenBits) AppendChannel(mName, "G", mGreenBits);
    if (mRedBits) AppendChannel(mName, "R", mRedBits);
    mName.append("F", 1);
}

bool cPixelFormatABGRFloat::QueryInterface(uint32_t riid, void **ppv)
{
    return QueryColorInterface(this, riid, ppv);
}

int32_t cPixelFormatABGRFloat::GetBitsPerPixel() const
{
    return static_cast<int32_t>(mRedBits + mGreenBits + mBlueBits + mAlphaBits);
}

uint32_t cPixelFormatABGRFloat::GetRowBytes(uint32_t width) const
{
    uint32_t bits = GetBitsPerPixel();
    return (bits * width + 7) >> 3;
}

bool cPixelFormatABGRFloat::Less(const cIPixelFormat *other, bool strict) const
{
    const cIPixelFormatABGRFloat *p = QueryAndRelease<cIPixelFormatABGRFloat>(other, kIidABGRFloat);
    if (!p) return Base::Less(other, strict);
    int32_t theirs;
    theirs = static_cast<int32_t>(p->GetAlphaBits());
    if (static_cast<int32_t>(mAlphaBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetAlphaBits());
    if (static_cast<int32_t>(mAlphaBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetBlueBits());
    if (static_cast<int32_t>(mBlueBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetBlueBits());
    if (static_cast<int32_t>(mBlueBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetGreenBits());
    if (static_cast<int32_t>(mGreenBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetGreenBits());
    if (static_cast<int32_t>(mGreenBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetRedBits());
    if (static_cast<int32_t>(mRedBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetRedBits());
    if (static_cast<int32_t>(mRedBits) > theirs) return false;
    if (strict) return false;
    return IdLess(this, other);
}

uint32_t cPixelFormatABGRFloat::GetChannelBitsOr() const { return mRedBits | mGreenBits | mBlueBits | mAlphaBits; }

// ---------------------------------------------------------------------------------------------------
// cPixelFormatARGB

cPixelFormatARGB::cPixelFormatARGB(uint32_t formatId, uint32_t totalBits, uint32_t alphaBits, uint32_t redBits, uint32_t greenBits, uint32_t blueBits)
    : Base(formatId), mTotalBits(totalBits), mAlphaBits(alphaBits), mRedBits(redBits), mGreenBits(greenBits), mBlueBits(blueBits)
{
    std::string prefix = std::to_string(totalBits);
    prefix.insert(0, "BPP", 3);
    mName = std::move(prefix);
    if (mAlphaBits) AppendChannel(mName, "A", mAlphaBits);
    if (mRedBits) AppendChannel(mName, "R", mRedBits);
    if (mGreenBits) AppendChannel(mName, "G", mGreenBits);
    if (mBlueBits) AppendChannel(mName, "B", mBlueBits);
}

bool cPixelFormatARGB::QueryInterface(uint32_t riid, void **ppv)
{
    return QueryColorInterface(this, riid, ppv);
}

uint32_t cPixelFormatARGB::GetRowBytes(uint32_t width) const { return (mTotalBits * width + 7) >> 3; }

bool cPixelFormatARGB::Less(const cIPixelFormat *other, bool strict) const
{
    const cIPixelFormatARGB *p = QueryAndRelease<cIPixelFormatARGB>(other, kIidARGB);
    if (!p) return Base::Less(other, strict);
    int32_t theirs;
    theirs = p->GetBitsPerPixel();
    if (static_cast<int32_t>(mTotalBits) < theirs) return true;
    theirs = p->GetBitsPerPixel();
    if (static_cast<int32_t>(mTotalBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetAlphaBits());
    if (static_cast<int32_t>(mAlphaBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetAlphaBits());
    if (static_cast<int32_t>(mAlphaBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetRedBits());
    if (static_cast<int32_t>(mRedBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetRedBits());
    if (static_cast<int32_t>(mRedBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetGreenBits());
    if (static_cast<int32_t>(mGreenBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetGreenBits());
    if (static_cast<int32_t>(mGreenBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetBlueBits());
    if (static_cast<int32_t>(mBlueBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetBlueBits());
    if (static_cast<int32_t>(mBlueBits) > theirs) return false;
    // The unused-bits slot is called on both objects.
    theirs = static_cast<int32_t>(p->GetUnusedBits());
    int32_t mine = static_cast<int32_t>(GetUnusedBits());
    if (mine < theirs) return true;
    theirs = static_cast<int32_t>(p->GetUnusedBits());
    mine = static_cast<int32_t>(GetUnusedBits());
    if (mine > theirs) return false;
    if (strict) return false;
    return IdLess(this, other);
}

uint32_t cPixelFormatARGB::GetUnusedBits() const { return mTotalBits - mBlueBits - mGreenBits - mRedBits - mAlphaBits; }

uint32_t cPixelFormatARGB::PackColor(const uint8_t *bgra) const
{
    uint32_t alpha = ScaleChannel(bgra[3], mAlphaBits) << ((mBlueBits + mGreenBits + mRedBits) & 31);
    uint32_t red = ScaleChannel(bgra[2], mRedBits) << ((mBlueBits + mGreenBits) & 31);
    uint32_t green = ScaleChannel(bgra[1], mGreenBits) << (mBlueBits & 31);
    uint32_t blue = ScaleChannel(bgra[0], mBlueBits);
    return alpha | red | green | blue;
}

uint8_t *cPixelFormatARGB::UnpackColor(uint8_t *bgra, uint32_t pixel) const
{
    bgra[3] = static_cast<uint8_t>(pixel >> ((mBlueBits + mGreenBits + mRedBits) & 31)) & ChannelMask(mAlphaBits);
    bgra[2] = static_cast<uint8_t>(pixel >> ((mBlueBits + mGreenBits) & 31)) & ChannelMask(mRedBits);
    bgra[1] = static_cast<uint8_t>(pixel >> (mBlueBits & 31)) & ChannelMask(mGreenBits);
    bgra[0] = static_cast<uint8_t>(pixel) & ChannelMask(mBlueBits);
    return bgra;
}

// ---------------------------------------------------------------------------------------------------
// cPixelFormatAlphaLuminance

cPixelFormatAlphaLuminance::cPixelFormatAlphaLuminance(uint32_t formatId, uint32_t totalBits, uint32_t alphaBits, uint32_t luminanceBits)
    : Base(formatId), mTotalBits(totalBits), mAlphaBits(alphaBits), mLuminanceBits(luminanceBits)
{
    std::string prefix = std::to_string(totalBits);
    prefix.insert(0, "BPP", 3);
    mName = std::move(prefix);
    if (mAlphaBits) AppendChannel(mName, "A", mAlphaBits);
    AppendChannel(mName, "L", mLuminanceBits);
}

bool cPixelFormatAlphaLuminance::QueryInterface(uint32_t riid, void **ppv)
{
    return QueryColorInterface(this, riid, ppv);
}

uint32_t cPixelFormatAlphaLuminance::GetRowBytes(uint32_t width) const { return (mTotalBits * width + 7) >> 3; }

bool cPixelFormatAlphaLuminance::Less(const cIPixelFormat *other, bool strict) const
{
    const cIPixelFormatAlphaLuminance *p = QueryAndRelease<cIPixelFormatAlphaLuminance>(other, kIidAlphaLuminance);
    if (!p) return Base::Less(other, strict);
    int32_t theirs;
    theirs = p->GetBitsPerPixel();
    if (static_cast<int32_t>(mTotalBits) < theirs) return true;
    theirs = p->GetBitsPerPixel();
    if (static_cast<int32_t>(mTotalBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetAlphaBits());
    if (static_cast<int32_t>(mAlphaBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetAlphaBits());
    if (static_cast<int32_t>(mAlphaBits) > theirs) return false;
    // Slot 12 (GetRedBits), as the original calls it: luminance formats answer their luminance bits in slots 12-15.
    theirs = static_cast<int32_t>(p->GetRedBits());
    if (static_cast<int32_t>(mLuminanceBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetRedBits());
    if (static_cast<int32_t>(mLuminanceBits) > theirs) return false;
    if (strict) return false;
    return IdLess(this, other);
}

// ---------------------------------------------------------------------------------------------------
// cPixelFormatDXT

cPixelFormatDXT::cPixelFormatDXT(uint32_t formatId, uint32_t version)
    : Base(formatId), mBitsPerPixel(1), mAlphaBits(0), mVersion(version)
{
    switch (version) {
    case 1:
        mBitsPerPixel = 4;
        mAlphaBits = 1;
        break;
    case 2:
    case 3:
        mAlphaBits = 4;
        mBitsPerPixel = 8;
        break;
    case 4:
    case 5:
        mAlphaBits = 8;
        mBitsPerPixel = 8;
        break;
    default:
        break;
    }
    std::string number = std::to_string(version);
    mName = std::string("DXT") + std::move(number);
}

bool cPixelFormatDXT::QueryInterface(uint32_t riid, void **ppv)
{
    return QueryColorInterface(this, riid, ppv);
}

uint32_t cPixelFormatDXT::GetRowBytes(uint32_t width) const { return ((width + 3) >> 2) * mBitsPerPixel * 2; }

bool cPixelFormatDXT::Less(const cIPixelFormat *other, bool strict) const
{
    const cIPixelFormatDXT *p = QueryAndRelease<cIPixelFormatDXT>(other, kIidDXT);
    if (!p) return Base::Less(other, strict);
    // Only the version decides when both are DXT (equal versions are not less, even when not strict).
    return mVersion < p->GetVersion();
}

uint32_t cPixelFormatDXT::GetBlockBytes() const { return mBitsPerPixel * 2; }

// ---------------------------------------------------------------------------------------------------
// cPixelFormatDepthStencil

cPixelFormatDepthStencil::cPixelFormatDepthStencil(uint32_t formatId, uint32_t totalBits, uint32_t depthBits, uint32_t stencilBits, uint8_t floatDepth)
    : Base(formatId), mTotalBits(totalBits), mDepthBits(depthBits), mStencilBits(stencilBits), mFloatDepth(floatDepth)
{
    std::string prefix = std::to_string(depthBits);
    prefix.insert(0, "D", 1);
    mName = std::move(prefix);
    if (mFloatDepth) mName.append("F", 1);
    if (mStencilBits) AppendChannel(mName, "S", mStencilBits);
    uint32_t unused = mTotalBits - mDepthBits - mStencilBits;
    if (unused) AppendChannel(mName, "X", unused);
}

uint32_t cPixelFormatDepthStencil::GetRowBytes(uint32_t width) const { return (mTotalBits * width + 7) >> 3; }

bool cPixelFormatDepthStencil::Less(const cIPixelFormat *other, bool strict) const
{
    const cIPixelFormatDepthStencil *p = QueryAndRelease<cIPixelFormatDepthStencil>(other, kIidDepthStencil);
    if (!p) return Base::Less(other, strict);
    // Integer depth sorts before floating-point depth. Only al of slot 12 is meaningful.
    if (!mFloatDepth) {
        if (p->IsFloatDepth()) return true;
    } else {
        if (!p->IsFloatDepth()) return false;
    }
    int32_t theirs;
    theirs = p->GetBitsPerPixel();
    int32_t mine = GetBitsPerPixel();
    if (mine < theirs) return true;
    theirs = p->GetBitsPerPixel();
    mine = GetBitsPerPixel();
    if (mine > theirs) return false;
    theirs = static_cast<int32_t>(p->GetDepthBits());
    if (static_cast<int32_t>(mDepthBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetDepthBits());
    if (static_cast<int32_t>(mDepthBits) > theirs) return false;
    theirs = static_cast<int32_t>(p->GetStencilBits());
    if (static_cast<int32_t>(mStencilBits) < theirs) return true;
    theirs = static_cast<int32_t>(p->GetStencilBits());
    if (static_cast<int32_t>(mStencilBits) > theirs) return false;
    if (strict) return false;
    return IdLess(this, other);
}

// ---------------------------------------------------------------------------------------------------
// cPixelFormatUnknown

cPixelFormatUnknown::cPixelFormatUnknown() : Base(0)
{
    mName = "UNKNOWN";
}

bool cPixelFormatUnknown::Less(const cIPixelFormat *other, bool strict) const
{
    const cIPixelFormatUnknown *p = QueryAndRelease<cIPixelFormatUnknown>(other, kIidUnknownFormat);
    if (!p) return Base::Less(other, strict);
    if (strict) return false;
    return IdLess(this, p);
}

// ---------------------------------------------------------------------------------------------------
// cPixelFormatYUV

cPixelFormatYUV::cPixelFormatYUV(uint32_t formatId, uint32_t c0, uint32_t c1, uint32_t c2, uint32_t c3)
    : Base(formatId), mBitsPerPixel(1), mFourCC(0)
{
    uint32_t fourcc = static_cast<uint8_t>(c3);
    fourcc = (fourcc << 8) | static_cast<uint8_t>(c2);
    fourcc = (fourcc << 8) | static_cast<uint8_t>(c1);
    fourcc = (fourcc << 8) | static_cast<uint8_t>(c0);
    mFourCC = fourcc;
    if (fourcc == 0x32595559 || fourcc == 0x59565955) mBitsPerPixel = 16; // 'YUY2', 'UYVY'
    std::string text(1, static_cast<char>(c0));
    text.push_back(static_cast<char>(c1));
    text.push_back(static_cast<char>(c2));
    text.push_back(static_cast<char>(c3));
    mName = std::move(text);
}

uint32_t cPixelFormatYUV::GetRowBytes(uint32_t width) const { return ((width + 1) & 0xfffffffeu) * mBitsPerPixel >> 3; }

bool cPixelFormatYUV::Less(const cIPixelFormat *other, bool strict) const
{
    const cIPixelFormatYUV *p = QueryAndRelease<cIPixelFormatYUV>(other, kIidYUV);
    if (!p) return Base::Less(other, strict);
    // Only the FOURCC decides when both are YUV; `strict` is not consulted.
    (void)strict;
    return mFourCC < p->GetFourCC();
}

// Explicit instantiations of the forwarders declared extern in the adapters header.
template bool __fastcall PixelFormatAdapters::QueryInterface<cPixelFormatABGRFloat>(cPixelFormatABGRFloat *, void *, uint32_t, void **);
template bool __fastcall PixelFormatAdapters::QueryInterface<cPixelFormatARGB>(cPixelFormatARGB *, void *, uint32_t, void **);
template bool __fastcall PixelFormatAdapters::QueryInterface<cPixelFormatAlphaLuminance>(cPixelFormatAlphaLuminance *, void *, uint32_t, void **);
template bool __fastcall PixelFormatAdapters::QueryInterface<cPixelFormatDXT>(cPixelFormatDXT *, void *, uint32_t, void **);
template int32_t __fastcall PixelFormatAdapters::GetBitsPerPixel<cPixelFormatABGRFloat>(cPixelFormatABGRFloat *, void *);
template uint32_t __fastcall PixelFormatAdapters::GetRowBytes<cPixelFormatABGRFloat>(cPixelFormatABGRFloat *, void *, uint32_t);
template uint32_t __fastcall PixelFormatAdapters::GetRowBytes<cPixelFormatDXT>(cPixelFormatDXT *, void *, uint32_t);
template uint32_t __fastcall PixelFormatAdapters::GetRowBytes<cPixelFormatYUV>(cPixelFormatYUV *, void *, uint32_t);
template uint32_t __fastcall PixelFormatAdapters::GetBlockBytes<cPixelFormatDXT>(cPixelFormatDXT *, void *);
template uint32_t __fastcall PixelFormatAdapters::GetChannelBitsOr<cPixelFormatABGRFloat>(cPixelFormatABGRFloat *, void *);
template uint32_t __fastcall PixelFormatAdapters::GetUnusedBits<cPixelFormatARGB>(cPixelFormatARGB *, void *);

} // namespace nGZGraphic4
