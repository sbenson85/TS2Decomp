#include "sg/cObjectPrimitives.h"

#include "cas/AgeBits.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSimOutfitData.h"
#include "compgeom/CompGeom.h"  // RigidTransform3 (RayTrace's frames)
#include "compgeom/Linear3.h"   // cRay3 (RayTrace's ray)
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/TokenStringOwner.h"
#include "ifaces/cILightingManager.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectDefinition.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSBehaviorNode.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSPersistSystem.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSTreeStackElem.h"
#include "ifaces/ObjectTracker.h"       // RayTrace: a forwarding end's main object
#include "ifaces/ObjectTrackerHost.h"
#include "rz/GameAllocator.h"   // GZServiceAllocator (the id list's storage)
#include "rz/RZAutoRef.h"     // ResetVirtualBase (the held scene object, SnapInto)
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"     // GetCachedMessageServer
#include "rz/ServiceGetters.h"      // CachedServiceGetter (the persist system, the CAS system)
#include "rz/Singleton_20ddfb.h"    // TSGlobals (the simulator's globals, ifaces::cITSGlobals)
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "sg/SGLightingReceivers.h"
#include "sg/SGNodeInterfaces.h"    // RayTrace: the scene, its hits and their frames
#include "sg/SGUtilities.h"         // GrowByShapeBounds (RayTrace's bounds centres)
#include "sg/SgSystemService.h"     // GetCachedStateService (ChangeLight's lighting manager, RayTrace's scene)
#include "sg/cIPerson.h"
#include "sg/cQueryStrategyManager.h"
#include "ts/cTSString.h"           // ChangeLight's light name
#include "world/WorldService.h"     // GetWorldDB (RayTrace's floor test)
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"

#include <bit>
#include <cstring>
#include <vector>
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cRZMessage2Standard.h"
#include "ifaces/cTSTreeSim.h"

