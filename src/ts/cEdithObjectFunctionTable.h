#pragma once
#include "gz/cIGZSerializable.h"
#include "simantics/cTSBehaviorTree.h" // cTSPersistResourceImpl
#include "ts/cEdithObjectFunction.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cIEdithObjectFunctionTable (iid 0xbb6523c7): an object type's function table, the tree ids its object function numbers
// run (the OBJf resource). RTTI: cIEdithObjectFunctionTable > cIGZSerializable > cIGZUnknown, then cTSPersistResourceImpl
// at +4. Slots 6-11 are declared here; there is no destructor slot at +0 (the deleting destructor is slot 12 of the +4 face).
class cIEdithObjectFunctionTable : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0xbb6523c7;

    virtual void SetDefinition(void *definition) = 0;                   // slot 6,  0x300a0 (shared: nothing)
    virtual uint32_t GetCount() = 0;                                    // slot 7,  0x437ba0
    virtual uint32_t GetTreeId(int32_t index) = 0;                      // slot 8,  0x437d80
    virtual uint32_t GetFalseTreeId(int32_t index) = 0;                 // slot 9,  0x437c90
    virtual void CopyFrom(cIEdithObjectFunctionTable *other) = 0;       // slot 10, 0x437a00
    virtual cIEdithObjectFunction *GetFunction(int32_t index) = 0;      // slot 11, 0x437cd0
};

// cEdithObjectFunctionTable: 0x28 bytes, made by Create 0x437bc0 (the COM factory registered by the cTSSimCOMDirector
// constructor), the only creation site. The entries are held by value (12 bytes each); the original's vector helpers over them
// (0x437760 .. 0x4381b0) have only this class as caller and are std::vector here.
//
// Standalone shape (docs/standalone-shape.md): a real class deriving from cIEdithObjectFunctionTable (+0) and
// cTSPersistResourceImpl (+4, vtable 0xdc4bac); the compiler emits both vtables. Create hooks directly; the slot bodies are
// then reached only through the game's vtable and are trapped ("in_effect": "callers").
class cEdithObjectFunctionTable : public cIEdithObjectFunctionTable, public cTSPersistResourceImpl {
public:
    static constexpr uint32_t kVTable = 0xdc4b78;        // cIEdithObjectFunctionTable, 12 slots
    static constexpr uint32_t kPersistVTable = 0xdc4bac; // cTSPersistResourceImpl face at +4, 13 slots
    static constexpr uint32_t kSize = 0x28;
    static constexpr uint32_t kClassId = 0xbb6523c7;     // the interface the COM class answers (also the class creation id)
    static constexpr uint32_t kSerializableIid = 0xe4fda3d4;
    static constexpr uint32_t kGZCLSID = 0x4f424a66;     // 'OBJf'
    static constexpr uint32_t kHeaderBytes = 0x40;       // zero-filled name field before the counts
    static constexpr uint32_t kInitialCapacity = 0x20;   // Create reserves this many entries

    cEdithObjectFunctionTable() = default;
    ~cEdithObjectFunctionTable() override = default; // +4 slot 12: deleting destructor 0x437b00
    cEdithObjectFunctionTable(const cEdithObjectFunctionTable &) = delete;
    cEdithObjectFunctionTable &operator=(const cEdithObjectFunctionTable &) = delete;

    // 0x437bc0 (cdecl): an empty table with room for 0x20 entries, or null when the allocation fails.
    static cEdithObjectFunctionTable *Create();

    // cIGZUnknown (+0 and, through compiler thunks, +4)
    // slot 0, 0x437df0: 0xbb6523c7 and cIGZSerializable give the +0 face; 1 and cIGZPersistResource the +4 face.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return ++mRefCount; } // slot 1, folded 0x165e30
    uint32_t Release() override;                       // slot 2, folded 0x437f80 (shared with cTSBehaviorTree)

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override; // slot 3, 0x438010
    bool Read(ifaces::cIGZIStream *stream) override;  // slot 4, 0x437ea0
    uint32_t GetGZCLSID() override { return kGZCLSID; } // slot 5, 0x437c80

    // cIEdithObjectFunctionTable
    void SetDefinition(void *) override {}                                // slot 6, folded 0x300a0
    uint32_t GetCount() override { return static_cast<uint32_t>(mFunctions.size()); } // slot 7, 0x437ba0
    uint32_t GetTreeId(int32_t index) override;                           // slot 8, 0x437d80
    uint32_t GetFalseTreeId(int32_t index) override;                      // slot 9, 0x437c90
    void CopyFrom(cIEdithObjectFunctionTable *other) override;            // slot 10, 0x437a00
    cIEdithObjectFunction *GetFunction(int32_t index) override;           // slot 11, 0x437cd0

    // cTSPersistResourceImpl override (+4 slot 11; the key accessors are the base's)
    uint32_t GetRefCount() override { return mRefCount; } // 0x149d00

    // +0x00 cIEdithObjectFunctionTable vtable
    // +0x04 cTSPersistResourceImpl subobject (vtable 0xdc4bac; mKey at +0x08..+0x17)
    uint32_t mRefCount = 0;                      // +0x18
    std::vector<cEdithObjectFunction> mFunctions; // +0x1c begin, end, capacity limit
};
static_assert(sizeof(cEdithObjectFunctionTable) == 0x28, "cEdithObjectFunctionTable layout (Create news 0x28)");
static_assert(offsetof(cEdithObjectFunctionTable, mRefCount) == 0x18);
static_assert(offsetof(cEdithObjectFunctionTable, mFunctions) == 0x1c);
