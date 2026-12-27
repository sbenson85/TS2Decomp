#include "ts/cTSObjectFolderParts.h"

#include "ifaces/cITSMissingObject.h"

#include <bit>

// cTSObjectFolder (lane IK). Every call the original makes through an object's, a service's or a message's vtable is made the
// same way and in the same order; the containers are the real ones (the game's STL is the same MSVC 14.40 library).
//
// The objects are object selectors (cITSObjectSelector, class 0x5b12bf90: src/ts/cTSObjectSelector.h), called through that
// interface. Their definitions (GetDefinition, or an OBJD resource asked for kResourceIid) are called through
// ifaces::cITSObjectDefinition (src/ts/cEdithObjectDefinition.h): GetField / SetField, IsSingleTile, IsMultiTileLead,
// MakeMultiTileSubIndex, GetName / SetName. The file references, the catalogue (cITSPersistSystem) and its resource manager,
// the segments, streams, messages and the sim system are called through their interfaces. The "lot scripts" list holds the
// save table's missing objects (cITSMissingObject, class 0x5b7ebdb1). The behaviour's language/primitives object is
// called through ifaces::cIEdithLanguage (slot 10: GetObjectSelector) and the TREE record's 0xeda4decd face through
// ifaces::cITSTreeResource (slot 3: SetOwner). Message ids and the folder's ids are named below.

using namespace objectfolder;

// A new GUID translation table (0x14 bytes), counted once; null when the allocation failed.
GUIDTranslation *NewGuidTranslation()
{
    auto *table = new (std::nothrow) GUIDTranslation;
    if (!table) return nullptr;
    table->AddRef();
    return table;
}

// ---- FolderRef / FolderName ----

FolderRef::FolderRef(void *object) : mObject(object)
{
    if (object) static_cast<cIGZUnknown *>(object)->AddRef();
}

FolderRef::~FolderRef()
{
    if (mObject) static_cast<cIGZUnknown *>(mObject)->Release();
}

void FolderRef::Assign(void *object)
{
    if (object == mObject) return;
    if (object) static_cast<cIGZUnknown *>(object)->AddRef();
    void *old = mObject;
    mObject = object;
    if (old) static_cast<cIGZUnknown *>(old)->Release();
}

void **FolderRef::Reset()
{
    if (void *old = mObject) {
        mObject = nullptr;
        static_cast<cIGZUnknown *>(old)->Release();
    }
    return &mObject;
}

bool FolderNameLess::operator()(const FolderName &a, const FolderName &b) const
{
    return _stricmp(a.s.Data(), b.s.Data()) < 0;
}

// ---- construction ----

cITSObjectFolder *__cdecl cTSObjectFolder::Create()
{
    auto *folder = new (std::nothrow) cTSObjectFolder;
    return folder ? static_cast<cITSObjectFolder *>(folder) : nullptr;
}

cTSObjectFolder::cTSObjectFolder()
{
    for (uint32_t id : {0x7c26430fu, 0xa2u, 0xc3u, 0xc4u, 0xc5u, 0xb5u, 0x8ecc1b6du}) mMessageIds.insert(id);
    mRegistered = true;
}

cTSObjectFolder::~cTSObjectFolder() = default;

