#include "game/vtable.h"
#include "gz/PadSlots.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZUnknown.h"
#include "ifaces/GscEntryTable.h"
#include "ifaces/GscFrame.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cTSObject.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "simantics/PrimGenericSimCall.h"
#include "simantics/PrimGenericSimCallRefs.h"
#include "simantics/PrimXCommon.h"

#include <vector>

using gscref::PlainRef;
using gscref::VBaseRef;

// GenericSimCall (opcode 0x01) cases, group K: 70 (a collection pass).

namespace {
constexpr uint32_t kPropertyKeyType = 0xac598eac;

// cITSOCLShoppingCart (class 0x31d1ad09, iid 0xf1d1b6bf): the clothing in a shopping bag, loaded from a token of the
// inventory.
struct OCLShoppingCartViewThrough3 : padslots::PadAfter<cIGZUnknown, 0> {
    virtual void LoadToken(int32_t value) = 0; // slot 3
};
struct OCLShoppingCartViewThrough7 : padslots::PadAfter<OCLShoppingCartViewThrough3, 3> {
    virtual int32_t GetSecondPrice() = 0; // slot 7
};
struct OCLShoppingCartView : padslots::PadAfter<OCLShoppingCartViewThrough7, 2> {
    virtual void *AsShoppingCart() = 0; // slot 10
};

// cITSShoppingCart: the same cart's common face.
struct ShoppingCartViewThrough10 : padslots::PadAfter<cIGZUnknown, 7> {
    virtual uint8_t IsEmpty() = 0; // slot 10
};
struct ShoppingCartViewThrough16 : padslots::PadAfter<ShoppingCartViewThrough10, 4> {
    virtual uint32_t GetCategoryIndex() = 0;                    // slot 15
    virtual uint32_t GetCategory() = 0;                    // slot 16
};
struct ShoppingCartView : padslots::PadAfter<ShoppingCartViewThrough16, 4> {
    virtual void GetKeys(std::vector<Key16> *keys) = 0; // slot 21
    virtual int16_t GetNeighborId() = 0;                      // slot 22
};

// cITSSkinEntryBase (iid 0x8c1571d6, src/cas/cTSSkinBase.h) slot 22. It really takes no arguments: the two declared
// here are the category and key of the enclosing SetPartKey call, which the original pushes first.
struct SkinEntryView : padslots::PadAfter<cIGZUnknown, 19> {
    virtual uint32_t GetParts(uint32_t headValue, const Key16 *key) = 0; // slot 22
};

// cTSPersistSystem's primary face, slot 34 (0x1dea30).
struct PersistSegmentView : padslots::PadAfter<cIGZUnknown, 31> {
    virtual uint32_t FindSegmentWithKey(const cGZPersistResourceKey *key, void **out) = 0; // slot 34
};

// cITSPersistDBSegment (iid 0x3b2271bb) slot 6; case 70 does not store into kind 2.
struct PersistDBSegmentView : padslots::PadAfter<cIGZUnknown, 3> {
    virtual int32_t GetKind() = 0; // slot 6
};

// cTSObject slot 20.
struct ObjectArgumentView : padslots::PadAfter<cIGZUnknown, 17> {
    virtual void SetArgument(uint32_t index, uint32_t value) = 0; // slot 20
};

// 0x549fb0 (__cdecl, one argument): the person with this id from the cached singleton's person list, null when there is none.
inline void *PersonOfSingleton(int32_t id)
{
    cITSGlobals *const singleton = TSGlobals();
    if (!singleton) return nullptr;
    auto *const people = As<ifaces::GscPeopleTable>(singleton->GetNeighborManager());
    if (!people) return nullptr;
    return people->FindPerson(id, 1u);
}

// 0x54ac40 (__cdecl, one argument): the object a person stands for (the singleton's object table, by the person's slot 15 value).
inline void *ObjectOfPerson(void *person)
{
    if (!person) return nullptr;
    const uint32_t handle = As<ifaces::cITSNeighbor>(person)->GetPersonDataId();
    cITSGlobals *const singleton = TSGlobals();
    if (!singleton) return nullptr;
    ifaces::GscObjectTable *const table = singleton->GetObjectTable();
    if (!table) return nullptr;
    return table->FindObjectByHandle(handle);
}
} // namespace

