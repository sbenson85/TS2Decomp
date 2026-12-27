#include "ts/cTSFamilyManager.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZString.h"
#include "misc/UtilitiesC.h"
#include "rz/cRZVariant.h"
#include "rz/MiscHelpersB.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "simantics/PrimGenericSimCallMessage.h"
#include "simantics/ServiceRefVector.h"
#include "ts/NeighborQueries.h"
#include "ts/cTSNeighborGeneticDataTable.h" // NeighborDataRef: a counted pointer with the game's copy semantics
#include "ts/cTSObjectFileRef.h"

#include "gz/cGZDBSegmentPackedFile.h"

#include <algorithm>
#include <vector>
#include <new>
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cITSBaseLotInfo.h"
#include "ifaces/cITSDataImportExportContext.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSInventory.h"
#include "ifaces/cITSInventoryToken.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSSimulator.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZPersistResource.h"
#include "ts/cTSFamily.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSPersistSystem.h"

namespace {

// cIGZMessage2Standard (iid 0x65297976) slot 29, GetString: the text a cheat message carries (a cIGZString,
// 0x089b7dc8).
struct MessagePayloadStringSlot : padslots::PadAfter<cIGZUnknown, 26> {
    virtual uint8_t GetString(uint32_t iid, void **out) = 0; // slot 29
};

// cIGZPersistResourceManager slot 34, FindSegmentWithKey, and cIGZPersistDBSegment slot 26, DeleteRecord.
struct PersistManagerFindSegmentSlot : padslots::PadAfter<cIGZUnknown, 31> {
    virtual uint8_t FindSegmentForKey(const uint32_t *key, void **holderOut) = 0; // slot 34
};
struct SegmentDeleteResourceSlot : padslots::PadAfter<cIGZUnknown, 23> {
    virtual void DeleteResource(const uint32_t *key) = 0; // slot 26
};

// cITSSimSystem slot 64, GetNeighborhoodConstants: slot 6 reads constant 0, a new family's funds (CreateFamily
// 0x4b5c00).
struct NeighborhoodConstantsSlot : padslots::PadAfter<cIGZUnknown, 3> {
    virtual void GetDefaultFunds(uint32_t zero, uint32_t *out) = 0; // slot 6
};
struct SimSystemConstantsSlot : padslots::PadAfter<cIGZUnknown, 61> {
    virtual NeighborhoodConstantsSlot *GetNeighborhoodConstants() = 0; // slot 64
};

// cITSSimOutfitData (0xac598ea8) slots 22..24: GetAges, GetGenders and GetSpecies. The original asks for the three
// and uses none of the answers.
struct SimOutfitDataSlots : padslots::PadAfter<cIGZUnknown, 19> {
    virtual void GetAges() = 0; // slot 22
    virtual void GetGenders() = 0; // slot 23
    virtual void GetSpecies() = 0; // slot 24
};

// cITSLotInfo slot 33: the neighbour id of the lot's owner (Lua GetLotOwner, 0x563cd0). IsObjectInFamily (0x4b57d0)
// is handed a lot info: cTSUserToolStandardActionLot asks it whether the played family owns the lot.
struct LotOwnerSlot : padslots::PadAfter<cIGZUnknown, 30> {
    virtual uint32_t GetOwnerNeighborId() = 0; // slot 33
};

// cITSBaseLotInfo slot 8, GetLotType, as CanMoveFamilyIntoLot (0x4b4f30) asks it.
struct BaseLotInfoTypeSlot : padslots::PadAfter<cIGZUnknown, 5> {
    virtual int32_t GetBaseLotType() = 0; // slot 8
};

// cITSLotInfo slots 42, 43 and 47: the number of apartments (the connection list), an apartment's lot number (Lua
// GetApartmentLinkedLots, 0x5634a0) and the base lot's capped byte, how many the building may have (0x4b4e40,
// 0x4b4d40).
struct LotInfoSubLotsSlot : padslots::PadAfter<cIGZUnknown, 39> {
    virtual int32_t GetConnectionCount() = 0;             // slot 42
    virtual uint32_t GetConnectionLot(int32_t index) = 0;  // slot 43
    virtual void UnidentifiedLotInfo44() = 0;
    virtual void UnidentifiedLotInfo45() = 0;
    virtual void UnidentifiedLotInfo46() = 0;
    virtual int8_t GetSubLotLimit() = 0;              // slot 47
};

// cITSFamilyDataImportExportContext (iid 0x6db6f3ff) slots 23, 25 and 27: CopyFamilyIds, GetMappedFamilyId and
// QueryDestination.
struct FamilyImportContextSlot : padslots::PadAfter<cIGZUnknown, 20> {
    virtual void CopyIds(ServiceBlockVector *out) = 0;               // slot 23
    virtual void UnidentifiedFamilyContext24() = 0;
    virtual uint8_t GetMappedId(uint32_t sourceId, uint32_t *out) = 0; // slot 25
    virtual void UnidentifiedFamilyContext26() = 0;
    virtual void QueryDestination(uint32_t iid, void **out) = 0;         // slot 27
};

// The neighbourhood's import context (iid 0x4e9c59c7) slots 25 and 29: GetMappedNeighborhoodId and GetAux; Import
// hands them the lots and the unique id of the family.
struct NeighborhoodImportContextSlot : padslots::PadAfter<cIGZUnknown, 22> {
    virtual uint8_t GetMappedNeighborhoodId(uint32_t lot, uint32_t *out) = 0;       // slot 25
    virtual void UnidentifiedNhoodContext26() = 0;
    virtual void UnidentifiedNhoodContext27() = 0;
    virtual void UnidentifiedNhoodContext28() = 0;
    virtual uint8_t GetAux(uint32_t uid, uint32_t *out) = 0;  // slot 29
};

// cITSNeighborDataImportExportContext (iid 0x0db5c0c2) slots 32 and 36: MapId (old to new neighbour id) and MapKey.
struct NeighborIdMapSlot : padslots::PadAfter<cIGZUnknown, 29> {
    virtual void MapId(int32_t value, uint32_t *out) = 0;          // slot 32
    virtual void UnidentifiedMap33() = 0;
    virtual void UnidentifiedMap34() = 0;
    virtual void UnidentifiedMap35() = 0;
    virtual uint8_t MapKey(uint32_t tag, uint32_t *out) = 0;          // slot 36
};

// cITSBinCatalog (service 0x0c4f252f, iid 0x2c4f2954) slots 4 and 5: AddSource and RemoveSource, of the segment
// Export and Import work on.
struct BinCatalogSlot : padslots::PadAfter<cIGZUnknown, 1> {
    virtual void AddSource(void *segment, uint32_t mode) = 0; // slot 4
    virtual void RemoveSource(void *segment) = 0;                 // slot 5
};

// cIGZPersistDBSegment (iid 0x656b8f0c) slots 22 and 24: OpenRecord and CloseRecord.
struct PersistSegmentRecordSlot : padslots::PadAfter<cIGZUnknown, 19> {
    virtual uint8_t OpenRecord(const uint32_t *key, void **out, uint32_t mode) = 0; // slot 22
    virtual void UnidentifiedSegment23() = 0;
    virtual void CloseRecord(void *record) = 0;                                     // slot 24
};

// cIGZOStream slot 9 (SetUint32) and slot 19 (SetOwner), and the same two slots of cIGZIStream (GetUint32, SetOwner).
struct RecordStreamWriterSlot : padslots::PadAfter<cIGZUnknown, 6> {
    virtual void SetUint32(uint32_t value) = 0;   // slot 9
    virtual void UnidentifiedWriter10() = 0;
    virtual void UnidentifiedWriter11() = 0;
    virtual void UnidentifiedWriter12() = 0;
    virtual void UnidentifiedWriter13() = 0;
    virtual void UnidentifiedWriter14() = 0;
    virtual void UnidentifiedWriter15() = 0;
    virtual void UnidentifiedWriter16() = 0;
    virtual void UnidentifiedWriter17() = 0;
    virtual void UnidentifiedWriter18() = 0;
    virtual void SetMetadata(void *variant) = 0;  // slot 19
};
struct RecordStreamReaderSlot : padslots::PadAfter<cIGZUnknown, 6> {
    virtual void GetUint32(uint32_t *value) = 0;  // slot 9
    virtual void UnidentifiedReader10() = 0;
    virtual void UnidentifiedReader11() = 0;
    virtual void UnidentifiedReader12() = 0;
    virtual void UnidentifiedReader13() = 0;
    virtual void UnidentifiedReader14() = 0;
    virtual void UnidentifiedReader15() = 0;
    virtual void UnidentifiedReader16() = 0;
    virtual void UnidentifiedReader17() = 0;
    virtual void UnidentifiedReader18() = 0;
    virtual void SetMetadata(void *variant) = 0;  // slot 19
};

// The family's inventory (cTSInventory, 0xaba73af / 0xaba72b8): cIGZSerializable slots 3 and 4, Write and Read.
struct InventoryStreamSlot : padslots::PadAfter<cIGZUnknown, 0> {
    virtual uint8_t Write(void *writer) = 0; // slot 3
    virtual uint8_t Read(void *reader) = 0;  // slot 4
};

// cITSLot (cTSGlobals::GetLot(), slot 13) slot 10, GetLotStats, and three of the counters of the cITSLotStats it
// hands out: slot 3 (the word at +0x08, always 0), slot 7 (GetSizeClass) and slot 8 (GetObjectCount).
struct LotStatsSourceSlot : padslots::PadAfter<cIGZUnknown, 7> {
    virtual void GetLotStats(void **out) = 0; // slot 10
};
struct LotStatsHolderSlot : padslots::PadAfter<cIGZUnknown, 0> {
    virtual uint16_t GetValueB() = 0; // slot 3
    virtual void UnidentifiedHolder4() = 0;
    virtual void UnidentifiedHolder5() = 0;
    virtual void UnidentifiedHolder6() = 0;
    virtual uint16_t GetValueC() = 0; // slot 7
    virtual uint16_t GetValueA() = 0; // slot 8
};

// cITSSimulator slots 29 (GetFamilyFunds), 35 (GetValueA4PlusA8) and 45 (GetTodaysExpenses, copied into the report
// given).
struct SimulatorStatsSlot : padslots::PadAfter<cIGZUnknown, 26> {
    virtual uint32_t GetFamilyFunds() = 0; // slot 29
    virtual void UnidentifiedSim30() = 0;
    virtual void UnidentifiedSim31() = 0;
    virtual void UnidentifiedSim32() = 0;
    virtual void UnidentifiedSim33() = 0;
    virtual void UnidentifiedSim34() = 0;
    virtual uint32_t GetStat35() = 0; // slot 35
    virtual void UnidentifiedSim36() = 0;
    virtual void UnidentifiedSim37() = 0;
    virtual void UnidentifiedSim38() = 0;
    virtual void UnidentifiedSim39() = 0;
    virtual void UnidentifiedSim40() = 0;
    virtual void UnidentifiedSim41() = 0;
    virtual void UnidentifiedSim42() = 0;
    virtual void UnidentifiedSim43() = 0;
    virtual void UnidentifiedSim44() = 0;
    virtual void GetTodaysExpenses(void *created) = 0; // slot 45
};

// cITSExpenseReport (class 0x7a3ce443, iid 0x7a3dd334) slot 4, Get: the amount of a category (0..7 in
// ReportStatistics).
struct ExpenseReportSlot : padslots::PadAfter<cIGZUnknown, 1> {
    virtual uint32_t GetValue(uint32_t index) = 0; // slot 4
};

// cITSFamilyHistory (cTSFamily::GetRecord(), slot 65) slot 6, AddEntry.
struct FamilyHistorySlot : padslots::PadAfter<cIGZUnknown, 3> {
    virtual void Report(const void *stats) = 0; // slot 6
};

// ABI workaround: cTSFamily.h (owned by another lane) declares SetFlagBit0/1/3(uint8_t), which pushes unzeroed upper
// stack bytes; the Import stand-in (FamilyManager_ExportImport) reads a full uint32_t from the stack.
struct FamilyFlagDwordSlot : padslots::PadAfter<cIGZUnknown, 63> {
    virtual void SetFlagBit0(uint32_t on) = 0; // slot 66
    virtual uint8_t GetFlagBit0() = 0;         // slot 67
    virtual void SetFlagBit3(uint32_t on) = 0; // slot 68
    virtual uint8_t GetFlagBit3() = 0;         // slot 69
    virtual void SetFlagBit1(uint32_t on) = 0; // slot 70
    virtual uint8_t GetFlagBit1() = 0;         // slot 71
};

// Messages the manager sends.
constexpr uint32_t kMsgFamilyChanged = 0x94; // value: the family id
constexpr uint32_t kMsgFamilyRemoved = 0xa4;
constexpr uint32_t kMsgFamilyCreated = 0xa5;

constexpr char kDefaultFamilyName[] = "Default"; // family 0, which holds the sims of no household (never shown)

void *PersistSystem() { return CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>(); }
void *LiveHousehold() { return GetCachedSimulator(); }

// The game's family ordering (0x4b6e60): highest slot 51 value first, then highest id first.
bool FamilyBefore(const NeighborDataRef &a, const NeighborDataRef &b)
{
    const int32_t keyA = static_cast<int32_t>(As<cITSFamily>(a.Get())->GetField68());
    const int32_t keyB = static_cast<int32_t>(As<cITSFamily>(b.Get())->GetField68());
    if (keyA != keyB) return keyA > keyB;
    const int32_t idA = static_cast<int32_t>(As<cITSFamily>(a.Get())->GetFamilyId());
    return idA > static_cast<int32_t>(As<cITSFamily>(b.Get())->GetFamilyId());
}

// SortFamilies sorts RefPtrVector's 4-byte void* storage in-place as NeighborDataRef (same 4-byte layout, no refcount
// churn during std::sort).
void SortFamilies(RefPtrVector &families)
{
    auto *first = reinterpret_cast<NeighborDataRef *>(families.mFirst);
    auto *last = reinterpret_cast<NeighborDataRef *>(families.mLast);
    std::sort(first, last, FamilyBefore);
}

// push_back of a counted pointer that is already held elsewhere (no temporary).
void PushBack(RefPtrVector &vector, void *const *held)
{
    if (vector.mLast == vector.mEnd) {
        vector.EmplaceReallocate(vector.mLast, held);
        return;
    }
    *vector.mLast = *held;
    if (*held) static_cast<cIGZUnknown *>(*held)->AddRef();
    ++vector.mLast;
}

// push_back through a counted temporary, as the game writes it when the source is a plain pointer.
void PushBackCounted(RefPtrVector &vector, void *object)
{
    NeighborDataRef held(object);
    void *raw = held.Get();
    PushBack(vector, &raw);
}

// Sends a message with an id and one value (slot 11) to the message server: slot 3 (post) or slot 4 (send, flag 0).
// With a family, the value is its id (slot 41), read after the message id is set.
void SendFamilyMessage(uint32_t id, int32_t value, bool post, void *family = nullptr)
{
    void *server = gscmsg::MessageServer();
    gscmsg::MessageRef message;
    message.SetId(id);
    if (family) value = static_cast<int32_t>(As<cITSFamily>(family)->GetFamilyId());
    As<ifaces::cIGZMessage2Standard>(message.mMessage)->SetData1(value);
    if (post) As<ifaces::cIGZMessageServer2>(server)->MessageSend(message.mMessage);
    else As<ifaces::cIGZMessageServer2>(server)->MessagePost(message.mMessage, uint32_t(0));
}
} // namespace

