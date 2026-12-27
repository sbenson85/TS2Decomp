// What the roof tool shows of a roof while it is dragged out (src/ts/cTSUserToolRoof.h): a mesh of the roof's top at the
// height of the ground, and what it costs. Built for size, as the original is.
#include "ts/cTSUserToolRoof.h"

#include "compgeom/CompGeom.h"
#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h" // GZCOM
#include "sg/RoofFaces.h"
#include "sg/RoofImposterMesh.h"
#include "sg/SGUtilities.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/SgSystemService.h"
#include "sg/cSceneManager.h"
#include "sg/cTangentSpaceBuilder.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/cTSUserToolWallFloorIndicators.h"
#include "world/RoofGeometryHelpers.h"
#include "world/RoofPreview.h"
#include "world/WallPlacementShapes.h"
#include "world/WorldService.h"
#include "world/WorldTileMath.h"

#include <algorithm>
#include <cmath>
#include <vector>

using nGZCompGeom::NearlyEqual;
using nGZCompGeom::Vec3;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cITangentSpaceBuilder;
using nTSWorld::cBaseDiagonalRoof;
using wallplacement::Round;

namespace {

constexpr uint32_t kGeometryNodeClass = 0x7ba3838c;
constexpr uint32_t kIndexedMeshBuilderClass = 0x9bffc10d;

constexpr char kSubset[] = "subset0";
constexpr char kRoofMaterial[] = "RoofTop"; // the pattern of the lot's roofs

constexpr float kTwoPi = 6.2831855f;
constexpr uint32_t kFewestSegments = 48; // of a round roof; a larger one has one for every unit along its rim

// Normals. The slopes' are for a pitch of 45 degrees, whatever the roof's is: S along x or y, D along the diagonals.
constexpr float S = 0.70710677f;
constexpr float D = 0.57735026f;
constexpr Vec3 kUp{0.0f, 0.0f, 1.0f};
constexpr Vec3 kToMinX{-S, 0.0f, S};
constexpr Vec3 kToMaxX{S, 0.0f, S};
constexpr Vec3 kToMinY{0.0f, -S, S};
constexpr Vec3 kToMaxY{0.0f, S, S};

using Normals = std::vector<Vec3>;

struct Preview {
    cRZAutoRefCount<cIGeometryNode> node;
    cRZAutoRefCount<cIIndexedMeshBuilder> mesh;
};

// ORIGINAL-BUG: neither this (0x6a5760 and the places like it) nor what uses it checks the node and the mesh.
Preview MakePreview()
{
    Preview made;
    GZCOM()->GetClassObject(kGeometryNodeClass, cIGeometryNode::kIid, made.node.AsPPVoid());
    GZCOM()->GetClassObject(kIndexedMeshBuilderClass, cIIndexedMeshBuilder::kIid, made.mesh.AsPPVoid());
    made.node->AddPart(made.mesh.Get());
    return made;
}

// 0x6a8741: the setting that turns the tangents off.
bool AreTangentsSkipped() { return nGZSceneGraph::cGeometryNode::ReadBooleanSetting("skipTangentsInVertexData"); }

nTSSG::cISceneManager *SceneManager() { return static_cast<nTSSG::cISceneManager *>(nTSSG::GetCachedSceneManager()); }

float Diagonal(float width, float depth) { return std::sqrt(width * width + depth * depth); }

} // namespace

// ==== the shape in the scene ====

// 0x6a1ac4
void cTSUserToolRoof::ClearPreview()
{
    if (!mPreviewShape) return;
    nGZSceneGraph::cShapeLodInfo info;
    const auto *const filled = static_cast<const nGZSceneGraph::cShapeLodInfo *>(mPreviewShape->GetRenderInfo(&info));
    if (filled->mPartCount != 0) mPreviewShape->RemovePart(0);
}

// 0x6a2776
void cTSUserToolRoof::HidePreview()
{
    if (mPreviewRoot->GetParent()) SceneManager()->RemoveNodeFromFrame(mPreviewRoot.Get(), 0);
}

// 0x6a867f
void cTSUserToolRoof::ShowPreview()
{
    if (BuildPreview() && !mPreviewRoot->GetParent()) SceneManager()->AddNodeToFrame(mPreviewRoot.Get(), 0);
}

