#pragma once

#include "rz/cRZString.h"
#include "sg/cExtension.h"
#include "ts/cITSEffectsExtension.h"

#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>

namespace nGZSceneGraph {

struct TSEffectFindKey;
struct TSEffectFindResult;

struct TSEffectsRegistry {
    float maxLoadFactor;
    void *sentinel;
    uint32_t count;
    void *buckets;
    void *bucketEnd;
    void *bucketCapacityEnd;
    uint32_t bucketMask;
    uint32_t bucketCount;
};
static_assert(sizeof(TSEffectsRegistry) == 0x20);

struct TSEffectRecord {
    TSEffectRecord *next, *previous;
    void *firstTextVTable; // +0x08, inline cRZString face
    std::string firstText;
    uint32_t firstRefCount;
    void *nameProviderVTable; // +0x28, inline interface vptr; slot 5 returns the record's UTF-16 name
    std::string secondText;
    uint32_t secondRefCount;
    uint32_t hashValue;
    void *instance;
    uint32_t kind;
    uint8_t flag;
};
struct TSEffectFindKey {
    uint32_t firstStringTable;
    std::string firstText;
    uint32_t firstCountAndSecondTable[2];
    std::string secondText;
    uint32_t secondRefCount;
    uint32_t discriminator;
};
struct TSEffectFindResult { TSEffectRecord *next; TSEffectRecord *found; };
static_assert(sizeof(TSEffectRecord) == 0x58 && offsetof(TSEffectRecord, firstText) == 0x0c &&
              offsetof(TSEffectRecord, secondText) == 0x2c && offsetof(TSEffectRecord, hashValue) == 0x48 &&
              offsetof(TSEffectRecord, instance) == 0x4c && offsetof(TSEffectRecord, kind) == 0x50 &&
              offsetof(TSEffectRecord, flag) == 0x54);
static_assert(sizeof(TSEffectFindKey) == 0x44 && offsetof(TSEffectFindKey, firstText) == 4 &&
              offsetof(TSEffectFindKey, secondText) == 0x24 && offsetof(TSEffectFindKey, discriminator) == 0x40);
static_assert(sizeof(TSEffectFindResult) == 8);

// A record's payload as the registry's element type (0x50 bytes): TSEffectsRegistry is a std::unordered_map of these, and
// TSEffectRecord is its list node. A record holds a reference on its instance.
struct TSEffectRecordKey {
    explicit TSEffectRecordKey(const TSEffectFindKey &key);
    TSEffectRecordKey(const std::string &firstText, const std::string &secondText, uint32_t value);
    TSEffectRecordKey(const TSEffectRecordKey &other);
    cRZString first;
    cRZString second;
    uint32_t discriminator;
};
struct TSEffectRecordValue {
    TSEffectRecordValue(void *object, uint32_t kindValue, uint8_t flagValue);
    TSEffectRecordValue(const TSEffectRecordValue &other);
    ~TSEffectRecordValue();
    void *instance;
    uint32_t kind;
    uint8_t flag;
};
using TSEffectInsertValue = std::pair<const TSEffectRecordKey, TSEffectRecordValue>;
static_assert(sizeof(TSEffectInsertValue) == 0x50 && offsetof(TSEffectInsertValue, second) == 0x44);

#pragma warning(push)
#pragma warning(disable : 4250)
class cTSEffectsExtension : public cExtension, public cITSEffectsExtension {
public:
    static constexpr uint32_t kSize = 0x70;
    static constexpr uint32_t kVTable = 0xeb8d4c;
    static constexpr uint32_t kReferentVTable = 0xeb8d54;
    static constexpr uint32_t kEffectsVTable = 0xeb8d74;
    static constexpr uint32_t kEffectsFaceVTable = 0xeb8dd4;
    static constexpr uint32_t kEffectsIid = cITSEffectsExtension::kIid;

