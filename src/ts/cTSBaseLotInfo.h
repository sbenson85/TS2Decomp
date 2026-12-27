#pragma once
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSelfDescribing.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "rz/GameAllocator.h"
#include "rz/RZUnknownBase.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>
#include <vector>

// The heights handed in and out of a base lot info: one per grid corner, (width + 1) * (depth + 1).
using LotHeightVector = std::vector<float, GZServiceAllocator<float>>;

// cITSBaseLotInfo: what a lot is apart from where it stands: size, type, road sides, terrain heights, texts and the dirty
// bits of the resource that stores them. The slot order is the original's (vtable of cTSBaseLotInfo at +8).
class cITSBaseLotInfo : public cIGZUnknown {
public:
    virtual cITSBaseLotInfo *Clone() = 0;                          // slot 3
    virtual void SetSize(int32_t width, int32_t depth) = 0;        // slot 4
    virtual void GetSize(int32_t *width, int32_t *depth) = 0;      // slot 5; eax-ignored: 0x4c9530 leaves the second out pointer there
    virtual void GetInnerSize(int32_t *width, int32_t *depth) = 0; // slot 6: the size less one for each road side
    virtual void SetLotType(uint32_t type) = 0;                    // slot 7
    virtual uint32_t GetLotType() = 0;                             // slot 8
    virtual void SetRotation(uint8_t rotation) = 0;                // slot 9
    virtual uint32_t GetRotation() = 0;                            // slot 10
    virtual void SetRoadHeight(float value) = 0;                   // slot 11
    virtual float GetRoadHeight() = 0;                             // slot 12
    virtual void SetRoadOnSide(uint32_t side, bool road) = 0;      // slot 13
    virtual bool HasRoadOnSide(uint32_t side) = 0;                 // slot 14
    virtual bool SetHeights(const LotHeightVector &heights) = 0;   // slot 15: false when the count does not fit the size
    virtual bool GetHeights(LotHeightVector *heights) = 0;         // slot 16: false when there are none that fit
    virtual void SetName(const cIGZString &name) = 0;              // slot 17
    virtual void SetNameText(const char *name) = 0;                // slot 18
    virtual cIGZString *GetName() = 0;                             // slot 19
    virtual void SetDescription(const cIGZString &text) = 0;       // slot 20
    virtual cIGZString *GetDescription() = 0;                      // slot 21
    virtual void MarkChanged(uint32_t bits) = 0;                   // slot 22
    virtual void ClearFlags(uint32_t bits) = 0;                    // slot 23
    virtual bool HasFlags(uint32_t bits) = 0;                      // slot 24
    virtual uint32_t GetFlags() = 0;                               // slot 25
    virtual void SetExtraFlags(uint32_t bits) = 0;                 // slot 26
    virtual void ClearExtraFlags(uint32_t bits) = 0;               // slot 27
    virtual bool HasExtraFlags(uint32_t bits) = 0;                 // slot 28
    virtual uint32_t GetExtraFlags() = 0;                          // slot 29
    virtual void ResetExtraFlags() = 0;                            // slot 30
    virtual uint8_t GetApartmentCount() = 0;                       // slot 31
    virtual void SetApartmentCount(uint8_t value) = 0;             // slot 32
    virtual uint32_t GetRentHigh() = 0;                            // slot 33
    virtual void SetRentHigh(uint32_t value) = 0;                  // slot 34
    virtual uint32_t GetRentLow() = 0;                             // slot 35
    virtual void SetRentLow(uint32_t value) = 0;                   // slot 36
    virtual cIGZSerializable *AsSerializable() = 0;                // slot 37
    virtual cIGZPersistResource *AsPersistResource() = 0;          // slot 38
    virtual uint32_t GetLotClass() = 0;                            // slot 39
    virtual void SetLotClass(uint32_t value, bool lock) = 0;       // slot 40: an overriding class only gives way to another override
    virtual void ResetLotClass() = 0;                              // slot 41
};

