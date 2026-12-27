#pragma once
// The lot that the standard action tool looks at (src/ts/cTSUserToolStandardAction.h and its helpers), over the object
// tool's world (tests/user_tool_object_fx.h): sims with their ages and flags, the families and lots of a neighbourhood, the
// toolbar and its dialogs, and scene nodes under the mouse.
//
// Getters answer from the state and from a hash of their arguments, so a wrong question gives a wrong answer; what changes
// something, and the questions the player sees answered, are logged. A test holds ActionServices for its whole length and
// calls Reset at the start of each run; Point draws anew what is under the mouse and how the game answers.
#include "shape.h"
#include "user_tool_undoable_fx.h"

#include "compgeom/Linear3.h"
#include "gz/cIGZCOM.h"
#include "gz/cGZPersistResourceManager.h"
#include "ifaces/GscObjectDefRecord.h"
#include "ifaces/cITSPerson.h"
#include "rz/MessageIdSet.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/StaticGetters.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h"
#include "sg/cDataListExtension.h"
#include "sg/cIDisplayList.h"
#include "sg/cIPerson.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cObject.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSCameraSmoothFirstPersonController.h"
#include "ts/NeighborQueries.h"
#include "ts/PersonOnLot.h"
#include "ts/StandardActionQueries.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cITSProduct.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectFolder.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSString.h"
#include "ts/cTSWeatherInfo.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/UIQueries.h"
#include "ui/cGZWinMsgBox.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinSceneGraph.h"
#include "world/ObjectPlacementChecks.h"
#include "world/ObjectPlacementRules.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/cPartitionManager.h"
#include "world/cWorldDB.h"

#include <cstdint>
#include <cstring>

namespace actionfx {

using namespace undofx;
using recordfx::Cell;
using Tile = nTSWorld::WorldTile;
using ifaces::cTSObject;

// The number of an interface's slot, from the member itself.
template <class M> int SlotOf(M member)
{
    uint32_t offset = 0;
    if (!shape::VcallThunkOffset(shape::MemberCodeWord(member), &offset)) Die("slot of", "no virtual member");
    return int(offset / 4);
}
// A table filled by member.
class FaceTable : public Table {
public:
    template <class M, class L> FaceTable &Do(M member, L lambda)
    {
        const int slot = SlotOf(member);
        if (slot >= kSlots) Die("table", std::to_string(slot).c_str());
        On(slot, lambda);
        return *this;
    }
};

inline FaceTable &Refs(FaceTable &table)
{
    toolfx::Refs(table);
    return table;
}

// Slots of a test's own in a fake of a generated interface, whose class has no body for them.
template <size_t Slots> class OwnSlots {
public:
    template <class M, class L> OwnSlots &Do(M member, L lambda)
    {
        if (mCount == int(std::size(mWhere))) Die("own slots", "too many");
        mCode.On(mCount, lambda);
        mWhere[mCount++] = SlotOf(member);
        return *this;
    }
    void Use(void *fake)
    {
        if (!mFilled) {
            std::memcpy(mSlots, *static_cast<void *const *>(fake), sizeof(mSlots));
            for (int i = 0; i < mCount; ++i) mSlots[mWhere[i]] = mCode.Slots()[i];
            mFilled = true;
        }
        void **const table = mSlots;
        std::memcpy(fake, &table, sizeof(table));
    }

private:
    Table mCode;
    int mWhere[24] = {};
    int mCount = 0;
    bool mFilled = false;
    void *mSlots[Slots] = {};
};

// A fake of an interface with virtual bases: its own table, the table of its bases, and one face that stands for them all
// and keeps the count.
struct Thing {
    struct Face {
        void **vt;
        const int32_t *bases;
        Thing *whole;
    };
    void **vt = nullptr;
    const int32_t *bases = nullptr;
    Face face = {};
    Counted count;
    Thing *parent = nullptr;
    int index = 0;
};
inline void Place(Thing &thing, Table &table, Table &face, const char *kind, int id = -1)
{
    constexpr int32_t kToFace = int32_t(offsetof(Thing, face)) - 4;
    static const int32_t toFace[] = {-4, kToFace, kToFace, kToFace, kToFace, kToFace, kToFace, kToFace};
    static const int32_t toItself[] = {-4, -4, -4, -4, -4, -4, -4, -4};
    thing = Thing{};
    thing.vt = table.Slots();
    thing.bases = toFace;
    thing.face = {face.Slots(), toItself, &thing};
    thing.index = id < 0 ? 0 : id;
    Register(&thing, &thing.count, kind, id);
    gNames[&thing.face] = gNames[&thing];
}
using toolfx::Place;

inline FaceTable &ThingRefs(FaceTable &table)
{
    table.On(1, [](Thing *self, void *) -> uint32_t { return self->count.Add(); })
        .On(2, [](Thing *self, void *) -> uint32_t { return self->count.Drop(); });
    return table;
}
inline Table &FaceRefs(Table &table)
{
    return table.On(1, [](Thing::Face *self, void *) -> uint32_t { return self->whole->count.Add(); })
        .On(2, [](Thing::Face *self, void *) -> uint32_t { return self->whole->count.Drop(); });
}

constexpr uint32_t kOutOfStockSign = 0xf06cfe3c, kTravelObject = 0xccae6590;
constexpr uint32_t kShapeClass = 0xfc6eb1f7, kShapeRefNodeClass = 0x65245517;
constexpr uint32_t kWorldServiceId = 0x4a037ee3, kWorldIid = 0x49ff7d6f, kStringIid = 0x089b7dc8;
constexpr int kSims = 3, kFamilies = 3, kLots = 2, kHits = 4, kTexts = 8;
enum Text { kFamilyName, kLotName = kFamilies, kTitle = kLotName + kLots, kNothingToDo, kMoney };

class ActionDefinition final : public ifaces::cITSObjectDefinitionStub<ActionDefinition> {
public:
    TOOLFX_UNASKED
    int32_t type;
    int32_t GetField(uint32_t field) override
    {
        if (field != 0x4b) Die("definition field", std::to_string(field).c_str());
        return type;
    }
};

struct Sim {
    Plain person;
    bool pet, busy, forced;
    int age; // 0: a child, then the four that are older
    uint16_t familyNumber, standing, monster;
};
struct Family {
    Plain family;
    uint32_t lots; // bit: the lot's number
    int32_t vacationLot;
};
struct Lot {
    Plain info, base;
    int32_t owner;
    uint32_t type, baseType, flags;
};

struct ActionWorld {
    Sim sim[kSims];
    Family family[kFamilies];
    Lot lot[kLots]; // the one being played, and the other
    Plain controller, hood, neighborhood, families, bridge, toolbar, weather, folder, travelRecord, catalog, partitions, detail,
        services, thumbnails, picture, resources, framework, com, cameras, stock[4], root, otherMessage, manager;
    Thing hit[kHits], data[kHits], shape, node, box, product, camera, firstPerson, personFace;
    ActionDefinition definition[kObjects];
    FootprintCache footprint[kObjects];
    float rects[kObjects][8];

