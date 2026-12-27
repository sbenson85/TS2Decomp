#pragma once
// nTSSG::cTextureUpdateStrategyVideo: procedural texture update strategy that blits frames from a cIGZVideoDecoder
// onto a lockable surface (falls back to cTextureUpdateStrategy::Update's white fill when no decoder is attached).
//
// Layout (0x34 bytes, new 0x34 in cVideoBroadcastChannel::CreateTexture, delete 0x34 in 0x405080):
//   +0x00 nRZSceneGraph::cTextureUpdateStrategy (vtable 0xdc23e8, mRefs at +4)
//   +0x08 nTSSG::cIVideoTextureUpdateStrategy (vtable 0xdc2408)
//   +0x0c cRZString mName (0x20 bytes; empty on construction)
//   +0x2c fx::CountedRef<cIGZVideoDecoder> mDecoder
//   +0x30 uint32_t mUnidentified30 (uninitialised by 0x404f50; never read/written by dtor, SetDecoder, or Update)
#include "rz/cRZString.h"
#include "sg/cTextureUpdateStrategy.h"
#include "sg/cVideoBroadcastChannel.h"
#include "ts/CountedRef.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

class cTextureUpdateStrategyVideo : public nRZSceneGraph::cTextureUpdateStrategy,
                                    public cIVideoTextureUpdateStrategy {
public:
    static constexpr size_t kSize = 0x34;

    cTextureUpdateStrategyVideo();           // 0x404f50
    ~cTextureUpdateStrategyVideo() override; // 0x404fd0 (deleting 0x405080)
    cTextureUpdateStrategyVideo(const cTextureUpdateStrategyVideo &) = delete;
    cTextureUpdateStrategyVideo &operator=(const cTextureUpdateStrategyVideo &) = delete;

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override;             // 0x4050a0
    uint32_t AddRef() override { return cTextureUpdateStrategy::AddRef(); }
    uint32_t Release() override { return cTextureUpdateStrategy::Release(); }

    // ---- cITextureUpdateStrategy ----
    void Update(nGZGraphic4::cILockableSurface *surface, uint32_t face, bool first) override; // 0x405130

    // ---- cIVideoTextureUpdateStrategy (+8) ----
    void SetDecoder(cIGZVideoDecoder *decoder) override; // 0x405100

    cRZString mName;                              // +0x0c
    fx::CountedRef<cIGZVideoDecoder> mDecoder;    // +0x2c
    // UNKNOWN: +0x30 is left uninitialised by 0x404f50 and untouched by 0x404fd0, 0x405100, and 0x405130,
    // but operator new / deleting destructor 0x405080 allocate and free 0x34 bytes.
    uint32_t mUnidentified30;                     // +0x30
};

static_assert(sizeof(cTextureUpdateStrategyVideo) == cTextureUpdateStrategyVideo::kSize,
              "cTextureUpdateStrategyVideo size");
static_assert(offsetof(cTextureUpdateStrategyVideo, mName) == 0x0c, "mName at +0x0c");
static_assert(offsetof(cTextureUpdateStrategyVideo, mDecoder) == 0x2c, "mDecoder at +0x2c");

struct cTextureUpdateStrategyVideoAdapters {
    static cTextureUpdateStrategyVideo *__fastcall Construct(void *memory, void *); // 0x404f50
};

} // namespace nTSSG

extern "C" const uint8_t cTextureUpdateStrategyVideo_Constructor;
