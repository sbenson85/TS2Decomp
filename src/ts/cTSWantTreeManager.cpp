#include "rz/RZMessageServer.h"
#include "ts/cTSWantTreeManager.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "game/game.h"
#include "game/original.h"
#include "rz/cRZMessage2Standard.h"
#include "game/vtable.h"
#include "gz/cGZAny.h" // GZString
#include "gz/cGZPropertySetResource.h"
#include "ifaces/cIGZPersistDBRecord.h"
#include "rz/RZMemory.h"
#include "rz/ServiceGetters.h" // GetCachedPersistResourceManager
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "rz/cRZTextFile.h"
#include "gz/cGZExpatXmlParser.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantNode.h"
#include "ts/cTSWantSimulator.h"
#include "ts/cTSWantTreeLoader.h"

#include <new>
#include "ifaces/cGZPersistDBSegment.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/cGZRESIDtoExtensionMap.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZPersistDBSegmentDirectoryFiles.h"
#include "ifaces/cIGZPersistDirectoryWatcher.h"
#include "ifaces/cIGZPropertySetSerializer.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cRZMessage2Standard.h"

namespace {

constexpr uint32_t kSerializerIid = 0xebe701f3;   // the property set resource's serializer dispatcher
constexpr uint32_t kPackageClass = 0x086d4a89;    // the COM framework's packed file (DBPF) segment
constexpr uint32_t kDirectoryClass = 0xa079ce1b;  // the COM framework's directory segment
constexpr uint32_t kDirectoryIid = 0x856c8cf7;
constexpr uint32_t kWatcherClass = 0xe953da68;    // cGZPersistDirectoryWatcher
constexpr uint32_t kWatcherIid = 0xe953da64;
constexpr uint32_t kWatchFilter = 0x18;           // the change filter the watchers get

// The cached resource manager (0x20deb5) and message server (0x9c5a89).
void *ResourceManager() { return GetCachedPersistResourceManager(); }
void *MessageServer() { return GetCachedMessageServer(); }

// The directory list cTSAppCommonImpl slot 5 fills (nodes and texts in the allocator service's memory).
using DirectoryList = std::list<GZString, GZServiceAllocator<GZString>>;

// The resource manager's key list (slot 19): 16-byte keys in a block from the allocator service, freed through it.
struct KeyList {
    cGZPersistResourceKey *first = nullptr;
    cGZPersistResourceKey *last = nullptr;
    cGZPersistResourceKey *end = nullptr;
    KeyList() = default;
    KeyList(const KeyList &) = delete;
    KeyList &operator=(const KeyList &) = delete;
    ~KeyList()
    {
        if (first) FreeThroughAllocatorService(first, 1);
    }
};

// GetClassObject (the COM framework's slot 3) into a counted pointer, released first.
bool GetClassObject(uint32_t classId, uint32_t iid, WantTreeRef &out)
{
    cIGZCOM *const framework = GZCOM();
    return static_cast<uint8_t>(framework->GetClassObject(classId, iid, out.AsPPVoid())) != 0;
}

// The segments in `found` added to the resource manager (slot 27 AddSegment) and appended to `segments`.
template <class It> void AddSegments(void *resources, It begin, It end, WantTreeRefList *segments)
{
    for (It it = begin; it != end; ++it) {
        cIGZUnknown *const segment = it->Get();
        As<ifaces::cIGZPersistResourceManager>(resources)->AddSegment(reinterpret_cast<ifaces::cIGZPersistDBSegment *>(segment));
        const WantTreeRef held(segment);
        segments->push_back(held);
    }
}

} // namespace

cTSWantTreeManager::cTSWantTreeManager() = default;

cTSWantTreeManager::~cTSWantTreeManager() = default;

// ---- cIGZUnknown ----