namespace nTSSG {

namespace {

using ifaces::cITSNeighbor;
using ifaces::cTSObject;
using ifaces::cTSTreeStackElem;
using nTSCASCore::CASItem;
using nTSCASCore::CASItemVector;
using nTSCASCore::CASRef;
using nTSCASCore::SkinKey;

// The simulator's error codes MakeNewCharacter throws (as a short, like the primitives' dispatcher catches them).
constexpr short kErrorLocalIndex = 0x08;      // a local index past the element's locals
constexpr short kErrorNoStackObject = 0x15;
constexpr short kErrorNotNeighbour = 0x37;
constexpr short kErrorNoCharacterList = 0x6c; // the stack object's count (slot 266) is not positive
constexpr short kErrorChildCount = 0x76;      // outside 1..10
constexpr short kErrorNoDefinition = 0x7a;
constexpr short kErrorDefinitionNotAllowed = 0x94;
constexpr short kErrorBadParents = 0x9e;      // also an age index outside 0..3

// Operand bytes (offsets into the primitive's operand; see the header).
constexpr int kNewSimArgLocal = 4, kAgeMaskLocal = 5, kGenderLocal = 6, kParentBKind = 7, kParentBId = 8,
              kParentAKind = 0xa, kParentAId = 0xb, kFlags = 0xd, kOutfitSource = 0xe, kAgeIndexLocal = 0x12,
              kMessageFlags = 0x13;
constexpr uint8_t kFlagChild = 1, kFlagParentANeighbour = 2, kFlagParentBNeighbour = 4, kFlagDefinitionFromArgs = 8,
                  kFlagDefinitionFromInventory = 0x10, kFlagOutfitSource = 0x40, kFlagOutfitSourceFromArgs = 0x80;
constexpr uint8_t kNoMessage = 1;

// The stack object's id list: its storage comes from the allocator service (the game's push_back 0x26b9a0 grows it
// through 0x256300, which allocates with the service's slot 3 and frees with 0x197100).
using CharacterIds = std::vector<int16_t, GZServiceAllocator<int16_t>>;

// The neighbour's slot 19 (ts/cTSNeighbor.h: 1 a human, 2 and 4 a large and a small dog, 8 a cat).
struct cITSNeighborSpeciesSlot : padslots::PadAfter<cIGZUnknown, 16> {
    virtual uint32_t GetSpeciesMask() = 0; // slot 19
};

// Slot 3 of an object's slot-list entries (cITSObjectSlot / cITSRoutingSlot, ts/cITSSlot.h): the entry's cITSSlot face.
// RayTrace (0x268b70) only tests it.
struct SlotEntryFace : padslots::PadAfter<cIGZUnknown, 0> {
    virtual uint32_t AsSlot() = 0; // slot 3
};

constexpr uint32_t kRestrictionField = 9, kRestricted = 0x11;
constexpr uint32_t kDogMask = 6; // the two dog species

constexpr int32_t kMaxChildren = 10;
constexpr uint32_t kDowntownieSource = 1;
constexpr const char *kDowntownieBin = "EP2 Downtownie Bin";
constexpr uint32_t kBinIid = 0x6c4f3599;
constexpr uint32_t kOutfitResourceType = 0xac598eac, kOutfitIid = 0xac598ea8;
constexpr uint32_t kFilterKind = 1;
constexpr uint32_t kNewSimOutfitKind = 7, kNewSimNow = 1, kChildNow = 0;
constexpr uint32_t kCharactersMadeMessage = 0xad90f890;
constexpr uint32_t kAgeRandomBits = 6, kGenderRandomScale = 100, kGenderRandomHalf = 50;
constexpr uint32_t kGenderOne = 1, kGenderTwo = 2;

void *PersistSystem() { return CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); }
nTSCASCore::cITSCASSystem *CASSystem()
{
    return CachedService<nTSCASCore::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
}

// The element's local `index` (an operand byte), sign-extended; past the locals the simulator's error 8.
int32_t Local(cTSTreeStackElem *elem, uint32_t index)
{
    if (index >= elem->GetLocalCount()) throw kErrorLocalIndex;
    return static_cast<int16_t>(elem->GetLocal(static_cast<int32_t>(index)));
}

bool Restricted(void *record)
{
    return As<ifaces::cITSObjectSelector>(record)->GetDefinition() &&
           As<ifaces::cITSObjectDefinition>(As<ifaces::cITSObjectSelector>(record)->GetDefinition())
                   ->GetField(kRestrictionField) == kRestricted;
}

// A parent's neighbour: by neighbour id, or through the object of that id (its info's key); null when no such object.
cITSNeighbor *ParentNeighbour(ifaces::cITSNeighborManager *neighbours, ifaces::GscObjectTable *objects, int32_t id,
                              bool byNeighbourId)
{
    if (byNeighbourId) {
        cITSNeighbor *const neighbour = neighbours->GetNeighbor(id, 1);
        if (!neighbour) throw kErrorNotNeighbour;
        return neighbour;
    }
    void *const object = objects->FindObject(id);
    if (!object) return nullptr;
    cITSNeighbor *const neighbour =
        neighbours->FindNeighborByKey(As<cTSObject>(object)->GetObjectInfo()->GetDataId());
    if (!neighbour) throw kErrorNotNeighbour;
    return neighbour;
}

struct HeldMessage {
    cRZMessage2Standard *mMessage;
    explicit HeldMessage(cRZMessage2Standard *message) : mMessage(message) {}
    HeldMessage(const HeldMessage &) = delete;
    HeldMessage &operator=(const HeldMessage &) = delete;
    ~HeldMessage()
    {
        if (mMessage) As<ifaces::cRZMessage2Standard>(mMessage)->Release(); // receiver: cRZMessage2Standard (Release)
    }
};

void PostCharactersMade(int32_t count)
{
    cRZMessage2Standard *const message = new cRZMessage2Standard;
    if (message) static_cast<cIGZUnknown *>(message)->AddRef(); // receiver: cRZMessage2Standard (AddRef)
    HeldMessage held(message);
    // ORIGINAL-BUG: a failed allocation is not checked here: the null message is called.
    As<ifaces::cRZMessage2Standard>(message)->SetId(kCharactersMadeMessage); // receiver: cRZMessage2Standard
    As<ifaces::cRZMessage2Standard>(message)->SetValue0(count);                 // receiver: cRZMessage2Standard
    // post (not null-checked, as the original)
    As<ifaces::cIGZMessageServer2>(GetCachedMessageServer())->MessagePost(message, false);
}

// The child path, second pass: whether Create-a-Sim has finished every id the list holds (its slot 12 per id, each
// asked even after one says no).
int32_t ChildrenDone(const CharacterIds &ids)
{
    uint8_t done = 1;
    for (const int16_t id : ids) {
        bool result = true;
        // GetResult's byte answer, as the original ands it in
        done &= static_cast<uint8_t>(CASSystem()->GetResult(static_cast<uint32_t>(int32_t(id)), &result));
    }
    return done ? 1 : 2;
}

// The outfit candidates of an object definition's resource group: the outfits (type kOutfitResourceType) the persist
// system lists and loads whose ages and genders are zero or meet the masks. `ref` is the caller's working reference:
// it ends holding the last outfit kept (or null).
void AddDefinitionOutfits(void *record, uint32_t ageMask, uint32_t gender, std::vector<CASRef> &candidates, CASRef &ref)
{
    auto *const persist = As<ifaces::cITSPersistSystem>(PersistSystem());
    std::vector<SkinKey, GZServiceAllocator<SkinKey>> keys;
    persist->ListKeys(&keys, As<cITSObjectFileRef>(As<ifaces::TokenObjectInfo>(record)->GetFileRef())->GetGroup(), kOutfitResourceType);
    for (const SkinKey &key : keys) {
        if (key.type != kOutfitResourceType) continue;
        ref.Assign(nullptr);
        if (!persist->GetResource(reinterpret_cast<const Key16 *>(&key), kOutfitIid, ref.AsPPVoid(), 0u, 0u)) continue;
        void *const outfit = ref.Get();
        auto *const masks = static_cast<nTSCASCore::cITSSimOutfitData *>(outfit);
        const bool agesMatch = masks->GetAges() == 0 || (ageMask & masks->GetAges()) != 0;
        if (agesMatch && (masks->GetGenders() == 0 || (gender & masks->GetGenders()) != 0))
            candidates.push_back(ref);
        else
            ref.Assign(nullptr);
    }
}

// The outfit candidates of a CAS bin: the property sets (each row's refs[5]) of its fragments that meet the masks and
// the age index's bit.
void AddBinOutfits(void *bin, uint32_t ageMask, uint32_t gender, int32_t ageIndex, std::vector<CASRef> &candidates)
{
    CASItemVector rows;
    const uint32_t ageBit = AgeIndexBit(static_cast<uint32_t>(ageIndex));
    CASSystem()->FilterFragments(bin, &rows, ageMask, gender, ageBit, nullptr, nullptr, kFilterKind);
    for (const CASItem &row : rows) {
        if (!row.refs[5].Get()) continue;
        const CASRef propertySet = row.refs[5];
        candidates.push_back(propertySet);
    }
}

// ---- RunPrimitive's ----
constexpr uint32_t kAggregateFace = 0x13c; // `this` of the aggregate bodies

// The SimAntics opcodes RunPrimitive acts on (docs/subsystems.md, the primitive table).
constexpr int16_t kOpExpression = 2, kOpMakeNewCharacter = 0x13, kOpSnap = 0x2e, kOpChangeLight = 0x6f,
                  kOpSnapInto = 0x71, kOpRayTrace = 0x78, kOpChangeOutfit = 0x79;
constexpr short kErrorNoObject = 0x17;

// Expression's operand: the data owner byte (+0xa) and its field word (+4).
constexpr int kExpressionField = 4, kExpressionOwner = 0xa;
constexpr uint8_t kOwnerAttribute = 3, kStackObjectAttribute = 4, kOwnerPersonData = 0x12,
                  kStackObjectPersonData = 0x13;
constexpr uint16_t kAttribute0 = 0, kPersonData51 = 0x51;
constexpr uint32_t kPersonIid = 0x5a69d3d5; // ifaces::cITSPerson
constexpr uint32_t kPersonDataFlag = 1;

// SnapInto's operand: the target's kind byte (+4) and id word (+5), as the owner's resolver reads them.
constexpr int kSnapIntoKind = 4, kSnapIntoId = 5;
// The target's FindModelInterface (class, iid, reference) puts its scene object (cIObject) into the reference.
constexpr uint32_t kModelClass = 0xfa1c39f7;
// The aggregate's component face, asked after SnapInto: its slot 10 (no arguments).

constexpr uint32_t kTryEventKind = 1;
constexpr const char *kTryElementEvent = "OnTryElement";
constexpr uint32_t kSceneNodeIid = 0xfa1c39ed;
constexpr uint32_t kTrackerIid = 0x5a6216f6;

cObjectMembers *FromAggregate(void *aggregate)
{
    return reinterpret_cast<cObjectMembers *>(static_cast<uint8_t *>(aggregate) - kAggregateFace);
}

template <typename T> T OperandRead(const uint8_t *operand, int offset)
{
    T value;
    std::memcpy(&value, operand + offset, sizeof value);
    return value;
}

// A reference released (slot 2) when the scope ends, as the original's unwind does.
struct ReleasedRef {
    void *mObject = nullptr;
    ReleasedRef() = default;
    ReleasedRef(const ReleasedRef &) = delete;
    ReleasedRef &operator=(const ReleasedRef &) = delete;
    ~ReleasedRef()
    {
        if (mObject) static_cast<cIGZUnknown *>(mObject)->Release(); // cITSPerson
    }
};

// A face released through its virtual base (the vbptr at +4, the base at its table's second entry) at scope end.
struct ReleasedThroughBase {
    void *mFace = nullptr;
    ReleasedThroughBase() = default;
    ReleasedThroughBase(const ReleasedThroughBase &) = delete;
    ReleasedThroughBase &operator=(const ReleasedThroughBase &) = delete;
    ~ReleasedThroughBase()
    {
        if (!mFace) return;
        uint8_t *const vbptr = static_cast<uint8_t *>(mFace) + 4;
        static_cast<cIGZUnknown *>(static_cast<void *>(vbptr + (*reinterpret_cast<const int32_t *const *>(vbptr))[1]))
            ->Release(); // the base's Release
    }
};

// Helper context binding `cObjectMembers *` so primitive helpers are methods rather than free functions.
struct PrimitivesContext {
    cObjectMembers *mSelf;