    int selected; // or -1
    // Of the objects, bit: the id.
    uint32_t kind14, kind144, letsThrough, letsOthersThrough, field2B, forSale, kind50;
    uint32_t interactive;  // bit (hash of the object and the sim)
    uint32_t noNames, noInfos;
    // Of the lot, bit: a hash.
    uint32_t inside, raised, aired, structured, pooled, walls, outdoors, doorRects, laneRoad, edgeRoad;
    int gone; // the id that finds no object any more, or -1
    int changed; // what a click does to the marker: 1 deletes it, 2 puts another object in its place
    const char *hoodName;
    bool noHood, vacationHood, noSettings, clickable, hasClickable;
    bool pendingSave, lotFlagsLocked, noTravelRecord, noSimulation, playsLot, noServices, noThumbnails;
    int played;     // the active family, or -1
    int resident;   // of the other lot, or -1
    int business;   // the same
    bool ownsLot, treesAgree;
    uint32_t answers[2]; // of the dialogs
    int asked;
    bool controlsPets, showsXRay, namesEverything, noToolbar;
    bool noWeather;
    uint32_t snowKind, snowLevel;
    bool noCameras, noCamera, isFirstPerson, noStrategies, castHits;
    int hits;                 // the length of the chain under the ray
    uint32_t dataLists;       // two bits a node: none, another, the lot's without a number, the lot's
    uint32_t unknownLots;     // bit: the node
    bool lotAnswers;
    uint32_t parts;           // of the box's shape
    bool noProduct, installed[4], findsText;
    // Under the mouse.
    FakeModel *picked;
    int nearest, nearestKind;
    bool isPerson, onSurface;
    float at[3];

    cRZString *text[kTexts];
    // For RequireOccurred, over the whole test.
    uint64_t dialogs, travels, lotRequests, clicksSent, tooltips, casts, pushes;
};
inline ActionWorld gAction;
inline ActionWorld &A() { return gAction; }

inline FakeObject *ObjectAt(int id) { return &W().object[id]; }
inline bool OfObject(uint32_t mask, const FakeObject *object) { return Bit(mask, uint32_t(object->id)); }
inline int IndexOf(const Plain *plain) { return plain->index; }
inline cRZString *TextAt(int which) { return gAction.text[which]; }

// ---- the tables ----

struct ActionTables {
    FaceTable globals, folder, controller, hood, neighborhood, families, family, lot, baseLot, sim, bridge, toolbar, weather, catalog,
        partitions, database, detail, services, thumbnails, resources, framework, com, cameras, scene, manager, strategies, stock,
        window, root, messageServer, settings, otherMessage, record, model, aggregate, counted;
    FaceTable hit, data, shape, node, thing, face, productFace, cameraFace;
    OwnSlots<359> objects;
    OwnSlots<91> objectTable;
    OwnSlots<74> infos;

    ActionTables()
    {
        Refs(counted);
        FaceRefs(face);
        for (FaceTable *const nodes : {&hit, &shape, &node, &thing}) ThingRefs(*nodes);
        static_cast<Table &>(globals) = T().globals;
        static_cast<Table &>(database) = T().worldDb;
        static_cast<Table &>(scene) = T().sceneSystem;
        static_cast<Table &>(window) = T().window;
        static_cast<Table &>(messageServer) = T().messageServer;
        static_cast<Table &>(settings) = T().settings;
        static_cast<Table &>(model) = T().model;
        static_cast<Table &>(aggregate) = T().aggregate;
        Globals();
        Objects();
        Sims();
        Neighborhood();
        Interface();
        Scene();
        World();
    }

private:
    void Globals()
    {
        globals.Do(&cITSGlobals::GetObjectDefTable, [](Plain *, void *) -> void * { return &A().folder; })
            .Do(&cITSGlobals::GetUIBridge, [](Plain *, void *) -> void * { return &A().bridge; })
            .Do(&cITSGlobals::GetWeatherInfo, [](Plain *, void *) -> void * { return A().noWeather ? nullptr : &A().weather; })
            .Do(&cITSGlobals::GetFamilyManager, [](Plain *, void *) -> void * { return &A().families; })
            .Do(&cITSGlobals::GetGameStateController, [](Plain *, void *) -> void * { return &A().controller; })
            .Do(&cITSGlobals::GetCatalog, [](Plain *, void *) -> void * { return &A().catalog; })
            .Do(&cITSGlobals::GetNeighborhood, [](Plain *, void *) -> void * { return &A().neighborhood; });
        framework.On(5, [](Plain *, void *, uint32_t service, uint32_t iid, void **out) -> uint32_t {
            if (service != kWorldServiceId || iid != kWorldIid) return fuzz::DirtyBool(false);
            W().worldDb.count.Add();
            *out = &W().worldDb;
            return fuzz::DirtyBool(true);
        });
        com.On(SlotOf(static_cast<uint32_t (cIGZCOM::*)(uint32_t, uint32_t, void **)>(&cIGZCOM::GetClassObject)),
               [](Plain *, void *, uint32_t classId, uint32_t iid, void **out) -> uint32_t {
                   Log("make %#x as %#x", classId, iid);
                   Thing *const made = classId == kShapeClass          ? &A().shape
                                       : classId == kShapeRefNodeClass ? &A().node
                                                                       : nullptr;
                   if (!made) Die("class", std::to_string(classId).c_str());
                   made->count.Add();
                   *out = made;
                   return 1;
               });
        Refs(weather)
            .Do(&cITSWeatherInfo::GetAccumulationType, [](Plain *, void *) -> uint32_t { return A().snowKind; })
            .Do(&cITSWeatherInfo::GetAccumulationLevel, [](Plain *, void *) -> uint32_t { return A().snowLevel; });
        settings.On(9, [](Plain *, void *, const GZServiceString *key, gz::AnyBoolean *out) -> uint32_t {
            if (std::strcmp(key->c_str(), "clickableLotImposters") != 0) Die("setting", key->c_str());
            if (A().hasClickable) out->mValue = A().clickable;
            return fuzz::DirtyBool(A().hasClickable);
        });
        resources.Do(&cIGZPersistResourceManager::GetResource,
                     [](Plain *, void *, const cGZPersistResourceKey *key, uint32_t iid, void **out, uint32_t a, uint32_t b) -> uint32_t {
                         Log("resource %s as %#x, %u %u", Words(key, 4).c_str(), iid, a, b);
                         if (!A().findsText) return fuzz::DirtyBool(false);
                         TextAt(kNothingToDo)->AddRef();
                         *out = TextAt(kNothingToDo)->AsInterface();
                         return fuzz::DirtyBool(true);
                     });
        catalog.Do(&cITSCatalog::FindObject, [](Plain *, void *, FakeInfo *master) -> void * {
            Log("product of %u", master ? master->dataId : 0);
            return A().noProduct ? nullptr : &A().product;
        });
        productFace.Do(&cITSProduct::GetNameText, [](void *, void *) -> const char * { return "Oak Chair"; });
        // The objects' definitions; the four markers.
        folder.Do(&ifaces::GscObjectDefTable::FindRecord, [](Plain *, void *, uint32_t guid) -> void * {
            if (guid != kTravelObject) Die("object definition", std::to_string(guid).c_str());
            return A().noTravelRecord ? nullptr : &A().travelRecord;
        });
        const auto marker = [](int which) -> void * { return A().installed[which] ? &A().stock[which] : nullptr; };
        static const auto sMarker = marker;
        folder.Do(&cITSObjectFolder::FindObject44, [](Plain *, void *) -> void * { return sMarker(0); })
            .Do(&cITSObjectFolder::FindObject45, [](Plain *, void *) -> void * { return sMarker(1); })
            .Do(&cITSObjectFolder::FindObject46, [](Plain *, void *) -> void * { return sMarker(2); })
            .Do(&cITSObjectFolder::FindObject47, [](Plain *, void *) -> void * { return sMarker(3); });
        record.Do(&ifaces::GscObjectDefRecord::GetBehavior, [](Plain *, void *) -> void * { return &W().behavior; });
    }

