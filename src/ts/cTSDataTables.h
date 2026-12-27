#pragma once
#include "gz/cIGZSerializable.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "ts/DataTableValue.h"
#include "ts/cITSDataTables.h"

#include <cstddef>
#include <cstdint>
#include <unordered_map>

// cTSDataTables: a neighbour's data tables (record class id 0x3053cf74; the neighbour holds it for the interface
// cITSDataTables). A set of tables by number, each with a name and a table of values (src/ts/DataTableValue.h), saved as
// a persist resource of its own. RTTI bases: cITSDataTables (+0, vtable 0xe88340, 37 slots, a cITSPersistResource), cIGZSerializable
// (+4, 0xe883d8, 6 slots), cRZUnknown (+8, 0xe883f4, 6 slots; the reference count at +0xc). 0x44 bytes. All functions are /O2
// ("speed": any .cpp but *.size.cpp). RVAs 1.18.0.187.
//
// Standalone shape (docs/standalone-shape.md): a real C++ class. The compiler emits the three vtables, the adjustor thunks of
// the +4 / +8 faces and the RTTI. The game creates the object only through the COM factory 0xb62a80 (operator new, then the
// constructor 0xb61ff0 inline), which is hooked to Create: every object carries our vtables. The old slot functions are
// adapters (cTSDataTablesAdapters) or, with no direct caller, trapped.
class cTSDataTables : public cITSDataTables, public cIGZSerializable, public cRZUnknown {
public:
    // The game's vtables (the tests relate ours to them; nothing in src/ installs them any more).
    static constexpr uint32_t kOriginalVTable = 0xe88340;
    static constexpr uint32_t kOriginalSerialVTable = 0xe883d8;
    static constexpr uint32_t kOriginalUnknownVTable = 0xe883f4;
    static constexpr uint32_t kClassId = 0x3053cf74;          // GetGZCLSID; the interface cITSDataTables is asked for by this id too
    static constexpr uint32_t kPersistResourceId = 0x456b8f1d; // cIGZPersistResource
    static constexpr uint32_t kTSPersistResourceId = 0x456b8543; // cITSPersistResource
    static constexpr uint32_t kSerializableId = 0xe4fda3d4;
    static constexpr uint32_t kInterfaceId = 0x3053cf67;       // cITSDataTables
    static constexpr int32_t kStreamVersion = 1;
    static constexpr size_t kSize = 0x44;

    // One table: a name and its entries (the hash map's node 0x4c: the links, the number, then these two).
    struct Table {
        cRZString mName;       // +0x00
        DataTableMap mEntries; // +0x20
    };
    static_assert(sizeof(Table) == 0x40, "name, entries");
    using Tables = std::unordered_map<int32_t, Table>;
    static_assert(sizeof(Tables) == 0x20, "the table map");

    cTSDataTables();                 // 0xb61ff0 (inline in the factory: the base interfaces' vtables stored first, dead stores)
    ~cTSDataTables() override;       // +8 slot 3: the scalar deleting destructor 0xb62720 (the destructor 0xb62370)
    cTSDataTables(const cTSDataTables &) = delete;
    cTSDataTables &operator=(const cTSDataTables &) = delete;
    static cTSDataTables *Create(); // 0xb62a80 (cdecl): new, null on failure

    // cIGZUnknown (every face; the +4 / +8 faces' slots 0-2 are the compiler's adjustor thunks)
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0xb63200 (ret 8)
    uint32_t AddRef() override;                              // slot 1 (folded 0x148fb0 through the +8 face)
    uint32_t Release() override;                             // slot 2 (folded 0x1b94e9 through the +8 face)

    // cIGZPersistResource (+0 slots 3-11; all folded: the key at +0x30)
    cGZPersistResourceKey GetKey() override;                // slot 3, folded 0x4a4060
    bool SetKey(const cGZPersistResourceKey &key) override; // slot 4, folded 0x4a5de0
    uint32_t GetType() override;                            // slot 5, folded 0x1457d0
    uint32_t GetGroup() override;                           // slot 6, folded 0x147800
    uint32_t GetInstance() override;                        // slot 7, folded 0x1694c0
    bool SetType(uint32_t type) override;                   // slot 8, folded 0x4711f0
    bool SetGroup(uint32_t group) override;                 // slot 9, folded 0x471200
    bool SetInstance(uint32_t instance) override;           // slot 10, folded 0x4a5dd0
    uint32_t GetRefCount() override;                        // slot 11, folded 0x47c6e0 (0x147a30)

