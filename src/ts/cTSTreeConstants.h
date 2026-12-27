#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "ts/cTSTreeConstant.h"
#include "ts/cTSObjectFileRef.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cITSTreeConstants (interface id 0x5c1286d6): a behaviour constant table as the editor sees it, the values of a 'BCON'
// record together with the names, descriptions, ranges and order its 'TRCN' companion keeps. RTTI: cITSTreeConstants >
// cIGZSerializable > cIGZUnknown at +0, cIGZPersistResource directly at +4; slot order from the game's table 0xdc8248.
//
// Indices are what behaviours name a constant by, so removing one from the middle leaves an unused gap, which the next
// AddConstant fills. The answers of Load, Save and SaveTo are 0 on success.
class cITSTreeConstants : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0x5c1286d6;
    // Its storage comes from the game's allocator service (0x38c9a0 grows it, 0x38f140 frees it), unlike mConstants'.
    using SortedList = std::vector<cRZAutoRefCount<cITSTreeConstant>, GZServiceAllocator<cRZAutoRefCount<cITSTreeConstant>>>;

    virtual void CopyFrom(cITSTreeConstants *other) = 0;                  // slot 6: the name and constants replaced
    virtual void AppendFrom(cITSTreeConstants *other) = 0;                // slot 7
    virtual void GetName(cIGZString *out) = 0;                            // slot 8
    virtual void SetName(const cIGZString *name) = 0;                     // slot 9
    virtual int32_t Load(cITSObjectFileRef *file, uint32_t instance) = 0; // slot 10
    virtual int32_t Save() = 0;                                           // slot 11: where it was loaded or last saved
    virtual int32_t SaveTo(cITSObjectFileRef *file, uint32_t instance) = 0; // slot 12
    virtual cITSObjectFileRef *GetFile() = 0;                             // slot 13: uncounted
    virtual uint16_t GetTableInstance() = 0;                              // slot 14
    virtual int32_t GetCount() = 0;                                       // slot 15: unused gaps included
    virtual int32_t AddConstant() = 0;                                    // slot 16: the new constant's index
    virtual void RemoveConstant(int32_t index) = 0;                       // slot 17
    virtual cITSTreeConstant *GetConstant(int32_t index) = 0;             // slot 18: uncounted; null out of range
    virtual void SwapOrder(int32_t first, int32_t second) = 0;            // slot 19
    virtual const SortedList &GetSortedConstants() = 0;                   // slot 20: those in use, by order
    virtual uint8_t GetFlag() = 0;                                        // slot 21: bit 15 of the 'BCON' count word
    virtual void SetFlag(uint8_t flag) = 0;                               // slot 22
    virtual cIGZPersistResource *AsPersistResource() = 0;                 // slot 23
    virtual ~cITSTreeConstants() noexcept(false) = default; // slot 24
};

// cTSTreeConstants: 0x44 bytes, made by Create 0x44c3c0 (class 'TRCN' of the cTSSimCOMDirector), the only creation site.
//
// Standalone shape (docs/standalone-shape.md): a real class deriving from cITSTreeConstants (+0) and cIGZPersistResource
// (+4); the compiler emits both vtables. Create hooks directly; the slot bodies are then reached only through the game's
// vtables and are trapped ("in_effect": "callers").
class cTSTreeConstants : public cITSTreeConstants, public cIGZPersistResource {
public:
    static constexpr uint32_t kVTable = 0xdc8248;        // the game's: cITSTreeConstants, 25 slots
    static constexpr uint32_t kPersistVTable = 0xdc82b0; // cIGZPersistResource face at +4, 12 slots
    static constexpr uint32_t kSize = 0x44;
    static constexpr uint32_t kPersistIid = 0x456b8f1d; // cIGZPersistResource (+4 face)
    static constexpr uint32_t kClassId = 0x5452434e;    // 'TRCN'
    static constexpr uint32_t kVersion = 0x55;          // the stored format

    cTSTreeConstants();
    ~cTSTreeConstants() override; // slot 24: deleting destructor 0x44bf30
    cTSTreeConstants(const cTSTreeConstants &) = delete;
    cTSTreeConstants &operator=(const cTSTreeConstants &) = delete;

    // 0x44c3c0 (cdecl): an empty table named "uninitialized", or null when the allocation fails.
    static cTSTreeConstants *Create();