    // Two of the owner's arguments as one dword: `low` in the low word (zero-extended), `high` above it. The owner is
    // asked twice (the original's two GetOwner calls), the high argument first.
    uint32_t ArgumentPair(uint32_t low, uint32_t high) const
    {
        cTSObject *const lowOwner = mSelf->Face()->GetOwner();
        cTSObject *const highOwner = mSelf->Face()->GetOwner();
        const int32_t hi = highOwner->GetArgument(high);
        return static_cast<uint16_t>(lowOwner->GetArgument(low)) | (static_cast<uint32_t>(hi) << 16);
    }

    // A parent as the owner's slot 6 object resolves it from its operand kind and id.
    int32_t ResolveParent(uint8_t kind, uint16_t id) const
    {
        void *const resolver = reinterpret_cast<void *>(As<ifaces::cTSObject>(mSelf->mOwner)->GetTreeSim());
        return static_cast<int16_t>(
            As<ifaces::cTSTreeSim>(resolver)->ReadOperand(uint32_t(kind), uint32_t(id), 0u, 0u, 0u, 0u, 0u));
    }

    // The owner's resolver as ChangeOutfit reaches it: through the face's owner (slot 120) rather than the member.
    int32_t ResolveThroughFace(uint8_t kind, uint16_t id) const
    {
        void *const owner = mSelf->Face()->GetOwner(); // receiver: cTSObject
        void *const resolver = reinterpret_cast<void *>(As<ifaces::cTSObject>(owner)->GetTreeSim());
        return static_cast<int16_t>(
            As<ifaces::cTSTreeSim>(resolver)->ReadOperand(uint32_t(kind), uint32_t(id), 0u, 0u, 0u, 0u, 0u));
    }

    // A value an operand bit takes from the owner's argument instead; outside 0..max it becomes the fallback.
    int32_t LightInput(bool fromArgument, uint32_t argument, int32_t operandValue, int32_t max, int32_t fallback) const
    {
        const int32_t value = fromArgument ? mSelf->mOwner->GetArgument(argument) : operandValue;
        return (value > max || value < 0) ? fallback : value;
    }

    // The object an Expression's data owner names: the owner, or with `stackObject` the stack object. The owner is asked
    // for first either way, as the original does; a missing object is the error 0x17.
    cTSObject *ExpressionObject(cTSTreeStackElem *elem, bool stackObject) const
    {
        cTSObject *object = mSelf->Face()->GetOwner();
        if (stackObject) {
            ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
            object = As<cTSObject>(objects->FindObject(static_cast<int16_t>(elem->GetStackObjectId())));
        }
        if (!object) throw kErrorNoObject;
        return object;
    }

    // Expression (2): the copies of attribute 0 and person data 0x51 the object keeps, refreshed when the operand names
    // them.
    void RefreshExpressionCopies(cTSTreeStackElem *elem, const uint8_t *operand) const
    {
        const uint8_t owner = operand[kExpressionOwner];
        if ((owner == kOwnerAttribute || owner == kStackObjectAttribute) &&
            OperandRead<uint16_t>(operand, kExpressionField) == kAttribute0) {
            cTSObject *const object = ExpressionObject(elem, owner == kStackObjectAttribute);
            mSelf->mAttribute0 = static_cast<int16_t>(object->GetAttribute(kAttribute0));
        }
        if ((owner == kOwnerPersonData || owner == kStackObjectPersonData) &&
            OperandRead<uint16_t>(operand, kExpressionField) == kPersonData51) {
            cTSObject *const object = ExpressionObject(elem, owner == kStackObjectPersonData);
            ReleasedRef person;
            if (object->QueryInterface(kPersonIid, &person.mObject))
                mSelf->mPersonData51 = static_cast<int16_t>(
                    As<ifaces::cITSPerson>(person.mObject)->GetPersonData(kPersonData51, kPersonDataFlag));
        }
    }

    // SnapInto (0x71): the target's scene object becomes the held one (+0x90) and hears the tree event; then the
    // aggregate's cIPerson face, if any, restarts its queue.
    void SnapIntoTarget(const uint8_t *operand, int32_t *result) const
    {
        ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
        const int32_t id = ResolveParent(operand[kSnapIntoKind], OperandRead<uint16_t>(operand, kSnapIntoId));
        void *const target = objects->FindObject(id);
        if (!target) throw kErrorNoObject;
        RZAutoRef *const held = reinterpret_cast<RZAutoRef *>(&mSelf->mHeld90)->ResetVirtualBase();
        if (As<cTSObject>(target)->FindModelInterface(kModelClass, cIObject::kIid, reinterpret_cast<void **>(held)))
            *result = mSelf->mHeld90->OnEvent(kTryEventKind, kTryElementEvent);
        ReleasedThroughBase component;
        if (mSelf->Aggregate()->QueryInterface(cIPerson::kIid, &component.mFace))
            static_cast<cIPerson *>(component.mFace)->RestartQueue();
    }