// 0x6a3f95
bool cTSUserToolRoof::BuildPreview()
{
    const bool isDiagonal = IsDiagonal(mKind);
    const bool hasArea = !NearlyEqual(mEnd.x, mStart.x) && !NearlyEqual(mEnd.y, mStart.y);
    if (!hasArea && !isDiagonal) return false;
    if (mDragMode != Mode::kBuild || mStart.level < 0) return false;

    LayerVertex start, end;
    worldmath::RoundPositionDown(&start.x, &mStart.x);
    worldmath::RoundPositionDown(&end.x, &mEnd.x);
    toolindicators::ShowRectangle(this, static_cast<int32_t>(end.x), static_cast<int32_t>(end.y),
                                  static_cast<int32_t>(start.x), static_cast<int32_t>(start.y), isDiagonal);
    if (!DrawShape()) return false;

    mCost = IsUndoCostSuppressed() ? 0 : PriceFor(RoofTypeFor(mDrawnKind, mStart, mEnd));
    toolindicators::ShowCost(this, mCost);
    if (UserToolBuyBuildHelpers::CanAfford(mCost)) return true;
    ShowErrorTooltip(false);
    return false;
}

bool cTSUserToolRoof::DrawShape()
{
    switch (mDrawnKind) {
    case Kind::kHalfGable: DrawHalfGable(false); return true;
    case Kind::kHalfHipped: DrawHalfHipped(); return true;
    case Kind::kTallGable: DrawGable(true, false); return true;
    case Kind::kGable: DrawGable(false, false); return true;
    case Kind::kHipped: DrawHipped(false); return true;
    case Kind::kMansard:
        if (RoofTypeFor(mDrawnKind, mStart, mEnd) == RoofType::kMansard) {
            DrawMansard();
        } else {
            DrawHipped(false);
        }
        return true;
    case Kind::kConical:
    case Kind::kConical2: DrawCone(); return true;
    case Kind::kDome: DrawDome(); return true;
    case Kind::kOctagonal:
    case Kind::kOctagonal2:
    case Kind::kOctagonal3: return DrawOctagon();
    case Kind::kDiagonalGable: return DrawDiagonalGable(RoofType::kDiagonalGable);
    case Kind::kDiagonalTallGable: return DrawDiagonalGable(RoofType::kDiagonalTallGable);
    case Kind::kDiagonalHipped: return DrawDiagonalHipped(RoofType::kDiagonalHipped);
    case Kind::kDiagonalHalfGable: return DrawDiagonalHalfGable(RoofType::kDiagonalHalfGable);
    case Kind::kDiagonalHalfHipped: return DrawDiagonalHalfHipped();
    case Kind::kGreenGreenhouse:
    case Kind::kMetalGreenhouse:
    case Kind::kWhiteGreenhouse: DrawGreenhouse(); return true;
    case Kind::kHippedPagoda: DrawHipped(true); return true;
    case Kind::kPagoda: DrawGable(false, true); return true;
    case Kind::kHalfPagoda: DrawHalfGable(true); return true;
    // ORIGINAL-BUG: 0x6a4245 and the three jumps after it have no use for the answer: an area that these cannot have is given a price.
    case Kind::kDiagonalHippedPagoda: DrawDiagonalHipped(RoofType::kDiagonalHippedPagoda); return true;
    case Kind::kDiagonalPagoda: DrawDiagonalGable(RoofType::kDiagonalPagoda); return true;
    case Kind::kDiagonalHalfPagoda: DrawDiagonalHalfGable(RoofType::kDiagonalHalfPagoda); return true;
    case Kind::kOctagonalPagoda: DrawOctagon(); return true;
    default: return false;
    }
}

template <class AddVertices, class AddFaces>
void cTSUserToolRoof::DrawSlopes(const std::vector<Vec3> &normals, AddVertices addVertices, AddFaces addFaces)
{
    ClearPreview();
    const Preview preview = MakePreview();
    cIIndexedMeshBuilder *const mesh = preview.mesh.Get();
    if (!AreTangentsSkipped()) {
        cRZAutoRefCount<cITangentSpaceBuilder> tangents;
        GZCOM()->GetClassObject(nGZSceneGraph::cTangentSpaceBuilder::kClassId, cITangentSpaceBuilder::kIid,
                                tangents.AsPPVoid());
        preview.node->AddPart(tangents.Get());
        tangents->AddName(kSubset);
    }
    mesh->Reset(false);
    addVertices(mesh);
    for (const Vec3 &normal : normals) mesh->AddNormal(&normal.x);
    roofpreview::AddTextureCorners(mesh);
    mesh->SetGroupName(kSubset);
    addFaces(mesh);
    mesh->Finish();
    mPreviewShape->AddPart(preview.node.Get(), 0);
    mPreviewShape->BindMaterial(kRoofMaterial, kSubset);
}