bool cTSWantTreeManager::QueryInterface(uint32_t iid, void **out)
{
    if (iid == kFactoryIid) {
        *out = static_cast<cIGZPersistResourceFactory *>(this);
    } else if (iid == 1 || iid == kIid) {
        *out = static_cast<cITSWantTreeManager *>(this);
    } else if (iid == kMessageTargetIid) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cTSWantTreeManager::AddRef() { return static_cast<uint32_t>(++mRefCount); }

uint32_t cTSWantTreeManager::Release()
{
    if (mRefCount > 1) return static_cast<uint32_t>(--mRefCount);
    delete this;
    return 0;
}

// ---- cITSWantTreeManager ----

bool cTSWantTreeManager::Init()
{
    if (mInitialized) return true;
    mInitialized = true;
    void *resources = ResourceManager();
    if (!resources) return false;
    As<ifaces::cIGZPersistResourceManager>(resources)->RegisterFactory(kFactoryId, kDefinitionType,
                                                                             static_cast<cIGZPersistResourceFactory *>(this));
    {
        cRZString name("Wants.package");
        AddPackage(kPackageFolder, &name, &mWantPackages);
    }
    bool found;
    {
        cRZString extension("xml");
        found = AddDirectory(kWantsXmlFolder, kWantsXmlGroup, &extension, kDefinitionType, &mWantPackages);
    }
    if (found) WatchDirectories(kWantsXmlFolder, static_cast<cIGZMessageTarget2 *>(this), &mWantWatchers);
    {
        cRZString name("WantTrees.package");
        AddPackage(kPackageFolder, &name, &mTreePackages);
    }
    {
        cRZString extension("xml");
        found = AddDirectory(kTreesXmlFolder, kTreesXmlGroup, &extension, kTreeType, &mTreePackages);
    }
    if (found) WatchDirectories(kTreesXmlFolder, static_cast<cIGZMessageTarget2 *>(this), &mTreeWatchers);
    {
        resources = ResourceManager();
        KeyList keys;
        As<ifaces::cIGZPersistResourceManager>(resources)->GetResourceKeyListOfType(&keys, kDefinitionType);
        for (cGZPersistResourceKey *key = keys.first; key != keys.last; ++key) LoadDefinition(key, this);
    }
    {
        resources = ResourceManager();
        KeyList keys;
        As<ifaces::cIGZPersistResourceManager>(resources)->GetResourceKeyListOfType(&keys, kTreeType);
        for (cGZPersistResourceKey *key = keys.first; key != keys.last; ++key) cTSWantTreeLoader::LoadTree(key, this);
    }
    As<ifaces::cIGZMessageServer2>(MessageServer())->AddNotification(reinterpret_cast<ifaces::cIGZMessageTarget2 *>(static_cast<cIGZMessageTarget2 *>(this)),
                                                                 kReloadMessage);
    return true;
}

// The segments are taken out of the resource manager (slot 30 RemoveSegment) and closed (their slot 4), each held for the
// duration, then dropped.
void cTSWantTreeManager::ShutdownSegments(WantTreeRefList &segments, void *resources)
{
    if (segments.empty()) return;
    for (WantTreeRef &entry : segments) {
        const WantTreeRef segment(entry.Get());
        As<ifaces::PersistResourceManager>(resources)->RemoveSegment(segment.Get());
        As<ifaces::cGZPersistDBSegment>(segment.Get())->Shutdown();
    }
    segments.clear();
}

bool cTSWantTreeManager::Shutdown()
{
    if (!mInitialized) return true;
    mInitialized = false;
    As<ifaces::cIGZMessageServer2>(MessageServer())->RemoveNotification(reinterpret_cast<ifaces::cIGZMessageTarget2 *>(static_cast<cIGZMessageTarget2 *>(this)),
                                                                 kReloadMessage);
    void *const resources = ResourceManager();
    if (!resources) return false;
    As<ifaces::cIGZPersistResourceManager>(resources)->UnregisterFactory(kFactoryId);
    ShutdownSegments(mWantPackages, resources);
    ShutdownSegments(mTreePackages, resources);
    for (auto &tree : mTrees) reinterpret_cast<cITSWantNode *>(tree.second.Get())->Detach();
    mTrees.clear();
    mDefinitions.clear();
    for (WantTreeRefList *watchers : {&mWantWatchers, &mTreeWatchers}) {
        if (watchers->empty()) continue;
        for (WantTreeRef &watcher : *watchers) As<ifaces::cIGZPersistDirectoryWatcher>(watcher.Get())->Shutdown();
        watchers->clear();
    }
    return true;
}

cIGZUnknown *cTSWantTreeManager::GetDefinition(uint32_t guid)
{
    const auto it = mDefinitions.find(guid);
    return it == mDefinitions.end() ? nullptr : it->second.Get();
}

// Loads the trees of the test file "<wants folder>Test\\test<N>_tree.xml" (N is the argument) after dropping the current
// ones; true when the file existed and filled at least one tree.
bool cTSWantTreeManager::LoadTreesFromFile(uint32_t testNumber)
{
    for (auto &tree : mTrees) reinterpret_cast<cITSWantNode *>(tree.second.Get())->Detach();
    mTrees.clear();

    DirectoryList directories;
    appinit::GetAppOptionList(kPackageFolder, &directories, 1, 0, 0xffffffffu);
    cRZString path;
    path.Sprintf("%sTest%ctest%d", directories.back().c_str(), '\\', testNumber);
    path.mString.append("_tree.xml");
    if (!cRZFile::PathExists(*path.AsInterface())) return false;

    cRZTextFile file(*path.AsInterface());
    file.Open(1, 2, 1);
    const uint32_t size = file.Length();
    auto *const buffer = new uint8_t[size];
    file.Read(buffer, size);
    file.Close();
    {
        cRZAutoRefCount<cIGZExpatXmlParser> parser;
        cIGZCOM *const framework = GZCOM();
        if (static_cast<uint8_t>(framework->GetClassObject(cGZExpatXmlParser::kClassId, cIGZExpatXmlParser::kIid,
                                                           parser.AsPPVoid()))) {
            auto *const loader = new cTSWantTreeLoader;
            loader->AddRef();
            loader->mManager = this;
            loader->mParser = parser.Get();
            loader->mParser->AddRef();
            parser->SetContentHandler(loader);
            parser->Parse(reinterpret_cast<const char *>(buffer), size, true);
            loader->Reset();
            loader->Release();
        }
    }
    delete[] buffer;
    return !mTrees.empty();
}

bool cTSWantTreeManager::Reload()
{
    TSGlobals()->GetWantFearService()->FlushUpdates();
    Shutdown();
    return Init();
}

// ---- cIGZPersistResourceFactory ----

bool cTSWantTreeManager::CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4, uint32_t a5)
{
    const uint32_t type = *static_cast<const uint32_t *>(record->GetKey());
    WantTreeRef resource;
    bool result = false;
    if (CreateInstanceByType(type, riid, resource.AsPPVoid(), a4, a5) &&
        Read(resource.Get(), reinterpret_cast<cIGZUnknown *>(record)))
        result = resource->QueryInterface(riid, out);
    return result;
}

