#pragma once
#include "gz/cIGZPersistResourceFactory.h"
#include "rz/cRZRefCount.h"

#include <cstddef>
#include <cstdint>

// nTSCASCore::cTSSkinEntryFactory (/O2, RVAs 1.18.0.187): the persist factory of the ten skin resources (skins, tones,
// overlays, face and body parts), each stored as a string property set. cTSSkinCatalog::Init builds the only one and
// registers it with the persist resource manager under every type below.
namespace nTSCASCore {

// The resource types of the skin entries.
constexpr uint32_t kTypeSkinEntry = 0xebcf3e27u;
constexpr uint32_t kTypeSkinToneEntry = 0x4c158081u;
constexpr uint32_t kTypeHairToneEntry = 0x8c1580b5u;
constexpr uint32_t kTypeTextureOverlayEntry = 0x2c1fd8a1u;
constexpr uint32_t kTypeMeshOverlayEntry = 0x0c1fe246u;
constexpr uint32_t kTypePartNeutralEntry = 0x6c93b566u;
constexpr uint32_t kTypePartRegionMaskEntry = 0x8c93bf6cu;
constexpr uint32_t kTypePartArchetypeEntry = 0x8c93e35cu;
constexpr uint32_t kTypePartModifierEntry = 0x0c93e3deu;
constexpr uint32_t kTypePartBodyOptionEntry = 0xd1954460u;

class cTSSkinEntryFactory : public cIGZPersistResourceFactory, public cRZUnknown {
public:
    static constexpr uint32_t kVTable = 0xe8a5f4;        // +0
    static constexpr uint32_t kUnknownVTable = 0xe8a614; // +4
    static constexpr uint32_t kInterfaceId = 0xa56b8f17; // cIGZPersistResourceFactory

    cTSSkinEntryFactory() = default;
    ~cTSSkinEntryFactory() override = default; // +4 slot 3: 0xb72f3f, to the folded deleting destructor 0x3a2aa0
    cTSSkinEntryFactory(const cTSSkinEntryFactory &) = delete;
    cTSSkinEntryFactory &operator=(const cTSSkinEntryFactory &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, folded 0xb7bd10 (+4 thunk 0xb7bd37)
    uint32_t AddRef() override;                              // slot 1, folded 0x1dab20
    uint32_t Release() override;                             // slot 2, folded 0x1e3970
    // slot 3, folded 0x5522d0: a new resource of the record's type, read from the record.
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;
    // slot 4, 0xb76970: a new resource of `type` as its interface `riid`; false for an unknown type or interface.
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4, uint32_t a5) override;
    // slot 5, 0xb7e360: fills `resource` from the record's property set, the record's key list and its segment.
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;
    // slot 6, 0xb821d0: saves `resource` as a property set in the record, and its key list next to it.
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override;

    // Write the property sets as XML, not binary: set while the catalog's current source is a directory of files.
    bool mWriteXml = false; // +0xc
};
static_assert(sizeof(cTSSkinEntryFactory) == 0x10 && offsetof(cTSSkinEntryFactory, mWriteXml) == 0xc,
              "cTSSkinEntryFactory layout");

// The RVA hooks' entry points: the class's bodies, called without virtual dispatch.
struct cTSSkinEntryFactoryAdapters {
    using Self = cTSSkinEntryFactory;
    static bool __fastcall CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid, void **out,
                                                uint32_t a4, uint32_t a5);                        // 0xb76970
    static bool __fastcall Read(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record);  // 0xb7e360
    static bool __fastcall Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record); // 0xb821d0
};

} // namespace nTSCASCore