// ---- construction ----

cTSFamilyManager *cTSFamilyManager::Create() { return new (std::nothrow) cTSFamilyManager; }

// mGroup and mAlignmentPad are left unwritten by the original constructor (0x4b5440).
cTSFamilyManager::cTSFamilyManager() : mRefCount(0), mFamilies{}, mRemovedFamilies{}, mRecording(0) {}

cTSFamilyManager::~cTSFamilyManager() = default;

// ---- cIGZUnknown ----

bool cTSFamilyManager::QueryInterface(uint32_t id, void **out)
{
    switch (id) {
    case 1:
    case 0x0c1e4682:
        *out = static_cast<cITSFamilyManager *>(this);
        AddRef();
        return true;
    case 0x8db5bf48:
        *out = static_cast<cITSDataContainer *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cTSFamilyManager::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- messages ----

uint8_t cTSFamilyManager::RegisterMessages()
{
    for (uint32_t id : {0xb2u, 0xb5u, 0xcded7b51u, 0xb6u, 0xafu}) mMessageIds.insert(id);
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this),
            nullptr);
    return 1;
}

uint8_t cTSFamilyManager::UnregisterMessages()
{
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this),
            nullptr);
    return 1;
}

// Null message: 0. The payload (interface 0x65297976) is asked for first; without one the answer is 0. By message id:
// 0xb2 / 0xb5 turn recording on / off and empty the log; 0xaf (when the payload's slot 8 reports) moves the first family
// whose slot 44 matches the payload's slot 9 value into its own home lot (slot 45 with slot 42); 0xb6 removes the empty
// families (slot 15); 0xcded7b51, while recording, appends the payload's text (its cIGZString, interface 0x089b7dc8) to
// the log, dropping the oldest entry past 25. Those answer 1, other ids 0. The payload is released.
bool cTSFamilyManager::DoMessage(void *message)
{
    if (!message) return false;
    void *payload = nullptr;
    uint8_t result;
    if (!As<ifaces::cIGZMessage2Standard>(message)->QueryInterface(0x65297976u, &payload)) {
        result = 0;
    } else {
        const uint32_t id = As<ifaces::cIGZMessage2Standard>(message)->GetType();
        result = 1;
        switch (id) {
        case 0xb2:
        case 0xb5:
            mRecording = id == 0xb2;
            mLog.clear();
            break;
        case 0xaf:
            if (As<ifaces::cIGZMessage2Standard>(payload)->HasData1()) {
                const uint32_t value = As<ifaces::cIGZMessage2Standard>(payload)->GetData1();
                for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it) {
                    void *family = *it;
                    if (family && As<cITSFamily>(family)->GetBusinessLot() == value) {
                        As<cITSFamily>(family)->SetBusinessLot(As<cITSFamily>(family)->GetHomeLot());
                        break;
                    }
                }
            }
            break;
        case 0xb6: RemoveEmptyFamilies(); break;
        case 0xcded7b51:
            if (mRecording) {
                void *text = nullptr;
                if (As<MessagePayloadStringSlot>(payload)->GetString(cRZString::kGZIID_cIGZString, &text)) {
                    mLog.emplace_back(static_cast<cIGZString *>(text)->ToChar());
                    if (mLog.size() > cTSFamilyManager::kLogLimit) mLog.pop_front();
                }
                if (text) static_cast<cIGZUnknown *>(text)->Release();
            }
            break;
        default: result = 0; break;
        }
    }
    if (payload) static_cast<cIGZUnknown *>(payload)->Release();
    return result != 0;
}

