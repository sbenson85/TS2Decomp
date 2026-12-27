#pragma once
#include "game/owned.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

// cITSUIMultiObjectSelectEntryObject (iid 0x509bf559, 14 slots): one object the multi-object dialog offers.
class cITSUIMultiObjectSelectEntryObject : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x509bf559;

    virtual uint32_t GetGuid() = 0;                                         // slot 3 (folded 0x15e970): the row key
    virtual int32_t GetObjectId() = 0;                                      // slot 4 (folded 0x15f390)
    virtual const cIGZString *GetName() = 0;                                // slot 5 (folded 0x18ea60)
    virtual int32_t GetValue() = 0;                                         // slot 6 (folded 0x147770)
    virtual bool IsChosen() = 0;                                            // slot 7 (folded 0x1d12a0)
    virtual void SetGuid(uint32_t guid) = 0;                                // slot 8 (folded 0x2109b0)
    virtual void SetObjectId(int32_t id) = 0;                               // slot 9 (folded 0x1f9ac0)
    virtual cIGZString &SetName(const cIGZString &name) = 0;                // slot 10 (folded 0x6f741a)
    virtual void SetValue(int32_t value) = 0;                               // slot 11 (folded 0x2108e0)
    virtual void SetChosen(bool chosen) = 0;                                // slot 12 (folded 0x6f7410)
    virtual int8_t Compare(cITSUIMultiObjectSelectEntryObject *other) = 0;  // slot 13 (0x6f6846): by name
};

// cTSUIMultiObjectSelectEntryObject (0x3c bytes; RVAs 1.18.0.187): cRZUnknown (+0, vtable 0xdeff84, 6 slots) and
// cITSUIMultiObjectSelectEntryObject (+8, vtable 0xdeffa0, 14 slots).
class cTSUIMultiObjectSelectEntryObject : public cRZUnknown, public cITSUIMultiObjectSelectEntryObject {
public:
    static constexpr uint32_t kSize = 0x3c;
    static constexpr uint32_t kOriginalVTable = 0xdeff84;
    static constexpr uint32_t kOriginalFaceVTable = 0xdeffa0;

    static const void *OwnVTable();
    static const void *OwnFaceVTable();

    cTSUIMultiObjectSelectEntryObject();           // 0x6f62b3
    ~cTSUIMultiObjectSelectEntryObject() override; // 0x6f645a (deleting: slot 3, 0x6f66a0)

    cTSUIMultiObjectSelectEntryObject(const cTSUIMultiObjectSelectEntryObject &) = delete;
    cTSUIMultiObjectSelectEntryObject &operator=(const cTSUIMultiObjectSelectEntryObject &) = delete;

    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x6f7350 (face thunk 0x6f738d)
    uint32_t AddRef() override { return cRZUnknown::AddRef(); }
    uint32_t Release() override { return cRZUnknown::Release(); }

    uint32_t GetGuid() override { return mGuid; }
    int32_t GetObjectId() override { return mObjectId; }
    const cIGZString *GetName() override { return &mName; }
    int32_t GetValue() override { return mValue; }
    bool IsChosen() override { return mChosen; }
    void SetGuid(uint32_t guid) override { mGuid = guid; }
    void SetObjectId(int32_t id) override { mObjectId = id; }
    cIGZString &SetName(const cIGZString &name) override { return mName = name; }
    void SetValue(int32_t value) override { mValue = value; }
    void SetChosen(bool chosen) override { mChosen = chosen; }
    int8_t Compare(cITSUIMultiObjectSelectEntryObject *other) override;

    cRZString mName;       // +0x0c
    uint32_t mGuid = 0;    // +0x2c
    int32_t mObjectId = 0; // +0x30
    int32_t mValue = 0;    // +0x34
    bool mChosen = false;  // +0x38
};

static_assert(sizeof(cTSUIMultiObjectSelectEntryObject) == cTSUIMultiObjectSelectEntryObject::kSize, "size");
static_assert(offsetof(cTSUIMultiObjectSelectEntryObject, mName) == 0x0c, "layout");
static_assert(offsetof(cTSUIMultiObjectSelectEntryObject, mGuid) == 0x2c, "layout");
static_assert(offsetof(cTSUIMultiObjectSelectEntryObject, mObjectId) == 0x30, "layout");
static_assert(offsetof(cTSUIMultiObjectSelectEntryObject, mValue) == 0x34, "layout");
static_assert(offsetof(cTSUIMultiObjectSelectEntryObject, mChosen) == 0x38, "layout");

extern "C" const uint8_t cTSUIMultiObjectSelectEntryObject_Constructor; // 0x6f62b3
extern "C" const uint8_t cTSUIMultiObjectSelectEntryObject_Destructor;  // 0x6f645a

extern "C" const OwnedVTable ts2_cTSUIMultiObjectSelectEntryObject_vftable;
extern "C" const OwnedVTable ts2_cTSUIMultiObjectSelectEntryObject_face_vftable;
inline const void *cTSUIMultiObjectSelectEntryObject::OwnVTable()
{
    return &ts2_cTSUIMultiObjectSelectEntryObject_vftable;
}
inline const void *cTSUIMultiObjectSelectEntryObject::OwnFaceVTable()
{
    return &ts2_cTSUIMultiObjectSelectEntryObject_face_vftable;
}

struct cTSUIMultiObjectSelectEntryObjectAdapters {
    using Self = cTSUIMultiObjectSelectEntryObject;
    using Face = cITSUIMultiObjectSelectEntryObject;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static int8_t __fastcall Compare(Face *face, void *, Face *other);
};
