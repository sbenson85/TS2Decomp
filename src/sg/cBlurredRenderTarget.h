#pragma once
// nTSSG::cBlurredRenderTarget (lane 261124l, scenegraph SG-LIGHT; docs/subsystems/scenegraph.md): a display list render
// strategy that draws a view into a render target texture and then blurs it into a second one. Create makes the two
// targets (the "internal" one, `<name>__internal__`, the view is drawn into, and the final one, `<name>`, the blur is
// drawn into), registers both with the texture manager and makes the cBlurBrush that reads the internal one. Render
// (the display list's strategy slot 4) draws the pass's items like the default strategy (a fixed clear and depth range)
// and then the brush into the final target. The object shadows (nTSSG::cShadow) are its only user: they make one per
// shadow (0x354790, the game's operator new of 0x18 bytes and the constructor 0x3c9ed0), hand it to their viewer as its
// render strategy and read the internal target's texture id (+0x10).
//
// The constructor is hooked, so every object carries our vtable and every slot is ours (in effect through callers). The
// two drawing helpers next to it (DrawBlurToTexture 0x3ca190, DrawBlurToTarget 0x3ca030) are reached from Render and
// from nTSSG::cShadowManager (ours), which calls these.
//
// Layout (0x18): +0 vtable, +4 reference count, +8 created (bool), +0xc the brush (counted), +0x10 the internal target's
// texture (cTextureHandle), +0x14 the final target's.
#include "sg/cBlurBrush.h"
#include "sg/cIDisplayList.h"
#include "sg/cTextureManager.h"

#include <cstddef>
#include <cstdint>

namespace nTSSG {

// The render target's own slots (5-8): the face nTSSG::cShadow calls (a virtual call, never bound to our class).
class __declspec(novtable) cIBlurredRenderTarget : public nGZSceneGraph::cIDisplayListRenderStrategy {
public:
    virtual ~cIBlurredRenderTarget() = default;                                         // 5: the deleting destructor
    virtual void Create(const char *name, int32_t internalSize, int32_t finalSize) = 0; // 6
    virtual void Reset() = 0;                                                           // 7
    virtual void SetRadius(int32_t radius) = 0;                                         // 8
};

class cBlurredRenderTarget : public cIBlurredRenderTarget {
public:
    static constexpr uint32_t kSize = 0x18;
    static constexpr uint32_t kIid = 0x0bf077fd;

    cBlurredRenderTarget(); // 0x3c9ed0

    bool QueryInterface(uint32_t riid, void **out) override; // 0x3cab40: ids 1 and 0xbf077fd
    uint32_t AddRef() override;                              // shared 0x148fb0
    uint32_t Release() override;                             // shared 0x2c1170: at zero the deleting destructor
    void BeginPass(nGZSceneGraph::Pass *pass) override;      // 0x300a0 (shared, nothing)
    // 0x3cab70: with both targets registered and the pass drawing into a handle texture: the pass drawn (cleared to
    // the fixed colour, depth range 0..1), then the brush into the final target.
    void Render(nGZSceneGraph::Pass *pass, nGZSceneGraph::DrawItem *items, uint32_t count) override;
    ~cBlurredRenderTarget() override; // 5: 0x3ca010 (deleting), 0x3c9f90: the handles (final first), then the brush
    // 6 0x3ca5e0: once: the two targets (internalSize and finalSize square), registered, and the brush on the internal
    // one scaled to the final one's size. When either target cannot be made nothing is kept (and created stays set).
    void Create(const char *name, int32_t internalSize, int32_t finalSize) override;
    // 7 0x3cadc0: when created: both textures let go and the brush released; Create may run again.
    void Reset() override;
    // 8 0x3cace0: the brush's radius (the brush must exist).
    void SetRadius(int32_t radius) override;

    const nGZSceneGraph::cTextureHandle &Internal() const { return mInternal; }
    const nGZSceneGraph::cTextureHandle &Final() const { return mFinal; }

private:
    friend struct cBlurredRenderTargetLayout;

    // A counted brush (released when the object goes, after both handles).
    struct BrushRef {
        cBlurBrush *p = nullptr;
        BrushRef() = default;
        BrushRef(const BrushRef &) = delete;
        BrushRef &operator=(const BrushRef &) = delete;
        ~BrushRef()
        {
            if (p) p->Release();
        }
    };

    uint32_t mRefCount = 0;                  // +4
    bool mCreated = false;                   // +8
    BrushRef mBrush;                         // +0xc
    nGZSceneGraph::cTextureHandle mInternal; // +0x10
    nGZSceneGraph::cTextureHandle mFinal;    // +0x14
};

struct cBlurredRenderTargetLayout {
    static_assert(sizeof(cBlurredRenderTarget) == cBlurredRenderTarget::kSize, "cBlurredRenderTarget: 0x18 bytes");
    static_assert(offsetof(cBlurredRenderTarget, mCreated) == 8 && offsetof(cBlurredRenderTarget, mBrush) == 0xc, "layout");
    static_assert(offsetof(cBlurredRenderTarget, mInternal) == 0x10 && offsetof(cBlurredRenderTarget, mFinal) == 0x14,
                  "layout");
};

// 0x3ca190 (__cdecl): `brush` drawn over the whole of `texture` (a render target texture, asked for 0xb96cc22; the
// answer must exist) when it is created: the target set on the current device, then one rectangle the target's size.
void __cdecl DrawBlurToTexture(cBlurBrush *brush, cIGZUnknown *texture);
// 0x3ca030 (__cdecl): the same into the render target the shadow renderer (nTSSG's render target manager) keeps for
// (key0, key1) (its slot 7, the texture id; nothing for -1), over the rectangle it answers for the keys (slot 9).
void __cdecl DrawBlurToTarget(cBlurBrush *brush, cIGZUnknown *renderer, int32_t key0, int32_t key1);

// The hook: the constructor (thiscall, no arguments; returns this).
struct cBlurredRenderTargetAdapters {
    static cBlurredRenderTarget *__fastcall Construct(cBlurredRenderTarget *memory, void *);
};

} // namespace nTSSG