// ---- loading and saving ----

// Records the group, empties both vectors, and asks the persist system (slot 36) for the keys of the group's family
// records (type 0x46414d49). For each of the count it reports, the family with that instance (16 bits, sign-extended) is
// fetched (persist slot 5, interface 0x7ab5bcbb) and told its id and group (slot 32). When the lot manager's (singleton
// slot 10) current neighbourhood (its slot 33, then slot 6) is this group, the family's members the lot manager does not
// know (its slot 17 answers 0) are removed (slot 8), one per pass over the first slot 24 (3) members, until a pass removes none. A family with members
// (slot 24 with 3) joins the families. Without a family 0 one is made through the framework (id 0, record key {type, group,
// 0, 0}, the default name). The families are then sorted.
uint8_t cTSFamilyManager::Load(uint32_t group)
{
    void *lots = reinterpret_cast<void *>(TSGlobals()->GetNeighborManager());
    void *persist = PersistSystem();
    mGroup = group;
    mFamilies.Clear();
    mRemovedFamilies.Clear();
    ServiceBlockVector keys{};
    const int32_t count = static_cast<int32_t>(As<ifaces::cITSPersistSystem>(persist)->ListKeys(&keys, mGroup, kFamilyType));
    for (int32_t i = 0; i < count; ++i) {
        void *family = nullptr;
        const int32_t id = *reinterpret_cast<const int16_t *>(static_cast<const uint8_t *>(keys.mFirst) + i * 16 + 8);
        const uint32_t key[4] = {kFamilyType, mGroup, uint32_t(id), 0};
        As<ifaces::cITSPersistSystem>(persist)->GetResource(reinterpret_cast<const Key16 *>(key), kFamilyInterface, &family, 0u, 0u);
        As<cITSFamily>(family)->LoadTexts(id, mGroup);
        if (lots) {
            void *neighborhood = reinterpret_cast<void *>(As<ifaces::cITSNeighborManager>(lots)->AsPersistResource());
            if (As<ifaces::cIGZPersistResource>(neighborhood)->GetGroup() == group) {
                // Passes over the first slot 24 (3) members, starting over after each removal, until a pass removes none.
                for (bool removed = true; removed;) {
                    removed = false;
                    const int32_t members = static_cast<int32_t>(As<cITSFamily>(family)->CountMembers(3));
                    for (int32_t index = 0; index < members; ++index) {
                        const uint32_t *member = As<cITSFamily>(family)->GetMemberIdSlot(index);
                        if (member && !As<ifaces::cITSNeighborManager>(lots)->FindNeighborByKey(*member)) {
                            As<cITSFamily>(family)->RemoveMemberId(*member);
                            removed = true;
                            break;
                        }
                    }
                }
            }
        }
        if (static_cast<int32_t>(As<cITSFamily>(family)->CountMembers(3)) != 0) PushBack(mFamilies, &family);
        if (family) static_cast<cIGZUnknown *>(family)->Release();
    }
    if (!GetFamily(0)) {
        void *family = nullptr;
        GZCOM()->GetClassObject(kFamilyType, kFamilyInterface, &family);
        As<cITSFamily>(family)->SetFamilyId(0);
        uint32_t key[4] = {kFamilyType, mGroup, 0, 0};
        As<ifaces::cIGZPersistResource>(As<cITSFamily>(family)->GetPersistFace())->SetKey(key);
        cRZString name(kDefaultFamilyName);
        As<cITSFamily>(family)->SetName(&name);
        PushBack(mFamilies, &family);
        if (family) static_cast<cIGZUnknown *>(family)->Release();
    }
    if (mFamilies.Size() > 1) SortFamilies(mFamilies);
    keys.FreeBlock();
    return 1;
}

// Every family (and every removed family) has its record dropped from the persist cache (persist slot 3 object, slot 10
// with the record's key); the families also drop their resources (slot 75).
void cTSFamilyManager::Unload()
{
    void *persist = PersistSystem();
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it) {
        void *family = *it;
        if (!family) continue;
        void *record = As<cITSFamily>(family)->GetPersistFace();
        void *cache = reinterpret_cast<void *>(As<ifaces::cITSPersistSystem>(persist)->GetResourceManager());
        uint32_t key[4];
        As<ifaces::PersistResourceManager>(cache)->ForgetResource(As<ifaces::cIGZPersistResource>(record)->GetKey(key));
        As<cITSFamily>(family)->ForgetResources();
    }
    for (void **it = mRemovedFamilies.mFirst; it != mRemovedFamilies.mLast; ++it) {
        void *record = As<cITSFamily>(*it)->GetPersistFace();
        void *cache = reinterpret_cast<void *>(As<ifaces::cITSPersistSystem>(persist)->GetResourceManager());
        uint32_t key[4];
        As<ifaces::PersistResourceManager>(cache)->ForgetResource(As<ifaces::cIGZPersistResource>(record)->GetKey(key));
    }
    mFamilies.Clear();
    mRemovedFamilies.Clear();
}

// For each removed family: slot 36, then when the persist cache (persist slot 3) finds its record (slot 34 with the key and
// a holder), the holder deletes it (slot 26 with the key again). Then the removed families are emptied, every family syncs
// (slot 61) and saves its record (slot 34, version 0x55), and every family with an id in 1..31999 saves its members (slot
// 35 with 0).
uint8_t cTSFamilyManager::Save()
{
    void *persist = PersistSystem();
    for (void **it = mRemovedFamilies.mFirst; it != mRemovedFamilies.mLast; ++it) {
        NeighborDataRef family(*it);
        void *f = family.Get();
        As<cITSFamily>(f)->DeleteResources();
        void *holder = nullptr;
        void *record = As<cITSFamily>(f)->GetPersistFace();
        void *cache = reinterpret_cast<void *>(As<ifaces::cITSPersistSystem>(persist)->GetResourceManager());
        uint32_t key[4];
        if (As<PersistManagerFindSegmentSlot>(cache)->FindSegmentForKey(
                reinterpret_cast<const uint32_t *>(As<ifaces::cIGZPersistResource>(record)->GetKey(key)), &holder)) {
            uint32_t again[4];
            As<SegmentDeleteResourceSlot>(holder)->DeleteResource(
                reinterpret_cast<const uint32_t *>(As<ifaces::cIGZPersistResource>(As<cITSFamily>(f)->GetPersistFace())->GetKey(again)));
        }
        if (holder) static_cast<cIGZUnknown *>(holder)->Release();
    }
    mRemovedFamilies.Clear();
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it) {
        if (!*it) continue;
        As<cITSFamily>(*it)->FlushChanges();
        As<cITSFamily>(*it)->SaveTexts(0x55u);
    }
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it) {
        void *family = *it;
        // Recording fake observes all three GetFamilyId() checks from the original.
        if (family && static_cast<int32_t>(As<cITSFamily>(family)->GetFamilyId()) != 0 &&
            static_cast<int32_t>(As<cITSFamily>(family)->GetFamilyId()) > 0 &&
            static_cast<int32_t>(As<cITSFamily>(family)->GetFamilyId()) < 32000)
            As<cITSFamily>(family)->SaveFirstGroup(0);
    }
    return 1;
}

// ---- lookups ----

int32_t cTSFamilyManager::GetFamilyWorth(cITSFamily *family)
{
    const int32_t funds = family->GetFunds();
    return static_cast<int32_t>(family->GetHomeLotWorth()) + funds;
}

