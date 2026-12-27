// cTSPerson, slice 5: the people-list change trees, the want/fear notice and the rank scale on the primary face, and on
// the cITSPerson face (+0x2f0) the close-person and visible-object walks, the linked Sim row, the scaled motive, the
// available influence, the school and major texts, the Person Data 0x53 interpolation and the running target guids.
// Facts from the disassembly of 1.18.0.187; RVAs are given at each declaration in ts/cTSPerson.h.
#include "ts/cTSPerson.h"
#include "app/AppInit.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TreeOwner.h"
#include "ifaces/cITSDataTables.h"
#include "ifaces/cITSMotives.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cTSBehaviorTree.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeSim.h"
#include "ifaces/cTSTreeStack.h"
#include "ifaces/cTSTreeStackElem.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "simantics/PrimMid.h"
#include "simantics/SimGeometry.h"
#include "simantics/cEdithObjectIterator.h"
#include "simantics/cTSBehavior.h"
#include "simantics/cTSBehaviorConstants.h"
#include "ts/DataTableValue.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventory.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSRoute.h"
#include "ts/cTSString.h"
#include "ts/cTSWantSimulator.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWallGraph.h"
#include "world/cWorldDB.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <set>

TS2_OWNED_STATIC(uint32_t, 1014408);   // the game's feature bits; bit 2 enables the linked Sim row (slot 27)

namespace {

inline bool LinkedSimRowsEnabled() { return (ts2_rva_1014408 & 4) != 0; }

constexpr const char *kClosePeopleChangedTree = "CT - Close People List Changed";
constexpr const char *kVisiblePeopleChangedTree = "CT - Visible People List Changed";
constexpr const char *kSimplyInfluential = "Simply Influential"; // the neighbour data-table flag (slot 64)

constexpr float kFixedToFloat = 1.0f / 65536.0f; // 16.16 fixed point to tiles
constexpr float kFloatToFixed = 65536.0f;
constexpr float kPi = 3.14159265f;
constexpr double kTwoPi = 2.0 * static_cast<double>(kPi);

constexpr uint32_t kIgnoredObjectFlag = 0x10000;  // TestFlags bit the close / visible walks skip
constexpr int32_t kPortalObjectKind = 5;          // ObjectKind the visible walk skips
constexpr int16_t kMaxVisibleRadius = 16;         // tiles
constexpr uint32_t kWallGraphKind = 3;            // GraphForKind: the walls
constexpr uint32_t kLinkTokenGuid = 0xef5079e1;   // the inventory token that links a Sim row (slot 27)
constexpr uint32_t kSemesterTokenGuid = 0xae82b295; // the inventory token that stands in for Person Data 0x53 (slot 99)
constexpr uint16_t kTextTable = 0x93;             // the school / major / info objects' string table instance
constexpr uint16_t kRunTreeOpcode = 0x74;         // the primitive that runs a tree on the target object (slots 114/115)

// BCON ids.
constexpr uint32_t kInfluenceConstants = 0x143;       // the influence available at each level
constexpr uint32_t kInfluenceBonusConstants = 0x156;  // [0]: the "Simply Influential" bonus
constexpr uint32_t kFemaleEntryConstants = 0x1019;    // [0]: the female texts' offset in the info object's table

constexpr int16_t kPersonData53Max = 1000;

// The Person Data 0x53 scale point, in tenths after interpolation (slot 99).
inline float Lerp1000(float low, float high, float p) { return (high - low) * p / 1000.0f + low; }

} // namespace

// ---- primary face ----

void cTSPerson::RunPeopleChangedTree(const char *tree, uint32_t a, uint32_t b, uint32_t c)
{
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(this);
    ifaces::TreeOwner *const owner = self->GetTreeOwner();
    cRZString name(tree);
    const uint16_t treeId = static_cast<uint16_t>(As<cITSBehavior>(owner)->FindTree(&name, false, false));
    if (!treeId) return;

    uint16_t params[4] = {static_cast<uint16_t>(a), static_cast<uint16_t>(static_cast<uint8_t>(b) ^ 1),
                          static_cast<uint8_t>(c), 0};
    const uint16_t simId = As<ifaces::cITSPerson>(&mITS)->GetSimObject()->GetObjectId();
    const uint16_t thisId = self->GetObjectId();
    As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(this))->CallTree(self->GetTreeOwner(), thisId, treeId, simId, 4, params, 0, 0);
}