    // cIGZUnknown (+0, and through compiler thunks +4)
    // slot 0, 0x44c910: 1 and the interface give the +0 face; cIGZPersistResource the +4 face.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1, folded 0x145260
    uint32_t Release() override;                       // slot 2, 0x44cc80

    // cIGZSerializable: the 'TRCN' form (a type word, the version, a zero, the count, the constants)
    bool Write(ifaces::cIGZOStream *stream) override;   // slot 3, 0x44d0d0
    bool Read(ifaces::cIGZIStream *stream) override;    // slot 4, 0x44caa0
    uint32_t GetGZCLSID() override { return kClassId; } // slot 5, 0x44c510

    // cITSTreeConstants
    void CopyFrom(cITSTreeConstants *other) override;                       // slot 6, 0x44c2d0
    void AppendFrom(cITSTreeConstants *other) override;                     // slot 7, 0x44c1d0
    void GetName(cIGZString *out) override { out->Copy(*mName.Get()); }     // slot 8, 0x44c550
    void SetName(const cIGZString *name) override { mName->Copy(*name); }   // slot 9, 0x44cfd0
    int32_t Load(cITSObjectFileRef *file, uint32_t instance) override;      // slot 10, 0x44c6d0
    int32_t Save() override;                                                // slot 11, 0x44cf80
    int32_t SaveTo(cITSObjectFileRef *file, uint32_t instance) override;    // slot 12, 0x44cd40
    cITSObjectFileRef *GetFile() override { return mFile.Get(); }           // slot 13, folded 0x147d00
    uint16_t GetTableInstance() override { return mInstance; }              // slot 14, folded 0x41c600
    int32_t GetCount() override { return static_cast<int32_t>(mConstants.size()); } // slot 15, folded 0x44c3b0
    int32_t AddConstant() override;                                         // slot 16, 0x44bfd0
    void RemoveConstant(int32_t index) override;                            // slot 17, 0x44cca0
    cITSTreeConstant *GetConstant(int32_t index) override;                  // slot 18, 0x44c570
    void SwapOrder(int32_t first, int32_t second) override;                 // slot 19, 0x44d010
    const SortedList &GetSortedConstants() override;                        // slot 20, 0x44c5d0
    uint8_t GetFlag() override { return mFlag; }                            // slot 21, folded 0x44c530
    void SetFlag(uint8_t flag) override { mFlag = flag; }                   // slot 22, folded 0x44cfc0
    cIGZPersistResource *AsPersistResource() override { return this; }      // slot 23, folded 0x1c04e0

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

    // +0x00 cITSTreeConstants vtable, +0x04 cIGZPersistResource vtable
    uint32_t mRefCount = 0;                                  // +0x08
    cGZPersistResourceKey mKey{};                            // +0x0c type, group, instance, resource
    cRZAutoRefCount<cITSObjectFileRef> mFile;                // +0x1c where Load or SaveTo last succeeded
    uint16_t mInstance = 0;                                  // +0x20 and the instance there
    std::vector<cRZAutoRefCount<cTSTreeConstant>> mConstants; // +0x24 by index
    SortedList mSorted;                                      // +0x30 GetSortedConstants' answer, emptied by every change
    cRZAutoRefCount<cRZString> mName;                        // +0x3c
    uint8_t mFlag = 0;                                       // +0x40

private:
    bool InRange(int32_t index) const { return index >= 0 && static_cast<size_t>(index) < mConstants.size(); }
};
static_assert(sizeof(cTSTreeConstants) == 0x44, "cTSTreeConstants layout (Create news 0x44)");
static_assert(offsetof(cTSTreeConstants, mRefCount) == 0x08);
static_assert(offsetof(cTSTreeConstants, mKey) == 0x0c);
static_assert(offsetof(cTSTreeConstants, mFile) == 0x1c);
static_assert(offsetof(cTSTreeConstants, mInstance) == 0x20);
static_assert(offsetof(cTSTreeConstants, mConstants) == 0x24);
static_assert(offsetof(cTSTreeConstants, mSorted) == 0x30);
static_assert(offsetof(cTSTreeConstants, mName) == 0x3c);
static_assert(offsetof(cTSTreeConstants, mFlag) == 0x40);
