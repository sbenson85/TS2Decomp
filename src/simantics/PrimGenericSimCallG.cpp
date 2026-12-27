#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscEntryTable.h"
#include "ifaces/GscFrame.h"
#include "ifaces/GscGate.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/GscPeopleTable.h"
#include "ifaces/TokenFamilyEntry.h"
#include "ifaces/TokenPerson.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSStringSet.h"
#include "ifaces/cITSWantSimulator.h"
#include "ifaces/cTSBehavior.h"
#include "ifaces/cTSObject.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallMath.h"
#include "simantics/PrimGenericSimCallMessage.h"
#include "simantics/PrimGenericSimCallRefs.h"
#include "simantics/PrimXCommon.h"
#include "ts/cTSObjectFileRef.h"

#include <vector>

using gscmsg::MessageRef;
using gscmsg::MessageServer;
using gscref::PlainRef;
using gscref::VBaseRef;
using primX::Text;

// GenericSimCall (opcode 0x01) cases, group G: the resource-key cases (31, 32, 61, 29), the cases that read a GUID from a string
// table and hand it to an interface (46, 53), the gate-and-person cases (6, 50) and the store command case (39).

namespace {
constexpr uint32_t kDefaultResult = 1;
constexpr uint32_t kPropertyKeyType = 0xac598eac; // the first key word of the property-set resources cases 29, 32, 61 look up
constexpr uint32_t kStringTableType = 0x53545223; // 'STR#'
constexpr uint32_t kCresType = 0xe519c933;        // the type word the model names of case 31 get
constexpr uint32_t kRecordMissing = 0x7a;         // error codes the cases raise
constexpr uint32_t kNoPerson = 0x37;
constexpr uint32_t kNoEntry = 0x9a;
constexpr uint32_t kNoInterface = 0x1c;

// cITSObjectFileRef slot 11: the resource group of the object's package file (cases 46 and 53).
struct FileRefGroupView : padslots::PadAfter<cIGZUnknown, 8> {
    virtual uint32_t GetGroup() = 0; // slot 11
};

// nTSSG::cIPerson (iid 0x1a34f3f4, src/sg/cIPerson.h): WearOverrideHair 0x28ee10 (case 46) and ToggleFaceOverlay
// 0x28e720 (case 53).
struct PersonModelViewThrough0 {
    virtual void WearOverrideHair(const uint8_t *guid) = 0; // slot 0
};
struct PersonModelView : padslots::PadAfter<PersonModelViewThrough0, 2> {
    virtual void ToggleFaceOverlay(const uint8_t *guid, uint32_t flag) = 0; // slot 3
};

// cTSBinCatalog (0xb38e50, src/cas/cTSBinCatalog.h): IsPendingDone 0xb8d530 and QueuePending 0xb88860 (case 29).
struct BinCatalogView : padslots::PadAfter<cIGZUnknown, 41> {
    virtual uint8_t IsPendingDone(uint32_t guid) = 0;                              // slot 44
    virtual void QueuePending(uint32_t guid, void *resource, uint32_t flag) = 0;  // slot 45
};

// cITSObjectSelector slot 18: the object's behaviour (case 31).
struct SelectorBehaviorView : padslots::PadAfter<cIGZUnknown, 15> {
    virtual ifaces::cTSBehavior *GetBehavior() = 0; // slot 18
};

// cEdithObjectModule slot 40 (0x42b700): makes the person the selected one (case 6).
struct ObjectModuleSelectionView : padslots::PadAfter<cIGZUnknown, 37> {
    virtual void SetSelectedPerson(void *object) = 0; // slot 40
};

// cITSObjectSelector slot 28: the Sim's definition GUID (case 50).
struct SelectorGuidView : padslots::PadAfter<cIGZUnknown, 25> {
    virtual void *GetGUID() = 0; // slot 28
};

// cITSNeighborhoodGroupData / cITSLotInfoProvider at cITSGlobals +0x34 (slot 7) finds a cITSLotInfo by lot number
// (slot 18), whose slot 8 is the lot's file name (case 50).
struct LotListView : padslots::PadAfter<cIGZUnknown, 15> {
    virtual void *FindLot(int32_t lotHandle) = 0; // slot 18
};

// cITSLotInfo slot 8. It really takes no argument: the one declared here is the second argument of the enclosing
// BindFile call.
struct LotInfoFileView : padslots::PadAfter<cIGZUnknown, 5> {
    virtual uint32_t GetFileName(uint32_t zero) = 0; // slot 8
};

// cITSSimulator, class 'SIMI' (0x53494d49, iid 0x7a3e555d) slot 29 (0x480b20), read back from a saved lot in case 50.
struct SimulatorFamilyFundsView : padslots::PadAfter<cIGZUnknown, 26> {
    virtual int32_t GetFamilyFunds() = 0; // slot 29
};

// cITSObjectFileRef slot 6 (0x1f3d40): opens a package file by path; 0 when that worked.
struct FileRefBindView : padslots::PadAfter<cIGZUnknown, 3> {
    virtual uint32_t BindFile(uint32_t value) = 0; // slot 6
};

// cITSPersistSystem slot 73 (0x1e3030): reads a resource from one segment.
struct PersistReadView : padslots::PadAfter<cIGZUnknown, 70> {
    virtual uint32_t ReadResourceFromSegment(void *first, void *second, uint32_t one, uint32_t zero) = 0; // slot 73
};

// cITSSimulator (the object's +0x2c8) slots 29 (0x480b20) and 30 (0x4822d0): the active family's funds.
struct SimulatorFundsView : padslots::PadAfter<cIGZUnknown, 26> {
    virtual int32_t GetFamilyFunds() = 0;             // slot 29
    virtual void SetActiveFamilyFunds(int32_t value) = 0;   // slot 30
};

// cITSWantSimulator (src/ts/cTSWantSimulator.h) as case 39 uses it.
struct WantSimulatorViewThrough37 : padslots::PadAfter<cIGZUnknown, 33> {
    virtual void RecheckWants(uint32_t word) = 0;                                   // slot 36
    virtual void RollLifetimeWant(uint32_t word, uint32_t first, uint32_t second) = 0;  // slot 37
};
struct WantSimulatorViewThrough40 : padslots::PadAfter<WantSimulatorViewThrough37, 1> {
    virtual void SetNeighborAspirationScore(void *person, int32_t value, uint32_t flag) = 0; // slot 39
    virtual void SetAspirationScore(void *iface, int32_t value, uint32_t flag) = 0;  // slot 40
};
struct WantSimulatorViewThrough48 : padslots::PadAfter<WantSimulatorViewThrough40, 6> {
    virtual void SetMemoryIds(uint32_t word, int32_t seconds) = 0; // slot 47
    virtual void AddMemoryIds(uint32_t word, int32_t seconds) = 0; // slot 48
};
struct WantSimulatorView : padslots::PadAfter<WantSimulatorViewThrough48, 7> {
    virtual void TogglePaused() = 0;   // slot 56
    virtual uint8_t IsPaused() = 0; // slot 57
};

} // namespace

