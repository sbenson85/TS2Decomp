#pragma once
// cTSCommonPoolWater: the pool's rippling water surface (lane 261127t; docs/subsystems/scenegraph/pool-water.md). 0x60
// bytes, /O2. The common COM director's factory 0xcbd760 (class 0x4c181525) makes it; cTSWaterEffect (src/ts/
// cTSWaterEffect.cpp) is its one user: Init, SetParams, SetMode, SetSize, Build, the node (slot 11) placed in the
// world, Update every frame, Shutdown at the end; splashes arrive as message 0x4c8edbe5 and become Disturb calls.
//
// The water is a damped wave equation on a (cols * cpu + 1) x (rows * cpu + 1) height field stepped at a fixed 30 Hz:
// two cHeightField objects (current and previous) whose vectors swap each step. The geometry node the grid makers
// build (cPoolWaterGeometryNode, src/sg/cPoolWaterGeometryNode.h) holds the current field and reads it at draw time.
//
// Faces: cITSCommonPoolWater (+0, game vtable 0xeb7e9c, 13 slots, iid 0x4c18151d), cIGZMessageTarget2 (+4, 0xeb7ed4).
//
// Standalone shape (docs/standalone-shape.md): the factory 0xcbd760 (registered by address with the common COM director)
// is the only caller of the constructor 0xcbb810; the vtables are referenced only by the constructor and the destructor
// 0xcbb8f0. Both are hooked, so every pool water carries our vtables and the slots are in effect through callers.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/RZRefCountBase.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"
#include <vector>

namespace nGZSceneGraph {
class cIShapeRefNode;
}

// cHeightField (0x24 bytes, game vtable 0xeb7e84; RTTI struct, global namespace): a counted grid of heights, row-major,
// mWidth per row. Only its deleting destructor (0xcbb980) is its own slot; slots 1-4 are cRZRefCount's.
// cPoolWaterGeometryNode's makers and height writers (0xcbc4d0, 0xcbc800, 0xcbcde0, 0xcbd070) read these fields
// directly, so the layout is fixed.
struct cHeightField : public rz::cRZRefCount {
    static constexpr uint32_t kSize = 0x24;

    cHeightField() = default; // 0xcbb7c0 (only Init calls it)

    // 0xcbd970 (ret 8): the size stored and the vector resized to width * height (new heights 0).
    void Resize(int32_t width, int32_t height);

    int32_t mWidth = 0;            // +0x08
    int32_t mHeight = 0;           // +0x0c
    std::vector<float> mHeights;   // +0x10
    float mCell = 1.0f;            // +0x1c the cell size (ResetFields)
    float mInverseCell = 1.0f;     // +0x20 1 / mCell
};
static_assert(sizeof(cHeightField) == cHeightField::kSize, "cHeightField size");
static_assert(offsetof(cHeightField, mWidth) == 0x08 && offsetof(cHeightField, mHeights) == 0x10 &&
                  offsetof(cHeightField, mCell) == 0x1c && offsetof(cHeightField, mInverseCell) == 0x20,
              "cHeightField layout");

// cITSCommonPoolWater (iid 0x4c18151d): slots 3-12. Arity from each original's `ret N`.
class cITSCommonPoolWater : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4c18151d;

    virtual bool Init() = 0;                                  // 3 (0xcbd7d0)
    virtual bool Shutdown() = 0;                              // 4 (0xcbdcd0)
    virtual void SetSize(int32_t cols, int32_t rows) = 0;     // 5 (0xcbd9e0, ret 8)
    virtual void SetMode(int32_t mode) = 0;                   // 6 (shared_vf_20c6f0, ret 4)
    virtual void SetParams(const float *params) = 0;          // 7 (0xcbd950, ret 4): five floats
    virtual void Build() = 0;                                 // 8 (0xcbbc60)
    virtual void Update(float dt) = 0;                        // 9 (0xcbdd40, ret 4)
    virtual void Disturb(int32_t x, int32_t y, float strength, int32_t radius) = 0; // 10 (0xcbba80, ret 0x10)
    virtual nGZSceneGraph::cIShapeRefNode *GetNode() = 0;     // 11 (shared_vf_1457d0): not counted
    virtual ~cITSCommonPoolWater() = default;                 // 12 (deleting destructor 0xcbba60)
};

