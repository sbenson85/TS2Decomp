#pragma once
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"
#include "cas/NameVector.h"

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

struct ServiceRefVector; // simantics/ServiceRefVector.h

namespace nTSCASCore {

// A name and a weight: a cRZString followed by a float (slot 35 reads the string's text and the float at +0x20).
struct NamedWeight {
    cRZString mName;
    float mWeight;
};
static_assert(offsetof(NamedWeight, mWeight) == 0x20, "NamedWeight layout");

// Containers whose memory comes from the allocator service (the original's node and buffer allocators call its slot 3,
// the frees slot 4).
template <typename T> using CasAlloc = GZServiceAllocator<T>;

// One item of a kind-5 record of the modifier stack.
struct BodyPartItem {
    cRZString mFirst;    // +0x00
    cRZString mSecond;   // +0x20
    uint32_t mValue = 0; // +0x40

    BodyPartItem() = default;
    BodyPartItem(const BodyPartItem &) = default;
    BodyPartItem &operator=(const BodyPartItem &other) // a cRZString is not assigned: its text is
    {
        mFirst.mString = other.mFirst.mString;
        mSecond.mString = other.mSecond.mString;
        mValue = other.mValue;
        return *this;
    }
};
static_assert(sizeof(BodyPartItem) == 0x44, "BodyPartItem layout");
using BodyPartItemVector = std::vector<BodyPartItem, CasAlloc<BodyPartItem>>;

using IdVector = std::vector<uint32_t, CasAlloc<uint32_t>>;
using ServiceString = std::basic_string<char, std::char_traits<char>, CasAlloc<char>>; // GZServiceString, 0x18 bytes
using ServiceStringVector = std::vector<ServiceString, CasAlloc<ServiceString>>;

// A 16-byte id (the GUIDs of parts and keys).
struct CasGuid {
    uint32_t mWords[4];
    bool operator<(const CasGuid &other) const { return std::memcmp(mWords, other.mWords, sizeof(mWords)) < 0; } // 0xce07f0
};
using GuidVector = std::vector<CasGuid, CasAlloc<CasGuid>>;

// nTSCASCore::cITSCASBodyPartSystem (iid 0xcb7d64f8): the 89-slot face at +0x1c (game vftable 0xeba198). Slots 3-88 in slot
// order with the bodies' signatures (BodyPartSystemIface above: `ret N` / 4 stack words each). The folded getters and
// setters (55, 57, 61, 68, 69, 73, 75) and the empty slot 79 are the class's own inline overrides.
class cITSCASBodyPartSystem : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xcb7d64f8;