    void Objects()
    {
        objects
            .Do(&cTSObject::QueryInterface,
                [](FakeObject *self, void *, uint32_t iid, void **out) -> uint32_t {
                    if (iid != kPersonIid) return fuzz::DirtyBool(self->FakeObject::QueryInterface(iid, out) != 0);
                    if (self->id >= kSims) return fuzz::DirtyBool(false);
                    A().sim[self->id].person.count.Add();
                    *out = &A().sim[self->id].person;
                    return fuzz::DirtyBool(true);
                })
            .Do(&cTSObject::GetOwnerWord, [](FakeObject *self, void *, uint32_t index) -> uint32_t { return 0x30000u | self->attribute[0x10 + index]; })
            .Do(&cTSObject::GetOwner2Word, [](FakeObject *self, void *, uint32_t index) -> uint32_t { return 0x30000u | self->attribute[0x20 + index]; })
            .Do(&cTSObject::IsSlotBlocked1B, [](FakeObject *self, void *) -> uint32_t { return fuzz::DirtyBool(OfObject(A().forSale, self)); })
            .Do(&cTSObject::GetTableEntry1OrField12, [](FakeObject *self, void *) -> int32_t { return self->worth; })
            .Do(&cTSObject::GetTableEntry2OrField12, [](FakeObject *self, void *) -> int32_t { return self->worth + self->id % 4 * 8 - 8; })
            .Do(&cTSObject::WriteNameInto, [](FakeObject *self, void *, cIGZString *out) -> void { out->Sprintf("Thing%d", self->id); })
            .Do(&cTSObject::IsPersonOrHasField2B, [](FakeObject *self, void *) -> uint32_t { return fuzz::DirtyBool(OfObject(A().field2B, self)); })
            .Do(&cTSObject::HasStateFlags14, [](FakeObject *self, void *) -> uint32_t { return fuzz::DirtyBool(OfObject(A().kind14, self)); })
            .Do(&cTSObject::UnidentifiedSlot144, [](FakeObject *self, void *) -> uint32_t { return fuzz::DirtyBool(OfObject(A().kind144, self)); })
            .Do(&cTSObject::IsKind8WithPlacementFlags50, [](FakeObject *self, void *) -> uint32_t { return fuzz::DirtyBool(OfObject(A().kind50, self)); })
            .Do(&cTSObject::NotifyObjectEvent,
                [](FakeObject *self, void *, uint32_t event, uint32_t subject, void *arguments, uint32_t a, uint32_t b) -> uint32_t {
                    Log("object%d event %#x %u %s %u %u", self->id, event, subject & 0xffff, Name(arguments).c_str(), a, b);
                    return fuzz::DirtyBool(OfObject((subject & 0xffff) < kSims ? A().letsThrough : A().letsOthersThrough, self));
                })
            .Do(&cTSObject::RunTreeByName,
                [](FakeObject *self, void *, ifaces::TreeOwner *owner, uint32_t subject, const char *tree, uint16_t *arguments,
                   uint32_t result, uint32_t flag, uint8_t keep) -> uint32_t {
                    Log("object%d runs %s of %s %u %s %u %u %u", self->id, tree, Name(owner).c_str(), subject & 0xffff,
                        arguments ? Words(arguments, 2).c_str() : "null", result, flag, keep);
                    ++A().travels;
                    return fuzz::DirtyBool(A().treesAgree);
                })
            .Do(&cTSObject::SetPosition, [](FakeObject *self, void *, const float *position, uint32_t word, uint32_t flags) -> void {
                Log("object%d is put at %s %u %u", self->id, Words(position, 3).c_str(), word, flags);
            });
        // An id is a 16-bit word (0x428831).
        objectTable
            .Do(&ifaces::GscObjectTable::GetSelectedPerson,
                [](FakeObjectTable *, void *) -> void * { return A().selected < 0 ? nullptr : &A().sim[A().selected].person; })
            .Do(&ifaces::GscObjectTable::FindObject, [](FakeObjectTable *self, void *, int32_t id) -> void * {
                return int16_t(id) == A().gone ? nullptr : self->FakeObjectTable::FindObject(int16_t(id));
            });
        infos.Do(&cITSObjectSelector::CopyCatalogDescription, [](FakeInfo *self, void *, cIGZString *out) -> uint32_t {
            const auto id = uint32_t(self - W().info);
            if (Bit(A().noInfos, id)) return fuzz::DirtyBool(false);
            out->Sprintf("Sim %u", id);
            return fuzz::DirtyBool(true);
        });
    }

    void Sims()
    {
        using ifaces::cITSPerson;
        const auto age = [](Plain *self, int which) { return fuzz::DirtyBool(A().sim[self->index].age == which); };
        static const auto sAge = age;
        Refs(sim);
        sim.Do(&cITSPerson::IsPet, [](Plain *self, void *) -> uint32_t { return fuzz::DirtyBool(A().sim[self->index].pet); })
            .Do(&cITSPerson::GetPersonFlags9EBit3, [](Plain *self, void *) -> uint32_t { return fuzz::DirtyBool(A().sim[self->index].busy); })
            .Do(&cITSPerson::IsAutonomyForced, [](Plain *self, void *) -> uint32_t { return fuzz::DirtyBool(A().sim[self->index].forced); })
            .Do(&cITSPerson::IsTeen, [](Plain *self, void *) -> uint32_t { return sAge(self, 1); })
            .Do(&cITSPerson::IsYoungAdult, [](Plain *self, void *) -> uint32_t { return sAge(self, 2); })
            .Do(&cITSPerson::IsAdult, [](Plain *self, void *) -> uint32_t { return sAge(self, 3); })
            .Do(&cITSPerson::IsElder, [](Plain *self, void *) -> uint32_t { return sAge(self, 4); })
            .Do(&cITSPerson::GetSimObject, [](Plain *self, void *) -> void * { return ObjectAt(self->index); })
            .Do(&cITSPerson::GetSimRow, [](Plain *self, void *) -> uint32_t { return 0x50000u | uint32_t(self->index + 1); })
            .Do(&cITSPerson::SetTemporaryObject, [](Plain *self, void *, uint32_t object) -> void {
                Log("%s will drop object %u", Name(self).c_str(), object & 0xffff);
            })
            .Do(&cITSPerson::GetPersonData, [](Plain *self, void *, uint32_t field, uint32_t flag) -> uint32_t {
                const Sim &sim = A().sim[self->index];
                if (flag != 1) Die("person data flag", std::to_string(flag).c_str());
                switch (field) {
                case 0x3d: return 0x70000u | sim.familyNumber;
                case 0x44: return 0x70000u | sim.standing;
                case 0x54: return 0x70000u | sim.monster;
                }
                Die("person data", std::to_string(field).c_str());
            });
    }