cITSFamily *cTSFamilyManager::FindFamilyByLot(int32_t lot)
{
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it)
        if (*it && static_cast<int32_t>(As<cITSFamily>(*it)->GetHomeLot()) == lot) return As<cITSFamily>(*it);
    return nullptr;
}

cITSFamily *cTSFamilyManager::GetFamily(int32_t id)
{
    if (id == -2) {
        cITSFamily *best = nullptr;
        int32_t lowest = 0x7fffffff;
        for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it) {
            void *family = *it;
            if (!family) continue;
            const int32_t familyId = static_cast<int32_t>(As<cITSFamily>(family)->GetFamilyId());
            if (uint32_t(familyId - 1) < 31999 && familyId < lowest) {
                lowest = static_cast<int32_t>(As<cITSFamily>(family)->GetFamilyId());
                best = As<cITSFamily>(family);
            }
        }
        return best;
    }
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it)
        if (*it && static_cast<int32_t>(As<cITSFamily>(*it)->GetFamilyId()) == id) return As<cITSFamily>(*it);
    return nullptr;
}

cITSFamily *cTSFamilyManager::FindFamilyByBusinessLot(int32_t value)
{
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it)
        if (*it && static_cast<int32_t>(As<cITSFamily>(*it)->GetBusinessLot()) == value) return As<cITSFamily>(*it);
    return nullptr;
}

// ---- creating and removing families ----

// An id below 31999 is replaced by the first id from 1 up that no family has (AL 0 when that passes 31999). The new family
// sorts after every family and removed family (one more than the highest slot 51 value, at least 1). It is made through
// the framework into *out, given the id, the sort key, two values from the singleton-C object's slot 64 object (its slot 6,
// 0 without one), a mode (2 when the singleton's slot 23 object's slot 6 object reports 2 in its slot 18, else 1) and the
// record key {type, group, id, 0}; it is marked (slot 36), added and the families sorted. Message 0xa5 (the id) is sent.
uint8_t cTSFamilyManager::CreateFamily(void **out, int32_t id)
{
    if (id < 31999) {
        int32_t free = 1;
        while (GetFamily(free)) ++free;
        id = free;
        if (free > 31999) return 0;
    }
    int32_t next = 1;
    for (RefPtrVector *vector : {&mFamilies, &mRemovedFamilies})
        for (void **it = vector->mFirst; it != vector->mLast; ++it)
            if (*it && next <= static_cast<int32_t>(As<cITSFamily>(*it)->GetField68())) next = static_cast<int32_t>(As<cITSFamily>(*it)->GetField68()) + 1;
    void *lotState = reinterpret_cast<void *>(TSGlobals()->GetGameStateController());
    uint32_t mode = 1;
    if (As<ifaces::cITSGameStateController>(lotState)->GetNeighborhoodInfo()) {
        mode = As<ifaces::cITSNeighborhoodInfo>(As<ifaces::cITSGameStateController>(lotState)->GetNeighborhoodInfo())->GetKind();
        if (mode != 2) mode = 1;
    }
    uint32_t value = 0;
    if (void *singletonC = GetCachedSingletonC()) {
        if (As<SimSystemConstantsSlot>(singletonC)->GetNeighborhoodConstants())
            As<SimSystemConstantsSlot>(singletonC)->GetNeighborhoodConstants()->GetDefaultFunds(0u, &value);
    }
    GZCOM()->GetClassObject(kFamilyType, kFamilyInterface, out);
    auto *created = As<cITSFamily>(*out);
    created->SetFamilyId(id);
    created->SetField68(next);
    created->SetFunds(value);
    created->SetField70(value);
    created->SetField0C(mode);
    uint32_t key[4] = {kFamilyType, mGroup, uint32_t(id), 0};
    As<ifaces::cIGZPersistResource>(created->GetPersistFace())->SetKey(key);
    created->DeleteResources();
    PushBackCounted(mFamilies, *out);
    if (mFamilies.Size() > 1) SortFamilies(mFamilies);
    SendFamilyMessage(kMsgFamilyCreated, id, false);
    return 1;
}

// For a family with a non-zero id and no home lot that is in the families: it joins the removed families and leaves the
// families (the later ones move down); when the live household's (0x20df9a) value 9 (its slot 15) is the family's id, that
// value becomes 0 (slot 16). Message 0xa4 (the id) is posted.
int32_t cTSFamilyManager::RemoveFamily(cITSFamily *family)
{
    if (!family) return -1;
    const int32_t id = static_cast<int32_t>(family->GetFamilyId());
    if (static_cast<int32_t>(family->GetFamilyId()) == 0 || static_cast<int32_t>(family->GetHomeLot()) != 0) return -1;
    void *household = LiveHousehold();
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it) {
        if (*it != family) continue;
        PushBackCounted(mRemovedFamilies, family);
        // erase: each later element is assigned one place down, then the last is released.
        void **last = mFamilies.mLast;
        for (void **at = it; at + 1 != last; ++at) {
            void *moved = at[1];
            void *old = *at;
            if (moved == old) continue;
            if (moved) static_cast<cIGZUnknown *>(moved)->AddRef();
            *at = moved;
            if (old) static_cast<cIGZUnknown *>(old)->Release();
        }
        void *tail = mFamilies.mLast[-1];
        if (tail) static_cast<cIGZUnknown *>(tail)->Release();
        --mFamilies.mLast;
        if (As<ifaces::cTSSimulator>(household)->GetGlobal(9) == id) As<ifaces::cTSSimulator>(household)->SetGlobal(9, 0);
        SendFamilyMessage(kMsgFamilyRemoved, id, true);
        return 0;
    }
    return -1;
}

void cTSFamilyManager::RemoveEmptyFamilies()
{
    for (;;) {
        cITSFamily *found = nullptr;
        for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it) {
            void *family = *it;
            if (family && static_cast<int32_t>(As<cITSFamily>(family)->CountMembers(3)) == 0 && static_cast<int32_t>(As<cITSFamily>(family)->GetFamilyId()) != 0) {
                found = As<cITSFamily>(family);
                break;
            }
        }
        if (!found) return;
        if (static_cast<int32_t>(found->GetHomeLot()) != 0) found->SetHomeLot(0);
        RemoveFamily(found);
    }
}

// ---- members ----

// Unless the family already has the neighbour (slot 29 with its id, slot 15): the neighbour's family value (0x3d, slot 16)
// is read, the family adds it (slot 7), the singleton's slot 6 object refreshes (slot 26). When the family then reports the
// member (slot 28): the neighbour manager's (singleton slot 26) record of it (slot 43) gets values 0x3d = family id and
// 0x43 = 0 (slot 11, flag 1), the neighbour too (slot 17), the family is marked dirty (slot 23) and told (slot 9). For a
// family and a previous family both with ids in 1..31999 where the previous one still has members, the lot objects of the
// neighbour's lot (key {0xac598eac, its slot 10 / 67 / 11 value, 1, 0}, interface 0xac598ea8) are refreshed (slots 22,
// 23, 24). Message 0x94 (family id) is posted and 0 returned. Otherwise -1.
int32_t cTSFamilyManager::AddNeighborToFamily(void *neighbor, cITSFamily *family, cITSFamily *previousFamily)
{
    if (!family || !neighbor) return -1;
    if (family->HasMemberId(As<ifaces::cITSNeighbor>(neighbor)->GetPersonDataId())) return -1;
    // Preserve the original's GetAttribute(0x3d) read (observed by the recording fake).
    static_cast<void>(As<ifaces::cITSNeighbor>(neighbor)->GetAttribute(0x3d));
    family->AddMemberId(As<ifaces::cITSNeighbor>(neighbor)->GetPersonDataId());
    cITSGlobals *app = TSGlobals();
    As<ifaces::cITSNeighborhood>(app->GetNeighborhood())->RefreshLotFlags();
    if (!family->FindMemberId(As<ifaces::cITSNeighbor>(neighbor)->GetPersonDataId())) return -1;
    void *neighbors = reinterpret_cast<void *>(app->GetObjectTable());
    void *record = As<ifaces::GscObjectTable>(neighbors)->FindObjectByHandle(
        As<ifaces::cITSNeighbor>(neighbor)->GetPersonDataId());
    if (record) {
        As<ifaces::cITSPerson>(record)->SetPersonData(0x3d, family->GetFamilyId(), 1);
        As<ifaces::cITSPerson>(record)->SetPersonData(0x43, 0, 1);
    }
    As<ifaces::cITSNeighbor>(neighbor)->SetAttribute(0x3d, static_cast<uint16_t>(family->GetFamilyId()));
    As<ifaces::cITSNeighbor>(neighbor)->SetAttribute(0x43, 0);
    family->SetFlag79(1);
    family->ImportLotIntoGroup1(As<ifaces::cITSNeighbor>(neighbor)->GetPersonDataId());
    if (static_cast<int32_t>(family->GetFamilyId()) >= 1 && static_cast<int32_t>(family->GetFamilyId()) < 32000 && previousFamily &&
        static_cast<int32_t>(previousFamily->GetFamilyId()) >= 1 && static_cast<int32_t>(previousFamily->GetFamilyId()) < 32000) {
        void *persist = PersistSystem();
        // Mirrors the original's unused local vector (observed if allocator/free hooks are active).
        ServiceRefVector unused{};
        if (static_cast<int32_t>(previousFamily->CountMembers(3)) != 0) {
            void *personData = reinterpret_cast<void *>(As<ifaces::cITSNeighbor>(neighbor)->GetPersonData());
            void *fileRef = As<ifaces::TokenObjectInfo>(personData)->GetFileRef();
            const uint32_t group = As<cITSObjectFileRef>(fileRef)->GetGroup();
            const uint32_t key[4] = {0xac598eac, group, 1, 0};
            void *objects = nullptr;
            if (As<ifaces::cITSPersistSystem>(persist)->GetResource(reinterpret_cast<const Key16 *>(key), 0xac598ea8u, &objects, 0u, 0u)) {
                auto *refresh = As<SimOutfitDataSlots>(objects);
                refresh->GetAges();
                refresh->GetGenders();
                refresh->GetSpecies();
            }
            if (objects) static_cast<cIGZUnknown *>(objects)->Release();
        }
        unused.ReleaseAndFree();
    }
    SendFamilyMessage(kMsgFamilyChanged, 0, true, family);
    return 0;
}

