#pragma once
// nTSSG::c3DUIManager (lane 261127s; docs/subsystems/scenegraph/ntssg-3d-ui-manager.md): the scene graph's "3D UI"
// (framework interface 0x2c9a6250; cTSSGSystem keeps it at +0x100). Two things: props, one arched tube per record
// (a cubic Bezier from a start to an end point, raised by an angle) built into one mesh under a "Props" layer node, and
// an overlay, a rounded screen rectangle unprojected into the scene and fanned out to the neighbourhood's far corners.
// RVAs 1.18.0.187; all /O2.
//
// Layout (0x3c, operator new): cI3DUIManager +0 (vtable 0xdbbd44, 13 slots), cIGZMessageTarget2 +4 (0xdbbd7c).
//
// Standalone shape (docs/standalone-shape.md): the director's factory 0x37ab30 is hooked and is the only constructor
// call (constructor 0x378a70, destructor 0x378b90, deleting destructor 0x378c80), so every object carries our vtables;
// the slots, the constructor, the destructor and the geometry helpers are in effect through it.
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"
#include <string>
#include <vector>

namespace nGZSceneGraph {
class cIShape;
class cIShapeRefNode;
class cIIndexedMeshBuilder;
} // namespace nGZSceneGraph

namespace nTSSG {

// The interface (0x2c9a6250).
class cI3DUIManager : public cIGZUnknown {
public:
    virtual bool Init() = 0;       // 3
    virtual bool Shutdown() = 0;   // 4
    virtual void ClearProps() = 0; // 5
    virtual void BeginBuild() = 0; // 6
    // 7: a tube record from `start` to (endX, endY, endZ) bound to `material`.
    virtual void AddConstRec(const float *start, float endX, float endY, float endZ, const char *material, float radius,
                             uint32_t sides, uint32_t segments, float angle) = 0;
    virtual void BuildProps() = 0; // 8
    // 9: the overlay over the screen rectangle (x, y, w, h) with rounded corners of `radius` pixels.
    virtual void ShowOverlay(const float *centre, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
                             const char *material) = 0;
    virtual void HideOverlay() = 0;    // 10
    virtual bool IsBuilding() = 0;     // 11
    virtual ~cI3DUIManager() = default; // 12: the deleting destructor
};

// A counted pointer member: released (slot 2) at destruction when set, not cleared.
template <class T> struct UIRef {
    T *p = nullptr;
    UIRef() = default;
    UIRef(const UIRef &) = delete;
    UIRef &operator=(const UIRef &) = delete;
    ~UIRef()
    {
        if (p) p->Release(); // receiver: the held object (cIGZUnknown, slot 2)
    }
};

// A point of the overlay's vertex list (std::vector of 12-byte records).
struct UIVec3 {
    float x, y, z;
};
static_assert(sizeof(UIVec3) == 12);

// One tube record (0x44). Its copy (0x378960) and the range destroy (0x378610) are std::vector<ConstRec>'s.
struct ConstRec {
    int32_t index;        // +0x00 the vector's size when added (unused by the build, which numbers by position)
    float start[3];       // +0x04
    float end[3];         // +0x10
    std::string material; // +0x1c
    float radius;         // +0x34
    uint32_t sides;       // +0x38 ring vertices (the last repeats the first)
    uint32_t segments;    // +0x3c samples along the curve
    float angle;          // +0x40 the rise, degrees
};
static_assert(sizeof(ConstRec) == 0x44);
static_assert(offsetof(ConstRec, start) == 0x04 && offsetof(ConstRec, end) == 0x10 &&
              offsetof(ConstRec, material) == 0x1c && offsetof(ConstRec, radius) == 0x34 &&
              offsetof(ConstRec, sides) == 0x38 && offsetof(ConstRec, segments) == 0x3c &&
              offsetof(ConstRec, angle) == 0x40);

class c3DUIManager : public cI3DUIManager, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kIid = 0x2c9a6250;
    static constexpr uint32_t kIidMessage = 0x65297976; // DoMessage's QueryInterface

    c3DUIManager();           // 0x378a70
    ~c3DUIManager() override; // 0x378b90; deleting 0x378c80
    static c3DUIManager *__cdecl Create();                            // 0x37ab30: null on failure
    static c3DUIManager *__fastcall Construct(void *memory, void *); // the tests' way to the constructor

    bool QueryInterface(uint32_t iid, void **out) override; // 0: 0x37abd0 (iids 1 and kIid only)
    uint32_t AddRef() override;                             // 1: shared (++mRefCount)
    uint32_t Release() override;                            // 2: shared (deletes through slot 12)

