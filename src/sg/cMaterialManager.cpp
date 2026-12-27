// nGZSceneGraph::cMaterialManager (lane RD); see the header.
#include "sg/cMaterialManager.h"

#include "game/game.h"
#include "game/original.h"
#include "game/vtable.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached
#include "gz/cBehaviorRegistry.h"
#include "gz/cDeviceDX.h"
#include "gz/cIGZCOM.h"
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZFrameWork.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialParser.h"
#include "sg/cShader.h"
#include "sg/cShaderComponent.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cVertexFormat.h"
#include "rz/RZAutoRef.h"
#include "rz/RZFixedAllocator.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZStopwatch.h"
#include "sg/cMaterialIterators.h"
#include "sg/cStringPool.h"
#include "sg/cTextureManager.h"

#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "misc/UtilitiesE.h"

#include <cstring>
#include <iterator>
#include <optional>
#include <string>
#include <utility>
#include "ifaces/PersistResourceManager.h"
#include "ifaces/cIGZCOM.h"

namespace nGZSceneGraph {

using nGZGraphic4::cIStaticVertexArray;

// A material definition (kMaterialIid: a cMaterialDefinition) held as a cIGZUnknown.
static cIMaterialDefinition *Definition(cIGZUnknown *material) { return static_cast<cIMaterialDefinition *>(material); }

// ---- the variant keys' hash ---------------------------------------------------------------------------------------

uint32_t __cdecl cMaterialManager::VariantHash::Mix(uint32_t a, uint32_t b, uint32_t c)
{
    a -= b; a -= c; a ^= c >> 13;
    b -= c; b -= a; b ^= a << 8;
    c -= a; c -= b; c ^= b >> 13;
    a -= b; a -= c; a ^= c >> 12;
    b -= c; b -= a; b ^= a << 16;
    c -= a; c -= b; c ^= b >> 5;
    a -= b; a -= c; a ^= c >> 3;
    b -= c; b -= a; b ^= a << 10;
    c -= a; c -= b; c ^= b >> 15;
    return c;
}

// ---- the behaviour registry ---------------------------------------------------------------------------------------

namespace {

std::optional<nGZEvent::cEventAttributeMap> gRegistry;
// The class's one event. Its record ends in 4, where the graphics classes' (ClassRegistryFor) end in 8.
const nGZEvent::cEventAttribute kDeviceEventRecord{0xca7ccbbc, "CurrentDeviceEvent", 1, 0x3b6c3e0a, 2, 4};

constexpr uint32_t kVertexArrayClass = 0x3bffec52; // cStaticVertexComponentArrayDX
constexpr uint32_t kIndexArrayClass = 0x9bfff0ea;  // cStaticVertexIndexArrayDX
constexpr uint32_t kVertexBufferBytes = 0x4000;
constexpr uint32_t kIndexBufferBytes = 6;          // three 16-bit indices
constexpr uint32_t kDeviceBack = 1;                // the device event's code when the device is ready again
constexpr uint32_t kNoName = 0xffffffffu;

cIStringPool *Pool() { return static_cast<cIStringPool *>(GetCachedObjectB()); }


// The graphics system the manager listens to for the device event (held while the caller uses it).
void GraphicSystem(RZAutoRef &graphics)
{
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(cMaterialManager::kGraphicSystemId, cMaterialManager::kGraphicSystemIid,
                                    &graphics.mObject);
}

// A new static array of class `classId` (asked for interface `iid`) in `ref`, the old one released first.
void MakeArray(cMaterialManager::VertexRef &ref, uint32_t classId, uint32_t iid)
{
    cIGZCOM *const com = GZCOM();
    ref.Reset();
    com->GetClassObject(classId, iid, reinterpret_cast<void **>(&ref.p));
}

// A vertex array cleared to zero.
void ZeroArray(cIStaticVertexArray *array)
{
    void *const bytes = array->Lock(1, 0, 0);
    std::memset(bytes, 0, array->GetSize());
    array->Unlock();
}

} // namespace

nGZEvent::cEventAttributeMap *cMaterialManagerBehaviorTraits::Registry()
{
    const nGZEvent::cEventAttribute defaults = nGZEvent::behavior_mt::DefaultAttribute();
    return RegistryFor(0, &defaults);
}

// 0xacc550.
nGZEvent::cEventAttributeMap *__cdecl cMaterialManagerBehaviorTraits::RegistryFor(uint32_t id,
                                                                                  const nGZEvent::cEventAttribute *attribute)
{
    // Built on first use: the base events stored, a copy of the base registry, then the device event.
    if (!gRegistry) {
        nGZEvent::cAbstractBehaviorType::RegisterBaseEvents();
        gRegistry.emplace(*nGZEvent::cAbstractBehaviorType::Registry());
        (*gRegistry)[kDeviceEventRecord.mId] = kDeviceEventRecord;
    }
    if (id != 0) (*gRegistry)[id] = *attribute;
    return &*gRegistry;
}

void cMaterialManagerBehaviorTraits::ResetRegistryForTest() { gRegistry.reset(); }

// ---- cells, keys and sets -----------------------------------------------------------------------------------------

// 0xaeb6f0.
cMaterialManager::NameCell::NameCell(const NameCell &other) : ServiceCell{other.mValue}
{
    Pool()->AddRefHandle(mValue);
}

cMaterialManager::NameCell::NameCell() : ServiceCell{kNoName} {}

cMaterialManager::NameCell::NameCell(const ServiceCell &other) : ServiceCell{other.mValue}
{
    Pool()->AddRefHandle(mValue);
}

// 0xae87d0.
cMaterialManager::NamedCell::NamedCell(const char *name) : ServiceCell{kNoName}
{
    if (name) Open(name, 0);
}

size_t cMaterialManager::ListenerHash::operator()(cIGZUnknown *object) const
{
    return static_cast<cIShaderComponent *>(object)->GetHash();
}

bool cMaterialManager::ListenerEqual::operator()(cIGZUnknown *a, cIGZUnknown *b) const
{
    return static_cast<cIShaderComponent *>(a)->IsEquivalent(static_cast<cIShaderComponent *>(b));
}

// ---- construction -------------------------------------------------------------------------------------------------

// 0xacc040.
cMaterialManager *cMaterialManager::Get()
{
    static cMaterialManager manager;
    return &manager;
}

cMaterialManager::cMaterialManager() : mBuffersReady(false), mStarted(false)
{
    AddRef();
    mByIndex.reserve(100);
    mFreeIndices.reserve(50);

    RZAutoRef graphics{nullptr};
    GraphicSystem(graphics);
    static_cast<nGZEvent::cIAbstractBehavior *>(graphics.mObject)->Connect(kDeviceEvent, this, kDeviceEvent);
    if (nGZGraphic4::GetCurrentDeviceCached()) {
        for (uint32_t i = 0; i < kBuffers; ++i) {
            MakeArray(mVerticesA[i], kVertexArrayClass, nGZGraphic4::kIidStaticVertexComponentArray);
            MakeArray(mVerticesB[i], kVertexArrayClass, nGZGraphic4::kIidStaticVertexComponentArray);
        }
        MakeArray(mIndicesA, kIndexArrayClass, nGZGraphic4::kIidStaticVertexIndexArray);
        MakeArray(mIndicesB, kIndexArrayClass, nGZGraphic4::kIidStaticVertexIndexArray);
    }
    CreateDeviceObjects();
    graphics.ReleaseObject();
}

// The members go in reverse order (the arrays, the jobs, the sets, the entries).
cMaterialManager::~cMaterialManager() = default;

bool cMaterialManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    switch (riid) {
    case cIMaterialManager::kIid:
    case 1:
    case kIidBehavior2:
        *out = static_cast<cIMaterialManager *>(this);
        AddRef();
        return true;
    case kIidBehaviorType:
        *out = static_cast<cIMaterialManager *>(this);
        return true;
    }
    return false;
}