    void Neighborhood()
    {
        controller
            .Do(&cITSGameStateController::GetNeighborhoodInfo, [](Plain *, void *) -> void * { return A().noHood ? nullptr : &A().hood; })
            .Do(&cITSGameStateController::CurrentLot, [](Plain *, void *) -> void * { return A().playsLot ? &A().lot[0].info : nullptr; })
            .Do(&cITSGameStateController::HasPendingSaveTransition, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(A().pendingSave); })
            .Do(&cITSGameStateController::IsLotFlagsLocked, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(A().lotFlagsLocked); })
            .Do(&cITSGameStateController::GetActiveFamily,
                [](Plain *, void *) -> void * { return A().played < 0 ? nullptr : &A().family[A().played].family; });
        hood.Do(&cITSNeighborhoodInfo::MatchesName,
                [](Plain *, void *, const char *name) -> uint32_t { return fuzz::DirtyBool(std::strcmp(name, A().hoodName) == 0); })
            .Do(&cITSNeighborhoodInfo::IsKind567, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(A().vacationHood); })
            .Do(&cITSNeighborhoodInfo::GetNumber, [](Plain *, void *) -> int32_t { return 0x10003; });
        neighborhood.Do(&cITSNeighborhood::GetLot, [](Plain *, void *, int32_t number) -> void * {
            Log("lot %d", number);
            return Bit(A().unknownLots, uint32_t(number)) ? nullptr : &A().lot[1].info;
        });
        families
            .Do(&cITSFamilyManager::FindFamilyByLot, [](Plain *, void *, int32_t lot) -> void * {
                if (lot != 41) Die("family of lot", std::to_string(lot).c_str());
                return A().resident < 0 ? nullptr : &A().family[A().resident].family;
            })
            .Do(&cITSFamilyManager::FindFamilyByBusinessLot, [](Plain *, void *, int32_t lot) -> void * {
                if (lot != 41) Die("family of business lot", std::to_string(lot).c_str());
                return A().business < 0 ? nullptr : &A().family[A().business].family;
            })
            .Do(&cITSFamilyManager::IsObjectInFamily, [](Plain *, void *, int32_t family, void *lot) -> uint32_t {
                Log("does family %d own %s", family, Name(lot).c_str());
                return fuzz::DirtyBool(A().ownsLot);
            });
        family.Do(&cITSFamily::GetName, [](Plain *self, void *) -> void * { return TextAt(kFamilyName + self->index); })
            .Do(&cITSFamily::GetFamilyId, [](Plain *self, void *) -> uint32_t { return 70u + uint32_t(self->index); })
            .Do(&cITSFamily::IsFamilyLot, [](Plain *self, void *, uint32_t lot) -> uint32_t { return fuzz::DirtyBool(Bit(A().family[self->index].lots, lot)); })
            .Do(&cITSFamily::GetVacationLot, [](Plain *self, void *) -> int32_t { return A().family[self->index].vacationLot; });
        Refs(lot).On(0, [](Plain *self, void *, uint32_t iid, void **out) -> uint32_t {
            Log("%s as %#x", Name(self).c_str(), iid);
            if (!A().lotAnswers) return fuzz::DirtyBool(false);
            self->count.Add();
            *out = self;
            return fuzz::DirtyBool(true);
        });
        lot.Do(&cITSLotInfo::GetLotNumber, [](Plain *self, void *) -> int32_t { return 40 + self->index; })
            .Do(&cITSLotInfo::GetBaseLotInfo, [](Plain *self, void *) -> void * { return &A().lot[self->index].base; })
            .Do(&cITSLotInfo::GetBaseName, [](Plain *self, void *) -> void * { return TextAt(kLotName + self->index)->AsInterface(); })
            .Do(&cITSLotInfo::GetLotType, [](Plain *self, void *) -> uint32_t { return A().lot[self->index].type; })
            .Do(&cITSLotInfo::GetUnidentified4C, [](Plain *self, void *) -> int32_t { return A().lot[self->index].owner; });
        baseLot.Do(&cITSBaseLotInfo::GetLotType, [](Plain *self, void *) -> uint32_t { return A().lot[self->index].baseType; })
            .Do(&cITSBaseLotInfo::HasFlags, [](Plain *self, void *, uint32_t bits) -> uint32_t {
                return fuzz::DirtyBool((A().lot[self->index].flags & bits) == bits);
            });
    }

    void Interface()
    {
        bridge.Do(&cITSUIBridge::HasInteractions, [](Plain *, void *, const void *person, FakeObject *object) -> uint32_t {
            Log("what can %s do with %s", Name(person).c_str(), Name(object).c_str());
            return fuzz::DirtyBool(Bit(A().interactive, uint32_t(object->id + 5 * static_cast<const Plain *>(person)->index)));
        });
        toolbar.Do(&cITSMainToolbar::ControlsPets, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(A().controlsPets); })
            .Do(&cITSMainToolbar::ShowsXRayCursor, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(A().showsXRay); })
            .Do(&cITSMainToolbar::Unidentified9F, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(A().namesEverything); })
            .Do(&cITSMainToolbar::GetGameTitle, [](Plain *, void *) -> void * { return TextAt(kTitle); })
            .Do(&cITSMainToolbar::ShowDialog,
                [](Plain *, void *, cIGZString *body, cIGZString *title, uint32_t style, uint32_t id, void *picture) -> uint32_t {
                    ++A().dialogs;
                    const uint32_t answer = A().answers[A().asked++ & 1];
                    Log("dialog '%s' of '%s', style %u, %u with %s: %#x", body->ToChar(), title->ToChar(), style, id,
                        Name(picture).c_str(), answer);
                    return answer;
                });
        services.Do(&cITSUIServiceManager::GetService3,
                    [](Plain *, void *) -> void * { return A().noThumbnails ? nullptr : &A().thumbnails; });
        thumbnails.Do(&cITSUIThumbnailService::GetFittedFamilyThumbnail,
                      [](Plain *, void *, uint32_t family, uint32_t width, uint32_t height, uint32_t iid, void **out) -> uint32_t {
                          Log("picture of family %u, %u by %u as %#x", family, width, height, iid);
                          if (family % 3 == 0) return fuzz::DirtyBool(false);
                          A().picture.count.Add();
                          *out = &A().picture;
                          return fuzz::DirtyBool(true);
                      });
        window.Do(&cITSWinSceneGraph::SetCursor, [](Plain *, void *, uint32_t cursor) -> void { Log("cursor %#x", cursor); })
            .Do(&cITSWinSceneGraph::GetRootSceneNode, [](Plain *, void *) -> void * { return &A().root; });
        // A click that is answered may use up the marker, or have another object take its id.
        messageServer.On(3, [](Plain *, void *, cIGZMessage2Standard *message) -> uint32_t {
            LogMessage("send", message);
            ++A().clicksSent;
            const int marker = W().objects.created;
            if (A().changed == 1) A().gone = marker;
            if (A().changed == 2 && marker >= 0) W().info[marker].dataId ^= 0x100;
            return fuzz::DirtyBool(true);
        });
        messageServer.On(4, [](Plain *, void *, cIGZMessage2Standard *message, uint32_t urgent) -> uint32_t {
            LogMessage(uint8_t(urgent) ? "post urgently" : "post", message);
            ++A().lotRequests;
            return fuzz::DirtyBool(true);
        });
        otherMessage.On(0, [](Plain *, void *, uint32_t iid, void **) -> uint32_t {
            Log("the message is asked for %#x", iid);
            return fuzz::DirtyBool(false);
        });
    }

    void Scene()
    {
        using namespace nGZSceneGraph;
        scene.Do(&nTSSG::cITSSGSystem::GetViewService, [](Plain *, void *) -> void * { return A().noCameras ? nullptr : &A().cameras; })
            .Do(&nTSSG::cITSSGSystem::GetQueryStrategyManager,
                [](Plain *, void *) -> void * { return A().noStrategies ? nullptr : &W().strategies; });
        cameras.Do(&cITSCameraControllerManager::GetActiveController,
                   [](Plain *, void *) -> void * { return A().noCamera ? nullptr : &A().camera; });
        FaceRefs(cameraFace).On(0, [](void *, void *, uint32_t iid, void **out) -> uint32_t {
            if (iid != cITSCameraSmoothFirstPersonController::kIid) Die("camera interface", std::to_string(iid).c_str());
            if (!A().isFirstPerson) return fuzz::DirtyBool(false);
            A().firstPerson.count.Add();
            *out = &A().firstPerson.face;
            return fuzz::DirtyBool(true);
        });
        FaceRefs(productFace);
        Refs(strategies);
        strategies.Do(&nTSSG::cIQueryStrategyManager::GetNearer400Excluding760104, [](Plain *, void *) -> void * { return &W().strategy; });
        root.Do(&cISceneNode::SceneRayCast, [](Plain *, void *, float *distance, void *strategy, const uint8_t *ray) -> void * {
            // The line is a cRay3: its table pointer, then the origin and the direction.
            Log("ray to %08x with %s along %s", Bits(*distance), Name(strategy).c_str(), Words(ray + 4, 6).c_str());
            ++A().casts;
            if (!A().castHits) return nullptr;
            *distance = 2.5f;
            return &A().hit[0];
        });
        hit.Do(&cICompositionTreeNode::GetParent, [](Thing *self, void *) -> void * { return self->parent; })
            .Do(&cICompositionTreeNode::FindExtension, [](Thing *self, void *, uint32_t iid, void **out, void *start) -> uint32_t {
                if (iid != cIDataListExtension::kIid || start) Die("extension", std::to_string(iid).c_str());
                if (!DataKind(self->index)) return fuzz::DirtyBool(false);
                A().data[self->index].count.Add();
                *out = &A().data[self->index];
                return fuzz::DirtyBool(true);
            });
        data.Do(&cIDataListExtension::GetListName,
                [](Thing *self, void *) -> const char * { return DataKind(self->index) == 1 ? "LotDate" : "LotData"; })
            .Do(&cIDataListExtension::GetSint32, [](Thing *self, void *, const char *name, int32_t *out) -> uint32_t {
                Log("data %d has %s", self->index, name);
                if (DataKind(self->index) == 2) return fuzz::DirtyBool(false);
                *out = self->index;
                return fuzz::DirtyBool(true);
            });

        node.Do(&cIShapeRefNode::AddShape, [](Thing *, void *, void *added) -> void { Log("node gets %s", Name(added).c_str()); })
            .Do(&cIShapeRefNode::RemoveShape, [](Thing *, void *, void *lost) -> void { Log("node loses %s", Name(lost).c_str()); })
            .Do(&cITransformNode::SetTranslation, [](Thing *, void *, const float *at) -> void { Log("node goes to %s", Words(at, 3).c_str()); });
        shape.Do(&cIShape::GetRenderInfo, [](Thing *, void *, cShapeLodInfo *out) -> void * {
                 std::memset(out, 0xa5, sizeof(*out)); // 0xa5d7f0 writes them all
                 out->mPartCount = A().parts;
                 return out;
             })
            .Do(&cIShape::RemovePart, [](Thing *, void *, int32_t lod) -> uint32_t { return Log("shape loses part %d", lod), 1; })
            .Do(&cIShape::AddPart, [](Thing *, void *, void *part, int32_t lod) -> uint32_t {
                Log("shape gets %s as part %d", Name(part).c_str(), lod);
                return 1;
            });
        manager.Do(&nTSSG::cISceneManager::AddNode, [](Plain *, void *, void *added) -> void { Log("scene gets %s", Name(added).c_str()); })
            .Do(&nTSSG::cISceneManager::RemoveNode, [](Plain *, void *, void *lost) -> void { Log("scene loses %s", Name(lost).c_str()); });
        detail.Do(&cIDisplayList::SetVector14c, [](Plain *, void *, const float *at) -> void { Log("no snow at %s", Words(at, 3).c_str()); });

        // Both faces of a scene object answer for it, and count the same.
        const auto isPerson = [](const FakeModel *model, uint32_t iid, void **out) -> uint32_t {
            Log("model%d interface %#x", model->id, iid);
            if (!A().isPerson) return fuzz::DirtyBool(false);
            A().personFace.count.Add();
            *out = &A().personFace;
            return fuzz::DirtyBool(true);
        };
        static const auto sIsPerson = isPerson;
        aggregate.On(0, [](FakeModel::Aggregate *self, void *, uint32_t iid, void **out) -> uint32_t { return sIsPerson(self->model, iid, out); });
        model.On(0, [](FakeModel *self, void *, uint32_t iid, void **out) -> uint32_t { return sIsPerson(self, iid, out); })
            .On(1, [](FakeModel *self, void *) -> uint32_t { return self->count.Add(); })
            .On(2, [](FakeModel *self, void *) -> uint32_t { return self->count.Drop(); });
        model.Do(&nTSSG::cIObject::GetOwner, [](FakeModel *self, void *) -> void * { return self->owner; })
            .Do(&nTSSG::cIObject::NearestPart, [](FakeModel *self, void *, const float *at) -> void * {
                Log("part of model%d near %s", self->id, Words(at, 3).c_str());
                return ObjectAt(A().nearest);
            })
            .Do(&nTSSG::cIObject::GetDrawMode, [](FakeModel *self, void *) -> int32_t { return 3 + self->id; })
            .Do(&nTSSG::cIObject::SetDrawMode, [](FakeModel *self, void *, int32_t mode) -> void { Log("model%d draw mode %d", self->id, mode); });
    }
    static uint32_t DataKind(int node) { return (A().dataLists >> (2 * node)) & 3; }

    void World()
    {
        using nTSWorld::cIPartitionManager;
        using nTSWorld::cIWorldDB;
        database.Do(&cIWorldDB::IsInside, [](Plain *, void *, const Tile *tile) -> uint32_t { return fuzz::DirtyBool(Bit(A().inside, TileHash(tile))); })
            .Do(&cIWorldDB::CountObjects, [](Plain *, void *, const Tile *tile) -> int32_t { return int32_t((TileHash(tile) + uint32_t(W().tileObjects)) % 3); })
            .Do(&cIWorldDB::GetPartitions, [](Plain *, void *) -> void * { return &A().partitions; });
        partitions
            .Do(&cIPartitionManager::GetRoomAtPosition, [](Plain *, void *, const float *at, int32_t kind, uint32_t exact) -> uint32_t {
                if (kind != 0 || !uint8_t(exact)) Die("room", std::to_string(kind).c_str());
                return 0x60000u | (Bit(A().outdoors, PointHash(at)) ? 0u : 3u);
            })
            .Do(&cIPartitionManager::WallOnCellEdge, [](Plain *, void *, const worlditer::TileCoordBit *edge) -> uint32_t {
                const Tile tile = {edge->x, edge->y, edge->level, 0, {}};
                if (!edge->bit || edge->bit > 0x20) Die("cell edge", std::to_string(edge->bit).c_str());
                // The walls of a tile: six in a row of the mask.
                int which = 0;
                while ((edge->bit >> which) != 1) ++which;
                return fuzz::DirtyBool(Bit(A().walls, uint32_t(which) + TileHash(&tile) % 5 * 6));
            });
    }
};