template <class Build> void cTSUserToolRoof::DrawRound(Build build)
{
    ClearPreview();
    const Preview preview = MakePreview();
    build(preview.mesh.Get());
    mPreviewShape->AddPart(preview.node.Get(), 0);
    nGZSceneGraph::BindNamedBuilderItems(kRoofMaterial, preview.node.Get(), mPreviewShape.Get());
}

// ==== straight roofs ====

cTSUserToolRoof::Grid cTSUserToolRoof::GridOf(const Area &area)
{
    return {static_cast<uint32_t>(area.Width()) * 2 + 1, static_cast<uint32_t>(area.Depth()) * 2 + 1};
}

// 0x6a55ab
void cTSUserToolRoof::DrawGable(bool isTall, bool isPagoda)
{
    const Area area = DragArea();
    const Grid grid = GridOf(area);
    const bool isRidgeAlongX = isTall ? area.Depth() > area.Width() : area.Width() >= area.Depth();
    std::vector<float> heights(grid.Vertices());
    if (isPagoda) {
        nTSWorld::BuildPagodaHeights(grid.xs, grid.ys, isRidgeAlongX, &heights, true, false);
    } else {
        nTSWorld::BuildGableHeights(grid.xs, grid.ys, isRidgeAlongX, &heights, false);
    }
    DrawSlopes(
        isRidgeAlongX ? Normals{kToMinY, kToMaxY} : Normals{kToMinX, kToMaxX},
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddStraightVertices(&heights, mesh, grid.xs, grid.ys, area.minX, area.minY, 0.0f, 0.0f, 0.0f,
                                              mPitch);
        },
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddGableFaces(&heights, mesh, grid.xs, grid.ys, isRidgeAlongX, isTall, 0, 0, isPagoda);
        });
}

// 0x6a5b5a: it rises the way it is dragged.
void cTSUserToolRoof::DrawHalfGable(bool isPagoda)
{
    const Area area = DragArea();
    const Grid grid = GridOf(area);
    const bool risesX = mEnd.x - mStart.x > 0.0f;
    const bool risesY = mEnd.y - mStart.y > 0.0f;
    const bool isRidgeAlongX = area.Width() >= area.Depth();
    std::vector<float> heights(grid.Vertices());
    if (isPagoda) {
        nTSWorld::BuildHalfPagodaHeights(grid.xs, grid.ys, isRidgeAlongX, &heights, risesX, risesY, true, false);
    } else {
        nTSWorld::BuildHalfGableHeights(grid.xs, grid.ys, isRidgeAlongX, &heights, risesX, risesY, false);
    }
    const Vec3 normal = isRidgeAlongX ? (risesY ? kToMinY : kToMaxY) : (risesX ? kToMinX : kToMaxX);
    DrawSlopes(
        Normals{normal},
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddStraightVertices(&heights, mesh, grid.xs, grid.ys, area.minX, area.minY, 0.0f, 0.0f, 0.0f,
                                              mPitch);
        },
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddHalfGableFaces(&heights, mesh, grid.xs, grid.ys, isRidgeAlongX, 0, 0, isPagoda, risesX,
                                            risesY);
        });
}

// 0x6a5f2d
void cTSUserToolRoof::DrawHalfHipped()
{
    const Area area = DragArea();
    const Grid grid = GridOf(area);
    const bool risesX = mEnd.x - mStart.x > 0.0f;
    const bool risesY = mEnd.y - mStart.y > 0.0f;
    const bool isAlongX = area.Depth() > area.Width();
    std::vector<float> heights(grid.Vertices());
    roofpreview::BuildHalfHipHeights(grid.xs, grid.ys, isAlongX, &heights, risesX, risesY);
    DrawSlopes(
        Normals{kToMinY, kToMaxY, kToMinX, kToMaxX},
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddStraightVertices(&heights, mesh, grid.xs, grid.ys, area.minX, area.minY, 0.0f, 0.0f, 0.0f,
                                              0.0f);
        },
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddHalfHippedFaces(&heights, mesh, grid.xs, grid.ys, isAlongX, risesX, risesY, 0, 0);
        });
}

// 0x6a6553
void cTSUserToolRoof::DrawHipped(bool isPagoda)
{
    const Area area = DragArea();
    const Grid grid = GridOf(area);
    std::vector<float> heights(grid.Vertices());
    if (isPagoda) {
        roofpreview::BuildHippedPagodaHeights(grid.xs, grid.ys, 0, &heights);
    } else {
        roofpreview::BuildHipHeights(grid.xs, grid.ys, 0, &heights);
    }
    DrawSlopes(
        Normals{kToMinY, kToMaxY, kToMinX, kToMaxX},
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddStraightVertices(&heights, mesh, grid.xs, grid.ys, area.minX, area.minY, 0.0f, 0.0f, 0.0f,
                                              mPitch);
        },
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddHippedFaces(&heights, mesh, grid.xs, grid.ys, 0, 0, isPagoda);
        });
}

