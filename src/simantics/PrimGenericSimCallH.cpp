#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscContext.h"
#include "ifaces/GscEntryTable.h"
#include "ifaces/GscFrame.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/GscPeopleTable.h"
#include "ifaces/SimDNA.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMemory.h"
#include "rz/cRZRandom.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallMessage.h"
#include "simantics/PrimGenericSimCallMisc.h"
#include "simantics/PrimGenericSimCallOriginalsB.h"
#include "simantics/PrimGenericSimCallRefs.h"
#include "simantics/PrimXCommon.h"
#include "ts/cTSObjectFileRef.h"

#include <vector>

using gscmisc::HandlePair;
using gscmisc::RefRow;
using gscmsg::MessageRef;
using gscmsg::MessageServer;
using gscref::PlainRef;
using gscref::VBaseRef;
using primX::Text;

// GenericSimCall (opcode 0x01) cases, group H: the outfit cases (59 plastic surgery failure, 60 the outfit GUID, 4), which share
// the "property set of the owner's graph" lookup, and the appearance notification they end with.

namespace {
constexpr uint32_t kDefaultResult = 1;
constexpr uint32_t kPropertyKeyType = 0xac598eac;
constexpr uint32_t kNoPerson = 0x37;

// 0x504cb0: the GUID is the all-zero GUID.
inline bool IsNullGuid(const uint8_t *guid)
{
    return gscmisc::GuidEquals(guid, gscorig::NullGuid());
}

// cITSObjectDefinition slot 3; field 0xcb is the original GUID (IsMarkedObject, 0x54b290).
struct DefinitionFieldView : padslots::PadAfter<cIGZUnknown, 0> {
    virtual int32_t GetField(uint32_t index) = 0; // slot 3
};

// cTSCASBodyPartSystem (0xb38ea0, src/cas/cTSCASBodyPartSystemIface.h) in cases 59 and 60.
struct CASBodyPartSystemViewThrough3 : padslots::PadAfter<cIGZUnknown, 0> {
    virtual void ClearData(uint32_t flag) = 0; // slot 3
};
struct CASBodyPartSystemViewThrough5 : padslots::PadAfter<CASBodyPartSystemViewThrough3, 1> {
    virtual void ImportPartData(void *match, const char *name) = 0; // slot 5
};
struct CASBodyPartSystemViewThrough12 : padslots::PadAfter<CASBodyPartSystemViewThrough5, 6> {
    virtual void SaveSnapshot(void *tag) = 0; // slot 12
};
struct CASBodyPartSystemView : padslots::PadAfter<CASBodyPartSystemViewThrough12, 35> {
    virtual void AddMorph(const char *name, float weight, uint32_t flag) = 0; // slot 48
};

// nTSSG::cIPerson slot 8 (0x28b160): (outfit index, use the special outfit, its id, parts, reset).
struct PersonModelOutfitView : padslots::PadAfter<cIGZUnknown, 5> {
    virtual void ChangeOutfit(int32_t word8, uint32_t hasPack, uint32_t packed, int32_t mode, uint32_t one) = 0; // slot 8
};

// cITSObjectSelector (the object's +0x240) slot 65 (0x4d9860): the definition is a person's. Cases 59 and 60 do
// nothing for anything else.
struct SelectorPersonView : padslots::PadAfter<cIGZUnknown, 62> {
    virtual uint8_t IsPersonObject() = 0; // slot 65
};

// cITSSimFragment slot 21 (src/cas/cTSSimFragment.h): the key of the resource the fragment stands for.
struct SimFragmentView : padslots::PadAfter<cIGZUnknown, 18> {
    virtual const Key16 *GetObjectKey() = 0; // slot 21
};

// cITSGeneticsManager slot 4 (0x4f9f60): a neighbour's DNA (case 60).
struct GeneticsManagerView : padslots::PadAfter<cIGZUnknown, 1> {
    virtual uint8_t GetDNA(uint32_t selector, void **out) = 0; // slot 4
};

// A gene is a cRZString (case 60 parses it as the hair colour's GUID).
struct GeneTextViewThrough5 : padslots::PadAfter<cIGZUnknown, 2> {
    virtual const char *ToChar() = 0; // slot 5
};
struct GeneTextView : padslots::PadAfter<GeneTextViewThrough5, 1> {
    virtual uint32_t Strlen() = 0; // slot 7
};

// cTSSimDNA slot 6 (0x4f9280).
struct SimDnaPairView : padslots::PadAfter<cIGZUnknown, 3> {
    virtual HandlePair *GetGene(HandlePair *out, uint32_t kind) = 0; // slot 6
};

// cITSFamily slots 37, 38 (0x4a0dd0) and 58, which stores case 4's last argument in the family's word +0x0c (removing
// University turns 2 there into 1 for homeless families: cTSLoadNeighborhoodController).
struct FamilyRecordViewThrough38 : padslots::PadAfter<cIGZUnknown, 34> {
    virtual void *GetName() = 0;             // slot 37
    virtual void SetName(void *name) = 0;     // slot 38
};
struct FamilyRecordView : padslots::PadAfter<FamilyRecordViewThrough38, 19> {
    virtual void SetField0C(int32_t extra) = 0; // slot 58
};

// cITSObjectSelector slot 51: a text of the Sim's catalog resource, used as the new family's name (case 4).
struct SelectorCatalogTextView : padslots::PadAfter<cIGZUnknown, 48> {
    virtual uint8_t CopyCatalogDescription(cRZString *out) = 0; // slot 51
};

// The family's name is a cRZString; slot 7 is its length.
struct FamilyNameView : padslots::PadAfter<cIGZUnknown, 4> {
    virtual uint32_t Strlen() = 0; // slot 7
};

// cITSNeighborhood slot 57 (0x475000): a lot by number. Case 4 asks for the old family's home lot and sends its
// base name with message 0xec1aac03.
struct NeighborhoodLotView : padslots::PadAfter<cIGZUnknown, 54> {
    virtual void *GetLot(uint32_t id) = 0; // slot 57
};

// cITSLotInfo slot 19 (0x4c9f50): the lot's base name.
struct LotInfoNameView : padslots::PadAfter<cIGZUnknown, 16> {
    virtual const cIGZString *GetBaseName() = 0; // slot 19
};

} // namespace

