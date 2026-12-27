#pragma once
#include "gz/cIGZPersistResourceFactory.h"

#include <cstddef>
#include <cstdint>

// cTSResourceFactoryForIGZSerializable: the generic persist factory (framework class 0xaba91d51, created by 0x1f6740
// through COMDirectorData; vtable 0xda6e90, 10 slots, 8 bytes). A record's key type is the framework class id of the
// resource; the resource reads and writes itself through cIGZSerializable on the record's stream face.
//
// Standalone shape (docs/standalone-shape.md): a real class; its own RVAs are hooked to the adapters below. Slots 0-2 and
// 8 are bodies the game folds with other factories (0x1ee250, 0x148fb0, 0x1ee310, 0x1f62f0), never hooked.
class cTSResourceFactoryForIGZSerializable : public cIGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xda6e90; // the game's
    static constexpr uint32_t kClassId = 0xaba91d51;
    static constexpr uint32_t kIdFactory = 0xa56b8f17;      // cIGZPersistResourceFactory
    static constexpr uint32_t kIdResource = 0x456b8f1d;     // asked of the created resource (cIGZPersistResource)
    static constexpr uint32_t kIdSerializable = 0xe4fda3d4; // cIGZSerializable
    static constexpr uint32_t kIdIStream = 0x051b11bd;      // cIGZIStream
    static constexpr uint32_t kIdOStream = 0xc51b11cb;      // cIGZOStream

    static cTSResourceFactoryForIGZSerializable *Create(); // 0x1f6740

    cTSResourceFactoryForIGZSerializable() : mRefCount(0) {}
    virtual ~cTSResourceFactoryForIGZSerializable(); // slot 7: the deleting destructor 0x1f6180

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0
    uint32_t AddRef() override;                              // slot 1
    uint32_t Release() override;                             // slot 2
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;               // slot 3, 0x1f6310
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4,
                              uint32_t a5) override;         // slot 4, 0x1f63f0
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;  // slot 5, 0x1f6cf0
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override; // slot 6, 0x1f6f30
    virtual bool CreateInstance3(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out); // slot 8
    virtual bool CreateInstanceByType3(uint32_t type, uint32_t riid, void **out);                 // slot 9, 0x1f63d0

    uint32_t mRefCount; // +4
};

static_assert(sizeof(cTSResourceFactoryForIGZSerializable) == 8, "new 8 in 0x1f6740");
static_assert(offsetof(cTSResourceFactoryForIGZSerializable, mRefCount) == 4);

// The RVA hooks' entry points: the original calling convention (this in ecx), our members without virtual dispatch.
struct cTSResourceFactoryForIGZSerializableAdapters {
    using Self = cTSResourceFactoryForIGZSerializable;
    static bool __fastcall CreateInstance(Self *self, void *, ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                          uint32_t a4, uint32_t a5);
    static bool __fastcall CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid, void **out, uint32_t a4,
                                                uint32_t a5);
    static bool __fastcall Read(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record);
    static bool __fastcall Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall CreateInstanceByType3(Self *self, void *, uint32_t type, uint32_t riid, void **out);
};