// ---- shared text loading of cases 46 and 53 -----------------------------------------------------------------------------

// Fills `text` from the string tables: the group of the object's type (object slot 90, then its slot 11), else the group of the
// object's slot 61 / slot 69 chain, else (unless argument 3 is 0 and there is an object) the default group. Returns false when the
// case must end with result 0 (no type, no text anywhere).
bool GenericSimCall::LoadObjectText(Text &text, uint32_t table, uint32_t entry, void *object)
{
    if (object) {
        auto *const obj = As<ifaces::cTSObject>(object);
        void *const type = obj->GetSourceFileRef();
        if (!type) return false;
        const uint32_t group = As<FileRefGroupView>(type)->GetGroup();
        {
            gscref::Loader loaded(table, entry, group);
            gscref::AssignText(text.mText, loaded.text());
        }
        if (text.mText.mString.empty()) {
            void *const chain = obj->GetObjectInfo();
            const uint32_t otherGroup = As<ifaces::cITSObjectSelector>(chain)->GetSecondGroup();
            if (otherGroup != 0) {
                gscref::Loader loaded(table, entry, otherGroup);
                gscref::AssignText(text.mText, loaded.text());
            }
        }
    }
    if (text.mText.mString.empty()) {
        if (Arg(3) == 0 && object) return false;
        gscref::Loader loaded(table, entry, gscref::kDefaultTextGroup);
        gscref::AssignText(text.mText, loaded.text());
    }
    return !text.mText.mString.empty();
}

