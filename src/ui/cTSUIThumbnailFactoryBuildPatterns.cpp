// The build thumbnails that show a pattern on a square: floors, walls, roofs and terrain paints.
#include "misc/UtilitiesE.h" // GetCachedQueriedObject
#include "rz/cRZString.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"
#include "sg/cTangentSpaceBuilder.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSCustomContentSupportProducts.h" // cIContentProduct and the products' interface ids
#include "ui/cTSUIThumbnailFactoryBuild.h"
#include "ui/cTSUIThumbnailFactoryBuildScene.h"

using namespace thumbscene;
using math::Quaternion;
using nGZSceneGraph::cIMaterialDefinition;
using nGZSceneGraph::cIMaterialManager;
using nGZSceneGraph::cITangentSpaceBuilder;
using nGZSceneGraph::ShapeMaterialHandle;

namespace {

constexpr char kRoofMaterialName[] = "RoofTopThumbnail";
constexpr char kTerrainMaterialName[] = "terrrain_pattern_thumbnail"; // the game's spelling
constexpr char kWallMaskMaterial[] = "wallSolid_mask";

constexpr uint32_t kReplaceMaterial = 2; // AddMaterial's flag

// The whole of a pattern's texture, its top to the front.
constexpr CornerTexCoords kWholeTexture = {{1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}};

// A pattern lies flat, a quarter turn back from the viewer.
Quaternion PatternRotation() { return ViewRotation(Degrees(90.0f), Degrees(180.0f)); }

// The context's product as the interface `iid`; false without one.
template <class Product>
bool QueryProduct(cITSUIThumbnailFactoryContext *context, uint32_t iid, cRZAutoRefCount<Product> &out)
{
    auto *const product = static_cast<cIContentProduct *>(context->GetProduct());
    return product != nullptr && product->QueryInterface(iid, out.AsPPVoid());
}

} // namespace

namespace thumbscene {

uint32_t __cdecl MakeRoofMaterial(const char *name, const char *baseTexture, const char *normalMap, bool normalMapEnabled)
{
    cIMaterialManager *const materials = GetCachedQueriedObject();
    const uint32_t index = materials->FindOrLoad(name);
    materials->AddRefIndex(static_cast<int32_t>(index));
    const nGZSceneGraph::MaterialInfo info = materials->GetInfo(static_cast<int32_t>(index));
    cIMaterialDefinition *const material = static_cast<cIMaterialDefinition *>(info.material)->Clone();
    material->SetProperty("stdMatBaseTextureName", baseTexture);
    if (normalMap) {
        material->SetProperty("stdMatNormalMapTextureName", normalMap);
        material->SetProperty("stdMatNormalMapTextureEnabled", normalMapEnabled ? "true" : "false");
    }
    return materials->AddMaterial(material, kReplaceMaterial);
}

} // namespace thumbscene

bool cTSUIThumbnailFactoryFloorPattern::AddSubject(uint32_t, uint32_t)
{
    if (!mContext) return false;
    cRZAutoRefCount<cIPatternProduct> pattern;
    if (!QueryProduct(mContext.Get(), kPatternProductIid, pattern)) return false;
    LoadLightRig("UIFloorThumbnails");
    if (pattern->MaterialName() == nullptr) return false;

    GroupRef group;
    ShapeRef shape;
    GeometryRef geometry;
    MeshBuilderRef mesh;
    if (!CreateGroup(group) || !CreateShape(shape) || !CreateGeometry(geometry, mesh)) return false;
    BuildSquare(geometry.Get(), mesh.Get(), GroundSquare(0.5f, kWholeTexture));
    AddShape(group.Get(), shape.Get(), geometry.Get());
    shape->BindMaterial(pattern->MaterialName(), kSubsetName);

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = PatternRotation();
    SetModelRotation(&rotation.x);
    FrameModelFrom(1.0f);
    return true;
}

