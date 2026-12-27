#pragma once
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"

#include <cstddef>
#include <cstdint>
#include <string>

// nGZSceneDBAnim::cSharedChannel (lane 261116l; real C++ inheritance since lane 261122l): the heap channel base of
// cSharedChannelUniformFrames, cSharedChannelCubicKeys, cSharedChannelFunctionHair and nTSSG::cSharedChannelFunction
// (0x8c bytes). RVAs are 1.18.0.187. The RTTI's bases: virtual cISharedChannel (itself on
// cIGZPersistSerializableReferent).
//
// Layout (0x8c bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe623e4, 3 slots: 0 the deleting destructor, 1 Owner (folded), 2 SetFlag)
//   +0x04 vbptr (the most-derived class's vbtable; word 1 = face - (object + 4))
//   +0x08 reference count         +0x0c cRZString name           +0x2c cRZString side-swapped name
//   +0x4c NameCrc(name)           +0x50 NameCrc(swapped name)    +0x54 the target (an interface with a virtual base,
//   +0x58 the owner (face slot 8 sets it, primary slot 1 returns it)    AddRef/Release through it)
//   +0x5c the target's word       +0x60 cRZString text           +0x80 bool (primary slot 2, Read)
//   +0x84 vtordisp of the virtual base (= vbtable word 1 - 0x84)
//   +0x88 the virtual base cISharedChannel (the image's face vtable 0xe623f4, 29 slots)
//
// The image's face vtables (this class's and every derived class's) hold vtordisp thunks `sub ecx, [ecx - 4]` into
// the bodies, so a body's `this` is the face's static place in cSharedChannel, object + 0x88, for every class of the
// family; our compiler's overrides take the same `this`, and the hooks reach them through cSharedChannelAdapters.
// nTSSG::cSharedChannelFunction (ours since lane 261124t, sg/nTSSGChannelFunction.h) derives from it like the others;
// the image's thunks for the slots it does not override jump to the hooked body RVAs.
//
// Interfaces called through, by slot (receivers named at each call):
//   the face (through the vbtable, so a derived class's override runs): 6, 7, 15, 16, 21, 22, 28.
//   Read's reader: GetUint32, GetGZStr, ReadObject (iid 0x5b016a10, the target), ReadTypeInfo.
//   Write's writer: SetUint32, WriteGZStr, WriteSerialized, WriteTypeInfo.
namespace ifaces {
class cIChannelType;
} // namespace ifaces