bool cTSObjectFolder::QueryInterface(uint32_t riid, void **out)
{
    if (riid == 1 || riid == kFolderIid) {
        *out = static_cast<cITSObjectFolder *>(this);
    } else if (riid == kFinderIid) {
        *out = static_cast<cITSBehaviorFinder *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSObjectFolder::Release()
{
    if (--mRefCount == 0) {
        delete this;
        return 0;
    }
    return mRefCount;
}

// ---- cITSBehaviorFinder ----

// Writes an object's save index (its behaviour's cIEdithLanguage::GetObjectSelector()->GetSaveIndex(), as 16 bits), or -1 for none.
void cTSObjectFolder::WriteObjectRef(void *stream, void **object)
{
    uint32_t value = 0xffffffff;
    if (*object) {
        if (cIGZUnknown *primitives = static_cast<cITSBehavior *>(*object)->GetPrimitives())
            value = As<cITSObjectSelector>(As<ifaces::cIEdithLanguage>(primitives)->GetObjectSelector())->GetSaveIndex();
    }
    static_cast<cIGZOStream *>(stream)->SetSint16(static_cast<int16_t>(value));
}

// Reads an object reference: before version 0x2f an object id (FindObject), from 0x2f on a 16-bit save index.
void cTSObjectFolder::ReadObjectRef(void *stream, void **out)
{
    auto *in = static_cast<cIGZIStream *>(stream);
    const uint32_t *version = in->GetOwner()->AsUint32Ref();
    if (*version < 0x2f) {
        uint32_t id = 0; // a failed read finds no object
        in->GetUint32(&id);
        void *object = static_cast<cITSObjectFolder *>(this)->FindObject(id);
        *out = object ? As<cITSObjectSelector>(object)->GetBehavior() : nullptr;
        return;
    }
    int16_t index = 0; // a failed read is no reference
    in->GetSint16(&index);
    *out = nullptr;
    if (index <= 0 || static_cast<uint32_t>(index) >= mSaveIndex.size()) return;
    uint32_t id = mSaveIndex[index];
    void *object;
    auto it = mObjectsById.find(id);
    if (it != mObjectsById.end()) {
        object = it->second.Get();
    } else {
        if (!mGlobalIds) return;
        auto global = mGlobalIds->find(id);
        if (global == mGlobalIds->end()) return;
        object = global->second.Get();
    }
    if (!object) return;
    cITSObjectSelector *selector = As<cITSObjectSelector>(object);
    if (!selector->IsLoaded()) selector->SetKeepLoaded(true);
    *out = selector->GetBehavior();
}

void cTSObjectFolder::DetachObject(void *object)
{
    cITSObjectSelector *selector = As<cITSObjectSelector>(object);
    selector->SetBehavior(nullptr);
    selector->SetDefinition(nullptr);
    selector->SetCatalogResource(nullptr);
    selector->SetFunctionTable(nullptr);
}

// Gives an object its OBJD resource and a fresh behaviour (framework class 0x1b269450) built from its framework parts.
void cTSObjectFolder::AttachObjectResource(void *object)
{
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    cITSObjectSelector *selector = As<cITSObjectSelector>(object);
    // The instance id is sign-extended into the key (the original's movsx).
    int16_t instance = static_cast<int16_t>(selector->GetInstanceId());
    uint32_t group = selector->GetGroup();
    cGZPersistResourceKey key{kTypeObjd, group, static_cast<uint32_t>(static_cast<int32_t>(instance)), 0};
    LocalRef resource;
    catalog->GetResource(KeyWords(key), kResourceIid, &resource.p, 0, 0);
    if (!resource.p) return;
    selector->SetDefinition(static_cast<ifaces::cITSObjectDefinition *>(resource.p));
    LocalRef behavior;
    GZCOM()->GetClassObject(0x1b269450u, 0x7b269499u, &behavior.p);
    // The behaviour's Init (cITSBehavior slot 3): the object's GUID, its extra object, the folder's framework, then the source
    // and the object file references as the tree sources. Read in the original's order: the framework, 70, 67, 21, 28.
    auto *made = static_cast<cITSBehavior *>(behavior.p);
    cTSBehaviorSource *framework = Source(mFramework.Get());
    cTSBehaviorSource *fileRef = Source(selector->GetFileRef());
    cTSBehaviorSource *sourceRef = Source(selector->GetSourceFileRef());
    cIGZUnknown *extra = selector->GetExtra();
    int32_t guid = selector->GetGUID();
    made->Init(guid, extra, framework, sourceRef, fileRef);
    selector->SetBehavior(made);
    selector->SetFunctionTable(nullptr);
    if (selector->GetSourceFileRef()->GetPackedFileKind() == 1) LinkToContainer(object);
}

void cTSObjectFolder::ReloadObjectResource(void *object)
{
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    cITSObjectSelector *selector = As<cITSObjectSelector>(object);
    int16_t instance = static_cast<int16_t>(selector->GetInstanceId());
    uint32_t group = selector->GetGroup();
    cGZPersistResourceKey key{kTypeObjd, group, static_cast<uint32_t>(static_cast<int32_t>(instance)), 0};
    LocalRef resource;
    catalog->GetResource(KeyWords(key), kResourceIid, &resource.p, 0, 0);
    if (resource.p) selector->SetDefinition(static_cast<ifaces::cITSObjectDefinition *>(resource.p));
}

// Links an object in a container (data 9 is 2) to the container (data 0xcb's object, whose data 9 is 0x10).
void cTSObjectFolder::LinkToContainer(void *object)
{
    cITSObjectSelector *selector = As<cITSObjectSelector>(object);
    ifaces::cITSObjectDefinition *data = selector->GetDefinition();
    if (!data || data->GetField(9) != 2) return;
    void *container = static_cast<cITSObjectFolder *>(this)->FindObject(static_cast<uint32_t>(data->GetField(0xcb)));
    if (!container) return;
    cITSObjectSelector *containerSelector = As<cITSObjectSelector>(container);
    ifaces::cITSObjectDefinition *containerData = containerSelector->GetDefinition();
    if (!containerData || containerData->GetField(9) != 0x10) return;
    cITSBehavior *containerBehavior = containerSelector->GetBehavior();
    cITSBehavior *behavior = selector->GetBehavior();
    // The container's private tree source and group, read in the original's order.
    cTSBehaviorSource *source = containerBehavior->GetPrivateSource();
    uint32_t group = containerBehavior->GetPrivateGroup();
    behavior->SetPrivateSource(group, source);
    int32_t x = containerSelector->GetTreeCheckA();
    int32_t y = containerSelector->GetTreeCheckB();
    selector->SetTreeCheckA(x);
    selector->SetTreeCheckB(y);
}

// ---- cITSObjectFolder: start and stop ----

// Builds the lot's framework object (class 0x0b54e37d) in the "global" group, loads the global objects, makes the lot object
// (class 0x5b12bf90) when there is none, sets the game options from the settings and the memory, registers for the messages.
void cTSObjectFolder::Init()
{
    cRZString global(kGlobalText);
    uint32_t group = nTSWorld::PersistSystem()->GetGroupIdForPath(&global);
    cIGZCOM *framework = GZCOM();
    framework->GetClassObject(0x0b54e37du, 0xeb54e473u, mFramework.Reset());
    As<cITSObjectFileRef>(mFramework.Get())->Open(group, 4);
    As<cITSObjectFileRef>(mFramework.Get())->SetName(&global);
    {
        cRZString text;
        appinit::GetAppOptionText(0x2bd047c9, &text, 1, 0, 0xffffffff);
        SimSystem()->LoadBreakpoints(&text);
        static_cast<cITSObjectFolder *>(this)->LoadGlobals();
        if (!mLotObject.Get()) {
            cIGZCOM *director = GZCOM();
            director->GetClassObject(0x5b12bf90u, 0x5b12bf88u, mLotObject.Reset());
            uint32_t value = As<cITSObjectFileRef>(mFramework.Get())->GetGroup();
            As<cITSObjectSelector>(mLotObject.Get())->SetSource(&value, static_cast<cITSObjectFileRef *>(mFramework.Get()));
            As<cITSObjectSelector>(mLotObject.Get())->SetModelGroup(value);
        }
        ScopedRef settings{nullptr};
        if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(0x0ac1887eu, 0x4bb0d269u, &settings.mObject);
        gz::AnyBoolean preload(0);
        {
            GZServiceString name(kPreloadSettingText);
            Settings(settings.mObject)->GetPropertyValue(&name, static_cast<cIGZAny *>(&preload));
        }
        alignas(appbase::cRZVersion) uint8_t versionMemory[sizeof(appbase::cRZVersion)];
        appbase::cRZVersion &version = *reinterpret_cast<appbase::cRZVersion *>(versionMemory)->Construct();
        uint32_t total = 0, available = 0;
        version.GetMemory(&total, &available);
        if (!preload.mValue && total < 0x200) {
            SimSystem()->QueueResourcesOfType(kTypeTtab, 0);
        } else {
            SimSystem()->QueueResourcesOfType(kTypeTtab, 0);
            SimSystem()->QueueResourcesOfType(kTypeBhav, 0);
        }
        SimSystem()->QueueResourcesOfType(kTypeBcon, 0);
        mLoaded = true;
        mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this),
                                  nullptr);
        {
            StandardMessage message;
            message.Post(kMsgObjectsChanged);
        }
        version.Destruct();
        settings.ReleaseObject();
    }
}

void cTSObjectFolder::Shutdown()
{
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mRegistered = false;
    ReleaseLotScripts();
    SimSystem()->BehaviorNothing();
    ClearObjects();
    mFramework.Reset();
    mLoaded = false;
    StandardMessage message;
    message.Post(kMsgObjectsChanged);
}

void cTSObjectFolder::ReleaseLotScripts()
{
    if (mLoaded) mLotScripts.clear();
}

void cTSObjectFolder::DetachLinks(cITSObjectSelector *selector)
{
    selector->SetBehavior(nullptr);
    selector->SetExtra(nullptr);
    selector->SetDefinition(nullptr);
    selector->SetCatalogResource(nullptr);
    selector->SetFunctionTable(nullptr);
}

void cTSObjectFolder::DetachObjectFully(void *object)
{
    DetachLinks(As<cITSObjectSelector>(object));
    cITSObjectSelector *selector = As<cITSObjectSelector>(object);
    selector->SetTreeTable(nullptr);
    if (static_cast<int32_t>(selector->GetPortalIndex()) != -1)
        DetachLinks(As<cITSObjectSelector>(mPortals[selector->GetPortalIndex()].Get()));
}

void cTSObjectFolder::ClearObjects()
{
    for (uint32_t i = 0; i < mObjects.size(); ++i) DetachObjectFully(mObjects[i].Get());
    mObjects.clear();
    mObjectsById.clear();
    for (uint32_t i = 0; i < mPortals.size(); ++i) DetachLinks(As<cITSObjectSelector>(mPortals[i].Get()));
    mPortals.clear();
    DetachLinks(As<cITSObjectSelector>(mLotObject.Get()));
    mLotObject.Reset();
    mGlobals = nullptr;
    mGlobalIds = nullptr;
    for (auto &entry : mGroupObjects) {
        for (uint32_t i = 0; i < entry.second.size(); ++i) DetachLinks(As<cITSObjectSelector>(entry.second[i].Get()));
        entry.second.clear();
    }
    mGroupObjects.clear();
    mGroupIds.clear();
}

// ---- cITSObjectFolder: lookups ----

uint32_t cTSObjectFolder::GetSelectedGlobalValue()
{
    if (!mLoaded) return 0;
    for (auto &object : *mGlobals)
        if (As<cITSObjectSelector>(object.Get())->IsPortalType())
            return std::bit_cast<uint32_t>(As<cITSObjectSelector>(object.Get())->GetBehavior()->GetSemiGlobalSource()); // answered as a word
    return 0;
}

int32_t cTSObjectFolder::GetObjectCount() { return mLoaded ? static_cast<int32_t>(mObjects.size()) : 0; }

int32_t cTSObjectFolder::GetAllObjectCount()
{
    if (!mLoaded) return 0;
    uint32_t globals = mGlobals ? static_cast<uint32_t>(mGlobals->size()) : 0;
    return static_cast<int32_t>(mObjects.size() + globals);
}

int32_t cTSObjectFolder::GetPortalCount() { return static_cast<int32_t>(mPortals.size()); }