// 0x6a68fb
void cTSUserToolRoof::DrawMansard()
{
    const Area area = DragArea();
    const Grid grid = GridOf(area);
    std::vector<float> heights(grid.Vertices());
    roofgeometry::BuildMansardHeights(grid.xs, grid.ys, &heights);
    DrawSlopes(
        Normals{kToMinY, kToMinX, kToMaxY, kToMaxX, kUp},
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddStraightVertices(&heights, mesh, grid.xs, grid.ys, area.minX, area.minY, 0.0f, 0.0f, 0.0f,
                                              0.0f);
        },
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddMansardFaces(&heights, mesh, grid.xs, grid.ys, 0, 0);
        });
}

// 0x6a5980
void cTSUserToolRoof::DrawGreenhouse()
{
    ClearPreview();
    const Preview preview = MakePreview();
    const Area area = DragArea();
    preview.mesh->Reset(false);
    preview.mesh->SetGroupName(kSubset);
    nTSSG::ImposterRoof::DrawFlatBox(preview.mesh.Get(), area.minX, area.minY, area.maxX, area.maxY);
    preview.mesh->Finish();
    mPreviewShape->AddPart(preview.node.Get(), 0);
    mPreviewShape->BindMaterial(nTSSG::GreenhousePreviewMaterialName(static_cast<int32_t>(mDrawnKind)), kSubset);
}

// ==== round roofs, which only a square area can have ====

bool cTSUserToolRoof::Area::IsSquare() const { return Width() >= 1.0f && Depth() >= 1.0f && Width() == Depth(); }

uint32_t cTSUserToolRoof::SegmentsOf(float radius)
{
    return std::max(kFewestSegments, static_cast<uint32_t>(std::ceil(radius * kTwoPi)));
}

// 0x6a44a5
void cTSUserToolRoof::DrawCone()
{
    const Area area = DragArea();
    if (!area.IsSquare()) return;
    const float radius = Diagonal(area.Width(), area.Depth()) * 0.5f;
    DrawRound([&](cIIndexedMeshBuilder *mesh) {
        roofgeometry::BuildCone(radius, mPitch * radius, mesh, area.CentreX(), area.CentreY(), 0.0f, SegmentsOf(radius),
                                mPitch);
    });
}

// 0x6a62e2
void cTSUserToolRoof::DrawDome()
{
    const Area area = DragArea();
    if (!area.IsSquare()) return;
    const float radius = Diagonal(area.Width(), area.Depth()) * 0.5f;
    DrawRound([&](cIIndexedMeshBuilder *mesh) {
        roofgeometry::BuildDome(radius, mesh, area.CentreX(), area.CentreY(), 0.0f, SegmentsOf(radius));
    });
}

// 0x6a6c9c: it reaches a tile over the area on every side, and has to stay on the lot with it.
bool cTSUserToolRoof::DrawOctagon()
{
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    const Area area = DragArea();
    // ORIGINAL-BUG: 0x6a6da3 compares the depth with the lot's width too.
    if (Round(area.minX) <= 0 || Round(area.minY) <= 0 || Round(area.maxX) > world->GetWidth() ||
        Round(area.maxY) > world->GetWidth()) {
        return false;
    }
    if (!area.IsSquare()) return false;
    const float width = area.Width() + 2.0f;
    const float depth = area.Depth() + 2.0f;
    DrawRound([&](cIIndexedMeshBuilder *mesh) {
        roofgeometry::BuildOctagon(mPitch * Diagonal(width, depth) * 0.5f, width, mesh, area.CentreX(), area.CentreY(),
                                   0.0f);
    });
    return true;
}

// ==== diagonal roofs ====

// The roof itself without its eaves, for its corners and heights; null when no diamond fits between the drag's corners.
cTSUserToolRoof::DiagonalRoof cTSUserToolRoof::MakeDiagonalPreview(RoofType type)
{
    float x0, y0, x1, y1;
    nTSWorld::OrderRoofCorners(&mStart.x, &mEnd.x, &x0, &y0, &x1, &y1);
    if (!roofgeometry::IsDiamond(static_cast<uint32_t>(x0), static_cast<uint32_t>(x1), static_cast<uint32_t>(y0),
                                 static_cast<uint32_t>(y1))) {
        return DiagonalRoof();
    }
    DiagonalRoof roof = MakeDiagonalRoof(type, mStart, mEnd);
    roof->RemoveEaves();
    roof->BuildHeights();
    return roof;
}

