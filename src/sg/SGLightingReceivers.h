#pragma once
// The receivers the lighting and diffusion code calls by slot (lane 261110n; the table "Receivers the lighting code calls
// by slot" in docs/subsystems/scenegraph.md, LD1b, checked in the image). Each interface declares ONLY the slots that
// table gives; the slots before them are padding virtuals (vtable_detail::Pad<N>, game/vtable.h: N pure virtuals, the
// way VirtualCall puts a slot at its index), so the declared ones sit at the original's vtable index. Nothing derives
// from these but cIPortalNode (a view on the portal face): they are views on game objects, called through the object's
// own vtable, so a typed call compiles to the call the RawSlot<N, R> it replaces made. The bodies' RVAs are in the
// comments; `ret` is the callee's pop (tools/arity.py skips these classes: their base is not a src/ class).
//
// Slots of nTSSG::cTSObject (42, 101) are ifaces::cTSObject's (GetDefinitionKey, GetTileBytes), nTSWorld::cWorldDB's
// (69, 71) world/cWorldDB.h's, and the portal's light reference node is nGZSceneGraph::cILightRefNode (sg/cLightRefNode.h).
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "sg/SGNodeInterfaces.h"
#include "world/cWorldDB.h" // WorldPoint

#include <cstdint>
#include <cstring>

class cITSLotInfo; // ts/cTSLotInfo.h

namespace ifaces {
class cTSObject;
}

namespace nTSWorld {
struct WorldPoint;
} // namespace nTSWorld