bool cTSWantTreeManager::CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t, uint32_t)
{
    if (type != kDefinitionType) return false;
    cIGZPersistResource *const definition = new cTSWantDefinition;
    definition->AddRef();
    definition->SetType(kDefinitionType);
    const bool result = definition->QueryInterface(riid, out);
    definition->Release();
    return result;
}

bool cTSWantTreeManager::Read(cIGZUnknown *resource, cIGZUnknown *record)
{
    WantTreeRef stream;
    bool result;
    if (!record->QueryInterface(kIStreamIid, stream.AsPPVoid())) {
        result = false;
    } else {
        cGZPropertySetString *const set = NewPropertySet();
        set->AddRef();
        {
            WantTreeRef serializer;
            if (!set->QueryInterface(kSerializerIid, serializer.AsPPVoid()) ||
                !As<ifaces::cIGZPropertySetSerializer>(serializer.Get())->Read(stream.Get(), set) ||
                *static_cast<const uint32_t *>(As<ifaces::cIGZPersistDBRecord>(record)->GetKey()) != kDefinitionType) {
                result = false;
            } else {
                WantTreeRef definition;
                result = resource->QueryInterface(kDefinitionIid, definition.AsPPVoid());
                if (result) reinterpret_cast<cITSWantDefinition *>(definition.Get())->ReadProperties(set);
            }
        }
        set->Release();
    }
    return result;
}

bool cTSWantTreeManager::Write(cIGZUnknown *resource, cIGZUnknown *record)
{
    WantTreeRef stream;
    bool result;
    if (!record->QueryInterface(kOStreamIid, stream.AsPPVoid())) {
        result = false;
    } else {
        cGZPropertySetString *const set = NewPropertySet();
        set->AddRef();
        {
            WantTreeRef serializer;
            if (!set->QueryInterface(kSerializerIid, serializer.AsPPVoid())) {
                result = false;
            } else if (*static_cast<const uint32_t *>(As<ifaces::cIGZPersistDBRecord>(record)->GetKey()) != kDefinitionType) {
                result = false;
            } else {
                WantTreeRef definition;
                if (!resource->QueryInterface(kDefinitionIid, definition.AsPPVoid())) {
                    result = false;
                } else {
                    reinterpret_cast<cITSWantDefinition *>(definition.Get())->WriteProperties(set);
                    result = As<ifaces::cIGZPropertySetSerializer>(serializer.Get())->Write(stream.Get(), set, false);
                }
            }
        }
        set->Release();
    }
    return result;
}

// ---- cIGZMessageTarget2 ----

bool cTSWantTreeManager::DoMessage(void *message)
{
    const uint32_t type = As<ifaces::cIGZMessage2Standard>(message)->GetType();
    if (type == kReloadMessage) {
        mReloadPending = false;
        cITSGlobals *const globals = TSGlobals();
        if (!globals) return false;
        ifaces::GscObjectTable *const objects = globals->GetObjectTable();
        cITSWantSimulator *const simulator = globals->GetWantFearService();
        if (!objects || !simulator) return false;
        simulator->FlushUpdates();
        Shutdown();
        Init();
        void **const *persons = static_cast<void **const *>(objects->GetPersonVector()); // {begin, end}
        for (void **it = persons[0]; it != persons[1]; ++it) {
            if (!*it) continue;
            const uint16_t sim = As<ifaces::cITSPerson>(*it)->GetSimRow(); // the person's sim id
            simulator->QueueSimUpdate(static_cast<int16_t>(sim), 0);
        }
        return false;
    }
    if (type != kChangedMessage) return false;
    if (!mReloadPending) {
        mReloadPending = true;
        void *const posted = new cRZMessage2Standard;
        const WantTreeRef held(static_cast<cIGZUnknown *>(posted));
        if (posted) {
            As<ifaces::cRZMessage2Standard>(posted)->SetId(kReloadMessage);
            As<ifaces::cIGZMessageServer2>(MessageServer())->MessagePost(posted, false);
        }
    }
    return true;
}