    // An end of the ray: the object the operand names (kind byte, id word, through the owner's resolver) and the scene
    // node (cIObject) of the object that stands for it: itself, or when it forwards its primitives its tracker's main
    // object.
    cTSObject *EndObject(ifaces::GscObjectTable *objects, const uint8_t *param, int kindAt, int idAt, void **node) const
    {
        cTSObject *const object =
            As<cTSObject>(objects->FindObject(ResolveParent(param[kindAt], OperandRead<uint16_t>(param, idAt))));
        if (!object) throw kErrorNoObject;
        cTSObject *main = object;
        if (object->ForwardsPrimitives()) {
            ReleasedRef tracker;
            object->QueryInterface(kTrackerIid, &tracker.mObject);
            // ORIGINAL-BUG: the tracker is not checked; a forwarding object without one crashes here.
            main = As<ifaces::ObjectTracker>(tracker.mObject)->GetHost()->GetMainObject();
        }
        if (!main) throw kErrorNoObject;
        main->FindModelInterface(kModelClass, kSceneNodeIid, node);
        if (!*node) throw kErrorNoObject;
        return object;
    }
};

// ---- ChangeLight's and ChangeOutfit's ----
// ChangeLight's operand.
constexpr int kLightFlags = 5, kLightTargetKind = 6, kLightTargetId = 7, kLightValue = 9, kLightPercent = 0xb,
              kLightName = 0xc;
constexpr uint8_t kLightValueFromArgument = 1, kLightPercentFromArgument = 2;
constexpr uint32_t kLightValueArgument = 1, kLightPercentArgument = 0;
constexpr int32_t kLightValueMax = 300, kLightValueDefault = 10, kLightPercentMax = 100, kLightPercentDefault = 50;
constexpr double kPercent = 100.0;
constexpr uint8_t kNoLightName = 0xff;
constexpr uint16_t kLightNameTable = 0x8e; // the stack object's string table of light names
constexpr uint8_t kLightNameLoadFlags = 1;
constexpr short kErrorNoStackObjectForName = 0x0a, kErrorNoSceneNode = 0x4c, kErrorEmptyLightName = 0x4d;

// ChangeOutfit's operand.
constexpr int kOutfitFlags = 4, kOutfitIndexKind = 5, kOutfitIndexId = 6, kOutfitValue = 8, kOutfitIndex = 0xc,
              kOutfitTargetKind = 0xd, kOutfitTargetId = 0xe;
constexpr uint8_t kOutfitFromStackObject = 1, kOutfitFromOperand = 2, kOutfitIndexResolved = 4, kOutfitApply = 8,
                  kOutfitLastArgument = 0x10, kOutfitClearPersonData = 0x20, kOutfitFromArguments = 0x40;
constexpr uint32_t kOutfitLowArgument = 0, kOutfitHighArgument = 1;
constexpr uint32_t kClearedPersonData[2] = {0x77, 0x78};
constexpr short kErrorOutfitNoTarget = 0x32, kErrorOutfitNotPerson = 0x1c;

// Storage for cTSString, which is still hook-shaped (Construct/Destruct only) in ts/cTSString.h.
template <class T> union Unconstructed {
    T mValue;
    Unconstructed() {}
    ~Unconstructed() {}
    Unconstructed(const Unconstructed &) = delete;
    Unconstructed &operator=(const Unconstructed &) = delete;
};

// The light's name: entry (signed) + 1 of the stack object's string table 0x8e, loaded with flags 1.
void LoadLightName(ifaces::GscObjectTable *objects, cTSTreeStackElem *elem, uint8_t entry, cRZString &name)
{
    void *const stackObject = objects->FindObject(static_cast<int16_t>(elem->GetStackObjectId()));
    if (!stackObject) throw kErrorNoStackObjectForName;
    const uint32_t group = As<ifaces::TokenStringOwner>(As<cTSObject>(stackObject)->GetTreeOwner())->GetPrivateGroup();
    // Built and destroyed by hand: a load that throws destroys the string itself.
    Unconstructed<cTSString> loader;
    cTSString &text = loader.mValue;
    text.Construct(kLightNameTable, static_cast<uint16_t>(static_cast<int8_t>(entry) + 1), group, kLightNameLoadFlags,
                   cTSString::kStringTableType);
    name.mString = text.mString.mString;
    text.Destruct();
    if (name.mString.empty()) throw kErrorEmptyLightName;
}

// ---- RayTrace's ----
// The operand (see the header).
constexpr int kRayMode = 4, kSourceKind = 5, kSourceId = 6, kSourceSlotList = 8, kSourceSlotIndex = 9,
              kTargetKind = 0xc, kTargetId = 0xd, kTargetSlotList = 0xf, kTargetSlotIndex = 0x10, kRayFlags = 0x13;
constexpr uint8_t kModeToTarget = 0, kModeAhead = 1;
constexpr uint8_t kPastPassable = 1; // flags bit 0: go on past kind-9 objects
constexpr short kErrorSlotIndex = 0x1b;
// cTSObject::GetLinkedObject (no arguments): an object the RayTrace treats as part of the one asking (its container or
// holder; the meaning is tentative). The hit's object is passed over when it is linked with an end this way, either side.
constexpr int32_t kPassableKind = 9; // cTSObject::ObjectKind of the objects a ray may go past
constexpr uint32_t kSkipShapeFlag = 0xf;        // GrowByShapeBounds: shapes with node flag 0xf are left out
constexpr uint32_t kFlagFloorStop = 0x12;       // a hit node that stops the ray over floor, ground or a structure
constexpr uint32_t kFlagPass = 0x13;            // a hit node the ray goes through for a pass
constexpr float kAheadDistance = 128.0f;        // mode 1: the ray's length along +y
constexpr double kNearStart = 1e-5, kNearEnd = 0.99999;
constexpr float kRestep = 0.001f;               // past a hit, the ray goes on from t + 0.001 to its old end
constexpr uint32_t kRayBlocked = 0xffffffffu;   // argument 0 when the floor or a pass stopped the ray

using nGZCompGeom::RigidTransform3;
using nGZCompGeom::Vec3;
using nGZSceneGraph::cICompositionTreeNode;

static_assert(sizeof(RigidTransform3) == sizeof(nGZSceneGraph::cRigidTransform), "RigidTransform3");

RigidTransform3 WorldTransform(cICompositionTreeNode *node)
{
    const nGZSceneGraph::cRigidTransform frame = node->GetWorldTransform();
    RigidTransform3 transform;
    std::memcpy(&transform, &frame, sizeof transform);
    return transform;
}

// Helper for RayTrace slot-list queries on an end object.
struct EndSlotAccessor {
    cTSObject *mObject;

