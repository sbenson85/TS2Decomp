#include "sg/cTextureUpdateStrategyVideo.h"

#include "gz/cSurfaceLockAsGZBuffer.h"

#include <new>

#pragma comment(linker, "/alternatename:_cTextureUpdateStrategyVideo_Constructor=??0cTextureUpdateStrategyVideo@nTSSG@@QAE@XZ")

namespace nTSSG {

// 0x404f50
cTextureUpdateStrategyVideo::cTextureUpdateStrategyVideo() = default;

// 0x404fd0
cTextureUpdateStrategyVideo::~cTextureUpdateStrategyVideo() = default;

// 0x4050a0
bool cTextureUpdateStrategyVideo::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == cIVideoTextureUpdateStrategy::kIid) {
        *out = static_cast<cIVideoTextureUpdateStrategy *>(this);
        AddRef();
        return true;
    }
    return cTextureUpdateStrategy::QueryInterface(riid, out);
}

// 0x405130
void cTextureUpdateStrategyVideo::Update(nGZGraphic4::cILockableSurface *surface, uint32_t face, bool first)
{
    if (mDecoder.Get()) {
        nRZGraphic4::cSurfaceLockAsGZBuffer buffer(surface);
        if (buffer.IsLocked()) mDecoder->DrawFrame(&buffer);
        return;
    }
    cTextureUpdateStrategy::Update(surface, face, first);
}

// 0x405100
void cTextureUpdateStrategyVideo::SetDecoder(cIGZVideoDecoder *decoder)
{
    mDecoder.Assign(decoder);
}

cTextureUpdateStrategyVideo *__fastcall cTextureUpdateStrategyVideoAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTextureUpdateStrategyVideo;
}

} // namespace nTSSG