// Without a family the neighbour's family value (0x3d, 16 bits) names it (none for 0). When the family reports the member
// (slot 28): the neighbour manager's record of it gets 0x3d = 0 (slot 11, flag 1), the neighbour too (slot 17), the family
// removes it (slot 8), the singleton's slot 6 object refreshes (slot 26), the family is marked dirty (slot 23) and message
// 0x94 (family id) is posted: 0. Otherwise -1.
int32_t cTSFamilyManager::RemoveNeighborFromFamily(void *neighbor, cITSFamily *family)
{
    const int32_t familyId = static_cast<int16_t>(As<ifaces::cITSNeighbor>(neighbor)->GetAttribute(0x3d));
    if (!family) {
        if (familyId == 0) return -1;
        family = GetFamily(familyId);
        if (!family) return -1;
    }
    if (!family->FindMemberId(As<ifaces::cITSNeighbor>(neighbor)->GetPersonDataId())) return -1;
    cITSGlobals *app = TSGlobals();
    void *neighbors = reinterpret_cast<void *>(app->GetObjectTable());
    void *record = As<ifaces::GscObjectTable>(neighbors)->FindObjectByHandle(
        As<ifaces::cITSNeighbor>(neighbor)->GetPersonDataId());
    if (record) As<ifaces::cITSPerson>(record)->SetPersonData(0x3d, 0, 1);
    As<ifaces::cITSNeighbor>(neighbor)->SetAttribute(0x3d, 0);
    family->RemoveMemberId(As<ifaces::cITSNeighbor>(neighbor)->GetPersonDataId());
    As<ifaces::cITSNeighborhood>(app->GetNeighborhood())->RefreshLotFlags();
    family->SetFlag79(1);
    SendFamilyMessage(kMsgFamilyChanged, 0, true, family);
    return 0;
}

// ---- id lists ----

using FamilyIdVector = std::vector<uint16_t, GZServiceAllocator<uint16_t>>;

void cTSFamilyManager::GetFamilyIds(void *ids)
{
    auto *out = static_cast<FamilyIdVector *>(ids);
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it)
        if (*it) out->push_back(static_cast<uint16_t>(As<cITSFamily>(*it)->GetFamilyId()));
}

void cTSFamilyManager::GetHomelessFamilyIds(void *ids)
{
    auto *out = static_cast<FamilyIdVector *>(ids);
    for (void **it = mFamilies.mFirst; it != mFamilies.mLast; ++it) {
        void *family = *it;
        if (!family || static_cast<int32_t>(As<cITSFamily>(family)->GetHomeLot()) >= 1) continue;
        const uint32_t id = As<cITSFamily>(family)->GetFamilyId();
        if (id - 1 < 31999) out->push_back(uint16_t(id));
    }
}

// ---- lots ----

uint8_t cTSFamilyManager::MoveFamilyIntoLot(int32_t id, int32_t lot)
{
    void *family = GetFamily(id);
    if (!family) return 1;
    if (FindFamilyByLot(lot)) return 0;
    As<cITSFamily>(family)->SetHomeLot(lot);
    As<cITSFamily>(family)->SetBusinessLot(lot);
    As<cITSFamily>(family)->SetFlagBit2(1);
    return 1;
}

uint8_t cTSFamilyManager::IsObjectInFamily(int32_t id, void *object)
{
    cITSFamily *family = FamilyOfNeighbor(As<LotOwnerSlot>(object)->GetOwnerNeighborId());
    NeighborDataRef held(family);
    return family && static_cast<int32_t>(family->GetFamilyId()) == id;
}

// -1 without the singleton or its lot manager (slot 6); 2 without the lot (lot manager slot 57) or for a lot of type 6, 7
// or 10 (the lot's slot 4 object's slot 8); 1 without the family. Then: type 1 gives 3, type 5 gives 10, type 3 without
// slot 24 (8) of the same object gives 4. For a lot someone lives in (slot 10): type 8 defers to slot 25; otherwise the
// occupant's slot 25 with the family decides (1-3, 8: 5; 4-6: 6; 7: 8; 9: 9; else 0). For an empty lot: type 8 defers to
// slot 25 (13 and 9 kept, else 0); otherwise 9 when the family has no members of kind 1 (slot 24), 0 for a lot of
// type 2 (slot 32), and else the lot manager's price check (slot 23): 7 when the family's funds are below the price.
int32_t cTSFamilyManager::CanMoveFamilyIntoLot(int32_t id, int32_t lot)
{
    cITSGlobals *app = TSGlobals();
    if (!app) return -1;
    void *lots = reinterpret_cast<void *>(app->GetNeighborhood());
    if (!lots) return -1;
    void *lotObject = reinterpret_cast<void *>(As<ifaces::cITSNeighborhood>(lots)->GetLot(lot));
    if (!lotObject) return 2;
    void *family = GetFamily(id);
    if (!family) return 1;
    void *occupant = FindFamilyByLot(lot);
    bool deferred = false;
    switch (As<BaseLotInfoTypeSlot>(As<ifaces::cITSLotInfo>(lotObject)->GetBaseLotInfo())->GetBaseLotType()) {
    case 1: return 3;
    case 3:
        if (!As<ifaces::cITSBaseLotInfo>(As<ifaces::cITSLotInfo>(lotObject)->GetBaseLotInfo())->HasFlags(8)) return 4;
        break;
    case 5: return 10;
    case 6:
    case 7:
    case 10: return 2;
    case 8: deferred = true; break;
    default: break;
    }
    if (occupant && !deferred) {
        switch (As<cITSFamily>(occupant)->CheckMoveIn(As<cITSFamily>(family))) {
        case 1:
        case 2:
        case 3:
        case 8: return 5;
        case 4:
        case 5:
        case 6: return 6;
        case 7: return 8;
        case 9: return 9;
        default: return 0;
        }
    }
    if (deferred) {
        const int32_t result = CheckLotMembers(id, lot);
        return result == 13 ? 13 : result == 9 ? 9 : 0;
    }
    if (static_cast<int32_t>(As<cITSFamily>(family)->CountMembers(1)) == 0) return 9;
    if (static_cast<int32_t>(As<ifaces::cITSLotInfo>(lotObject)->GetLotType()) == 2) return 0;
    int32_t price = 0;
    uint8_t unused = 0;
    uint8_t priced = 0;
    if (!As<ifaces::cITSNeighborhood>(lots)->GetLotValue(lot, &price, &unused, &priced, 1) || !priced) return 0;
    return As<cITSFamily>(family)->GetFunds() < price ? 7 : 0;
}

