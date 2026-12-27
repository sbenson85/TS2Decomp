#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cIGZString;
namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// cITSObjectDefinition (interface id 0x3b4b7a05): the 20-slot interface implemented by cEdithObjectDefinition.
class cITSObjectDefinition : public cIGZUnknown {
public:
    virtual int32_t GetField(uint32_t index) = 0;                                // slot 3
    virtual bool TryGetField(uint32_t index, int32_t *out) = 0;                  // slot 4
    virtual int32_t GetWordField(uint32_t index) = 0;                            // slot 5
    virtual bool SetField(uint32_t index, int32_t value) = 0;                    // slot 6
    virtual void *GetFieldAddress(uint32_t index) = 0;                           // slot 7
    virtual bool IsSingleTile() = 0;                                             // slot 8
    virtual bool IsMultiTileLead() = 0;                                          // slot 9
    virtual void GetMultiTileSubIndex(int32_t *high, int32_t *low) = 0;          // slot 10
    virtual int32_t MakeMultiTileSubIndex(int32_t high, int32_t low) = 0;        // slot 11
    virtual bool HasMiscFlag1() = 0;                                             // slot 12
    virtual bool HasMiscFlag2() = 0;                                             // slot 13
    virtual bool GetName(cIGZString *out) = 0;                                   // slot 14
    virtual void SetName(const cIGZString &name) = 0;                            // slot 15
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                         // slot 16
    virtual bool Read(ifaces::cIGZIStream *stream) = 0;                          // slot 17
    virtual uint32_t GetRefCount() = 0;                                          // slot 18
    virtual ~cITSObjectDefinition() = default;                                   // slot 19 (deleting destructor)
};

// cEdithObjectDefinition: an object's definition (the OBJD resource): 0x6c 16-bit fields by index, ten 32-bit fields
// (indices 0xc9..0xd2) that are two adjacent 16-bit fields read as one, and a name. RTTI: one interface,
// cITSObjectDefinition (iid 0x3b4b7a05, vtable 0xdc3b30, 20 slots). cTSObjectSelector and cTSObjectFolder read and write
// the fields; the OBJD record reader and writer are slots 17 and 16.
//
// Live objects are cTSPersistResourceT<cEdithObjectDefinition, 'OBJD'> (0x140 bytes; cTSPersistObjectDefinition below),
// made by the factory 0x416180 (new, the constructor 0x41b380, then the persist vtables): their primary vtable 0xdc2d00
// holds this class's slot bodies 3-15 unchanged, its own QueryInterface (slot 0), adjustor thunks (1, 2, 16, 17), and the
// persist deleting destructor (19).
//
// Standalone shape (docs/standalone-shape.md): real C++ inheritance, the compiler emits the vtables. The persist factory
// (cTSPersistObjectDefinition::Create) hooks directly; every other body is then reached only through the game's vtables
// and is trapped ("in_effect": "callers").
class cEdithObjectDefinition : public cITSObjectDefinition {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc3b30; // the class's own (stored by the constructor and destructor)
    static constexpr uint32_t kInterfaceId = 0x3b4b7a05;  // cITSObjectDefinition
    static constexpr uint32_t kSize = 0x128;

    static constexpr uint32_t kWordFieldCount = 0x6c;  // indices 0..0x6b, 16 bits each
    static constexpr uint32_t kFirstWideField = 0xc9;  // indices 0xc9..0xd2: two word fields read as one 32-bit value
    static constexpr uint32_t kWideFieldCount = 10;
    // The OBJD field names the members below use (index order of the record; OpenTS2's names).
    static constexpr uint32_t kFieldMultiTileMasterId = 10;
    static constexpr uint32_t kFieldMultiTileSubIndex = 11;
    static constexpr uint32_t kFieldMiscFlags = 0x5b;

    // The OBJD record: the name in 0x40 bytes, the version, the word fields after the version's two (0xd4 bytes; the oldest
    // version has only 0x9c), and the name again as a counted string, which Read leaves alone.
    static constexpr uint32_t kRecordNameBytes = 0x40;
    static constexpr uint32_t kFirstRecordField = 2;
    static constexpr int32_t kOldestVersion = 0x88;
    static constexpr int32_t kVersion = 0x8d; // what Write writes
    // The expansion packs the object is for (a set of bits), and the defaults of its two words of placement flags.
    // Read (0x41b790) gives them a value when the record is older than 0x8c (kValidPacksField: 1) or 0x8d (the
    // others: 0).
    static constexpr uint32_t kValidPacksField = 0xd2;
    static constexpr uint32_t kPlacementFlagsField = 0x6a;
    static constexpr uint32_t kPlacementFlags2Field = 0x6b;

