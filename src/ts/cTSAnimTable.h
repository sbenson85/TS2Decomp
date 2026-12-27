#pragma once
// cTSAnimTable (lane 261120c, row AN-5c): the animation name table, an STR# string set (resource type 0x5b561442)
// whose names are looked up by index (a table index i is the set's string i + 1). Class id 0x5b561442, made by the
// factory 0x1ef880 (the COM directors' table, src/rz/COMDirectorData.cpp).
//
// Layout (0x14 bytes):
//   +0x00  vtable 0xda6990 (cITSAnimTable, 17 slots)
//   +0x04  vtable 0xda69d8 (cIGZPersistResource face, 12 slots)
//   +0x08  reference count (slots 1 / 2 are shared bodies, the image's)
//   +0x0c  byte: the names have been lowercased (LowerCaseAll; cleared by LoadFromFile; slot 13 reads it)
//   +0x10  the string set (cRZAutoRefCount<cITSStringSet>), made in the constructor by the director's framework
//          (class 0xdb4cb0f9, cITSStringSet 0xfb4cb0de)
//
// Real C++ polymorphic class deriving from cITSAnimTable (+0x00, 17 slots) and cIGZPersistResource (+0x04, 12 slots);
// the compiler emits both vtables. Calls the original makes through this object's vtables are made the same way.
#include "game/owned.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZUnknown.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount

#include <cstddef>
#include <cstdint>

class cITSObjectFileRef; // ts/cTSObjectFileRef.h
class cTSAnimTable;
namespace ifaces {
class cITSStringSet;
} // namespace ifaces

// Intermediate base for cTSAnimTable's cIGZPersistResource face (+0x04, vtable 0xda69d8): gives face slot 7
// (GetInstance, 0x1ef9b0, sign-extended from 16 bits) its own distinct override separate from cITSAnimTable slot 7
// (0x1ef9a0, no sign-extension).
class cTSAnimTablePersistBase : public cIGZPersistResource {
public:
    cGZPersistResourceKey GetKey() override;                // face slot 3, 0x1ef9c0
    bool SetKey(const cGZPersistResourceKey &key) override; // face slot 4
    uint32_t GetType() override;                            // face slot 5, 0x1ef8e0
    uint32_t GetGroup() override;                           // face slot 6, 0x1ef980
    uint32_t GetInstance() override;                        // face slot 7, 0x1ef9b0 (sign-extended int16_t)
    bool SetType(uint32_t type) override;                   // face slot 8
    bool SetGroup(uint32_t group) override;                 // face slot 9
    bool SetInstance(uint32_t instance) override;           // face slot 10
    uint32_t GetRefCount() override;                        // face slot 11

    cTSAnimTable *Object();
};

// cITSAnimTable (iid 0x3b56143a): 17-slot vtable matching 0xda6990.
class cITSAnimTable : public cIGZUnknown {
public:
    virtual bool Clone(cTSAnimTable **out) = 0;                        // slot 3, 0x1ef7e0
    virtual uint32_t Load(uint32_t group, uint32_t instance) = 0;      // slot 4, 0x1efa00
    virtual uint32_t LoadFromFile(cITSObjectFileRef *file, uint32_t instance) = 0; // slot 5, 0x1efab0
    virtual uint32_t GetGroup() = 0;                                   // slot 6, 0x1ef990
    virtual uint32_t GetInstance() = 0;                                // slot 7, 0x1ef9a0
    virtual void *GetString(uint32_t index) = 0;                       // slot 8, 0x1ef8f0
    virtual bool GetStringInto(void *out, uint32_t index) = 0;         // slot 9, 0x1ef920
    virtual bool GetComment(void *out, uint32_t index) = 0;            // slot 10, 0x1ef960
    virtual uint32_t GetCount() = 0;                                   // slot 11, 0x1ef860
    virtual void LowerCaseAll() = 0;                                   // slot 12, 0x1efad0
    virtual bool IsLowered() = 0;                                      // slot 13
    virtual cIGZPersistResource *GetPersistResource() = 0;             // slot 14
    virtual void *DeletingDestructor(uint32_t flags) = 0;              // slot 15, 0x1ef770
    virtual bool UsesAnyLanguage() = 0;                                // slot 16, 0x1ef9f0
};

// Intermediate base for cTSAnimTable's primary cITSAnimTable interface (+0x00, vtable 0xda6990): gives table slot 7
// (GetInstance, 0x1ef9a0, no sign-extension) its own distinct override so cTSAnimTable does not collapse both
// GetInstance slots into one override.
class cTSAnimTablePrimaryBase : public cITSAnimTable {
public:
    uint32_t GetInstance() override; // slot 7, 0x1ef9a0 (no sign-extension)
    cTSAnimTable *Object();
};

// Our vtables' addresses as link-time constants (cTSAnimTable.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cTSAnimTable_vftable;
extern "C" const OwnedVTable ts2_cTSAnimTable_face_vftable;