void *cTSObjectFolder::GetObjectAt(int32_t index)
{
    if (!mLoaded || index < 0) return nullptr;
    uint32_t i = static_cast<uint32_t>(index);
    uint32_t count = static_cast<uint32_t>(mObjects.size());
    if (i < count) return mObjects[i].Get();
    if (!mGlobals || i >= count + mGlobals->size()) return nullptr;
    return (*mGlobals)[i - count].Get();
}

void *cTSObjectFolder::FindObject(uint32_t id)
{
    if (!mLoaded && !mImporting && !mLoadingGlobals) return nullptr;
    auto it = mObjectsById.find(id);
    if (it != mObjectsById.end()) return it->second.Get();
    if (!mGlobalIds) return nullptr;
    return FindIn(*mGlobalIds, id);
}

void *cTSObjectFolder::FindObjectByObjectId(int32_t id)
{
    if (!mLoaded) return nullptr;
    for (uint32_t i = 0; i < mObjects.size(); ++i)
        if (reinterpret_cast<uintptr_t>(As<cITSObjectSelector>(mObjects[i].Get())->GetBehavior()) == static_cast<uint32_t>(id)) return mObjects[i].Get();
    if (!mGlobals) return nullptr;
    for (uint32_t i = 0; i < mGlobals->size(); ++i)
        if (reinterpret_cast<uintptr_t>(As<cITSObjectSelector>((*mGlobals)[i].Get())->GetBehavior()) == static_cast<uint32_t>(id)) return (*mGlobals)[i].Get();
    return nullptr;
}

void *cTSObjectFolder::FindObjectByName(const char *name)
{
    if (!mLoaded) return nullptr;
    for (uint32_t i = 0; i < mObjects.size(); ++i) {
        void *object = mObjects[i].Get();
        if (_stricmp(As<cITSObjectSelector>(object)->GetNameText(), name) == 0) return object;
    }
    if (!mGlobals) return nullptr;
    for (uint32_t i = 0; i < mGlobals->size(); ++i) {
        void *object = (*mGlobals)[i].Get();
        if (_stricmp(As<cITSObjectSelector>(object)->GetNameText(), name) == 0) return object;
    }
    return nullptr;
}

void *cTSObjectFolder::FindObjectBySaveIndex(int32_t index)
{
    if (!mLoaded || index <= 0 || static_cast<uint32_t>(index) >= mSaveIndex.size()) return nullptr;
    uint32_t id = mSaveIndex[index];
    auto it = mObjectsById.find(id);
    if (it != mObjectsById.end()) return it->second.Get();
    if (!mGlobalIds) return nullptr;
    return FindIn(*mGlobalIds, id);
}

void *cTSObjectFolder::GetLotObject() { return mLoaded ? mLotObject.Get() : nullptr; }

void *cTSObjectFolder::GetPortalAt(uint32_t index)
{
    if (!mLoaded || index >= mPortals.size()) return nullptr;
    return mPortals[index].Get();
}

// The object contained in `object` (a multi-tile one) whose data matches: data 10 the container's group, 0xb the
// container's tile at (x, y), 0x38 `slot`.
void *cTSObjectFolder::FindContainedAt(void *object, int32_t x, int32_t y, int32_t slot)
{
    if (!mLoaded || x < 0 || y < 0) return nullptr;
    ifaces::cITSObjectDefinition *data = As<cITSObjectSelector>(object)->GetDefinition();
    if (data->IsSingleTile()) return nullptr;
    uint16_t group = static_cast<uint16_t>(data->GetField(10));
    uint16_t tile = static_cast<uint16_t>(data->MakeMultiTileSubIndex(x, y));
    cITSObjectFolder *face = this;
    for (int32_t i = 0; i < face->GetAllObjectCount(); ++i) {
        void *other = face->GetObjectAt(static_cast<int16_t>(i));
        if (!As<cITSObjectSelector>(other)->IsSameGroup(As<cITSObjectSelector>(object))) continue;
        ifaces::cITSObjectDefinition *otherData = As<cITSObjectSelector>(other)->GetDefinition();
        if (otherData->GetField(10) != static_cast<int16_t>(group)) continue;
        if (otherData->GetField(0xb) != static_cast<int16_t>(tile)) continue;
        if (otherData->GetField(0x38) == slot) return other;
    }
    return nullptr;
}

// The lead member of a multi-tile object (data 0x3f set), else FindContainedAt(object, 0, 0, 0).
void *cTSObjectFolder::FindLeadContained(void *object)
{
    if (!mLoaded) return nullptr;
    ifaces::cITSObjectDefinition *data = As<cITSObjectSelector>(object)->GetDefinition();
    if (data->IsSingleTile()) return nullptr;
    uint16_t group = static_cast<uint16_t>(data->GetField(10));
    cITSObjectFolder *face = this;
    for (int32_t i = 0; i < face->GetAllObjectCount(); ++i) {
        void *other = face->GetObjectAt(static_cast<int16_t>(i));
        if (!As<cITSObjectSelector>(other)->IsSameGroup(As<cITSObjectSelector>(object))) continue;
        ifaces::cITSObjectDefinition *otherData = As<cITSObjectSelector>(other)->GetDefinition();
        if (otherData->GetField(10) != static_cast<int16_t>(group)) continue;
        if (otherData->GetField(0x3f) != 0) return other;
    }
    return face->FindContainedAt(object, 0, 0, 0);
}

void *cTSObjectFolder::FindFirstMultitileMember(void *object)
{
    if (!mLoaded) return nullptr;
    ifaces::cITSObjectDefinition *data = As<cITSObjectSelector>(object)->GetDefinition();
    if (data->IsSingleTile()) return object;
    uint16_t group = static_cast<uint16_t>(data->GetField(10));
    cITSObjectFolder *face = this;
    for (int32_t i = 0; i < face->GetAllObjectCount(); ++i) {
        void *other = face->GetObjectAt(i);
        if (!As<cITSObjectSelector>(other)->IsSameGroup(As<cITSObjectSelector>(object))) continue;
        ifaces::cITSObjectDefinition *otherData = As<cITSObjectSelector>(other)->GetDefinition();
        // The original asks these twice and discards the first answers.
        otherData->IsMultiTileLead();
        otherData->GetField(10);
        if (otherData->GetField(10) != static_cast<int16_t>(group)) continue;
        if (otherData->IsMultiTileLead()) return other;
    }
    return nullptr;
}

void *cTSObjectFolder::FindNthMultitileMember(void *object, int32_t n)
{
    if (!mLoaded) return nullptr;
    ifaces::cITSObjectDefinition *data = As<cITSObjectSelector>(object)->GetDefinition();
    if (data->IsSingleTile()) return nullptr;
    uint16_t group = static_cast<uint16_t>(data->GetField(10));
    cITSObjectFolder *face = this;
    for (int32_t i = 0; i < face->GetAllObjectCount(); ++i) {
        void *other = face->GetObjectAt(static_cast<int16_t>(i));
        if (!As<cITSObjectSelector>(other)->IsSameGroup(As<cITSObjectSelector>(object))) continue;
        ifaces::cITSObjectDefinition *otherData = As<cITSObjectSelector>(other)->GetDefinition();
        if (otherData->GetField(10) != static_cast<int16_t>(group)) continue;
        if (otherData->IsMultiTileLead()) continue;
        if (n == 0) return other;
        --n;
    }
    return nullptr;
}

// ---- cITSObjectFolder: loading ----