    cEdithObjectDefinition();           // 0x41b380
    ~cEdithObjectDefinition() override; // 0x41b4a0; slot 19: deleting destructor 0x41b510
    cEdithObjectDefinition(const cEdithObjectDefinition &) = delete; // the wide fields point into the object
    cEdithObjectDefinition &operator=(const cEdithObjectDefinition &) = delete;

    // cIGZUnknown
    // 0x41b760 (slot 0, ret 8): 1 and cITSObjectDefinition give this, counted through slot 1; false otherwise, out untouched.
    bool QueryInterface(uint32_t riid, void **out) override;
    // 0x41b5a0 (slot 1): the incremented count.
    uint32_t AddRef() override;
    // 0x41b8f0 (slot 2): at a count of 1 or less, deletes this through slot 19; else the decremented count.
    uint32_t Release() override;

    // cITSObjectDefinition
    // 0x41b670 (slot 3, ret 4): TryGetField (slot 4) into a local 0: the field, or -1 for an index with none.
    int32_t GetField(uint32_t index) override;
    // 0x41b690 (slot 4, ret 8): *out = -1, then a word field (sign-extended) or a wide field; whether one answered.
    bool TryGetField(uint32_t index, int32_t *out) override;
    // 0x41b6e0 (slot 5, ret 4): -1 for a wide index, else GetField (slot 3).
    int32_t GetWordField(uint32_t index) override;
    // 0x41b910 (slot 6, ret 8): a word field takes the low 16 bits, a wide field the value; whether it stored.
    bool SetField(uint32_t index, int32_t value) override;
    // 0x41b5b0 (slot 7, ret 4): where a field is stored: a wide field's pointer, a word field's address; the high word of a
    // wide pair answers the pair (slot 7 of the index below it); null past the fields.
    void *GetFieldAddress(uint32_t index) override;
    // 0x416360 (slot 8): MultiTileMasterID is 0.
    bool IsSingleTile() override;
    // 0x416340 (slot 9): not IsSingleTile (slot 8) and MultiTileSubIndex is -1.
    bool IsMultiTileLead() override;
    // 0x41b700 (slot 10, ret 8): MultiTileSubIndex split: its high byte (sign-extended) and its low byte.
    // eax-ignored: eax is left holding a stack argument (a register leftover of the stores), not a result.
    void GetMultiTileSubIndex(int32_t *high, int32_t *low) override;
    // 0x41b740 (slot 11, ret 8): the sub-index of a high and a low byte (the object is not read).
    int32_t MakeMultiTileSubIndex(int32_t high, int32_t low) override;
    // 0x416330, 0x416170 (slots 12, 13): bits 0 and 1 of MiscFlags.
    bool HasMiscFlag1() override;
    bool HasMiscFlag2() override;
    // 0x41b720 (slot 14, ret 4): out takes a copy of the name (its slot 17); true.
    bool GetName(cIGZString *out) override;
    // 0x41b960 (slot 15, ret 4): the name takes a copy of `name` (the name's slot 17).
    void SetName(const cIGZString &name) override;
    // 0x41b970 (slot 16, ret 4), 0x41b790 (slot 17, ret 4): the record above; always true.
    bool Write(ifaces::cIGZOStream *stream) override;
    bool Read(ifaces::cIGZIStream *stream) override;
    // Slot 18 GetRefCount (folded 0x1cc670).
    uint32_t GetRefCount() override { return mRefCount; }

    // +0x000: cITSObjectDefinition vtable pointer
    int16_t mWordFields[kWordFieldCount] = {};  // +0x004
    int32_t *mWideFields[kWideFieldCount] = {   // +0x0dc each points at two word fields
        WordPair(0),    WordPair(0xe),  WordPair(0x46), WordPair(0x48), WordPair(0x5c),
        WordPair(0x15), WordPair(0x17), WordPair(0x1d), WordPair(0x34), WordPair(0x40)};
    cRZString mName;                            // +0x104
    uint32_t mRefCount = 0;                     // +0x124

private:
    int32_t *WordPair(uint32_t index) { return reinterpret_cast<int32_t *>(&mWordFields[index]); }
};
static_assert(sizeof(cEdithObjectDefinition) == cEdithObjectDefinition::kSize);
static_assert(offsetof(cEdithObjectDefinition, mWordFields) == 0x4);
static_assert(offsetof(cEdithObjectDefinition, mWideFields) == 0xdc);
static_assert(offsetof(cEdithObjectDefinition, mName) == 0x104);
static_assert(offsetof(cEdithObjectDefinition, mRefCount) == 0x124);

