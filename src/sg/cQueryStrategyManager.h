// nTSSG::cQueryStrategyManager (lane 261123o): the scene graph's set of ray-query strategies (class 0x4988a36a, made by
// the COM director's factory 0x2c1010; cTSSGSystem keeps it as mQueryStrategyManager). It builds, once, sixteen
// "nearer" strategies that a scene ray cast (cISceneNode::SceneRayCast) hands every bounded node the line passes, a
// visibility filter for the shadow viewer, and hands them out through slots 3-20.
//
// A strategy picks a node by its composition flags (cICompositionTreeNode slot 49): none of the exclude mask, all of
// the required mask and at least one bit of the any-of mask; then the node's own line test (cIBoundedNode slot 75)
// lowers *t, and the node goes into the cast's context word. Two strategies add a test of their own:
// - cRayQueryWallOrRoofOrVisibleFloorStrategy: a floor-tagged node (0x40000) counts only where the world has a floor
//   at the hit point's tile; a 0x400000-tagged one only where 0x7e0470 says the tile is not sunken. *t is lowered
//   only once those pass.
// - cGroundOrHiddenFloorObjectQueryStrategy: a ground or floor node (0x440000) as the plain one; any other node only
//   when its nearest ancestor carrying flag 15 is an object's portal face whose owner's slot 138 is true.
// cShadowViewerFilter accepts every node without flag 8.
//
// Standalone shape (docs/standalone-shape.md, "Converting a hand-built class to real inheritance"): the factory 0x2c1010
// is hooked to Create. The manager's constructor 0x2c0300 is called only by it, the strategies' constructors only by
// that constructor (and 0x2c09b0 by nothing else), and the five vtables (0xdb56d0, 0xdb5654, 0xdb566c, 0xdb5684,
// 0xdb56b8) are stored only by those constructors and the destructors, so every one of these objects is ours and their
// slots are in effect through callers.
#pragma once

#include "gz/cIGZUnknown.h"
#include "sg/SGNodeInterfaces.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount

#include <cstddef>
#include <cstdint>

namespace nTSSG {

using nGZSceneGraph::cINearerIntersectionQueryStrategy;
using nGZSceneGraph::cIVisibilityQueryFilter;

// cRayQueryNearerStrategy (vtable 0xdb5654, 0x14 bytes): the flag test, then the node's line test.
class cRayQueryNearerStrategy : public cINearerIntersectionQueryStrategy {
public:
    static constexpr uint32_t kIid = 0xca674e91; // cINearerIntersectionQueryStrategy

    // 0x2c0980: the three masks (passed by reference, as the original's).
    cRayQueryNearerStrategy(const uint32_t &exclude, const uint32_t &required, const uint32_t &anyOf);
    cRayQueryNearerStrategy(const cRayQueryNearerStrategy &) = delete;
    cRayQueryNearerStrategy &operator=(const cRayQueryNearerStrategy &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override; // 0: shared_vf_2c1090 (ids 1 and kIid)
    uint32_t AddRef() override;                             // 1: 0x148fb0 (folded)
    uint32_t Release() override;                            // 2: shared_vf_2c1150 (slot 4 with 1 at zero)
    bool Visit(void *context, float *t, nGZSceneGraph::cIBoundedNode *node,
               nGZCompGeom::cILinear3 *linear) override;    // 3: 0x2c0dc0
    virtual ~cRayQueryNearerStrategy();                     // 4: 0x2c0ba0; deleting 0x2c0c20

protected:
    // The flag test the three strategy kinds share (inlined in each Visit).
    bool Wants(uint32_t flags) const;

    uint32_t mRefCount = 0; // +4
    uint32_t mExclude;      // +8: none of these flags
    uint32_t mRequired;     // +0xc: all of these
    uint32_t mAnyOf;        // +0x10: at least one of these
};
static_assert(sizeof(cRayQueryNearerStrategy) == 0x14, "the size its deleting destructor frees");

// cRayQueryWallOrRoofOrVisibleFloorStrategy (vtable 0xdb566c): the nearer strategy, with the floor and cut-away tests.
class cRayQueryWallOrRoofOrVisibleFloorStrategy : public cRayQueryNearerStrategy {
public:
    // 0x2c09b0: as the base's.
    cRayQueryWallOrRoofOrVisibleFloorStrategy(const uint32_t &exclude, const uint32_t &required, const uint32_t &anyOf);