namespace nTSSG {

class cISceneManager; // sg/cSceneManager.h
class cLightingManager;
class cILightMapManager; // sg/cLightMapManager.h

// nTSSG::cTSSGSystem (the primary face, vtable 0xdae264, 100 slots).
// nTSSG::cTSSGSystem slot 31: 0x255690, ret: stores 1 at the byte +0x3a8 (the neighbourhood light set's refresh requested).
class cITSSGSystemRefresh : public vtable_detail::Pad<31> {
public:
    virtual void RequestRefresh() = 0; // 31
};
// nTSSG::cTSWeatherInfo (vtable 0xdce268) as the light-set selector reads it.
class cITSWeatherInfoSky : public vtable_detail::Pad<17> {
public:
    virtual uint32_t GetSeason() = 0; // 17: 0x145520, +0x48 (0 spring .. 3 winter; ifaces::cITSWeatherInfo)
};
class cITSWeatherInfoKind : public padslots::PurePadAfter<cITSWeatherInfoSky, 17> {
public:
    virtual uint32_t GetWeatherKind() = 0; // 35: 0x255730 (folded), ret: +0x6c, 1 overcast
};
// cTSConfigurationChangeManager (cITSGlobals slot 22; vtable 0xeb9d14), slot 20: 0xcd6310, ret 0: its +0xc's +0x2c, the
// configuration targets' render strategy (cTSConfigTargets; set outside that class), told to invalidate when lights change.
class cITSConfigurationChangeTarget : public vtable_detail::Pad<20> {
public:
    virtual void *GetRenderStrategy() = 0; // 20
};
// The simulator object (the cell 0x10cc2ac of 0x20df9a, cITSGlobals slot 3's object; class not identified), slot 21: ret 0,
// the detail level (light map transitions are skipped from level 4 up).
class cITSSimulatorDetail : public vtable_detail::Pad<21> {
public:
    virtual int32_t GetDetailLevel() = 0; // 21
};
// The neighbourhood terrain (cTSSGSystem slot 40: its +0x84, nTSSG::cNHoodTerrain's interface 0xdb2fc0 at +8): the grid the
// sun shadow is built over. Slots 7 (0x2a0640), 8 (0x2a0410) and 9 (0x2a0330) read its +0x1c / +0x20 size and its point and
// normal arrays (x, y, out).
class cINHoodTerrainGrid : public vtable_detail::Pad<7> {
public:
    virtual void GetGridSize(uint32_t *width, uint32_t *height) = 0;        // 7
    virtual void GetPoint(uint32_t x, uint32_t y, float *out) = 0;          // 8: three floats, [2] the height
    virtual void GetNormal(uint32_t x, uint32_t y, float *out) = 0;         // 9: three floats (0.. checked in range)
};
class cITSSGSystemNHoodTerrain : public vtable_detail::Pad<40> {
public:
    virtual cINHoodTerrainGrid *GetNHoodTerrain() = 0; // 40: shared 0x238f10, ret: +0x84
};
// The scene graph's terrain (cTSSGSystem slot 39: shared 0x239670, ret: +0x80, nTSSG::cTerrain), slot 22 0x298090: the
// vertex normal of its grid at (x, y), three floats copied to `out` (which is handed back).
class cITerrainNormals : public padslots::PurePadAfter<cIGZUnknown, 19> {
public:
    virtual float *GetVertexNormal(float *out, int32_t row, int32_t column) = 0; // 22
};
class cITSSGSystemTerrain : public vtable_detail::Pad<39> {
public:
    virtual cITerrainNormals *GetTerrain() = 0; // 39: cITSSGSystem::GetTerrain (not AddRef'd)
};
// The game state controller (GetGameStateController): its slots 9 and 10 answer the lot info (the object at +0x18) to read
// and to write.
class cITSGameStateControllerLots : public vtable_detail::Pad<9> {
public:
    virtual ::cITSLotInfo *GetLotInfo() = 0;         // 9
    virtual ::cITSLotInfo *GetLotInfoForWrite() = 0; // 10
};
class cITSSGSystemSceneManager : public vtable_detail::Pad<33> {
public:
    virtual cISceneManager *GetSceneManager() = 0; // 33: 0x254bb0 (folded), ret: +0x68, the scene manager (nTSSG::cSceneManager)
};
class cITSSGSystemLightMapSlot : public padslots::PurePadAfter<cITSSGSystemSceneManager, 14> {
public:
    virtual cILightMapManager *GetLightMapManager() = 0; // 48: 0x24b3f0 (folded), ret: +0xa0, the light map manager
};
class cITSSGSystemManagers : public cITSSGSystemLightMapSlot {
public:
    virtual cLightingManager *GetLightingManager() = 0; // 49: 0x155e40 (folded), ret: +0xa4, the lighting manager
};
class cITerrainSnowManager; // sg/cTerrainSnowManager.h
class cITSSGSystemSnow : public padslots::PurePadAfter<cITSSGSystemManagers, 14> {
public:
    virtual cITerrainSnowManager *GetTerrainSnowManager() = 0; // 64: 0x255140 (folded), ret: +0xfc
};

// nTSSG::cLightingManager (sg/cLightingManager.h).
class cILightingManagerColor : public vtable_detail::Pad<29> {
public:
    // 29: 0x2d4e20: the current light set's colour at +0x174, returned by value through `rgb`.
    virtual void GetColor(float *rgb) = 0; // eax-ignored: the out pointer handed back
};

class cILightingManagerAmbient : public vtable_detail::Pad<33> {
public:
    // 33: 0x2df290, ret 8: the ambient image at x, y; false without one.
    virtual bool AmbientImageAt(const float *xy, float *out) = 0;
};

// nTSSG::cSceneManager (vtable 0xdb5344, 34 slots; sg/cSceneManager.h holds its layout).
class cISceneManagerScene : public vtable_detail::Pad<17> {
public:
    virtual nGZSceneGraph::cICompositionTreeNode *GetScene() = 0; // 17: 0x46390, ret: +8, the scene
};

// nTSSG::cObject's portal face (interface id 0xfa1c39ed, vtable 0xdb0534): a composition node (slots 0-60 are
// cICompositionTreeNode's, 54 its world transform) with, at 120, the owner object (slots 61-119 not declared).
class cIPortalNode : public padslots::PurePadAfter<nGZSceneGraph::cICompositionTreeNode, 59> {
public:
    // 120: shared_vf_2675ca (`sub ecx,[ecx-4]`, then 0x2675e0), ret: the owner object ([ecx-0xbc] after the adjustment),
    // the portal kind object (an nTSSG::cTSObject; its slots 42 and 101 are ifaces::cTSObject's).
    virtual ifaces::cTSObject *GetOwner() = 0;
};

// nTSWorld::cPartitionManager (the world's partitions; the placement service's +0x24).
class cIPartitionManager : public vtable_detail::Pad<80> {
public:
    // 80: GetRoomAtPosition (0x818640, ret 0xc): eax a partition chosen by 0x818680(a), its slot 14 with b at the position's quadrant
    // (0x7dd6c0); the callers keep the low word, the level at the position. `position` is a WorldPoint (PointAt
    // names the three words a caller holds).
    virtual uint32_t GetLevelAt(const nTSWorld::WorldPoint *position, uint32_t a, uint32_t b) = 0;
};

// nTSSG::cTSWeatherInfo (vtable 0xdce268) as the season manager reads it: its word getters, each with its setter at the
// next slot. The kinds' names are tentative (the bodies return the stored words).
class cITSWeatherInfoSeasonal : public vtable_detail::Pad<17> {
public:
    virtual uint32_t GetSeason() = 0; // 17: +0x48, 0 spring .. 3 winter
};
class cITSWeatherInfoKindsA : public padslots::PurePadAfter<cITSWeatherInfoSeasonal, 7> {
public:
    virtual uint32_t GetWeatherKindA() = 0; // 25: +0x58
};
class cITSWeatherInfoKindsB : public padslots::PurePadAfter<cITSWeatherInfoKindsA, 1> {
public:
    virtual uint32_t GetWeatherKindB() = 0; // 27: +0x5c
};
class cITSWeatherInfoPrecipitation : public padslots::PurePadAfter<cITSWeatherInfoKindsB, 1> {
public:
    virtual uint32_t GetPrecipitationIntensity() = 0; // 29: +0x60 (2 heavy snow; ifaces::cITSWeatherInfo's slot 29)
};
class cITSWeatherInfoPrecipitationKind : public padslots::PurePadAfter<cITSWeatherInfoPrecipitation, 1> {
public:
    virtual uint32_t GetPrecipitationKind() = 0; // 31: +0x64 (1 snow; ifaces::cITSWeatherInfo's slot 31; slot 30 is not called here)
};
class cITSWeatherInfoOvercast : public padslots::PurePadAfter<cITSWeatherInfoPrecipitationKind, 3> {
public:
    virtual uint32_t GetOvercast() = 0; // 35: +0x6c, 1 overcast (cITSWeatherInfoKind::GetWeatherKind's slot)
};

// A scene object's model face as the season manager drives it (cTSObject's slots 78 to 124; the object's own vtable).
class cITSObjectModelFace : public vtable_detail::Pad<78> {
public:
    virtual bool SwapModel(const char *name, uint32_t one) = 0; // 78: 0x5434d0, ret 8
    virtual void SetSnowTexture(const char *name) = 0;           // 79: ret 4
    virtual void SetSeasonTexture(const char *name) = 0;         // 80: 0x546060 (the season code passes the name only)
};
class cITSObjectModelBinding : public padslots::PurePadAfter<cITSObjectModelFace, 23> {
public:
    // 104: binds a material to a subset of the model: material, subset, 1
    virtual void BindSubsetMaterial(const char *material, const char *subset, uint32_t one) = 0;
};
class cITSObjectModelKind : public padslots::PurePadAfter<cITSObjectModelBinding, 8> {
public:
    virtual uint32_t GetApplySeasonFlag() = 0; // 113: 0x530bc0's full eax (the original reads it as a byte; movzx) (ifaces::cTSObject::GetRugMaterialKind)
};
class cITSObjectModelName : public padslots::PurePadAfter<cITSObjectModelKind, 6> {
public:
    virtual void *GetModel() = 0; // 120: the object's model (null without one)
};
class cITSObjectModelNameText : public padslots::PurePadAfter<cITSObjectModelName, 3> {
public:
    virtual const char *GetModelName() = 0; // 124
};

// The WorldPoint a caller holds a position in (a float vector, a level-of-ground triple, the position a definition key
// gives): x, y, then the level word. The same words are passed on, not a copy.
inline const nTSWorld::WorldPoint *PointAt(const void *words) { return static_cast<const nTSWorld::WorldPoint *>(words); }

} // namespace nTSSG
