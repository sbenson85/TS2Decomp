#pragma once
// cTSCameraEffect (lane 261126i, rendering row E1): the effect a camera description makes (0xa0 bytes; vtables 0xe914fc
// +0 (14 slots), 0xe91538 +4 (5 slots), 0xe91550 +0xc (4 slots)). It drives the owner's camera viewer while it runs: the
// viewer moved and turned with the effect (or by the description's heading, pitch and roll curves), its field of view and
// clip planes from curves, a shake from one of two point tables, and the active camera controller sent events (rotate,
// zoom, orbit, position, orientation), held, switched to the description's controller and back. RVAs 1.18.0.187; all /O2.
//
// The game's classes: cTSEffectBase (0xc bytes: cITSComponentEffect +0, cRZRefCount +4) and cIGZMessageTarget2 +0xc. Our
// cTSEffectBase is 0x14 bytes (the description and the running flag in the base), so the camera derives the three faces
// directly. Its destructor leaves cITSComponentEffect's and cRZRefCount's tables (ours) where the game's leaves
// cTSEffectBase's (0xe8bd68, 0xe8bda4); +0xc keeps the camera's own in both.
//
// Standalone shape (docs/standalone-shape.md): only Create 0xc08b90 builds one (cTSCameraDescription::CreateEffect, ours),
// so every camera effect carries our vtables and the slots need no adapters: they are in effect through the Create hook.
//
// Flags (the description's, copied at +0x14 for Stop alone): bit 1 the viewer moved to the effect, 2 turned with the effect
// (3: by its yaw alone; neither: with the parent's rotation), 4 the heading / pitch / roll curves on top, 5 the field of
// view and clip curves, 6 the orbit event, 8 switch to the description's controller (13: and not back), 9 zoom, 10 rotate
// events, 11 the position event, 12 the orientation event, 15 no stop at the end of life, 16 the owner's texture drawn
// into on Start, 17 the last frame and the texture again on Stop.
#include "gz/cIGZMessageTarget2.h"
#include "rz/RZRefCountBase.h"
#include "ts/CountedRef.h"
#include "ts/cTSEffectBase.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

struct cTSCameraDescription;
class cITSCameraGenericController;
namespace nGZSceneGraph {
class cIViewerRefNode;
}

class cTSCameraEffect : public cITSComponentEffect, public rz::cRZRefCount, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;

    // A shake table's point (an x and a y offset, in pixels before the amplitude).
    struct ShakePoint {
        float x;
        float y;
    };

    explicit cTSCameraEffect(const cTSCameraDescription *description); // 0xc074f0
    ~cTSCameraEffect() override; // 0xc075a0; deleting 0xc07690, +4 thunk 0xc07683
    static cITSComponentEffect *__cdecl Create(const cTSCameraDescription *description); // 0xc08b90: null on failure

    // cITSComponentEffect
    void Attach(cIGZUnknown *owner) override;    // 0: 0xc08160: the owner taken; the shake tables made once
    void Detach() override {}                    // 1: shared 0x140fe0 (under 5 bytes)
    void Start(uint32_t a) override;             // 2: 0xc08530
    void Stop(uint32_t a) override;              // 3: 0xc08a00
    bool IsRunning() override { return mRunning; } // 4: shared 0x150f10 (under 5 bytes)
    void AddToScene(void *a, void *b) override;  // 5: 0xc07d70: one frame of `dt` (a's float bits); b unused
    void Update(const fx::EffectsTransform *local, const fx::EffectsTransform *parent) override; // 6: 0xc083b0
    bool HandleEvent(uint32_t kind, const void *, uint32_t) override { return kind == 0xc; } // 7: 0xc083a0 (11 bytes)
    bool Query(uint32_t, cIGZUnknown *) override { return false; } // 8: shared 0x1474b0
    void SetFlagged(bool) override {}                     // 9: shared 0x300a0
    void SetFollower(cITSComponentEffect *) override {}                // 10: shared 0x300a0
    void SetDescription(cITSComponentDescription *) override {}             // 11: shared 0x300a0
    uint32_t AddRef() override { return rz::cRZRefCount::AddRef(); }   // 12 (and the +4 / +0xc faces' counts)
    uint32_t Release() override { return rz::cRZRefCount::Release(); } // 13

    // cIGZMessageTarget2 (+0xc)
    bool QueryInterface(uint32_t riid, void **out) override; // 0xc08360: the +0xc face for 1 and the message target's iid
    bool DoMessage(void *) override { return false; }        // shared 0x18a7a0

    // The two shake tables (the game's statics 0x10fd408 and 0x10fd414), made by the first Attach: 64 random points in
    // [-10, 10]^2 (cRZRandom seeded 0x58), and 64 points of a vertical sine of amplitude 10.
    static std::vector<ShakePoint> sRandomShake;
    static std::vector<ShakePoint> sSineShake;

private:
    nGZSceneGraph::cIViewerRefNode *Viewer(); // the owner (a cITSEffectsManager) slot 43 GetCamera; owner not checked
    void Shake(nGZSceneGraph::cIViewerRefNode *viewer); // 0xc076c0: the viewer's offsets
    void ApplyCamera();                                  // 0xc07a10: the viewer's place, turn, view and clips
    void ApplyViewerTexture();                           // 0xc08050: the viewer drawn into the owner's texture

public:
    const cTSCameraDescription *mDescription;               // +0x10 (not owned)
    uint32_t mFlags;                                        // +0x14 the description's, from the constructor
    fx::CountedRef<cIGZUnknown> mOwner;                     // +0x18
    float mPosition[3];                                     // +0x1c from Update
    float mRotation[9];                                     // +0x28 from Update: local * parent
    float mParentRotation[9];                               // +0x4c from Update
    bool mRunning;                                          // +0x70
    float mRate;                                            // +0x74 1 / life, from Start
    float mProgress;                                        // +0x78 0 .. 1
    float mShakePhase;                                      // +0x7c
    fx::CountedRef<cITSCameraGenericController> mTarget;    // +0x80 the active controller Start found
    std::string mSelected;                                  // +0x84 the controller active before Start switched
    uint32_t mUnused9c;                                     // +0x9c touched by nothing
};
static_assert(offsetof(cTSCameraEffect, mDescription) == 0x10 && offsetof(cTSCameraEffect, mOwner) == 0x18 &&
                  offsetof(cTSCameraEffect, mRunning) == 0x70 && offsetof(cTSCameraEffect, mTarget) == 0x80 &&
                  offsetof(cTSCameraEffect, mSelected) == 0x84 && sizeof(cTSCameraEffect) == 0xa0,
              "cTSCameraEffect layout");
