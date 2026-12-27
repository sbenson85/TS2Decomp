// The items of an inventory's grid (src/ui/InventoryItemParts.h). Built /O1 as the grids are.
#include "ui/InventoryItemParts.h"

#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cITSObjectDefinition.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSInventoryToken.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSStringSet.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized
#include "ui/cTSWinSceneGraph.h"            // UIMakeMoneyString

namespace {

constexpr uint32_t kObjectTypeField = 9; // of an object definition
enum ObjectType : int32_t {
    kTypePerson = 2,
    kTypeSimType = 0x10,
    kTypeTemplate = 0x11,
};

// The tokens whose text is their catalogue text with a price filled in. Those of planned clothes are
// cTSWinProcClothingDialog's.
constexpr uint32_t kClothesTokenGuid = 0x1085f757;
constexpr uint32_t kPricedTokenGuid = 0x708f26ed;
enum TokenProperty : int16_t {
    kPropertyPrice = 1, // ten thousands, then units
    kPropertyCategoryIndex = 10,
    kPropertyKeys = 13, // the clothes, eight half words each
};
constexpr int32_t kPropertiesPerKey = 8;

constexpr uint32_t kCatalogTextsType = 0x43545353; // 'CTSS'
constexpr uint32_t kCatalogTextsInstance = 2000;
constexpr int32_t kCurrentLanguage = -1;
enum CatalogText : uint32_t {
    kTextDescription = 2,
    kTextName = 3, // and one for each category of clothes up to 8
};

int32_t PriceOf(cITSInventoryToken *token)
{
    return static_cast<int16_t>(token->GetProperty(kPropertyPrice)) * 10000 +
           static_cast<int16_t>(token->GetProperty(kPropertyPrice + 1));
}

// The name of a number of clothes for a price, by cTSWinProcClothingDialog's category index.
uint32_t ClothesTextOf(int16_t categoryIndex)
{
    switch (categoryIndex) {
    case 2: return 6;
    case 3: return 8;
    case 4: return 4;
    case 5: return 5;
    case 11: return 7;
    default: return 3;
    }
}

cRZAutoRefCount<cITSStringSet> CatalogTextsOf(cITSInventoryToken *token)
{
    cRZAutoRefCount<cITSStringSet> texts;
    auto *const persist = static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    if (!TSGlobals() || !TSGlobals()->GetObjectDefTable()) return texts;
    auto *const definition =
        static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(token->GetGuid()));
    if (!definition) return texts;
    const cGZPersistResourceKey key{kCatalogTextsType, definition->GetGroup(), kCatalogTextsInstance, 0};
    persist->GetResource(&key.type, cITSStringSet::kIid, texts.AsPPVoid(), 0, 0);
    return texts;
}

} // namespace

cITSObject *inventory_item::FindObject(int16_t objectId)
{
    return static_cast<cITSObject *>(TSGlobals()->GetObjectTable()->FindObject(objectId));
}

cITSObject *inventory_item::MakeObject(cITSPerson *person, cITSInventoryToken *token)
{
    if (!person || !token) return nullptr;
    if (const uint32_t recordId = token->GetObjectId()) {
        const auto loaded = static_cast<int16_t>(person->LoadFromSimInventory(static_cast<int32_t>(recordId)));
        if (loaded) return FindObject(loaded);
    }
    auto *const definition =
        static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(token->GetGuid()));
    cITSObjectSelector *const master = definition ? definition->GetMaster() : nullptr;
    if (!master || !master->GetDefinition()) return nullptr;
    const int32_t type = master->GetDefinition()->GetField(kObjectTypeField);
    if (type == kTypeSimType || type == kTypeTemplate || type == kTypePerson) return nullptr;
    const auto created = static_cast<int16_t>(TSGlobals()->GetObjectTable()->CreateObject(master, 0, 0, 0));
    return created ? FindObject(created) : nullptr;
}

void inventory_item::GetText(cITSInventoryToken *token, cITSObject *object, cIGZString *name, cIGZString *description)
{
    const uint32_t guid = token ? token->GetGuid() : 0;
    if (guid == kClothesTokenGuid || guid == kPricedTokenGuid) {
        if (const auto texts = CatalogTextsOf(token)) {
            const cRZString price = *UIMakeMoneyString(PriceOf(token));
            cRZString format;
            if (guid == kClothesTokenGuid) {
                const int32_t properties = static_cast<int16_t>(token->GetPropertyCount());
                const cRZString count = *FormatIntegerLocalized((properties - kPropertyKeys) / kPropertiesPerKey);
                const auto categoryIndex = static_cast<int16_t>(token->GetProperty(kPropertyCategoryIndex));
                texts->GetStringInto(&format, ClothesTextOf(categoryIndex), kCurrentLanguage);
                name->Sprintf(format.ToChar(), count.ToChar(), price.ToChar(), "");
            } else {
                texts->GetStringInto(&format, kTextName, kCurrentLanguage);
                name->Sprintf(format.ToChar(), price.ToChar(), "", "");
            }
            texts->GetStringInto(description, kTextDescription, kCurrentLanguage);
            return;
        }
    }
    if (!object || !object->GetObjectInfo()) return;
    object->GetNameInto(name, false);
    object->GetDescriptionInto(description, true);
}
