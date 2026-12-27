// The build thumbnails made of models: awnings, dormers, fences, fence arches, fireplaces and stairs.
#include "game/vtable.h" // As
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/cRZString.h"
#include "simantics/cTSBehavior.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cTSUIThumbnailFactoryBuild.h"
#include "ui/cTSUIThumbnailFactoryBuildScene.h"

#include "ifaces/cITSObjectDefinition.h"

using namespace thumbscene;
using buildproduct::AwningProduct;
using buildproduct::FenceArchProduct;
using buildproduct::FenceProduct;
using buildproduct::FireplaceProduct;
using buildproduct::HalfWallProduct;
using buildproduct::ModularStairsProduct;
using buildproduct::RoofProduct;
using math::Quaternion;
using nGZCompGeom::Vec3;

namespace {

constexpr Vec3 kOrigin = {0.0f, 0.0f, 0.0f};
constexpr Vec3 kNextTile = {1.0f, 0.0f, 0.0f};

constexpr uint32_t kModelNameStrings = 0x85; // the string set of an object's model names

// The object whose strings name the models: for a tile of a multi-tile object, its lead tile.
cITSObjectSelector *ModelOwner(cITSObjectFolder *folder, void *object)
{
    void *const lead = folder->FindLeadContained(object);
    return static_cast<cITSObjectSelector *>(lead ? lead : object);
}

cITSObjectFolder *ObjectFolder()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? As<cITSObjectFolder>(globals->GetObjectDefTable()) : nullptr;
}

} // namespace

namespace thumbscene {

bool __cdecl IsMansardToDiagonalRoofType(int32_t roofType) { return roofType >= 6 && roofType <= 11; }

bool __cdecl StairsPartModelName(uint32_t objectId, cIGZString *out)
{
    // The definition's field 0xcc, where an object's model names start in its list (0x736fda uses the one 3 after it).
    constexpr uint32_t kFirstModelNameField = 0xcc;

    cITSObjectFolder *const folder = ObjectFolder();
    if (folder == nullptr) return false;
    void *const object = folder->FindObject(objectId);
    if (object == nullptr) return false;
    cITSObjectSelector *const owner = ModelOwner(folder, object);
    cITSBehavior *const behavior = owner->GetBehavior();
    if (behavior == nullptr) return false;
    ifaces::cITSObjectDefinition *const definition = owner->GetDefinition();
    if (definition == nullptr) return false;
    return behavior->CheckFramework(kModelNameStrings, definition->GetField(kFirstModelNameField) + 3, out);
}

bool __cdecl StairsModelNames(uint32_t stairsId, cIGZString *top, cIGZString *middle, cIGZString *bottom)
{
    cITSCatalog *const catalog = Catalog();
    if (catalog == nullptr) return false;
    auto *const stairs = static_cast<ModularStairsProduct *>(catalog->FindStairs(stairsId));
    if (stairs == nullptr) return false;
    if (!StairsPartModelName(stairs->PartObjectId(ModularStairsProduct::kMiddlePart), middle)) return false;
    const uint32_t topId = stairs->PartObjectId(ModularStairsProduct::kTopPart);
    if (topId == 0) return true;
    if (!StairsPartModelName(topId, top)) return false;
    const uint32_t bottomId = stairs->PartObjectId(ModularStairsProduct::kBottomPart);
    return bottomId == 0 || StairsPartModelName(bottomId, bottom);
}

bool __cdecl ObjectModelName(const char *objectName, cIGZString *out, uint32_t index)
{
    cITSObjectFolder *const folder = ObjectFolder();
    if (folder == nullptr) return false;
    void *const object = folder->FindObjectByName(objectName);
    if (object == nullptr) return false;
    cITSObjectSelector *const owner = ModelOwner(folder, object);
    cITSBehavior *const behavior = owner->GetBehavior();
    if (behavior == nullptr || owner->GetDefinition() == nullptr) return false;
    return behavior->CheckFramework(kModelNameStrings, index, out);
}

bool __cdecl FireplaceModelNames(uint32_t fireplaceId, cIGZString *mantle, cIGZString *hearth, cIGZString *chimneyTop,
                                 cIGZString *chimneyCap)
{
    cITSCatalog *const catalog = Catalog();
    if (catalog == nullptr) return false;
    const cRZAutoRefCount<FireplaceProduct> fireplace(static_cast<FireplaceProduct *>(catalog->FindFireplace(fireplaceId)));
    if (!fireplace) return false;

    const auto isGiven = [](const char *name) { return name != nullptr && *name != '\0'; };
    const char *const mantleObject = fireplace->MantleObjectName();
    if (!isGiven(mantleObject) || !ObjectModelName(mantleObject, mantle, 1)) return false;
    const char *const hearthObject = fireplace->ChimneyHearthObjectName();
    if (isGiven(hearthObject)) ObjectModelName(hearthObject, hearth, 2);
    const char *const chimneyTopObject = fireplace->ChimneyTopObjectName();
    if (isGiven(chimneyTopObject)) {
        ObjectModelName(chimneyTopObject, chimneyTop, 6);
        ObjectModelName(chimneyTopObject, chimneyCap, 7);
    }
    return true;
}

} // namespace thumbscene