// ---- the device ---------------------------------------------------------------------------------------------------

void cMaterialManager::OnEvent(uint32_t type, uint32_t a, void *data, cIGZUnknown *b)
{
    Behavior::OnEvent(type, a, data, b);
    if (type == kDeviceEvent) OnDeviceEvent(data);
}

void cMaterialManager::OnDeviceEvent(const void *data)
{
    if (static_cast<const uint32_t *>(data)[1] != kDeviceBack) return;
    CreateDeviceObjects();
    ReloadAll(nullptr, 1); // slot 24 (the reload of every material, its listeners told)
}

void cMaterialManager::CreateDeviceObjects()
{
    mBuffersReady = false;
    nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
    if (!device || !device->IsDeviceReady()) return;
    for (uint32_t i = 0; i < kBuffers; ++i) {
        mVerticesA[i].p->ReleaseResource();
        mVerticesB[i].p->ReleaseResource();
    }
    mIndicesA.p->ReleaseResource();
    mIndicesB.p->ReleaseResource();
    for (uint32_t i = 0; i < kBuffers; ++i) {
        if (!mVerticesA[i].p->Create(device, kVertexBufferBytes, 1)) return;
        if (!mVerticesB[i].p->Create(device, kVertexBufferBytes, 2)) return;
    }
    if (!mIndicesA.p->Create(device, kIndexBufferBytes, 1) || !mIndicesB.p->Create(device, kIndexBufferBytes, 2)) return;
    mBuffersReady = true;
    for (uint32_t i = 0; i < kBuffers; ++i) {
        ZeroArray(mVerticesA[i].p);
        ZeroArray(mVerticesB[i].p);
    }
    // The triangle 0, 1, 2 in each index array.
    uint16_t *indices = static_cast<uint16_t *>(mIndicesA.p->Lock(1, 0, 0));
    indices[0] = 0, indices[1] = 1, indices[2] = 2;
    mIndicesA.p->Unlock();
    indices = static_cast<uint16_t *>(mIndicesB.p->Lock(1, 0, 0));
    indices[2] = 2, indices[0] = 0, indices[1] = 1;
    mIndicesB.p->Unlock();
}

