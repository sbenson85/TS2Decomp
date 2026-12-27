#include "ts/cTSEffectsExtension.h"

#include "game/game.h"
#include "game/original.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSEffectsManager.h"
#include "sg/cCameraEffectsSupport.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/SGLocalString.h"
#include "sg/SGUtilities.h" // GetNodeTag, FindNodeByName

#include <new>
#include <tuple>
#include <unordered_map>
#include <functional>
#include <vector>
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"

namespace nGZSceneGraph {
namespace {
constexpr uint32_t kCommonSystemClass = 0x8af76dc8;
constexpr uint32_t kCommonSystemIid = 0x4af76d8c;

// The effects manager of the common system service (not counted, as in the original): the framework's system service,
// asked through its slot 5, then its slot 4. A missing framework or service gives null (the original dereferences them).
cITSEffectsManager *GetEffectsManagerService()
{
    ScopedRef common{nullptr};
    if (cIGZFrameWork *const framework = RZFramework())
        framework->GetSystemService(kCommonSystemClass, kCommonSystemIid, reinterpret_cast<void **>(&common.mObject));
    auto *const effects = common.mObject ? static_cast<cITSCommonSystem *>(common.mObject)->GetEffectsManager() : nullptr;
    common.ReleaseObject();
    return static_cast<cITSEffectsManager *>(effects);
}

// The registry's hash of a record's key.
uint32_t RecordHash(const std::string &first, const std::string &second, uint32_t discriminator)
{
    return static_cast<uint32_t>(std::hash<std::string>{}(first)) | static_cast<uint32_t>(std::hash<std::string>{}(second)) |
           static_cast<uint32_t>(std::hash<uint32_t>{}(discriminator));
}
}

TSEffectFindResult *cTSEffectsExtension::FindRecord(TSEffectFindResult *result, const TSEffectFindKey *key, uint32_t hash)
{
    auto **const range = static_cast<TSEffectRecord **>(mRegistry.buckets) + (hash & mRegistry.bucketMask) * 2;
    auto *const first = range[0];
    auto *record = range[1];
    if (record == mRegistry.sentinel) {
        result->next = static_cast<TSEffectRecord *>(mRegistry.sentinel);
        result->found = nullptr;
        return result;
    }
    for (;;) {
        if (record->firstText == key->firstText && record->secondText == key->secondText &&
            record->hashValue == key->discriminator) {
            result->next = record->next;
            result->found = record;
            return result;
        }
        if (record == first) {
            result->next = record;
            result->found = nullptr;
            return result;
        }
        record = record->previous;
    }
}

TSEffectRecord **cTSEffectsExtension::RemoveRecord(TSEffectRecord **result, TSEffectRecord *record)
{
    const uint32_t hash = (static_cast<uint32_t>(std::hash<std::string>{}(record->firstText)) |
                           static_cast<uint32_t>(std::hash<std::string>{}(record->secondText)) |
                           static_cast<uint32_t>(std::hash<uint32_t>{}(record->hashValue))) & mRegistry.bucketMask;
    auto **const range = static_cast<TSEffectRecord **>(mRegistry.buckets) + hash * 2;
    auto *const first = range[0];
    if (range[1] == record) {
        if (first == record)
            range[0] = range[1] = static_cast<TSEffectRecord *>(mRegistry.sentinel);
        else
            range[1] = record->previous;
    } else if (first == record) {
        range[0] = record->next;
    }
    auto *const next = record->next;
    --mRegistry.count;
    record->previous->next = next;
    next->previous = record->previous;
    if (record->instance) static_cast<cIGZUnknown *>(record->instance)->Release();
    record->firstText.~basic_string();
    record->secondText.~basic_string();
    ::operator delete(record, sizeof(TSEffectRecord));
    *result = next;
    return result;
}

void cTSEffectsExtension::ApplyStateBytes(void *instance)
{
    static_cast<nTSSG::cITSVisualEffectFull *>(instance)->SetSuspended(mState.suspended);
    static_cast<nTSSG::cITSVisualEffectFull *>(instance)->SetHidden(mState.hidden);
}

void cTSEffectsExtension::ConfigureInstance(void *instance, void *node)
{
    static_cast<nTSSG::cITSVisualEffectFull *>(instance)->SetResource(2, static_cast<cIGZUnknown *>(node));
    ApplyStateBytes(instance);
}

TSEffectRecordKey::TSEffectRecordKey(const std::string &firstText, const std::string &secondText, uint32_t value)
    : first(firstText), second(secondText), discriminator(value)
{
}

TSEffectRecordKey::TSEffectRecordKey(const TSEffectFindKey &key)
    : TSEffectRecordKey(key.firstText, key.secondText, key.discriminator)
{
}

TSEffectRecordKey::TSEffectRecordKey(const TSEffectRecordKey &other)
    : TSEffectRecordKey(other.first.mString, other.second.mString, other.discriminator)
{
}

TSEffectRecordValue::TSEffectRecordValue(void *object, uint32_t kindValue, uint8_t flagValue)
    : instance(object), kind(kindValue), flag(flagValue)
{
    if (instance) static_cast<nTSSG::cITSVisualEffectFull *>(instance)->AddRef();
}

TSEffectRecordValue::TSEffectRecordValue(const TSEffectRecordValue &other)
    : TSEffectRecordValue(other.instance, other.kind, other.flag)
{
}

TSEffectRecordValue::~TSEffectRecordValue()
{
    if (instance) static_cast<cIGZUnknown *>(instance)->Release();
}

namespace {
struct RecordKeyHash {
    size_t operator()(const TSEffectRecordKey &key) const
    {
        return RecordHash(key.first.mString, key.second.mString, key.discriminator);
    }
};
struct RecordKeyEqual {
    bool operator()(const TSEffectRecordKey &a, const TSEffectRecordKey &b) const
    {
        return a.first.mString == b.first.mString && a.second.mString == b.second.mString && a.discriminator == b.discriminator;
    }
};
using RecordMap = std::unordered_map<TSEffectRecordKey, TSEffectRecordValue, RecordKeyHash, RecordKeyEqual>;
static_assert(sizeof(RecordMap) == sizeof(TSEffectsRegistry));
static_assert(sizeof(RecordMap::value_type) == sizeof(TSEffectInsertValue));
} // namespace

// The library's insert (0xcc4e30, rehash 0xcc6c60, 0xcc6a80); a key already there changes nothing.
void cTSEffectsExtension::InsertRecord(const TSEffectFindKey &key, void *instance, uint32_t kind, uint8_t flag)
{
    const RecordMap::value_type value(std::piecewise_construct, std::forward_as_tuple(key),
                                      std::forward_as_tuple(instance, kind, flag));
    reinterpret_cast<RecordMap *>(&mRegistry)->insert(value);
}

// The library's destructor (0xcc5280, 0xcc4db0): the buckets, then every record with its reference, then the sentinel.
void cTSEffectsExtension::DestroyRegistry()
{
    reinterpret_cast<RecordMap *>(&mRegistry)->~RecordMap();
}

cIExtension *__cdecl cTSEffectsExtension::Create()
{
    return new cTSEffectsExtension;
}

cTSEffectsExtension::cTSEffectsExtension()
{
    ::new (&mRegistry) RecordMap;
}

cTSEffectsExtension::~cTSEffectsExtension()
{
    DestroyRegistry();
}

cTSEffectsExtension *cTSEffectsExtension::DeletingDestructor(uint32_t flags)
{
    this->cTSEffectsExtension::~cTSEffectsExtension();
    if (flags & 1) ::operator delete(this, kSize);
    return this;
}

bool cTSEffectsExtension::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == kEffectsIid) {
        *out = static_cast<cITSEffectsExtension *>(this);
        AddRef();
        return true;
    }
    return cExtension::QueryInterface(iid, out);
}

