// cTSObject slots of the fifth slice (field map and conventions: src/ts/cTSObject.h): the material override map's
// lookups, the questions and orders the object passes on to its scene-graph helpers, and the quarter-tile setting
// (slot 310). Every call on the object itself goes through its vtable, as the original's do.
#include "ts/cTSObject.h"

#include "cas/cTSModelMaterialEntry.h"
#include "game/vtable.h"
#include "gz/cGZAny.h"           // gz::AnyBoolean
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZPropertySet.h"   // cIGZPropertySetString, GZServiceString
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/cGZFramework.h"
#include "ifaces/cIEdithObject.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h" // RZFramework, ScopedRef
#include "rz/cRZString.h"
#include "sg/cObject.h"
#include "ts/cTSObjectHeld.h"

#include <cstdint>
#include <iterator>

using namespace tsobject_held;

namespace {

// The helper faces the object asks for (each implemented by the scene-graph object, sg/cObject.h).
constexpr uint32_t kPlaceableIid = 0x1d517d52;    // nTSSG::cIPlaceable
constexpr uint32_t kSpatialIid = 0xaae90adb;      // nTSSG::cISpatialDataSource
constexpr uint32_t kIlluminationIid = 0x0df8ec21; // nTSSG::cIIlluminationDataSource

} // namespace

// ---- Asking the scene-graph helpers ----

// Asks each helper the object's components list (cIEdithObject::CollectHelpers, slot 10), in order, for its `iid` face
// and hands every face it gets to `visit` until that returns true; true if one did. One holder takes each face in
// turn (the last one is dropped at the end); the list and its references go first.
template <typename Face, typename Visit> bool cTSObject::AskHelpers(uint32_t iid, Visit visit)
{
    HeldRef face;
    HeldRefList helpers;
    As<ifaces::cIEdithObject>(static_cast<cIEdithObject *>(this))->CollectHelpers(&helpers);
    const uint32_t count = static_cast<uint32_t>(helpers.mLast - helpers.mFirst);
    for (uint32_t i = 0; i < count; ++i) {
        auto *const helper = static_cast<cIGZUnknown *>(helpers.mFirst[i]);
        if (helper->QueryInterface(iid, face.Renew()) && visit(static_cast<Face *>(face.Get()))) return true;
    }
    return false;
}

// Gives the order to every helper with a placeable face.
template <typename Order> void cTSObject::TellPlaceableHelpers(Order order)
{
    AskHelpers<nTSSG::cIPlaceable>(kPlaceableIid, [&](nTSSG::cIPlaceable *placeable) {
        order(placeable);
        return false;
    });
}

// ---- The material overrides ----

cITSModelMaterialEntry *cTSObject::GetMaterialOverride(cIGZString *name)
{
    const uint32_t length = name->Strlen();
    const cRZString key(name->Data(), length);
    const auto found = mMaterialOverrides.find(key);
    return found != mMaterialOverrides.end() ? found->second.Get() : nullptr;
}

cITSModelMaterialEntry *cTSObject::GetMaterialOverrideAt(uint32_t index)
{
    if (index >= mMaterialOverrides.size()) return nullptr;
    return std::next(mMaterialOverrides.begin(), index)->second.Get();
}

bool cTSObject::HasMaterialOverrideFor(cITSModelMaterialEntry *entry)
{
    if (!entry) return false;
    // Both resources and their keys are asked again for every override, as the original does.
    for (const auto &subsetOverride : mMaterialOverrides) {
        cITSModelMaterialEntry *const heldEntry = subsetOverride.second.Get();
        if (!heldEntry) continue;
        cIGZPersistResource *const wanted = entry->GetMaterialBase();
        cIGZPersistResource *const held = heldEntry->GetMaterialBase();
        const cGZPersistResourceKey wantedKey = wanted->GetKey();
        const cGZPersistResourceKey heldKey = held->GetKey();
        if (heldKey.type == wantedKey.type && heldKey.group == wantedKey.group && heldKey.instance == wantedKey.instance &&
            heldKey.resource == wantedKey.resource)
            return true;
    }
    return false;
}

// ---- The helpers' answers ----