    // cITSPersistResource
    void UnidentifiedSlot12(cIGZString *out) override; // slot 12, 0xb62c30 (ret 4): the string object's slot 4 FromChar("cTSDataTables"). UNKNOWN: what the callers of slot 12 (0xb62c30) use it for; the class name is its only effect
    void UnidentifiedSlot13(uint32_t) override;              // slot 13, folded 0x300a0: nothing. UNKNOWN: the purpose of slot 13 (0x300a0) in the persist-resource interface; no caller found in the db
    uint8_t IsDirty() override;                              // slot 14, folded 0x44c530
    void SetDirty(uint32_t dirty) override;                  // slot 15, folded 0x44cfc0

    // cITSDataTables
    void Clear() override;                                                      // slot 16, 0xb62830
    uint8_t IsEmpty() override;                                                 // slot 17, 0xb631f0
    bool AddTable(int32_t table, cIGZString *name) override;                    // slot 18, 0xb62960 (ret 8)
    bool RemoveTable(int32_t table) override;                                   // slot 19, 0xb63700 (ret 4)
    bool ClearTable(int32_t table) override;                                    // slot 20, 0xb627a0
    bool HasTable(int32_t table) override;                                      // slot 21, 0xb63120
    void GetTableIds(TableIds *out) override;                                   // slot 22, 0xb62fb0
    const Entries *GetEntries(int32_t table) override;                          // slot 23, 0xb62eb0
    bool GetTable(int32_t table, DataTableMap *out) override;                   // slot 24, 0xb62f00 (ret 8)
    bool SetTable(int32_t table, const DataTableMap *entries) override;         // slot 25, 0xb639e0 (ret 8)
    bool GetValue(int32_t table, const DataTableValue &key, DataTableValue *out) override; // slot 26, 0xb63090 (ret 12)
    bool SetValue(int32_t table, const DataTableValue &key, const DataTableValue &value) override; // slot 27, 0xb63af0 (ret 12)
    bool RemoveEntry(int32_t table, const DataTableValue &key) override;       // slot 28, 0xb637b0 (ret 8)
    bool HasEntry(int32_t table, const DataTableValue &key) override;           // slot 29, 0xb63170 (ret 8)
    bool GetName(int32_t table, cIGZString *out) override;                      // slot 30, 0xb63030 (ret 8)
    bool SetName(int32_t table, cIGZString *name) override;                     // slot 31, 0xb63a90 (ret 8)
    float GetFloatValue(int32_t table, const char *key) override;               // slot 32, 0xb62b90 (ret 8)
    int32_t GetIntValue(int32_t table, const char *key) override;               // slot 33, 0xb62c50 (ret 8)
    int32_t GetIntValue2(int32_t table, const char *key) override;              // slot 34, folded with slot 33
    uint8_t GetFlagValue(int32_t table, const char *key) override;              // slot 35, 0xb62af0 (ret 8)
    cIGZSerializable *GetSerializable() override;                               // slot 36, folded 0x1c04e0

    // cIGZSerializable (+4)
    bool Write(ifaces::cIGZOStream *stream) override; // slot 3, 0xb63ba0 (ret 4, EH frame)
    bool Read(ifaces::cIGZIStream *stream) override;  // slot 4, 0xb63280 (ret 4, EH frame)
    uint32_t GetGZCLSID() override;                   // slot 5, 0xb62ae0: kClassId

    // +0x00..+0x08: the three vtable pointers (the interfaces above, in that order); the cRZUnknown's count is at +0x0c
    Tables mTables;              // +0x10: the tables by number
    cGZPersistResourceKey mKey;  // +0x30: the resource's own key, zero after construction
    uint8_t mDirty;              // +0x40: unsaved changes; true after construction, false after a read
    // +0x41..+0x43: padding
};
static_assert(sizeof(cTSDataTables) == cTSDataTables::kSize, "cTSDataTables layout");
static_assert(offsetof(cTSDataTables, mRefCount) == 0xc, "reference count");
static_assert(offsetof(cTSDataTables, mTables) == 0x10, "tables");
static_assert(offsetof(cTSDataTables, mKey) == 0x30, "own key");
static_assert(offsetof(cTSDataTables, mDirty) == 0x40, "dirty flag");

// Where each interface sits in the object (RTTI; base offsets are not constant expressions: the tests check them).
namespace datatables {
constexpr uint32_t kSerialFace = 0x4;
constexpr uint32_t kRZUnknownFaceOffset = 0x8;
} // namespace datatables

// The RVA hooks' entry points (src/hook/tables/cTSDataTables.cpp). Every object the game creates carries our vtables, so
// these run only where the game calls an old entry point directly. Original calling convention (this in ecx = the face of
// the slot), our functions called without virtual dispatch, bodies inlined.
struct cTSDataTablesAdapters {
    using Self = cTSDataTables;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out); // 0xb63200
    static uint32_t __fastcall GetGZCLSID(Self *self, void *);                            // 0xb62ae0
};