// ---- starting and stopping ----------------------------------------------------------------------------------------

void cMaterialManager::Start() { mStarted = true; }

void cMaterialManager::Shutdown()
{
    Reset(nullptr, 1);
    mEntries.clear();
    mByIndex.clear();
    mFreeIndices.clear();
    mPending.clear();
    for (VertexRef &array : mVerticesA) array.Assign(nullptr);
    for (VertexRef &array : mVerticesB) array.Assign(nullptr);
    mIndicesA.Reset();
    mIndicesB.Reset();

    RZAutoRef graphics{nullptr};
    GraphicSystem(graphics);
    static_cast<nGZEvent::cIAbstractBehavior *>(graphics.mObject)->Disconnect(kDeviceEvent, this, kDeviceEvent);
    mStarted = false;
    graphics.ReleaseObject();
}

// ---- the tick -----------------------------------------------------------------------------------------------------

void cMaterialManager::OnTick()
{
    if (!mJobs.empty()) {
        cRZStopwatch watch;
        watch.Construct(4);
        watch.Start();
        while (watch.Elapsed() < kTickBudgetMs) {
            Job &job = mJobs.front();
            // A job's name always has an entry (ResetEntry drops an entry's jobs before it goes). The original does not
            // look: a missing one would give it the map's head node for the entry.
            const EntryMap::iterator found = mEntries.find(job.name);
            if (found != mEntries.end() && found->second.variants.find(job.key) == found->second.variants.end())
                BuildVariant(&found->second, &mJobs.front().key, false);
            mJobs.pop_front();
            if (mJobs.empty()) break;
        }
    }
    for (std::set<Entry *>::iterator it = mPending.begin(); it != mPending.end();) {
        Entry *const entry = *it;
        ++it;
        if (--entry->countdown == 0) DestroyEntry(entry);
    }
}

void cMaterialManager::FlushPending()
{
    while (!mPending.empty()) DestroyEntry(*mPending.begin());
}

// ---- entry references ---------------------------------------------------------------------------------------------

void cMaterialManager::AddRefIndex(int32_t index)
{
    if (!mStarted || index == -1) return;
    Entry *const entry = mByIndex[index];
    if (entry->references == 0) {
        const std::set<Entry *>::iterator waiting = mPending.find(entry);
        if (waiting != mPending.end()) {
            mPending.erase(waiting);
            entry->countdown = 0;
        }
    }
    ++entry->references;
}

void cMaterialManager::ReleaseIndex(int32_t index)
{
    if (!mStarted || index == -1) return;
    Entry *const entry = mByIndex[index];
    if (--entry->references == 0 && (entry->flags & 2)) {
        entry->countdown = kDeleteDelay;
        mPending.insert(entry);
    }
}

void cMaterialManager::DestroyEntry(Entry *entry)
{
    ResetEntry(entry);
    mPending.erase(entry);
    if (entry->flags & 2) {
        const uint32_t index = entry->index;
        NameCell name(entry->name);
        mEntries.erase(name);
        mByIndex[index] = nullptr;
        mFreeIndices.push_back(index);
    }
}

void cMaterialManager::ResetEntry(Entry *entry)
{
    if (entry->variants.size()) {
        entry->variants.clear();
        entry->keys.clear();
    }
    for (size_t i = 0; i < mJobs.size();) {
        if (mJobs[i].name.mValue == entry->name.mValue)
            mJobs.erase(mJobs.begin() + i);
        else
            ++i;
    }
}

// ---- resets and queries -------------------------------------------------------------------------------------------