// Case 70 (result 1; 0 when the list refuses): the director makes a list object (class 0x31d1ad09, interface 0xf1d1b6bf) that is
// set to argument 0 - 1; its head (slot 10) answers slot 10 "refused" or not. The head's slot 22 names a person and so an object,
// whose property words 0x3d and 8 (or the person's own) name an entry of the entry table. With argument 1 nonzero the object must
// give the component holder (0xfa1c39f7 / 0x1a34f3f4) and the property resource {0xac598eac, <this slot 61 / slot 66>, 1, 0} must
// exist. Every key the head lists (slot 21) opens its resource (interface 0x8c1571d6; skipped for keys the entry already has, entry
// slot 12): with argument 1 it goes to the property resource (resource slot 22 with the head's slot 16 value and the key, into
// the property resource's slot 73), without it the key is added to the entry (slot 10) and counted. When the property resource
// was changed it is stored again (persist system slots 17 and 16) if it can be (slot 28, and for resources of interface
// 0x3b2271bb only while their slot 6 is not 2). The stack object gets the number of keys not added and, with the list's slot 7
// weight, the product in thousands in its arguments 1..3.
uint32_t GenericSimCall::Case70()
{
    PlainRef list;
    As<ifaces::cIGZCOM>(GZCOM())->GetClassObject(0x31d1ad09u, 0xf1d1b6bfu, list.Reset());
    auto *const listView = As<OCLShoppingCartView>(list.Get());
    listView->LoadToken(static_cast<int32_t>(static_cast<int16_t>(Arg(0) - 1)));
    auto *const head = As<ShoppingCartView>(listView->AsShoppingCart());
    if (head->IsEmpty() != 0) return 0; // original asks the cart directly
    void *const keyService = gscref::KeyService();
    cITSGlobals *const singleton = TSGlobals();
    // Original asks for the cart again (AsShoppingCart) on each read.
    void *const person = PersonOfSingleton(As<ShoppingCartView>(listView->AsShoppingCart())->GetNeighborId());
    void *const object = ObjectOfPerson(person);
    const bool collect = Arg(1) != 0;
    const bool addToEntry = !collect;
    bool changed = false;
    VBaseRef component;
    PlainRef property;
    auto *const persist = As<ifaces::cITSPersistSystem>(keyService);
    if (collect) {
        if (!object) return 0;
        void *const ownerObj = As<gscview::PersonSimObjectView>(object)->GetSimObject();
        if (As<ifaces::cTSObject>(ownerObj)->FindModelInterface(gscref::kComponentIidA, gscref::kVirtualBaseIid, component.Reset()) == 0) {
            return 0;
        }
        void *const owner = As<ifaces::cTSObject>(mSelf)->GetObjectInfo();
        const Key16 key{{kPropertyKeyType, As<ifaces::cITSObjectSelector>(owner)->GetGroup(), 1u, 0u}};
        (void)persist->GetResource(&key, gscref::kKeyLookupType, property.Reset(), 0, 0);
        if (!property.Get()) return 0;
    }
    int32_t entryId = 0;
    if (object) {
        auto *const objPerson = As<ifaces::cITSPerson>(object);
        entryId = static_cast<int16_t>(objPerson->GetPersonData(0x3du, 1u));
        // Original reads word 8 here as well without using it.
        (void)objPerson->GetPersonData(8u, 1u);
    } else if (person) {
        auto *const nbr = As<ifaces::cITSNeighbor>(person);
        entryId = static_cast<int16_t>(nbr->GetAttribute(0x3du));
        (void)nbr->GetAttribute(8u);
    }
    void *const entries = singleton->GetFamilyManager();
    void *const entry = As<ifaces::GscEntryTable>(entries)->FindEntry(entryId);
    const uint32_t headValue = As<ShoppingCartView>(listView->AsShoppingCart())->GetCategory();
    (void)As<ShoppingCartView>(listView->AsShoppingCart())->GetCategoryIndex(); // read, then only compared in dead code by the original
    std::vector<Key16> keys;
    As<ShoppingCartView>(listView->AsShoppingCart())->GetKeys(&keys);
    const int32_t count = static_cast<int32_t>(keys.size());
    int32_t added = 0;
    for (int32_t i = 0; i < count; ++i) {
        const Key16 *const key = &keys[static_cast<size_t>(i)];
        // Guarded null entry deref; tests/simantics_gsc_case70.cpp narrowed to valid entries when addToEntry is active.
        const bool known = addToEntry && entry && As<gscview::FamilyView>(entry)->HasObjectInGroup1(key) != 0;
        PlainRef opened;
        if (known) continue;
        if (persist->GetResource(key, 0x8c1571d6u, opened.Reset(), 0, 0) == 0) continue;
        if (collect) {
            As<gscview::SimOutfitDataView>(property.Get())->SetPartKey(
                As<SkinEntryView>(opened.Get())->GetParts(headValue, key));
            changed = true;
        }
        if (addToEntry && entry) {
            As<gscview::FamilyView>(entry)->InsertKeyIntoGroup1(key);
            ++added;
        }
    }
    if (collect && property.Get() && changed) {
        Key16 storeKey{{kPropertyKeyType, As<ifaces::cITSObjectSelector>(As<ifaces::cTSObject>(mSelf)->GetObjectInfo())->GetGroup(), 1u, 0u}};
        bool storable = false;
        PlainRef sink;
        PlainRef stored;
        void *const primary = persist->GetResourceManager();
        uint8_t scratch[16];
        const cGZPersistResourceKey *const made = As<gscview::SimOutfitDataView>(property.Get())->GetResourceKey(scratch);
        As<PersistSegmentView>(primary)->FindSegmentWithKey(made, stored.Reset());
        if (!stored.Get()) {
            uint8_t scratch2[16];
            const cGZPersistResourceKey *const made2 = As<gscview::SimOutfitDataView>(property.Get())->GetResourceKey(scratch2);
            persist->FindSegment(made2, 0x656b8f0cu, stored.Reset());
        }
        if (stored.Get()) {
            if (As<cIGZUnknown>(stored.Get())->QueryInterface(0x3b2271bbu, sink.Reset())) {
                if (persist->IsSegmentWritable(As<ifaces::cIGZPersistDBSegment>(stored.Get())) != 0) {
                    storable = As<PersistDBSegmentView>(sink.Get())->GetKind() != 2;
                }
            } else {
                storable = persist->IsSegmentWritable(As<ifaces::cIGZPersistDBSegment>(stored.Get())) != 0;
            }
        }
        if (storable) {
            persist->DeleteResource(&storeKey);
            persist->SaveResource(As<ifaces::cIGZPersistResource>(property.Get()), nullptr);
        }
    }
    void *const target = singleton->GetObjectTable()->FindObject(As<ifaces::GscFrame>(mFrame)->GetStackObjectId());
    if (target) {
        const int32_t remaining = count - added;
        const int32_t weight = listView->GetSecondPrice();
        const int32_t product = weight * remaining;
        auto *const targetArgs = As<ObjectArgumentView>(target);
        targetArgs->SetArgument(1u, static_cast<uint32_t>(static_cast<uint16_t>(remaining)));
        targetArgs->SetArgument(2u, static_cast<uint32_t>(product / 10000));
        targetArgs->SetArgument(3u, static_cast<uint32_t>(product % 10000));
    }
    return 1;
}