void cTSPerson::OnClosePeopleChanged(uint32_t a, uint32_t b, uint32_t c)
{
    RunPeopleChangedTree(kClosePeopleChangedTree, a, b, c);
}

void cTSPerson::OnVisiblePeopleChanged(uint32_t a, uint32_t b, uint32_t c)
{
    RunPeopleChangedTree(kVisiblePeopleChangedTree, a, b, c);
}

void cTSPerson::NotifyWantFearService()
{
    cITSWantSimulator *const service = TSGlobals()->GetWantFearService();
    if (service) service->UpdateInfluence(As<ifaces::cITSPerson>(&mITS));
}

float cTSPerson::GetRankScale(cTSObject *object)
{
    if (static_cast<uint8_t>(appinit::HasOptionBits(0x80)) && object &&
        As<ifaces::cTSObject>(object)->GetOwnerId() == 0) {
        const int16_t rank = static_cast<int16_t>(As<ifaces::cITSPerson>(&mITS)->RankPersonData14());
        return static_cast<float>(RankConstants()[rank]) * 0.01f;
    }
    return 1.0f;
}

// ---- cITSPerson face: nearby people and objects ----

uint8_t cTSPersonITS::GetNextClosePerson(uint16_t *id, float *distance, float *angle)
{
    if (!id) return 0;
    const int16_t current = static_cast<int16_t>(*id);
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();

    auto it = std::find(mClosePeople.begin(), mClosePeople.end(), current);
    if (it == mClosePeople.end()) return 0;

    ifaces::cTSObject *other = nullptr;
    for (;;) {
        ++it;
        if (it == mClosePeople.end()) return 0;
        *id = static_cast<uint16_t>(*it);
        other = As<ifaces::cTSObject>(table->FindObject(*it));
        if (!other) return 0;
        if (!other->TestFlags(kIgnoredObjectFlag)) break;
    }

    ifaces::cTSObject *const self = As<ifaces::cTSObject>(Person());
    if (distance) {
        const int32_t *const mine = static_cast<const int32_t *>(self->GetFixedPosition());
        const int32_t myX = mine[0];
        const int32_t myY = mine[1];
        const int32_t *const theirs = static_cast<const int32_t *>(other->GetFixedPosition());
        const float dy = static_cast<float>(theirs[1]) * kFixedToFloat - static_cast<float>(myY) * kFixedToFloat;
        const float dx = static_cast<float>(theirs[0]) * kFixedToFloat - static_cast<float>(myX) * kFixedToFloat;
        *distance = static_cast<float>(std::sqrt(static_cast<double>(dx * dx + dy * dy)));
    }
    if (angle) {
        const int32_t *const mine = static_cast<const int32_t *>(self->GetFixedPosition());
        const int32_t myX = mine[0];
        const int32_t myY = mine[1];
        const int32_t *const theirs = static_cast<const int32_t *>(other->GetFixedPosition());
        const int32_t theirX = theirs[0];
        const int32_t theirY = theirs[1];
        ifaces::cTSObject *const body = As<ifaces::cITSPerson>(this)->GetPersonObject();
        const float dx = static_cast<float>(theirX) * kFixedToFloat - static_cast<float>(myX) * kFixedToFloat;
        const float dy = static_cast<float>(theirY) * kFixedToFloat - static_cast<float>(myY) * kFixedToFloat;
        const double heading = std::atan2(static_cast<double>(-dx), static_cast<double>(dy));
        const float facing = simgeom::NotchAngle(body->GetAttribute(1));
        const float turn = static_cast<float>(heading) - facing + kPi;
        *angle = static_cast<float>(std::fmod(static_cast<double>(turn), kTwoPi)) - kPi;
    }
    return 1;
}

