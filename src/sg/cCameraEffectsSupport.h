#pragma once
// nTSSG::cCameraEffectsSupport (lane 261123g, cluster notes/scout/261122n/cam-fx.md): the neighbourhood view's camera
// effects. It runs the neighbourhood's flythrough effect ("<name>_flythroughfx", placed at the neighbourhood's centre) when
// a neighbourhood opens, and the drift camera ("nhoodcam") once the view has been idle for 30 rendered frames; a mouse or
// key event, the lot view or the settings stop them. In the lot view it moves the camera's options to the lot's level and
// puts them back on the way out.
//
// Standalone shape (docs/standalone-shape.md): our class with the game's layout. The factory 0x360dc0 (cdecl) is hooked
// and builds ours, so the constructor, the destructor and every slot are in effect through it; the behaviour template's
// bodies are ours (gz/cAbstractBehaviorTypeST.h, the cell 0x10d9c7c, the registry 0x361720 in SGBehaviorCopies.cpp).
//
// Layout (0x38 bytes; vtables 0xdbb2a4 (20 slots) and 0xdbb2f8 at +8 (the message target, 4 slots)):
//   +0 vtable, +4 reference count and active bit (the behaviour template's), +8 the message target face
//   +0xc  rendered frames since the last input (or since an effect stopped counting them)
//   +0x10 rendered frames
//   +0x14 the drift camera effect, +0x18 the flythrough effect
//   +0x1c the lot's level (the lot view's camera option), +0x20 / +0x24 the camera options saved on entering the lot view
//   +0x28 the view option saved on entering the lot view
//   +0x2c the message ids it registers for (std::set<uint32_t>)
//   +0x34 in the lot view, +0x35 drift enabled (the setting), +0x36 drift suppressed (slot 17), +0x37 paused
#include "game/owned.h"
#include "gz/cAbstractBehaviorTypeST.h"
#include "gz/cIGZMessageTarget2.h"
#include "sg/SGBehaviorCopies.h" // CopyTraits, CameraEffectsRegistryFor, the cell 0x10d9c7c
#include "ts/EffectsTransform.h"
#include "ts/cITSVisualEffectFull.h"
#include "ts/cTSEffectsManager.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"

class cIGZMessage2Standard;

// The drift camera's failed creations (StartDriftCam stops trying after ten).
TS2_OWNED_STATIC(uint32_t, 10d9c6c);

namespace nTSSG {

class cICameraEffectsSupport : public nGZEvent::cIAbstractBehavior {
public:
    static constexpr uint32_t kIid = 0xac7ef1a3;
    virtual bool Init() = 0;                           // 15
    virtual bool Shutdown() = 0;                       // 16
    virtual void SetSuppressDrift(bool suppress) = 0;  // 17
    virtual bool IsLotView() = 0;                      // 18
};

using CameraEffectsBehaviorTraits =
    nGZSceneGraph::behavior_copies::CopyTraits<ts2_rva_10d9c7c, &nGZSceneGraph::behavior_copies::CameraEffectsRegistryFor>;

class cCameraEffectsSupport : public nGZEvent::cAbstractBehaviorTypeST<cICameraEffectsSupport, CameraEffectsBehaviorTraits>,
                              public cIGZMessageTarget2 {
    using Behavior = nGZEvent::cAbstractBehaviorTypeST<cICameraEffectsSupport, CameraEffectsBehaviorTraits>;

public:
    static constexpr size_t kSize = 0x38;
    static constexpr uint32_t kIidBehavior2 = 0x3b253dc7;
    static constexpr uint32_t kIidBehaviorType = 0xfb859324;
    // The view's input events and the device's render-scene event (sg/SGEventRecords.h).
    static constexpr uint32_t kMouseEvent = 0x1b637482;
    static constexpr uint32_t kKeyEvent = 0x5b63748b;
    static constexpr uint32_t kRenderSceneEvent = 0x2b5745f8;
    // Messages.
    static constexpr uint32_t kDriftSettingMessage = 0x6cc720f6;      // the drift setting changed (byte at +4 of the value)
    static constexpr uint32_t kSpecialEventSettingMessage = 0x8d1155e7; // CameraSpecialEventEnabled changed
    static constexpr uint32_t kFlythroughSettingMessage = 0x4d77bbd3;  // CameraNeighborhoodFlythroughEnabled changed
    static constexpr uint32_t kResumeMessage = 0xb9;
    static constexpr uint32_t kPauseMessage = 0xb5;
    static constexpr uint32_t kResetSpecialEventMessage = 0xb3;
    static constexpr uint32_t kNeighborhoodOpenedMessage = 0x8c9251a3;
    static constexpr uint32_t kNeighborhoodResumedMessage = 0x4c8e7905;
    static constexpr uint32_t kLotViewMessage = 0x8c7e8a73;
    static constexpr uint32_t kStopFlythroughMessage = 0xad2f862b;
    static constexpr uint32_t kFlythroughDoneMessage = 0x2d2fa4e5;    // posted: data 1 when stopped, 0 when none ran
    static constexpr uint32_t kFlythroughStartingMessage = 0x4d35d7e9; // sent before a flythrough is looked for
    static constexpr uint32_t kDriftViewKind = 0xabea28c7;            // the view object's kind (slot 5) in the neighbourhood
    static constexpr uint32_t kIdleFrames = 0x1e;
    static constexpr uint32_t kDriftTries = 10;

    cCameraEffectsSupport();                    // 0x360430
    ~cCameraEffectsSupport() override;          // 0x360590 (members); 0x360630 the deleting destructor

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **out) override; // 0x3616f0 (the +8 face's thunk 0x361714)
    uint32_t AddRef() override;                              // 0x360650 (thunk 0x360655)
    uint32_t Release() override;                             // 0x361850 (thunk 0x361855)

