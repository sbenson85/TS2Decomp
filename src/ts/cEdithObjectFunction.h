#pragma once
#include "gz/cIGZSerializable.h"

#include <cstddef>
#include <cstdint>

// cIEdithObjectFunction (iid 0x5a7716f5): one entry of an object's function table, the tree ids an object function
// number runs (and its false-branch tree). RTTI: cIEdithObjectFunction > cIGZSerializable > cIGZUnknown. Slots 6-10 are
// declared here; slot 11 is the virtual destructor (deleting destructor 0x437ad0).
class cIEdithObjectFunction : public cIGZSerializable {
public:
    static constexpr uint32_t kIid = 0x5a7716f5;

    virtual int16_t GetTreeId() = 0;                            // slot 6  (0x432e30, folded)
    virtual void SetTreeId(int16_t id) = 0;                     // slot 7  (0x4351b0, folded)
    virtual int16_t GetFalseTreeId() = 0;                       // slot 8  (0x4328e0, folded)
    virtual void SetFalseTreeId(int16_t id) = 0;                // slot 9  (0x4350e0, folded)
    virtual void CopyFrom(cIEdithObjectFunction *other) = 0;    // slot 10 (0x437b70)
    virtual ~cIEdithObjectFunction() = default;                 // slot 11 (0x437ad0)
};

// cEdithObjectFunction: 12 bytes (vtable 0xdc4b44). Held by value in cEdithObjectFunctionTable's vector (the table's slot
// 11 hands out a pointer into it); nothing else creates one, so with the table's factory hooked no object carries the
// game's vtable and the slot bodies are trapped (docs/standalone-shape/dropping-adapters.md).
//
// Copies (the vector's growth) carry the two ids and start with a count of 0, as the original's uninitialized copies do.
class cEdithObjectFunction : public cIEdithObjectFunction {
public:
    static constexpr uint32_t kVTable = 0xdc4b44;
    static constexpr uint32_t kSize = 0xc;
    static constexpr uint32_t kClassIid = 0xe4fda3d4; // cIGZSerializable

    cEdithObjectFunction() = default;
    cEdithObjectFunction(const cEdithObjectFunction &other) : mTreeId(other.mTreeId), mFalseTreeId(other.mFalseTreeId) {}
    cEdithObjectFunction &operator=(const cEdithObjectFunction &other)
    {
        mTreeId = other.mTreeId;
        mFalseTreeId = other.mFalseTreeId;
        return *this;
    }
    ~cEdithObjectFunction() override = default; // slot 11: deleting destructor 0x437ad0

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // slot 0, 0x437dc0: 1, the interface and cIGZSerializable
    uint32_t AddRef() override { return ++mRefCount; }       // slot 1, folded 0x148fb0
    uint32_t Release() override;                             // slot 2, folded 0x436280 (shared with cEdithObjectTypeAttribute)

    // cIGZSerializable
    bool Write(ifaces::cIGZOStream *stream) override; // slot 3, 0x437fd0: false id, then tree id (two 16-bit values)
    bool Read(ifaces::cIGZIStream *stream) override;  // slot 4, 0x437e60: the same order
    uint32_t GetGZCLSID() override { return 0; }      // slot 5, 0x6c6b0 (shared: 0)

    // cIEdithObjectFunction
    int16_t GetTreeId() override { return mTreeId; }                          // slot 6, folded 0x432e30
    void SetTreeId(int16_t id) override { mTreeId = id; }                     // slot 7, folded 0x4351b0
    int16_t GetFalseTreeId() override { return mFalseTreeId; }                // slot 8, folded 0x4328e0
    void SetFalseTreeId(int16_t id) override { mFalseTreeId = id; }           // slot 9, folded 0x4350e0
    void CopyFrom(cIEdithObjectFunction *other) override;                     // slot 10, 0x437b70

    // +0x00 vtable
    uint32_t mRefCount = 0;   // +0x04
    int16_t mTreeId = 0;      // +0x08
    int16_t mFalseTreeId = 0; // +0x0a
};
static_assert(sizeof(cEdithObjectFunction) == 0xc, "cEdithObjectFunction layout");
static_assert(offsetof(cEdithObjectFunction, mRefCount) == 4);
static_assert(offsetof(cEdithObjectFunction, mTreeId) == 8);
static_assert(offsetof(cEdithObjectFunction, mFalseTreeId) == 0xa);
