#pragma once
// What the build thumbnail factories (ui/cTSUIThumbnailFactoryBuild.h) make their small scenes from: named models, nodes
// to place them with, and a flat square to show a pattern on. x runs along a wall and z is up. RVAs are 1.18.0.187.
#include "compgeom/CompGeom.h" // Vec3
#include "gz/cRZAutoRefCount.h"
#include "misc/Quaternion.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/SGNodeInterfaces.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "ui/cTSUIThumbnailFactoryBuildProducts.h"

#include <cstdint>

class cIGZString;
class cITSCatalog;

namespace thumbscene {

using NodeRef = cRZAutoRefCount<nGZSceneGraph::cICompositionTreeNode>;
using GroupRef = cRZAutoRefCount<nGZSceneGraph::cIShapeRefNode>;
using ShapeRef = cRZAutoRefCount<nGZSceneGraph::cIShape>;
using GeometryRef = cRZAutoRefCount<nGZSceneGraph::cIGeometryNode>;
using MeshBuilderRef = cRZAutoRefCount<nGZSceneGraph::cIIndexedMeshBuilder>;

// The one subset every mesh here has.
constexpr char kSubsetName[] = "subset0";

template <class Iface> bool CreateObject(uint32_t classId, uint32_t iid, cRZAutoRefCount<Iface> &out)
{
    return static_cast<uint8_t>(GZCOM()->GetClassObject(classId, iid, out.AsPPVoid())) != 0;
}

// The build catalogue, or null while the game has none.
cITSCatalog *Catalog();

bool CreateGroup(GroupRef &group);
bool CreateShape(ShapeRef &shape);
// The geometry node, and the mesh builder that is to fill it, not yet part of it.
bool CreateGeometry(GeometryRef &geometry, MeshBuilderRef &mesh);

// The scene model called `name` in `model`, null when there is none or `name` is null. `product` may be null.
void FindModel(const char *name, buildproduct::cIProductText *product, NodeRef &model);

// Puts a node with a copy of `model` in `group`, at `position` and turned by `rotation` when there is one.
void AddCopy(nGZSceneGraph::cIShapeRefNode *group, nGZSceneGraph::cICompositionTreeNode *model,
             const nGZCompGeom::Vec3 &position, const math::Quaternion *rotation = nullptr);
// Puts `model` itself in `group`, at `position`.
void AddAt(nGZSceneGraph::cIShapeRefNode *group, nGZSceneGraph::cICompositionTreeNode *model,
           const nGZCompGeom::Vec3 &position);

constexpr float kPi = 3.14159265f;
constexpr float Degrees(float degrees) { return degrees * (kPi / 180.0f); }

math::Quaternion TurnAboutZ(float angle);
// How a model is shown: turned about the vertical, then tilted towards the viewer.
math::Quaternion ViewRotation(float tilt, float turn);

// ---- pattern squares ----

struct TexCoord {
    float u, v;
};
using CornerTexCoords = TexCoord[4];

// A flat four-cornered mesh, facing `normal`.
struct Square {
    nGZCompGeom::Vec3 corners[4];
    nGZCompGeom::Vec3 normal;
    bool reversed;                        // the group lists the corners last to first
    const CornerTexCoords *texCoordSets;
    uint32_t texCoordSetCount;
};
// Makes `mesh` a part of `geometry` and fills it with `square`.
void BuildSquare(nGZSceneGraph::cIGeometryNode *geometry, nGZSceneGraph::cIIndexedMeshBuilder *mesh,
                 const Square &square);
// A square of `halfSize` around the origin, facing up, with one texture coordinate set.
Square GroundSquare(float halfSize, const CornerTexCoords &texCoords);

// Shows `geometry` in `group` through `shape`, whose material is still to be bound.
void AddShape(nGZSceneGraph::cIShapeRefNode *group, nGZSceneGraph::cIShape *shape,
              nGZSceneGraph::cIGeometryNode *geometry);

// ---- parts of the products ----

// 0x732f7b (__cdecl): the low wall of a half wall in a group of its own, one tile long and 1.025 high. `*wall` is null
// when no group could be made, and an empty group when something after it could not.
void __cdecl MakeHalfWallPlate(nGZSceneGraph::cIShapeRefNode **wall);

// 0x7ffde0 (__cdecl): whether a roof type is one of the six from the mansard (6) to the diagonal tall gable (11):
// mansard, conical, dome, octagonal, diagonal gable and diagonal tall gable (nTSWorld, cWorldRoof.cpp's MakeRoof).
bool __cdecl IsMansardToDiagonalRoofType(int32_t roofType);

// 0x7379fe (__cdecl): a copy of the material `name` with the roof pattern's textures in it, added to the material
// manager in the place of the one it was copied from; its index. `normalMap` may be null, for no change to it.
uint32_t __cdecl MakeRoofMaterial(const char *name, const char *baseTexture, const char *normalMap,
                                  bool normalMapEnabled);

// The models of catalogue objects, by the names in their string set 0x85. All are __cdecl, and false when there is none.
bool __cdecl StairsPartModelName(uint32_t objectId, cIGZString *out);                           // 0x736fda
// The three parts of a flight; true without a top or a bottom part, whose names then stay empty.
bool __cdecl StairsModelNames(uint32_t stairsId, cIGZString *top, cIGZString *middle, cIGZString *bottom); // 0x736f56
bool __cdecl ObjectModelName(const char *objectName, cIGZString *out, uint32_t index);          // 0x7382da
// The mantle, and as far as the fireplace has them its hearth and the two models of its chimney top.
bool __cdecl FireplaceModelNames(uint32_t fireplaceId, cIGZString *mantle, cIGZString *hearth, cIGZString *chimneyTop,
                                 cIGZString *chimneyCap); // 0x7381b3

} // namespace thumbscene