    // The key of the slot an end's (list kind, index) names, or 0 for a kind outside 1..3. An index past the list (its
    // count, signed) is the error 0x1b.
    uint32_t Key(uint8_t list, uint8_t index) const
    {
        const int32_t at = index;
        void *entry;
        switch (list) {
        case 1:
            if (at >= static_cast<int32_t>(As<ifaces::cTSObject>(mObject)->GetModelSlotCount())) throw kErrorSlotIndex;
            entry = As<ifaces::cTSObject>(mObject)->GetModelSlot(uint32_t(at));
            break;
        case 2:
            if (at >= static_cast<int32_t>(As<ifaces::cTSObject>(mObject)->GetRoutingSlotCount())) throw kErrorSlotIndex;
            entry = As<ifaces::cTSObject>(mObject)->GetRoutingSlot(uint32_t(at));
            break;
        case 3:
            if (at >= static_cast<int32_t>(As<ifaces::cTSObject>(mObject)->GetSlotCount())) throw kErrorSlotIndex;
            entry = As<ifaces::cTSObject>(mObject)->GetSlot(uint32_t(at));
            break;
        default:
            return 0;
        }
        return As<SlotEntryFace>(entry)->AsSlot();
    }

    // The position of an end's slot (list kind 1..3, index), in the object's own frame.
    Vec3 Position(uint8_t list, uint8_t index) const
    {
        Vec3 out{};
        const float *position = &out.x;
        if (list == 1)
            position = As<ifaces::cTSObject>(mObject)->GetModelSlotPosition(&out.x, uint32_t(index));
        else if (list == 2)
            position = As<ifaces::cTSObject>(mObject)->GetBonePosition(&out.x, uint32_t(index), 0u);
        else if (list == 3)
            position = As<ifaces::cTSObject>(mObject)->GetSlotPosition(&out.x, int32_t(index));
        return *reinterpret_cast<const Vec3 *>(position);
    }

    // The bone a slot key names on an end's scene node, or null. `useName` is the bone-name call's last argument.
    nGZSceneGraph::cITransformNode *Bone(cIObject *node, uint32_t key, uint32_t useName) const
    {
        cRZString name;
        const char *text = nullptr;
        if (As<ifaces::cTSObject>(mObject)->GetSlotName(std::bit_cast<void *>(key), 0u, &name,
                                                        static_cast<uint8_t>(useName)))
            text = name.ToChar();
        return node->FindNamedNode(text);
    }
};

// The centre of a scene node's bounds (its shapes, flag 0xf left out) with z scaled by 1.5 (cz * 0.5f + cz).
Vec3 BoundsPoint(cIObject *node)
{
    float box[6] = {};
    nGZSceneGraph::GrowByShapeBounds(box, kSkipShapeFlag, node, node);
    const float cx = (box[3] + box[0]) * 0.5f;
    const float cy = (box[4] + box[1]) * 0.5f;
    const float cz = (box[5] + box[2]) * 0.5f;
    return Vec3{cx, cy, cz * 0.5f + cz};
}

// Whether a node flagged 0x12 at `point` stops the ray: floor or ground under it (visible) or a structure near it,
// and (when the point's tile value, WithTileValue's third word, is non-zero) a flat tile.
bool FloorStops(nTSWorld::cIWorldDB *world, const Vec3 &point)
{
    int32_t pointWords[3];
    std::memcpy(pointWords, &point, sizeof pointWords);
    int32_t grounded[3];
    worldmath::WithTileValue(grounded, pointWords);
    float groundedFloats[3];
    std::memcpy(groundedFloats, grounded, sizeof groundedFloats);
    worldmath::TileQuadrant quad;
    worldmath::PositionToTileQuadrant(&quad, groundedFloats);
    nTSWorld::WorldTile tile;
    static_assert(sizeof(tile) <= sizeof(quad), "WorldTile fits TileQuadrant");
    std::memcpy(&tile, &quad, sizeof tile);
    if (!world->HasFloorOrGround(&tile, static_cast<int8_t>(quad.quadrant), true) &&
        !worldstructure::StructureNear(&tile, nullptr))
        return false;
    return grounded[2] == 0 || worldstructure::IsTileFlat(&tile);
}

} // namespace