    // Face +4, slot 3: 0x37a590 (ret 4): false for null; else the message's QueryInterface(0x65297976) result (the
    // face got is released at once).
    bool DoMessage(void *message) override;

    bool Init() override;       // 0x37aba0: once: the message ids registered; true
    bool Shutdown() override;   // 0x37ac50: when started: both nodes emptied and dropped, unregistered; true
    void ClearProps() override; // 0x37a390: the records dropped; the props shape's part 0 removed when it has one
    void BeginBuild() override; // 0x379780: building, the vertex base 0, ClearProps
    // 0x3795c0 (ret 0x24): a record appended (index = the count before it).
    void AddConstRec(const float *start, float endX, float endY, float endZ, const char *material, float radius,
                     uint32_t sides, uint32_t segments, float angle) override;
    // 0x37a610: building cleared; the props node and shape made when missing; every record's tube built into one
    // indexed mesh in a new geometry node, which becomes the shape's part 0; record i's material bound to "subset<i>".
    void BuildProps() override;
    // 0x378ca0 (ret 0x1c): the overlay: the old one hidden, the rectangle's centre and its four rounded corners
    // unprojected through the viewer's viewport, fanned around the centre, plus two triangles to the neighbourhood's
    // far corners; the overlay node (layer tag 999) and shape made when missing; "subset0" bound to `material`.
    void ShowOverlay(const float *centre, int32_t x, int32_t y, int32_t w, int32_t h, int32_t radius,
                     const char *material) override;
    void HideOverlay() override; // 0x37ac10: when the overlay shape has a part, part 0 removed and shown cleared
    bool IsBuilding() override;  // shared_vf_16db30: mBuilding

    // 0x37a3f0 (stdcall, ret 0xc): the two inner control points of a record's curve.
    static void __stdcall ControlPoints(const ConstRec *record, float *first, float *second);
    // 0x3797a0 (ret 0x24): one tube into `builder` (group "subset<index>"), mVertexBase advanced.
    void Tube(int32_t index, const float *p0, const float *p1, const float *p2, const float *p3, float radius,
              uint32_t sides, uint32_t segments, nGZSceneGraph::cIIndexedMeshBuilder *builder);
    // 0x37a910 (cdecl): 13 points of a quarter circle (radius r) about `corner`, kind 0/1/2/4 its start angle (0,
    // pi/2, pi, 3pi/2; other kinds start at angle 0 about the origin), unprojected through `matrix` onto out.
    static void __cdecl CornerArc(const float *corner, float r, uint32_t kind, const float *matrix,
                                  std::vector<UIVec3> *out);

    uint32_t mRefCount = 0;                               // +0x08
    MessageIdSet mMessageIds;                       // +0x0c (nothing adds to it)
    uint8_t mBuilding = 0;                                // +0x14
    uint8_t mStarted = 0;                                 // +0x15
    uint32_t mVertexBase = 0;                             // +0x18 the next tube's first vertex
    uint8_t mOverlayShown = 0;                            // +0x1c
    std::vector<ConstRec> mRecords;                       // +0x20
    UIRef<nGZSceneGraph::cIShapeRefNode> mPropsNode;      // +0x2c
    UIRef<nGZSceneGraph::cIShape> mPropsShape;            // +0x30
    UIRef<nGZSceneGraph::cIShapeRefNode> mOverlayNode;    // +0x34
    UIRef<nGZSceneGraph::cIShape> mOverlayShape;          // +0x38
};
static_assert(offsetof(c3DUIManager, mRefCount) == 0x08 && offsetof(c3DUIManager, mMessageIds) == 0x0c &&
              offsetof(c3DUIManager, mBuilding) == 0x14 && offsetof(c3DUIManager, mStarted) == 0x15 &&
              offsetof(c3DUIManager, mVertexBase) == 0x18 && offsetof(c3DUIManager, mOverlayShown) == 0x1c &&
              offsetof(c3DUIManager, mRecords) == 0x20 && offsetof(c3DUIManager, mPropsNode) == 0x2c &&
              offsetof(c3DUIManager, mPropsShape) == 0x30 && offsetof(c3DUIManager, mOverlayNode) == 0x34 &&
              offsetof(c3DUIManager, mOverlayShape) == 0x38,
              "c3DUIManager layout");
static_assert(sizeof(c3DUIManager) == 0x3c, "c3DUIManager size");

} // namespace nTSSG