// 0x54b290 (__cdecl, one argument, result in al): the object's owner's kind answers 0xd07b9ce9 to slot 3 (0xcb) and option bit 3 is set.
bool GenericSimCall::IsMarkedObject(void *object)
{
    if (!object) return false;
    ifaces::cTSObject *const owner = As<ifaces::cITSPerson>(object)->GetSimObject();
    auto *const kind = As<DefinitionFieldView>(owner->GetAttributeTable());
    if (static_cast<uint32_t>(kind->GetField(0xcbu)) != 0xd07b9ce9u) return false;
    return ((appinit::GetOptionMask() >> 3) & 1u) != 0;
}

// The end of cases 59 and 60: tells the tag service (slot 3, flag 0x1f), then asks the sim's owner object (interface slot 8) for the
// component holder (0xfa1c39f7 / 0x1a34f3f4) and hands it the sim's three numbers (word 8, the packed words 0x77 / 0x78 and whether
// that pack is nonzero) together with the mode and 1 (its slot 8).
void GenericSimCall::NotifyAppearanceChange(void *iface, int32_t mode)
{
    As<CASBodyPartSystemView>(gscview::CASBodyPartSystem())->ClearData(0x1fu);
    auto *const person = As<ifaces::cITSPerson>(iface);
    VBaseRef component;
    person->GetSimObject()->FindModelInterface(gscref::kComponentIidA, gscref::kVirtualBaseIid, component.Reset());
    if (!component.Get()) return;
    const int32_t word8 = static_cast<int16_t>(person->GetPersonData(8u, 1u));
    const int32_t low = static_cast<int16_t>(person->GetPersonData(0x77u, 1u));
    const int32_t high = static_cast<int16_t>(person->GetPersonData(0x78u, 1u));
    const uint32_t packed = (static_cast<uint32_t>(high) << 16) | (static_cast<uint32_t>(low) & 0xffffu);
    As<PersonModelOutfitView>(component.Get())->ChangeOutfit(word8, packed != 0 ? 1u : 0u, packed, mode, 1u);
}

