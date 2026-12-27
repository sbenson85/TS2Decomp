#pragma once
// cTSConfigTargets (lane 261125e, row CMB-2): the configuration change manager's listener for the display settings. It
// is told when a setting changes (the property manager's notifications, cGZPropertyManager.h) and applies it: the device
// flags (0x18af30), the window's power flags, the mirror reflections switch of the material parser, and the
// post-processing shape of the scene it was given; most changes also invalidate the render strategy it holds. The shape
// ("PostProcessingShapeRef", a box around the viewer with the post-processing material) carries the parameters of the
// camera effects as its attributes.
//
// Standalone shape (docs/standalone-shape.md): our class with the game's layout. Its only maker, cTSConfigurationChange
// Manager's slot 15 (0xcd6a10), constructs it directly (and 0xcd5770 stays hooked for direct callers), so the
// destructors and every slot are in effect through it. Invalidate (0xcd6b30, also called by the change manager's
// OnEvent 0xcd6980) is hooked.
//
// Layout (0x34 bytes; vtables 0xeb9c68 (8 slots) and 0xeb9c8c at +8 (the message target, 4 slots)):
//   +0 vtable, +4 reference count (cRZUnknown), +8 the message target face
//   +0xc  the viewer the post-processing shape goes into (not counted; set by SetViewer 0xcd73f0)
//   +0x10 whether the settings are watched (StartWatching / StopWatching)
//   +0x14 .. +0x20 the places of the four effects' parameters among the material's attributes, -1 for none
//   +0x24 never used (the game's constructor leaves it unset; ours zeroes it)
//   +0x28 a material handle (sg/cShape.h), +0x2c the render strategy (counted; acquired in InstallRenderStrategy
//         0xcd59c0), +0x30 the display list's saved previous render strategy (counted; saved/restored by
//         InstallRenderStrategy / RestoreRenderStrategy 0xcd71c0)
#include "gz/cIGZMessageTarget2.h"
#include "rz/RZUnknownBase.h"
#include "sg/cShape.h" // nGZSceneGraph::ShapeMaterialHandle

#include <cstddef>
#include <cstdint>

class cIGZMessage2Standard;

namespace nGZSceneGraph {
class cIViewerRefNode;
} // namespace nGZSceneGraph

class cTSConfigTargets : public rz::cRZUnknown, public cIGZMessageTarget2 {
public:
    static constexpr size_t kSize = 0x34;
    // The settings that arrive (the message types the property manager sends; the value is the message's second data
    // pointer, a property value whose byte or word at +4 is the setting).
    static constexpr uint32_t kAntialiasingSupportMessage = 0x2e11246e;
    static constexpr uint32_t kUseTurboRectMessage = 0x0dcaeb0a;
    static constexpr uint32_t kAntialiasingQualityMessage = 0x0bd690a9;
    static constexpr uint32_t kDebugRenderResMessage = 0x8dd863bc;
    static constexpr uint32_t kNhoodWaterReflectionMessage = 0xed2b6003;
    static constexpr uint32_t kInvalidateMessages[] = {kAntialiasingSupportMessage, kUseTurboRectMessage,
                                                       kAntialiasingQualityMessage, kDebugRenderResMessage,
                                                       kNhoodWaterReflectionMessage};
    static constexpr uint32_t kDeviceFlag1Message = 0x0d5cb601;   // device flag 1 on or off (the byte)
    static constexpr uint32_t kDeviceFlag40Message = 0x4bf1912a;  // device flag 0x40 on when the word is 1, then invalidate
    static constexpr uint32_t kPostProcessingMessage = 0x2c9e897c; // invalidate, then the post-processing shape added / removed
    static constexpr uint32_t kPowerFlag4Message = 0x2d5cb621;    // the window's power flag 4 on or off
    static constexpr uint32_t kPowerFlag10Message = 0x8bf4a270;   // the window's power flag 0x10 on or off
    static constexpr uint32_t kMirrorReflectionsMessage = 0xcdd2e813; // "mirrorReflectionsEnabled" true / false, then invalidate

    // cRZUnknown at +0, cIGZMessageTarget2 at +8.
    cTSConfigTargets();           // 0xcd5770
    ~cTSConfigTargets() override; // 0xcd5870 (members); 0xcd5980 the deleting destructor (slot 3)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **out) override; // 0xcd6b90 (the +8 face's thunk 0xcd6bc1)
    uint32_t AddRef() override;                              // cRZUnknown's (0x146a50 -> 0x148fb0)
    uint32_t Release() override;                             // cRZUnknown's (0x1f9aa0 -> 0x1b94e9)