// For an apartment base lot (lot manager slot 57, type 8 in slot 32): 12 unless one of its sub-lots (slots 42 / 43) has a
// family (singleton slot 9, slot 10) whose slot 24 (0xf) value plus `count` is at most 8 (unsigned), then 0; past that,
// when the lot's sub-lot count reaches its slot 47 value (signed byte), 11 becomes 13 and 0 becomes 11.
int32_t cTSFamilyManager::CheckLotAges(int32_t count, int32_t lot)
{
    cITSGlobals *app = TSGlobals();
    if (!app) return -1;
    void *lots = reinterpret_cast<void *>(app->GetNeighborhood());
    if (!lots) return -1;
    void *lotObject = reinterpret_cast<void *>(As<ifaces::cITSNeighborhood>(lots)->GetLot(lot));
    if (!lotObject || static_cast<int32_t>(As<ifaces::cITSLotInfo>(lotObject)->GetLotType()) != 8) return 2;
    int32_t result = 12;
    auto *subLots = As<LotInfoSubLotsSlot>(lotObject);
    auto *families = TSGlobals()->GetFamilyManager();
    for (int32_t i = 0; i < subLots->GetConnectionCount(); ++i) {
        cITSFamily *occupant = As<::cITSFamilyManager>(families)->FindFamilyByLot(subLots->GetConnectionLot(i));
        // ORIGINAL-BUG: occupant is not null-checked; an empty sub-lot dereferences null (0x4b4e40).
        if (uint32_t(static_cast<int32_t>(occupant->CountMembers(0xf)) + count) <= 8) {
            result = 0;
            break;
        }
    }
    const int32_t limit = subLots->GetSubLotLimit();
    if (subLots->GetConnectionCount() >= limit) result = result == 12 ? 13 : 11;
    return result;
}

// The same shape: 12 unless slot 23 of this (the id and a sub-lot) answers 0 for one of the sub-lots, then 0; the count
// against slot 47 as above; and when the family (slot 11) has no members of kind 1 (slot 24), 12 becomes 9 and 0 or 13
// become 11.
int32_t cTSFamilyManager::CheckLotMembers(int32_t id, int32_t lot)
{
    cITSGlobals *app = TSGlobals();
    if (!app) return -1;
    void *lots = reinterpret_cast<void *>(app->GetNeighborhood());
    if (!lots) return -1;
    void *lotObject = reinterpret_cast<void *>(As<ifaces::cITSNeighborhood>(lots)->GetLot(lot));
    if (!lotObject || static_cast<int32_t>(As<ifaces::cITSLotInfo>(lotObject)->GetLotType()) != 8) return 2;
    int32_t result = 12;
    auto *subLots = As<LotInfoSubLotsSlot>(lotObject);
    for (int32_t i = 0; i < subLots->GetConnectionCount(); ++i) {
        if (CanMoveFamilyIntoLot(id, subLots->GetConnectionLot(i)) == 0) {
            result = 0;
            break;
        }
    }
    const int32_t limit = subLots->GetSubLotLimit();
    if (subLots->GetConnectionCount() >= limit) result = result == 12 ? 13 : 11;
    // ORIGINAL-BUG: GetFamily(id) is not null-checked (0x4b4d40).
    if (static_cast<int32_t>(GetFamily(id)->CountMembers(1)) == 0) result = result != 12 ? 11 : 9;
    return result;
}

// ---- the data container face (import and export) ----

namespace {
constexpr uint32_t kFamilyContextInterface = 0x6db6f3ff; // cITSFamilyDataImportExportContext
constexpr uint32_t kSegmentInterface = 0x656b8f0c;       // the persist database segment the container carries
constexpr uint32_t kLotRecordType = 0x8db8ad90;          // the type of the record that holds a lot's data
constexpr uint32_t kRecordWriterInterface = 0xc51b11cb;  // a record's stream writer
constexpr uint32_t kLotRecordVersion = 0xcb;             // the version the lot record is written with
constexpr uint32_t kFamilyRecordVersion = 0x55;          // cTSFamily::kVersion
} // namespace

bool cTSFamilyManager::Export(ifaces::cITSDataImportExportContext *exportContext)
{
    uint8_t result = 0;
    void *store = CachedServiceGetter<ts2_rva_10faf78, 0x0c4f252f, 0x2c4f2954>();
    void *context = nullptr;
    if (exportContext && exportContext->QueryInterface(kFamilyContextInterface, &context)) {
        void *segment = nullptr;
        if (exportContext->QueryHeld(kSegmentInterface, &segment)) {
            cITSGlobals *app = TSGlobals();
            void *persist = PersistSystem();
            ServiceBlockVector ids{};
            As<FamilyImportContextSlot>(context)->CopyIds(&ids);
            for (const uint32_t *id = static_cast<const uint32_t *>(ids.mFirst); id != ids.mLast; ++id) {
                void *family = GetFamily(*id);
                if (!family) continue;
                // Writes the family's record into the container's segment under the container's group, then puts the
                // family's own key back.
                uint32_t savedKey[4];
                As<ifaces::cIGZPersistResource>(As<cITSFamily>(family)->GetPersistFace())->GetKey(savedKey);
                As<cITSFamily>(family)->LoadFirstGroup();
                uint32_t key[4] = {savedKey[0], savedKey[1], savedKey[2], savedKey[3]};
                key[1] = exportContext->GetGroup();
                As<ifaces::cIGZPersistResource>(As<cITSFamily>(family)->GetPersistFace())->SetKey(key);
                const uint8_t saved = As<cITSFamily>(family)->SaveTexts(kFamilyRecordVersion);
                const uint8_t members = As<cITSFamily>(family)->SaveFirstGroup(uint8_t(1));
                result = members & saved & 1;
                void *face = As<cITSFamily>(family)->GetPersistFace();
                As<ifaces::cITSPersistSystem>(persist)->SaveResource(As<ifaces::cIGZPersistResource>(face), segment);
                As<ifaces::cIGZPersistResource>(As<cITSFamily>(family)->GetPersistFace())->SetKey(savedKey);
                // Hands the family its own name back: the setter marks the family modified.
                As<cITSFamily>(family)->SetName(As<cITSFamily>(family)->GetName());
                As<BinCatalogSlot>(store)->RemoveSource(segment);
                if (!app || !app->GetNeighborhood()) continue;
                auto *lots = As<ifaces::cITSNeighborhood>(app->GetNeighborhood());
                void *lotData = lots->GetFamilyInventory(As<cITSFamily>(family)->GetFamilyId());
                if (!lotData) continue;
                // The home lot's data goes into a record of the segment too.
                const uint32_t recordKey[4] = {kLotRecordType, exportContext->GetGroup(), 1, 0};
                void *record = nullptr;
                if (As<PersistSegmentRecordSlot>(segment)->OpenRecord(recordKey, &record, uint32_t(2))) {
                    void *writer = nullptr;
                    if (static_cast<cIGZUnknown *>(record)->QueryInterface(kRecordWriterInterface, &writer)) {
                        auto *stream = As<RecordStreamWriterSlot>(writer);
                        stream->SetUint32(kLotRecordVersion);
                        // Ownership of metadata passes to the stream.
                        auto *metadata = new cRZVariant(uint32_t(kLotRecordVersion));
                        stream->SetMetadata(metadata);
                        result &= As<InventoryStreamSlot>(lotData)->Write(writer);
                    }
                    As<PersistSegmentRecordSlot>(segment)->CloseRecord(record);
                    if (writer) static_cast<cIGZUnknown *>(writer)->Release();
                }
                if (record) static_cast<cIGZUnknown *>(record)->Release();
            }
            ids.FreeBlock();
        }
        if (segment) static_cast<cIGZUnknown *>(segment)->Release();
    }
    if (context) static_cast<cIGZUnknown *>(context)->Release();
    return result;
}