bool cTSPersonITS::GetNextVisibleObject(int16_t *id, int16_t radius)
{
    if (!id) return false;
    ifaces::cTSObject *const self = As<ifaces::cTSObject>(Person());
    if (!self->IsAvailable()) return false;
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();

    if (mVisibleDirty && *id == 0) {
        std::set<int16_t> visible;
        std::set<int16_t> seen;
        ifaces::cITSPerson *const person = As<ifaces::cITSPerson>(this);
        const uint16_t facing = person->GetSimObject()->GetAttribute(1);
        nTSWorld::cIWallGraph *const walls =
            worldsvc::GetWorldDB()->GetPartitions()->GraphForKind(kWallGraphKind);
        const int32_t *const origin = static_cast<const int32_t *>(person->GetSimObject()->GetFixedPosition());
        const int32_t originX = origin[0];
        const int32_t originY = origin[1];
        float eye[3];
        person->GetSimObject()->GetDefinitionKey(eye);
        const uint16_t ownerId = self->GetOwnerId();
        const float root2 = static_cast<float>(std::sqrt(2.0));

        const auto linkedToPerson = [person](ifaces::cTSObject *object) {
            if (!object->HasLinkedObject()) return false;
            const void *const linked = object->GetLinkedObject();
            return linked == person->GetSimObject();
        };

        // Facing a diagonal octant, the scan square is turned 45 degrees: reach root 2 further and scale back.
        const bool diagonal = (facing & 1) != 0;
        const int32_t range = radius <= kMaxVisibleRadius ? radius : kMaxVisibleRadius;
        int32_t reach;
        int32_t limit;
        if (!diagonal) {
            reach = range;
            limit = (range + 1) * (range + 1);
        } else {
            reach = static_cast<int32_t>(static_cast<float>(range) * root2) + 1;
            limit = (range + 1) * (range + 1) * 2;
        }

        // The cone ahead: row i reaches 2i+1 tiles to each side.
        for (int32_t row = 0; row < reach; ++row) {
            const int32_t high = std::min(2 * row + 1, reach);
            const int32_t low = std::max(-(2 * row + 1), -reach);
            for (int32_t side = low; side <= high; ++side) {
                if (side * side + row * row > limit) continue;

                const SimFixedPoint ahead{(-row) << 16, side << 16};
                SimFixedPoint turned;
                const SimFixedPoint *const offset = cTSRoute::RotateFixedPointByOctant(&ahead, nullptr, &turned, facing);
                int32_t tileY;
                int32_t tileX;
                if (!diagonal) {
                    tileY = static_cast<int32_t>(
                        (static_cast<float>(offset->mY) * kFixedToFloat + static_cast<float>(originY) * kFixedToFloat) *
                        kFloatToFixed);
                    tileX = static_cast<int32_t>(
                        (static_cast<float>(originX) * kFixedToFloat + static_cast<float>(offset->mX) * kFixedToFloat) *
                        kFloatToFixed);
                } else {
                    const float shrink = 1.0f / root2;
                    const int32_t y = static_cast<int32_t>(static_cast<float>(offset->mY) * kFixedToFloat * shrink *
                                                           kFloatToFixed);
                    tileY = static_cast<int32_t>(
                        (static_cast<float>(y) * kFixedToFloat + static_cast<float>(originY) * kFixedToFloat) *
                        kFloatToFixed);
                    const int32_t x = static_cast<int32_t>(static_cast<float>(offset->mX) * kFixedToFloat * shrink *
                                                           kFloatToFixed);
                    tileX = static_cast<int32_t>(
                        (static_cast<float>(x) * kFixedToFloat + static_cast<float>(originX) * kFixedToFloat) *
                        kFloatToFixed);
                }

                EdithTilePos tile;
                tile.mBytes[2] = static_cast<uint8_t>(self->GetCategory());
                // NOTE: the original stores the y tile in the first byte and x in the second, and the differential test
                // holds ours to that. cEdithObjectIterator.h names the bytes x, y; nothing here settles that name.
                tile.mBytes[1] = static_cast<uint8_t>(tileX >> 16);
                tile.mBytes[0] = static_cast<uint8_t>(tileY >> 16);

                cEdithObjectIterator objects(&tile);
                while (!objects.IsEmpty()) {
                    ifaces::cTSObject *const object = objects.GetObject();
                    const bool skip =
                        object == person->GetSimObject() ||
                        linkedToPerson(objects.GetObject()) ||
                        objects.GetObject()->ObjectKind() == kPortalObjectKind ||
                        objects.GetObject()->GetOwnerId() != ownerId ||
                        objects.GetObject()->TestFlags(kIgnoredObjectFlag) ||
                        seen.count(static_cast<int16_t>(objects.GetObject()->GetObjectId())) != 0;
                    if (!skip) {
                        float where[3];
                        if (!walls->AnyWallCrosses(
                                eye, static_cast<const float *>(objects.GetObject()->GetDefinitionKey(where)), nullptr,
                                nullptr, nullptr)) {
                            visible.insert(static_cast<int16_t>(objects.GetObject()->GetObjectId()));
                            seen.insert(static_cast<int16_t>(objects.GetObject()->GetObjectId()));
                        }
                    }
                    objects.Advance();
                }
            }
        }

        mVisibleObjects.clear();
        mVisibleIndex.clear();
        for (const int16_t objectId : visible) {
            mVisibleIndex[objectId] = static_cast<int16_t>(mVisibleObjects.size());
            mVisibleObjects.push_back(objectId);
        }
        mVisibleDirty = 0;
    }

    if (mVisibleIndex.empty()) {
        *id = 0;
        return false;
    }
    uint16_t next = 0;
    if (*id != 0) {
        const auto found = mVisibleIndex.find(*id);
        if (found == mVisibleIndex.end()) {
            *id = 0;
            return false;
        }
        next = static_cast<uint16_t>(found->second + 1);
    }

    const int32_t count = static_cast<int32_t>(mVisibleObjects.size());
    // ORIGINAL-BUG: the loop passes over an unavailable object, but the check after it does not look at availability
    // again, so an unavailable object is returned when it comes last.
    ifaces::cTSObject *object = nullptr;
    while (static_cast<int16_t>(next) >= 0 && next < count) {
        if (object && object->IsAvailable() && !object->TestFlags(kIgnoredObjectFlag)) break;
        *id = mVisibleObjects[next++];
        object = As<ifaces::cTSObject>(table->FindObject(*id));
    }
    if (!object || object->TestFlags(kIgnoredObjectFlag) || static_cast<int16_t>(next) > count) {
        *id = 0;
        return false;
    }
    return true;
}

