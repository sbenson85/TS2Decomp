#pragma once
// cTSUIScriptDelayedBufferLoader: the UI script's deferred image. A transient buffer's target (the game's
// cIGZTransientBufferHook, vtable 0xdf36d8) that loads its image by resource key only when the buffer is first realised:
// Realize (0x724d73) fetches the image (or draws a placeholder of the remembered size), locks it and lends its pixels to
// the transient buffer; Commit (0x7248c8) gives them back. Attach (0x724850) and Detach (0x72488c) put the buffer on
// the draw system's watch list and take it off. Faces: +0 cIGZTransientBufferTarget, +4 cRZRefCount (its own vtable
// 0xdf36f8, the count at +8; its slot 0 is the deleting destructor 0x724831, behind the thunk 0x72480a).
//
// A real class (lane 261218ze): the constructor 0x724730, destructor 0x7247b9, QueryInterface 0x724d4c and every slot
// are ours; the game's constructor has one caller, cTSUIBitmapManager's GetBuffer (ours), so no game-built loader
// exists. Commit (0x7248c8) is trapped under the manager's factory hook, like every other slot only the game's vtable names.
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZBuffer.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>

class cTSUIScriptDelayedBufferLoader : public cIGZTransientBufferTarget, public cRZRefCount {
public:
    static constexpr uint32_t kTargetVTable = 0xdf36d8;
    static constexpr uint32_t kRefCountVTable = 0xdf36f8;
    static constexpr uint32_t kTargetIid = 0x8cf55d46; // what QueryInterface answers besides cIGZUnknown's 1

    explicit cTSUIScriptDelayedBufferLoader(const cGZPersistResourceKey &key); // 0x724730
    ~cTSUIScriptDelayedBufferLoader() override;                                 // 0x7247b9; deleting slot 0 of +4, 0x724831

    // slot 0, 0x724d4c: the target face for either id, and a count either way.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cRZRefCount::AddRef(); }   // slot 1 (the +0 thunk 0x1dab20 -> 0x148fb0)
    uint32_t Release() override { return cRZRefCount::Release(); } // slot 2 (the +0 thunk 0x5b7980 -> 0x1b94af)
    // slot 3, 0x724850: the buffer goes on the draw system's list of transient buffers.
    void Attach(cIGZTransientBuffer *buffer) override;
    // slot 4, 0x72488c: and comes off it.
    void Detach(cIGZTransientBuffer *buffer) override;
    // slot 5, 0x724d73: load the image (or draw a placeholder), lock it and lend its pixels to the buffer.
    bool Realize(cIGZTransientBuffer *buffer) override;
    // slot 6, 0x7248c8: the transient buffer is done with the image's pixels. The image is unlocked, the buffer is left
    // with no memory at its own size and native format, and the image is let go.
    void Commit(cIGZTransientBuffer *buffer) override;

    // 0x725067 (ret 8, no RVA hook: its only caller is cTSUIBitmapManager::GetBuffer): the size to use for the
    // placeholder when the key loads nothing.
    void SetSize(uint32_t width, uint32_t height)
    {
        mWidth = width;
        mHeight = height;
    }
    // 0x7250f0 (5 bytes: the bitmap manager's Shutdown tells each loader). The same bytes serve sixteen other classes of
    // the game's (one folded body of an unrelated family), so it is not hooked: the original keeps calling its own.
    void MarkShutDown() { mShutDown = true; }

    cGZPersistResourceKey mImageKey; // +0xc: the image to load (copied in by the constructor)
    cIGZBuffer *mImage;              // +0x1c: the loaded image, locked while lent out (null before Realize)
    uint32_t mWidth;                 // +0x20: the image's size (the placeholder's when the key loads nothing)
    uint32_t mHeight;                // +0x24
    // +0x28: set by MarkShutDown; the constructor clears it. UNKNOWN (0x7250f0 MarkShutDown writes it; no slot of this class reads it).
    bool mShutDown;
};
static_assert(offsetof(cTSUIScriptDelayedBufferLoader, mImageKey) == 0xc, "delayed loader layout");
static_assert(offsetof(cTSUIScriptDelayedBufferLoader, mImage) == 0x1c, "delayed loader layout");
static_assert(offsetof(cTSUIScriptDelayedBufferLoader, mShutDown) == 0x28, "delayed loader layout");
static_assert(sizeof(cTSUIScriptDelayedBufferLoader) == 0x2c, "delayed loader layout");