// Case 46: loads a GUID text from the string table (table argument 0, entry argument 1 + 1; the object is the stack object)
// and has the object's person model wear the override hair of that GUID. Result 1, 0 when there is no text or no model.
uint32_t GenericSimCall::Case46()
{
    const uint16_t table = static_cast<uint16_t>(Arg(0));
    const uint16_t entry = static_cast<uint16_t>(Arg(1) + 1);
    Text text;
    void *const object = ObjectTable()->FindObject(gscview::Frame(mFrame)->GetStackObjectId());
    if (!LoadObjectText(text, table, entry, object)) return 0;
    uint8_t guid[16] = {};
    gscorig::ParseGuid(guid, text.c_str());
    VBaseRef component;
    As<ifaces::cTSObject>(mSelf)->FindModelInterface(gscref::kComponentIidA, gscref::kComponentIidB, component.Reset());
    if (!component.Get()) return 0;
    VBaseRef sink;
    (void)sink.QueryFrom(component.Get(), gscref::kVirtualBaseIid);
    if (!sink.Get()) Throw(kNoInterface);
    As<PersonModelView>(sink.Get())->WearOverrideHair(guid);
    return 1;
}

// Case 53: like 46, but the text object is the one argument 4 names, and the GUID is that of a face overlay the stack
// object's person model puts on (argument 2 equal to 1) or takes off.
uint32_t GenericSimCall::Case53()
{
    const uint16_t table = static_cast<uint16_t>(Arg(0));
    const uint16_t entry = static_cast<uint16_t>(Arg(1) + 1);
    const int16_t objectId = Arg(4);
    Text text;
    void *const object = ObjectTable()->FindObject(objectId);
    if (!LoadObjectText(text, table, entry, object)) return 0;
    uint8_t guid[16] = {};
    gscorig::ParseGuid(guid, text.c_str());
    void *const target = ObjectTable()->FindObject(gscview::Frame(mFrame)->GetStackObjectId());
    if (!target) return 0;
    VBaseRef component;
    As<ifaces::cTSObject>(target)->FindModelInterface(gscref::kComponentIidA, gscref::kComponentIidB, component.Reset());
    if (!component.Get()) return 0;
    VBaseRef sink;
    (void)sink.QueryFrom(component.Get(), gscref::kVirtualBaseIid);
    if (!sink.Get()) Throw(kNoInterface);
    const uint32_t flag = (Arg(2) == 1) ? 1u : 0u;
    As<PersonModelView>(sink.Get())->ToggleFaceOverlay(guid, flag);
    return 1;
}

// ---- cases 29 and 31 -------------------------------------------------------------------------------------------------------

// Case 29: repeated on every visit (the frame's resume state keeps argument 1 + 100 between visits): the neighbor in
// argument 0 (none ends the case) has a definition with a source file; unless the bin catalog (0xb38e50) is done with its
// GUID, the property resource {0xac598eac, <the file's group>, 1, 0} is looked up, and when it exists the catalog gets the
// GUID together with it (slot 45). Result 2 (visit again) while argument 1 counts down to 0, then 1.
uint32_t GenericSimCall::Case29()
{
    uint32_t result = kDefaultResult;
    if (ContextView()->GetGate()->GetBusyCount() >= 4) return result;
    const int16_t personId = Arg(0);
    int16_t repeats = Arg(1);
    if (gscview::Frame(mFrame)->GetResumeState() == 0) {
        gscview::Frame(mFrame)->SetResumeState(static_cast<int32_t>(repeats) + 100);
    } else {
        repeats = static_cast<int16_t>(gscview::Frame(mFrame)->GetResumeState() - 100);
    }
    void *const person = ContextView()->GetPeopleTable()->FindPerson(personId, 1);
    if (!person) return result;
    void *const object = As<ifaces::cITSNeighbor>(person)->GetPersonData();
    if (!object) return result;
    // Original checks GetSourceFileRef() != nullptr before reading tagService, then fetches graph again below.
    if (As<gscview::ObjectSelectorView>(object)->GetSourceFileRef() == nullptr) return result;
    void *const tagService = gscview::BinCatalog();
    auto *const tagSvc = As<BinCatalogView>(tagService);
    auto *const selector = As<ifaces::cITSObjectSelector>(object);
    if (tagSvc->IsPendingDone(selector->GetGUID()) != 0) return 1;
    void *const keyService = gscref::KeyService();
    PlainRef found;
    void *const graph = As<gscview::ObjectSelectorView>(object)->GetSourceFileRef();
    const Key16 key{{kPropertyKeyType, As<cITSObjectFileRef>(graph)->GetGroup(), 1u, 0u}};
    if (As<ifaces::cITSPersistSystem>(keyService)->GetResource(&key, gscref::kKeyLookupType, found.Reset(), 0, 0) != 0) {
        tagSvc->QueuePending(selector->GetGUID(), found.Get(), 1u);
        if (repeats < 0) {
            result = 2;
        } else if (repeats != 0) {
            result = 2;
            --repeats;
            gscview::Frame(mFrame)->SetResumeState(static_cast<int32_t>(repeats) + 100);
        } else {
            result = 1;
        }
    }
    return result;
}