void cMaterialManager::Reset(const char *name, uint32_t flags)
{
    if (name) {
        NamedCell cell(name);
        const EntryMap::iterator found = mEntries.find(cell);
        if (found != mEntries.end()) ResetEntry(&found->second);
        return;
    }
    if (flags & 1) {
        for (cIGZUnknown *listener : mListenersB) {
            static_cast<cIShaderComponent *>(listener)->Reset();
            static_cast<cIShaderComponent *>(listener)->SetRegistered(false);
        }
        for (cIGZUnknown *listener : mListenersA) static_cast<cIShaderComponent *>(listener)->SetRegistered(false);
        TextureManager()->ReloadStale();
    }
    mListenersA.clear();
    mListenersB.clear();
    mJobs.clear();
    for (EntryMap::value_type &node : mEntries) {
        Entry &entry = node.second;
        if (entry.variants.size()) entry.variants.clear();
        entry.keys.clear();
    }
}

void cMaterialManager::MarkAllStale()
{
    for (EntryMap::value_type &node : mEntries)
        if (node.second.flags & 1) node.second.flags |= 4;
    Reset(nullptr, 1);
}

bool cMaterialManager::IsLoaded(const char *name)
{
    NamedCell cell(name);
    const EntryMap::iterator found = mEntries.find(cell);
    return found != mEntries.end() && !(found->second.flags & 4);
}

MaterialInfo cMaterialManager::GetInfo(int32_t index)
{
    MaterialInfo info{};
    if (mStarted && index != -1) {
        Entry *const entry = mByIndex[index];
        info.name = Definition(entry->material.p)->GetMaterialName();
        info.material = entry->material.p;
        info.parsed = entry->parsed.p;
        info.references = entry->references;
        info.variants = static_cast<uint32_t>(entry->variants.size());
    }
    return info;
}

// ---- part 2: variants, loading and the listeners ------------------------------------------------------------------

namespace {

constexpr uint32_t kResetQuery = 0xcd2e1781;        // the interface a listener answers to be kept in set B
constexpr uint32_t kVariantQuery = 0xfc17e651;      // what a made variant is asked for
constexpr uint32_t kMaterialClass = 0x49596978;     // the director's material class (and the "_txmt" type)
constexpr uint32_t kMaterialIid = 0x49596972;
constexpr uint32_t kResourceService = 0x056b906e;   // the resource service (the framework's)
constexpr uint32_t kResourceIid = 0x656b8efc;
constexpr uint32_t kEsperService = 0x8d127822;
constexpr uint32_t kEsperIid = 0xad127830;
constexpr uint32_t kEngineGroup = 0x1c0532fa;       // the group a material of the game's own is in

// The material parser (0xae8980, a cached service, ours).
cIMaterialParser *MaterialParser() { return GetMaterialParserCached(); }

// The resource service (counted; null when there is no framework).
cIGZPersistResourceManager *ResourceService()
{
    cIGZPersistResourceManager *service = nullptr;
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kResourceService, kResourceIid, reinterpret_cast<void **>(&service));
    return service;
}

// The key of a "_txmt" resource named `name`.
cGZPersistResourceKey TxmtKey(const char *name)
{
    std::string text(name);
    text += "_txmt";
    StringKeyParser::Result parsed{};
    StringKeyParser::ParseKey(&parsed, text.c_str(), kMaterialClass, nullptr);
    return {parsed.value, parsed.id, parsed.hash24, parsed.crc32};
}

} // namespace

// 0xacadd0.
void cMaterialManager::BuildVariant(Entry *entry, const VariantKey *key, bool refine)
{
    cIGZUnknown *const format =
        static_cast<nGZGraphic4::cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())
            ->GetFormat((key->w[2] >> 4) & 0x7f);
    format->AddRef();
    bool held = false;
    for (const Held &h : entry->keys)
        if (h.p == format) held = true;
    if (!held) entry->keys.emplace(format);
    format->Release();

    ShaderBufferTable buffers{};
    if (mBuffersReady) {
        for (uint32_t i = 0; i < kBuffers; ++i) {
            buffers.mHardwareVertices[i] = mVerticesA[i].p;
            buffers.mSoftwareVertices[i] = mVerticesB[i].p;
        }
        buffers.mHardwareIndices = mIndicesA.p;
        buffers.mSoftwareIndices = mIndicesB.p;
        nGZGraphic4::cIDeviceDX *const device = nGZGraphic4::GetCurrentDeviceCached();
        for (auto &node : entry->variants) {
            VariantKey nodeKey = node.first;
            if (static_cast<cIShader *>(node.second.p)->Validate(&nodeKey, key, &buffers, device)) {
                const std::pair<const VariantKey, Ref<cIGZUnknown>> shared(*key, node.second);
                entry->variants.insert(shared);
                return;
            }
        }
    }

    cIGZUnknown *made = nullptr;
    cIMaterialParser *parser = MaterialParser();
    const uint32_t more = parser->BuildShader(reinterpret_cast<void **>(&made), Definition(entry->material.p),
                                              &buffers, key);
    if (more && refine) {
        parser = MaterialParser();
        if (made) {
            cIGZUnknown *const old = made;
            made = nullptr;
            old->Release();
        }
        parser->BuildErrorShader(reinterpret_cast<void **>(&made), Definition(entry->material.p), &buffers, key,
                                 static_cast<int32_t>(more));
    }
    if (made) {
        cIGZUnknown *queried = nullptr;
        Register(made, kVariantQuery, reinterpret_cast<void **>(&queried));
        {
            cIGZUnknown *const old = made;
            made = nullptr;
            old->Release();
        }
        {
            std::pair<const VariantKey, Ref<cIGZUnknown>> variant(*key, Ref<cIGZUnknown>());
            variant.second.Assign(queried);
            entry->variants.insert(variant);
        }
        if (queried) queried->Release();
    }
}

