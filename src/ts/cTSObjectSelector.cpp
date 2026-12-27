#include "ts/cTSObjectSelector.h"

#include "game/vtable.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistResourceManager.h"
#include "rz/RZMemory.h"
#include "rz/RZMessageServer.h"   // GetCachedMessageServer
#include "rz/ServiceGetters.h"    // CachedServiceGetter
#include "rz/Singleton_20ddfb.h"  // TSGlobals (the globals)
#include "rz/StaticGetters.h"     // GZCOM (the COM)
#include "rz/StaticGetters2.h"    // GetCachedSingletonC (the sim service)
#include "rz/cRZMessage2Standard.h"
#include "simantics/cTSBehavior.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSObjectTypeAttributeManager.h"

#include "ifaces/GscObjectDefTable.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIEdithObjectTypeAttribute.h"
#include "ifaces/cITSGlobals.h"
#include "ifaces/cITSObjectTypeAttributeManager.h"
#include "ifaces/cITSPerson.h"

namespace {

// The persist system (cITSPersistSystem; the cached getter 0xb390c0).
cITSPersistSystem *PersistSystem()
{
    return As<cITSPersistSystem>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}

// The persist resource manager (the cached getter 0x20deb5, filled through 0x20db69).
cIGZPersistResourceManager *ResourceManager()
{
    return As<cIGZPersistResourceManager>(CachedServiceGetter<ts2_rva_10cc2d8, 0x056b906e, 0x656b8efc>());
}



// The behaviour's private tree source is the object's file (the same object GetFunctionTable reads the function table from).
cITSObjectFileRef *PrivateSourceFile(cITSBehavior *behavior)
{
    return As<cITSObjectFileRef>(behavior->GetPrivateSource());
}

} // namespace

// ---- construction and destruction ----

// 0x4d91e0
cTSObjectSelector::cTSObjectSelector()
    : mRefCount(0), mPortalIndex(0xffffffff), mMaster(nullptr), mLoadCount(0), mKeepLoaded(false), mSaveIndex(0), mTreeCheckA(-1),
      mTreeCheckB(-1), mFlags(0), mPlacementFlag(0), mKey{kClassId, 0, 0xffffffff, 0}, mSecondGroup(0), mUnidentifiedA0(0),
      mModelGroup(0)
{
}

// 0x4d9390: the references dropped in this order, then Unload (called directly; with no behaviour and no definition left it
// finds no tree table to unload, so it only clears the catalogue, the function table and the slot loaders), then the members'
// destructors.
cTSObjectSelector::~cTSObjectSelector() noexcept
{
    mTreeTable.Assign(nullptr);
    mDefinition.Assign(nullptr);
    mBehavior.Assign(nullptr);
    mExtra.Assign(nullptr);
    mFunctionTable.Assign(nullptr);
    mCatalog.Assign(nullptr);
    mSourceFileRef.Assign(nullptr);
    mFileRef.Assign(nullptr);
    cTSObjectSelector::Unload();
}

// 0x4d9870
cTSObjectSelector *cTSObjectSelector::Create()
{
    return new cTSObjectSelector;
}

// ---- cIGZUnknown ----

// 0x4da7e0: the selector face for id 1 and the selector's own id (no null mask), counted through slot 1.
bool cTSObjectSelector::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kInterfaceId) return false;
    *out = static_cast<cITSObjectSelector *>(this);
    AddRef();
    return true;
}

uint32_t cTSObjectSelector::AddRef()
{
    return ++mRefCount;
}

// 0x4da810: at a count of one or less the selector deletes itself (slot 78) and returns 0.
uint32_t cTSObjectSelector::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- the definition ----

// 0x4da840: the definition's persist resource saved through the persist system (into no particular segment).
void cTSObjectSelector::Save()
{
    if (!mDefinition) return;
    cRZAutoRefCount<cIGZUnknown> resource;
    if (mDefinition->QueryInterface(kPersistResourceId, resource.AsPPVoid()))
        PersistSystem()->SaveResource(resource.Get(), nullptr);
}