int32_t __fastcall cObjectPrimitivesBodies::MakeNewCharacter(void *object, void *, void *elemObject,
                                                             const uint8_t *param)
{
    cObjectMembers *const self = static_cast<cObjectMembers *>(object);
    const PrimitivesContext ctx{self};
    cTSTreeStackElem *const elem = As<cTSTreeStackElem>(elemObject);
    (void)PersistSystem(); // only fills its cache here
    cITSGlobals *const globals = TSGlobals();
    ifaces::GscObjectTable *const objects = globals->GetObjectTable();
    ifaces::GscObjectDefTable *const definitions = globals->GetObjectDefTable();
    ifaces::cITSNeighborManager *const neighbours = globals->GetNeighborManager();
    // The original reads the local time here (_time64, localtime, a cRZDate and two daylight-saving checks) and drops
    // every result; nothing of it is kept.
    // cRZRandom is still hook-shaped (Construct only) in rz/cRZRandom.h.
    cRZRandom random;
    random.Construct(ClockSeedAt(0x267fe0)); // clock(), as the original (seed control keys it by that site)

    void *const stackObject = objects->FindObject(static_cast<int16_t>(elem->GetStackObjectId()));
    if (!stackObject) throw kErrorNoStackObject;
    if (static_cast<int16_t>(As<ifaces::cTSObject>(stackObject)->GetCinematicTargetCount()) <= 0)
        throw kErrorNoCharacterList;
    auto *const ids = static_cast<CharacterIds *>(As<ifaces::cTSObject>(stackObject)->GetCinematicTarget(0));
    if (!ids) return 0;
    if (elem->GetResumeState() == 0) ids->clear(); // a first pass starts a new list

    const uint8_t flags = param[kFlags];
    uint32_t definitionId = 0xffffffffu;
    void *record = nullptr;
    bool checkRecord = false;
    if (flags & kFlagDefinitionFromArgs) {
        definitionId = ctx.ArgumentPair(0, 1);
        checkRecord = true;
    } else if (flags & kFlagDefinitionFromInventory) {
        const uint8_t *const entry = self->Face()->GetOwner()->GetInventoryEntry();
        std::memcpy(&definitionId, entry + 0xa, sizeof(definitionId));
        checkRecord = true;
    }
    if (checkRecord) {
        record = definitions->FindRecord(definitionId);
        if (!record) throw kErrorNoDefinition;
        if (Restricted(record)) throw kErrorDefinitionNotAllowed;
    }

    bool hasOutfitSource = false;
    uint32_t outfitSource = 0;
    if (flags & kFlagOutfitSource) {
        if (flags & kFlagOutfitSourceFromArgs) outfitSource = ctx.ArgumentPair(2, 3);
        else std::memcpy(&outfitSource, param + kOutfitSource, sizeof(outfitSource));
        hasOutfitSource = true;
    }

    if (flags & kFlagChild) {
        if (elem->GetResumeState() != 0) return ChildrenDone(*ids);
        elem->SetResumeState(1);
        const int32_t parentA = ctx.ResolveParent(param[kParentAKind], *reinterpret_cast<const uint16_t *>(param + kParentAId));
        const int32_t parentB = ctx.ResolveParent(param[kParentBKind], *reinterpret_cast<const uint16_t *>(param + kParentBId));
        cITSNeighbor *const neighbourA = ParentNeighbour(neighbours, objects, parentA, (flags & kFlagParentANeighbour) != 0);
        cITSNeighbor *const neighbourB = ParentNeighbour(neighbours, objects, parentB, (flags & kFlagParentBNeighbour) != 0);
        const int32_t count = self->mOwner->GetArgument(0);
        if (count < 1 || count > kMaxChildren) throw kErrorChildCount;
        if (!neighbourA || !neighbourB) throw kErrorNotNeighbour;
        const uint32_t speciesB = As<cITSNeighborSpeciesSlot>(neighbourB)->GetSpeciesMask(); // asked first (0x267ee0)
        if (speciesB != As<cITSNeighborSpeciesSlot>(neighbourA)->GetSpeciesMask()) {
            // ORIGINAL-BUG: parent A's species is tested twice; parent B's were likely meant the second time.
            if ((As<cITSNeighborSpeciesSlot>(neighbourA)->GetSpeciesMask() & kDogMask) == 0) throw kErrorBadParents;
            if ((As<cITSNeighborSpeciesSlot>(neighbourA)->GetSpeciesMask() & kDogMask) == 0) throw kErrorBadParents;
        }
        for (int32_t left = count; left != 0; --left) {
            nTSCASCore::cITSCASSystem *const cas = CASSystem();
            const int32_t idB = static_cast<int16_t>(neighbourB->GetId());
            const int32_t idA = static_cast<int16_t>(neighbourA->GetId());
            const int32_t child = cas->CreateChild(idA, idB, definitionId, kChildNow);
            if (child != -1) ids->push_back(static_cast<int16_t>(child));
        }
        if (!(param[kMessageFlags] & kNoMessage)) PostCharactersMade(count);
        return 2;
    }

    int32_t ageMask = Local(elem, param[kAgeMaskLocal]);
    if (ageMask <= 0) ageMask = 1 << random.RandomUint32Uniform(kAgeRandomBits);
    const int32_t genderLocal = Local(elem, param[kGenderLocal]);
    uint32_t gender;
    if (static_cast<int16_t>(genderLocal) > 0)
        gender = static_cast<int16_t>(genderLocal) != 1 ? kGenderTwo : kGenderOne;
    else
        gender = random.RandomUint32Uniform(kGenderRandomScale) < kGenderRandomHalf ? kGenderTwo : kGenderOne;
    const int32_t ageIndex = Local(elem, param[kAgeIndexLocal]);
    if (static_cast<uint32_t>(ageIndex) > 3) throw kErrorBadParents;

    std::vector<CASRef> candidates;
    CASRef outfit;
    if (hasOutfitSource) {
        CASRef bin;
        if (outfitSource == kDowntownieSource) {
            nTSCASCore::cITSCASSystem *const cas = CASSystem();
            bin.Assign(nullptr);
            cas->FindBinByName(kDowntownieBin, kBinIid, bin.AsPPVoid());
        } else if (void *const source = definitions->FindRecord(outfitSource)) {
            if (!Restricted(source)) AddDefinitionOutfits(source, uint32_t(ageMask), gender, candidates, outfit);
        }
        if (bin.Get()) AddBinOutfits(bin.Get(), uint32_t(ageMask), gender, ageIndex, candidates);
    }
    if (candidates.size() > 1) {
        outfit = candidates[random.RandomUint32Uniform(static_cast<uint32_t>(candidates.size()))];
    } else if (candidates.empty()) {
        outfit = CASRef();
    } else {
        outfit = candidates.front();
    }
    const int32_t newSimArg = Local(elem, param[kNewSimArgLocal]);
    const int32_t sim = CASSystem()->CreateSim(ageIndex, uint32_t(ageMask), gender, uint32_t(newSimArg), definitionId,
                                               kNewSimOutfitKind, outfit.Get(), kNewSimNow);
    if (sim == -1) return 0;
    ids->push_back(static_cast<int16_t>(sim));
    return 1;
}