    // cIAbstractBehavior
    void OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3) override; // 0x361060

    // cIGZMessageTarget2 (+8)
    bool DoMessage(void *message) override; // 0x360a70

    // cICameraEffectsSupport
    bool Init() override;                           // 0x361370
    bool Shutdown() override;                       // 0x361b00
    void SetSuppressDrift(bool suppress) override;  // 0x362190
    bool IsLotView() override;                      // 18: shared_vf_1c05f0 (the byte at +0x34)

    // Members the slots use (thiscall in the original).
    void StartFlythrough();                                         // 0x361c40
    void StopFlythrough();                                          // 0x362090
    void StartDriftCam();                                           // 0x361ed0
    void StopDriftCam();                                            // 0x362160
    void OnLotViewChange(cIGZMessage2Standard *message);            // 0x360e30
    void OnNeighborhood(cIGZMessage2Standard *message);             // 0x361180
    void NeighborhoodCenter(fx::EffectsTransform *transform);       // 0x361950

    cIGZMessageTarget2 *MessageTarget() { return this; }

    // A counted effect. The destructor releases it, so the members go as the original's destructor takes them: the
    // message ids, then the flythrough, then the drift camera.
    struct EffectRef {
        cITSVisualEffectFull *p = nullptr;
        EffectRef() = default;
        EffectRef(const EffectRef &) = delete;
        EffectRef &operator=(const EffectRef &) = delete;
        ~EffectRef()
        {
            if (p) p->Release();
        }
        // Cleared first, then released.
        void Reset()
        {
            if (cITSVisualEffectFull *const old = p) {
                p = nullptr;
                old->Release();
            }
        }
        void **Out() { return reinterpret_cast<void **>(&p); }
    };

    uint32_t mIdleFrames = 0;                 // +0xc
    uint32_t mFrames = 0;                     // +0x10
    EffectRef mDrift;                         // +0x14
    EffectRef mFlythrough;                    // +0x18
    int32_t mLevel = 0;                       // +0x1c
    uint32_t mSavedOption26 = 0;              // +0x20 (the camera options' slot 26)
    uint32_t mSavedOption28 = 4;              // +0x24 (slot 28)
    uint32_t mSavedViewOption = 2;            // +0x28 (the singleton's slot 3 object's slot 21)
    MessageIdSet mMessageIds;           // +0x2c
    uint8_t mLotView = 0;                     // +0x34
    uint8_t mDriftEnabled = 1;                // +0x35
    uint8_t mSuppressDrift = 0;               // +0x36
    uint8_t mPaused = 0;                      // +0x37
};

// The hooks' entry points (src/hook/tables/cCameraEffectsSupport.cpp).
struct cCameraEffectsSupportAdapters {
    // 0x360dc0 (cdecl): the COM creator, a new object's message target face (null when the allocation fails).
    static cIGZMessageTarget2 *__cdecl Create();
};

} // namespace nTSSG

static_assert(offsetof(nTSSG::cCameraEffectsSupport, mIdleFrames) == 0xc, "cCameraEffectsSupport +0xc");
static_assert(offsetof(nTSSG::cCameraEffectsSupport, mDrift) == 0x14, "cCameraEffectsSupport +0x14");
static_assert(offsetof(nTSSG::cCameraEffectsSupport, mSavedViewOption) == 0x28, "cCameraEffectsSupport +0x28");
static_assert(offsetof(nTSSG::cCameraEffectsSupport, mMessageIds) == 0x2c, "cCameraEffectsSupport +0x2c");
static_assert(offsetof(nTSSG::cCameraEffectsSupport, mLotView) == 0x34, "cCameraEffectsSupport +0x34");
static_assert(offsetof(nTSSG::cCameraEffectsSupport, mPaused) == 0x37, "cCameraEffectsSupport +0x37");
static_assert(sizeof(nTSSG::cCameraEffectsSupport) == nTSSG::cCameraEffectsSupport::kSize, "cCameraEffectsSupport size");