// cTSBaseLotInfo (0xa4 bytes; game vtables +0 0xdccaa4, +8 0xdccac0, +0xc 0xdccb6c, +0x10 0xdccb88, +0x14 0xdccbbc),
// class id 0x6c589723: the lot record every cTSLotInfo holds, saved as a resource of its own.
class cTSBaseLotInfo : public rz::cRZUnknown,
                       public cITSBaseLotInfo,
                       public cIGZSerializable,
                       public cIGZPersistResource,
                       public cIGZSelfDescribing {
public:
    static constexpr uint32_t kOriginalVTable = 0xdccaa4;
    static constexpr uint32_t kOriginalInfoVTable = 0xdccac0;
    static constexpr uint32_t kOriginalSerializableVTable = 0xdccb6c;
    static constexpr uint32_t kOriginalPersistVTable = 0xdccb88;
    static constexpr uint32_t kOriginalDescribeVTable = 0xdccbbc;
    static constexpr uint32_t kClassId = 0x6c589723;
    static constexpr uint32_t kInterfaceId = 0x6c58971c; // cITSBaseLotInfo
    static constexpr uint32_t kChanged = 0x20;           // the dirty bit every change sets
    static constexpr uint32_t kNewFlags = 0x2000;        // the dirty bits of a new record
    static constexpr uint16_t kVersion = 0xb;

    cTSBaseLotInfo();                                 // 0x4c86c0
    explicit cTSBaseLotInfo(cITSBaseLotInfo *source); // 0x4c83d0
    cTSBaseLotInfo(const cTSBaseLotInfo &other);      // 0x4c8120
    ~cTSBaseLotInfo() override;                       // 0x4c8dc0 (the scalar deleting destructor)
    cTSBaseLotInfo &operator=(const cTSBaseLotInfo &) = delete;

    static cITSBaseLotInfo *Create(); // 0x4c9120, the class factory

    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override;
    uint32_t Release() override;

    cITSBaseLotInfo *Clone() override;
    void SetSize(int32_t width, int32_t depth) override;
    void GetSize(int32_t *width, int32_t *depth) override;
    void GetInnerSize(int32_t *width, int32_t *depth) override;
    void SetLotType(uint32_t type) override;
    uint32_t GetLotType() override;
    void SetRotation(uint8_t rotation) override;
    uint32_t GetRotation() override;
    void SetRoadHeight(float value) override;
    float GetRoadHeight() override;
    void SetRoadOnSide(uint32_t side, bool road) override;
    bool HasRoadOnSide(uint32_t side) override;
    bool SetHeights(const LotHeightVector &heights) override;
    bool GetHeights(LotHeightVector *heights) override;
    void SetName(const cIGZString &name) override;
    void SetNameText(const char *name) override;
    cIGZString *GetName() override;
    void SetDescription(const cIGZString &text) override;
    cIGZString *GetDescription() override;
    void MarkChanged(uint32_t bits) override;
    void ClearFlags(uint32_t bits) override;
    bool HasFlags(uint32_t bits) override;
    uint32_t GetFlags() override;
    void SetExtraFlags(uint32_t bits) override;
    void ClearExtraFlags(uint32_t bits) override;
    bool HasExtraFlags(uint32_t bits) override;
    uint32_t GetExtraFlags() override;
    void ResetExtraFlags() override;
    uint8_t GetApartmentCount() override;
    void SetApartmentCount(uint8_t value) override;
    uint32_t GetRentHigh() override;
    void SetRentHigh(uint32_t value) override;
    uint32_t GetRentLow() override;
    void SetRentLow(uint32_t value) override;
    cIGZSerializable *AsSerializable() override;
    cIGZPersistResource *AsPersistResource() override;
    uint32_t GetLotClass() override;
    void SetLotClass(uint32_t value, bool lock) override;
    void ResetLotClass() override;

    bool Write(ifaces::cIGZOStream *stream) override;
    bool Read(ifaces::cIGZIStream *stream) override;
    uint32_t GetGZCLSID() override;

    cGZPersistResourceKey GetKey() override;
    bool SetKey(const cGZPersistResourceKey &key) override;
    uint32_t GetType() override;
    uint32_t GetGroup() override;
    uint32_t GetInstance() override;
    bool SetType(uint32_t type) override;
    bool SetGroup(uint32_t group) override;
    bool SetInstance(uint32_t instance) override;
    uint32_t GetRefCount() override;

    bool Describe(void *target) override; // 0x4c9670: the target is a string, given the name
    bool DescribeMore(void *target) override;

    int32_t mWidth;              // +0x18
    int32_t mDepth;              // +0x1c
    uint32_t mLotType;           // +0x20
    uint8_t mRoadSides;          // +0x24, one bit per side
    uint8_t mRotation;           // +0x25
    cRZString mName;             // +0x28
    cRZString mDescription;      // +0x48
    uint32_t mFlags;             // +0x68, dirty bits
    uint32_t mExtraFlags;        // +0x6c
    cGZPersistResourceKey mKey;  // +0x70
    // The record's own copy uses the default allocator; only vectors passed across the interface use the service's.
    std::vector<float> mHeights; // +0x80
    float mRoadHeight;           // +0x8c
    uint8_t mApartmentCount;     // +0x90
    uint32_t mRentLow;           // +0x94
    uint32_t mRentHigh;          // +0x98
    uint32_t mLotClass;          // +0x9c
    bool mLotClassOverridden;    // +0xa0

private:
    size_t HeightCount() const { return static_cast<size_t>((uint32_t(mDepth) + 1) * (uint32_t(mWidth) + 1)); }
};
static_assert(sizeof(cTSBaseLotInfo) == 0xa4, "cTSBaseLotInfo size");