uint8_t __fastcall cObjectPrimitivesBodies::RunPrimitive(void *aggregate, void *, void *elemObject, void *nodeObject,
                                                         int32_t *result)
{
    cObjectMembers *const self = FromAggregate(aggregate);
    const PrimitivesContext ctx{self};
    auto *const node = As<ifaces::cTSBehaviorNode>(nodeObject);
    const uint8_t *const operand = node->GetParam();
    switch (static_cast<int16_t>(node->GetOpcode())) {
    case kOpExpression:
        ctx.RefreshExpressionCopies(As<cTSTreeStackElem>(elemObject), operand);
        return 0;
    case kOpMakeNewCharacter:
        *result = MakeNewCharacter(self, nullptr, elemObject, operand);
        return 1;
    case kOpSnap:
        *result = self->Face()->OnEvent(kTryEventKind, kTryElementEvent);
        return 0;
    case kOpChangeLight:
        *result = self->Primary()->ChangeLight(elemObject, operand);
        return 1;
    case kOpSnapInto:
        ctx.SnapIntoTarget(operand, result);
        return 0;
    case kOpRayTrace:
        *result = self->Primary()->RayTrace(elemObject, operand);
        return 1;
    case kOpChangeOutfit:
        *result = self->Primary()->ChangeOutfit(elemObject, operand);
        return 1;
    default:
        return 0;
    }
}

int32_t __fastcall cObjectPrimitivesBodies::ChangeLight(void *object, void *, void *elemObject, const uint8_t *param)
{
    cObjectMembers *const self = static_cast<cObjectMembers *>(object);
    const PrimitivesContext ctx{self};
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    cRZString name;
    void *const target =
        objects->FindObject(ctx.ResolveParent(param[kLightTargetKind], OperandRead<uint16_t>(param, kLightTargetId)));
    if (!target) throw kErrorNoObject;

    const uint8_t flags = param[kLightFlags];
    const int32_t value = ctx.LightInput(flags & kLightValueFromArgument, kLightValueArgument,
                                         OperandRead<uint16_t>(param, kLightValue), kLightValueMax, kLightValueDefault);
    const int32_t percent = ctx.LightInput(flags & kLightPercentFromArgument, kLightPercentArgument,
                                           param[kLightPercent], kLightPercentMax, kLightPercentDefault);
    if (param[kLightName] != kNoLightName)
        LoadLightName(objects, As<cTSTreeStackElem>(elemObject), param[kLightName], name);

    ReleasedThroughBase node;
    As<cTSObject>(target)->FindModelInterface(kModelClass, kSceneNodeIid, &node.mFace);
    if (!node.mFace) throw kErrorNoSceneNode;
    // receiver: the state service (nTSSG::cTSSGSystem), slot 49 (no arguments): its lighting manager
    auto *const lighting =
        As<ifaces::cILightingManager>(As<ifaces::cITSSGSystem>(GetCachedStateService())->GetLightingManager()); // receiver: nTSSG::cTSSGSystem
    // The name and the value ride along; the manager reads neither.
    lighting->SetObjectStrength(node.mFace, reinterpret_cast<uintptr_t>(&name),
                                static_cast<float>(percent / kPercent), static_cast<uint32_t>(value));
    return 1;
}

int32_t __fastcall cObjectPrimitivesBodies::ChangeOutfit(void *object, void *, void *elemObject, const uint8_t *param)
{
    cObjectMembers *const self = static_cast<cObjectMembers *>(object);
    const PrimitivesContext ctx{self};
    const int32_t id = ctx.ResolveThroughFace(param[kOutfitTargetKind], OperandRead<uint16_t>(param, kOutfitTargetId));
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();
    cTSObject *const target = As<cTSObject>(objects->FindObject(id));
    if (!target) throw kErrorOutfitNoTarget;

    ReleasedThroughBase component;
    ReleasedRef person;
    target->QueryInterface(kPersonIid, &person.mObject);
    target->FindModelInterface(kModelClass, cIPerson::kIid, &component.mFace);
    if (!person.mObject) throw kErrorOutfitNotPerson;

    const uint8_t flags = param[kOutfitFlags];
    bool haveValue = false;
    uint32_t value = 0;
    if (flags & kOutfitFromStackObject) {
        void *const stackObject =
            objects->FindObject(static_cast<int16_t>(As<cTSTreeStackElem>(elemObject)->GetStackObjectId()));
        if (stackObject) {
            value = As<cTSObject>(stackObject)->GetObjectInfo()->GetDataId();
            haveValue = true;
        }
    } else if (flags & kOutfitFromOperand) {
        value = OperandRead<uint32_t>(param, kOutfitValue);
        haveValue = true;
    } else if (flags & kOutfitFromArguments) {
        value = ctx.ArgumentPair(kOutfitLowArgument, kOutfitHighArgument);
        haveValue = true;
    }

    int32_t index = param[kOutfitIndex];
    if (flags & kOutfitIndexResolved)
        index = ctx.ResolveThroughFace(param[kOutfitIndexKind], OperandRead<uint16_t>(param, kOutfitIndexId));
    if (flags & kOutfitClearPersonData)
        for (const uint32_t field : kClearedPersonData)
            As<ifaces::cITSPerson>(person.mObject)->SetPersonData(field, 0, kPersonDataFlag);

    // ORIGINAL-BUG: the component is used without a check; a person without the face crashes here.
    auto *const comp = static_cast<cIPerson *>(component.mFace);
    comp->ChangeOutfit(index, haveValue, value, 0, (flags & kOutfitLastArgument) != 0);
    if (flags & kOutfitApply) comp->SaveOutfit();
    return 1;
}

