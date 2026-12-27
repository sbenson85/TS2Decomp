#pragma once
#include "cas/cTSCASBodyPartSystemTypes.h" // PartPoint, PartPointVector
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistResource.h"

#include <cstddef>
#include <cstdint>
#include <map>
#include <vector>

// nTSCASCore::cTSBodyPartData (0x2c bytes, vtable 0xeba0e4, /O2, RVAs 1.18.0.187): points for the vertices of a Sim's body
// parts, by part id: what a sculpted face changes. A resource of record type 0xcccef852, read and written by
// cTSBodyPartDataFactory; the body part system's export slots (76 to 78) turn one kind of points into another.
//
// Standalone shape (docs/standalone-shape.md). The game builds these in the factory (ours) and in Create, whose address
// cTSCASCOMDirector registers: every one carries our vtable and no slot needs a hook.
namespace nTSCASCore {

// nTSCASCore::cITSBodyPartData (iid 0xaccef84c): the interface, after the persist resource's twelve slots.
class cITSBodyPartData : public cIGZPersistResource {
public:
    static constexpr uint32_t kInterfaceId = 0xaccef84c;

    // A copy of `points` for part `id`; null drops what the part had.
    virtual void SetPoints(uint32_t id, const PartPointVector *points) = 0; // slot 12
    virtual const PartPointVector *GetPoints(uint32_t id) = 0;              // slot 13: null for a part without points
    virtual const std::vector<uint32_t> *GetIds() = 0;                      // slot 14: the parts, in the order they were set
    // A part id is four bytes: the kind (an age code), the key (a gender code), the shape's level and the part. A young
    // adult (7) shares the adult's parts (3) when `youngAdultAsAdult`.
    virtual uint32_t MakeId(uint32_t kind, uint8_t key, uint8_t level, uint32_t part, bool youngAdultAsAdult) = 0; // slot 15
    // slot 16 (eax-ignored: 0xcfa290 only leaves its last argument there)
    virtual void SplitId(uint32_t id, uint32_t *kind, uint32_t *key, uint32_t *level, uint32_t *part) = 0;
    virtual void RemovePoints(uint32_t id) = 0;                             // slot 17
    virtual void Clear() = 0;                                               // slot 18
    virtual ~cITSBodyPartData() = default;                                  // slot 19
    virtual void CopyFrom(cITSBodyPartData *source) = 0;                    // slot 20
};

class cTSBodyPartData : public cITSBodyPartData {
public:
    static constexpr uint32_t kVTable = 0xeba0e4;
    static constexpr uint32_t kResourceType = 0xcccef852;

    static cTSBodyPartData *__cdecl Create(); // 0xcebbc0

    cTSBodyPartData();           // 0xcdde50
    ~cTSBodyPartData() override; // 0xcdfa90; slot 19, the deleting destructor 0xce0950
    cTSBodyPartData(const cTSBodyPartData &) = delete;
    cTSBodyPartData &operator=(const cTSBodyPartData &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xcf5ed0
    uint32_t AddRef() override;                              // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x44cc60

    // cIGZPersistResource: the resource's own key (all folded with other classes' accessors)
    cGZPersistResourceKey GetKey() override;                // slot 3, 0x1ebbd0
    bool SetKey(const cGZPersistResourceKey &key) override; // slot 4
    uint32_t GetType() override;                            // slot 5
    uint32_t GetGroup() override;                           // slot 6
    uint32_t GetInstance() override;                        // slot 7
    bool SetType(uint32_t type) override;                   // slot 8
    bool SetGroup(uint32_t group) override;                 // slot 9
    bool SetInstance(uint32_t instance) override;           // slot 10
    uint32_t GetRefCount() override;                        // slot 11

    // cITSBodyPartData
    void SetPoints(uint32_t id, const PartPointVector *points) override; // slot 12, 0xcf7f30
    const PartPointVector *GetPoints(uint32_t id) override;              // slot 13, 0xcf1d40
    const std::vector<uint32_t> *GetIds() override;                      // slot 14, folded
    uint32_t MakeId(uint32_t kind, uint8_t key, uint8_t level, uint32_t part,
                    bool youngAdultAsAdult) override;                    // slot 15, 0xce5bb0
    void SplitId(uint32_t id, uint32_t *kind, uint32_t *key, uint32_t *level, uint32_t *part) override; // slot 16, 0xcfa290
    void RemovePoints(uint32_t id) override;                             // slot 17, 0xce9580
    void Clear() override;                                               // slot 18, 0xce9500
    void CopyFrom(cITSBodyPartData *source) override;                    // slot 20, 0xcea2a0

    uint32_t mRefCount = 0;                     // +0x04
    cGZPersistResourceKey mKey{};               // +0x08
    std::vector<uint32_t> mIds;                 // +0x18  the keys of mPoints, in the order they were set
    std::map<uint32_t, PartPointVector> mPoints; // +0x24  (nodes from operator new, 0x20 bytes)
};
static_assert(sizeof(cTSBodyPartData) == 0x2c, "cTSBodyPartData size");
static_assert(offsetof(cTSBodyPartData, mKey) == 0x08 && offsetof(cTSBodyPartData, mIds) == 0x18 &&
                  offsetof(cTSBodyPartData, mPoints) == 0x24,
              "cTSBodyPartData layout");

} // namespace nTSCASCore