// Case 59 (plastic surgery that failed): when the own interface and the owner's slot 65 allow it, picks a random row of the
// "plasticsurgery_fail" outfit table (the text service lists the rows that match the sim's property set), names it with the key
// words ("%d:%d:%d:"), finds its resource (type 0xcccef852, instance 2 first, then 1) and has the tag service apply it to the sim
// (slots 5, 48, 12) and the text service post the change (slot 8, kind 0x13). Result 1 when posted (or when the owner refuses).
uint32_t GenericSimCall::Case59()
{
    uint32_t result = 0;
    void *const textService = gscview::CASSystem();
    void *const keyService = gscref::KeyService();
    void *const tagService = gscview::CASBodyPartSystem();
    PlainRef iface;
    if (!textService || !keyService) return result;
    if (As<ifaces::cTSObject>(mSelf)->QueryInterface(gscref::kAttributeIid, iface.Reset()) == 0) return result;
    if (As<SelectorPersonView>(Selector())->IsPersonObject() == 0) return 1;
    auto *const textSvc = As<gscview::CASSystemView>(textService);
    PlainRef table;
    textSvc->FindBinByName("plasticsurgery_fail", 0x6c4f3599u, table.Reset());
    PlainRef property;
    auto *const info = As<gscview::ObjectSelectorView>(As<ifaces::cITSPerson>(iface.Get())->GetSimObject()->GetObjectInfo());
    void *const graph = info->GetSourceFileRef();
    const Key16 key{{kPropertyKeyType, As<gscview::FileRefGroupView>(graph)->GetGroup(), 1u, 0u}};
    auto *const persist = As<ifaces::cITSPersistSystem>(keyService);
    if (persist->GetResource(&key, gscref::kKeyLookupType, property.Reset(), 0, 0) == 0) return result;
    auto *const prop = As<gscview::SimOutfitDataFilterView>(property.Get());
    if (prop->GetSpecies() != 1) return result;
    textSvc->ShowFace(property.Get(), 0u);
    std::vector<RefRow> rows;
    const uint32_t mask = prop->GetGenders(static_cast<uint32_t>(-1), 0u, 0u, 1u);
    const uint32_t group = prop->GetAges(mask);
    textSvc->FilterFragments(table.Get(), &rows, group);
    if (rows.empty()) return result;
    const uint32_t count = static_cast<uint32_t>(rows.size());
    cRZRandom *const random = As<gscview::SimSystemView>(SimSystem())->GetRandom();
    const uint32_t pick = random->RandomUint32Uniform(count);
    void *const outfit = rows.data()[pick].mRefs[0];
    const Key16 outfitKey = *As<SimFragmentView>(outfit)->GetObjectKey();
    Text name;
    name.mText.Sprintf("%d:%d:%d:", outfitKey.w[0], outfitKey.w[1], outfitKey.w[2]);
    const Key16 byFirst{{0xcccef852u, outfitKey.w[1], 1u, 0u}};
    const Key16 bySecond{{0xcccef852u, outfitKey.w[1], 2u, 0u}};
    PlainRef match;
    bool found = persist->GetResource(&bySecond, 0xaccef84cu, match.Reset(), 0, 0) != 0;
    if (!found) found = persist->GetResource(&byFirst, 0xaccef84cu, match.Reset(), 0, 0) != 0;
    if (!found) return result;
    auto *const tagSvc = As<CASBodyPartSystemView>(tagService);
    tagSvc->ImportPartData(match.Get(), name.c_str());
    tagSvc->AddMorph(name.c_str(), 1.0f, 1u); // 0xd9c698
    // Original walks GetSimObject()->GetObjectInfo()->slot 28 twice (once for tagService, once for textService).
    tagSvc->SaveSnapshot(As<gscview::ObjectSelectorView>(As<ifaces::cITSPerson>(iface.Get())->GetSimObject()->GetObjectInfo())->GetGUID());
    void *const tag = As<gscview::ObjectSelectorView>(As<ifaces::cITSPerson>(iface.Get())->GetSimObject()->GetObjectInfo())->GetGUID();
    if (textSvc->RunOutfitJob(tag, 0x13u, 0u, nullptr, 0u) != 0) {
        result = 1;
        NotifyAppearanceChange(iface.Get(), 2);
    }
    return result;
}