ifaces::cITSObjectDefinition *cTSObjectSelector::GetDefinition()
{
    return mDefinition.Get();
}

void cTSObjectSelector::SetDefinition(ifaces::cITSObjectDefinition *definition)
{
    mDefinition.Assign(definition);
}

// 0x4da940: the key's instance, sign-extended.
void cTSObjectSelector::SetInstanceId(int16_t instance)
{
    mKey.instance = static_cast<uint32_t>(static_cast<int32_t>(instance));
}

uint16_t cTSObjectSelector::GetInstanceId()
{
    return static_cast<uint16_t>(mKey.instance);
}

// 0x4dab80: a definition of kind 0x10 counts the change in its field 0x2c; then the selector saves.
void cTSObjectSelector::MarkDefinitionChanged()
{
    if (!mDefinition || mDefinition->GetField(9) != 0x10) return;
    mDefinition->SetField(0x2c, mDefinition->GetField(0x2c) + 1);
    Save();
}

int32_t cTSObjectSelector::GetDefinitionField99()
{
    return mDefinition ? mDefinition->GetField(99) : 0;
}

int32_t cTSObjectSelector::GetGUID()
{
    return mDefinition ? mDefinition->GetField(0xca) : 0;
}

int32_t cTSObjectSelector::GetDefinitionFieldCC()
{
    return mDefinition ? mDefinition->GetField(0xcc) : 0;
}

// 0x4da240: the definition's record in the globals' object definition table (by its field 0xcb).
void *cTSObjectSelector::FindDefinitionRecord()
{
    if (!mDefinition) return nullptr;
    ifaces::GscObjectDefTable *table = TSGlobals()->GetObjectDefTable();
    return table->FindRecord(static_cast<uint32_t>(mDefinition->GetField(0xcb)));
}

// 0x4d96a0: the placement kind from the definition's fields 0x45 and 0x4a (and 0x4b for one case); *out is 0x91, or 200 for
// some kinds. -1: no definition or no kind.
int32_t cTSObjectSelector::GetPlacementKind(uint32_t *out)
{
    if (!mDefinition) return -1;
    const int16_t group = static_cast<int16_t>(mDefinition->GetField(0x45));
    const int16_t kind = static_cast<int16_t>(mDefinition->GetField(0x4a));
    *out = 0x91;
    if (group == 1) {
        switch (kind) {
        case 0x100: *out = 200; return 5;
        case 8: return 7;
        case 0x20: return 10;
        case 0x200: *out = 200; return 6;
        }
    } else if (group == 8) {
        switch (kind) {
        case 8: return 0xd;
        case 1: return 0xb;
        case 2:
        case 4: return mDefinition->GetField(0x4b) == 0x93 ? 0x22 : 0xc;
        case 0x10: *out = 200; return 7;
        case 0x100: *out = 200; return 8;
        }
    }
    return -1;
}

// 0x4d9ec0: the definition's field 7; a definition with -1 there takes its master's. 0: no definition (or a field below -1).
uint16_t cTSObjectSelector::GetTreeTableId()
{
    ifaces::cITSObjectDefinition *definition = GetDefinition();
    if (!definition) return 0;
    if (definition->GetField(7) >= 0) return static_cast<uint16_t>(definition->GetField(7));
    if (definition->GetField(7) == -1) {
        if (cITSObjectSelector *master = GetMaster()) {
            if (master->GetDefinition()) return static_cast<uint16_t>(master->GetDefinition()->GetField(7));
        }
    }
    return 0;
}

bool cTSObjectSelector::IsMultiTilePart()
{
    return mDefinition && !mDefinition->IsSingleTile() && !mDefinition->IsMultiTileLead();
}

bool cTSObjectSelector::IsPortalType()
{
    if (!mDefinition) return false;
    const int32_t kind = mDefinition->GetField(9);
    return kind == 2 || kind == 0x11;
}

