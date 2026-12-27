#pragma once
// A floor's reflection camera under the scene (nTSSG::cFloor::ShowReflection's two helpers).
#include "game/owned.h"
#include "sg/SGNodeInterfaces.h"

#include <cstdint>

// The world's up axis (0, 0, 1) as the image keeps it; the floor's mirror plane takes it as its normal.
TS2_OWNED_STATIC(float, 100c870)[3];

namespace nTSSG {

class cIFloor;

// What a floor's reflection camera draws (vtable 0xdbdfbc, 0xc bytes): the nodes whose position lies between the
// elevation of its level and of the level above, both sampled at the middle of the lot.
class cFloorReflectionVisibilityQueryFilter : public nGZSceneGraph::cIVisibilityQueryFilter {
public:
    static constexpr uint32_t kQueryIid = 0x0c3a3060; // the one id QueryInterface answers

    explicit cFloorReflectionVisibilityQueryFilter(int32_t level) : mLevel(level) {} // 0x3adb60

    bool QueryInterface(uint32_t iid, void **out) override; // 0x3adef0
    uint32_t AddRef() override { return ++mRefCount; }
    uint32_t Release() override;                                              // 0x3adf20
    bool Accept(nGZSceneGraph::cIBoundedNode *node, void *viewer) override; // 0x3ae1f0

private:
    int32_t mLevel;
    uint32_t mRefCount = 0;
};
static_assert(sizeof(cFloorReflectionVisibilityQueryFilter) == 0xc, "cFloorReflectionVisibilityQueryFilter size");

// The original entry points, for the hook table.
struct cFloorReflectionVisibilityQueryFilterAdapters {
    static cFloorReflectionVisibilityQueryFilter *__fastcall Construct(void *self, void *, int32_t level);
    static bool __fastcall QueryInterface(cFloorReflectionVisibilityQueryFilter *self, void *, uint32_t iid, void **out);
    static uint32_t __fastcall Release(cFloorReflectionVisibilityQueryFilter *self, void *);
    static bool __fastcall Accept(cFloorReflectionVisibilityQueryFilter *self, void *,
                                  nGZSceneGraph::cIBoundedNode *node, void *viewer);
};

// 0x3adc60: readies the floor's reflection camera: the visibility filter for the floor's level and, when the floor's
// node has a shape, the mirror plane at the level's elevation. The floor must have a camera.
void __cdecl SetUpReflectionCamera(cIFloor *floor);
// 0x3adb80: sets the floor's reflection camera up, then puts it under the scene manager's scene, tagged
// "@@ReflectionCamera@@". Nothing past the setup without a scene.
void __cdecl AttachReflectionCamera(cIFloor *floor);
// 0x3ade70: takes the floor's reflection camera out of its parent.
void __cdecl DetachReflectionCamera(cIFloor *floor);

} // namespace nTSSG