// ---- stand-ins, on both sides ----

struct ActionStands {
    static bool __cdecl Pool(const WorldPoint *point) { return Bit(gAction.pooled, PointHash(&point->x)); }
    static bool __cdecl RoadZone(const WorldPoint *point, uint32_t flags)
    {
        if (flags != 1 && flags != 4) Die("road zone", std::to_string(flags).c_str());
        return Bit(flags == 1 ? gAction.edgeRoad : gAction.laneRoad, PointHash(&point->x));
    }
    static bool __cdecl AnyCornerRaised(const Tile *tile) { return Bit(gAction.raised, TileHash(tile)); }
    static bool __cdecl AllCornersRaised(const int32_t *tile)
    {
        const Tile at = {tile[0], tile[1], tile[2], 0, {}};
        return Bit(gAction.aired, TileHash(&at));
    }
    static bool __cdecl Structure(const Tile *tile) { return Bit(gAction.structured, TileHash(tile)); }

    // A door's rectangles: two about its place, moved by its facing, in storage of the allocator service (0x7e95b0).
    static bool __cdecl DoorRects(cTSObject *door, const float *position, const int32_t *facing, int32_t layer, uint32_t allCells,
                                  FootprintCache *out)
    {
        const int id = static_cast<FakeObject *>(door)->id;
        Log("rects of object%d at %s facing %d, layer %d, %u", id, Words(position, 3).c_str(), *facing, layer, allCells & 0xff);
        if (!Bit(gAction.doorRects, uint32_t(id * 3 + layer))) return false;
        ++gAction.pushes;
        auto *const rects = static_cast<float *>(reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(gAllocator.vt[3])(&gAllocator, 32));
        for (int i = 0; i < 8; ++i) rects[i] = position[i & 1] + gAction.rects[id][i] + float(*facing) * 0.125f - float(layer) * 0.25f;
        out->mBegin = rects;
        out->mEnd = out->mCapacity = rects + 8;
        return true;
    }
    static FootprintCache *Footprint(const FakeObject *object, const float *position, int32_t facing)
    {
        static float words[kObjects][8];
        ++gAction.pushes;
        for (int i = 0; i < 8; ++i) words[object->id][i] = position[i & 1] + gAction.rects[object->id][i] - float(facing) * 0.125f;
        FootprintCache &cache = gAction.footprint[object->id];
        cache = {words[object->id], words[object->id] + 4 * (1 + object->id % 2), words[object->id] + 8, 0, 0, 0, 0};
        return &cache;
    }