// 0x4da730: a portal of kind 2 with the placement flag clear.
bool cTSObjectSelector::IsClosedPortal()
{
    ifaces::cITSObjectDefinition *definition = GetDefinition();
    if (!definition || definition->GetField(9) != 2) return false;
    return !IsPlacementFlagSet();
}

// 0x4d9ae0: catalogue flags from the definition: 0-8 fields, 9-15 bits of field 0x59, 0x10-0x15 bits of field 0x11, 0x16
// bit 7 of field 0x59.
int32_t cTSObjectSelector::GetCatalogFlag(uint32_t index)
{
    if (!mDefinition) return 0;
    static constexpr uint32_t kFields[] = {0x52, 0x53, 0x54, 0x55, 0x56, 0x57, 0x67, 0x68, 0x58};
    if (index <= 8) return mDefinition->GetField(kFields[index]);
    if (index <= 15) return (static_cast<uint32_t>(mDefinition->GetField(0x59)) >> (index - 9)) & 1;
    if (index <= 0x15) return (static_cast<uint32_t>(mDefinition->GetField(0x11)) >> (index - 0x10)) & 1;
    if (index == 0x16) return (static_cast<uint32_t>(mDefinition->GetField(0x59)) >> 7) & 1;
    return 0;
}

// ---- names ----

// shared 0x4330c0
bool cTSObjectSelector::GetName(cIGZString *out)
{
    out->Copy(*mName.AsInterface());
    return true;
}

const char *cTSObjectSelector::GetNameText()
{
    return mName.ToChar();
}

// 0x4daa70: also names the definition.
void cTSObjectSelector::SetNameText(const char *text)
{
    mName.mString.assign(text);
    if (mDefinition) mDefinition->SetName(mName.AsInterface());
}

void cTSObjectSelector::SetName(const cIGZString &name)
{
    mName = name;
}

// 0x4da210: the selector's own display name, or (when empty) the source file's. The game leaves eax undefined after the copy:
// the slot is void here (no caller reads it).
void cTSObjectSelector::GetDisplayName(cIGZString *out)
{
    if (mDisplayName.IsEmpty()) {
        mSourceFileRef->GetDisplayName(out);
        return;
    }
    out->Copy(*mDisplayName.AsInterface());
}

void cTSObjectSelector::SetDisplayName(const cIGZString &name)
{
    mDisplayName.Copy(name);
}

// ---- groups and files ----

// 0x4daae0: the other selector's group asked first.
bool cTSObjectSelector::IsSameGroup(cITSObjectSelector *other)
{
    const uint32_t otherGroup = other->GetGroup();
    return GetGroup() == otherGroup;
}

bool cTSObjectSelector::HasOpenSegment()
{
    return mSourceFileRef->HasWritableSegment();
}

uint32_t cTSObjectSelector::GetGroup()
{
    return mKey.group;
}

cITSObjectFileRef *cTSObjectSelector::GetSourceFileRef()
{
    return mSourceFileRef.Get();
}

void cTSObjectSelector::SetSource(const uint32_t *group, cITSObjectFileRef *fileRef)
{
    mKey.group = *group;
    mSourceFileRef.Assign(fileRef);
}

uint32_t cTSObjectSelector::GetSecondGroup()
{
    return mSecondGroup;
}

cITSObjectFileRef *cTSObjectSelector::GetFileRef()
{
    return mFileRef.Get();
}

void cTSObjectSelector::SetFileRef(const uint32_t *group, cITSObjectFileRef *fileRef)
{
    mSecondGroup = *group;
    mFileRef.Assign(fileRef);
}

// ---- resources loaded on first use ----