// Drops the cached resources, then loads every global object: the GLOB records name the neighbourhoods (0x4d8850), and each
// OBJD record is loaded (0x4d76a0) under its neighbourhood's name; the custom objects (0x4cfc20) and the import (0x4d5d00) too.
void cTSObjectFolder::LoadGlobals()
{
    if (!mCachedResources.empty()) {
        cIGZPersistResourceManager *resources = ResourceManager(nTSWorld::PersistSystem());
        for (const FolderRef &segment : mCachedResources)
            if (segment.Get()) resources->RemoveSegment(Segment(segment.Get()));
        mCachedResources.clear();
    }
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    cIGZPersistResourceManager *resources = ResourceManager(catalog);
    FolderNameMap namesByGroup;  // the GLOB record's group -> neighbourhood name
    FolderNameMap namesByNameId; // the name's group id -> neighbourhood name
    {
        cIGZPersistResourceKeyList globs;
        resources->GetResourceKeyListOfType(&globs, kTypeGlob);
        cRZString name;
        for (const cGZPersistResourceKey &key : globs) {
            uint32_t group = key.group;
            if (!ReadGlobalName(group, key.instance, &name)) continue;
            uint32_t nameId = catalog->GetGroupIdForPath(&name);
            FolderName &byId = namesByNameId[nameId];
            if (&byId.s.mString != &name.mString) byId.s.mString.assign(name.mString.data(), name.mString.size());
            FolderName &byGroup = namesByGroup[group];
            if (&byGroup.s.mString != &name.mString) byGroup.s.mString.swap(name.mString);
        }
    }
    cIGZPersistResourceKeyList objects;
    uint32_t count = resources->GetResourceKeyListOfType(&objects, kTypeObjd);
    // The original also asks SkipInterval (0x4d3980) for a stride and skips every stride-th object; it answers 0 on every
    // path, so no object is ever skipped and the stride loop is left out.
    bool any = false;
    ScopedRef settings{nullptr};
    if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(0x0ac1887eu, 0x4bb0d269u, &settings.mObject);
    gz::AnyBoolean disableCustom(0);
    {
        GZServiceString name(kCustomSettingText);
        Settings(settings.mObject)->GetPropertyValue(&name, static_cast<cIGZAny *>(&disableCustom));
    }
    LoadCustom(disableCustom.mValue != 0, &namesByNameId);
    for (uint32_t i = 0; static_cast<int32_t>(count) > 0 && i < count; ++i) {
        uint32_t group = objects.data()[i].group;
        auto it = namesByGroup.find(group);
        const char *name = it != namesByGroup.end() ? it->second.s.Data() : nullptr;
        any |= LoadObject(objects.data()[i].group, static_cast<uint16_t>(objects.data()[i].instance), nullptr, true, name);
    }
    any |= ImportPackages() != 0;
    if (any) {
        StandardMessage message;
        message.Post(kMsgObjectsChanged);
    }
    settings.ReleaseObject();
}

// Loads the OBJD records of one group (the catalogue's slot 36); the loaded objects join `loaded` when it is given.
bool cTSObjectFolder::LoadGroupObjects(uint32_t group, FolderObjectSet *loaded, bool notify)
{
    cIGZPersistResourceKeyList keys;
    uint32_t count = nTSWorld::PersistSystem()->ListKeys(&keys, group, kTypeObjd);
    bool any = false;
    for (uint32_t i = 0; i < count; ++i) {
        LocalRef object;
        any |= LoadObject(keys.data()[i].group, static_cast<uint16_t>(keys.data()[i].instance), &object.p, false, nullptr);
        if (object.p && loaded) loaded->insert(object.p);
    }
    if (any && notify) {
        StandardMessage message;
        message.Post(kMsgObjectsChanged);
    }
    return true;
}

// Loads the OBJD records of a package (its slot 19 through a type filter).
bool cTSObjectFolder::LoadPackageObjects(void *package, FolderObjectSet *loaded)
{
    if (!package) return false;
    bool any = false;
    cIGZPersistResourceKeyList keys;
    cRZAutoRefCount<cGZPersistResourceKeyFilterByType> filter(new cGZPersistResourceKeyFilterByType(kTypeObjd));
    Segment(package)->GetResourceKeyList(&keys, filter.Get());
    int32_t count = static_cast<int32_t>(keys.size());
    if (count > 0) {
        for (int32_t i = 0; i < count; ++i) {
            LocalRef object;
            bool loadedOne =
                LoadObject(keys.data()[i].group, static_cast<uint16_t>(keys.data()[i].instance), &object.p, false, nullptr);
            if (loadedOne && object.p) {
                any = true;
                if (loaded) loaded->insert(object.p);
            }
        }
        if (any) {
            StandardMessage message;
            message.Post(kMsgObjectsChanged);
        }
    }
    return true;
}

// Takes an object out of the folder (the lot's or the global list and the id maps), tells the server, drops its resource.
bool cTSObjectFolder::RemoveObject(void *object)
{
    if (!mLoaded && !mImporting && !mLoadingGlobals) return false;
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    FolderRef held;
    uint32_t id;
    auto it = mObjects.begin();
    for (; it != mObjects.end(); ++it)
        if (it->Get() == object) break;
    if (it != mObjects.end()) {
        id = As<cITSObjectSelector>(object)->GetGUID();
        held = *it;
        mObjects.erase(it);
    } else {
        auto global = mGlobals->begin();
        for (;; ++global) {
            if (global == mGlobals->end()) return false;
            if (global->Get() == object) break;
        }
        id = As<cITSObjectSelector>(object)->GetGUID();
        held = *global;
        mGlobals->erase(global);
    }
    auto byId = mObjectsById.find(id);
    if (byId != mObjectsById.end()) mObjectsById.erase(byId);
    if (mGlobalIds) {
        auto globalId = mGlobalIds->find(id);
        if (globalId != mGlobalIds->end()) mGlobalIds->erase(globalId);
    }
    if (!mImporting && !mLoadingGlobals) {
        StandardMessage message;
        message.Post(kMsgObjectRemoved, id);
        message.Post(kMsgObjectsChanged, 0);
    }
    cIGZPersistResource *resource = As<cITSObjectSelector>(object)->GetPersistResource();
    ResourceManager(catalog)->ForgetResource(resource->GetKey());
    DetachObjectFully(held.Get());
    return true;
}

// Unloads an object's resources (behaviour slot 28, framework parts Unload(1)) and the lot framework's.
void cTSObjectFolder::UnloadObjectResources(void *object)
{
    if (!object) return;
    StandardMessage message;
    message.Post(kMsgResourcesUnloaded, 0);
    SimSystem()->BehaviorNothing();
    if (mFramework.Get()) {
        if (mLotObject.Get() && As<cITSObjectSelector>(mLotObject.Get())->GetBehavior()) As<cITSObjectSelector>(mLotObject.Get())->GetBehavior()->Nothing28();
        As<cITSObjectFileRef>(mFramework.Get())->Close(1);
    }
    if (cITSBehavior *behavior = As<cITSObjectSelector>(object)->GetBehavior()) {
        behavior->Nothing28();
        if (auto *part = As<cITSObjectSelector>(object)->GetSourceFileRef()) part->Close(1);
        if (auto *part = As<cITSObjectSelector>(object)->GetFileRef()) part->Close(1);
    }
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    catalog->AgeCaches();
    ResourceManager(catalog)->FlushSegments();
}

void cTSObjectFolder::ReloadObjectResources(void *object)
{
    if (!object) return;
    cRZString text;
    appinit::GetAppOptionText(0x2bd047c9, &text, 1, 0, 0xffffffff);
    SimSystem()->LoadBreakpoints(&text);
    if (mFramework.Get()) {
        As<cITSObjectFileRef>(mFramework.Get())->Reopen();
        if (mLotObject.Get() && As<cITSObjectSelector>(mLotObject.Get())->GetBehavior()) As<cITSObjectSelector>(mLotObject.Get())->GetBehavior()->ApplyAllBreakpoints();
    }
    As<cITSObjectSelector>(object)->Unload();
    if (auto *part = As<cITSObjectSelector>(object)->GetSourceFileRef()) part->Reopen();
    if (auto *part = As<cITSObjectSelector>(object)->GetFileRef()) part->Reopen();
    if (cITSBehavior *behavior = As<cITSObjectSelector>(object)->GetBehavior()) behavior->ApplyAllBreakpoints();
    ReloadObjectResource(object);
    StandardMessage message;
    message.Post(kMsgResourcesReloaded, 0);
}