    static ifaces::cITSPerson *__cdecl PersonOnLot(int32_t neighbor)
    {
        Log("person %d", neighbor);
        return neighbor % 5 < kSims ? reinterpret_cast<ifaces::cITSPerson *>(&gAction.sim[neighbor % 5].person) : nullptr;
    }
    static cITSFamily *__cdecl FamilyOf(uint32_t neighbor)
    {
        Log("family of %d", int32_t(neighbor));
        return neighbor % 4 < uint32_t(kFamilies) ? reinterpret_cast<cITSFamily *>(&gAction.family[neighbor % 4].family) : nullptr;
    }
    static cITSObject *__cdecl Simulation() { return gAction.noSimulation ? nullptr : reinterpret_cast<cITSObject *>(ObjectAt(kObjects - 1)); }
    static cRZString *__cdecl Money(int32_t amount)
    {
        TextAt(kMoney)->Sprintf("$%d", amount);
        return TextAt(kMoney);
    }
    static double __cdecl PriceLevel(uint32_t level) { return 0.5 + level * 0.125; }
    static cTSString *__fastcall LoadText(cTSString *self, void *, uint32_t table, uint32_t entry, uint32_t group, uint32_t type)
    {
        self->ConstructEmpty();
        table &= 0xffff, entry &= 0xffff;
        char text[16] = ""; // short: no allocation
        if (table != 0xef || !Bit(gAction.noNames, entry)) std::snprintf(text, sizeof(text), "%x/%x %%s", table, entry);
        self->mString.FromChar(text);
        Log("text %x/%x of %#x, %#x", table, entry, group, type);
        return self;
    }
    static nGZSceneGraph::NodeInterfaceRef *__fastcall NearestOfKind(nGZSceneGraph::NodeInterfaceRef *self, void *, FakeModel *node, uint32_t iid)
    {
        if (iid != nTSSG::cIObject::kIid) Die("nearest node", std::to_string(iid).c_str());
        FakeModel *const found = gAction.nearestKind < 0 || !node ? nullptr : &W().model[(node->id + gAction.nearestKind) % kObjects];
        if (found) found->count.Add();
        self->pointer = found;
        return self;
    }
    static nGZSceneGraph::cIGeometryNode **__cdecl BoxMesh(nGZSceneGraph::cIGeometryNode **out, const float *low, const float *high)
    {
        Log("box from %s to %s", Words(low, 3).c_str(), Words(high, 3).c_str());
        gAction.box.count.Add();
        *out = reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(&gAction.box);
        return out;
    }
    static void __cdecl BindItems(const char *material, cIGZUnknown *builder, cIGZUnknown *part)
    {
        Log("%s for %s and %s", material, Name(builder).c_str(), Name(part).c_str());
    }
    static cIGZCOM *__cdecl Com() { return reinterpret_cast<cIGZCOM *>(&gAction.com); }
    static void LogIds(const char *what, const MessageIdSet *ids, const void *target, const void *server)
    {
        Log("%s messages for %s, server %s", what, Name(target).c_str(), Name(server).c_str());
        for (const uint32_t id : *ids) Log("  %#x", id);
    }
    static void __fastcall AddNotifications(MessageIdSet *ids, void *, const void *target, const void *server)
    {
        LogIds("wants", ids, target, server);
    }
    static void __fastcall RemoveNotifications(MessageIdSet *ids, void *, const void *target, const void *server)
    {
        LogIds("drops", ids, target, server);
    }
};