// Case 31: preloads the models listed in an object's STR# table 0x85: the record for (argument 0 | argument 1 << 16) in the
// fourth prologue table gives, through its slot 18 / slot 11, the group; the STR# {0x53545223, group, 0x85, 0} comes from the
// persist system (an empty table made by the director when it is not found) and every non-empty name in it, with "_cres" added
// when missing, becomes a key (type 0xe519c933) queued for loading with a 60 second hold. Result 1.
uint32_t GenericSimCall::Case31()
{
    if (ContextView()->GetGate()->GetBusyCount() >= 4) return kDefaultResult;
    const int16_t low = Arg(0); // (separate statements: the order of C++ call arguments is unspecified; the original reads 0 then 1)
    const int16_t high = Arg(1);
    const uint32_t packed = gscref::PackWords(low, high);
    void *const record = ObjectDefTable()->FindRecord(packed);
    if (!record) return kDefaultResult;
    const Key16 key{{kStringTableType, As<SelectorBehaviorView>(record)->GetBehavior()->GetPrivateGroup(), 0x85u, 0u}};
    void *const service = gscref::KeyService();
    PlainRef table;
    const bool found = As<ifaces::cITSPersistSystem>(service)->GetResource(&key, 0xfb4cb0deu, table.Reset(), 0, 0) != 0;
    if (!found) {
        // No such table: the director makes an empty one (class 0xdb4cb0f9, interface 0xfb4cb0de).
        As<ifaces::cIGZCOM>(GZCOM())->GetClassObject(0xdb4cb0f9u, 0xfb4cb0deu, table.Reset());
    }
    // Valid game states always have class 0xdb4cb0f9 (cTSStringSet) registered.
    auto *const stringSet = As<ifaces::cITSStringSet>(table.Get());
    const int32_t count = static_cast<int32_t>(stringSet->GetStringCount(0u));
    Text name;
    static const char kSuffix[] = "_cres";
    for (int32_t i = 0; i < count; ++i) {
        void *const entryText = stringSet->GetString(static_cast<uint32_t>(i), 0);
        name.mText = *static_cast<const cIGZString *>(entryText);
        if (name.mText.mString.empty()) continue;
        const std::string &s = name.mText.mString;
        const bool endsWithSuffix = s.size() >= sizeof(kSuffix) - 1 && s.compare(s.size() - (sizeof(kSuffix) - 1), sizeof(kSuffix) - 1, kSuffix) == 0;
        if (!endsWithSuffix) name.mText.mString.append(kSuffix);
        StringKeyParser::Result parsed{};
        StringKeyParser::ParseKey(&parsed, name.c_str(), kCresType, nullptr);
        const Key16 parsedKey{{parsed.value, parsed.id, parsed.hash24, parsed.crc32}};
        As<ifaces::cITSPersistSystem>(gscref::KeyService())->QueueResourceLoad(&parsedKey, 0, 60000, 0, 1);
    }
    return kDefaultResult;
}

// ---- case 32 ---------------------------------------------------------------------------------------------------------------