// 0x4d98e0: a category for a person from two of its person-data fields (0xba, then 0x3a read signed); 0x86 for none. The
// selector itself is not read.
uint32_t cTSObjectSelector::ClassifyObject(ifaces::cITSPerson *person)
{
    if (!person) return 0x86;
    const uint16_t a = person->GetPersonData(0xba, 1);
    const int16_t b = static_cast<int16_t>(person->GetPersonData(0x3a, 1));
    switch (a) {
    case 0:
        if (b > 50) return 400;
        if (b < 19) {
            if (b > 15) return 0x191;
            if (b < 3) return b < 2 ? 0x194 : 0x193;
            return 0x192;
        }
        break;
    case 1:
        if (b > 50) return 0x19a;
        return b < 19 ? 0x197 : 0x195;
    case 2:
        if (b < 51) return b > 18 ? 0x199 : 0x197;
        return 0x19b;
    case 3:
        if (b < 51) return b < 19 ? 0x198 : 0x196;
        return 0x19c;
    }
    return 0x86;
}

// 0x4da770: the animation table of this group with the given instance, its names lower-cased.
void cTSObjectSelector::LoadAnimTable(ifaces::cTSAnimTable **out, uint32_t instance)
{
    *out = nullptr;
    cITSPersistSystem *persist = PersistSystem();
    const uint32_t key[4] = {kAnimTableType, GetGroup(), instance, 0};
    persist->GetAnimTable(key, kAnimTableId, out);
    if (*out) (*out)->LowerCaseAll();
}

// 0x4da290: the slot loader for a slot id, from the map; else from the resource manager (then remembered); else a new loader
// read from the source file, remembered and handed to the resource manager's cache. Answers the loader's QueryInterface.
bool cTSObjectSelector::GetSlotResource(uint32_t slotId, uint32_t iid, void **out)
{
    cIGZPersistResourceManager *manager = ResourceManager();
    const cGZPersistResourceKey key = {kSlotType, mSourceFileRef->GetGroup(), slotId, 0};
    cRZAutoRefCount<ifaces::cITSSlotLoader> loader;
    const int32_t id = static_cast<int32_t>(slotId);
    const SlotLoaderMap::iterator found = mSlotLoaders.find(id);
    if (found != mSlotLoaders.end()) return found->second->QueryInterface(iid, out);

    if (static_cast<uint8_t>(manager->GetResource(key, kSlotLoaderId, loader.AsPPVoid(), 0, 0)) != 0) {
        mSlotLoaders[id] = loader;
    } else {
        GZCOM()->GetClassObject(kSlotType, kSlotLoaderId, loader.AsPPVoid());
        if (loader->SetFileRef(mSourceFileRef.Get(), kSlotFileFlags)) loader->ReadFromFile(slotId);
        cIGZPersistResource *resource = static_cast<cIGZPersistResource *>(loader->GetPersistResource());
        resource->SetKey({kSlotType, mSourceFileRef->GetGroup(), slotId, 0});
        mSlotLoaders[id] = loader;
        manager->CacheResource(static_cast<cIGZPersistResource *>(loader->GetPersistResource()));
    }
    return loader->QueryInterface(iid, out);
}

cITSBehavior *cTSObjectSelector::GetBehavior()
{
    return mBehavior.Get();
}

void cTSObjectSelector::SetBehavior(cITSBehavior *behavior)
{
    mBehavior.Assign(behavior);
}

void cTSObjectSelector::SetExtra(cIGZUnknown *extra)
{
    mExtra.Assign(extra);
}

cIGZUnknown *cTSObjectSelector::GetExtra()
{
    return mExtra.Get();
}

// 0x4d9f30: the function table from the behaviour's private source file (instance GetInstanceId); a missing one (-0x62) is
// created for the definition and written to the source file. Any other failure answers null.
ifaces::cIEdithObjectFunctionTable *cTSObjectSelector::GetFunctionTable()
{
    if (mFunctionTable) return mFunctionTable.Get();
    cITSPersistSystem *persist = PersistSystem();
    cRZAutoRefCount<ifaces::cIEdithObjectFunctionTable> table;
    cITSObjectFileRef *source = PrivateSourceFile(mBehavior.Get());
    const uint32_t result = persist->GetResourceFromFileRef(kFunctionTableType, source, GetInstanceId(), kFunctionTableId,
                                                            table.AsPPVoid());
    if (result != 0) {
        if (result != kNotFound) return nullptr;
        GZCOM()->GetClassObject(kFunctionTableType, kFunctionTableId, table.AsPPVoid());
        table->SetDefinition(mDefinition.Get());
        persist->WriteResourceToFileRef(table.Get(), mSourceFileRef.Get(), GetInstanceId());
    }
    SetFunctionTable(table.Get());
    return mFunctionTable.Get();
}