bool cTSUIThumbnailFactoryWallPattern::AddSubject(uint32_t, uint32_t)
{
    // The pattern three times side by side; once; and the corner of the mask's texture.
    constexpr float kMaskEdge = 0.999f;
    static constexpr CornerTexCoords kTexCoords[] = {
        {{3.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f}, {3.0f, 1.0f}},
        {{1.0f, 0.0f}, {0.0f, 0.0f}, {0.0f, 1.0f}, {1.0f, 1.0f}},
        {{1.0f, kMaskEdge}, {kMaskEdge, kMaskEdge}, {kMaskEdge, 1.0f}, {1.0f, 1.0f}},
    };

    if (!mContext) return false;
    cRZAutoRefCount<cIPatternProduct> pattern;
    if (!QueryProduct(mContext.Get(), kPatternProductIid, pattern)) return false;
    LoadLightRig("UIWallThumbnails");
    if (pattern->MaterialName() == nullptr) return false;

    GroupRef group;
    ShapeRef wall, mask;
    GeometryRef geometry;
    MeshBuilderRef mesh;
    if (!CreateGroup(group) || !CreateShape(wall) || !CreateShape(mask) || !CreateGeometry(geometry, mesh)) return false;
    Square square = GroundSquare(1.5f, kTexCoords[0]);
    square.texCoordSetCount = 3;
    BuildSquare(geometry.Get(), mesh.Get(), square);
    AddShape(group.Get(), wall.Get(), geometry.Get());
    wall->BindMaterial(pattern->MaterialName(), kSubsetName);
    AddShape(group.Get(), mask.Get(), geometry.Get());
    mask->BindMaterial(kWallMaskMaterial, kSubsetName);

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = PatternRotation();
    SetModelRotation(&rotation.x);
    FrameModelFrom(1.0f);
    return true;
}

bool cTSUIThumbnailFactoryRoofPattern::AddSubject(uint32_t instance, uint32_t)
{
    static constexpr CornerTexCoords kTexCoords = {{0.4f, 0.0f}, {0.6f, 0.0f}, {0.6f, 0.2f}, {0.4f, 0.2f}};

    cITSCatalog *const catalog = Catalog();
    if (catalog == nullptr) return false;
    auto *const pattern = static_cast<cIRoofPatternProduct *>(catalog->FindRoofPattern(instance, true));
    if (pattern == nullptr) return false;
    LoadLightRig("UIRoofThumbnails");
    if (pattern->TopTexture() == nullptr) return false;

    GroupRef group;
    ShapeRef shape;
    GeometryRef geometry;
    MeshBuilderRef mesh;
    if (!CreateGroup(group) || !CreateShape(shape) || !CreateGeometry(geometry, mesh)) return false;
    BuildSquare(geometry.Get(), mesh.Get(), GroundSquare(0.5f, kTexCoords));
    // The normal map needs the tangents.
    cRZAutoRefCount<cITangentSpaceBuilder> tangents;
    CreateObject(nGZSceneGraph::cTangentSpaceBuilder::kClassId, cITangentSpaceBuilder::kIid, tangents);
    geometry->AddPart(tangents.Get());
    tangents->AddName(kSubsetName);

    group->AddShape(shape.Get());
    const bool normalMapEnabled = pattern->IsTopNormalMapEnabled();
    const char *const normalMap = pattern->TopNormalMapTexture();
    const uint32_t material = MakeRoofMaterial(kRoofMaterialName, pattern->TopTexture(), normalMap, normalMapEnabled);
    const ShapeMaterialHandle heldMaterial(static_cast<int32_t>(material));
    shape->AddPart(geometry.Get(), 0);
    shape->BindMaterial(kRoofMaterialName, kSubsetName);

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = PatternRotation();
    SetModelRotation(&rotation.x);
    FrameModelFrom(1.0f);
    return true;
}

bool cTSUIThumbnailFactoryTerrainPattern::AddSubject(uint32_t, uint32_t)
{
    cRZAutoRefCount<cITSProductTerrainPaint> paint;
    if (!QueryProduct(mContext.Get(), kTerrainPaintProductIid, paint)) return false;
    LoadLightRig("UITerrainThumbnails");

    const cRZString materialName(kTerrainMaterialName);
    cRZAutoRefCount<cIMaterialDefinition> material;
    CreateObject(nGZSceneGraph::cMaterialDefinition::kClassId, cIMaterialDefinition::kIid, material);
    if (!material) return false;
    material->SetMaterialName(materialName.ToChar());
    material->SetMaterialType("TerrainToolThumbnail");
    material->SetProperty("paintTexture", paint->GetName());
    cIMaterialManager *const materials = GetCachedQueriedObject();
    if (materials == nullptr) return false;
    const ShapeMaterialHandle heldMaterial(
        static_cast<int32_t>(materials->AddMaterial(material.Get(), kReplaceMaterial)));

    GroupRef group;
    ShapeRef shape;
    GeometryRef geometry;
    MeshBuilderRef mesh;
    if (!CreateGroup(group) || !CreateShape(shape) || !CreateGeometry(geometry, mesh)) return false;
    BuildSquare(geometry.Get(), mesh.Get(), GroundSquare(0.5f, kWholeTexture));
    AddShape(group.Get(), shape.Get(), geometry.Get());
    shape->BindMaterial(materialName.ToChar(), kSubsetName);

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = PatternRotation();
    SetModelRotation(&rotation.x);
    FrameModelFrom(1.0f);
    return true;
}