class cTSAnimTable : public cTSAnimTablePrimaryBase, public cTSAnimTablePersistBase {
public:
    static constexpr uint32_t kVTable = 0xda6990, kFaceVTable = 0xda69d8;
    static constexpr uint32_t kClassId = 0x5b561442;  // also the resource type (GetType, GetKey)
    static constexpr uint32_t kIid = 0x3b56143a;      // cITSAnimTable
    static constexpr uint32_t kFaceIid = 0x456b8f1d;  // cIGZPersistResource
    static constexpr uint32_t kStringSetClass = 0xdb4cb0f9, kStringSetIid = 0xfb4cb0de;
    static constexpr uint32_t kFileRefClass = 0x0b54e37d, kFileRefIid = 0xeb54e473;

    cTSAnimTable();                                    // 0x1ef6e0
    ~cTSAnimTable();
    static const void *OwnVTable() { return &ts2_cTSAnimTable_vftable; }
    static const void *OwnFaceVTable() { return &ts2_cTSAnimTable_face_vftable; }
    cTSAnimTable *Construct();                         // 0x1ef6e0 (placement-new hook adapter)
    static cTSAnimTable *__cdecl Create();             // 0x1ef880

    // cIGZUnknown (shared by both bases via compiler thunk)
    bool QueryInterface(uint32_t iid, void **out) override;     // slot 0, 0x1efc00
    uint32_t AddRef() override;                                 // slot 1
    uint32_t Release() override;                                // slot 2

    // cITSAnimTable (slot 7 GetInstance is declared on cTSAnimTablePrimaryBase so it stays distinct from face slot 7)
    bool Clone(cTSAnimTable **out) override;                    // slot 3, 0x1ef7e0
    uint32_t Load(uint32_t group, uint32_t instance) override;  // slot 4, 0x1efa00
    uint32_t LoadFromFile(cITSObjectFileRef *file, uint32_t instance) override; // slot 5, 0x1efab0
    uint32_t GetGroup() override;                               // slot 6, 0x1ef990
    void *GetString(uint32_t index) override;                   // slot 8, 0x1ef8f0
    bool GetStringInto(void *out, uint32_t index) override;     // slot 9, 0x1ef920
    bool GetComment(void *out, uint32_t index) override;        // slot 10, 0x1ef960
    uint32_t GetCount() override;                               // slot 11, 0x1ef860
    void LowerCaseAll() override;                               // slot 12, 0x1efad0
    bool IsLowered() override;                                  // slot 13
    cIGZPersistResource *GetPersistResource() override;         // slot 14
    void *DeletingDestructor(uint32_t flags) override;          // slot 15, 0x1ef770
    bool UsesAnyLanguage() override;                            // slot 16, 0x1ef9f0

    // +0x00 cITSAnimTable vtable (compiler-emitted)
    // +0x04 cIGZPersistResource vtable (compiler-emitted via cTSAnimTablePersistBase)
    uint32_t mRefCount;
    uint8_t mLowered;
    cRZAutoRefCount<ifaces::cITSStringSet> mStrings;

private:
    int32_t Language();  // slot 16's answer as the string set's language argument: -1 or 0
};
static_assert(sizeof(cTSAnimTable) == 0x14);
static_assert(offsetof(cTSAnimTable, mLowered) == 0xc && offsetof(cTSAnimTable, mStrings) == 0x10);

// Hook-table adapters (src/hook/tables/AnimResources.cpp): direct non-virtual calls to cTSAnimTable's overrides,
// avoiding MSVC vcall thunks on virtual member pointers.
struct cTSAnimTableAdapters {
    using Self = cTSAnimTable;
    static cTSAnimTable *__fastcall Construct(Self *self, void *);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);
    static bool __fastcall Clone(Self *self, void *, cTSAnimTable **out);
    static uint32_t __fastcall Load(Self *self, void *, uint32_t group, uint32_t instance);
    static uint32_t __fastcall LoadFromFile(Self *self, void *, cITSObjectFileRef *file, uint32_t instance);
    static uint32_t __fastcall GetGroup(Self *self, void *);
    static uint32_t __fastcall GetInstance(Self *self, void *);
    static void *__fastcall GetString(Self *self, void *, uint32_t index);
    static bool __fastcall GetStringInto(Self *self, void *, void *out, uint32_t index);
    static bool __fastcall GetComment(Self *self, void *, void *out, uint32_t index);
    static uint32_t __fastcall GetCount(Self *self, void *);
    static void __fastcall LowerCaseAll(Self *self, void *);
    static void *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall UsesAnyLanguage(Self *self, void *);
};

// The persist resource face at +4 (`self` is the cTSAnimTablePersistBase subobject): hook-table adapters for the 4 face slot RVAs.
struct cTSAnimTableFaceAdapters {
    using Self = cTSAnimTablePersistBase;
    static cGZPersistResourceKey *__fastcall GetKey(Self *self, void *, cGZPersistResourceKey *out); // slot 3, 0x1ef9c0
    static uint32_t __fastcall GetType(Self *self, void *);                                           // slot 5, 0x1ef8e0
    static uint32_t __fastcall GetGroup(Self *self, void *);                                          // slot 6, 0x1ef980
    static uint32_t __fastcall GetInstance(Self *self, void *);                                       // slot 7, 0x1ef9b0
};