bool cTSUIThumbnailFactoryAwning::AddSubject(uint32_t instance, uint32_t)
{
    cITSCatalog *const catalog = Catalog();
    if (catalog == nullptr) return false;
    auto *const awning = static_cast<AwningProduct *>(catalog->FindAwningByKey(instance));
    if (awning == nullptr) return false;
    LoadLightRig("UIFenceThumbnails");

    NodeRef model;
    FindModel(awning->HCapPoleModelName(), awning, model);
    if (!model) return false;
    GroupRef group;
    if (!CreateGroup(group)) return false;
    const Quaternion right = TurnAboutZ(Degrees(270.0f));
    AddCopy(group.Get(), model.Get(), {0.5f, 0.0f, 0.0f}, &right);
    const Quaternion left = TurnAboutZ(Degrees(90.0f));
    AddCopy(group.Get(), model.Get(), {-0.5f, 0.0f, 0.0f}, &left);

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = ViewRotation(Degrees(25.0f), Degrees(150.0f));
    SetModelRotation(&rotation.x);
    FrameModelFrom(1.1f);
    return true;
}

bool cTSUIThumbnailFactoryDormer::AddSubject(uint32_t instance, uint32_t)
{
    cITSCatalog *const catalog = Catalog();
    if (catalog == nullptr) return false;
    auto *const roof = static_cast<RoofProduct *>(catalog->FindRoof(instance));
    if (roof == nullptr) return false;
    LoadLightRig("UIDormerThumbnails");

    NodeRef model;
    FindModel(roof->DefaultRoofPatternName(), roof, model);
    if (!model) return false;
    GroupRef group;
    if (!CreateGroup(group)) return false;
    group->AddChild(model.Get());

    SetModel(group.Get(), nullptr);
    const bool square = IsMansardToDiagonalRoofType(static_cast<int32_t>(instance));
    const Quaternion rotation = ViewRotation(Degrees(10.0f), Degrees(square ? 90.0f : 115.0f));
    SetModelRotation(&rotation.x);
    if (square) FrameModel();
    else FrameModelFrom(1.15f);
    return true;
}

bool cTSUIThumbnailFactoryFence::AddSubject(uint32_t instance, uint32_t)
{
    cITSCatalog *const catalog = Catalog();
    if (catalog == nullptr) return false;
    auto *fence = static_cast<FenceProduct *>(catalog->FindFenceByKey(instance, false));
    bool onHalfWall = false;
    if (fence == nullptr) {
        fence = static_cast<HalfWallProduct *>(catalog->FindHalfWallByKey(instance));
        onHalfWall = fence != nullptr;
        if (fence == nullptr) fence = static_cast<FenceProduct *>(catalog->GetDefaultFence());
        if (fence == nullptr) return false;
    }
    LoadLightRig("UIFenceThumbnails");

    NodeRef post, rail;
    FindModel(fence->Name(), fence, post);
    FindModel(fence->RailModelName(), fence, rail);
    if (!post && !rail) return false;
    GroupRef group;
    if (!CreateGroup(group)) return false;
    if (rail) group->AddChild(rail.Get());
    if (post) {
        group->AddChild(post.Get());
        AddCopy(group.Get(), post.Get(), kNextTile);
    }
    if (onHalfWall) {
        GroupRef wall;
        MakeHalfWallPlate(wall.AsOut());
        if (wall) group->AddChild(wall.Get());
    }

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = ViewRotation(Degrees(10.0f), Degrees(180.0f));
    SetModelRotation(&rotation.x);
    FrameModel();
    return true;
}