float cTSObject::GetModelLuminance(uint32_t key)
{
    float luminance = 0.0f;
    AskHelpers<nTSSG::cIIlluminationDataSource>(kIlluminationIid, [&](nTSSG::cIIlluminationDataSource *light) {
        luminance = light->GetLuminance(key);
        return true;
    });
    return luminance;
}

float cTSObject::GetModelSampleLuminance(int16_t index)
{
    float luminance = 0.0f;
    AskHelpers<nTSSG::cIIlluminationDataSource>(kIlluminationIid, [&](nTSSG::cIIlluminationDataSource *light) {
        luminance = light->GetSampleLuminance(index);
        return true;
    });
    return luminance;
}

bool cTSObject::GetModelFacing(int32_t *out)
{
    bool answered = false;
    AskHelpers<nTSSG::cISpatialDataSource>(kSpatialIid, [&](nTSSG::cISpatialDataSource *spatial) {
        answered = spatial->GetFacing(out);
        return true;
    });
    return answered;
}

bool cTSObject::ModelHasPostTransform()
{
    bool has = false;
    AskHelpers<nTSSG::cISpatialDataSource>(kSpatialIid, [&](nTSSG::cISpatialDataSource *spatial) {
        has = spatial->HasPostTransform();
        return true;
    });
    return has;
}

bool cTSObject::QuerySpatialPosition(float *out)
{
    return AskHelpers<nTSSG::cISpatialDataSource>(kSpatialIid, [&](nTSSG::cISpatialDataSource *spatial) {
        return spatial->GetHeadGrip(out) != 0;
    });
}

// ---- The helpers' orders ----

void cTSObject::SetModelFacing(const int32_t *facing, uint32_t unused)
{
    TellPlaceableHelpers([&](nTSSG::cIPlaceable *placeable) { placeable->SetFacing(facing, unused); });
}

void cTSObject::MoveModelTo(const float *point, float height, uint32_t unused)
{
    TellPlaceableHelpers([&](nTSSG::cIPlaceable *placeable) { placeable->MoveTo(point, height, unused); });
}

void cTSObject::PutModelInContainerSlot(ifaces::cTSObject *container, int32_t slot, uint32_t unused)
{
    TellPlaceableHelpers([&](nTSSG::cIPlaceable *placeable) { placeable->PutInContainerSlot(container, slot, unused); });
}

void cTSObject::UnplaceModel()
{
    TellPlaceableHelpers([](nTSSG::cIPlaceable *placeable) { placeable->Unplace(); });
}

void cTSObject::NotifyPlaceablesOwnerChanged()
{
    TellPlaceableHelpers([](nTSSG::cIPlaceable *placeable) { placeable->UnidentifiedPlaceableSlot7(); });
}

// ---- The quarter-tile setting ----

namespace {

constexpr uint32_t kSettingsId = 0x0ac1887e;  // the framework's settings service
constexpr uint32_t kSettingsIid = 0x4bb0d269; // ... as a string-keyed property set
constexpr const char *kQuarterTileSetting = "quarterTilePlacementEnabled";
constexpr uint32_t kNoQuarterTilesFlag = 0x22; // the attribute table's flag that rules the object out when 1

} // namespace

// The settings service the framework hands out is used without a null test, as the original does; ObjectKind is asked once per kind it tests.
bool cTSObject::AllowsQuarterTilePlacement()
{
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *const services = RZFramework())
        As<ifaces::cGZFramework>(services)->GetSystemService(kSettingsId, kSettingsIid, &settings.mObject);
    gz::AnyBoolean enabled(0);
    {
        GZServiceString name(kQuarterTileSetting);
        static_cast<cIGZPropertySetString *>(settings.mObject)->GetPropertyValue(&name, &enabled);
    }
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    // Doors (8), windows (9) and floor tiles and rugs (0x13) never go on quarter tiles.
    const bool allowed = enabled.mValue && self->GetAttributeTable()->GetFlags(kNoQuarterTilesFlag) != 1 &&
                         self->ObjectKind() != 8 && self->ObjectKind() != 9 && self->ObjectKind() != 0x13;
    settings.ReleaseObject();
    return allowed;
}