// Slot 15 is the folded return-zero body (0x2a58eb -> 0x6c6b0): the class does not copy itself.
cIExtension *cTSEffectsExtension::Clone() { return nullptr; }

// Slot 24 is the folded return-false body (0x25d659 -> 0x147480), not cExtension's true.
bool cTSEffectsExtension::IsPersistent() { return false; }

const char *cTSEffectsExtension::GetTypeName() { return "effectActions"; }

bool cTSEffectsExtension::IsKindOf(uint32_t iid)
{
    return iid == kEffectsIid || cExtension::IsKindOf(iid);
}

uint8_t cTSEffectsExtension::CaptureOwnerName()
{
    cIObjectGraphNode *const owner = GetOwner();
    // 0xae7900 (ours); the owner as the game passes it.
    const char *const displayName =
        nGZSceneGraph::GetNodeTag(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(owner));
    if (displayName) mText.mString.assign(displayName);
    else mText.Sprintf("node 0x%08x", reinterpret_cast<uintptr_t>(owner));
    return 1;
}
uint8_t cTSEffectsExtension::Dispatch(uint32_t operation, const char *name, const char *nodeName, uint32_t kind,
                                      uint32_t discriminator, uint32_t flag)
{
    switch (operation) {
    case 0: {
        void *instance = FindEffect(name, nodeName, discriminator);
        if (!instance) instance = CreateEffect(kind, name, nodeName, discriminator, flag);
        if (!instance) return 0;
        static_cast<nTSSG::cITSVisualEffectFull *>(instance)->StartEffect(0);
        return 1;
    }
    case 1: {
        void *const instance = FindEffect(name, nodeName, discriminator);
        if (!instance) return 0;
        static_cast<nTSSG::cITSVisualEffectFull *>(instance)->StopEffect(0);
        return 1;
    }
    case 2: {
        void *instance = FindEffect(name, nodeName, discriminator);
        if (!instance) instance = CreateEffect(kind, name, nodeName, discriminator, 0);
        if (!instance) return 0;
        static_cast<nTSSG::cITSVisualEffectFull *>(instance)->StartEffect(1);
        return 1;
    }
    case 3: {
        void *const instance = FindEffect(name, nodeName, discriminator);
        if (!instance) return 0;
        static_cast<nTSSG::cITSVisualEffectFull *>(instance)->StopEffect(1);
        return static_cast<uint8_t>(RemoveEffect(name, nodeName, discriminator));
    }
    case 4: {
        // A standalone effect: made and started, not registered; the instance is released again on the way out.
        auto *const effects = GetEffectsManagerService();
        void *instance = nullptr;
        void *const node = FindEffectNode(nodeName, GetOwner());
        if (node && effects) {
            if (effects->CreateVisualEffect(name, &instance)) {
                ConfigureInstance(instance, node);
                static_cast<nTSSG::cITSVisualEffectFull *>(instance)->StartEffect(0);
                if (instance) static_cast<cIGZUnknown *>(instance)->Release();
                return 1;
            }
        }
        if (instance) static_cast<cIGZUnknown *>(instance)->Release();
        return 0;
    }
    default:
        return 0;
    }
}
void *cTSEffectsExtension::CreateEffect(uint32_t kind, const char *name, const char *nodeName, uint32_t discriminator,
                                        uint8_t flag)
{
    void *const node = FindEffectNode(nodeName, GetOwner());
    if (!node) return nullptr;
    TSEffectFindKey key{};
    key.firstText.assign(name);
    key.secondText.assign(nodeName ? nodeName : "");
    key.discriminator = discriminator;
    TSEffectFindResult found{};
    FindRecord(&found, &key, RecordHash(key.firstText, key.secondText, key.discriminator));
    if (found.found) return nullptr;

    auto *const effects = GetEffectsManagerService();
    void *instance = nullptr;
    void *result = nullptr;
    if (effects) {
        // The manager's factory name: the debug stand-in while the debug byte (face +0x2b) is set.
        const char *const factoryName = mState.debugEffect ? "debugEffect" : name;
        if (effects->CreateVisualEffect(factoryName, &instance)) {
            ConfigureInstance(instance, node);
            // The first record switches the extension to bound (face +0x10 is the registry's count).
            if (mRegistry.count == 0 && mState.bound == 0)
                mState.bound = 1;
            InsertRecord(key, instance, kind, flag);
            result = instance;
        }
    }
    if (instance) static_cast<cIGZUnknown *>(instance)->Release();
    return result;
}
void *cTSEffectsExtension::FindEffectNode(const char *name, void *node)
{
    if (!name || !*name || _stricmp(name, "locator") == 0)
        return node;
    return nGZSceneGraph::FindNodeByName(name, static_cast<nGZSceneGraph::cICompositionTreeNode *>(node), 0xf);
}
bool cTSEffectsExtension::CollectDiscriminators(const uint16_t *name, std::vector<uint16_t> *out)
{
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        const uint16_t *candidate = reinterpret_cast<const uint16_t *>(reinterpret_cast<const cIGZString *>(&record->nameProviderVTable)->ToChar());
        const uint16_t *left = candidate;
        const uint16_t *right = name;
        while (*left && *left == *right) { ++left; ++right; }
        if (*left == *right) out->push_back(static_cast<uint16_t>(record->hashValue));
    }
    return !out->empty();
}
bool cTSEffectsExtension::RemoveByInstance(void *instance)
{
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (record->instance == instance) {
            static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->StopEffect(1);
            TSEffectRecord *next;
            RemoveRecord(&next, record);
            return 1;
        }
    }
    return 0;
}
uint32_t cTSEffectsExtension::RemoveEffect(const char *first, const char *second, uint32_t discriminator)
{
    TSEffectFindKey key{};
    key.firstText.assign(first);
    key.secondText.assign(second ? second : "");
    key.discriminator = discriminator;
    const uint32_t hash = static_cast<uint32_t>(std::hash<std::string>{}(key.firstText)) |
                          static_cast<uint32_t>(std::hash<std::string>{}(key.secondText)) |
                          static_cast<uint32_t>(std::hash<uint32_t>{}(key.discriminator));
    TSEffectFindResult result{};
    FindRecord(&result, &key, hash);
    if (auto *record = result.found) {
        if (record->instance) {
            if (static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->IsEffectRunning()) {
                static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->StopEffect(1);
            }
        }
        TSEffectRecord *next;
        RemoveRecord(&next, record);
    }
    // 0xcc6620 explicitly clears AL on every exit; callers observe this byte result.
    return 0;
}
void *cTSEffectsExtension::FindEffect(const char *first, const char *second, uint32_t discriminator)
{
    TSEffectFindKey key{};
    key.firstText.assign(first);
    key.secondText.assign(second ? second : "");
    key.discriminator = discriminator;
    const uint32_t hash = static_cast<uint32_t>(std::hash<std::string>{}(key.firstText)) |
                          static_cast<uint32_t>(std::hash<std::string>{}(key.secondText)) |
                          static_cast<uint32_t>(std::hash<uint32_t>{}(key.discriminator));
    TSEffectFindResult result{};
    FindRecord(&result, &key, hash);
    return result.found ? result.found->instance : nullptr;
}
void cTSEffectsExtension::StopByKind(uint8_t flag, int32_t kind)
{
    if (flag != 0) {
        RemoveByKind(static_cast<uint32_t>(kind));
        return;
    }
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (kind != 0 && static_cast<int32_t>(record->kind) != kind) continue;
        if (!record->instance) continue;
        if (static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->IsEffectRunning() && record->flag == 0)
            static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->StopEffect(0);
    }
}
void cTSEffectsExtension::RemoveByKind(uint32_t kind)
{
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel;) {
        auto *const next = record->next;
        if ((kind == 0 || record->kind == kind) && record->instance) {
            if (static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->IsEffectRunning() && record->flag == 0) {
                static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->StopEffect(1);
                void *const instance = record->instance;
                record->instance = nullptr;
                if (instance) static_cast<cIGZUnknown *>(instance)->Release();
                TSEffectRecord *removedNext;
                RemoveRecord(&removedNext, record);
            }
        }
        record = next;
    }
}
void cTSEffectsExtension::ReleaseUnused(uint8_t flag)
{
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel;) {
        auto *const next = record->next;
        if (record->kind != 1) {
            if (!record->instance) {
                TSEffectRecord *removedNext;
                RemoveRecord(&removedNext, record);
            } else {
                const bool active = static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->IsEffectRunning() != 0;
                if (!active || (flag != 0 && static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->Slot6() != 0)) {
                    static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->AddRef();
                    const int32_t references = static_cast<int32_t>(static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->Release());
                    if (references < 3) {
                        void *const instance = record->instance;
                        record->instance = nullptr;
                        static_cast<nTSSG::cITSVisualEffectFull *>(instance)->Release();
                        TSEffectRecord *removedNext;
                        RemoveRecord(&removedNext, record);
                    }
                }
            }
        }
        record = next;
    }
}
void cTSEffectsExtension::SetHidden(uint32_t value)
{
    auto *const byte = &mState.hidden;
    if (*byte == static_cast<uint8_t>(value)) return;
    *byte = static_cast<uint8_t>(value);
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (record->instance) {
            static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->SetHidden(value);
        }
    }
}
void cTSEffectsExtension::SetSuspended(uint32_t value)
{
    auto *const byte = &mState.suspended;
    if (*byte == static_cast<uint8_t>(value)) return;
    *byte = static_cast<uint8_t>(value);
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (record->instance) {
            static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->SetSuspended(value);
        }
    }
}
void cTSEffectsExtension::SendEvent(uint32_t event, const float *values, uint32_t count)
{
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (record->instance) {
            static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->Event(event, values, count);
        }
    }
}
void cTSEffectsExtension::SetResource(uint32_t kind, cIGZUnknown *resource)
{
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (record->instance) {
            static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->SetResource(kind, resource);
        }
    }
}
void cTSEffectsExtension::Unbind()
{
    // The original slot is entered through the +0x18 effects face and tests face+0x28.
    auto *const bound = &mState.bound;
    if (*bound == 0) return;
    *bound = 0;
    ReleaseUnused(0);
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (!record->instance) continue;
        static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->StopEffect(1);
        static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->SetResource(2, nullptr);
    }
}
void cTSEffectsExtension::Bind()
{
    auto *const bound = &mState.bound;
    if (*bound != 0) return;
    *bound = 1;
    void *const owner = GetOwner();
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (!record->instance) continue;
        void *const node = FindEffectNode(record->secondText.c_str(), owner);
        if (!node) continue;
        static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->SetResource(2, static_cast<cIGZUnknown *>(node));
        static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->StartEffect(1);
    }
}
uint8_t cTSEffectsExtension::IsBound() { return mState.bound; }
uint8_t cTSEffectsExtension::HasRunningEffects()
{
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (!record->instance) continue;
        if (static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->IsEffectRunning()) return 1;
    }
    return 0;
}
void cTSEffectsExtension::ReadRecords(void *stream)
{
    // The original dereferences a null framework or common system unchecked; here the manager is then null.
    auto *const effects = GetEffectsManagerService();
    nTSSG::SGLocalString first, second;
    void *instance = nullptr;
    uint16_t version = 0;
    As<ifaces::cIGZIStream>(stream)->GetUint16(&version);
    uint32_t count = 0;
    if (static_cast<uint16_t>(version - 1) < 2) {
        As<ifaces::cIGZIStream>(stream)->GetUint32(&count);
        if (count - 1 < 999) {
            for (uint32_t index = 0; index < count; ++index) {
                uint32_t discriminator = 0, kind = 0;
                // A version 1 stream has no flag byte; the original then stores an uninitialised stack byte, 0 here.
                uint8_t flag = 0;
                As<ifaces::cIGZIStream>(stream)->GetGZStr(&first.value);
                As<ifaces::cIGZIStream>(stream)->GetGZStr(&second.value);
                As<ifaces::cIGZIStream>(stream)->GetUint32(&discriminator);
                As<ifaces::cIGZIStream>(stream)->GetUint32(&kind);
                if (version > 1) As<ifaces::cIGZIStream>(stream)->GetUint8(&flag);
                TSEffectFindKey key{};
                key.firstText = first.value.mString;
                key.secondText = second.value.mString;
                key.discriminator = discriminator;
                TSEffectFindResult found{};
                FindRecord(&found, &key, RecordHash(key.firstText, key.secondText, discriminator));
                if (!found.found && effects) {
                    void *const previous = instance;
                    instance = nullptr;
                    if (previous) static_cast<cIGZUnknown *>(previous)->Release();
                    if (effects->CreateVisualEffect(first.Text(), &instance)) {
                        ApplyStateBytes(instance);
                        InsertRecord(key, instance, kind, flag);
                    }
                }
            }
        }
    }
    if (instance) static_cast<cIGZUnknown *>(instance)->Release();
}
void cTSEffectsExtension::WriteRecords(void *writer)
{
    ReleaseUnused(1);
    As<ifaces::cIGZOStream>(writer)->SetUint16(2);
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    uint32_t count = 0;
    for (auto *record = sentinel->next; record != sentinel; record = record->next)
        if (record->kind != 1) ++count;
    As<ifaces::cIGZOStream>(writer)->SetUint32(count);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        if (record->kind == 1) continue;
        As<ifaces::cIGZOStream>(writer)->SetGZStr(&record->firstTextVTable);
        As<ifaces::cIGZOStream>(writer)->SetGZStr(&record->nameProviderVTable);
        As<ifaces::cIGZOStream>(writer)->SetUint32(record->hashValue);
        As<ifaces::cIGZOStream>(writer)->SetUint32(record->kind);
        As<ifaces::cIGZOStream>(writer)->SetUint8(record->flag);
    }
}
void cTSEffectsExtension::SetDebugEffect(uint8_t value) { mState.debugEffect = value; }
void cTSEffectsExtension::SetUnidentified44(uint32_t value) { mUnidentified44 = value; }
std::string cTSEffectsExtension::StatusText()
{
    nTSSG::SGLocalString status, line;
    status.value.Sprintf("Effects status for '%s':\n", mText.mString.c_str());
    if (mState.bound != 0) status.value.mString.append("  Effects are bound.\n", 21);
    else status.value.mString.append("  Effects are unbound.\n", 23);
    auto *const sentinel = static_cast<TSEffectRecord *>(mRegistry.sentinel);
    for (auto *record = sentinel->next; record != sentinel; record = record->next) {
        line.value.Sprintf("  %s/%s/0x%08x/0x%08x", record->firstText.c_str(), record->secondText.c_str(), record->kind,
                           record->hashValue);
        status.value.mString.append(line.value.mString.c_str(), line.value.mString.size());
        if (!record->instance) status.value.mString.append(" is not instantiated\n", 21);
        else if (static_cast<nTSSG::cITSVisualEffectFull *>(record->instance)->IsEffectRunning()) status.value.mString.append(" is started\n", 12);
        else status.value.mString.append(" is stopped\n", 12);
    }
    return status.value.mString;
}
// The text is built and dropped, as in the original; only the instances' IsActive calls are seen from outside.
void cTSEffectsExtension::BuildStatusText() { (void)StatusText(); }