void cTSObjectSelector::SetFunctionTable(ifaces::cIEdithObjectFunctionTable *table)
{
    mFunctionTable.Assign(table);
}

// 0x4dab60: the master selector as the object definition table finds it (not counted).
void cTSObjectSelector::FindMaster()
{
    ifaces::GscObjectDefTable *table = TSGlobals()->GetObjectDefTable();
    mMaster = static_cast<cITSObjectSelector *>(
        table->FindMaster(reinterpret_cast<ifaces::cITSObjectSelector *>(static_cast<cITSObjectSelector *>(this))));
}

cITSObjectSelector *cTSObjectSelector::GetMaster()
{
    if (!mMaster) FindMaster();
    return mMaster;
}

// 0x4da4d0: the tree table (resource 0x54544142, instance GetTreeTableId) from the sim service: in the private source file's
// group, else in the second group. With notify, a loaded table is announced with message 0xa3 carrying this selector.
ifaces::cITSTreeTable *cTSObjectSelector::GetTreeTable(bool notify)
{
    if (mTreeTable) return mTreeTable.Get();
    const uint16_t id = GetTreeTableId();
    if (id == 0 || id == 0xffff) return nullptr;
    const uint32_t group = PrivateSourceFile(mBehavior.Get())->GetGroup();
    ifaces::SimServiceC *service = As<ifaces::SimServiceC>(GetCachedSingletonC());
    cGZPersistResourceKey key = {kTreeTableType, group, static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(id))), 0};
    mTreeTable.Assign(nullptr);
    service->GetResource(&key, kTreeTableId, mTreeTable.AsPPVoid());
    if (!mTreeTable && (key.group = GetSecondGroup()) != 0) service->GetResource(&key, kTreeTableId, mTreeTable.AsPPVoid());

    if (notify && mTreeTable) {
        ifaces::cIGZMessageServer2 *server = As<ifaces::cIGZMessageServer2>(GetCachedMessageServer());
        cRZMessage2Standard *message = new cRZMessage2Standard; // null when the allocation failed
        if (message) message->AddRef();
        message->SetType(kTreeTableLoadedMessage);
        cITSObjectSelector *self = nullptr;
        cTSObjectSelector::QueryInterface(1, reinterpret_cast<void **>(&self));
        message->SetIGZUnknown(self);
        server->MessageSend(message);
        if (self) self->Release();
        if (message) message->Release();
    }
    return mTreeTable.Get();
}

// The folded library body 0x451050 (`+0x64 != 0`).
bool cTSObjectSelector::HasTreeTable()
{
    return mTreeTable.Get() != nullptr;
}

void cTSObjectSelector::SetTreeTable(ifaces::cITSTreeTable *table)
{
    mTreeTable.Assign(table);
}

bool cTSObjectSelector::HasTrees()
{
    ifaces::cITSTreeTable *table = GetTreeTable(true);
    return table && table->GetCount() != 0;
}

// 0x4da0c0: the size of the function table's first tree, computed once.
int32_t cTSObjectSelector::GetTreeCheckA()
{
    if (mTreeCheckA == -1) {
        const uint16_t tree = static_cast<uint16_t>(GetFunctionTable()->GetTreeId(0));
        mTreeCheckA = static_cast<int32_t>(GetBehavior()->GetTreeSize(tree));
    }
    return mTreeCheckA;
}

void cTSObjectSelector::SetTreeCheckA(int32_t value)
{
    mTreeCheckA = value;
}