uint16_t cTSPersonITS::FindLinkedSimRow(ifaces::cITSInventory *inventory)
{
    if (!LinkedSimRowsEnabled() || !As<ifaces::cTSObject>(Person())->IsAvailable()) return 0;
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    if (!inventory) {
        inventory = Person()->mContext->GetNeighborhood()->GetSimInventory(self->GetSimRow());
        if (!inventory) return 0;
    }
    cITSInventory *const tokens = As<cITSInventory>(inventory);
    for (cITSInventory::Iterator it = tokens->TokensBegin(); it != tokens->TokensEnd(); ++it) {
        if ((*it)->GetGuid() != kLinkTokenGuid || static_cast<int16_t>((*it)->GetPropertyCount()) < 2) continue;
        const int16_t row = *(*it)->PropertyAt(1);
        if (row != static_cast<int16_t>(self->GetSimRow())) return static_cast<uint16_t>(row);
    }
    return 0;
}

int32_t cTSPersonITS::GetScaledMotive3(uint32_t divisor)
{
    // The original divides on the x87 stack; double keeps the sum and quotient as exact before the float store.
    const float motive = mMotives->GetMotive(3);
    const float scale = static_cast<float>(200u / divisor);
    // Over 200 the integer quotient is 0. The original divides by it, and its _ftol3 turns the infinity
    // (or NaN) into 0.
    if (scale == 0.0f) return 0;
    return static_cast<int32_t>(static_cast<int64_t>(static_cast<float>((static_cast<double>(motive) + 100.0) / scale)));
}