    virtual void ClearData(uint32_t flags) = 0;                                                    // 3
    virtual void LoadFaceData() = 0;                                                               // 4
    virtual void ImportPartData(void *source, const char *name) = 0;                               // 5
    virtual void EraseAgeName(const char *name) = 0;                                               // 6
    virtual bool HasAgeName(const char *name) = 0;                                                 // 7
    virtual bool HasActiveMorph(const char *name) = 0;                                             // 8
    virtual void ResetState() = 0;                                                                 // 9
    virtual void ClearRegionMasks() = 0;                                                           // 10
    virtual const char *GetText() = 0;                                                             // 11
    virtual void SaveSnapshot(int32_t id) = 0;                                                     // 12
    virtual bool RestoreSnapshot(int32_t id) = 0;                                                  // 13
    virtual void PopEntry(uint32_t moveToRedo) = 0;                                                // 14
    virtual void RedoEntry() = 0;                                                                  // 15
    virtual void ClearStacks() = 0;                                                                // 16
    virtual bool ClearPartWeight(int32_t value, int32_t category) = 0;                             // 17
    virtual int32_t StackCount() = 0;                                                              // 18
    virtual int32_t RedoStackCount() = 0;                                                          // 19
    virtual void RefreshPart(uint32_t a, uint32_t b, uint32_t id) = 0;                             // 20
    virtual void VisitIds(uint32_t a, uint32_t b) = 0;                                             // 21
    virtual void ApplyAll(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4, uint32_t p5, uint32_t p6) = 0; // 22
    virtual void ApplyAllPasses(uint32_t p1, uint32_t p2, uint32_t p3, uint32_t p4) = 0;           // 23
    virtual void ApplyPart(uint32_t kind, uint32_t key, uint32_t id, uint8_t allKinds, uint8_t allKeys, uint8_t allIds,
                           uint8_t rebuild, uint8_t refresh, uint8_t firstPass, uint8_t resetIndex) = 0; // 24
    virtual bool RebuildPartMaterials(uint32_t kind, uint32_t key, uint32_t materialArg, uint8_t applyToParts) = 0; // 25
    virtual const char *CreateSkinMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name, uint32_t keyArg,
                                           uint8_t eyeGizmo) = 0;                                     // 26
    virtual const char *CreateHairMaterial(const char *baseMaterial, cIGZUnknown *segment, const char *name, uint32_t keyArg,
                                           uint32_t a, uint32_t b, uint32_t species, uint8_t hair) = 0; // 27
    virtual void ApplyOutfitProperties(const char *baseMaterial, uint8_t reset) = 0;                  // 28
    virtual void CopyFrom(void *source, uint8_t resetBlocks, uint8_t copyWord, uint8_t copyKeys, uint8_t copyNamed,
                          uint8_t copyItems, uint8_t copyNames5) = 0;                              // 29
    virtual uint8_t ApplyToAllParts(void *target) = 0;                                             // 30
    virtual void RefreshGeometry(uint32_t kind, uint32_t key, uint32_t id, uint32_t partId) = 0;   // 31
    virtual void PushMarker() = 0;                                                                 // 32
    virtual void PushKind5(const void *items) = 0;                                                 // 33
    virtual bool ItemsMatchNewestKind5(const BodyPartItemVector *items) = 0;                       // 34
    virtual void PushKind6(const NamedWeight *source) = 0;                                         // 35
    virtual bool MatchesNewestKind6(const NamedWeight *named) = 0;                                 // 36
    virtual void ApplyPartGuid(const uint32_t *guid, uint8_t on, uint8_t asNew) = 0;               // 37
    virtual void ApplyGuidText(const char *text, uint32_t a, uint32_t b) = 0;                      // 38
    virtual void ClearGuidPartWeights(const uint32_t *guid) = 0;                                   // 39
    virtual uint32_t IsGuidApplied(uint32_t a, uint32_t b, const char *guidText) = 0;              // 40
    virtual void ApplyModifierTexts(const NameVector *texts) = 0;                                  // 41
    virtual void ExportModifierTexts(NameVector *out) = 0;                                         // 42
    virtual void ApplyNamesValue0B(const NameVector *names) = 0;                                   // 43
    virtual void CollectNamesValue0B(NameVector *out) = 0;                                         // 44
    virtual void ApplyNamesValue5(const NameVector *names) = 0;                                    // 45
    virtual void CollectNamesValue5(NameVector *out) = 0;                                          // 46
    virtual void PushKind0(const char *name) = 0;                                                  // 47
    virtual void AddMorph(const char *name, float weight, uint8_t merge) = 0;                      // 48
    virtual void AddNamedWeight(const char *name, float weight) = 0;                               // 49
    virtual float SumNamedWeights(const char *name, uint32_t unused) = 0;                          // 50
    virtual float TopMorphWeight(const char *name) = 0;                                            // 51
    virtual void *GetPart(uint32_t a, uint32_t b, uint32_t id) = 0;                                // 52
    virtual void CollectLinkedParts(uint32_t a, uint32_t b, uint32_t id, ::ServiceRefVector *objects, IdVector *values,
                                    GuidVector *guids) = 0;                                        // 53
    virtual void StoreBlockB8(const void *src) = 0;                                                // 54
    virtual const void *GetBlockB8() = 0;                                                          // 55 (folded 0x418bd0)
    virtual void StoreBlockD8(const void *src) = 0;                                                // 56
    virtual const void *GetBlockD8() = 0;                                                          // 57 (folded 0x60d700)
    virtual void StoreKey(uint32_t index, const void *key) = 0;                                    // 58
    virtual const void *GetKey(uint32_t index) = 0;                                                // 59
    virtual void StoreDword108(uint32_t value) = 0;                                                // 60
    virtual uint32_t GetDword108() = 0;                                                            // 61 (folded 0x418b60)
    virtual void StoreByte10C(uint8_t value) = 0;                                                  // 62
    virtual void CheckRegionPairs(void *outfitA, void *outfitB, const ServiceStringVector *flags,
                                  ServiceStringVector *out) = 0;                                   // 63
    virtual void SetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float low, float high) = 0; // 64
    virtual void GetOffsetLimits(uint32_t kind, uint32_t key, const char *first, const char *second, float *low, float *high) = 0; // 65
    virtual void CollectRecordTexts(ServiceStringVector *out) = 0;                                 // 66
    virtual void StoreByte129(uint8_t value) = 0;                                                  // 67
    virtual void SetByte120(uint8_t value) = 0;                                                    // 68 (folded 0x4e7f40)
    virtual uint8_t GetByte120() = 0;                                                              // 69 (folded 0x1cc650, the raw byte)
    virtual uint32_t ByteGate120(int32_t mode) = 0;                                                // 70
    virtual void SetAge(uint32_t code) = 0;                                                        // 71
    virtual uint32_t AgeMask() = 0;                                                                // 72
    virtual IdVector *GetIds() = 0;                                                                // 73 (folded 0x4a6cf0)
    virtual void StoreBlockC8(const void *src) = 0;                                                // 74
    virtual const void *GetBlockC8() = 0;                                                          // 75 (folded 0x931190)
    virtual void ExportPointDeltas(void *source, void *target) = 0;                                // 76
    virtual void ExportPointPositions(void *source, void *target) = 0;                             // 77
    virtual void ExportPositionsByUv(void *source, void *target, uint32_t mode) = 0;               // 78
    virtual void Unused79(uint32_t a, uint32_t b, uint32_t c, uint32_t d) = 0;                     // 79 (folded 0x16a930, ret 0x10)
    virtual bool AverageWeightedOffset(uint32_t kind, uint32_t key, uint32_t id, const char *region, float *out) = 0; // 80
    virtual uint8_t ApplyToChildren(uint32_t a, uint32_t b, void *target) = 0;                     // 81
    virtual bool ApplyBoneAdjusts(uint32_t kind, uint32_t key, uint32_t id, void *target) = 0;     // 82
    virtual bool GetNodeTransform(uint32_t a, uint32_t b, const char *name, void *position, void *rotation) = 0; // 83
    virtual bool ExportFaceObj(const char *path, uint32_t kind, uint32_t key) = 0;                 // 84
    virtual void ReportVertexIds(const char *name, void *out) = 0;                                 // 85
    virtual void ReportGroupVertexIds(const char *name, uint32_t group, void *out) = 0;            // 86
    virtual void ReportRegionMasks(const char *regions, void *out) = 0;                            // 87
    virtual void ReportBones(void *out) = 0;                                                       // 88
};

} // namespace nTSCASCore