// Case 32 (counts, written to argument 1): argument 3 selects what is counted. 0: the family for the gate's word 9 (none throws
// 0x9a) answers slot 15 with two masks (argument 1 bands, argument 2 as in case 76) and the category bit of argument 0.
// -1: how many of the property keys the persist system lists (for the current lot's group) are family keys. Otherwise: for the
// object that argument 3 names, whether the property resource of its graph says "range 8" or both "range 4" and "range 0x10".
uint32_t GenericSimCall::Case32()
{
    const int32_t category = Arg(0);
    const int32_t bands = Arg(1);
    const int32_t polarity = Arg(2);
    const int32_t which = Arg(3);
    uint32_t result = 0;
    (void)gscview::CASSystem(); // 0x259c20: only fills its cache
    ifaces::GscGate *const gate = ContextView()->GetGate();
    ifaces::GscEntryTable *const entries = ContextView()->GetEntryTable();
    void *const service = gscref::KeyService();
    const uint32_t categoryBit = gscref::CategoryBit(static_cast<uint32_t>(category));
    int32_t bandMask = -1;
    int32_t polarityMask = -1;
    if (which == 0) {
        const int16_t entryId = gate->GetWord(9);
        void *const entry = entries->FindEntry(entryId);
        if (!entry) Throw(kNoEntry);
        if (bands > 0x32) bandMask = 0x10;
        else if (bands > 0x12) bandMask = 8;
        else if (bands > 0xf) bandMask = 4;
        else if (bands > 2) bandMask = 2;
        else if (bands > 1) bandMask = 1;
        else if (bands > 0) bandMask = 0x20;
        else if (bands == -1) bandMask = 0x40;
        if (polarity == 1) polarityMask = 1;
        else if (polarity == 0) polarityMask = 2;
        result = As<gscview::FamilyView>(entry)->CountOutfitCombinations(bandMask, polarityMask, categoryBit, 0u);
    } else if (which == -1) {
        std::vector<Key16> keys;
        uint32_t cachedGroup = 0;
        if (void *const gameStateController = GetGameStateController()) {
            cachedGroup = As<gscview::GameStateControllerView>(gameStateController)->GetCurrentLotGroupId();
        }
        As<ifaces::cITSPersistSystem>(service)->ListKeys(&keys, cachedGroup, kPropertyKeyType);
        for (const Key16 &k : keys) {
            if (gscref::IsFamilyKey(&k)) ++result;
        }
    } else {
        void *const object = ObjectTable()->FindObject(which);
        if (object && As<ifaces::cTSObject>(object)->GetObjectInfo() != nullptr) {
            // Original calls GetObjectInfo() twice: once for the null check, once to read the graph.
            void *const chain = As<ifaces::cTSObject>(object)->GetObjectInfo();
            void *const graph = As<gscview::ObjectSelectorView>(chain)->GetSourceFileRef();
            const Key16 key{{kPropertyKeyType, As<cITSObjectFileRef>(graph)->GetGroup(), 1u, 0u}};
            PlainRef resource;
            if (As<ifaces::cITSPersistSystem>(service)->GetResource(&key, gscref::kKeyLookupType, resource.Reset(), 0, 0) != 0) {
                auto *const prop = As<gscview::SimOutfitDataView>(resource.Get());
                bool range4 = false, range16 = false, range8 = false;
                const uint32_t *span = prop->FindPartKeys(4u, categoryBit);
                if (span && span[0] != span[1]) range4 = prop->ArePartsAvailable(span) != 0;
                span = prop->FindPartKeys(0x10u, categoryBit);
                if (span && span[0] != span[1]) range16 = prop->ArePartsAvailable(span) != 0;
                span = prop->FindPartKeys(8u, categoryBit);
                if (span && span[0] != span[1]) range8 = prop->ArePartsAvailable(span) != 0;
                if (range8 || (range4 && range16)) result = 1;
            }
        }
    }
    SetArg(1, static_cast<uint16_t>(result));
    return kDefaultResult;
}

// ---- case 6 ----------------------------------------------------------------------------------------------------------------