namespace nGZSceneDBAnim {

class cIIKChain; // sg/cIKChain.h

// The record GetTypeName fills: a new cRZString (AddRef'd), the type id and a count (cPersistTypeInfo's layout; the
// family's headers use this name).
struct SharedChannelTypeName {
    void *name;
    uint32_t typeId;
    uint32_t count;
};
static_assert(sizeof(SharedChannelTypeName) == sizeof(cPersistTypeInfo), "the persist type record");

// cISharedChannel (iid 0xfb01a840): the face the family's users call. Slots 0-6 are the referent's; the pure slots
// (12, 13, 14, 17, 18, 26, 27) are the derived classes'.
class cISharedChannel : public cIGZPersistSerializableReferent {
public:
    virtual uint32_t SetTarget(void *target, uint32_t word) = 0;                     // 7
    virtual void SetOwner(void *owner) = 0;                                          // 8
    virtual uint32_t SetName(const char *name) = 0;                                  // 9 (returns the second CRC)
    virtual std::string *SetText(const char *text) = 0;                              // 10
    virtual void Unidentified11(uint32_t value) = 0;                                         // 11 UNKNOWN: takes a word; every implementation is empty and no caller was found
    virtual bool IsConstant() = 0;                                                   // 12
    virtual void Collapse() = 0;                                                     // 13
    virtual uint32_t ForEachBetween(float from, float to, float step, uint32_t visitor) = 0; // 14
    virtual ifaces::cIChannelType *GetTarget() = 0;                                                   // 15
    virtual uint32_t ChannelTypeId() = 0;                                            // 16: the word SetTarget stored
    // 17: cIChannelStrategy::ApplyKeysCached (time, ids, cache, out) of the channel type's handler, over these keys.
    virtual uint32_t ApplyCached(float time, uint32_t a, uint32_t b, uint32_t c) = 0;     // 17
    // 18: the value at `time` into `out` through the type's strategy (its ApplyKeys); ids = the key-index hint (3 words)
    virtual uint32_t Apply(float time, int32_t *ids, void *out) = 0;
    virtual const char *GetName() = 0;                                               // 19
    virtual uint32_t CopySwappedNameTo(void *string) = 0;                            // 20
    virtual uint32_t GetNameCrc() = 0;                                               // 21
    virtual uint32_t GetSwappedNameCrc() = 0;                                        // 22
    virtual const char *GetText() = 0;                                               // 23
    virtual int32_t FindTextIndex() = 0;                                             // 24
    virtual cIIKChain *FindTextItem() = 0;                                           // 25: the IK chain named by the text
    virtual float Duration() = 0;                                                    // 26
    // 27: whether the channel replaces what lies below it (AddChannel) rather than adding to it (AddAdditiveChannel);
    // read as a byte by cActiveAnimAttribute, cActiveAnimSkeletalStep and cActiveAnimIKUpdate.
    virtual uint32_t ReplacesBase() = 0;
    virtual bool GetFlag() = 0;                                                      // 28
};

class cSharedChannel : public virtual cISharedChannel {
public:
    static constexpr uint32_t kVTable = 0xe623e4;     // the image's primary vtable
    static constexpr uint32_t kFaceVTable = 0xe623f4; // the image's cISharedChannel vtable, 29 slots
    static constexpr uint32_t kSize = 0x8c;
    static constexpr int32_t kFaceOffset = 0x88;      // the virtual base's static place (the adapters' distance)

    // 0x9d8fc0 (ret 4; the most-derived flag is not read: the class is abstract): every field in order.
    cSharedChannel();
    // 0x9d90c0: the target cleared and released, the owner cleared, the members destroyed in reverse order.
    virtual ~cSharedChannel();                         // primary slot 0: the deleting destructor 0x9d9240
    cSharedChannel(const cSharedChannel &) = delete;
    cSharedChannel &operator=(const cSharedChannel &) = delete;

    // ---- the primary vtable ----
    virtual void *Owner();                             // 1: the owner (the image's body is folded)
    virtual void SetFlag(bool value);                  // 2, 0x9d9800 (also the derived classes' slot)

    // ---- the virtual base cISharedChannel (this = object + 0x88) ----
    bool QueryInterface(uint32_t riid, void **ppv) override;      // 0, 0x9d95d0
    uint32_t AddRef() override;                                   // 1, 0x9d9270
    uint32_t Release() override;                                  // 2, 0x9d9760
    void Read(ifaces::cIGZPersistReader *reader) override;        // 3, 0x9d9640: ReadChannel's work
    cPersistTypeInfo GetTypeInfo() override;                      // 4, 0x9d9880
    void Write(ifaces::cIGZPersistWriter *writer) override;       // 5, 0x9d9940: WriteChannel's work
    void *GetOwnerInfo() override;                             // 6, 0x9d9790
    uint32_t SetTarget(void *target, uint32_t word) override;     // 7, 0x9d9520
    void SetOwner(void *owner) override;                          // 8 (0x9d97d0, folded)
    uint32_t SetName(const char *name) override;                  // 9, 0x9d9820
    std::string *SetText(const char *text) override;              // 10, 0x9d97f0
    void Unidentified11(uint32_t value) override;                         // 11 (folded: nothing)
    ifaces::cIChannelType *GetTarget() override;                                   // 15 (folded)
    uint32_t ChannelTypeId() override;                            // 16 (folded)
    const char *GetName() override;                               // 19, 0x9d9590
    uint32_t CopySwappedNameTo(void *string) override;            // 20, 0x9d95b0
    uint32_t GetNameCrc() override;                               // 21 (folded)
    uint32_t GetSwappedNameCrc() override;                        // 22 (folded)
    const char *GetText() override;                               // 23, 0x9d9500
    int32_t FindTextIndex() override;                             // 24, 0x9d93c0
    cIIKChain *FindTextItem() override;                           // 25, 0x9d9290
    bool GetFlag() override;                                      // 28 (folded)

