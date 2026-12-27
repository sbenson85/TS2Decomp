#pragma once
#include "game/owned.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZMessage2Standard.h"

#include <cstddef>
#include <cstdint>

// cIGZMessage2NetStandard (iid 0x9b522635): the message's own face, for sending it. RVAs are 1.18.0.187.
class cIGZMessage2NetStandard : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9b522635;

    virtual cIGZSerializable *AsSerializable() = 0; // slot 3: the message's stream face, no reference taken
    // Dead: the constructor clears the byte, the class only stores and returns it, and nothing in the game asks for
    // this interface (its id appears once in the image, in QueryInterface 0x1c060e).
    virtual uint8_t GetUnidentifiedByte() = 0;           // slot 4
    virtual void SetUnidentifiedByte(uint8_t value) = 0; // slot 5
};

// cRZMessage2NetStandard (class id 0xfa198bb2): a standard message that can write itself to a stream and read itself back.
// 0x38 bytes: cIGZMessage2NetStandard (+0, vtable 0xda4100, 6 slots), cIGZSerializable (+4, 0xda411c, 6 slots), then the
// whole cRZMessage2Standard (+8, 0xda4138, its 38 slots), which has the reference count and the fields.
//
// Its one builder is its class factory, which is hooked, so every one of these messages carries our tables.
//
// The stream: the flag byte, the type, then only what the flags say is there: data words 1 to 3, the extra object (its
// class id, then what it writes itself), the string, data word 4. The counted object (SetIGZUnknown) is not sent.
class cRZMessage2NetStandard : public cIGZMessage2NetStandard, public cIGZSerializable, public cRZMessage2Standard {
public:
    static constexpr uint32_t kVTable = 0xda4100;             // the game's
    static constexpr uint32_t kSerializableVTable = 0xda411c; // the +4 face's
    static constexpr uint32_t kMessageVTable = 0xda4138;      // the +8 face's
    static constexpr uint32_t kClassId = 0xfa198bb2;
    static constexpr uint32_t kSerializableIid = 0xe4fda3d4; // cIGZSerializable
    static const void *OwnVTable();                          // ours
    static const void *OwnSerializableVTable();
    static const void *OwnMessageVTable();

    cRZMessage2NetStandard();           // 0x1c0307
    ~cRZMessage2NetStandard() override; // 0x1c036d; +8 slot 37 the deleting destructor 0x1c03fc

    // 0x1c053f: a new message, not counted; its standard message face (the COM director's class 0xfa198bb2). Null when
    // the allocation fails.
    static cRZMessage2Standard *__cdecl Create();

    // cIGZUnknown (all three faces). 0x1c060e: the own id gives the first face, cIGZSerializable's the second; the others
    // are cRZMessage2Standard's to answer.
    bool QueryInterface(uint32_t riid, void **out) override;
    uint32_t AddRef() override { return cRZMessage2Standard::AddRef(); }
    uint32_t Release() override { return cRZMessage2Standard::Release(); }

    // cIGZMessage2NetStandard: folded bodies (0x1c04e0, 0x1c05f0, 0x148300)
    cIGZSerializable *AsSerializable() override { return this; }
    uint8_t GetUnidentifiedByte() override { return mUnidentified34; }
    void SetUnidentifiedByte(uint8_t value) override { mUnidentified34 = value; }

    // cIGZSerializable. Both always answer true, whatever the stream says.
    bool Write(ifaces::cIGZOStream *stream) override; // +4 slot 3, 0x1c093d
    bool Read(ifaces::cIGZIStream *stream) override;  // +4 slot 4, 0x1c06a1
    uint32_t GetGZCLSID() override { return kClassId; } // +4 slot 5, 0x1c0576

    uint8_t mUnidentified34 = 0; // +0x34
};

static_assert(sizeof(cRZMessage2NetStandard) == 0x38, "cRZMessage2NetStandard layout");
static_assert(offsetof(cRZMessage2NetStandard, mRefCount) == 0x0c, "cRZMessage2NetStandard: the message at +8");
static_assert(offsetof(cRZMessage2NetStandard, mUnidentified34) == 0x34, "cRZMessage2NetStandard layout");

// Our vtables' addresses as link-time constants: names for the compiler's tables (cRZMessage2NetStandard.size.cpp).
extern "C" const OwnedVTable ts2_cRZMessage2NetStandard_vftable;
extern "C" const OwnedVTable ts2_cRZMessage2NetStandard_serializable_vftable;
extern "C" const OwnedVTable ts2_cRZMessage2NetStandard_message_vftable;
inline const void *cRZMessage2NetStandard::OwnVTable() { return &ts2_cRZMessage2NetStandard_vftable; }
inline const void *cRZMessage2NetStandard::OwnSerializableVTable() { return &ts2_cRZMessage2NetStandard_serializable_vftable; }
inline const void *cRZMessage2NetStandard::OwnMessageVTable() { return &ts2_cRZMessage2NetStandard_message_vftable; }