    static cIExtension *__cdecl Create(); // 0xcc5db0: the factory of class 0xabb263da

    cTSEffectsExtension();
    ~cTSEffectsExtension() override;
    void InsertRecord(const TSEffectFindKey &key, void *instance, uint32_t kind, uint8_t flag);
    void DestroyRegistry();
    cTSEffectsExtension *DeletingDestructor(uint32_t flags);
    TSEffectFindResult *FindRecord(TSEffectFindResult *result, const TSEffectFindKey *key, uint32_t hash);
    TSEffectRecord **RemoveRecord(TSEffectRecord **result, TSEffectRecord *record);

    bool QueryInterface(uint32_t iid, void **out) override;
    cIExtension *Clone() override;
    bool IsPersistent() override;
    const char *GetTypeName() override;
    bool IsKindOf(uint32_t iid) override;
    uint8_t CaptureOwnerName() override;
    uint8_t Dispatch(uint32_t operation, const char *name, const char *nodeName, uint32_t kind, uint32_t discriminator, uint32_t flag) override;
    void *CreateEffect(uint32_t kind, const char *name, const char *nodeName, uint32_t discriminator, uint8_t flag) override;
    bool CollectDiscriminators(const uint16_t *, std::vector<uint16_t> *) override;
    void *FindEffectNode(const char *, void *);
    bool RemoveByInstance(void *) override;
    uint32_t RemoveEffect(const char *, const char *, uint32_t) override;
    void *FindEffect(const char *, const char *, uint32_t) override;
    void StopByKind(uint8_t, int32_t) override;
    void RemoveByKind(uint32_t) override;
    void ReleaseUnused(uint8_t) override;
    void SetHidden(uint32_t) override;
    void SetSuspended(uint32_t) override;
    void SendEvent(uint32_t event, const float *values, uint32_t count) override;
    void SetResource(uint32_t kind, cIGZUnknown *resource) override;
    void Unbind() override;
    void Bind() override;
    uint8_t IsBound() override;
    uint8_t HasRunningEffects() override;
    void ReadRecords(void *stream) override;
    void WriteRecords(void *) override;
    void SetDebugEffect(uint8_t) override;
    void SetUnidentified44(uint32_t) override;
    void BuildStatusText() override;

    // 0xcc5810's text, kept for tests: what BuildStatusText builds and drops.
    std::string StatusText();

    TSEffectsRegistry mRegistry; // +0x20
    struct State {
        uint8_t bound, hidden, suspended, debugEffect;
    } mState{};
    uint32_t mUnidentified44 = 6; // UNKNOWN: written by slot 21 (0x2108e0), no observed reader.
    cRZString mText;             // +0x48

private:
    void ApplyStateBytes(void *instance);                      // the state bytes (+0x42, +0x41) to the instance's slots 7 and 8
    void ConfigureInstance(void *instance, void *node);        // slot 14 (2, node), then ApplyStateBytes
};
#pragma warning(pop)
static_assert(sizeof(cTSEffectsExtension) == cTSEffectsExtension::kSize, "cTSEffectsExtension size");
static_assert(offsetof(cTSEffectsExtension, mRegistry) == 0x20, "registry offset");
static_assert(offsetof(cTSEffectsExtension, mText) == 0x48, "text offset");


struct cTSEffectsExtensionAdapters {
    static cTSEffectsExtension *__fastcall Construct(cTSEffectsExtension *, void *, uint32_t);
    static void __fastcall Destruct(cTSEffectsExtension *, void *);
    static void *__cdecl FindEffectNode(const char *name, void *node);
    static TSEffectFindResult *__fastcall FindRecord(void *registry, void *, TSEffectFindResult *result,
                                                     const TSEffectFindKey *key, uint32_t hash);
    static TSEffectRecord **__fastcall RemoveRecord(void *registry, void *, TSEffectRecord **result, TSEffectRecord *record);
};

} // namespace nGZSceneGraph