void cTSObjectFolder::UnloadAllResources()
{
    if (!mLoaded) return;
    StandardMessage message;
    message.Post(kMsgResourcesUnloaded, 0);
    SimSystem()->BehaviorNothing();
    if (mFramework.Get()) {
        if (mLotObject.Get() && As<cITSObjectSelector>(mLotObject.Get())->GetBehavior()) As<cITSObjectSelector>(mLotObject.Get())->GetBehavior()->Nothing28();
        As<cITSObjectFileRef>(mFramework.Get())->Close(1);
    }
    for (auto &entry : mObjects) {
        if (cITSBehavior *behavior = As<cITSObjectSelector>(entry.Get())->GetBehavior()) behavior->Nothing28();
        if (auto *part = As<cITSObjectSelector>(entry.Get())->GetSourceFileRef()) part->Close(1);
        if (auto *part = As<cITSObjectSelector>(entry.Get())->GetFileRef()) part->Close(1);
    }
    for (auto &entry : mPortals) {
        if (cITSBehavior *behavior = As<cITSObjectSelector>(entry.Get())->GetBehavior()) behavior->Nothing28();
        if (auto *part = As<cITSObjectSelector>(entry.Get())->GetSourceFileRef()) part->Close(1);
    }
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    catalog->AgeCaches();
    ResourceManager(catalog)->FlushSegments();
}

void cTSObjectFolder::ReloadAllResources()
{
    if (!mLoaded) return;
    nTSWorld::PersistSystem()->OpenContentPaths(0xf);
    cRZString text;
    appinit::GetAppOptionText(0x2bd047c9, &text, 1, 0, 0xffffffff);
    SimSystem()->LoadBreakpoints(&text);
    if (mFramework.Get()) {
        As<cITSObjectFileRef>(mFramework.Get())->Reopen();
        if (mLotObject.Get() && As<cITSObjectSelector>(mLotObject.Get())->GetBehavior()) As<cITSObjectSelector>(mLotObject.Get())->GetBehavior()->ApplyAllBreakpoints();
    }
    for (auto &entry : mObjects) {
        void *object = entry.Get();
        if (!object) continue;
        As<cITSObjectSelector>(object)->Unload();
        if (auto *part = As<cITSObjectSelector>(object)->GetSourceFileRef()) part->Reopen();
        if (auto *part = As<cITSObjectSelector>(object)->GetFileRef()) part->Reopen();
        if (cITSBehavior *behavior = As<cITSObjectSelector>(object)->GetBehavior()) behavior->ApplyAllBreakpoints();
        ReloadObjectResource(object);
    }
    for (auto &entry : mPortals) {
        void *object = entry.Get();
        if (!object) continue;
        As<cITSObjectSelector>(object)->Unload();
        if (auto *part = As<cITSObjectSelector>(object)->GetSourceFileRef()) part->Reopen();
        if (cITSBehavior *behavior = As<cITSObjectSelector>(object)->GetBehavior()) behavior->ApplyAllBreakpoints();
    }
    StandardMessage message;
    message.Post(kMsgResourcesReloaded, 0);
}

// ---- cITSObjectFolder: the save table ----

// Reads the lot's save table: the objects' save indices cleared, the lot scripts dropped, the package's GUID translation read
// in, the table read (catalogue slot 73), then the save index rebuilt from the objects' indices.
void cTSObjectFolder::ReadSaveTable(void *package)
{
    if (!mLoaded) return;
    for (auto &entry : mObjects) As<cITSObjectSelector>(entry.Get())->SetSaveIndex(0u);
    for (auto &entry : *mGlobals) As<cITSObjectSelector>(entry.Get())->SetSaveIndex(0u);
    ReleaseLotScripts();
    LocalRef translation(NewGuidTranslation());
    static_cast<GUIDTranslation *>(translation.p)->ReadFrom(static_cast<cITSObjectFileRef *>(package));
    {
        ObjectSaveTypeTable table(this, &mLotScripts, static_cast<GUIDTranslation *>(translation.p));
        nTSWorld::PersistSystem()->ReadResourceFromSegment(&table, package, 0, 0);
        mSaveIndex.clear();
        mSaveIndex.push_back(0);
        auto record = [this](void *object) {
            int16_t index = static_cast<int16_t>(As<cITSObjectSelector>(object)->GetSaveIndex());
            if (index <= 0) return;
            while (static_cast<uint32_t>(index) >= mSaveIndex.size()) mSaveIndex.push_back(0);
            uint32_t *slot = &mSaveIndex[index];
            *slot = As<cITSObjectSelector>(object)->GetGUID();
        };
        for (auto &entry : mObjects) record(entry.Get());
        for (auto &entry : *mGlobals) record(entry.Get());
    }
}

// Writes the lot's save table: every object to be saved (slot 63) gets the next save index, the others 0.
void cTSObjectFolder::WriteSaveTable(void *package)
{
    if (!mLoaded) return;
    ReleaseLotScripts();
    uint32_t next = 1;
    mSaveIndex.push_back(0);
    auto number = [this, &next](void *object) {
        if (As<cITSObjectSelector>(object)->IsLoaded()) {
            As<cITSObjectSelector>(object)->SetSaveIndex(static_cast<uint16_t>(next));
            ++next;
            mSaveIndex.push_back(As<cITSObjectSelector>(object)->GetGUID());
        } else {
            As<cITSObjectSelector>(object)->SetSaveIndex(0u);
        }
    };
    for (auto &entry : mObjects) number(entry.Get());
    for (auto &entry : *mGlobals) number(entry.Get());
    LocalRef translation(NewGuidTranslation());
    ObjectSaveTypeTable table(this, &mLotScripts, static_cast<GUIDTranslation *>(translation.p));
    nTSWorld::PersistSystem()->WriteResourceToFileRef(&table, package, 0);
}

void cTSObjectFolder::ClearSaveIndices()
{
    mSaveIndex.clear();
    for (auto &entry : mObjects) As<cITSObjectSelector>(entry.Get())->SetSaveIndex(0u);
    for (auto &entry : *mGlobals) As<cITSObjectSelector>(entry.Get())->SetSaveIndex(0u);
}

bool cTSObjectFolder::AnyLotScriptBusy()
{
    if (!mLoaded) return false;
    for (auto &script : mLotScripts)
        if (As<ifaces::cITSMissingObject>(script.Get())->GetObjectType() != 2) return true;
    return false;
}

void *cTSObjectFolder::FindLotScript(int32_t id)
{
    if (!mLoaded) return nullptr;
    for (auto &script : mLotScripts)
        if (script.Get() && As<ifaces::cITSMissingObject>(script.Get())->GetSaveIndex() == id) return script.Get();
    return nullptr;
}

// ---- cITSObjectFolder: the special objects ----

void *cTSObjectFolder::FindObject37() { return static_cast<cITSObjectFolder *>(this)->FindObject(0x3c08965f); }
void *cTSObjectFolder::FindObject38() { return static_cast<cITSObjectFolder *>(this)->FindObject(0x7fd96b54); }
void *cTSObjectFolder::FindObject39() { return static_cast<cITSObjectFolder *>(this)->FindObject(0x4c859106); }
void *cTSObjectFolder::FindObject40() { return static_cast<cITSObjectFolder *>(this)->FindObject(0xacc53dff); }
void *cTSObjectFolder::FindObject41() { return static_cast<cITSObjectFolder *>(this)->FindObject(0xec85f0f3); }
void *cTSObjectFolder::FindObject42() { return static_cast<cITSObjectFolder *>(this)->FindObject(0x7fd96b54); }
void *cTSObjectFolder::FindObject44() { return static_cast<cITSObjectFolder *>(this)->FindObject(0x7c4); }
void *cTSObjectFolder::FindObject45() { return static_cast<cITSObjectFolder *>(this)->FindObject(0xecfedb37); }
void *cTSObjectFolder::FindObject46() { return static_cast<cITSObjectFolder *>(this)->FindObject(0xb21ada68); }
void *cTSObjectFolder::FindObject47() { return static_cast<cITSObjectFolder *>(this)->FindObject(0x532fb5a1); }
void *cTSObjectFolder::FindObject48() { return static_cast<cITSObjectFolder *>(this)->FindObject(0x6cd4a8bc); }