// 0x4da150: the size of the function table's second tree (0 for none), computed once.
int32_t cTSObjectSelector::GetTreeCheckB()
{
    if (mTreeCheckB == -1) {
        const uint16_t tree = static_cast<uint16_t>(GetFunctionTable()->GetTreeId(1));
        mTreeCheckB = tree ? static_cast<int32_t>(GetBehavior()->GetTreeSize(tree)) : 0;
    }
    return mTreeCheckB;
}

void cTSObjectSelector::SetTreeCheckB(int32_t value)
{
    mTreeCheckB = value;
}

// 0x4d97e0 / 0x4da6b0: the object type attributes (the globals' TATT manager) of the definition's type id (field 0xcd, else
// 0xca): their count / their values; 0 / null without a definition or attributes.
uint32_t cTSObjectSelector::GetTypeAttributeCount()
{
    if (!mDefinition) return 0;
    int32_t id = mDefinition->GetField(0xcd);
    if (id == 0) id = mDefinition->GetField(0xca);
    ifaces::cIEdithObjectTypeAttribute *attributes =
        TSGlobals()->GetObjectTypeAttributes()->FindAttributes(static_cast<uint32_t>(id));
    return attributes ? attributes->GetCount() : 0;
}

uint16_t *cTSObjectSelector::GetTypeAttributeValues()
{
    if (!mDefinition) return nullptr;
    int32_t id = mDefinition->GetField(0xcd);
    if (id == 0) id = mDefinition->GetField(0xca);
    ifaces::cIEdithObjectTypeAttribute *attributes =
        TSGlobals()->GetObjectTypeAttributes()->FindAttributes(static_cast<uint32_t>(id));
    return attributes ? attributes->GetData() : nullptr;
}

// ---- the catalogue resource ----

bool cTSObjectSelector::GetCatalogName(cIGZString **out)
{
    ifaces::cITSCatalogResource *catalog = GetCatalogResource();
    return catalog && catalog->GetName(out);
}

bool cTSObjectSelector::CopyCatalogName(cIGZString *out)
{
    ifaces::cITSCatalogResource *catalog = GetCatalogResource();
    return catalog && catalog->CopyName(out);
}

uint32_t cTSObjectSelector::GetCatalogValue(uint32_t arg)
{
    ifaces::cITSCatalogResource *catalog = GetCatalogResource();
    return catalog ? catalog->GetValue(arg) : 0;
}

bool cTSObjectSelector::CopyCatalogDescription(cIGZString *out)
{
    ifaces::cITSCatalogResource *catalog = GetCatalogResource();
    return catalog && catalog->CopyDescription(out);
}

bool cTSObjectSelector::GetCatalogText(cIGZString **out)
{
    ifaces::cITSCatalogResource *catalog = GetCatalogResource();
    return catalog && catalog->GetText(out);
}

// 0x4d9a00
bool cTSObjectSelector::CopyCatalogText(cIGZString *out)
{
    cRZAutoRefCount<cIGZString> text;
    GetCatalogText(reinterpret_cast<cIGZString **>(text.AsPPVoid()));
    if (!text) return false;
    out->Copy(*text.Get());
    return true;
}

// 0x4d9cb0: the catalogue resource for the definition's catalogue id (field 0x29) from the source file; an unnamed one is named
// "*" plus the selector's name.
ifaces::cITSCatalogResource *cTSObjectSelector::GetCatalogResource()
{
    if (!mCatalog && GetDefinition()) {
        const uint32_t id = static_cast<uint32_t>(GetDefinition()->GetField(0x29)) & 0xffff;
        cRZAutoRefCount<ifaces::cITSCatalogResource> catalog;
        GZCOM()->GetClassObject(kCatalogClassId, kCatalogId, catalog.AsPPVoid());
        catalog->Init(mSourceFileRef.Get(), id, IsPortalType());
        cRZAutoRefCount<cIGZString> name;
        catalog->GetName(name.AsPPVoid());
        if (!name || name->Strlen() == 0) {
            cRZString placeholder("*");
            placeholder.mString.append(GetNameText());
            catalog->SetName(placeholder.AsInterface());
        }
        SetCatalogResource(catalog.Get());
    }
    return mCatalog.Get();
}