// 0xacce00.
void cMaterialManager::ReloadEntry(Entry *entry)
{
    std::vector<std::pair<VariantKey, Ref<cIGZUnknown>>> saved;
    saved.reserve(entry->variants.size());
    for (auto &node : entry->variants) saved.emplace_back(node.first, node.second);
    if (entry->variants.size()) entry->variants.clear();
    for (auto &variant : saved) BuildVariant(entry, &variant.first, true);
}

// 0xaccfb0.
void cMaterialManager::ReloadAll(const char *name, uint32_t flags)
{
    if (name) {
        NamedCell cell(name);
        const EntryMap::iterator found = mEntries.find(cell);
        if (found != mEntries.end()) ReloadEntry(&found->second);
        return;
    }
    std::vector<Ref<cIGZUnknown>> told;
    if (flags & 1) {
        if (mListenersB.size()) told.reserve(mListenersB.size());
        for (cIGZUnknown *listener : mListenersB) {
            // Each is held (a counted copy in the vector), then told.
            {
                listener->AddRef();
                Ref<cIGZUnknown> copy;
                copy.p = listener;
                told.push_back(copy);
            }
            static_cast<cIShaderComponent *>(listener)->Reset();
            static_cast<cIShaderComponent *>(listener)->SetRegistered(false);
        }
        for (cIGZUnknown *listener : mListenersA) static_cast<cIShaderComponent *>(listener)->SetRegistered(false);
        mListenersB.clear();
        mListenersA.clear();
        TextureManager()->ReloadStale();
    }
    for (EntryMap::value_type &node : mEntries) ReloadEntry(&node.second);
}

// 0xacc840.
uint32_t cMaterialManager::Register(cIGZUnknown *object, uint32_t iid, void **out)
{
    void *queried = nullptr;
    const bool wanted = object->QueryInterface(kResetQuery, &queried);
    // The set is searched first; a new one is inserted (its hash taken again) and told it was registered.
    ListenerSet &set = wanted ? mListenersB : mListenersA;
    cIGZUnknown *const key = wanted ? static_cast<cIGZUnknown *>(queried) : object;
    cIGZUnknown *element;
    const ListenerSet::iterator present = set.find(key);
    if (present != set.end()) {
        element = *present;
    } else {
        const std::pair<ListenerSet::iterator, bool> put = set.insert(key);
        element = *put.first;
        static_cast<cIShaderComponent *>(element)->SetRegistered(true);
    }
    return element->QueryInterface(iid, out);
}

// 0xacdbc0. ORIGINAL-BUG: both sets are searched for `object` itself, but slot 26 keeps in set B what the object's
// query answered (not always the object), so an object it answered another pointer for is never found there.
void cMaterialManager::Unregister(cIGZUnknown *object)
{
    void *queried = nullptr;
    const bool wanted = object->QueryInterface(kResetQuery, &queried);
    ListenerSet &set = wanted ? mListenersB : mListenersA;
    const ListenerSet::iterator found = set.find(object);
    if (found != set.end() && *found == object) set.erase(found);
}

// 0xacc320.
MaterialInfo cMaterialManager::GetInfoByName(const char *name)
{
    if (name) {
        for (EntryMap::value_type &node : mEntries) {
            Entry &entry = node.second;
            if (!entry.material.p) continue;
            const char *const text = Definition(entry.material.p)->GetMaterialType();
            if (!text || _stricmp(text, name) != 0) continue;
            if (entry.name.mValue == kNoName || entry.references == 0) continue;
            return GetInfo(static_cast<int32_t>(entry.index));
        }
    }
    return GetInfo(-1);
}