namespace {
constexpr uint32_t kNeighborhoodContextInterface = 0x4e9c59c7; // cITSNeighborDataImportExportContext (id maps of the lots)
constexpr uint32_t kHoodRecordType = 0x4e474248;
constexpr uint32_t kHoodRecordInterface = 0x7aa51c46;
constexpr uint32_t kRecordReaderInterface = 0x51b11bd;         // a record's stream reader
constexpr uint32_t kLotDataClass = 0xaba73af;                   // framework class of the lot data read from a record
constexpr uint32_t kLotDataInterface = 0xaba72b8;
constexpr uint32_t kObjectMapInterface = 0xdb5c0c2;             // the destination context's object-id mapping
constexpr uint32_t kLotObjectTypeA = 0x4dd398a5;                // the two entry types that carry per-slot ids
constexpr uint32_t kLotObjectTypeB = 0xedd39930;

// Copies the imported family's data onto the family it maps to, then brings its lot data over (see Import).
void ImportFamily(ifaces::cITSDataImportExportContext *container, void *context, void *lotContext, cITSGlobals *app,
                  void *hood, void *segment, void *source, void *target, ServiceRefVector &objects, uint8_t &result)
{
    As<cITSFamily>(target)->SetName(As<cITSFamily>(source)->GetName());
    As<cITSFamily>(target)->SetFunds(As<cITSFamily>(source)->GetFunds());
    As<cITSFamily>(target)->SetField70(As<cITSFamily>(source)->GetFunds());
    As<FamilyFlagDwordSlot>(target)->SetFlagBit1(uint32_t(As<FamilyFlagDwordSlot>(source)->GetFlagBit1()));
    As<FamilyFlagDwordSlot>(target)->SetFlagBit0(uint32_t(As<FamilyFlagDwordSlot>(source)->GetFlagBit0()));
    As<FamilyFlagDwordSlot>(target)->SetFlagBit3(uint32_t(As<FamilyFlagDwordSlot>(source)->GetFlagBit3()));
    As<cITSFamily>(target)->SetDescription(As<cITSFamily>(source)->GetDescription());
    As<cITSFamily>(target)->SetFlag79(1);
    As<cITSFamily>(target)->SetUniqueId(As<cITSFamily>(source)->GetUniqueId(0));
    if (lotContext) {
        // The lots map through the neighbourhood context.
        uint32_t mapped = 0;
        if (As<NeighborhoodImportContextSlot>(lotContext)->GetMappedNeighborhoodId(As<cITSFamily>(source)->GetHomeLot(), &mapped))
            As<cITSFamily>(target)->SetHomeLot(mapped);
        mapped = 0;
        if (As<NeighborhoodImportContextSlot>(lotContext)->GetMappedNeighborhoodId(As<cITSFamily>(source)->GetBusinessLot(), &mapped))
            As<cITSFamily>(target)->SetBusinessLot(mapped);
        uint32_t uniqueMapped = 0;
        if (As<NeighborhoodImportContextSlot>(lotContext)->GetAux(As<cITSFamily>(target)->GetUniqueId(0),
                                                                            &uniqueMapped))
            As<cITSFamily>(target)->SetUniqueId(uniqueMapped);
    }
    As<cITSFamily>(source)->CollectObjectsOfGroup1(&objects);
    for (void **object = objects.mFirst, **end = objects.mLast; object != end; ++object)
        As<cITSFamily>(target)->InsertObjectIntoGroup1(*object);
    result = 1;
    if (!app || !app->GetNeighborhood()) return;
    auto *lots = As<ifaces::cITSNeighborhood>(app->GetNeighborhood());
    void *lotData = lots->GetFamilyInventory(As<cITSFamily>(target)->GetFamilyId());
    if (!lotData) return;
    As<ifaces::cITSInventory>(lotData)->ClearTokens(uint32_t(0));
    As<ifaces::cITSInventory>(lotData)->ClearEntries();
    // The lot's source data: the hood record's entry for the family, else the lot record read from the segment.
    void *lotSource = nullptr;
    if (hood) {
        void *found = As<ifaces::cITSNeighborhood>(hood)->GetFamilyInventory(As<cITSFamily>(source)->GetFamilyId());
        if (found) {
            static_cast<cIGZUnknown *>(found)->AddRef();
            lotSource = found;
        }
    }
    if (!lotSource) {
        const uint32_t recordKey[4] = {kLotRecordType, container->GetGroup(), 1, 0};
        void *record = nullptr;
        if (As<PersistSegmentRecordSlot>(segment)->OpenRecord(recordKey, &record, uint32_t(1))) {
            void *reader = nullptr;
            if (static_cast<cIGZUnknown *>(record)->QueryInterface(kRecordReaderInterface, &reader)) {
                uint32_t version = kLotRecordVersion;
                auto *stream = As<RecordStreamReaderSlot>(reader);
                stream->GetUint32(&version);
                auto *metadata = new cRZVariant(uint32_t(version));
                stream->SetMetadata(metadata);
                void *created = nullptr;
                GZCOM()->GetClassObject(kLotDataClass, kLotDataInterface, &created);
                result = As<InventoryStreamSlot>(created)->Read(reader) & 1;
                if (created) static_cast<cIGZUnknown *>(created)->AddRef();
                lotSource = created;
                if (created) static_cast<cIGZUnknown *>(created)->Release();
            }
            As<PersistSegmentRecordSlot>(segment)->CloseRecord(record);
            if (reader) static_cast<cIGZUnknown *>(reader)->Release();
        }
        if (record) static_cast<cIGZUnknown *>(record)->Release();
    }
    if (lotSource) {
        // Entries keep their tag mapped through the destination context's object map; a tag that is a plain zero or one the
        // lot catalog knows goes into the lot data.
        void *map = nullptr;
        As<FamilyImportContextSlot>(context)->QueryDestination(kObjectMapInterface, &map);
        void **entry = nullptr, **last = nullptr;
        As<ifaces::cITSInventory>(lotSource)->TokensBegin(&entry);
        As<ifaces::cITSInventory>(lotSource)->TokensEnd(&last);
        for (; entry != last; ++entry) {
            void *item = *entry;
            uint32_t mappedTag = 0;
            const uint32_t entryTag = As<ifaces::cITSInventoryToken>(item)->GetGuid(); // asked before the map is looked at
            if (map && As<NeighborIdMapSlot>(map)->MapKey(entryTag, &mappedTag))
                As<ifaces::cITSInventoryToken>(item)->SetGuid(mappedTag);
            const uint32_t tag = As<ifaces::cITSInventoryToken>(item)->GetGuid();
            void *known = app->GetObjectDefTable()->FindRecord(tag);
            if (tag == 0) {
                if (!known) continue;
            } else if (tag == kLotObjectTypeA || tag == kLotObjectTypeB) {
                // ORIGINAL-BUG: the object map is used unchecked here (a null map crashes when an entry has ids).
                const int32_t count = int16_t(static_cast<uint32_t>(As<ifaces::cITSInventoryToken>(item)->GetPropertyCount()));
                if (count != 0) {
                    uint32_t index = 0;
                    do {
                        const uint32_t slotIndex = uint16_t(index);
                        const int32_t value = int16_t(As<ifaces::cITSInventoryToken>(item)->GetProperty(slotIndex));
                        uint32_t mappedValue = 0xffffffff;
                        As<NeighborIdMapSlot>(map)->MapId(value, &mappedValue);
                        As<ifaces::cITSInventoryToken>(item)->SetProperty(slotIndex, mappedValue);
                        ++index;
                    } while (index < uint32_t(count));
                }
            }
            As<ifaces::cITSInventory>(lotData)->AddToken(item);
        }
        void **extra = nullptr, **extraLast = nullptr;
        As<ifaces::cITSInventory>(lotSource)->EntriesBegin(&extra);
        As<ifaces::cITSInventory>(lotSource)->EntriesEnd(&extraLast);
        for (; extra != extraLast; ++extra) {
            void *item = *extra;
            uint32_t mappedTag = 0;
            const uint32_t entryTag = As<ifaces::cITSInventoryToken>(item)->GetGuid(); // asked before the map is looked at
            if (map && As<NeighborIdMapSlot>(map)->MapKey(entryTag, &mappedTag))
                As<ifaces::cITSInventoryToken>(item)->SetGuid(mappedTag);
            auto *catalog = app->GetObjectDefTable();
            void *known = catalog->FindRecord(As<ifaces::cITSInventoryToken>(item)->GetGuid());
            if (As<ifaces::cITSInventoryToken>(item)->GetGuid() == 0 || known)
                As<ifaces::cITSInventory>(lotData)->AddEntry(item);
        }
        if (map) static_cast<cIGZUnknown *>(map)->Release();
        static_cast<cIGZUnknown *>(lotSource)->Release();
    }
}
} // namespace

bool cTSFamilyManager::Import(ifaces::cITSDataImportExportContext *importContext)
{
    uint8_t result = 0;
    void *context = nullptr;
    if (importContext && importContext->QueryInterface(kFamilyContextInterface, &context)) {
        void *lotContext = nullptr;
        importContext->QueryInterface(kNeighborhoodContextInterface, &lotContext);
        void *segment = nullptr;
        if (importContext->QueryHeld(kSegmentInterface, &segment)) {
            cITSGlobals *app = TSGlobals();
            void *persist = PersistSystem();
            void *store = CachedServiceGetter<ts2_rva_10faf78, 0x0c4f252f, 0x2c4f2954>();
            if (store) As<BinCatalogSlot>(store)->AddSource(segment, uint32_t(1));
            void *hood = nullptr;
            const uint32_t hoodKey[4] = {kHoodRecordType, importContext->GetGroup(), 1, 0};
            As<ifaces::cITSPersistSystem>(persist)->GetResource(reinterpret_cast<const Key16 *>(hoodKey), kHoodRecordInterface, &hood, 0u, 0u);
            ServiceBlockVector keys{};
            {
                const uint32_t group = importContext->GetGroup();
                As<ifaces::cITSPersistSystem>(persist)->ListKeys(&keys, group, cTSFamilyManager::kFamilyType);
            }
            for (const uint32_t *keyAt = static_cast<const uint32_t *>(keys.mFirst); keyAt != keys.mLast; keyAt += 4) {
                const uint32_t key[4] = {keyAt[0], keyAt[1], keyAt[2], keyAt[3]};
                void *source = nullptr;
                As<ifaces::cITSPersistSystem>(persist)->GetResource(reinterpret_cast<const Key16 *>(key), cTSFamilyManager::kFamilyInterface, &source, 0u, 0u);
                As<cITSFamily>(source)->LoadTexts(key[2], key[1]);
                uint32_t mappedId = 0xffffffff;
                const uint32_t sourceId = As<cITSFamily>(source)->GetFamilyId();
                if (As<FamilyImportContextSlot>(context)->GetMappedId(sourceId, &mappedId)) {
                    void *target = GetFamily(mappedId);
                    if (target) {
                        As<cITSFamily>(source)->LoadFirstGroup();
                        ServiceRefVector objects{};
                        ImportFamily(importContext, context, lotContext, app, hood, segment, source, target, objects,
                                     result);
                        objects.ReleaseAndFree();
                    }
                }
                if (source) static_cast<cIGZUnknown *>(source)->Release();
            }
            if (store) As<BinCatalogSlot>(store)->RemoveSource(segment);
            keys.FreeBlock();
            if (hood) static_cast<cIGZUnknown *>(hood)->Release();
        }
        if (segment) static_cast<cIGZUnknown *>(segment)->Release();
        if (lotContext) static_cast<cIGZUnknown *>(lotContext)->Release();
    }
    if (context) static_cast<cIGZUnknown *>(context)->Release();
    return result;
}