// Case 6 (result 0 unless it gets past the entry checks): the person for the frame's stack id (none throws 0x37) has a nonzero
// word 0x3d naming an entry of the entry table that does not refuse the person (slot 18). The object the gate's word 3 names then
// answers the attribute interface; when its word 0x1f is the stack id, the first element of the object's vf63 / slot 45 list whose
// word 0x3d is that entry and whose slot 31 says yes is handed to the object table (slot 40), else the interface object itself.
uint32_t GenericSimCall::Case06()
{
    const int32_t stackId = gscview::Frame(mFrame)->GetStackObjectId();
    void *const person = PeopleTable()->FindPerson(stackId, 1);
    if (!person) Throw(kNoPerson);
    const int32_t entryId = As<ifaces::TokenPerson>(person)->GetProperty(0x3du);
    if (entryId == 0) return 0;
    void *const entry = EntryTable()->FindEntry(entryId);
    if (!entry) return 0;
    if (As<gscview::FamilyManagerView>(EntryTable())->RemoveNeighborFromFamily(person, entry) != 0) return 0;
    ifaces::GscGate *const gate = ContextView()->GetGate();
    const int32_t targetId = gate->GetWord(3);
    void *const target = ObjectTable()->FindObject(targetId);
    if (target) {
        PlainRef iface;
        if (As<ifaces::cTSObject>(target)->QueryInterface(gscref::kAttributeIid, iface.Reset()) != 0) {
            const int32_t word = static_cast<int16_t>(As<ifaces::cITSPerson>(iface.Get())->GetPersonData(0x1fu, 1u));
            auto *const tableSelect = As<ObjectModuleSelectionView>(ObjectTable());
            if (stackId == word) {
                PlainRef chosen;
                void *const holder = As<ifaces::cTSObject>(mSelf)->GetObjectModule();
                gscview::ObjectPointerRange *const list = As<gscview::ObjectModulePersonsView>(holder)->GetPersons();
                for (void **it = list->first; it != list->last; ++it) {
                    auto *const element = As<ifaces::cITSPerson>(*it);
                    if (static_cast<int16_t>(element->GetPersonData(0x3du, 1u)) == entryId && element->IsAutonomyEnabled() != 0) {
                        chosen.Assign(*it);
                        break;
                    }
                }
                tableSelect->SetSelectedPerson(chosen.Get());
            } else {
                tableSelect->SetSelectedPerson(iface.Get());
            }
        }
    }
    return 1;
}

// ---- case 61 ---------------------------------------------------------------------------------------------------------------

// Case 61 (the community name is in the game's own message: kAddExternalOutfitToFamilyClothingBin): the entry of the person for
// argument 2 (throws 0x37 / 0x9a as in 82), the record of argument 0 | argument 1 << 16 and the person's own record (slot 15)
// both exist (else 0x7a); the property resource of the person's graph is looked up, then every key the persist system lists for
// the first record's graph group (type 0xac598eac) is looked up too; a resource whose slot-23 mask intersects the first one's (or
// that has none) is given to the entry (slot 11) and the result becomes 1. No such resource: logs a message and throws 0xa1.
uint32_t GenericSimCall::Case61()
{
    uint32_t result = 0;
    const int16_t low = Arg(0);
    const int16_t high = Arg(1);
    const uint32_t packed = gscref::PackWords(low, high);
    const int16_t personId = Arg(2);
    void *const person = PeopleTable()->FindPerson(personId, 1);
    if (!person) Throw(kNoPerson);
    void *entry = nullptr;
    const int32_t entryId = As<ifaces::TokenPerson>(person)->GetProperty(0x3du);
    if (static_cast<uint32_t>(entryId) >= 1 && static_cast<uint32_t>(entryId) <= 0x7cff) entry = EntryTable()->FindEntry(entryId);
    if (!entry) Throw(kNoEntry);
    ifaces::GscObjectDefTable *const records = ObjectDefTable();
    void *const recordA = records->FindRecord(packed);
    void *const recordB = records->FindRecord(As<ifaces::cITSNeighbor>(person)->GetPersonDataId());
    if (!recordA || !recordB) Throw(kRecordMissing);
    void *const service = gscref::KeyService();
    PlainRef current;
    void *const graphB = As<gscview::ObjectSelectorView>(recordB)->GetSourceFileRef();
    const Key16 ownKey{{kPropertyKeyType, As<gscview::FileRefGroupView>(graphB)->GetGroup(), 1u, 0u}};
    PlainRef own;
    auto *const persist = As<ifaces::cITSPersistSystem>(service);
    (void)persist->GetResource(&ownKey, gscref::kKeyLookupType, own.Reset(), 0, 0);
    if (own.Get()) {
        std::vector<Key16> keys;
        void *const graphA = As<gscview::ObjectSelectorView>(recordA)->GetSourceFileRef();
        persist->ListKeys(&keys, As<gscview::FileRefGroupView>(graphA)->GetGroup(), kPropertyKeyType);
        for (const Key16 &k : keys) {
            if (k.w[0] != kPropertyKeyType) continue;
            if (persist->GetResource(&k, gscref::kKeyLookupType, current.Reset(), 0, 0) == 0) continue;
            auto *const curProp = As<gscview::SimOutfitDataView>(current.Get());
            if (curProp->GetGenders() != 0) {
                const uint32_t ownMask = As<gscview::SimOutfitDataView>(own.Get())->GetGenders();
                const uint32_t mask = curProp->GetGenders();
                if ((mask & ownMask) == 0) {
                    current.Assign(nullptr);
                    continue;
                }
            }
            As<gscview::FamilyView>(entry)->InsertObjectIntoGroup1(current.Get());
            result = 1;
        }
        if (result != 1) {
            // The owner's log object (this+0x48) gets the text, then the case throws.
            As<gscview::SimSystemView>(SimSystem())->SetStringD4Text(
                "No valid outfits found for sim's age/gender in GSC kAddExternalOutfitToFamilyClothingBin.\n");
            Throw(0xa1);
        }
    }
    return result;
}