    // Own slots
    virtual bool Init();     // 6: shared_vf_144910, true
    virtual bool Shutdown(); // 7: 0xcd7430

    // cIGZMessageTarget2 (+8)
    bool DoMessage(void *message) override; // 0xcd5e60

    // Members (thiscall in the original).
    void Invalidate();    // 0xcd6b30: the render strategy's slot 8, when there is one
    void StartWatching(); // 0xcd6cf0: told of every setting above from now on; nothing when it already is
    void StopWatching();  // 0xcd7510: every property watch of this target removed, the flag at +0x10 cleared
    __declspec(noinline) void AddPostProcessingShape();    // 0xd0a2e0: puts the shape into the viewer's scene, unless it is there
    __declspec(noinline) void RemovePostProcessingShape(); // 0xd0a240: takes it out again and resets its material
    // The effects' parameters, for a shape in the scene whose material has them.
    void SetBloomParams(float a, float b, float c, float d); // 0xd0a5f0
    void SetVignetteParams(float a, float b, float c);       // 0xd0a820
    void SetFilmGrainParam(float a);                         // 0xd0a6c0
    void SetLetterboxParam(float a);                         // 0xd0a770
    void SetViewer(nGZSceneGraph::cIViewerRefNode *viewer); // 0xcd73f0: sets mScene and installs/restores render strategy
    void InstallRenderStrategy();                           // 0xcd59c0: acquires render strategy, saves & replaces display list's
    void RestoreRenderStrategy();                           // 0xcd71c0: restores saved render strategy when mScene & mSavedRenderStrategy set

    cIGZMessageTarget2 *MessageTarget() { return this; }

    // A counted object, released when it goes (a null one skipped).
    struct Ref {
        cIGZUnknown *p = nullptr;
        Ref() = default;
        Ref(const Ref &) = delete;
        Ref &operator=(const Ref &) = delete;
        ~Ref()
        {
            if (p) p->Release();
        }
    };

    // Indices into mIndices.
    enum Effect { kBloom, kVignette, kFilmGrain, kLetterbox };

    nGZSceneGraph::cIViewerRefNode *mScene = nullptr; // +0xc
    uint8_t mWatching = 0;                     // +0x10
    int32_t mIndices[4] = {-1, -1, -1, -1};    // +0x14, by Effect
    // UNKNOWN: the game's constructor (0xcd5770) leaves it unset and cTSConfigTargets never reads it; zeroed here
    uint32_t mUnidentified24 = 0;              // +0x24
    nGZSceneGraph::ShapeMaterialHandle mMaterial; // +0x28
    Ref mRenderStrategy;                       // +0x2c
    Ref mSavedRenderStrategy;                  // +0x30: display list's previous render strategy (saved/restored by SetViewer)
};

// The hooks' entry points (src/hook/tables/cTSConfigTargets.cpp).
struct cTSConfigTargetsAdapters {
    // 0xcd5770 (__thiscall): builds ours in the game's 0x34 bytes; returns them.
    static cTSConfigTargets *__fastcall Construct(void *self, void *);
    // 0xcd6b30 (__thiscall): Invalidate on the full object.
    static void __fastcall Invalidate(cTSConfigTargets *self, void *);
};

static_assert(offsetof(cTSConfigTargets, mScene) == 0xc, "cTSConfigTargets +0xc");
static_assert(offsetof(cTSConfigTargets, mWatching) == 0x10, "cTSConfigTargets +0x10");
static_assert(offsetof(cTSConfigTargets, mIndices) == 0x14, "cTSConfigTargets +0x14");
static_assert(offsetof(cTSConfigTargets, mMaterial) == 0x28, "cTSConfigTargets +0x28");
static_assert(offsetof(cTSConfigTargets, mRenderStrategy) == 0x2c, "cTSConfigTargets +0x2c");
static_assert(offsetof(cTSConfigTargets, mSavedRenderStrategy) == 0x30, "cTSConfigTargets +0x30");
static_assert(sizeof(cTSConfigTargets) == cTSConfigTargets::kSize, "cTSConfigTargets size");
