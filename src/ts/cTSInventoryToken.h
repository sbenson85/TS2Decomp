#pragma once
#include "gz/cIGZSerializable.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// cTSInventoryToken: one item of an inventory (src/ts/cTSInventory.h): an object definition guid, flag bits, a
// value, a category, a list of 16-bit properties and the id of the object it stands for (whose records live in the
// owner's group). Class id 0x4aba86f3, interface id 0x4aba86dd; vtable 0xdcdc44 (31 slots). The factory 0x4eb300
// allocates 0x24 bytes and zeroes every field. RVAs are 1.18.0.187.
//
// Entries (the inventory's second list) are tokens too: property 0 is the stack count and property 1 the key
// that tells two stacks of one guid apart.

using InventoryPropertyList = std::vector<int16_t>;

// The token's own interface (RTTI cITSInventoryToken, a cIGZSerializable at +0): slots 6..29, then the virtual destructor
// as slot 30 (the scalar deleting destructor).
//
// Return widths match the original's: the 16-bit getters answer ax (GetValue sign-extends into eax), the tests al.
class cITSInventoryToken : public cIGZSerializable {
public:
    static constexpr uint32_t kInterfaceId = 0x4aba86dd;

    virtual uint32_t GetGuid() = 0;                                   // slot 6
    virtual void SetGuid(uint32_t guid) = 0;                          // slot 7
    virtual uint16_t GetFlags() = 0;                                  // slot 8
    virtual void SetFlags(uint16_t flags) = 0;                        // slot 9
    virtual bool TestFlags(uint16_t mask) = 0;                        // slot 10: any of `mask` set
    virtual void AddFlags(uint16_t mask) = 0;                         // slot 11
    virtual void ClearFlags(uint16_t mask) = 0;                       // slot 12
    virtual int32_t GetValue() = 0;                                   // slot 13
    virtual void SetValue(int16_t value) = 0;                         // slot 14
    virtual int16_t GetCategory() = 0;                                // slot 15
    virtual void SetCategory(int16_t category) = 0;                   // slot 16
    virtual void ClearProperties() = 0;                               // slot 17
    virtual int32_t GetPropertyCount() = 0;                           // slot 18
    virtual bool PopProperty(int16_t *out) = 0;                       // slot 19: removes the last into *out
    virtual void AddProperty(int16_t value) = 0;                      // slot 20: appends
    virtual uint16_t GetProperty(int16_t index) = 0;                  // slot 21: 0 out of range
    virtual bool SetProperty(int16_t index, int16_t value) = 0;       // slot 22: grows the list to reach `index`
    virtual bool RemoveProperty(int16_t index) = 0;                   // slot 23
    virtual InventoryPropertyList::iterator PropertyAt(int16_t index) = 0; // slot 24: end out of range
    virtual InventoryPropertyList::iterator PropertiesBegin() = 0;    // slot 25
    virtual InventoryPropertyList::iterator PropertiesEnd() = 0;      // slot 26
    virtual uint32_t GetObjectId() = 0;                               // slot 27
    virtual void SetObjectId(uint32_t id) = 0;                        // slot 28
    virtual cITSInventoryToken *CopyFrom(cITSInventoryToken *other) = 0; // slot 29: answers this
    virtual ~cITSInventoryToken() = default;                          // slot 30
};

class cTSInventoryToken : public cITSInventoryToken {
public:
    static constexpr uint32_t kOriginalVTable = 0xdcdc44;
    static constexpr uint32_t kClassId = 0x4aba86f3;
    static constexpr uint32_t kSerializableInterfaceId = 0xe4fda3d4;

    cTSInventoryToken() = default;
    ~cTSInventoryToken() override = default; // slot 30, 0x4eb220 (ret 4; bit 0 frees the 0x24 bytes)