// ---- case 50 ---------------------------------------------------------------------------------------------------------------

// Case 50 (always 1): the person for argument 1 (none throws 0x37) has an object (person slot 10) with a tag (its slot 28); the
// first entry of the entry table's id list whose slot 29 accepts the tag gives two numbers (slot 60, slot 42). The context's
// slot 7 list turns the second into a thing (slot 18); two interfaces are made by the director ('SIMI' ... and 0xb54e37d ...);
// when the second one accepts the thing's slot 8 (slot 6 answers 0) and the persist system's slot 73 refuses to block, the
// first interface's slot 29 value (or the entry's first number when argument 5 is nonzero), scaled by argument 2 / 100 and
// rounded, is added to this+0x2c8's value when argument 0 is nonzero and written to arguments 3 and 4 as quotient and remainder
// by 10000.
uint32_t GenericSimCall::Case50()
{
    void *const person = PeopleTable()->FindPerson(Arg(1), 1);
    if (!person) Throw(kNoPerson);
    void *const tag = As<SelectorGuidView>(As<ifaces::cITSNeighbor>(person)->GetPersonData())->GetGUID();
    ifaces::GscEntryTable *const entries = ContextView()->GetEntryTable();
    std::vector<int16_t> ids;
    As<gscview::FamilyManagerView>(entries)->GetFamilyIds(&ids);
    int32_t amount = 0;
    int32_t numberTwo = 0;
    for (int16_t id : ids) {
        void *const entry = entries->FindEntry(id);
        if (entry && As<gscview::FamilyView>(entry)->HasMemberId(tag) != 0) {
            amount = As<ifaces::TokenFamilyEntry>(entry)->GetFunds();
            numberTwo = static_cast<int32_t>(As<ifaces::TokenFamilyEntry>(entry)->GetLotHandle());
            break;
        }
    }
    void *const list = ContextView()->GetItemList();
    void *const thing = As<LotListView>(list)->FindLot(numberTwo);
    if (thing) {
        PlainRef first;
        As<ifaces::cIGZCOM>(GZCOM())->GetClassObject(0x53494d49u, 0x7a3e555du, first.Reset());
        PlainRef second;
        As<ifaces::cIGZCOM>(GZCOM())->GetClassObject(0xb54e37du, 0xeb54e473u, second.Reset());
        if (As<FileRefBindView>(second.Get())->BindFile(As<LotInfoFileView>(thing)->GetFileName(0u)) == 0) {
            if (As<PersistReadView>(gscref::KeyService())->ReadResourceFromSegment(first.Get(), second.Get(), 1u, 0u) == 0) {
                float base = static_cast<float>(As<SimulatorFamilyFundsView>(first.Get())->GetFamilyFunds());
                if (Arg(5) != 0) base = static_cast<float>(amount);
                const int32_t scale = Arg(2);
                if (scale != 0) {
                    const float scaled = (base / 100.0f) * static_cast<float>(scale);
                    const int32_t rounded = gscmath::RoundViaMagic(scaled);
                    if (Arg(0) != 0) {
                        auto *const owner = As<SimulatorFundsView>(Simulator());
                        owner->SetActiveFamilyFunds(owner->GetFamilyFunds() + rounded);
                    }
                    SetArg(3, static_cast<uint32_t>(rounded / 10000));
                    SetArg(4, static_cast<uint32_t>(rounded % 10000));
                }
            }
        }
    }
    return 1;
}