uint16_t cTSPersonITS::GetAvailableInfluence()
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const int16_t level = static_cast<int16_t>(self->GetPersonData(kPersonInfluenceLevel, 1));
    if (level > 3) return 0;
    const int16_t index = level < 0 ? 0 : level;

    cRZAutoRefCount<cITSBehaviorConstants> constants;
    ifaces::cTSObject *const person = As<ifaces::cTSObject>(Person());
    if (!person->GetObjectInfo()) return 0;
    cRZAutoRefCount<cITSBehavior> behavior(
        As<cITSBehavior>(As<ifaces::cITSObjectSelector>(person->GetObjectInfo())->GetBehavior()));
    if (!behavior) return 0;

    behavior->GetConstants(kInfluenceConstants, cITSBehaviorConstants::kIid, constants.AsPPVoid());
    if (!constants || static_cast<int32_t>(constants->GetCount()) <= index + 1) return 0;
    const uint16_t available = static_cast<uint16_t>(constants->GetConstant(index + 1));

    ifaces::cITSNeighborManager *const neighbors = Person()->mContext->GetNeighborManager();
    ifaces::cITSNeighbor *const neighbor =
        neighbors->GetNeighbor(static_cast<int16_t>(self->GetPersonData(kPersonNeighborRow, 1)), 1);
    uint16_t used = 0;
    if (neighbor) {
        neighbors->CountRelatedNeighborsOf(neighbor);
        used = static_cast<uint16_t>(neighbor->GetRelatedCount());
        ifaces::cITSDataTables *const tables = neighbor->GetDataTables(1);
        bool influential;
        {
            const DataTableValue key(kSimplyInfluential);
            influential = tables->HasEntry(1, &key) && tables->GetBoolEntry(1, kSimplyInfluential);
        }
        if (influential) {
            behavior->GetConstants(kInfluenceBonusConstants, cITSBehaviorConstants::kIid, constants.AsPPVoid());
            if (!constants) return 0;
            used = static_cast<uint16_t>(used + constants->GetConstant(0));
        }
    }
    const int16_t left = static_cast<int16_t>(available - used);
    return left < 0 ? 0 : static_cast<uint16_t>(left);
}

// ---- cITSPerson face: texts ----

const char *cTSPersonITS::GetInfoA8Text()
{
    static cRZString text;
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const uint16_t guidHigh = self->GetPersonData(kPersonInfoA8GuidHigh, 1);
    const uint16_t guidLow = self->GetPersonData(kPersonInfoA8GuidLow, 1);
    const uint32_t guid = static_cast<uint32_t>(guidHigh) << 16 | guidLow;
    if (!guid) return nullptr;
    ifaces::GscObjectTable *const table = Person()->mContext->GetObjectTable();
    if (!table) return nullptr;
    ifaces::cTSObject *const object = table->FindObjectWithGuid(guid);
    if (!object) return nullptr;

    int32_t entry = static_cast<int16_t>(self->GetPersonData(kPersonInfoA8Entry, 1)) * 2;
    if (self->IsFemale()) {
        cRZAutoRefCount<cITSBehaviorConstants> constants;
        if (static_cast<uint8_t>(As<cITSBehavior>(object->GetTreeOwner())
                                     ->GetConstants(kFemaleEntryConstants, cITSBehaviorConstants::kIid,
                                                    constants.AsPPVoid())))
            entry += constants->GetConstant(0) * 2;
    }
    cTSString loaded;
    loaded.Construct(kTextTable, static_cast<uint16_t>(entry), object->GetObjectInfo()->GetStringGroup(),
                     cTSString::kStringTableType);
    text = *loaded.AsInterface();
    loaded.Destruct();
    return text.ToChar();
}

namespace {

// Copies entry `entry` of the info object's text table into out; false without the object.
template <typename EntryFn>
bool CopyInfoText(ifaces::TokenObjectInfo *info, cIGZString *out, EntryFn entryOf)
{
    if (!info) return false;
    const uint32_t group = info->GetStringGroup();
    cTSString text;
    text.Construct(kTextTable, entryOf(), group, cTSString::kStringTableType);
    *out = *text.AsInterface();
    text.Destruct();
    return true;
}

} // namespace

bool cTSPersonITS::GetSchoolText1(cIGZString *out)
{
    return CopyInfoText(As<ifaces::cITSPerson>(this)->GetSchoolObjectInfo(), out, [] { return uint16_t{1}; });
}

bool cTSPersonITS::GetSchoolText2(cIGZString *out)
{
    return CopyInfoText(As<ifaces::cITSPerson>(this)->GetSchoolObjectInfo(), out, [] { return uint16_t{2}; });
}

bool cTSPersonITS::GetMajorSemesterText1(cIGZString *out)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    return CopyInfoText(self->GetMajorObjectInfo(), out,
                        [self] { return static_cast<uint16_t>(self->GetSemester() * 2 + 1); });
}

bool cTSPersonITS::GetMajorSemesterText2(cIGZString *out)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    return CopyInfoText(self->GetMajorObjectInfo(), out,
                        [self] { return static_cast<uint16_t>((self->GetSemester() + 1) * 2); });
}

// ---- cITSPerson face: Person Data 0x53 and the running target ----