class cTSCommonPoolWater : public cITSCommonPoolWater, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x60;
    static constexpr uint32_t kClassId = 0x4c181525;
    static constexpr uint32_t kMessageTargetIid = 0x452294aa;
    static constexpr uint32_t kSplashMessage = 0x4c8edbe5; // cTSWaterEffect::Splash

    cTSCommonPoolWater();                    // 0xcbb810
    ~cTSCommonPoolWater() noexcept override; // 0xcbb8f0 (deleting 0xcbba60)
    cTSCommonPoolWater(const cTSCommonPoolWater &) = delete;
    cTSCommonPoolWater &operator=(const cTSCommonPoolWater &) = delete;

    // 0xcbd760 (__cdecl): the common COM director's factory: a new pool water (not counted; null when new failed).
    static cTSCommonPoolWater *__cdecl Create();

    // ---- cIGZUnknown (both faces) ----
    bool QueryInterface(uint32_t riid, void **out) override; // 0xcbd8d0; +4 thunk 0xcbd91d
    uint32_t AddRef() override;                              // library body 0x15e520; +4 shared_vf_1f4daf
    uint32_t Release() override;                             // 0xcbd930; +4 thunk 0xcbd945

    // ---- cITSCommonPoolWater ----
    bool Init() override;
    bool Shutdown() override;
    void SetSize(int32_t cols, int32_t rows) override;
    void SetMode(int32_t mode) override { mMode = mode; }
    void SetParams(const float *params) override;
    void Build() override;
    void Update(float dt) override;
    void Disturb(int32_t x, int32_t y, float strength, int32_t radius) override;
    nGZSceneGraph::cIShapeRefNode *GetNode() override { return mNode.Get(); }

    // ---- cIGZMessageTarget2 (+4) ----
    bool DoMessage(void *message) override; // 0xcbd560

    // ---- helpers (not slots) ----
    void Advance(float dt);  // 0xcbdd60 (ret 4): the accumulator stepped in 1/30 s steps
    void Step(float dt);     // 0xcbddb0 (ret 4): one wave-equation step
    void ResetFields();      // 0xcbdbb0: both fields resized to the vertex grid and zeroed

    // Five floats SetParams copies (cTSWaterEffect hands its description's +0x14).
    enum Param { kSpeed, kDamping, kDampingScale, kRestThreshold, kSplashScale, kParamCount };

    // +0x00, +0x04: the faces' vtables
    bool mInitialised = false;                       // +0x08 Init sets, Shutdown clears
    uint32_t mRefCount = 0;                          // +0x0c
    MessageIdSet mMessageIds;                  // +0x10 0x4c8edbe5 (Init subscribes, Shutdown unsubscribes)
    int32_t mCols = 4;                               // +0x18 SetSize
    int32_t mRows = 4;                               // +0x1c
    int32_t mCellsPerUnit = 4;                       // +0x20 never set by a slot
    float mCell = 1.0f;                              // +0x24 Build: 1 / mCellsPerUnit
    int32_t mVertexCols;                             // +0x28 Build: mCols * mCellsPerUnit + 1 (not initialised)
    int32_t mVertexRows;                             // +0x2c
    cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode> mNode; // +0x30 the shape ref node Build makes (class 0x65245517)
    bool mEnabled = true;                            // +0x34 never cleared
    bool mMoving = false;                            // +0x35 Disturb sets; Step clears when the water settles
    int32_t mUnused38 = 0;                           // +0x38 ResetFields zeroes it; never read
    int32_t mMode = 1;                               // +0x3c SetMode: which geometry Build makes
    cRZAutoRefCount<cHeightField> mCur;              // +0x40 the current heights
    cRZAutoRefCount<cHeightField> mPrev;             // +0x44 the previous heights
    float mAccumulator = 0.0f;                       // +0x48 time not yet stepped
    float mParams[kParamCount] = {30.0f, 0.01f, 100.0f, 0.01f, 0.25f}; // +0x4c
};

static_assert(sizeof(cTSCommonPoolWater) == cTSCommonPoolWater::kSize, "cTSCommonPoolWater size");
static_assert(offsetof(cTSCommonPoolWater, mInitialised) == 0x08, "mInitialised");
static_assert(offsetof(cTSCommonPoolWater, mMessageIds) == 0x10, "mMessageIds");
static_assert(offsetof(cTSCommonPoolWater, mCols) == 0x18, "mCols");
static_assert(offsetof(cTSCommonPoolWater, mCell) == 0x24, "mCell");
static_assert(offsetof(cTSCommonPoolWater, mVertexCols) == 0x28, "mVertexCols");
static_assert(offsetof(cTSCommonPoolWater, mNode) == 0x30, "mNode");
static_assert(offsetof(cTSCommonPoolWater, mEnabled) == 0x34, "mEnabled");
static_assert(offsetof(cTSCommonPoolWater, mUnused38) == 0x38, "mUnused38");
static_assert(offsetof(cTSCommonPoolWater, mCur) == 0x40, "mCur");
static_assert(offsetof(cTSCommonPoolWater, mAccumulator) == 0x48, "mAccumulator");
static_assert(offsetof(cTSCommonPoolWater, mParams) == 0x4c, "mParams");

// The hooks' entry point for the constructor (placement new of ours); the factory is hooked directly (Create).
struct cTSCommonPoolWaterAdapters {
    static cTSCommonPoolWater *__fastcall Construct(void *memory, void *edx); // 0xcbb810
};