bool cTSObjectFolder::IsObject39To41(void *object)
{
    cITSObjectFolder *face = this;
    if (object == face->FindObject39()) return true;
    if (object == face->FindObject40()) return true;
    return object == face->FindObject41();
}

bool cTSObjectFolder::IsObject44Or45(void *object)
{
    cITSObjectFolder *face = this;
    return object == face->FindObject44() || object == face->FindObject45();
}

bool cTSObjectFolder::IsObject46(void *object) { return object == static_cast<cITSObjectFolder *>(this)->FindObject46(); }
bool cTSObjectFolder::IsObject48(void *object) { return object == static_cast<cITSObjectFolder *>(this)->FindObject48(); }

// ---- cITSObjectFolder: import and copies ----

// Imports a lot's objects into new packages under `directory`: for every package of the lot object's group (catalogue slot 48)
// that is not a lot script (0x856c8cf7) a package is opened (catalogue slot 22) named `name` plus the source's suffix (or a copy
// number), and every record of the group is copied over with group -1: TREE and OBJD records are rewritten (OBJD: its name,
// owner and container data), the rest copied by the catalogue (slot 37). Returns whether *out was filled (the last package
// without a suffix answers `riid`); false when a package cannot be made or a record cannot be read.
bool cTSObjectFolder::ImportLotObjects(uint32_t riid, void **out, uint32_t packageArg, void *lotObject, cIGZString *directory,
                                       cIGZString *name, cIGZString *displayName, bool touchPackage, bool keepContainer,
                                       uint32_t owner)
{
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    uint32_t directoryLength = directory->Strlen(); // the length first, then the text
    cRZString path(directory->Data(), directoryLength);
    cRZFileName::NormaliseSeparators(&path, '\\');
    catalog->GetGroupIdForPath(name);
    uint32_t group = As<cITSObjectSelector>(lotObject)->GetGroup();
    uint32_t treeOwner = owner;
    if (!owner) {
        DefaultOwner(&owner);
        treeOwner = owner;
    }
    folders::EnsureDirectory(&path); // 0x1c5031, ours (lane LY)
    ServiceRefVector sources{};
    struct Freed {
        ServiceRefVector &v;
        ~Freed() { v.ReleaseAndFree(); }
    } freed{sources};
    catalog->GetSegmentsForGroup(group, &sources);
    uint32_t copyNumber = 0;
    void **end = sources.mLast;
    for (void **source = sources.mFirst; source != end; ++source) {
        void *sourcePackage = *source;
        LocalRef script;
        if (static_cast<cIGZUnknown *>(sourcePackage)->QueryInterface(cIGZPersistDBSegmentDirectoryFiles::kIid, &script.p)) continue;
        cRZString suffix;
        cRZString fileName;
        Segment(sourcePackage)->GetPath(fileName);
        cRZFileName parts(fileName);
        int32_t at = NamePart(parts)->Find(kSuffixSeparatorText, 0, true);
        if (at != -1) {
            alignas(cRZString) uint8_t tail[sizeof(cRZString)];
            cRZString *rest = Sub(*NamePart(parts)).Mid(reinterpret_cast<cRZString *>(tail), static_cast<uint32_t>(at), 0xffffffffu);
            if (&suffix.mString != &rest->mString) suffix.mString.assign(rest->mString.data(), rest->mString.size());
            rest->Destruct();
        } else if (copyNumber) {
            suffix.Sprintf(kCopyNumberFormat, copyNumber);
            ++copyNumber;
        } else {
            copyNumber = 1;
        }
        LocalRef package;
        uint32_t nameLength = name->Strlen();
        cRZString packageName(name->Data(), nameLength);
        packageName.mString.append(suffix.mString.data(), suffix.mString.size());
        package.Reset();
        // The generated view of the catalogue spells out OpenSegment's out-parameter; the answer is its low byte.
        if (!static_cast<uint8_t>(As<ifaces::cITSPersistSystem>(catalog)->OpenSegment(kPackageType, &package.p, packageArg,
                                                                                      &path, &packageName, 1, 1)))
            return false;
        auto *packageDb = static_cast<cITSPersistDBSegment *>(package.p);
        if (touchPackage) {
            LocalRef edit;
            if (packageDb->QueryInterface(cITSPersistDBSegmentWithRollback::kIid, &edit.p)) {
                auto *rollback = static_cast<cITSPersistDBSegmentWithRollback *>(edit.p);
                rollback->BeginRollback();
                rollback->SetDeleteIfEmptyOnRollback(true);
            }
        }
        cIGZPersistResourceKeyList keys;
        Segment(sourcePackage)->GetResourceKeyList(&keys, nullptr);
        LocalRef sourceDb;
        static_cast<cIGZUnknown *>(sourcePackage)->QueryInterface(kPackageType, &sourceDb.p);
        LocalRef record;
        int32_t count = static_cast<int32_t>(keys.size());
        for (int32_t i = 0; i < count; ++i) {
            cGZPersistResourceKey *key = &keys.data()[i];
            if (key->group != group || key->type == kTypeFern) continue;
            cGZPersistResourceKey target{};
            cGZPersistResourceKey renamed = *key;
            renamed.group = 0xffffffff;
            packageDb->MapKeyOnLoad(&renamed, &target);
            if (key->type == kTypeTree) {
                cIGZPersistResourceManager *resources = ResourceManager(catalog);
                if (resources->GetPrivateResource(*key, kPersistIid, record.Reset(), 0, 0)) {
                    auto *persistent = static_cast<cIGZPersistResource *>(record.p);
                    persistent->SetKey(target);
                    LocalRef tree;
                    if (!persistent->QueryInterface(0xeda4decdu, &tree.p)) return false;
                    As<ifaces::cITSTreeResource>(tree.p)->SetOwner(treeOwner);
                    persistent->SetKey(target);
                    void *segment = packageDb->GetPersistDBSegment();
                    catalog->SaveResource(record.p, segment);
                    continue;
                }
            } else if (key->type == kTypeObjd) {
                cIGZPersistResourceManager *resources = ResourceManager(catalog);
                if (!resources->GetPrivateResource(*key, kPersistIid, record.Reset(), 0, 0)) return false;
                auto *persistent = static_cast<cIGZPersistResource *>(record.p);
                persistent->SetKey(target);
                LocalRef object;
                if (!persistent->QueryInterface(kResourceIid, &object.p)) return false;
                ifaces::cITSObjectDefinition *definition = Definition(object.p);
                cRZString oldName;
                definition->GetName(&oldName);
                cRZString newName;
                newName = displayName ? *displayName : *name;
                if (definition->GetField(10) != 0) {
                    cRZString extra;
                    int32_t tile = definition->GetField(0xb);
                    if (tile != -1) {
                        cRZString tileText;
                        tileText.Sprintf(kTileFormat, tile / 256, tile & 0xff);
                        if (newName.Find(*tileText.AsInterface(), 0, true) == -1)
                            extra.mString.append(tileText.mString.data(), tileText.mString.size());
                    }
                    if (definition->GetField(0x3f) != 0) {
                        if (newName.Find(kLeadText, 0, false) == -1)
                            extra.mString.append(kLeadText, 7);
                    }
                    newName.mString.append(extra.mString.data(), extra.mString.size());
                }
                definition->SetName(&newName);
                if (keepContainer) definition->SetField(0xcb, definition->GetField(0xca));
                if (!owner) DefaultOwner(&owner);
                definition->SetField(0xca, static_cast<int32_t>(owner));
                definition->SetField(0xd0, static_cast<int32_t>(owner));
                owner = 0;
                FixObjectKind(definition);
                persistent->SetKey(target);
                void *segment = packageDb->GetPersistDBSegment();
                catalog->SaveResource(record.p, segment);
                continue;
            }
            void *segment = packageDb->GetPersistDBSegment();
            catalog->CopyResource(&keys.data()[i], sourcePackage, &target, segment);
        }
        Segment(packageDb->GetPersistDBSegment())->Flush();
        if (suffix.mString.empty()) packageDb->QueryInterface(riid, out);
    }
    return *out != nullptr;
}

