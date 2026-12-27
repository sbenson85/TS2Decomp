#pragma once
#include "game/owned.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBRecord.h"

#include <cstddef>
#include <cstdint>

// cGZPersistDBRecord: the base record of the resource database, a cIGZPersistDBRecord with a reference count, access
// and state flags, a key and an optional child (the segment that opened it, whose reference the record holds). It is
// the +4 base of cGZPersistDBSerialRecord; the data slots (8-14) are left to subclasses. The game's table is 0xe5e990
// (21 slots); the object is 0x1c bytes. RVAs are 1.18.0.187.
class cGZPersistDBRecord : public cIGZPersistDBRecord {
public:
    static constexpr uint32_t kVTable = 0xe5e990;
    static const void *OwnVTable(); // ours (vtable pairs, tests/vt_pairs.cpp)

    // Interface ids QueryInterface accepts (compared directly, no subtraction).
    static constexpr uint32_t kIdUnknown = 1;         // cIGZUnknown
    static constexpr uint32_t kIdRecord = 0xe56b8f03; // cIGZPersistDBRecord

    // No count, no flags, `key`, and `child` held with a reference added (the serial record's constructor 0x99b7c0
    // builds this part inline).
    cGZPersistDBRecord(const cGZPersistResourceKey &key, cIGZUnknown *child);
    // 0x99b8c0: releases the child (the pointer is left as it is). The deleting destructor (slot 19, 0x99b960) frees
    // 0x1c bytes.
    // noexcept(false): the serial record overrides it together with the streams' destructors.
    virtual ~cGZPersistDBRecord() noexcept(false);

    bool QueryInterface(uint32_t riid, void **out) override;     // slot 0, 0x99cf40: the two ids, AddRef through slot 1
    uint32_t AddRef() override;                                  // slot 1 (0x469a20, folded): 16-bit increment
    uint32_t Release() override;                                 // slot 2, 0x99d050: at a count <= 1, delete this
    const cGZPersistResourceKey &GetKey() const override;        // slot 3 (0x142840, shared): the key
    void SetKey(const cGZPersistResourceKey &key) override;      // slot 4, 0x1e4dd0
    uint32_t GetAccessFlags() const override;                    // slot 5, 0x1df630: the flags' low byte
    bool Close() override;                                       // slot 6, 0x99ba60: the child's CloseRecord(this)
    bool Abort() override;                                       // slot 7, 0x99b9e0: the child's AbortRecord(this)
    bool QueryChild(uint32_t riid, void **out) override;         // slot 15, 0x1e03f0: the child's QueryInterface
    void SetChild(cIGZUnknown *child) override;                  // slot 16, 0x1e5060: AddRef the new, release the old
    bool TestHighFlags(uint8_t mask) override;                   // slot 17, 0x1e0960: (high byte & mask) == mask
    void SetHighFlags(uint8_t bits, bool set) override;          // slot 18, 0x1e5380
    // Slot 20, 0x1e4b20: the flags' low byte becomes `flags`; returns the flags word.
    virtual uint32_t SetAccessFlags(uint8_t flags);

protected:
    uint16_t mRefCount = 0;     // +4 (the serial record's AddRef and Release count here too)
    uint16_t mFlags = 0;        // +6: low byte the access flags, high byte the state bits
    cGZPersistResourceKey mKey; // +8
    cIGZUnknown *mChild;        // +0x18

    friend struct cGZPersistDBRecordLayoutCheck;
};

struct cGZPersistDBRecordLayoutCheck {
    static_assert(offsetof(cGZPersistDBRecord, mRefCount) == 4, "count at +4");
    static_assert(offsetof(cGZPersistDBRecord, mFlags) == 6, "flags at +6");
    static_assert(offsetof(cGZPersistDBRecord, mKey) == 8, "key at +8");
    static_assert(offsetof(cGZPersistDBRecord, mChild) == 0x18, "child at +0x18");
    static_assert(sizeof(cGZPersistDBRecord) == 0x1c, "the size 0x99b960 frees");
};

extern "C" const OwnedVTable ts2_cGZPersistDBRecord_vftable;
extern "C" const uint8_t cGZPersistDBRecord_Destructor; // ~cGZPersistDBRecord, for the 0x99b8c0 row
inline const void *cGZPersistDBRecord::OwnVTable() { return &ts2_cGZPersistDBRecord_vftable; }

// The hook rows' entry points (__thiscall bodies as __fastcall with the unused edx): each runs our member, qualified,
// on the object it is given (the game's or ours), so the slots the body calls go through the object's own table.
struct cGZPersistDBRecordAdapters {
    static bool __fastcall QueryInterface(cGZPersistDBRecord *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(cGZPersistDBRecord *self, void *);
    static void __fastcall SetKey(cGZPersistDBRecord *self, void *, const cGZPersistResourceKey &key);
    static uint32_t __fastcall GetAccessFlags(cGZPersistDBRecord *self, void *);
    static bool __fastcall Close(cGZPersistDBRecord *self, void *);
    static bool __fastcall Abort(cGZPersistDBRecord *self, void *);
    static bool __fastcall QueryChild(cGZPersistDBRecord *self, void *, uint32_t riid, void **out);
    static void __fastcall SetChild(cGZPersistDBRecord *self, void *, cIGZUnknown *child);
    static bool __fastcall TestHighFlags(cGZPersistDBRecord *self, void *, uint8_t mask);
    static void __fastcall SetHighFlags(cGZPersistDBRecord *self, void *, uint8_t bits, bool set);
    static cGZPersistDBRecord *__fastcall DeletingDestructor(cGZPersistDBRecord *self, void *, uint32_t flags);
    static uint32_t __fastcall SetAccessFlags(cGZPersistDBRecord *self, void *, uint8_t flags);
};
