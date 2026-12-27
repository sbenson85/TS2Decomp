#pragma once
#include "gz/cIGZPersistResourceFactory.h"
#include "rz/cRZCriticalSection.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZPersistDBRecord;
class cIGZPersistDBSerialRecord;
} // namespace ifaces

// cGZPersistResourceFactory: base class of the persist resource factories (cGZPersistBufferResourceFactory,
// cGZPersistBinaryResourceFactory, cSLTokenResourceFactory, ...), vtable 0xe603e4, 12 slots, 0x10 bytes. Every public
// operation holds the lock (used through its vtable: slot 1 locks, slot 2 unlocks). RVAs are 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): a real class; its RVAs are hooked to cGZPersistResourceFactoryAdapters.
// Slots 9..11 are pure in the game's table; here they answer false, so the base the constructor hook builds has one
// table of ours (a subclass of the game's stores its own over it before anything can reach them).
// cTSGameTipResourceFactory, cTSEffectsResourceFactory, cSceneGraphFactory and cGZGimexFactory share this layout and run
// these members, qualified, on their own objects.
class cGZPersistResourceFactory : public cIGZPersistResourceFactory {
public:
    static constexpr uint32_t kVTable = 0xe603e4;            // the game's
    static constexpr uint32_t kIdFactory = 0xa56b8f17;       // cIGZPersistResourceFactory, compared directly
    static constexpr uint32_t kIdResourceIface = 0x456b8f1d; // asked of each created resource
    static constexpr uint32_t kIdSerialRecord = 0xc56b8f08;  // cIGZPersistDBSerialRecord

    cGZPersistResourceFactory();          // 0x9b6010: count 0, the lock built
    virtual ~cGZPersistResourceFactory(); // 0x9b6040; slot 7 the deleting destructor 0x9b6080
    cGZPersistResourceFactory(const cGZPersistResourceFactory &) = delete;
    cGZPersistResourceFactory &operator=(const cGZPersistResourceFactory &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x9b61d0
    uint32_t AddRef() override;                              // slot 1, 0x9b60b0
    uint32_t Release() override;                             // slot 2, 0x9b6290
    bool CreateInstance(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out, uint32_t a4,
                        uint32_t a5) override;               // slot 3, 0x9b60e0
    bool CreateInstanceByType(uint32_t type, uint32_t riid, void **out, uint32_t a4,
                              uint32_t a5) override;         // slot 4, 0x9b61b0
    bool Read(cIGZUnknown *resource, cIGZUnknown *record) override;  // slot 5, 0x9b6200
    bool Write(cIGZUnknown *resource, cIGZUnknown *record) override; // slot 6, 0x9b62d0
    virtual bool CreateInstance3(ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out); // slot 8 (shared 0x1f62f0)
    virtual bool CreateResource(uint32_t type, uint32_t riid, void **out);                         // slot 9
    virtual bool ReadRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);     // slot 10
    virtual bool WriteRecord(cIGZUnknown *resource, ifaces::cIGZPersistDBSerialRecord *record);    // slot 11

    uint32_t mRefCount;       // +4
    cRZCriticalSection mLock; // +8
};

static_assert(sizeof(cGZPersistResourceFactory) == 0x10, "cGZPersistResourceFactory layout");
static_assert(offsetof(cGZPersistResourceFactory, mRefCount) == 4 && offsetof(cGZPersistResourceFactory, mLock) == 8,
              "cGZPersistResourceFactory layout");

// The RVA hooks' entry points (src/hook/tables/cGZPersistResourceFactory.cpp): the original calling convention (this in
// ecx), our members run without virtual dispatch (the object carries a subclass's table).
struct cGZPersistResourceFactoryAdapters {
    using Self = cGZPersistResourceFactory;
    static Self *__fastcall Construct(void *memory, void *);
    static void __fastcall Destruct(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall AddRef(Self *self, void *);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall CreateInstance(Self *self, void *, ifaces::cIGZPersistDBRecord *record, uint32_t riid, void **out,
                                          uint32_t a4, uint32_t a5);
    static bool __fastcall CreateInstanceByType(Self *self, void *, uint32_t type, uint32_t riid, void **out, uint32_t a4,
                                                uint32_t a5);
    static bool __fastcall Read(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record);
    static bool __fastcall Write(Self *self, void *, cIGZUnknown *resource, cIGZUnknown *record);
};