// Adds a copy of an object's OBJD record (and its OBJf record) to the object's package under the next free instance, named
// `name`. False when the object has no record or package, or a record of the group already has that name.
bool cTSObjectFolder::AddLotObjectCopy(void *object, cIGZString *name)
{
    if (!object) return false;
    uint32_t nameLength = name->Strlen();
    cRZString text(name->Data(), nameLength);
    uint32_t group = As<cITSObjectSelector>(object)->GetGroup();
    int16_t instance = static_cast<int16_t>(As<cITSObjectSelector>(object)->GetInstanceId());
    cGZPersistResourceKey key{kTypeObjd, group, static_cast<uint32_t>(static_cast<int32_t>(instance)), 0};
    LocalRef resource;
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    cIGZPersistResourceManager *resources = ResourceManager(catalog);
    resources->GetPrivateResource(key, kResourceIid, resource.Reset(), 0, 0);
    if (!resource.p) return false;
    cRZAutoRefCount<ts::TypeGroupKeyFilter> filter(new ts::TypeGroupKeyFilter(kTypeObjd, group));
    LocalRef package;
    resources = ResourceManager(catalog);
    package.Reset();
    cIGZPersistDBSegment *segment = nullptr;
    resources->FindSegmentWithKey(key, &segment);
    package.p = segment;
    if (!package.p) return false;
    LocalRef other;
    cRZString otherName;
    cIGZPersistResourceKeyList keys;
    Segment(package.p)->GetResourceKeyList(&keys, filter.Get());
    uint32_t count = static_cast<uint32_t>(keys.size());
    uint32_t highest = 0;
    for (uint32_t i = 0; i < count; ++i) {
        if (keys.data()[i].instance > highest) highest = keys.data()[i].instance;
        other.Reset();
        catalog->GetResource(KeyWords(key), kResourceIid, &other.p, 0, 0);
        if (!other.p) continue;
        Definition(other.p)->GetName(&otherName);
        if (otherName.mString.size() == text.mString.size() &&
            std::memcmp(text.mString.data(), otherName.mString.data(), text.mString.size()) == 0)
            return false;
    }
    uint32_t newInstance = highest + 1;
    uint32_t owner = 0;
    DefaultOwner(&owner);
    ifaces::cITSObjectDefinition *definition = Definition(resource.p);
    definition->SetField(0xcb, definition->GetField(0xca));
    definition->SetField(0xca, static_cast<int32_t>(owner));
    FixObjectKind(definition);
    definition->SetName(&text);
    LocalRef record;
    if (!static_cast<cIGZUnknown *>(resource.p)->QueryInterface(kPersistIid, &record.p)) return false;
    cGZPersistResourceKey newKey{kTypeObjd, group, newInstance, 0};
    static_cast<cIGZPersistResource *>(record.p)->SetKey(newKey);
    if (!catalog->SaveResource(record.p, package.p)) return false;
    key.type = kTypeObjf;
    LocalRef functions;
    resources = ResourceManager(catalog);
    if (!resources->GetPrivateResource(key, kPersistIid, functions.Reset(), 0, 0)) return true;
    newKey.type = kTypeObjf;
    static_cast<cIGZPersistResource *>(functions.p)->SetKey(newKey);
    return catalog->SaveResource(functions.p, package.p) != 0;
}

// Asks every object's data 0x5a; for each that has one, a tag object (class 0x5a69d325) for (data 0xca, value) joins `list`.
void cTSObjectFolder::CollectTagged(void *list)
{
    cITSObjectFolder *face = this;
    int32_t count = face->GetAllObjectCount();
    for (int32_t i = 0; i < count; ++i) {
        void *object = face->GetObjectAt(i);
        if (!object) continue;
        ifaces::cITSObjectDefinition *data = As<cITSObjectSelector>(object)->GetDefinition();
        if (!data) continue;
        uint32_t value = static_cast<uint32_t>(data->GetField(0x5a));
        if (!value) continue;
        LocalRef tag;
        cIGZCOM *framework = GZCOM();
        framework->GetClassObject(0x5a69d325u, 0x5a69d324u, tag.Reset());
        uint32_t owner = static_cast<uint32_t>(data->GetField(0xca));
        static_cast<cIEdithObjectTypeAttribute *>(tag.p)->Init(owner, value);
        static_cast<cITSObjectTypeAttributeManager *>(list)->AddAttributes(
            reinterpret_cast<ifaces::cIEdithObjectTypeAttribute *>(tag.p));
    }
}

void cTSObjectFolder::CollectByAttribute(int32_t value, FolderObjectSet *out)
{
    out->clear();
    cITSObjectFolder *face = this;
    int32_t count = face->GetAllObjectCount();
    for (int32_t i = 0; i < count; ++i) {
        void *object = face->GetObjectAt(i);
        if (object && static_cast<int32_t>(As<cITSObjectSelector>(object)->GetModelGroup()) == value) out->insert(object);
    }
}

void cTSObjectFolder::GetPackageInfos(FolderPackageInfos *out)
{
    if (out != &mPackageInfos) out->assign(mPackageInfos.begin(), mPackageInfos.end());
}

// ---- cIGZMessageTarget2 ----

void cTSObjectFolder::SelectNeighborhoodFirstTime(const cRZString &name)
{
    cITSPersistSystem *catalog = nTSWorld::PersistSystem();
    std::set<uint32_t> emptyGroups;
    std::set<uint32_t> groups;
    cIGZCmdLine *options = RZFramework()->CommandLine();
    gz::AnyBoolean keepOpen(0);
    {
        GZServiceString settingName(kScanSettingText);
        ScopedRef settings{nullptr};
        if (cIGZFrameWork *service = RZFramework()) service->GetSystemService(0x0ac1887eu, 0x4bb0d269u, &settings.mObject);
        bool found = Settings(settings.mObject)->GetPropertyValue(&settingName, static_cast<cIGZAny *>(&keepOpen));
        settings.ReleaseObject();
        if (!found) keepOpen.mValue = 0;
    }
    if (TSGlobals()->TestingCheatsEnabled()) {
        cRZString option(kScanSettingText, 0x14);
        if (options->IsSwitchPresent(option)) keepOpen.mValue = 1;
    }
    cRZString directory;
    BuildNeighborhoodCharactersPath(name.AsInterface(), directory.AsInterface(), true, -1);
    FolderScan scan(&directory); // destroyed at the end, after the groups are loaded (0x4d318c)
    {
        {
            cRZString pattern(kPackagePatternText, 9);
            scan.Find(&pattern);
        }
        uint32_t count = scan.Count();
        for (uint32_t i = 0; i < count; ++i) {
            cRZString entry;
            scan.EntryPath(i, &entry);
            cRZFileName file(entry);
            cRZString fileName;
            fileName.mString.assign(file.GetName()->mString);
            alignas(cRZString) uint8_t pathStorage[sizeof(cRZString)];
            cRZString *path = file.GetDrivePath(reinterpret_cast<cRZString *>(pathStorage));
            struct PathGone {
                cRZString *p;
                ~PathGone() { p->Destruct(); }
            } pathGone{path};
            cRZFileName::NormaliseSeparators(path, '/');
            LocalRef package;
            catalog->OpenSegmentFromValues(kPackageType, &package.p, 1, path->Data(), fileName.Data(), 1, 1);
            if (!keepOpen.mValue) catalog->ReopenSegment(static_cast<cITSPersistDBSegment *>(package.p)->GetPersistDBSegment());
            uint32_t group = catalog->GetGroupIdForPath(&fileName);
            groups.insert(group);
        }
    }
    while (!groups.empty()) {
        uint32_t group = *groups.begin();
        groups.erase(groups.begin());
        FolderObjectSet loaded;
        static_cast<cITSObjectFolder *>(this)->LoadGroupObjects(group, &loaded, false);
        if (loaded.empty()) emptyGroups.insert(group);
    }
    while (!emptyGroups.empty()) {
        uint32_t group = *emptyGroups.begin();
        emptyGroups.erase(emptyGroups.begin());
        ServiceRefVector packages{};
        struct Freed {
            ServiceRefVector &v;
            ~Freed() { v.ReleaseAndFree(); }
        } freed{packages};
        catalog->GetSegmentsForGroup(group, &packages);
        for (void **it = packages.mFirst; it != packages.mLast; ++it) {
            cIGZPersistDBSegment *package = Segment(*it);
            cRZString path;
            package->GetPath(path);
            package->Close();
            package->Shutdown();
            ResourceManager(catalog)->RemoveSegment(package);
            if (PathAttributesMatch(path.AsInterface(), pathattr::kDirectory))
                RemoveDirectoryPath(&path, true);
            else
                PathDelete(path.AsInterface());
        }
    }
}