    // 0x4eb300 (cdecl): the factory the COM director registers for kClassId.
    static cITSInventoryToken *__cdecl Create();

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override;          // slot 0, 0x4eb460
    uint32_t AddRef() override { return ++mRefCount; }                // slot 1, folded 0x148fb0
    uint32_t Release() override;                                      // slot 2, 0x4eb570
    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override;                 // slot 3, 0x4eb6f0
    bool Read(ifaces::cIGZIStream *stream) override;                  // slot 4, 0x4eb490
    uint32_t GetGZCLSID() override { return kClassId; }               // slot 5, 0x4eb350
    // cITSInventoryToken (one-line accessors share folded bodies; the RVAs are the ones in this vtable)
    uint32_t GetGuid() override { return mGuid; }                     // slot 6, folded 0x46390
    void SetGuid(uint32_t guid) override { mGuid = guid; }            // slot 7, folded 0x14a260
    uint16_t GetFlags() override { return mFlags; }                   // slot 8, folded 0x433660
    void SetFlags(uint16_t flags) override { mFlags = flags; }        // slot 9, folded 0x435620
    bool TestFlags(uint16_t mask) override { return (mFlags & mask) != 0; } // slot 10, 0x4eb6e0
    void AddFlags(uint16_t mask) override { mFlags |= mask; }         // slot 11, 0x4eb590
    void ClearFlags(uint16_t mask) override { mFlags &= ~mask; }      // slot 12, 0x4eb2a0
    int32_t GetValue() override { return mValue; }                   // slot 13, 0x4eb3f0
    void SetValue(int16_t value) override { mValue = value; }         // slot 14, 0x4eb6d0
    int16_t GetCategory() override { return mCategory; }              // slot 15, folded 0x46bf40
    void SetCategory(int16_t category) override { mCategory = category; } // slot 16, folded 0x46e2f0
    void ClearProperties() override { mProperties.clear(); }          // slot 17, folded 0x1f5280
    int32_t GetPropertyCount() override { return static_cast<int32_t>(mProperties.size()); } // slot 18, 0x4eb2b0
    bool PopProperty(int16_t *out) override;                          // slot 19, 0x4eb400
    void AddProperty(int16_t value) override { mProperties.push_back(value); } // slot 20, 0x4eb430
    uint16_t GetProperty(int16_t index) override;                     // slot 21, 0x4eb3a0
    bool SetProperty(int16_t index, int16_t value) override;          // slot 22, 0x4eb5a0
    bool RemoveProperty(int16_t index) override;                      // slot 23, 0x4eb2c0
    InventoryPropertyList::iterator PropertyAt(int16_t index) override; // slot 24, 0x4eb360
    InventoryPropertyList::iterator PropertiesBegin() override { return mProperties.begin(); } // slot 25, 0x4eb3e0
    InventoryPropertyList::iterator PropertiesEnd() override { return mProperties.end(); }     // slot 26, folded 0x4ea4a0
    uint32_t GetObjectId() override { return mObjectId; }             // slot 27, folded 0x15e550
    void SetObjectId(uint32_t id) override { mObjectId = id; }        // slot 28, folded 0x458280
    cITSInventoryToken *CopyFrom(cITSInventoryToken *other) override; // slot 29, 0x4eb180

private:
    bool HasPropertyAt(int16_t index) const
    {
        return index >= 0 && static_cast<size_t>(index) < mProperties.size();
    }

    // +0x00: the vtable pointer.
    uint32_t mRefCount = 0;              // +0x04
    uint32_t mGuid = 0;                  // +0x08: the object definition's guid
    uint16_t mFlags = 0;                 // +0x0c: bit 2 (4) marks the token for removal
    int16_t mValue = 0;                  // +0x0e
    InventoryPropertyList mProperties{}; // +0x10
    int16_t mCategory = 0;               // +0x1c
    uint32_t mObjectId = 0;              // +0x20: the object whose records the token carries, 0 for none

    friend struct cTSInventoryTokenLayout;
};

struct cTSInventoryTokenLayout {
    static_assert(sizeof(cTSInventoryToken) == 0x24, "cTSInventoryToken layout");
    static_assert(offsetof(cTSInventoryToken, mRefCount) == 0x04, "cTSInventoryToken refcount");
    static_assert(offsetof(cTSInventoryToken, mGuid) == 0x08, "cTSInventoryToken guid");
    static_assert(offsetof(cTSInventoryToken, mFlags) == 0x0c, "cTSInventoryToken flags");
    static_assert(offsetof(cTSInventoryToken, mValue) == 0x0e, "cTSInventoryToken value");
    static_assert(offsetof(cTSInventoryToken, mProperties) == 0x10, "cTSInventoryToken properties");
    static_assert(offsetof(cTSInventoryToken, mCategory) == 0x1c, "cTSInventoryToken category");
    static_assert(offsetof(cTSInventoryToken, mObjectId) == 0x20, "cTSInventoryToken object id");
};

// The RVA hooks' entry points (src/hook/tables/cTSInventory.cpp): every token the game creates carries our vtable (the
// Create hook), so these run only where the game calls an old entry point directly (the inventory's devirtualized calls).
struct cTSInventoryTokenAdapters {
    using Self = cTSInventoryToken;
    using Iterator = InventoryPropertyList::iterator;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static uint32_t __fastcall Release(Self *self, void *);
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream);
    static uint32_t __fastcall GetGZCLSID(Self *self, void *);
    static bool __fastcall TestFlags(Self *self, void *, uint16_t mask);
    static void __fastcall AddFlags(Self *self, void *, uint16_t mask);
    static void __fastcall ClearFlags(Self *self, void *, uint16_t mask);
    static int32_t __fastcall GetValue(Self *self, void *);
    static void __fastcall SetValue(Self *self, void *, int16_t value);
    static int32_t __fastcall GetPropertyCount(Self *self, void *);
    static bool __fastcall PopProperty(Self *self, void *, int16_t *out);
    static void __fastcall AddProperty(Self *self, void *, int16_t value);
    static uint16_t __fastcall GetProperty(Self *self, void *, int16_t index);
    static bool __fastcall SetProperty(Self *self, void *, int16_t index, int16_t value);
    static bool __fastcall RemoveProperty(Self *self, void *, int16_t index);
    static Iterator *__fastcall PropertyAt(Self *self, void *, Iterator *out, int16_t index);
    static Iterator *__fastcall PropertiesBegin(Self *self, void *, Iterator *out);
    static cITSInventoryToken *__fastcall CopyFrom(Self *self, void *, cITSInventoryToken *other);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};
