#pragma once
// nTSUI::cScreenGrabber (0x1c bytes, vtable 0xde13cc): captures the active post-effects texture through the scene
// graph viewer, blits it to an image surface, writes Screenshot.bmp, and posts a snapshot message with Snapshot.bmp.
// RVAs are 1.18.0.187.
//
// Standalone shape: inherits nGZEvent::cAbstractBehaviorTypeST<cITSScreenGrabber, ScreenGrabberTraits> (sharing the
// event manager cell 0x10dc430 and ScreenGrabberRegistry from TSBehaviorCopies.h). The original overrides slots 1, 2,
// and 3 with folded bodies that use its own reference count at +8 (0x145260 / 0x60e708) and a no-op OnEvent
// (0x16a930); we override those directly on this class without hooking the folded RVAs.
#include "gz/cAbstractBehaviorTypeST.h"
#include "gz/cIGZUnknown.h"
#include "ts/TSBehaviorCopies.h" // ts2_rva_10dc430, ScreenGrabberRegistry

#include <cstddef>
#include <cstdint>

struct cGZRect;
namespace nGZSceneGraph {
struct ViewerTextureState;
} // namespace nGZSceneGraph

// cITSScreenGrabber (iid 0x8c7aab89): slots 0..14 from cIAbstractBehavior, slot 15 CaptureScreen, slot 16 dtor.
class cITSScreenGrabber : public nGZEvent::cIAbstractBehavior {
public:
    static constexpr uint32_t kIid = 0x8c7aab89;

    // slot 15, 0x60de2d (ret 0x18)
    virtual bool CaptureScreen(uint32_t width, uint32_t height, uint32_t messageData, uint8_t useCustomAlpha,
                               float customAlpha, const cGZRect *cropRect) = 0;
};

namespace nTSUI {

struct cScreenGrabberBehaviorTraits {
    static nGZEvent::cIConnectionManager *&EventManagerCell() { return ts2_rva_10dc430; }
    static nGZEvent::cEventAttributeMap *Registry() { return nTS::behavior_copies::ScreenGrabberRegistry(); }
};

class cScreenGrabber : public nGZEvent::cAbstractBehaviorTypeST<cITSScreenGrabber, cScreenGrabberBehaviorTraits> {
    using Behavior = nGZEvent::cAbstractBehaviorTypeST<cITSScreenGrabber, cScreenGrabberBehaviorTraits>;

public:
    static constexpr uint32_t kVTable = 0xde13cc;
    static constexpr uint32_t kObjectSize = 0x1c;
    static constexpr uint32_t kMsgSnapshotTaken = 0xcc7ab4bd;

    cScreenGrabber() = default;           // 0x60db06 (base 0x60da42)
    ~cScreenGrabber() override = default; // 0x60db29 (base 0x60db22); deleting dtor slot 16, 0x60db53

    static cIGZUnknown *__cdecl Create(); // 0x60de08: the COM director's factory: new, uncounted

    // slot 0, 0x60e5d7: answers 1 and cITSScreenGrabber::kIid using this class's AddRef, else base QueryInterface.
    bool QueryInterface(uint32_t riid, void **out) override;
    // slot 1, folded 0x145260: increments +8 (not base's +4).
    uint32_t AddRef() override;
    // slot 2, folded 0x60e708: decrements +8; deletes this when <= 1.
    uint32_t Release() override;
    // slot 3, folded 0x16a930: no-op.
    void OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *source) override;
    // slot 15, 0x60de2d (ret 0x18).
    bool CaptureScreen(uint32_t width, uint32_t height, uint32_t messageData, uint8_t useCustomAlpha,
                       float customAlpha, const cGZRect *cropRect) override;

    // 0x60e488 (ret 4): posts message 0xcc7ab4bd with Data1 = messageData and String = <dir> + "Snapshot.bmp".
    void SendSnapshotMessage(uint32_t messageData);

    uint32_t mScreenGrabberRefCount = 0; // +0x08 (0x145260 / 0x60e708)
    // +0x0c..+0x1b are unused: no function of the class touches them; 0x60db53 frees 0x1c bytes. DEVIATION(init):
    // 0x60db06 leaves them uninitialized; zero-initialized here for safety.
    uint32_t mUnidentified0C[4] = {};    // +0x0c
};
static_assert(sizeof(cScreenGrabber) == cScreenGrabber::kObjectSize, "cScreenGrabber size");
static_assert(offsetof(cScreenGrabber, mRefCount) == 4, "base mRefCount offset");
static_assert(offsetof(cScreenGrabber, mScreenGrabberRefCount) == 8, "mScreenGrabberRefCount offset");
static_assert(offsetof(cScreenGrabber, mUnidentified0C) == 0x0c, "mUnidentified0C offset");

struct cScreenGrabberAdapters {
    static cScreenGrabber *__fastcall Construct(void *memory, void *edx); // 0x60db06
    // 0x363080 (__thiscall): shared destructor for ViewerTextureState (called by ScopedViewerTextureState and hook).
    static void __fastcall DestroyViewerTextureState(nGZSceneGraph::ViewerTextureState *state, void *edx);
};

} // namespace nTSUI