bool cTSPersonITS::InterpolatePersonData53(float low, float high, float middle, int16_t *out)
{
    ifaces::cITSPerson *const self = As<ifaces::cITSPerson>(this);
    const uint16_t value = self->GetPersonData(kPersonData53, 1);
    if (value == 0) {
        // No value yet: only a Sim holding the semester token goes on (with 0).
        ifaces::cITSInventory *const raw =
            Person()->mContext->GetNeighborhood()->GetSimInventory(self->GetSimRow());
        cRZAutoRefCount<cITSInventory> inventory(As<cITSInventory>(raw));
        if (!inventory) return false;
        const cITSInventory::Iterator token = inventory->FindToken(kSemesterTokenGuid, 0, 0, 0xffff, false, 0);
        if (token == inventory->TokensEnd()) return false;
    }

    const float p = static_cast<float>(static_cast<int16_t>(value));
    float x;
    if (middle >= low && high >= middle) {
        const int16_t knee = self->GetMajorConstant2002_1();
        const float kneeAt = static_cast<float>(knee);
        if (kneeAt > p && knee != 0)
            x = (middle - low) * p / kneeAt + low;
        else if (p >= kneeAt && knee != kPersonData53Max)
            x = middle + (p - kneeAt) * (high - middle) / static_cast<float>(kPersonData53Max - knee);
        else
            x = Lerp1000(low, high, p);
    } else {
        x = Lerp1000(low, high, p);
    }
    x *= 10.0f;

    const float rounded =
        static_cast<float>(high >= low ? std::floor(static_cast<double>(x)) : std::ceil(static_cast<double>(x)));
    const int16_t result = static_cast<int16_t>(static_cast<int32_t>(rounded));
    const int16_t highTenths = static_cast<int16_t>(static_cast<int32_t>(high * 10.0f));
    const int16_t lowTenths = static_cast<int16_t>(static_cast<int32_t>(low * 10.0f));
    const int16_t floor = std::min(highTenths, lowTenths);
    const int16_t ceiling = std::max(highTenths, lowTenths);
    *out = std::min(std::max(result, floor), ceiling);
    return true;
}

namespace {

// The guid behind the running frame: the target's (opcode 0x74, the id from `targetId`) or the frame owner's.
uint32_t RunningTargetGuid(cTSPerson *person, uint16_t targetId)
{
    ifaces::cTSTreeSim *const sim = As<ifaces::cTSTreeSim>(static_cast<cEdithObject *>(person));
    // The original asks for the stack twice.
    ifaces::cTSTreeStack *const depth = sim->GetStack();
    ifaces::cTSTreeStackElem *const frame = sim->GetStack()->GetFrame(depth->Count() - 1);
    if (!frame) return 0;
    // Each link is held for the walk (released node, tree, owner).
    ifaces::TreeOwner *const owner = frame->GetOwner();
    const cRZAutoRefCount<cIGZUnknown> holdOwner(As<cIGZUnknown>(owner));
    if (!owner) return 0;
    ifaces::cTSBehaviorTree *const tree = owner->GetTree(static_cast<uint16_t>(frame->GetTreeId()));
    const cRZAutoRefCount<cIGZUnknown> holdTree(As<cIGZUnknown>(tree));
    if (!tree) return 0;
    ifaces::cTSBehaviorNode *const node = tree->GetNode(frame->GetNodeIndex());
    const cRZAutoRefCount<cIGZUnknown> holdNode(As<cIGZUnknown>(node));
    if (!node) return 0;

    if (node->GetOpcode() != kRunTreeOpcode) return As<cITSBehavior>(frame->GetOwner())->GetOwner();
    const int16_t id = static_cast<int16_t>(targetId);
    if (id <= 0) return static_cast<uint32_t>(static_cast<int32_t>(id));
    ifaces::GscObjectTable *const table = person->mContext->GetObjectTable();
    ifaces::cTSObject *const target = As<ifaces::cTSObject>(table->FindObject(id));
    return As<ifaces::cITSObjectSelector>(target->GetObjectInfo())->GetGUID();
}

} // namespace

uint32_t cTSPersonITS::GetRunningTargetObjectGuid() { return RunningTargetGuid(Person(), mTargetObjectId); }

uint32_t cTSPersonITS::GetRunningTargetContainerGuid() { return RunningTargetGuid(Person(), mTargetContainerId); }
