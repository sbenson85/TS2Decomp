#pragma once
// cTSScreenEffect (lane 261204ae, rendering row E2): the effect a screen description makes (0x48 bytes, vtables 0xe91618,
// 0xe91654): a full-screen quad in one of six screen materials, tinted along the description's colour list and faded by
// its strength curve while the effect's phase runs from 0 to 1 over the description's length. RVAs 1.18.0.187; all /O2.
//
// Not a cTSEffectBase: the game's class derives from the two bases the base class does and keeps its own fields after
// them (the owner at +0x10, where the base keeps its running flag, and the running flag at +0x14), so it repeats the
// base's defaults, as cTSSoundEffect does.
//
// Standalone shape (docs/standalone-shape.md): only Create 0xc09ee0 builds one (cTSScreenDescription::CreateEffect, ours),
// so every screen effect carries our vtables and the slots need no adapters. The same holds for its node: Attach is the
// one builder of a cScreenShapeRef.
#include "gz/cIGZUnknown.h"
#include "rz/RZRefCountBase.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ts/CountedRef.h"
#include "ts/cTSEffectBase.h"

#include <cstddef>
#include <cstdint>

struct cTSScreenDescription;

// The node a screen effect shows its quad through (0xd0 bytes, the game's vtables 0xe91708 / 0xe918a0): a shape-reference
// node that reaches everywhere (slot 70, the shared `mov al, 1` 0x144910), so the scene never culls or re-places it.
class cScreenShapeRef : public nGZSceneGraph::cShapeRefNode {
public:
    bool IsEverywhere() override { return true; }
};
static_assert(sizeof(cScreenShapeRef) == nGZSceneGraph::cShapeRefNode::kSize, "cScreenShapeRef size");

class cTSScreenEffect : public cITSComponentEffect, public rz::cRZRefCount {
public:
    // The description's mode picks the material the quad is drawn in (the table at 0xe915f8).
    enum Mode : uint32_t {
        kAdditive = 0,
        kBlend = 1,
        kTint = 2,
        kBrighten = 3,
        kCameraView = 4, // the texture is the camera view the effects manager names (its debug value)
        kSkybox = 5,
    };
    // The description's flags past the end of the phase (bit 0 wins).
    enum : uint32_t {
        kLoop = 1, // start again from the phase less one
        kHold = 2, // stay on the last frame
    };
    // The quad's material attributes the effect sets, with the attribute groups they are found in.
    static constexpr uint32_t kColorAttribute = 0x09f5fdbc; // three floats
    static constexpr uint32_t kAlphaAttribute = 0x09f5fdb0; // one float

    explicit cTSScreenEffect(const cTSScreenDescription *description); // 0xc09270
    // 0xc09360: the shape, the node and the owner released; deleting 0xc09400, +4 thunk 0xc093ec.
    ~cTSScreenEffect() override = default;
    static cITSComponentEffect *__cdecl Create(const cTSScreenDescription *description); // 0xc09ee0: null on failure

    // 0: 0xc09820. Keeps the owner (a cITSEffectsManager), builds the quad's material (a copy of the mode's material with
    // the description's texture, once per texture) and shape, and the node holding it; finds the material's colour and
    // alpha attributes. The camera-view mode takes its texture from the manager and gives up when it names none.
    void Attach(cIGZUnknown *owner) override;
    void Detach() override {}                              // shared 0x140fe0 (under 5 bytes)
    void Start(uint32_t a) override;                       // 2: 0xc09e40: running from minus the delay, once it has a node
    void Stop(uint32_t a) override;                        // 3: 0xc09e90: the node taken out of the scene
    bool IsRunning() override { return mRunning; }         // shared 0x16db30 (under 5 bytes)
    // 5: 0xc09420. The first argument is the time step (a float's bits); the second is unused. Moves the phase on (looping,
    // holding or stopping past 1), puts the node in the manager's scene once the phase reaches 0, and sets the colour and
    // alpha for the phase; when that changed the picture, the detail list's render strategy is told to redraw.
    void AddToScene(void *step, void *unused) override;
    void Update(const fx::EffectsTransform *, const fx::EffectsTransform *) override {} // shared 0x1b9a50
    bool HandleEvent(uint32_t, const void *, uint32_t) override { return false; } // shared 0x1474a0
    bool Query(uint32_t, cIGZUnknown *) override { return false; }                  // shared 0x1474b0
    void SetFlagged(bool) override {}                                      // shared 0x300a0
    void SetFollower(cITSComponentEffect *) override {}                                 // shared 0x300a0
    void SetDescription(cITSComponentDescription *) override {}                              // shared 0x300a0
    uint32_t AddRef() override { return rz::cRZRefCount::AddRef(); }       // shared 0x1dab20
    uint32_t Release() override { return rz::cRZRefCount::Release(); }     // shared 0x5b7980

    const cTSScreenDescription *mDescription;          // +0x0c
    fx::CountedRef<cIGZUnknown> mOwner;                // +0x10 the effects manager (Attach)
    bool mRunning = false;                             // +0x14
    float mPhase = 0.0f;                               // +0x18 0 to 1 over the length (negative during the delay)
    float mRate = 0.0f;                                // +0x1c phase per unit of time (1 / length)
    bool mUnused20 = false;                            // +0x20 cleared by the constructor, read by nothing
    uint32_t mUnset24[2];                              // +0x24 never written or read
    uint32_t mUnused2c = 0;                            // +0x2c cleared by the constructor, read by nothing
    bool mInScene = false;                             // +0x30 the node is a child of the manager's scene
    int32_t mColorIndex = -1;                          // +0x34 the colour attribute's index (-1: the material has none)
    int32_t mAlphaIndex = -1;                          // +0x38 the alpha attribute's index
    bool mAnimated;                                    // +0x3c the picture changes over the phase (see the constructor)
    fx::CountedRef<cScreenShapeRef> mNode;             // +0x40
    fx::CountedRef<nGZSceneGraph::cIShape> mShape;     // +0x44
};
static_assert(offsetof(cTSScreenEffect, mDescription) == 0xc && offsetof(cTSScreenEffect, mOwner) == 0x10 &&
                  offsetof(cTSScreenEffect, mRunning) == 0x14 && offsetof(cTSScreenEffect, mPhase) == 0x18 &&
                  offsetof(cTSScreenEffect, mUnused20) == 0x20 && offsetof(cTSScreenEffect, mUnused2c) == 0x2c &&
                  offsetof(cTSScreenEffect, mInScene) == 0x30 && offsetof(cTSScreenEffect, mColorIndex) == 0x34 &&
                  offsetof(cTSScreenEffect, mAnimated) == 0x3c && offsetof(cTSScreenEffect, mNode) == 0x40 &&
                  offsetof(cTSScreenEffect, mShape) == 0x44 && sizeof(cTSScreenEffect) == 0x48,
              "cTSScreenEffect layout");