// Case 60: gets a GUID text (table argument 0 and entry argument 1 + 1 from the string tables of the stack object, as in
// 46/53, or, with table 0, from the person's own genes: gene 6, else gene 2) and applies it to the Sim: unless the
// GUID is the null GUID, the Sim is a marked object, or its property set already has that GUID (result 1), the property set
// is told the GUID (slot 55), the text service prepares it (slot 36) and posts the change (slot 8, kind 0xb), and the Sim
// is notified (mode 0). Result 1 when posted (or when the definition is no person's).
uint32_t GenericSimCall::Case60()
{
    uint32_t result = 0;
    const uint16_t table = static_cast<uint16_t>(Arg(0));
    const uint16_t entry = static_cast<uint16_t>(Arg(1) + 1);
    Text text;
    PlainRef iface;
    if (As<ifaces::cTSObject>(mSelf)->QueryInterface(gscref::kAttributeIid, iface.Reset()) == 0) return 0;
    if (As<SelectorPersonView>(Selector())->IsPersonObject() == 0) return 1;
    if (static_cast<int16_t>(table) != 0) {
        void *const object = ObjectTable()->FindObject(gscview::Frame(mFrame)->GetStackObjectId());
        if (!LoadObjectText(text, table, entry, object)) return 0;
    } else {
        void *const picker = ContextView()->GetPicker();
        if (picker) {
            PlainRef source;
            // The holder's address is computed before the neighbor number is asked for (the original evaluates GetDNA's arguments
            // right to left).
            void **const sourceOut = source.Reset();
            const uint16_t selector = As<ifaces::cITSPerson>(iface.Get())->GetSimRow();
            if (As<GeneticsManagerView>(picker)->GetDNA(static_cast<uint32_t>(selector), sourceOut) != 0) {
                HandlePair first;
                As<ifaces::SimDNA>(source.Get())->GetGene(&first, 6u);
                if (As<GeneTextView>(first.mFirst)->Strlen() != 0) {
                    text.mText.mString.assign(As<GeneTextView>(first.mFirst)->ToChar());
                } else {
                    {
                        // The slot fills `second` and returns the pair it filled; the first pair takes over what the returned pair
                        // holds, and the temporary is gone before the text is read (its references go back here).
                        HandlePair second;
                        HandlePair *const filled = As<SimDnaPairView>(source.Get())->GetGene(&second, 2u);
                        first.Assign(*filled);
                    }
                    text.mText.mString.assign(As<GeneTextView>(first.mFirst)->ToChar());
                }
            }
        }
    }
    uint8_t guid[16] = {};
    gscorig::ParseGuid(guid, text.c_str());
    if (IsNullGuid(guid)) return 0;
    if (IsMarkedObject(iface.Get())) return 0;
    void *const textService = gscview::CASSystem();
    void *const keyService = gscref::KeyService();
    void *const tagService = gscview::CASBodyPartSystem();
    if (!textService || !keyService) return result;
    PlainRef property;
    auto *const info = As<gscview::ObjectSelectorView>(As<ifaces::cITSPerson>(iface.Get())->GetSimObject()->GetObjectInfo());
    void *const graph = info->GetSourceFileRef();
    const Key16 key{{kPropertyKeyType, As<cITSObjectFileRef>(graph)->GetGroup(), 1u, 0u}};
    if (As<ifaces::cITSPersistSystem>(keyService)->GetResource(&key, gscref::kKeyLookupType, property.Reset(), 0, 0) == 0) {
        return result;
    }
    auto *const prop = As<gscview::SimOutfitDataFilterView>(property.Get());
    if (gscmisc::GuidEquals(prop->GetSkinTone(), guid)) return 1;
    prop->SetSkinTone(guid);
    (void)prop->SelectSkinToneParts();
    auto *const textSvc = As<gscview::CASSystemView>(textService);
    textSvc->ShowFace(property.Get(), 1u);
    // Original walks GetSimObject()->GetObjectInfo()->slot 28 twice (once for tagService, once for textService).
    As<CASBodyPartSystemView>(tagService)->SaveSnapshot(
        As<gscview::ObjectSelectorView>(As<ifaces::cITSPerson>(iface.Get())->GetSimObject()->GetObjectInfo())->GetGUID());
    void *const tag = As<gscview::ObjectSelectorView>(As<ifaces::cITSPerson>(iface.Get())->GetSimObject()->GetObjectInfo())->GetGUID();
    if (textSvc->RunOutfitJob(tag, 0xbu, 0u, guid, 0u) != 0) {
        result = 1;
        NotifyAppearanceChange(iface.Get(), 0);
    }
    return result;
}