// cTSPersistResourceT<cEdithObjectDefinition, 'OBJD'>: the definition as a persist resource: 0x140 bytes, made by Create
// 0x416180 (class 'OBJD' of the cTSSimCOMDirector), the only creation site of any definition. The definition is followed by its
// cIGZPersistResource (+0x128) and cIGZSerializable (+0x12c) faces and the resource's key (+0x130).
class cTSPersistObjectDefinition : public cEdithObjectDefinition,
                                   public cIGZPersistResource,
                                   public cIGZSerializable {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc2d00;             // primary (the definition's slots)
    static constexpr uint32_t kOriginalPersistVTable = 0xdc2d54;      // +0x128, 12 slots
    static constexpr uint32_t kOriginalSerializableVTable = 0xdc2d88; // +0x12c, 6 slots
    static constexpr uint32_t kSize = 0x140;
    static constexpr uint32_t kType = 0x4f424a44;                // 'OBJD': the class id and GZCLSID
    static constexpr uint32_t kPersistResourceIid = 0x456b8f1d;  // cIGZPersistResource
    static constexpr uint32_t kSerializableIid = 0xe4fda3d4;     // cIGZSerializable

    cTSPersistObjectDefinition() : mKey{0, 0, 0, 0} {} // built in place by Create
    ~cTSPersistObjectDefinition() override = default;  // slot 19: deleting destructor 0x4160e0

    // 0x416180 (cdecl): a new definition (all fields 0, no name, no key) queried for `riid`; false when the class has no
    // such interface.
    static bool Create(uint32_t riid, void **out);

    // cIGZUnknown, on every face
    // 0x4164a0 (slot 0 of the primary vtable, ret 8): cIGZPersistResource and cIGZSerializable give their faces, counted
    // through slot 1, true; any other iid goes on to cEdithObjectDefinition::QueryInterface.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cEdithObjectDefinition::AddRef(); }   // 0x416150
    uint32_t Release() override { return cEdithObjectDefinition::Release(); } // 0x416510

    // cITSObjectDefinition and cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override { return cEdithObjectDefinition::Write(stream); } // 0x4165b0
    bool Read(ifaces::cIGZIStream *stream) override { return cEdithObjectDefinition::Read(stream); }   // 0x416500
    uint32_t GetGZCLSID() override { return kType; }                                                   // 0x416280

    // cITSObjectDefinition and cIGZPersistResource
    uint32_t GetRefCount() override { return cEdithObjectDefinition::GetRefCount(); } // 0x416290

    // cIGZPersistResource (folded with other classes' key accessors)
    cGZPersistResourceKey GetKey() override { return mKey; }                                // 0x1ebbd0
    bool SetKey(const cGZPersistResourceKey &key) override { mKey = key; return true; }     // 0x1eec50
    uint32_t GetType() override { return mKey.type; }                                       // 0x46390
    uint32_t GetGroup() override { return mKey.group; }                                     // 0x145770
    uint32_t GetInstance() override { return mKey.instance; }                               // 0x149cf0
    bool SetType(uint32_t type) override { mKey.type = type; return true; }                 // 0x1eefc0
    bool SetGroup(uint32_t group) override { mKey.group = group; return true; }             // 0x1eeb70
    bool SetInstance(uint32_t instance) override { mKey.instance = instance; return true; } // 0x1eec40

    // +0x128: cIGZPersistResource vtable pointer
    // +0x12c: cIGZSerializable vtable pointer
    union {
        cGZPersistResourceKey mKey; // +0x130
        uint32_t mPersistFields[4]; // the key's words, for the image-free lot world's stand-in (standalone/lot_tick_world.h)
    };
};
static_assert(sizeof(cTSPersistObjectDefinition) == cTSPersistObjectDefinition::kSize);
static_assert(offsetof(cTSPersistObjectDefinition, mKey) == 0x130);