bool cTSObjectFolder::DoMessage(void *message)
{
    if (!message) return false;
    LocalRef standard;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(kMessage2Iid, &standard.p)) return false;
    auto *received = static_cast<cIGZMessage2Standard *>(standard.p);
    uint32_t type = received->GetType();
    switch (type) {
    case 0xc3: { // a neighbourhood was added: its (empty) entries
        LocalRef text;
        if (received->GetString(kStringIid, text.Reset())) {
            FolderName key(*static_cast<cIGZString *>(text.p));
            if (mGroupObjects.find(key) == mGroupObjects.end()) mGroupObjects.emplace(key, FolderObjects());
            if (mGroupIds.find(key) == mGroupIds.end()) mGroupIds.emplace(key, FolderIdMap());
        }
        return true;
    }
    case 0xb5: { // the catalogue changed: every global object gets its resource again, or leaves
        if (!received->HasData1() || received->GetData1() != 0 || !mGlobals) return true;
        cITSPersistSystem *catalog = nTSWorld::PersistSystem();
        std::list<void *> missing;
        for (auto &entry : *mGlobals) {
            void *object = entry.Get();
            if (!object) continue;
            LocalRef resource;
            int16_t instance = static_cast<int16_t>(As<cITSObjectSelector>(object)->GetInstanceId());
            uint32_t group = As<cITSObjectSelector>(object)->GetGroup();
            cGZPersistResourceKey key{kTypeObjd, group, static_cast<uint32_t>(static_cast<int32_t>(instance)), 0};
            resource.Reset();
            if (catalog->GetResource(KeyWords(key), kResourceIid, &resource.p, 0, 0))
                As<cITSObjectSelector>(object)->SetDefinition(static_cast<ifaces::cITSObjectDefinition *>(resource.p));
            else
                missing.push_back(object);
        }
        while (!missing.empty()) {
            void *object = missing.front();
            missing.pop_front();
            static_cast<cITSObjectFolder *>(this)->RemoveObject(object);
        }
        return true;
    }
    case 0xa2: { // a behaviour's object changed: objects that use it (slot 16, or slot 15 when set) get slot 31(0)
        LocalRef changed;
        cIGZUnknown *source = received->GetIGZUnknown();
        if (source->QueryInterface(0x7b269499u, changed.Reset())) {
            // The two loops ask the slot 16 values in opposite orders (0x4d26aa: the changed one first; 0x4d2739: the
            // object's behaviour first); slot 15 is asked the behaviour's first in both.
            auto *changedBehavior = static_cast<cITSBehavior *>(changed.p);
            auto sameSemiGlobalSource = [changedBehavior](cITSBehavior *behavior) {
                if (!behavior->GetSemiGlobalSource()) return false;
                cTSBehaviorSource *mine = behavior->GetSemiGlobalSource();
                return mine == changedBehavior->GetSemiGlobalSource();
            };
            for (auto &entry : mObjects) {
                cITSBehavior *behavior = As<cITSObjectSelector>(entry.Get())->GetBehavior();
                cTSBehaviorSource *theirs = changedBehavior->GetPrivateSource();
                if (behavior->GetPrivateSource() == theirs || sameSemiGlobalSource(behavior)) As<cITSObjectSelector>(entry.Get())->SetTreeTable(nullptr);
            }
            if (mGlobals) {
                for (size_t i = 0; i < mGlobals->size(); ++i) {
                    void *object = (*mGlobals)[i].Get();
                    cITSBehavior *behavior = As<cITSObjectSelector>(object)->GetBehavior();
                    cTSBehaviorSource *mine = behavior->GetPrivateSource();
                    if (mine == changedBehavior->GetPrivateSource() || sameSemiGlobalSource(behavior)) As<cITSObjectSelector>(object)->SetTreeTable(nullptr);
                }
            }
        }
        return true;
    }
    case 0xc4: { // a neighbourhood was removed: its global objects' resources dropped, its entries erased
        LocalRef text;
        if (received->GetString(kStringIid, text.Reset())) {
            cIGZPersistResourceManager *resources = ResourceManager(nTSWorld::PersistSystem());
            FolderName key(*static_cast<cIGZString *>(text.p));
            auto it = mGroupObjects.find(key);
            if (it != mGroupObjects.end()) {
                for (auto &entry : it->second) {
                    void *object = entry.Get();
                    if (!object) continue;
                    cIGZPersistResource *resource = As<cITSObjectSelector>(object)->GetPersistResource();
                    resources->ForgetResource(resource->GetKey());
                }
                mGroupObjects.erase(it);
            }
            auto ids = mGroupIds.find(key);
            if (ids != mGroupIds.end()) mGroupIds.erase(ids);
        }
        return true;
    }
    case 0xc5: { // a neighbourhood was selected: its globals become current (loaded on first use)
        LocalRef text;
        if (!received->GetString(kStringIid, &text.p)) return true;
        FolderName key(*static_cast<cIGZString *>(text.p));
        mGlobals = &mGroupObjects.find(key)->second;
        mGlobalIds = &mGroupIds.find(key)->second;
        if (mGlobalIds->size() == 0) SelectNeighborhoodFirstTime(key.s);
        StandardMessage notice;
        notice.Post(kMsgObjectsChanged);
        return true;
    }
    case 0x7c26430f: { // a framework object went away: objects that reference it lose their links
        LocalRef gone;
        cIGZUnknown *source = received->GetIGZUnknown();
        if (source->QueryInterface(cITSObjectFileRef::kIid, gone.Reset())) {
            auto uses = [&gone](void *object) {
                cITSBehavior *behavior = As<cITSObjectSelector>(object)->GetBehavior();
                return behavior->GetPrivateSource() == gone.p || behavior->GetSemiGlobalSource() == gone.p ||
                       behavior->GetGlobalSource() == gone.p;
            };
            for (auto &entry : mObjects) {
                if (!uses(entry.Get())) continue;
                As<cITSObjectSelector>(entry.Get())->SetTreeCheckA(-1);
                As<cITSObjectSelector>(entry.Get())->SetTreeCheckB(-1);
            }
            if (mGlobals)
                for (size_t i = 0; i < mGlobals->size(); ++i)
                    if (uses((*mGlobals)[i].Get())) LinkToContainer((*mGlobals)[i].Get());
        }
        return true;
    }
    case 0x8ecc1b6d:
        ++mMessageCount;
        return false;
    default:
        return false;
    }
}