// The hook adapters: the original calling convention (this in ecx = the slot's face), our functions without virtual dispatch.
struct cTSBaseLotInfoAdapters {
    using Self = cTSBaseLotInfo;
    static Self *__fastcall Construct(Self *memory, void *);
    static Self *__fastcall ConstructFrom(Self *memory, void *, cITSBaseLotInfo *source);
    static Self *__fastcall CopyConstruct(Self *memory, void *, const Self *other);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **out);
    static cITSBaseLotInfo *__fastcall Clone(cITSBaseLotInfo *face, void *);
    static void __fastcall SetSize(cITSBaseLotInfo *face, void *, int32_t width, int32_t depth);
    static void __fastcall GetInnerSize(cITSBaseLotInfo *face, void *, int32_t *width, int32_t *depth);
    static void __fastcall SetLotType(cITSBaseLotInfo *face, void *, uint32_t type);
    static uint32_t __fastcall GetLotType(cITSBaseLotInfo *face, void *);
    static void __fastcall SetRotation(cITSBaseLotInfo *face, void *, uint8_t rotation);
    static uint32_t __fastcall GetRotation(cITSBaseLotInfo *face, void *);
    static void __fastcall SetRoadHeight(cITSBaseLotInfo *face, void *, float value);
    static float __fastcall GetRoadHeight(cITSBaseLotInfo *face, void *);
    static void __fastcall SetRoadOnSide(cITSBaseLotInfo *face, void *, uint32_t side, bool road);
    static bool __fastcall HasRoadOnSide(cITSBaseLotInfo *face, void *, uint32_t side);
    static bool __fastcall SetHeights(cITSBaseLotInfo *face, void *, const LotHeightVector &heights);
    static bool __fastcall GetHeights(cITSBaseLotInfo *face, void *, LotHeightVector *heights);
    static void __fastcall SetName(cITSBaseLotInfo *face, void *, const cIGZString &name);
    static void __fastcall SetNameText(cITSBaseLotInfo *face, void *, const char *name);
    static void __fastcall SetDescription(cITSBaseLotInfo *face, void *, const cIGZString &text);
    static void __fastcall MarkChanged(cITSBaseLotInfo *face, void *, uint32_t bits);
    static void __fastcall ClearFlags(cITSBaseLotInfo *face, void *, uint32_t bits);
    static bool __fastcall HasFlags(cITSBaseLotInfo *face, void *, uint32_t bits);
    static void __fastcall SetExtraFlags(cITSBaseLotInfo *face, void *, uint32_t bits);
    static void __fastcall ClearExtraFlags(cITSBaseLotInfo *face, void *, uint32_t bits);
    static bool __fastcall HasExtraFlags(cITSBaseLotInfo *face, void *, uint32_t bits);
    static void __fastcall ResetExtraFlags(cITSBaseLotInfo *face, void *);
    static void __fastcall SetApartmentCount(cITSBaseLotInfo *face, void *, uint8_t value);
    static void __fastcall SetRentHigh(cITSBaseLotInfo *face, void *, uint32_t value);
    static void __fastcall SetRentLow(cITSBaseLotInfo *face, void *, uint32_t value);
    static void __fastcall SetLotClass(cITSBaseLotInfo *face, void *, uint32_t value, bool lock);
    static void __fastcall ResetLotClass(cITSBaseLotInfo *face, void *);
    static bool __fastcall Write(cIGZSerializable *face, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(cIGZSerializable *face, void *, ifaces::cIGZIStream *stream);
    static uint32_t __fastcall GetGZCLSID(cIGZSerializable *face, void *);
    static bool __fastcall Describe(cIGZSelfDescribing *face, void *, void *target);
};