// 0xaccce0.
void cMaterialManager::ReloadMaterialType(const char *name)
{
    if (!name) return;
    std::vector<NameCell> found;
    for (EntryMap::value_type &node : mEntries) {
        Entry &entry = node.second;
        if (!entry.material.p) continue;
        const char *const text = Definition(entry.material.p)->GetMaterialType();
        if (!text || _stricmp(text, name) != 0) continue;
        if (entry.name.mValue == kNoName) continue;
        found.push_back(entry.name);
    }
    for (const NameCell &cell : found) {
        const NameCell copy(cell);
        const char *const text = copy.GetText();
        if (text) ReloadAll(text, 0);
    }
}

// 0xacc0d0.
bool cMaterialManager::IsAvailable(const char *name)
{
    NamedCell cell(name); // held to the end
    const EntryMap::iterator found = mEntries.find(cell);
    if (found != mEntries.end() && !(found->second.flags & 4)) return true;
    const cGZPersistResourceKey key = TxmtKey(name);
    cIGZPersistResourceManager *const service = ResourceService();
    const bool there = service->TestForKey(key) != 0;
    RZAutoRef{service}.ReleaseObject();
    return there;
}

// 0xacc640.
bool cMaterialManager::LoadMaterial(const char *name)
{
    if (!name || !nGZGraphic4::GetCurrentDeviceCached()) return false;
    const cGZPersistResourceKey key = TxmtKey(name);
    cIGZPersistResourceManager *const service = ResourceService();
    cIGZUnknown *material = nullptr;
    bool loaded = false;
    if (service->GetResource(key, kMaterialIid,
                             reinterpret_cast<void **>(&material), 0, 0)) {
        if (key.group != kEngineGroup) Definition(material)->SetMaterialName(name);
        BuildEntry(material, 3);
        loaded = true;
    }
    if (material) material->Release();
    RZAutoRef{service}.ReleaseObject();
    return loaded;
}

// 0xacbaf0 (slot 23's body: 0xacc630 jumps to it).
uint32_t cMaterialManager::BuildEntry(cIGZUnknown *material, uint32_t flags)
{
    const char *const name = Definition(material)->GetMaterialName();
    NamedCell cell(name);
    EntryMap::iterator at = mEntries.lower_bound(cell);
    if (at == mEntries.end() || NameLess()(cell, at->first))
        at = mEntries.emplace_hint(at, std::piecewise_construct, std::forward_as_tuple(static_cast<const ServiceCell &>(cell)),
                                   std::forward_as_tuple());
    Entry *const entry = &at->second;
    if (entry->index == 0xffffffffu) {
        if (mFreeIndices.empty()) {
            entry->index = static_cast<uint32_t>(mByIndex.size());
            mByIndex.push_back(nullptr);
        } else {
            entry->index = mFreeIndices.back();
            mFreeIndices.pop_back();
        }
        mByIndex[entry->index] = entry;
        cIEsperMaterialListener *service = nullptr;
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(kEsperService, kEsperIid, reinterpret_cast<void **>(&service));
        if (service) {
            {
                cRZString text(name);
                if (flags & 4)
                    service->OnStaleMaterialAdded(&text);
                else
                    service->OnMaterialAdded(&text);
            }
            RZAutoRef{service}.ReleaseObject();
        }
    } else {
        if (!Definition(material)->IsEqualProperties(Definition(entry->material.p))) ResetEntry(entry);
        const std::set<Entry *>::iterator waiting = mPending.find(entry);
        if (waiting != mPending.end()) mPending.erase(waiting);
    }
    entry->name.Assign(&cell.mValue);
    entry->material.Assign(material);
    entry->flags = flags;
    entry->countdown = 0;

    MaterialDefinitionInfo parsed{};
    MaterialParser()->ParseDefinition(&parsed, Definition(entry->material.p));
    entry->parsed.Assign(static_cast<cIGZUnknown *>(parsed.definition));
    if (parsed.count1e0) {
        entry->words.resize(parsed.count1e0);
        std::memcpy(entry->words.data(), parsed.list1e0, parsed.count1e0 * sizeof(uint32_t));
    }
    if (parsed.count1ec) {
        entry->lightRuns.resize(parsed.count1ec);
        std::memcpy(entry->lightRuns.data(), parsed.list1ec, parsed.count1ec * sizeof(LightRunCounts));
    }
    entry->mDeformations = parsed.deformations;
    MaterialParser()->ResetState();
    return entry->index;
}