    bool Visit(void *context, float *t, nGZSceneGraph::cIBoundedNode *node,
               nGZCompGeom::cILinear3 *linear) override; // 3: 0x2c0e20
    // 4: the base's (no destructor of its own; the deleting destructor 0x2c0c20 is shared)
};
static_assert(sizeof(cRayQueryWallOrRoofOrVisibleFloorStrategy) == 0x14, "the size its deleting destructor frees");

// cGroundOrHiddenFloorObjectQueryStrategy (vtable 0xdb5684, 0x10 bytes): ground and floors, and objects whose owner says
// so.
class cGroundOrHiddenFloorObjectQueryStrategy : public cINearerIntersectionQueryStrategy {
public:
    // 0x2c02b0: the exclude and required masks.
    cGroundOrHiddenFloorObjectQueryStrategy(const uint32_t &exclude, const uint32_t &required);
    cGroundOrHiddenFloorObjectQueryStrategy(const cGroundOrHiddenFloorObjectQueryStrategy &) = delete;
    cGroundOrHiddenFloorObjectQueryStrategy &operator=(const cGroundOrHiddenFloorObjectQueryStrategy &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override; // 0: shared_vf_2c1090
    uint32_t AddRef() override;                             // 1: 0x148fb0
    uint32_t Release() override;                            // 2: shared_vf_2c1150
    bool Visit(void *context, float *t, nGZSceneGraph::cIBoundedNode *node,
               nGZCompGeom::cILinear3 *linear) override;    // 3: 0x2c0c60
    virtual ~cGroundOrHiddenFloorObjectQueryStrategy();     // 4: 0x2c09f0; deleting 0x2c0bc0

private:
    uint32_t mRefCount = 0; // +4
    uint32_t mExclude;      // +8
    uint32_t mRequired;     // +0xc
};
static_assert(sizeof(cGroundOrHiddenFloorObjectQueryStrategy) == 0x10, "the size its deleting destructor frees");

// cShadowViewerFilter (vtable 0xdb56b8, 8 bytes): the shadow viewer's visibility filter.
class cShadowViewerFilter : public cIVisibilityQueryFilter {
public:
    static constexpr uint32_t kIid = 0x8a67504e; // cIVisibilityQueryFilter

    cShadowViewerFilter() = default; // 0x2c09e0
    cShadowViewerFilter(const cShadowViewerFilter &) = delete;
    cShadowViewerFilter &operator=(const cShadowViewerFilter &) = delete;

    bool QueryInterface(uint32_t iid, void **out) override;                 // 0: 0x2c1120 (ids 1 and kIid)
    uint32_t AddRef() override;                                             // 1: 0x148fb0
    uint32_t Release() override;                                            // 2: shared_vf_2c1150
    bool Accept(nGZSceneGraph::cIBoundedNode *node, void *viewer) override; // 3: 0x2c12f0
    virtual ~cShadowViewerFilter();                                         // 4: 0x2c0bb0; deleting 0x2c0c40

private:
    uint32_t mRefCount = 0; // +4
};
static_assert(sizeof(cShadowViewerFilter) == 8, "the size its deleting destructor frees");

// cIQueryStrategyManager (iid 0x6988a371): the strategies, AddRef'd by nobody (the manager keeps the references).
// Slot names are ours, after the masks (exclude / required / any-of; the exclude mask is 0x320104 unless named).
class cIQueryStrategyManager : public cIGZUnknown {
public:
    virtual cINearerIntersectionQueryStrategy *GetNearer400() = 0;              // 3: +8 (0x400 / 0x400)
    virtual cINearerIntersectionQueryStrategy *GetWallOrRoofOrVisibleFloor() = 0; // 4: +0x48 (0x400 / 0x14c0000)
    virtual cINearerIntersectionQueryStrategy *GetNearer440000() = 0;           // 5: +0xc (0x400 / 0x440000)
    virtual cINearerIntersectionQueryStrategy *GetNearer400Excluding760104() = 0; // 6: +0x10 (0x760104: 0x400 / 0x400)
    virtual cINearerIntersectionQueryStrategy *GetNearer4c0000() = 0;           // 7: +0x14 (0x400 / 0x4c0000)
    virtual cINearerIntersectionQueryStrategy *GetNearer1440000() = 0;          // 8: +0x18 (0x400 / 0x1440000)
    virtual cINearerIntersectionQueryStrategy *GetNearer5440000() = 0;          // 9: +0x1c (0x400 / 0x5440000)
    virtual cINearerIntersectionQueryStrategy *GetGroundOrHiddenFloorObject() = 0; // 10: +0x44 (0x400 required)
    virtual cINearerIntersectionQueryStrategy *GetNearer4400000() = 0;          // 11: +0x20 (0x400 / 0x4400000)
    virtual cINearerIntersectionQueryStrategy *GetNearer5400000() = 0;          // 12: +0x24 (0x400 / 0x5400000)
    virtual cINearerIntersectionQueryStrategy *GetNearer20000000() = 0;         // 13: +0x28 (0x400 / 0x20000000)
    virtual cINearerIntersectionQueryStrategy *GetNearer80000() = 0;            // 14: +0x2c (0x400 / 0x80000)
    virtual cINearerIntersectionQueryStrategy *GetAny800000() = 0;              // 15: +0x30 (0 / 0x800000)
    virtual cINearerIntersectionQueryStrategy *GetNearer1000000() = 0;          // 16: +0x34 (0x400 / 0x1000000)
    virtual cINearerIntersectionQueryStrategy *GetNearer2000000() = 0;          // 17: +0x38 (0x400 / 0x2000000)
    virtual cINearerIntersectionQueryStrategy *GetAny10000000() = 0;            // 18: +0x3c (0 / 0x10000000)
    virtual cINearerIntersectionQueryStrategy *GetAny80000() = 0;               // 19: +0x40 (0 / 0x80000)
    virtual cIVisibilityQueryFilter *GetShadowViewerFilter() = 0;               // 20: +0x4c
    virtual ~cIQueryStrategyManager() = default;                                // 21 (deleting)
};

// cQueryStrategyManager (vtable 0xdb56d0, 22 slots; 0x50 bytes).
class cQueryStrategyManager : public cIQueryStrategyManager {
public:
    static constexpr uint32_t kClassId = 0x4988a36a;
    static constexpr uint32_t kIid = 0x6988a371;