    // Read's and Write's bodies with the image's eax (the slots return nothing, as the referent interface declares
    // them; the hooks' adapters pass it on). Read returns the last Release's answer (0 when nothing was released),
    // Write the flag write's.
    uint32_t ReadChannel(ifaces::cIGZPersistReader *reader);
    uint32_t WriteChannel(ifaces::cIGZPersistWriter *writer);

    uint32_t mRefCount;           // +0x08
    // The strings are built and destroyed by hand, in the image's order (the destructor's).
    union {
        ::cRZString mName;        // +0x0c
    };
    union {
        ::cRZString mSwappedName; // +0x2c
    };
    uint32_t mNameCrc;            // +0x4c
    uint32_t mSwappedNameCrc;     // +0x50
    void *mTarget;                // +0x54
    void *mOwner;                 // +0x58
    uint32_t mTargetWord;         // +0x5c
    union {
        ::cRZString mText;        // +0x60
    };
    bool mFlag;                   // +0x80

private:
    bool SearchByText(int32_t &index, cIIKChain *&item);
};
static_assert(sizeof(cSharedChannel) == cSharedChannel::kSize && offsetof(cSharedChannel, mRefCount) == 0x08 &&
                  offsetof(cSharedChannel, mName) == 0x0c && offsetof(cSharedChannel, mSwappedName) == 0x2c &&
                  offsetof(cSharedChannel, mNameCrc) == 0x4c && offsetof(cSharedChannel, mTarget) == 0x54 &&
                  offsetof(cSharedChannel, mOwner) == 0x58 && offsetof(cSharedChannel, mTargetWord) == 0x5c &&
                  offsetof(cSharedChannel, mText) == 0x60 && offsetof(cSharedChannel, mFlag) == 0x80,
              "cSharedChannel layout");

// The RVA hooks' entry points (src/hook/tables/AnimKeys.cpp): each the class's member, called qualified, `this` from
// the static distance of the face the image's body takes (object + 0x88).
struct cSharedChannelAdapters {
    static void __fastcall Destruct(cSharedChannel *self, void *);                                   // 0x9d90c0
    static cSharedChannel *__fastcall DeletingDestructor(cSharedChannel *self, void *, uint32_t flags); // 0x9d9240
    static void __fastcall SetFlag(cSharedChannel *self, void *, bool value);                         // 0x9d9800
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);           // 0x9d95d0
    static uint32_t __fastcall AddRef(void *face, void *);                                            // 0x9d9270
    static uint32_t __fastcall Release(void *face, void *);                                           // 0x9d9760
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);           // 0x9d9640
    static SharedChannelTypeName *__fastcall GetTypeName(void *face, void *, SharedChannelTypeName *out); // 0x9d9880
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);          // 0x9d9940
    static void *__fastcall GetOwnerInfo(void *face, void *);                                      // 0x9d9790
    static uint32_t __fastcall SetTarget(void *face, void *, void *target, uint32_t word);            // 0x9d9520
    static uint32_t __fastcall SetName(void *face, void *, const char *name);                         // 0x9d9820
    static std::string *__fastcall SetText(void *face, void *, const char *text);                     // 0x9d97f0
    static const char *__fastcall GetName(void *face, void *);                                        // 0x9d9590
    static uint32_t __fastcall CopySwappedNameTo(void *face, void *, void *string);                   // 0x9d95b0
    static const char *__fastcall GetText(void *face, void *);                                        // 0x9d9500
    static int32_t __fastcall FindTextIndex(void *face, void *);                                      // 0x9d93c0
    static void *__fastcall FindTextItem(void *face, void *);                                         // 0x9d9290
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag on the stack, ret 4), which C++
// cannot name: a C name the linker resolves to the decorated one (/alternatename in cSharedChannel.cpp). A code
// address. The derived classes not yet converted call it with flag 0 (src/sg/cSharedChannel*.cpp).
extern "C" const uint8_t AN_cSharedChannel_Constructor;

} // namespace nGZSceneDBAnim