// ---- the loading helpers ----

bool cTSWantTreeManager::AddPackage(uint32_t folder, cRZString *name, WantTreeRefList *segments)
{
    void *const resources = ResourceManager();
    if (!resources) return false;
    WantTreeRefList found;
    cRZString directory;
    appinit::GetAppOptionText(folder, &directory, 1, 0, 0xffffffffu);
    cRZString path;
    path.mString.assign(directory.mString.data(), directory.mString.size());
    path.mString.append(name->mString.data(), name->mString.size());
    if (cRZFile::PathExists(*path.AsInterface())) {
        WantTreeRef segment;
        if (GetClassObject(kPackageClass, kSegmentIid, segment)) {
            As<ifaces::cGZPersistDBSegment>(segment.Get())->SetPath(path.AsInterface()); // the path
            As<ifaces::cIGZPersistDBSegment>(segment.Get())->Init();
            found.push_back(segment);
        }
    }
    AddSegments(resources, found.begin(), found.end(), segments);
    return !found.empty();
}

bool cTSWantTreeManager::AddDirectory(uint32_t folder, uint32_t group, cRZString *extension, uint32_t type,
                                      WantTreeRefList *segments)
{
    void *const resources = ResourceManager();
    if (!resources) return false;
    WantTreeRefList found;
    cRZString directory;
    appinit::GetAppOptionText(folder, &directory, 1, 0, 0xffffffffu);
    if (as2::DirectoryExists(&directory)) {
        WantTreeRef segment;
        if (!GetClassObject(kDirectoryClass, kDirectoryIid, segment)) return false;
        ifaces::cIGZPersistDBSegmentDirectoryFiles *const s = As<ifaces::cIGZPersistDBSegmentDirectoryFiles>(segment.Get());
        s->SetBytes78(1, 1);
        s->SetByte7A(1);
        s->SetResourceGroup(group);
        As<ifaces::cGZRESIDtoExtensionMap>(s->GetExtensionMap())->AddExtension(type, extension);
        s->SetFlag3C();
        s->SetDirectory(&directory);
        s->Open(1, 1);
        const WantTreeRef opened(static_cast<cIGZUnknown *>(s->GetSegment()));
        found.push_back(opened);
    }
    AddSegments(resources, found.rbegin(), found.rend(), segments);
    return !found.empty();
}

void cTSWantTreeManager::WatchDirectories(uint32_t folder, cIGZMessageTarget2 *target, WantTreeRefList *watchers)
{
    DirectoryList directories;
    appinit::GetAppOptionList(folder, &directories, 1, 0, 0xffffffffu);
    for (auto it = directories.rbegin(); it != directories.rend(); ++it) {
        cRZString path(it->c_str());
        WantTreeRef watcher;
        GetClassObject(kWatcherClass, kWatcherIid, watcher);
        if (void *const w = watcher.Get()) {
            ifaces::cIGZPersistDirectoryWatcher *const dw = As<ifaces::cIGZPersistDirectoryWatcher>(w);
            dw->Init();
            dw->SetTarget(target);
            dw->SetDirectory(path.AsInterface(), kWatchFilter, 0);
            dw->Start();
        }
        if (watchers) watchers->push_front(watcher); // inserted before head->next (0x497368): the list ends up in folder order
    }
}

void cTSWantTreeManager::LoadDefinition(const void *key, cTSWantTreeManager *manager)
{
    void *const resources = ResourceManager();
    WantTreeRef definition;
    if (As<ifaces::PersistResourceManager>(resources)->GetResource(key, kDefinitionIid, definition.AsPPVoid(), 0, 0)) {
        const uint32_t guid = reinterpret_cast<cITSWantDefinition *>(definition.Get())->GetId();
        manager->mDefinitions[guid].Assign(definition.Get());
    }
}

__declspec(noinline) cGZPropertySetString *cTSWantTreeManager::NewPropertySet()
{
    return (new cGZPropertySetResourceString)->SetFace();
}

__declspec(noinline) cTSWantTreeManager *cTSWantTreeManager::Create() { return new cTSWantTreeManager; }

// ---- adapters ----

cTSWantTreeManager *__fastcall cTSWantTreeManagerAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cTSWantTreeManager;
}
