#pragma once
#include "gz/cIGZPersistResource.h"
#include "ts/cITSSlotLoader.h"

#include <cstddef>
#include <cstdint>

class cITSStringSet;

// cTSSlotLoader (class id 0xfba4da52, interface cITSSlotLoader 0xfba4da51; 0x34 bytes): the slot resource of an object. It
// holds the object's slot descriptors, reads and writes them as one resource of the object's package, and builds the
// object, routing and target slots from them (docs/standalone-shape.md: a real class with two faces, the compiler emits both
// tables). The cITSSlotLoader table is the original's 0xdcd788 and the cIGZPersistResource face at +4 its 0xdcd7c8.
//
// The loader is a persist resource of the type 0xfba4da52, which is why the face at +4 holds its key (type, group, instance).
// A loader that is not in the resource cache has no group; the slot builder then reads the resource first and drops the
// descriptors afterwards, as the slots it handed out are all anyone needs.
class cTSSlotLoader : public cITSSlotLoader, public cIGZPersistResource {
public:
    static constexpr uint32_t kVTable = 0xdcd788;
    static constexpr uint32_t kPersistVTable = 0xdcd7c8;
    static constexpr uint32_t kClassId = 0xfba4da52;
    static constexpr uint32_t kMagic = 0x534c4f54;       // 'SLOT': the stream's class id word
    static constexpr uint32_t kVersion = 0x47;           // the record version written
    static constexpr uint32_t kOldestVersion = 1;        // versions 1..0x47 are read

    cTSSlotLoader();
    ~cTSSlotLoader() override; // slot 14: deleting destructor 0x4daee0
    cTSSlotLoader(const cTSSlotLoader &) = delete;
    cTSSlotLoader &operator=(const cTSSlotLoader &) = delete;

    static cITSSlotLoader *Create(); // 0x4db2e0 (cdecl): the COM creator for kClassId

    bool QueryInterface(uint32_t riid, void **out) override; // 0x4dbf30, slot 0 (+4 thunk 0x4dbf5c)
    uint32_t AddRef() override;                               // 0x145260, slot 1 (+4 thunk 0x1448e9)
    uint32_t Release() override;                              // 0x4dc560, slot 2 (+4 thunk 0x4dc577)

    bool Write(ifaces::cIGZOStream *stream) override; // 0x4dcc10, slot 3
    bool Read(ifaces::cIGZIStream *stream) override;  // 0x4dc390, slot 4
    uint32_t GetGZCLSID() override;                    // 0x4db4b0, slot 5

    bool SetFileRef(cITSObjectFileRef *fileRef, uint16_t stringSetInstance) override;  // 0x4db880, slot 6
    void GetSlotName(cITSSlot *slot, cIGZString *out) override;                        // 0x4db580, slot 7
    bool BuildSlots(uint32_t instance, ObjectSlotList *objects, RoutingSlotList *routing,
                    TargetSlotList *targets) override;                                 // 0x4db980, slot 8
    bool ReadFromFile(uint32_t instance) override;                                     // 0x4dbdb0, slot 9
    bool WriteToFile(uint32_t instance, const DescriptorList *descriptors) override;   // 0x4dc580, slot 10
    DescriptorList *GetDescriptors() override;                                         // 0x23eec0, slot 11 (shared)
    void ClearDescriptors() override;                                                  // 0x4dafe0, slot 12
    cIGZPersistResource *GetPersistResource() override;                                // 0x1c04e0, slot 13 (shared)

    // cIGZPersistResource (the face at +4; the bodies are shared with the string sets and other persist resources).
    cGZPersistResourceKey GetKey() override;                // 0x1ebbd0, +4 slot 3
    bool SetKey(const cGZPersistResourceKey &key) override; // 0x1eec50, +4 slot 4
    uint32_t GetType() override;                            // 0x46390, +4 slot 5
    uint32_t GetGroup() override;                           // 0x145770, +4 slot 6
    uint32_t GetInstance() override;                         // 0x149cf0, +4 slot 7
    bool SetType(uint32_t type) override;                   // 0x1eefc0, +4 slot 8
    bool SetGroup(uint32_t group) override;                 // 0x1eeb70, +4 slot 9
    bool SetInstance(uint32_t instance) override;           // 0x1eec40, +4 slot 10
    uint32_t GetRefCount() override;                        // 0x147a30, +4 slot 11

    // +0x00: cITSSlotLoader vtable pointer
    // +0x04: cIGZPersistResource vtable pointer
    uint32_t mRefCount;                          // +0x08
    cGZPersistResourceKey mKey;                  // +0x0c
    cRZAutoRefCount<cITSObjectFileRef> mFileRef; // +0x1c: the package the resource lives in
    cRZAutoRefCount<cITSStringSet> mStringSet;   // +0x20: the slot names, found on first use
    uint16_t mStringSetInstance;                 // +0x24: the string set's instance in the package; 0 when it has none
    DescriptorList mDescriptors;                 // +0x28
};

static_assert(sizeof(cTSSlotLoader) == 0x34);
static_assert(offsetof(cTSSlotLoader, mRefCount) == 0x08);
static_assert(offsetof(cTSSlotLoader, mKey) == 0x0c);
static_assert(offsetof(cTSSlotLoader, mFileRef) == 0x1c);
static_assert(offsetof(cTSSlotLoader, mStringSet) == 0x20);
static_assert(offsetof(cTSSlotLoader, mStringSetInstance) == 0x24);
static_assert(offsetof(cTSSlotLoader, mDescriptors) == 0x28);