bool cTSUIThumbnailFactoryFenceArch::AddSubject(uint32_t instance, uint32_t)
{
    cITSCatalog *const catalog = Catalog();
    if (catalog == nullptr) return false;
    auto *const arch = static_cast<FenceArchProduct *>(catalog->FindFenceArchByKey(instance, true));
    if (arch == nullptr) return false;
    LoadLightRig("UIFenceThumbnails");

    NodeRef post, center, east, west;
    FindModel(arch->ArchPostModelName(), arch, post);
    FindModel(arch->CenterModelName(), arch, center);
    FindModel(arch->EastModelName(), arch, east);
    FindModel(arch->WestModelName(), arch, west);
    if (!post && !center && !east && !west) return false;
    GroupRef group;
    if (!CreateGroup(group)) return false;
    if (center) group->AddChild(center.Get());
    if (west) group->AddChild(west.Get());
    if (east) AddCopy(group.Get(), east.Get(), kNextTile);
    if (post) {
        group->AddChild(post.Get());
        AddCopy(group.Get(), post.Get(), kNextTile);
    }

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = ViewRotation(Degrees(45.0f), Degrees(180.0f));
    SetModelRotation(&rotation.x);
    FrameModelFrom(0.8f);
    return true;
}

bool cTSUIThumbnailFactoryFireplace::AddSubject(uint32_t instance, uint32_t)
{
    cRZString mantleName, hearthName, chimneyTopName, chimneyCapName;
    if (!FireplaceModelNames(instance, &mantleName, &hearthName, &chimneyTopName, &chimneyCapName)) return false;
    LoadLightRig("UIFireplaceThumbnails");

    GroupRef group;
    CreateGroup(group);
    NodeRef mantle, hearth, chimneyTop, chimneyCap;
    if (!mantleName.IsEmpty()) FindModel(mantleName.ToChar(), nullptr, mantle);
    if (!hearthName.IsEmpty()) FindModel(hearthName.ToChar(), nullptr, hearth);
    if (!chimneyTopName.IsEmpty()) FindModel(chimneyTopName.ToChar(), nullptr, chimneyTop);
    if (!chimneyCapName.IsEmpty()) FindModel(chimneyCapName.ToChar(), nullptr, chimneyCap);

    // The chimney stands on the hearth, which is a tile behind the mantle, and starts a storey up.
    float chimneyY = 0.0f;
    float chimneyZ = 3.0f;
    if (mantle) AddAt(group.Get(), mantle.Get(), kOrigin);
    if (hearth) {
        chimneyY = -1.0f;
        AddAt(group.Get(), hearth.Get(), {0.0f, chimneyY, 0.0f});
    }
    if (chimneyTop) {
        AddAt(group.Get(), chimneyTop.Get(), {0.0f, chimneyY, chimneyZ});
        chimneyZ += 1.0f;
    }
    if (chimneyCap) AddAt(group.Get(), chimneyCap.Get(), {0.0f, chimneyY, chimneyZ});

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = ViewRotation(0.05f * kPi, 0.85f * kPi);
    SetModelRotation(&rotation.x);
    FrameModel();
    return true;
}

bool cTSUIThumbnailFactoryModularStairs::AddSubject(uint32_t instance, uint32_t)
{
    constexpr float kStepDepth = 0.25f;
    constexpr float kStepHeight = 0.1875f;

    cRZString top, middle, bottom;
    if (!StairsModelNames(instance, &top, &middle, &bottom)) return false;
    if (top.IsEmpty()) top.mString = middle.mString;
    if (bottom.IsEmpty()) bottom.mString = middle.mString;
    LoadLightRig("UIModularStairThumbnails");

    GroupRef group;
    CreateGroup(group);
    Vec3 position = kOrigin;
    for (const cRZString *const name : {&top, &middle, &bottom}) {
        NodeRef model;
        FindModel(name->ToChar(), nullptr, model);
        if (model) AddAt(group.Get(), model.Get(), position);
        position.y += kStepDepth;
        position.z -= kStepHeight;
    }

    SetModel(group.Get(), nullptr);
    const Quaternion rotation = ViewRotation(Degrees(22.5f), Degrees(126.0f));
    SetModelRotation(&rotation.x);
    FrameModelFrom(1.25f);
    return true;
}