// ---- case 39 ---------------------------------------------------------------------------------------------------------------

// Case 39: a command for the context's store (context slot 4). Argument 0 picks the command (0..7, and 10..17 which are the
// same commands on a different target; 8 posts a message unless the store's slot 57 says it is already done; 9 and everything
// else do nothing). With a selector below 10 the target ids come from this object's own attribute interface (its slot 57 is the
// person id, argument 1 the value); from 10 on argument 1 is the person id and argument 2 the value, and the interface object
// is the one the person's slot 15 value names. The commands call the store's slots 35 / 45 / 39+40 / 36 / 47 / 48 / 37.
uint32_t GenericSimCall::Case39()
{
    const int32_t selector = Arg(0);
    const int16_t argument1 = Arg(1);
    const int16_t argument2 = Arg(2);
    PlainRef iface;
    PlainRef person;
    uint16_t word = 0;
    int32_t value = 0;
    if (selector < 10) {
        As<ifaces::cTSObject>(mSelf)->QueryInterface(gscref::kAttributeIid, iface.Reset());
        if (!iface.Get()) Throw(kNoInterface);
        word = As<ifaces::cITSPerson>(iface.Get())->GetSimRow();
        // Fresh fetch via ContextView()->GetPeopleTable() matching the original.
        person.Assign(ContextView()->GetPeopleTable()->FindPerson(static_cast<int16_t>(word), 1));
        value = argument1;
    } else {
        word = static_cast<uint16_t>(argument1);
        person.Assign(ContextView()->GetPeopleTable()->FindPerson(static_cast<int16_t>(word), 1));
        if (!person.Get()) Throw(kNoPerson);
        ifaces::GscObjectTable *const objects = ContextView()->GetObjectTable();
        iface.Assign(objects->FindObjectByHandle(As<ifaces::cITSNeighbor>(person.Get())->GetPersonDataId()));
        value = argument2;
    }
    void *const store = ContextView()->GetStore();
    if (static_cast<uint32_t>(selector) > 0x11) return kDefaultResult;
    // The jump table maps 0..7 and 10..17 to the same eight commands, 8 to the message and 9 to nothing.
    const int32_t command = selector >= 10 ? selector - 10 : selector;
    auto *const wantStore = As<ifaces::cITSWantSimulator>(store);
    auto *const wantExtra = As<WantSimulatorView>(store);
    switch (command) {
    case 0: {
        int32_t level = 0;
        if (value >= 0 && value <= 3) level = value;
        wantStore->QueueSimUpdate(static_cast<int16_t>(word), level);
        break;
    }
    case 1:
        wantStore->ResetMemories(static_cast<int16_t>(word));
        break;
    case 2:
        if (iface.Get()) wantExtra->SetAspirationScore(iface.Get(), value, 1u);
        if (person.Get()) wantExtra->SetNeighborAspirationScore(person.Get(), value, 1u);
        break;
    case 3:
        if (iface.Get()) wantExtra->SetAspirationScore(iface.Get(), value * 10, 0u);
        if (person.Get()) wantExtra->SetNeighborAspirationScore(person.Get(), value * 10, 0u);
        break;
    case 4:
        wantExtra->RecheckWants(static_cast<uint32_t>(word));
        break;
    case 5:
        if (value > 0) wantExtra->SetMemoryIds(static_cast<uint32_t>(word), value * 0xe10);
        break;
    case 6:
        wantExtra->AddMemoryIds(static_cast<uint32_t>(word), value * 0xe10);
        break;
    case 7: {
        uint32_t first = 1;
        uint32_t second = 1;
        if (value == 1) {
            second = 0;
        } else if (value == 2) {
            first = 0;
            second = 0;
        }
        wantExtra->RollLifetimeWant(static_cast<uint32_t>(word), first, second);
        break;
    }
    case 8:
        if (wantExtra->IsPaused() == 0) {
            wantExtra->TogglePaused();
            MessageRef msg;
            msg.SetId(0x71465adcu);
            As<ifaces::cIGZMessageServer2>(MessageServer())->MessagePost(msg.mMessage, false);
        }
        break;
    default:
        break;
    }
    return kDefaultResult;
}