cTSEffectsExtension *__fastcall cTSEffectsExtensionAdapters::Construct(cTSEffectsExtension *self, void *, uint32_t mostDerived)
{
    return ::new (self) cTSEffectsExtension();
}
void __fastcall cTSEffectsExtensionAdapters::Destruct(cTSEffectsExtension *self, void *)
{
    self->cTSEffectsExtension::~cTSEffectsExtension();
}
void *__cdecl cTSEffectsExtensionAdapters::FindEffectNode(const char *name, void *node)
{
    if (!name || !*name || _stricmp(name, "locator") == 0)
        return node;
    return nGZSceneGraph::FindNodeByName(name, static_cast<nGZSceneGraph::cICompositionTreeNode *>(node), 0xf);
}
TSEffectFindResult *__fastcall cTSEffectsExtensionAdapters::FindRecord(void *registry, void *, TSEffectFindResult *result,
                                                                        const TSEffectFindKey *key, uint32_t hash)
{
    auto *self = reinterpret_cast<cTSEffectsExtension *>(static_cast<uint8_t *>(registry) - 0x20);
    return self->FindRecord(result, key, hash);
}
TSEffectRecord **__fastcall cTSEffectsExtensionAdapters::RemoveRecord(void *registry, void *, TSEffectRecord **result,
                                                                      TSEffectRecord *record)
{
    auto *self = reinterpret_cast<cTSEffectsExtension *>(static_cast<uint8_t *>(registry) - 0x20);
    return self->RemoveRecord(result, record);
}

} // namespace nGZSceneGraph