    cQueryStrategyManager(); // 0x2c0300
    ~cQueryStrategyManager() noexcept override; // 0x2c0a10; deleting 0x2c0c00 (slot 21)
    cQueryStrategyManager(const cQueryStrategyManager &) = delete;
    cQueryStrategyManager &operator=(const cQueryStrategyManager &) = delete;

    static cQueryStrategyManager *__cdecl Create(); // 0x2c1010: new 0x50, the constructor

    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0x2c10f0
    uint32_t AddRef() override;                             // 1: 0x148fb0
    uint32_t Release() override;                            // 2: 0x2c1190

    // 3-20: the getters (folded bodies, each a member load verified with other classes: 0x46390, 0x145520, 0x145770,
    // 0x149cf0, 0x149d00, 0x148ba0, 0x147d00, 0x1674d0, 0x15e550, 0x15e970, 0x15f390, 0x147770, 0x1457d0, 0x147800,
    // 0x1694c0, 0x1674b0, 0x1674c0, 0x169f60).
    cINearerIntersectionQueryStrategy *GetNearer400() override;
    cINearerIntersectionQueryStrategy *GetWallOrRoofOrVisibleFloor() override;
    cINearerIntersectionQueryStrategy *GetNearer440000() override;
    cINearerIntersectionQueryStrategy *GetNearer400Excluding760104() override;
    cINearerIntersectionQueryStrategy *GetNearer4c0000() override;
    cINearerIntersectionQueryStrategy *GetNearer1440000() override;
    cINearerIntersectionQueryStrategy *GetNearer5440000() override;
    cINearerIntersectionQueryStrategy *GetGroundOrHiddenFloorObject() override;
    cINearerIntersectionQueryStrategy *GetNearer4400000() override;
    cINearerIntersectionQueryStrategy *GetNearer5400000() override;
    cINearerIntersectionQueryStrategy *GetNearer20000000() override;
    cINearerIntersectionQueryStrategy *GetNearer80000() override;
    cINearerIntersectionQueryStrategy *GetAny800000() override;
    cINearerIntersectionQueryStrategy *GetNearer1000000() override;
    cINearerIntersectionQueryStrategy *GetNearer2000000() override;
    cINearerIntersectionQueryStrategy *GetAny10000000() override;
    cINearerIntersectionQueryStrategy *GetAny80000() override;
    cIVisibilityQueryFilter *GetShadowViewerFilter() override;

    uint32_t mRefCount = 0;                                                    // +4
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer400;             // +0x08
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer440000;          // +0x0c
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer400Excluding760104; // +0x10
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer4c0000;         // +0x14
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer1440000;        // +0x18
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer5440000;        // +0x1c
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer4400000;        // +0x20
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer5400000;        // +0x24
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer20000000;       // +0x28
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer80000;          // +0x2c
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mAny800000;            // +0x30
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer1000000;        // +0x34
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mNearer2000000;        // +0x38
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mAny10000000;          // +0x3c
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mAny80000;             // +0x40
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mGroundOrHiddenFloorObject; // +0x44
    cRZAutoRefCount<cINearerIntersectionQueryStrategy> mWallOrRoofOrVisibleFloor;  // +0x48
    cRZAutoRefCount<cIVisibilityQueryFilter> mShadowViewerFilter;             // +0x4c
};
static_assert(sizeof(cQueryStrategyManager) == 0x50, "the size the factory allocates");
static_assert(offsetof(cQueryStrategyManager, mRefCount) == 0x4, "mRefCount");
static_assert(offsetof(cQueryStrategyManager, mNearer400) == 0x8, "mNearer400");
static_assert(offsetof(cQueryStrategyManager, mAny80000) == 0x40, "mAny80000");
static_assert(offsetof(cQueryStrategyManager, mGroundOrHiddenFloorObject) == 0x44, "mGroundOrHiddenFloorObject");
static_assert(offsetof(cQueryStrategyManager, mWallOrRoofOrVisibleFloor) == 0x48, "mWallOrRoofOrVisibleFloor");
static_assert(offsetof(cQueryStrategyManager, mShadowViewerFilter) == 0x4c, "mShadowViewerFilter");

// Tests' entry points.
struct cQueryStrategyManagerAdapters {
    static cQueryStrategyManager *__fastcall Construct(void *memory, void *edx); // 0x2c0300 (tests; not hooked)
};

} // namespace nTSSG
