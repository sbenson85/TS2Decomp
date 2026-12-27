#pragma once
#include "gz/cIGZSerializable.h"
#include "rz/cRZString.h"

#include <cstddef>
#include <cstdint>

class cIGZString;

// cITSTreeConstant (interface id 0x5c1286d5): one numbered constant of a behaviour constant table as the editor sees it: a
// name, a description, the 16-bit value, an optional range for the value and a display order. RTTI: cITSTreeConstant >
// cIGZSerializable > cIGZUnknown; slot order from the game's table 0xdc81f4.
class cITSTreeConstant : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0x5c1286d5;

    virtual int32_t GetIndex() = 0;                          // slot 6
    virtual bool IsUsed() = 0;                               // slot 7: false for a removed constant kept as a gap
    virtual int32_t GetOrder() = 0;                          // slot 8
    virtual const cIGZString *GetName() = 0;                 // slot 9
    virtual const cIGZString *GetDescription() = 0;          // slot 10
    virtual void SetName(const char *name) = 0;              // slot 11; eax-ignored: std::string::assign's result
    virtual void SetDescription(const char *description) = 0; // slot 12; eax-ignored: std::string::assign's result
    virtual int16_t GetValue() = 0;                          // slot 13
    virtual void SetValue(int16_t value) = 0;                // slot 14
    // The value's range, both ends written; false (and nothing written) when the constant has none.
    virtual bool GetRange(int16_t *low, int16_t *high) = 0;  // slot 15
    virtual void SetRange(int16_t low, int16_t high) = 0;    // slot 16: leaves whether there is a range alone
    virtual void SetHasRange(bool hasRange) = 0;             // slot 17
    // Takes the name, description, value and range of `other` (nothing for null). The index and order stay.
    virtual void CopyFrom(cITSTreeConstant *other) = 0;      // slot 18
    virtual ~cITSTreeConstant() = default;                   // slot 19
};

// cTSTreeConstant: 0x5c bytes, built by cTSTreeConstants alone (AddConstant and Read; the constructor is inline there).
// The stored form (Write) has neither the index nor the value: cTSTreeConstants::Load takes those from the 'BCON' record.
//
// Standalone shape (docs/standalone-shape.md): the compiler emits the vtable. No entry is hooked: the game's vtable is
// stored by cTSTreeConstants' two members only, so the slot bodies are trapped with that class's Create hook.
class cTSTreeConstant : public cITSTreeConstant {
public:
    static constexpr uint32_t kVTable = 0xdc81f4; // the game's, 20 slots
    static constexpr uint32_t kSize = 0x5c;

    cTSTreeConstant() = default;
    ~cTSTreeConstant() override = default; // slot 19: deleting destructor 0x44be70
    cTSTreeConstant(const cTSTreeConstant &) = delete;
    cTSTreeConstant &operator=(const cTSTreeConstant &) = delete;

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x44c8e0
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x44cc60

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override; // slot 3, 0x44d060
    bool Read(ifaces::cIGZIStream *stream) override;  // slot 4, 0x44c970
    uint32_t GetGZCLSID() override { return 0; }      // slot 5, folded 0x6c6b0

    // cITSTreeConstant (those marked folded share their body with other classes' accessors)
    int32_t GetIndex() override { return mIndex; }                                            // slot 6, folded 0x46390
    bool IsUsed() override { return mInUse != 0; }                                            // slot 7, folded 0x175a90
    int32_t GetOrder() override { return mOrder; }                                            // slot 8, folded 0x149cf0
    const cIGZString *GetName() override { return &mName; }                                   // slot 9, folded 0x44c540
    const cIGZString *GetDescription() override { return &mDescription; }                     // slot 10, folded 0x44c520
    void SetName(const char *name) override { mName.mString = name; }                         // slot 11, folded 0x3c7ca0
    void SetDescription(const char *text) override { mDescription.mString = text; }           // slot 12, folded 0x44cfa0
    int16_t GetValue() override { return mValue; }                                            // slot 13, folded 0x44c6c0
    void SetValue(int16_t value) override { mValue = value; }                                 // slot 14, folded 0x44d000
    bool GetRange(int16_t *low, int16_t *high) override;                                      // slot 15, 0x44c5a0
    void SetRange(int16_t low, int16_t high) override;                                        // slot 16, 0x44cfe0
    void SetHasRange(bool hasRange) override { mHasRange = hasRange; }                        // slot 17, folded 0x44cfb0
    void CopyFrom(cITSTreeConstant *other) override;                                          // slot 18, 0x44c220

    uint32_t mRefCount = 0;   // +0x04
    int32_t mIndex = 0;       // +0x08 the position in the table
    uint32_t mInUse = 0;      // +0x0c a dword in the stored form
    int32_t mOrder = 0;       // +0x10
    bool mHasRange = false;   // +0x14
    int16_t mRangeLow = 0;    // +0x16
    int16_t mRangeHigh = 0;   // +0x18
    int16_t mValue = 0;       // +0x1a
    cRZString mName;          // +0x1c
    cRZString mDescription;   // +0x3c
};
static_assert(sizeof(cTSTreeConstant) == 0x5c, "cTSTreeConstant layout (cTSTreeConstants news 0x5c)");
static_assert(offsetof(cTSTreeConstant, mRefCount) == 0x04);
static_assert(offsetof(cTSTreeConstant, mIndex) == 0x08);
static_assert(offsetof(cTSTreeConstant, mInUse) == 0x0c);
static_assert(offsetof(cTSTreeConstant, mOrder) == 0x10);
static_assert(offsetof(cTSTreeConstant, mHasRange) == 0x14);
static_assert(offsetof(cTSTreeConstant, mRangeLow) == 0x16);
static_assert(offsetof(cTSTreeConstant, mRangeHigh) == 0x18);
static_assert(offsetof(cTSTreeConstant, mValue) == 0x1a);
static_assert(offsetof(cTSTreeConstant, mName) == 0x1c);
static_assert(offsetof(cTSTreeConstant, mDescription) == 0x3c);
