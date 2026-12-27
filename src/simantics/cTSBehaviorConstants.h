#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <map>

class cIGZString;

// cITSBehaviorConstants (iid 0x5b267c89): a BCON resource, the numbered 16-bit constants an object's behaviours read
// (cTSWantInstance::FormatDescription asks for one by index). RTTI: cITSBehaviorConstants > cIGZSerializable > cIGZUnknown at
// +0 (vtable 0xdc90f4, 16 slots), cIGZPersistResource directly at +4 (vtable 0xdc9138, 12 slots). Slots 6-14 are declared
// here; slot 15 is the virtual destructor (deleting destructor 0x469600).
class cITSBehaviorConstants : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0x5b267c89;

    virtual cIGZPersistResource *GetPersistResource() = 0;                // slot 6,  0x1c04e0 (shared: the +4 face)
    virtual uint8_t GetFlag() = 0;                                        // slot 7,  0x2279f0 (shared)
    virtual void SetFlag(uint8_t flag) = 0;                               // slot 8,  0x2281f0 (shared)
    virtual uint32_t GetCount() = 0;                                      // slot 9,  0x15e970 (shared: the map's size)
    virtual bool HasConstant(int32_t index) = 0;                          // slot 10, 0x46ee20
    virtual int16_t GetConstant(int32_t index) = 0;                       // slot 11, 0x46c2e0: 0 when absent
    virtual void SetConstant(int32_t index, int16_t value) = 0;           // slot 12, 0x46e350
    virtual bool GetName(cIGZString *out) = 0;                            // slot 13, 0x46a840
    virtual void SetName(const cIGZString *name) = 0;                     // slot 14, 0x46e160
    virtual ~cITSBehaviorConstants() = default;                           // slot 15, 0x469600
};

// cTSBehaviorConstants: 0x48 bytes, made by Create 0x469ef0 (the COM factory registered by the cTSSimCOMDirector
// constructor), the only creation site. The constants are an ordered map from index to 16-bit value (the original's
// std::map nodes, 0x18 bytes: key at +0x10, value at +0x14). The helper that inserts a node (0x469480) has only this
// class as caller.
//
// Standalone shape (docs/standalone-shape.md): a real class deriving from cITSBehaviorConstants (+0) and
// cIGZPersistResource (+4); the compiler emits both vtables. Create hooks directly; the slot bodies are then reached only
// through the game's vtable and are trapped ("in_effect": "callers").
class cTSBehaviorConstants : public cITSBehaviorConstants, public cIGZPersistResource {
public:
    static constexpr uint32_t kVTable = 0xdc90f4;        // cITSBehaviorConstants, 16 slots
    static constexpr uint32_t kPersistVTable = 0xdc9138; // cIGZPersistResource face at +4, 12 slots
    static constexpr uint32_t kSize = 0x48;
    static constexpr uint32_t kSerializableIid = 0xe4fda3d4;
    static constexpr uint32_t kPersistIid = 0x456b8f1d;  // cIGZPersistResource (+4 face)
    static constexpr uint32_t kType = 0x42434f4e;        // 'BCON': the key's type, and the GZCLSID
    static constexpr uint32_t kNameBytes = 0x40;         // the record's name field
    static constexpr int kMaxCount = 0x7fff;             // the count word's low 15 bits; bit 15 is the flag

    cTSBehaviorConstants() : mRefCount(0), mKey{kType, 0, 0, 0}, mFlag(0) {}
    ~cTSBehaviorConstants() override = default; // slot 15: deleting destructor 0x469600
    cTSBehaviorConstants(const cTSBehaviorConstants &) = delete;
    cTSBehaviorConstants &operator=(const cTSBehaviorConstants &) = delete;

    // 0x469ef0 (cdecl): an empty BCON (key type 'BCON', no flag, no constants, empty name), or null when the allocation fails.
    static cTSBehaviorConstants *Create();

    // cIGZUnknown (+0, and through compiler thunks +4)
    // slot 0, 0x46d050: 1, the interface and cIGZSerializable give the +0 face; cIGZPersistResource the +4 face.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1, folded 0x145260
    uint32_t Release() override;                       // slot 2, folded 0x1efc60

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override;    // slot 3, 0x46ee60
    bool Read(ifaces::cIGZIStream *stream) override;     // slot 4, 0x46d120
    uint32_t GetGZCLSID() override { return kType; }     // slot 5, 0x46a100

    // cITSBehaviorConstants
    cIGZPersistResource *GetPersistResource() override { return static_cast<cIGZPersistResource *>(this); } // folded 0x1c04e0
    uint8_t GetFlag() override { return mFlag; }                                                            // folded 0x2279f0
    void SetFlag(uint8_t flag) override { mFlag = flag; }                                                   // folded 0x2281f0
    uint32_t GetCount() override { return static_cast<uint32_t>(mConstants.size()); }                       // folded 0x15e970
    bool HasConstant(int32_t index) override;            // slot 10, 0x46ee20
    int16_t GetConstant(int32_t index) override;         // slot 11, 0x46c2e0
    void SetConstant(int32_t index, int16_t value) override; // slot 12, 0x46e350
    bool GetName(cIGZString *out) override;              // slot 13, 0x46a840
    void SetName(const cIGZString *name) override;       // slot 14, 0x46e160

    // cIGZPersistResource (+4 face; slots 3-10 are folded with other classes' key accessors, 11 is the count)
    cGZPersistResourceKey GetKey() override { return mKey; }                             // 0x1ebbd0
    bool SetKey(const cGZPersistResourceKey &key) override { mKey = key; return true; } // 0x1eec50
    uint32_t GetType() override { return mKey.type; }                                    // 0x46390
    uint32_t GetGroup() override { return mKey.group; }                                  // 0x145770
    uint32_t GetInstance() override { return mKey.instance; }                            // 0x149cf0
    bool SetType(uint32_t type) override { mKey.type = type; return true; }              // 0x1eefc0
    bool SetGroup(uint32_t group) override { mKey.group = group; return true; }         // 0x1eeb70
    bool SetInstance(uint32_t instance) override { mKey.instance = instance; return true; } // 0x1eec40
    uint32_t GetRefCount() override { return mRefCount; }                                // 0x147a30

    // +0x00 cITSBehaviorConstants vtable, +0x04 cIGZPersistResource vtable
    uint32_t mRefCount;                  // +0x08
    cGZPersistResourceKey mKey;          // +0x0c type 'BCON', group, instance, resource
    uint8_t mFlag;                       // +0x1c bit 15 of the count word in the file
    std::map<int32_t, int16_t> mConstants; // +0x20 head node, size
    cRZString mName;                     // +0x28 the record's name
};
static_assert(sizeof(cTSBehaviorConstants) == 0x48, "cTSBehaviorConstants layout (Create news 0x48)");
static_assert(offsetof(cTSBehaviorConstants, mRefCount) == 0x08);
static_assert(offsetof(cTSBehaviorConstants, mKey) == 0x0c);
static_assert(offsetof(cTSBehaviorConstants, mFlag) == 0x1c);
static_assert(offsetof(cTSBehaviorConstants, mConstants) == 0x20);
static_assert(offsetof(cTSBehaviorConstants, mName) == 0x28);