// Slot 23 (0xacc630 is a jump to BuildEntry).
uint32_t cMaterialManager::AddMaterial(cIGZUnknown *material, uint32_t flags)
{
    return BuildEntry(material, flags);
}

// 0xacb7b0.
uint32_t cMaterialManager::FindOrLoad(const char *name)
{
    NamedCell cell(name);
    EntryMap::iterator found = mEntries.find(cell);
    if (found != mEntries.end()) return found->second.index;
    LoadMaterial(name);
    found = mEntries.find(cell);
    if (name[0] == '#') {
        if (found != mEntries.end()) return found->second.index;
        cRZString stripped;
        ResolveResourceName(stripped.AsInterface(), name, 0, nullptr);
        if (stripped.CompareTo(name, 0xffffffffu, true) != 0) return FindOrLoad(stripped.ToChar());
    } else if (found != mEntries.end()) {
        return found->second.index;
    }
    cIGZUnknown *material = nullptr;
    GZCOM()->GetClassObject(kMaterialClass, kMaterialIid, &material);
    Definition(material)->SetMaterialName(const_cast<char *>(name));
    const uint32_t index = BuildEntry(material, 7);
    material->Release();
    return index;
}

// 0xacb470.
void cMaterialManager::LoadStale()
{
    GetCachedObjectB();
    cIGZUnknown *material = nullptr;
    for (EntryMap::value_type &node : mEntries) {
        Entry &entry = node.second;
        if (!(entry.flags & 4)) continue;
        const char *const name = node.first.GetText();
        if (LoadMaterial(name)) continue;
        if (material) {
            cIGZUnknown *const old = material;
            material = nullptr;
            old->Release();
        }
        GZCOM()->GetClassObject(kMaterialClass, kMaterialIid, &material);
        Definition(material)->SetMaterialName(Definition(entry.material.p)->GetMaterialName());
        BuildEntry(material, 7);
        cIGZUnknown *const old = material;
        material = nullptr;
        old->Release();
    }
}

// ---- part 2 leftovers: the image's bodies on our object -----------------------------------------------------------

// ---- slots 34-36: the iterator ranges -------------------------------------------------------------------------------

namespace {

// {a clone of begin, begin, end}, each counted (the clone first, as the image does).
template <class Iterator> MaterialRange MakeRange(Iterator *begin, Iterator *end)
{
    MaterialRange range;
    range.cursor = begin->Clone();
    if (range.cursor) range.cursor->AddRef();
    range.begin = begin;
    begin->AddRef();
    range.end = end;
    end->AddRef();
    return range;
}

// The list head of a hash container: its sentinel node, what end() stands on. The iterators walk it as `Node`.
template <class Node, class Container> const Node *ListHead(const Container &container)
{
    const auto *const head = container.end()._Ptr;
    static_assert(sizeof(*head) == sizeof(Node), "the container's list node");
    return reinterpret_cast<const Node *>(head);
}

} // namespace

// 0xaca850 (thiscall, ret 4).
MaterialRange cMaterialManager::EntryRange()
{
    // The iterator only tests the entries for null.
    static_assert(sizeof(std::vector<Entry *>) == sizeof(std::vector<void *>));
    const auto *const entries = reinterpret_cast<const std::vector<void *> *>(&mByIndex);
    auto *const end = new cMaterialHandleIterator(entries, static_cast<uint32_t>(mByIndex.size()));
    auto *const begin = new cMaterialHandleIterator(entries, 0);
    return MakeRange(begin, end);
}

// 0xaccc00 (thiscall, ret 8).
MaterialRange cMaterialManager::VariantRange(uint32_t index)
{
    const auto *const head = ListHead<MaterialVariantNode>(mByIndex[index]->variants);
    auto *const end = new cRenderShaderContextIterator(head);
    auto *const begin = new cRenderShaderContextIterator(head->next);
    return MakeRange(begin, end);
}

// 0xacd7e0 (thiscall, ret 4).
MaterialRange cMaterialManager::ListenerRange()
{
    const auto *const head = ListHead<MaterialListenerNode>(mListenersB);
    auto *const end = new cShaderIterator(head);
    auto *const begin = new cShaderIterator(head->next);
    return MakeRange(begin, end);
}

// ---- slot 22: the variant for a key, and the jobs for the keys it implies -------------------------------------------