template <class AddFaces>
void cTSUserToolRoof::DrawDiagonalSlopes(const cBaseDiagonalRoof &roof, float pitch, const std::vector<Vec3> &normals,
                                         AddFaces addFaces)
{
    const Grid grid{static_cast<uint32_t>(roof.XVertexCount()), static_cast<uint32_t>(roof.YVertexCount())};
    DrawSlopes(
        normals,
        [&](cIIndexedMeshBuilder *mesh) {
            roofgeometry::AddDiagonalVertices(&roof, &roof.mHeights, mesh, grid.xs, grid.ys, 0.0f, 0.0f, 0.0f, pitch);
        },
        [&](cIIndexedMeshBuilder *mesh) { addFaces(mesh, grid); });
}

// 0x6a4732
bool cTSUserToolRoof::DrawDiagonalGable(RoofType type)
{
    const DiagonalRoof roof = MakeDiagonalPreview(type);
    if (!roof) return false;
    const bool isRidgeAlongU = roof->mRidgeAlongX != 0;
    DrawDiagonalSlopes(*roof.Get(), mPitch, isRidgeAlongU ? Normals{{D, -D, D}, {-D, D, D}} : Normals{{-D, -D, D}, {D, D, D}},
                       [&](cIIndexedMeshBuilder *mesh, const Grid &grid) {
                           roofgeometry::AddGableFaces(&roof->mHeights, mesh, grid.xs, grid.ys, isRidgeAlongU,
                                                       type == RoofType::kDiagonalTallGable, 0, 0,
                                                       type == RoofType::kDiagonalPagoda);
                       });
    return true;
}

// 0x6a4b1b
bool cTSUserToolRoof::DrawDiagonalHalfGable(RoofType type)
{
    const DiagonalRoof roof = MakeDiagonalPreview(type);
    if (!roof) return false;
    const bool isRidgeAlongU = roof->mRidgeAlongX != 0;
    const bool risesU = roof->mNoEavesX != 0;
    const bool risesV = roof->mNoEavesY != 0;
    // ORIGINAL-BUG: 0x6a4d8d has S, a straight slope's, in the last of the normals along the ridge.
    const Vec3 normal = isRidgeAlongU ? (risesV ? Vec3{D, -D, D} : Vec3{-D, S, D})
                                      : (risesU ? Vec3{-D, -D, D} : Vec3{D, D, D});
    DrawDiagonalSlopes(*roof.Get(), mPitch, Normals{normal}, [&](cIIndexedMeshBuilder *mesh, const Grid &grid) {
        roofgeometry::AddHalfGableFaces(&roof->mHeights, mesh, grid.xs, grid.ys, isRidgeAlongU, 0, 0,
                                        type == RoofType::kDiagonalHalfPagoda, risesU, risesV);
    });
    return true;
}

// 0x6a4e77
bool cTSUserToolRoof::DrawDiagonalHalfHipped()
{
    const DiagonalRoof roof = MakeDiagonalPreview(RoofType::kDiagonalHalfHipped);
    if (!roof) return false;
    DrawDiagonalSlopes(*roof.Get(), 0.0f, Normals{{D, -D, D}, {-D, D, D}, {-D, -D, D}, {D, D, D}},
                       [&](cIIndexedMeshBuilder *mesh, const Grid &grid) {
                           roofgeometry::AddHalfHippedFaces(&roof->mHeights, mesh, grid.xs, grid.ys, roof->mRidgeAlongX,
                                                            roof->mNoEavesX != 0, roof->mNoEavesY != 0, 0, 0);
                       });
    return true;
}

// 0x6a51e1
bool cTSUserToolRoof::DrawDiagonalHipped(RoofType type)
{
    const DiagonalRoof roof = MakeDiagonalPreview(type);
    if (!roof) return false;
    DrawDiagonalSlopes(*roof.Get(), mPitch, Normals{{D, -D, D}, {-D, D, D}, {-D, -D, D}, {D, D, D}},
                       [&](cIIndexedMeshBuilder *mesh, const Grid &grid) {
                           roofgeometry::AddHippedFaces(&roof->mHeights, mesh, grid.xs, grid.ys, 0, 0,
                                                        type == RoofType::kDiagonalHippedPagoda);
                       });
    return true;
}