void cTSObjectSelector::SetCatalogResource(ifaces::cITSCatalogResource *catalog)
{
    mCatalog.Assign(catalog);
}

// ---- saving and loading state ----

bool cTSObjectSelector::IsSaveMismatch()
{
    return (mFlags >> 1) & 1;
}

void cTSObjectSelector::SetSaveMismatch(bool on)
{
    mFlags &= ~2u;
    if (on) mFlags |= 2;
}

uint16_t cTSObjectSelector::GetSaveIndex()
{
    return mSaveIndex;
}

void cTSObjectSelector::SetSaveIndex(uint16_t index)
{
    mSaveIndex = index;
}

void cTSObjectSelector::AddLoadRef()
{
    ++mLoadCount;
}

// 0x4d9830: the last load reference (unless kept loaded) unloads.
int32_t cTSObjectSelector::ReleaseLoadRef()
{
    if (--mLoadCount < 1 && !mKeepLoaded) {
        mLoadCount = 0;
        Unload();
    }
    return mLoadCount;
}

void cTSObjectSelector::SetKeepLoaded(bool keep)
{
    mKeepLoaded = keep;
    if (mLoadCount < 1 && !keep) {
        mLoadCount = 0;
        Unload();
    }
}

bool cTSObjectSelector::IsLoaded()
{
    return mKeepLoaded || mLoadCount >= 1;
}

void cTSObjectSelector::SetPlacementFlag(uint32_t value)
{
    mPlacementFlag = value;
}

bool cTSObjectSelector::IsPlacementFlagSet()
{
    return mPlacementFlag == 1;
}

void cTSObjectSelector::SetPortalIndex(uint32_t value)
{
    mPortalIndex = value;
}

uint32_t cTSObjectSelector::GetPortalIndex()
{
    return mPortalIndex;
}

// 0x4dab10: the behaviour told (slot 28), the tree table's trees unloaded, the catalogue, function table and slot loaders
// dropped.
void cTSObjectSelector::Unload()
{
    if (GetBehavior()) GetBehavior()->Nothing28();
    if (ifaces::cITSTreeTable *table = GetTreeTable(true)) table->UnloadTrees();
    SetCatalogResource(nullptr);
    SetFunctionTable(nullptr);
    mSlotLoaders.clear();
}

cIGZPersistResource *cTSObjectSelector::GetPersistResource()
{
    return this;
}

uint32_t cTSObjectSelector::GetModelGroup()
{
    return mModelGroup;
}

void cTSObjectSelector::SetModelGroup(uint32_t value)
{
    mModelGroup = value;
}

bool cTSObjectSelector::UnidentifiedSlot79(uint32_t)
{
    return false;
}

bool cTSObjectSelector::UnidentifiedSlot80(uint32_t)
{
    return false;
}

// ---- cIGZPersistResource (+4) ----

cGZPersistResourceKey cTSObjectSelector::GetKey()
{
    return mKey;
}

bool cTSObjectSelector::SetKey(const cGZPersistResourceKey &key)
{
    mKey = key;
    return true;
}

uint32_t cTSObjectSelector::GetType()
{
    return mKey.type;
}

uint32_t cTSObjectSelector::GetInstance()
{
    return mKey.instance;
}

bool cTSObjectSelector::SetType(uint32_t type)
{
    mKey.type = type;
    return true;
}

bool cTSObjectSelector::SetGroup(uint32_t group)
{
    mKey.group = group;
    return true;
}

bool cTSObjectSelector::SetInstance(uint32_t instance)
{
    mKey.instance = instance;
    return true;
}

uint32_t cTSObjectSelector::GetRefCount()
{
    return mRefCount;
}

// ---- adapters ----

bool __fastcall cTSObjectSelectorAdapters::IsPlacementFlagSet(Self *self, void *)
{
    [[msvc::forceinline_calls]] return self->Self::IsPlacementFlagSet();
}