namespace {

using Key = cMaterialManager::VariantKey;

// Two keys' order in the set of keys to queue: their twelve bytes compared as memory (0xacd3f3's loops).
struct KeyBytesLess {
    bool operator()(const Key &a, const Key &b) const { return std::memcmp(&a, &b, sizeof(Key)) < 0; }
};

// 0xaca6f0: for each of the entry's light records, a key made from its words: the running sums of words 1-12 packed as
// nibbles from position 1 (each sum or-ed in whole, so a sum over 15 spills into the nibbles above), the key's third
// word kept.
void AddLightRunKeys(std::vector<Key> &keys, const cMaterialManager::Entry &entry, const Key &base)
{
    for (const cMaterialManager::LightRunCounts &counts : entry.lightRuns) {
        uint32_t packed[2] = {0, 0};
        uint32_t sum = 0;
        for (uint32_t position = 1; position <= 12; ++position) {
            sum += counts.w[position];
            packed[position >> 3] |= sum << ((position & 7) * 4);
        }
        keys.push_back(Key{{packed[0], packed[1], base.w[2]}});
    }
}

// 0xaca5a0: with the entry's mDeformations set, the key with its low flag bits cleared (mask 0xf0007ff9), then with the
// related format `a` (bit 1), `b` (bit 2) and both (bit 1 and 2) set into its fields.
void AddFlagKeys(std::vector<Key> &keys, const cMaterialManager::Entry &entry, const Key &base, uint32_t a, uint32_t b)
{
    if (entry.mDeformations == 0) return;
    const uint32_t cleared = base.w[2] & 0xf0007ff9;
    keys.push_back(Key{{base.w[0], base.w[1], cleared}});
    if (a != 0) keys.push_back(Key{{base.w[0], base.w[1], ((a & 0x7f) << 15) | cleared | 2}});
    if (b != 0) keys.push_back(Key{{base.w[0], base.w[1], ((b & 0x3f) << 22) | cleared | 4}});
    if (a != 0 && b != 0)
        keys.push_back(Key{{base.w[0], base.w[1], ((((b & 0x3f) << 7) | (a & 0x7f)) << 15) | cleared | 6}});
}

// 0xaca4d0: the keys implied by `key` with its field at bits 11-14 set to `bits`: the light-run keys, the flag keys, then the
// light-run keys of the flag keys.
void AddRelatedKeys(std::vector<Key> &keys, const cMaterialManager::Entry &entry, const Key &key, uint32_t bits,
                    uint32_t a, uint32_t b)
{
    Key changed = key;
    changed.w[2] = ((bits & 0xf) << 11) | (key.w[2] & 0xffff87ff);
    AddLightRunKeys(keys, entry, changed);
    const size_t first = keys.size();
    AddFlagKeys(keys, entry, changed, a, b);
    const size_t last = keys.size();
    for (size_t i = first; i < last; ++i) {
        const Key flagged = keys[i];
        AddLightRunKeys(keys, entry, flagged);
    }
}

} // namespace

// 0xacd2d0 (thiscall, ret 0x14).
cIGZUnknown *cMaterialManager::GetVariant(uint32_t index, const uint32_t *keyWords, uint32_t queue, uint32_t refA,
                                          uint32_t refB)
{
    Entry *const entry = mByIndex[index];
    const VariantKey key{{keyWords[0], keyWords[1], keyWords[2]}};
    if (entry->variants.find(key) == entry->variants.end()) {
        BuildVariant(entry, &key, true);
        if (static_cast<uint8_t>(queue) != 0) {
            std::vector<Key> related;
            AddRelatedKeys(related, *entry, key, key.w[2] >> 11 & 0xf, refA, refB);
            for (uint32_t bits : entry->words) AddRelatedKeys(related, *entry, key, bits, refA, refB);
            std::set<Key, KeyBytesLess> wanted;
            for (const Key &candidate : related)
                if (entry->variants.find(candidate) == entry->variants.end()) wanted.insert(candidate);
            if (!wanted.empty()) {
                NameCell name; // the cell of no name, then the entry's name put in (the old value, none, released)
                name.Assign(&entry->name.mValue);
                Ref<cIGZUnknown> format;
                // receiver: nGZGraphic4::cVertexFormatsManager (slot 8 is 0x16db10: thiscall, one stack argument, ret 4, returns the element)
                format.Assign(static_cast<nGZGraphic4::cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())
                                  ->GetFormat(key.w[2] >> 4 & 0x7f));
                for (const Key &wantedKey : wanted) {
                    mJobs.emplace_back(name, wantedKey);
                    mJobs.back().format = format;
                }
            }
        }
    }
    const auto found = entry->variants.find(key);
    // ORIGINAL-BUG: a key BuildVariant could not make a variant for (the parser failed) reads the variant table's head
    // node, whose value word the original never sets: it returns whatever that memory held. Ours returns null.
    return found == entry->variants.end() ? nullptr : found->second.p;
}

} // namespace nGZSceneGraph