struct ActionServices {
    Cell toolbar{0x10cc28c, &gAction.toolbar};
    Cell world{0x10cc298, &gWorld.worldDb}; // where rz/StaticGetters.h finds it
    Cell partitions{0x10cc2b0, &gAction.partitions};
    Cell services{0x10cc2a0, &gAction.services};
    Cell resources{0x10cc2d8, &gAction.resources};
    Cell detail{0x10f9028, &gAction.detail};
    shape::StandIn pool{0x7e1da0, &ObjectPlacement::IsDeckFoundationInsideCurvedPool, &ActionStands::Pool};
    shape::StandIn roadZone{0x7e1420, &worldheights::IsPointInLotRoadZone, &ActionStands::RoadZone};
    shape::StandIn anyCorner{0x7e2400, &worldheights::AnyCornerAboveGround, &ActionStands::AnyCornerRaised};
    shape::StandIn allCorners{0x7e1330, &ObjectPlacement::AllCornersAboveGround, &ActionStands::AllCornersRaised};
    shape::StandIn structure{0x7e5600, &worldheights::TileHasStructure, &ActionStands::Structure};
    shape::StandIn doorRects{0x7e95b0, &ObjectPlacement::CollectFootprintRects, &ActionStands::DoorRects};
    shape::StandIn personOnLot{0x54a160, &FindPersonOnLot, &ActionStands::PersonOnLot};
    shape::StandIn familyOf{0x54a5e0, &FamilyOfNeighbor, &ActionStands::FamilyOf};
    shape::StandIn simulation{0x54aaf0, &FindGlobalSimulationObject, &ActionStands::Simulation};
    shape::StandIn money{0x743c47, &UIMakeMoneyString, &ActionStands::Money};
    // What the price level's text (DescribePriceLevel, 0x54cda0) asks the lot's business.
    shape::StandIn priceLevel{0x54d1c0, &business_ui::PriceLevelFactor, &ActionStands::PriceLevel};
    shape::StandIn loadText{
        0x1d0e90, static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(&cTSString::Construct),
        &ActionStands::LoadText};
    shape::StandIn nearestOfKind{0x256d10, &nGZSceneGraph::NodeInterfaceRef::AssignNearestOfKind, &ActionStands::NearestOfKind};
    shape::StandIn boxMesh{0xaef5b0, &nGZSceneGraph::MakeBoxMesh, &ActionStands::BoxMesh};
    shape::StandIn bindItems{0xaed340, &nGZSceneGraph::BindNamedBuilderItems, &ActionStands::BindItems};
    shape::StandIn com{0x1ae18d, &GZCOM, &ActionStands::Com};
    shape::StandIn addNotifications{0x1c0458, &MessageIdSet::AddNotifications, &ActionStands::AddNotifications};
    shape::StandIn removeNotifications{0x1c081e, &MessageIdSet::RemoveNotifications, &ActionStands::RemoveNotifications};

    ActionServices()
    {
        for (cRZString *&text : gAction.text) {
            if (text) continue;
            text = new cRZString;
            text->AddRef();
            text->FromChar("fifteen letters");
        }
        gAction.dialogs = gAction.travels = gAction.lotRequests = gAction.clicksSent = gAction.tooltips = gAction.casts = gAction.pushes = 0;
    }

    void Reset(Rng &rng)
    {
        static ActionTables tables;
        ActionWorld &a = gAction;
        World &w = gWorld;
        w.globals.vt = tables.globals.Slots();
        w.worldDb.vt = tables.database.Slots();
        w.sceneSystem.vt = tables.scene.Slots();
        w.strategies.vt = tables.strategies.Slots();
        w.window.vt = tables.window.Slots();
        w.messageServer.vt = tables.messageServer.Slots();
        w.settings.vt = tables.settings.Slots();
        // CompareSides puts these cells back.
        *GameAddress<const void *>(0x10cc2a8) = &a.controller;
        *GameAddress<const void *>(0x10cc460) = &a.manager;
        *GameAddress<const void *>(0x10c9378) = &a.framework;
        PlaceAll(tables);
        w.noObjectTable = false;
        tables.objectTable.Use(&w.objects);
        for (int i = 0; i < kObjects; ++i) ResetObject(rng, tables, i);
        ResetTown(rng);
        Point(rng);
    }

    // What the game would say now: something else is under the mouse, a sim has grown, another lot is there.
    static void Point(Rng &rng)
    {
        ActionWorld &a = gAction;
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        a.selected = rng.Chance(88) ? int(rng.Below(kSims)) : -1;
        for (Sim &sim : a.sim) {
            sim.pet = rng.Chance(8);
            sim.busy = rng.Chance(8);
            sim.forced = rng.Chance(8);
            sim.age = rng.Chance(15) ? 0 : 1 + int(rng.Below(4));
        }
        a.interactive = mask();
        a.changed = rng.Chance(40) ? 1 + int(rng.Below(2)) : 0;
        a.gone = -1;
        gWorld.objects.created = rng.Chance(92) ? int32_t(kSims + rng.Below(kObjects - kSims - 1)) : -1;
        gWorld.treeSim.answer = rng.Chance(60);
        for (bool &installed : a.installed) installed = rng.Chance(92);
        a.findsText = rng.Chance(75);

        a.hoodName = rng.Chance(10) ? "Tutorial" : "N001";
        a.noHood = rng.Chance(8);
        a.vacationHood = rng.Chance(50);
        a.clickable = rng.Chance(75);
        a.hasClickable = rng.Chance(70);
        a.pendingSave = rng.Chance(80);
        a.lotFlagsLocked = rng.Chance(40);
        a.noTravelRecord = rng.Chance(12);
        a.noSimulation = rng.Chance(12) || a.noHood; // see the narrowings of 0x68c624
        a.noServices = rng.Chance(8);
        *GameAddress<const void *>(0x10cc2a0) = a.noServices ? nullptr : &a.services;
        a.noThumbnails = rng.Chance(8);
        a.treesAgree = rng.Chance(85);
        a.ownsLot = rng.Chance(40);
        const auto family = [&rng] { return rng.Chance(45) ? -1 : int(rng.Below(kFamilies)); };
        a.resident = family();
        a.business = family();
        a.played = rng.Chance(80) ? int(rng.Below(kFamilies)) : -1;
        a.playsLot = a.played >= 0 && rng.Chance(80); // the same
        static constexpr uint32_t kAnswers[] = {cGZWinMsgBox::kButtonYes, cGZWinMsgBox::kButtonYes, cGZWinMsgBox::kButtonYes,
                                                cGZWinMsgBox::kButtonNo,  cGZWinMsgBox::kButtonNo,  cGZWinMsgBox::kButtonCancel,
                                                cGZWinMsgBox::kButtonOK};
        for (uint32_t &answer : a.answers) answer = rng.Pick(kAnswers);
        a.asked = 0;
        for (Lot &lot : a.lot) {
            static constexpr uint32_t kTypes[] = {0, 0, 0, 1, 1, 5, 5, 8, 9, 2};
            static constexpr int32_t kOwners[] = {-1, 0, 1, 2, 3, 4};
            lot.type = rng.Pick(kTypes);
            lot.baseType = rng.Pick(kTypes);
            lot.flags = rng.Next() & (rng.Chance(75) ? ~0x40u : ~0u);
            lot.owner = rng.Pick(kOwners);
        }

        a.controlsPets = rng.Chance(40);
        a.showsXRay = rng.Chance(75);
        a.namesEverything = rng.Chance(20);
        a.noWeather = rng.Chance(8);
        a.snowKind = rng.Chance(80) ? 1 : rng.Below(3);
        a.snowLevel = rng.Below(4);
        a.noCameras = rng.Chance(5);
        a.noCamera = rng.Chance(5);
        a.isFirstPerson = rng.Chance(8);
        a.noStrategies = rng.Chance(5);
        a.castHits = rng.Chance(92);
        a.hits = 1 + int(rng.Below(kHits));
        for (int i = 0; i < kHits; ++i) a.hit[i].parent = i + 1 < a.hits ? &a.hit[i + 1] : nullptr;
        a.dataLists = rng.Next() | rng.Next();
        a.unknownLots = mask() & mask();
        a.lotAnswers = rng.Chance(92);
        a.noProduct = rng.Chance(20);

        a.picked = rng.Chance(50) ? &gWorld.model[rng.Below(kObjects)] : nullptr;
        a.nearest = int(rng.Below(kObjects));
        a.nearestKind = rng.Chance(8) ? -1 : rng.Chance(80) ? 0 : 1;
        a.isPerson = rng.Chance(40);
        a.onSurface = rng.Chance(75);
        const float at[3] = {rng.Quarter(2, 24), rng.Quarter(2, 24), FromBits(int32_t(rng.Below(3)))};
        std::memcpy(a.at, at, sizeof(at));
        a.inside = mask() | mask();
        a.raised = mask() & mask();
        a.aired = mask() | mask();
        a.structured = mask() & mask();
        a.pooled = mask() & mask();
        a.outdoors = mask() | mask();
        a.laneRoad = mask() & mask();
        a.edgeRoad = mask() & mask();
        a.walls = mask();
        gWorld.placeable = mask() | mask();
    }

private:
    static void PlaceAll(ActionTables &t)
    {
        ActionWorld &a = gAction;
        for (int i = 0; i < kSims; ++i) Place(a.sim[i].person, t.sim, "sim", i);
        for (int i = 0; i < kFamilies; ++i) Place(a.family[i].family, t.family, "family", i);
        for (int i = 0; i < kLots; ++i) {
            Place(a.lot[i].info, t.lot, "lot", i);
            Place(a.lot[i].base, t.baseLot, "baselot", i);
        }
        Place(a.controller, t.controller, "controller");
        Place(a.hood, t.hood, "hood");
        Place(a.neighborhood, t.neighborhood, "neighborhood");
        Place(a.families, t.families, "families");
        Place(a.bridge, t.bridge, "bridge");
        Place(a.toolbar, t.toolbar, "toolbar");
        Place(a.weather, t.weather, "weather");
        Place(a.folder, t.folder, "folder");
        Place(a.travelRecord, t.record, "travelrecord");
        Place(a.catalog, t.catalog, "catalog");
        Place(a.partitions, t.partitions, "walls");
        Place(a.detail, t.detail, "detail");
        Place(a.services, t.services, "services");
        Place(a.thumbnails, t.thumbnails, "thumbnails");
        Place(a.picture, t.counted, "picture");
        Place(a.resources, t.resources, "resources");
        Place(a.framework, t.framework, "framework");
        Place(a.com, t.com, "com");
        Place(a.cameras, t.cameras, "cameras");
        Place(a.root, t.root, "root");
        Place(a.otherMessage, t.otherMessage, "othermessage");
        Place(a.manager, t.manager, "manager");
        for (int i = 0; i < 4; ++i) Place(a.stock[i], t.stock, "marker", i);
        for (int i = 0; i < kHits; ++i) {
            Place(a.hit[i], t.hit, t.face, "hit", i);
            Place(a.data[i], t.data, t.face, "data", i);
        }
        Place(a.shape, t.shape, t.face, "shape");
        Place(a.node, t.node, t.face, "node");
        Place(a.box, t.thing, t.face, "box");
        Place(a.product, t.thing, t.productFace, "product");
        Place(a.camera, t.thing, t.cameraFace, "camera");
        Place(a.firstPerson, t.thing, t.face, "firstperson");
        Place(a.personFace, t.thing, t.face, "personface");
    }