// ---- the statistics report ----

namespace {
// A copy of a log text kept in the report: a cRZString (0x20 bytes) built by copying the text, destroyed through its virtual
// destructor like the log's entries.
struct LogCopy {
    cRZString mText;
    explicit LogCopy(const FamilyLogEntry &source) : LogCopy(source.mText) {}
    LogCopy(const LogCopy &source) : LogCopy(source.mText) {}
    LogCopy &operator=(const LogCopy &) = delete;

private:
    explicit LogCopy(const cRZString &from)
        : mText(from.mString.data(), static_cast<uint32_t>(from.mString.size()))
    {
    }
};
static_assert(sizeof(LogCopy) == 0x20);

// What the report hands to the statistics sink (family slot 65's object, slot 6): 0x54 bytes. The words at +2.. count the
// members of the family and their kinds.
struct FamilyStatistics {
    uint16_t mHomeLot;                  // +0x00 the family's slot 42
    uint16_t mMembers;                  // +0x02 neighbours found for the member ids
    uint16_t mKinds[4];                 // +0x04 members by (flag 0x41 set) | (value 0x3a below 0x12) * 2
    uint16_t mFlagged;                  // +0x0c members of kind 0 or 1 with flag 0x38
    uint16_t mHolderValueA;             // +0x0e
    uint32_t mHouseholdA;               // +0x10 household slot 35
    uint32_t mHouseholdB;               // +0x14 household slot 36
    uint16_t mHolderValueB;             // +0x18
    uint16_t mHolderValueC;             // +0x1a
    uint32_t mCreatedValue[8];          // +0x1c created object's slot 4 with 1, 4, 3, 5, 6, 0 + 2, 7; then household slot 29
    int16_t mMax;                       // +0x3c largest value 0xa0 among the members
    int16_t mMin;                       // +0x3e smallest
    uint8_t mHouseholdFlagA;            // +0x40 household slot 15 with 0x2a
    uint8_t mHouseholdFlagB;            // +0x41 with 0x1e
    uint8_t mFamilyFromLot;             // +0x42 the family came from the current lot, not from the lot state
    uint8_t mAlignPad;                  // +0x43 (left unwritten by the original)
    std::vector<LogCopy, GZServiceAllocator<LogCopy>> mLog; // +0x44 copies of the manager's log texts
    uint16_t mFamilyValue;              // +0x50 family slot 61
    uint16_t mTailPad;
};
static_assert(sizeof(FamilyStatistics) == 0x54);
static_assert(offsetof(FamilyStatistics, mLog) == 0x44);
static_assert(offsetof(FamilyStatistics, mMax) == 0x3c);
} // namespace

void cTSFamilyManager::ReportStatistics()
{
    auto *lotState = TSGlobals()->GetGameStateController();
    bool fromLot = false;
    void *family = lotState->GetCurrentFamily();
    if (!family) {
        const int32_t lot = lotState->GetTransitionFamilyLotId();
        if (!lot) return;
        family = FindFamilyByLot(lot);
        fromLot = true;
        if (!family) return;
    }
    FamilyStatistics stats{};
    stats.mHomeLot = static_cast<uint16_t>(As<cITSFamily>(family)->GetHomeLot());
    bool haveRange = false;
    void *household = LiveHousehold();
    cITSGlobals *app = TSGlobals();
    auto *neighbors = app->GetObjectTable();
    const int32_t members = static_cast<int32_t>(As<cITSFamily>(family)->CountMembers(3));
    for (int32_t i = 0; i < members; ++i) {
        const uint32_t *id = As<cITSFamily>(family)->GetMemberIdSlot(i);
        void *neighbor = neighbors->FindObjectByHandle(*id);
        if (!neighbor) continue;
        ++stats.mMembers;
        const uint32_t flagSet = As<ifaces::cITSPerson>(neighbor)->GetPersonData(uint32_t(0x41), uint32_t(1)) != 0;
        const uint32_t young = int16_t(As<ifaces::cITSPerson>(neighbor)->GetPersonData(uint32_t(0x3a), uint32_t(1))) < 0x12 ? 2 : 0;
        const uint32_t kind = flagSet | young;
        ++stats.mKinds[kind];
        if (kind < 2 && As<ifaces::cITSPerson>(neighbor)->GetPersonData(uint32_t(0x38), uint32_t(1)) != 0) ++stats.mFlagged;
        const int16_t value = int16_t(As<ifaces::cITSPerson>(neighbor)->GetPersonData(uint32_t(0xa0), uint32_t(1)));
        if (haveRange) {
            if (value > stats.mMax) stats.mMax = value;
            else if (value < stats.mMin) stats.mMin = value;
        } else {
            stats.mMin = value;
            haveRange = true;
            stats.mMax = value;
        }
    }
    void *holder = nullptr;
    As<LotStatsSourceSlot>(app->GetLot())->GetLotStats(&holder);
    auto *holderSlots = As<LotStatsHolderSlot>(holder);
    auto *simStats = As<SimulatorStatsSlot>(household);
    stats.mHolderValueA = holderSlots->GetValueA();
    stats.mHouseholdA = simStats->GetStat35();
    stats.mHouseholdB = static_cast<uint32_t>(As<ifaces::cTSSimulator>(household)->GetValueAC());
    stats.mHolderValueB = holderSlots->GetValueB();
    stats.mHolderValueC = holderSlots->GetValueC();
    void *created = nullptr;
    GZCOM()->GetClassObject(uint32_t(0x7a3ce443), uint32_t(0x7a3dd334), &created);
    simStats->GetTodaysExpenses(created);
    auto *createdStats = As<ExpenseReportSlot>(created);
    stats.mCreatedValue[0] = createdStats->GetValue(1);
    stats.mCreatedValue[1] = createdStats->GetValue(4);
    stats.mCreatedValue[2] = createdStats->GetValue(3);
    stats.mCreatedValue[3] = createdStats->GetValue(5);
    stats.mCreatedValue[4] = createdStats->GetValue(6);
    const uint32_t first = createdStats->GetValue(0);
    stats.mCreatedValue[5] = createdStats->GetValue(2) + first;
    stats.mCreatedValue[6] = createdStats->GetValue(7);
    stats.mCreatedValue[7] = simStats->GetFamilyFunds();
    stats.mFamilyValue = static_cast<uint16_t>(As<cITSFamily>(family)->FlushChanges());
    stats.mHouseholdFlagA = static_cast<uint16_t>(As<ifaces::cTSSimulator>(household)->GetGlobal(uint32_t(0x2a))) != 0;
    stats.mHouseholdFlagB = static_cast<uint16_t>(As<ifaces::cTSSimulator>(household)->GetGlobal(uint32_t(0x1e))) != 0;
    stats.mFamilyFromLot = fromLot;
    for (const FamilyLogEntry &entry : mLog) stats.mLog.emplace_back(entry);
    mLog.clear();
    if (void *sink = As<cITSFamily>(family)->GetRecord()) As<FamilyHistorySlot>(sink)->Report(&stats);
    if (created) static_cast<cIGZUnknown *>(created)->Release();
    if (holder) static_cast<cIGZUnknown *>(holder)->Release();
}

// ---- the RVA hooks' adapters (one statement each: matchcheck v7 ties them to the member in our vtable) ----

using Adapters = cTSFamilyManagerAdapters;

// 0x4b5f50: QueryInterface (slot 0).
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t id, void **out)
{
    [[msvc::forceinline_calls]] return self->Self::QueryInterface(id, out);
}
uint32_t __fastcall Adapters::Release(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::Release();
}
uint8_t __fastcall Adapters::UnregisterMessages(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::UnregisterMessages();
}