// Case 4 (visited again while it yields: the frame's resume state keeps the record id): asks for the person of the stack id (none
// throws 0x37); the record is the entry of argument 0 (or the id kept in the frame), made by the entry table (slot 13) when it
// does not exist yet and configured (argument 1 as its slot 58, the person's name through the owner's slot 51, the name of the
// holder's record), or the holder's own record (slot 16) when argument 0 is 0. A first visit stores the record's slot 41 in the
// frame, takes the entry of the person's word 0x3d and, when that entry is in its first stage with a name, posts a message with
// the name (id 0xec1aac03); otherwise (or on a later visit) the case finishes: argument 0 gets a status word, the entry table
// gets the record assigned to the person (slot 17) and a finished entry is retired (slots 43, 14). Result 2 while it waits,
// 1 when the assignment failed, else 0.
uint32_t GenericSimCall::Case04()
{
    uint32_t result = 0;
    bool finished = false;
    uint32_t statusWord = 0;
    PlainRef person(PeopleTable()->FindPerson(gscview::Frame(mFrame)->GetStackObjectId(), 1));
    if (!person.Get()) Throw(kNoPerson);
    int32_t id = Arg(0);
    if (gscview::Frame(mFrame)->GetResumeState() != 0) id = gscview::Frame(mFrame)->GetResumeState();
    auto *const holder = As<ifaces::cITSGameStateController>(ContextView()->GetHolder());
    PlainRef record;
    PlainRef entry;
    ifaces::GscEntryTable *const entries = EntryTable();
    auto *const entryRecords = As<gscview::FamilyManagerView>(entries);
    if (id != 0) {
        record.Assign(entries->FindEntry(id));
        if (!record.Get()) {
            entryRecords->CreateFamily(record.Reset(), id);
            void *const known = holder->GetActiveFamily();
            if (record.Get() && known) {
                auto *const rec = As<FamilyRecordView>(record.Get());
                const int32_t extra = Arg(1);
                if (extra != 0) rec->SetField0C(extra);
                Text name;
                auto *const nbr = As<ifaces::cITSNeighbor>(person.Get());
                if (nbr->GetPersonData() != nullptr) {
                    if (As<SelectorCatalogTextView>(nbr->GetPersonData())->CopyCatalogDescription(&name.mText) != 0) {
                        rec->SetName(&name.mText);
                    }
                }
                if (As<FamilyNameView>(rec->GetName())->Strlen() == 0) {
                    rec->SetName(As<FamilyRecordView>(known)->GetName());
                }
            }
        }
    } else {
        record.Assign(holder->GetCurrentFamily());
    }
    if (gscview::Frame(mFrame)->GetResumeState() == 0) {
        if (record.Get()) {
            gscview::Frame(mFrame)->SetResumeState(static_cast<int32_t>(As<ifaces::cITSFamily>(record.Get())->GetFamilyId()));
            if (static_cast<int16_t>(As<ifaces::cITSNeighbor>(person.Get())->GetAttribute(0x3du)) != 0) {
                entry.Assign(entries->FindEntry(static_cast<int16_t>(As<ifaces::cITSNeighbor>(person.Get())->GetAttribute(0x3du))));
                if (entry.Get()) {
                    auto *const entryStatus = As<gscview::FamilyView>(entry.Get());
                    if (entryStatus->CountMembers(3u) > 1 || entryStatus->GetHomeLot() == 0) {
                        finished = true;
                    } else {
                        void *const lookup = ContextView()->GetLookupList();
                        if (lookup) {
                            void *const named = As<NeighborhoodLotView>(lookup)->GetLot(entryStatus->GetHomeLot());
                            if (named) {
                                MessageRef msg;
                                msg.SetId(0xec1aac03u);
                                auto *const msgView = As<ifaces::cIGZMessage2Standard>(msg.mMessage);
                                msgView->SetData1(8u);
                                auto *const copy = new cRZString(*As<LotInfoNameView>(named)->GetBaseName());
                                msgView->SetExtra(copy);
                                As<ifaces::cIGZMessageServer2>(MessageServer())->MessagePost(msg.mMessage, false);
                            } else {
                                finished = true;
                                statusWord = entryStatus->GetFunds();
                            }
                        }
                    }
                }
            } else {
                finished = true;
            }
        }
    } else {
        // Guarded null deref on retired entry between visits; tests/simantics_gsc_case04.cpp always supplies an entry on resume.
        entry.Assign(entries->FindEntry(static_cast<int16_t>(As<ifaces::cITSNeighbor>(person.Get())->GetAttribute(0x3du))));
        if (entry.Get()) {
            auto *const entryStatus = As<gscview::FamilyView>(entry.Get());
            if (entryStatus->GetHomeLot() == 0) {
                finished = true;
                statusWord = entryStatus->GetFunds();
            }
        }
    }
    if (!finished) return 2;
    SetArg(0, static_cast<uint16_t>(statusWord));
    const bool assign = static_cast<int16_t>(As<ifaces::cITSNeighbor>(person.Get())->GetAttribute(0x3du)) == 0 ||
                        entryRecords->RemoveNeighborFromFamily(person.Get(), nullptr) == 0;
    if (assign) {
        if (entryRecords->AddNeighborToFamily(person.Get(), record.Get(), entry.Get()) == 0) result = 1;
    }
    if (entry.Get()) {
        auto *const entryStatus = As<gscview::FamilyView>(entry.Get());
        if (entryStatus->CountMembers(3u) == 0) {
            const int32_t stage = entryStatus->GetFamilyId();
            // Original evaluates slot 41 twice here.
            if (stage >= 1 && entryStatus->GetFamilyId() <= 0x7cff) {
                entryStatus->SetHomeLot(0u);
                entryRecords->RemoveFamily(entry.Get());
            }
        }
    }
    return result;
}