    static void ResetObject(Rng &rng, ActionTables &tables, int i)
    {
        World &w = gWorld;
        FakeObject &o = w.object[i];
        tables.objects.Use(&o);
        tables.infos.Use(&w.info[i]);
        w.model[i].vt = tables.model.Slots();
        w.model[i].aggregate.vt = tables.aggregate.Slots();
        static constexpr int32_t kKinds[] = {2, 8, 8, 9, 0x13, 0x13, 4, 4};
        o.kind = i < kSims ? 2 : rng.Pick(kKinds);
        o.attribute[0x3b] = uint16_t(rng.Chance(30) ? 0xa7 : rng.Below(200));
        o.attribute[0x6a] = uint16_t(rng.Next() & (rng.Chance(40) ? ~0u : ~1u));
        o.attribute[0x10] = uint16_t(rng.Chance(85) ? rng.Below(kObjects) : 0xffff); // the article of an out-of-stock sign
        for (const int word : {1, 0xb}) o.attribute[0x20 + word] = uint16_t(rng.Below(5));
        o.attribute[0x2c] = uint16_t(rng.Below(16));
        o.arguments[0] = int32_t(rng.Below(12)) - 1;
        o.worth = int32_t(rng.Below(40)) * 8;
        o.fixed[0] = int32_t(rng.Below(8)) + 1;
        o.fixed[1] = int32_t(rng.Below(8)) + 1;
        o.footprint = &ActionStands::Footprint;
        w.master[i].dataId = rng.Chance(25) ? kOutOfStockSign : 500u + uint32_t(i);
        static constexpr int32_t kTypes[] = {0xa5, 0xac, 0xb7, 0xb7, 0xcc, 0xcc, 0xcb, 1};
        gAction.definition[i].type = rng.Pick(kTypes) | (rng.Chance(20) ? 0x10000 : 0); // read as a 16-bit word
        w.info[i].definition = rng.Chance(92) ? reinterpret_cast<FakeDefinition *>(&gAction.definition[i]) : nullptr;
        // Two rectangles about the object's place.
        for (int r = 0; r < 8; r += 4) {
            for (int c = 0; c < 2; ++c) {
                gAction.rects[i][r + c] = float(int32_t(rng.Below(12)) - 8) * 0.125f;
                gAction.rects[i][r + c + 2] = gAction.rects[i][r + c] + float(rng.Below(10)) * 0.125f;
            }
        }
    }

    static void ResetTown(Rng &rng)
    {
        ActionWorld &a = gAction;
        const auto mask = [&rng] { return rng.Next() ^ (rng.Next() << 12); };
        a.kind14 = mask() & mask();
        a.kind144 = mask() & mask() & mask();
        a.letsThrough = mask() & mask();
        a.letsOthersThrough = mask() & mask();
        a.field2B = mask() & mask();
        a.forSale = mask() & mask();
        a.kind50 = mask();
        a.doorRects = mask() | mask();
        a.noNames = mask() & mask();
        a.noInfos = mask() & mask() & mask();
        for (Sim &sim : a.sim) {
            static constexpr uint16_t kNumbers[] = {0, 1, 5, 31999, 32000, 32001, 0xffff, 0x8001};
            sim.familyNumber = rng.Pick(kNumbers);
            sim.standing = uint16_t(rng.Next() & (rng.Chance(25) ? ~0u : ~2u));
            sim.monster = uint16_t(rng.Next());
        }
        for (int i = 0; i < kFamilies; ++i) {
            a.family[i].lots = mask();
            a.family[i].vacationLot = int32_t(rng.Below(4)) - 1;
            char name[16];
            std::snprintf(name, sizeof(name), rng.Chance(20) ? "" : "Family%d", i);
            TextAt(kFamilyName + i)->FromChar(name);
        }
        for (int i = 0; i < kLots; ++i) {
            char name[16];
            std::snprintf(name, sizeof(name), rng.Chance(10) ? "" : "Lot%d", i);
            TextAt(kLotName + i)->FromChar(name);
        }
        TextAt(kTitle)->FromChar("Title");
        TextAt(kNothingToDo)->FromChar("Nothing");
        a.parts = rng.Below(3);
    }
};

// The references that the texts of the world have.
inline void LogTexts()
{
    for (int i = 0; i < kTexts; ++i) {
        const uint32_t count = TextAt(i)->AddRef() - 1;
        TextAt(i)->Release();
        if (count != 1) Log("text %d counted %u", i, count);
    }
}

inline ifaces::cITSPerson *AsPerson(Sim &sim) { return reinterpret_cast<ifaces::cITSPerson *>(&sim.person); }

} // namespace actionfx