int32_t __fastcall cObjectPrimitivesBodies::RayTrace(void *object, void *, void *, const uint8_t *param)
{
    cObjectMembers *const self = static_cast<cObjectMembers *>(object);
    const PrimitivesContext ctx{self};
    void *const state = GetCachedStateService();
    void *const sceneManager = static_cast<nTSSG::cITSSGSystemSceneManager *>(state)->GetSceneManager();
    if (!sceneManager) return 0;
    auto *const scene =
        static_cast<nGZSceneGraph::cISceneNode *>(static_cast<cISceneManagerScene *>(sceneManager)->GetScene());
    if (!scene) return 0;
    ifaces::GscObjectTable *const objects = TSGlobals()->GetObjectTable();

    // The source end: its point `from`, and the frame its slot's bone or scene node gives (mode 1's direction).
    ReleasedThroughBase sourceFace; // released after the target's (declared first)
    cTSObject *const source = ctx.EndObject(objects, param, kSourceKind, kSourceId, &sourceFace.mFace);
    const EndSlotAccessor sourceSlots{source};
    auto *const sourceNode = static_cast<cIObject *>(sourceFace.mFace);
    RigidTransform3 frame{{0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 1.0f}};
    Vec3 from{};
    const uint8_t sourceList = param[kSourceSlotList], sourceIndex = param[kSourceSlotIndex];
    uint32_t sourceKey = sourceSlots.Key(sourceList, sourceIndex);
    if (sourceKey) {
        nGZSceneGraph::cITransformNode *const bone = sourceSlots.Bone(sourceNode, sourceKey, 1u);
        if (bone) {
            Vec3 point = sourceSlots.Position(sourceList, sourceIndex);
            frame = WorldTransform(bone);
            frame.TransformPoint(&point);
            from = point;
        } else {
            sourceKey = 0;
        }
    }
    if (!sourceKey) {
        Vec3 point = BoundsPoint(sourceNode);
        frame = WorldTransform(sourceNode);
        frame.TransformPoint(&point);
        from = point;
    }

    // The direction: to the target end, or ahead.
    ReleasedThroughBase targetFace;
    cTSObject *target = nullptr;
    uint32_t targetKey = 0;
    Vec3 direction;
    const uint8_t mode = param[kRayMode];
    if (mode == kModeToTarget) {
        target = ctx.EndObject(objects, param, kTargetKind, kTargetId, &targetFace.mFace);
        const EndSlotAccessor targetSlots{target};
        auto *const targetNode = static_cast<cIObject *>(targetFace.mFace);
        const uint8_t targetList = param[kTargetSlotList], targetIndex = param[kTargetSlotIndex];
        targetKey = targetSlots.Key(targetList, targetIndex);
        Vec3 point;
        if (targetKey) {
            // Unlike the source's, the name call's flag is 0, the position is read either way and a missing bone
            // keeps the key (the scene node's frame stands in).
            nGZSceneGraph::cITransformNode *const bone = targetSlots.Bone(targetNode, targetKey, 0u);
            point = targetSlots.Position(targetList, targetIndex);
            const RigidTransform3 targetFrame =
                bone ? WorldTransform(bone) : WorldTransform(targetNode);
            targetFrame.TransformPoint(&point);
        } else {
            point = BoundsPoint(targetNode);
            const RigidTransform3 targetFrame = WorldTransform(targetNode);
            targetFrame.TransformPoint(&point);
        }
        direction = {point.x - from.x, point.y - from.y, point.z - from.z};
    } else if (mode == kModeAhead) {
        direction = {0.0f, kAheadDistance, 0.0f};
        frame.RotateVector(&direction.x);
    } else {
        return 0;
    }
    auto *const targetNode = static_cast<cIObject *>(targetFace.mFace);

    float t = 1.0f;
    nGZCompGeom::cRay3 ray(from, direction);
    // The state service (nTSSG::cTSSGSystem) hands out the lot.
    void *const lot = As<ifaces::cITSSGSystem>(state)->GetQueryStrategyManager();
    auto castRay = [&] {
        auto *const strategy = static_cast<cQueryStrategyManager *>(lot)->GetNearer400();
        return std::bit_cast<cICompositionTreeNode *>(scene->SceneRayCast(&t, strategy, &ray));
    };
    cICompositionTreeNode *hit = castRay();
    if (!hit) {
        self->mOwner->SetArgument(0, 0);
        return 1;
    }

    // Each object the source or (mode 0) the target is linked with (slot 71), asked afresh per hit.
    auto linkedTo = [](cTSObject *end) { return end->GetLinkedObject(); };
    auto answer = [&](cIObject *node) {
        self->mOwner->SetArgument(0, static_cast<uint16_t>(node->GetOwner()->GetObjectId()));
    };
    int32_t passes = 1;
    cTSObject *lastPassed = nullptr;
    nTSWorld::cIWorldDB *const world = worldsvc::GetWorldDB();
    bool crossed = false;
    bool floorStopped = false;
    do {
        const Vec3 point = ray.PointAt(t);
        // The object node above the hit (or the topmost node).
        cICompositionTreeNode *holder = hit;
        for (;;) {
            cICompositionTreeNode *const parent = holder->GetParent();
            if (holder->IsKindOf(kSceneNodeIid) || !parent) break;
            holder = parent;
        }
        // Released immediately (the scene holds the node; the recording fake observes release order).
        void *nodeFace = nullptr;
        {
            ReleasedThroughBase nodeRelease;
            holder->QueryInterface(kSceneNodeIid, &nodeRelease.mFace);
            nodeFace = nodeRelease.mFace;
        }
        auto *const node = static_cast<cIObject *>(nodeFace);
        cTSObject *const owner = node ? node->GetOwner() : nullptr;
        if (owner) {
            bool skip = false;
            if (sourceKey &&
                (node == sourceNode || owner == linkedTo(source) ||
                 owner == linkedTo(target) || // ORIGINAL-BUG: mode 1 has no target: a null object is called
                 linkedTo(owner) == source || linkedTo(owner) == target))
                skip = true;
            else if (static_cast<double>(t) < kNearStart && (node == sourceNode || owner == linkedTo(source)))
                skip = true;
            if (!skip) {
                // ORIGINAL-BUG: as above, mode 1 calls slot 71 on the missing target here.
                if (!targetKey && (node == targetNode || owner == linkedTo(target))) {
                    answer(node);
                    return 1;
                }
                if (static_cast<double>(t) > kNearEnd && (node == targetNode || owner == linkedTo(target))) {
                    answer(node);
                    return 1;
                }
                if (owner->ObjectKind() != kPassableKind || owner == lastPassed || !(param[kRayFlags] & kPastPassable)) {
                    answer(node);
                    return 0;
                }
                passes += 2;
                lastPassed = owner;
            }
        }
        if (hit->TestFlag(kFlagFloorStop)) {
            if (FloorStops(world, point)) {
                floorStopped = true;
                break;
            }
        } else if (hit->TestFlag(kFlagPass)) {
            crossed = true;
            if (static_cast<int16_t>(passes) <= 0) break;
            --passes;
        }
        const Vec3 restart = ray.PointAt(t + kRestep);
        const Vec3 end = ray.PointAt(1.0f);
        ray.Assign(nGZCompGeom::cRay3(nGZCompGeom::cRay3::Through{}, restart, end));
        t = 1.0f;
        hit = castRay();
    } while (hit);

    if (crossed || floorStopped) {
        self->mOwner->SetArgument(0, kRayBlocked);
        return 0;
    }
    self->mOwner->SetArgument(0, 0);
    return 1;
}

} // namespace nTSSG
