#pragma once
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h" // cIGZPersistSerializableReferent
#include "sg/cIKTarget.h"        // cIIKTarget: the chain's targets
#include "sg/cSharedChannel.h"   // SharedChannelTypeName: the persist type record

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cIKChain (lane 261118n, rows AN-3b and AN-3g; real C++ inheritance since lane 261123n): an IK chain,
// 0x170 bytes, made by its class factory Create (type id 0x7d55b13e). RVAs are 1.18.0.187. The RTTI's bases: virtual
// cIIKChain (on cIGZPersistSerializableReferent, on cIGZUnknown). A chain holds its IK targets (counted, each told the
// chain is its owner), nine joint names (three of them with their side-swapped twins) and the CRCs of the names.
//
// Layout (0x170 bytes; the compiler's, checked below):
//   +0x000 primary vtable (the image's 0xe63764, 1 slot: the deleting destructor 0x9e7bd0)
//   +0x004 vbptr (the image's 0xe63838: word 1 = the face (+0x16c), relative to +4)
//   +0x008 reference count
//   +0x00c owner: weak (never counted; the destructor clears it). Face slot 6 forwards to its slot 6.
//   +0x010 a counted reference R: an object with a vbptr at +4, counted through its face (R + 4 + vbtable word 1,
//          slots 1 and 2). Read takes it from the reader's slot 24 (tag 0xc8ee76bf), Write hands its face to slot 25.
//          Its class is not identified.
//   +0x014 .. +0x114 nine names (cRZString, 0x20 bytes each): the name, its side-swapped twin, name 3 and its twin,
//          name 5 and its twin, names 7, 8, 9
//   +0x134 the targets: begin, end, capacity of a std::vector of counted cIIKTarget pointers (std::allocator)
//   +0x140 .. +0x164 ten CRC words: NameCrc of the name, its twin, name 3, name 5, name 3's twin, name 5's twin, names
//          7, 8, name 8's side-swapped form, name 9 (Read takes the words of names 3, 5, 7, 8, 8's twin and 9 as streamed)
//   +0x168 vtordisp of the face (vbtable word 1 - 0x168)
//   +0x16c the face (cIIKChain; the image's vtable 0xe6376c, 51 slots). The most-derived constructor first stores the
//          interface's vtable 0xe63694 there.
//
// Every face slot of the image is a vtordisp thunk `sub ecx, [ecx - 4]; jmp body` that the image keeps apart from its
// body (docs/verification.md row 28); a body's `this` is the face. The bodies are hooked, through cIKChainAdapters.
// Bodies the image shares with other classes' tables, not hooked (our overrides below, reached through our own
// tables): GetOwner (slot 25, its thunk 0x9e7cce folded with shared_vf_2b642e) and the CRC getters (slots 35..44).
namespace nGZSceneDBAnim {

// cIIKChain (iid 0x1d55b138; the image's own table 0xe63694): an IK chain's interface. The persist slots 3..6 are
// cIGZPersistSerializableReferent's; slot 6 asks the owner.
class cIIKChain : public cIGZPersistSerializableReferent {
public:
    virtual cIGZPersistSerializableReferent *SetOwner(cIGZPersistSerializableReferent *owner) = 0; // 7
    virtual uint32_t SetName(const char *name) = 0;            // 8: the name and its swapped twin
    virtual uint32_t SetName3(const char *name) = 0;           // 9: name 3 and its twin
    virtual uint32_t SetName5(const char *name) = 0;           // 10: name 5 and its twin
    virtual uint32_t SetName7(const char *name) = 0;           // 11
    virtual uint32_t SetName8(const char *name) = 0;           // 12
    virtual uint32_t SetName9(const char *name) = 0;           // 13
    virtual uint32_t SetNameCrc(uint32_t crc) = 0;             // 14
    virtual uint32_t SetSwappedNameCrc(uint32_t crc) = 0;      // 15
    virtual uint32_t SetName3Crc(uint32_t crc) = 0;            // 16
    virtual uint32_t SetName5Crc(uint32_t crc) = 0;            // 17
    virtual uint32_t SetSwappedName3Crc(uint32_t crc) = 0;     // 18
    virtual uint32_t SetSwappedName5Crc(uint32_t crc) = 0;     // 19
    virtual void SetRef(void *ref) = 0;                        // 20
    virtual cIGZPersistSerializableReferent *AddTarget(cIIKTarget *target) = 0;        // 21
    virtual uint32_t RemoveTargetAt(uint32_t index) = 0;       // 22
    virtual cIIKTarget *GetTargetAt(uint32_t index) = 0;       // 23
    virtual cIIKTarget *GetTargetAtConst(uint32_t index) = 0;  // 24 (the image's const twin of 23: the same body)
    virtual cIGZPersistSerializableReferent *GetOwner() = 0;   // 25
    virtual const char *GetName() = 0;                         // 26
    virtual const char *GetSwappedName() = 0;                  // 27
    virtual const char *GetName3() = 0;                        // 28
    virtual const char *GetSwappedName3() = 0;                 // 29
    virtual const char *GetName5() = 0;                        // 30
    virtual const char *GetSwappedName5() = 0;                 // 31
    virtual const char *GetName7() = 0;                        // 32
    virtual const char *GetName8() = 0;                        // 33
    virtual const char *GetName9() = 0;                        // 34
    virtual uint32_t GetNameCrc() = 0;                         // 35
    virtual uint32_t GetSwappedNameCrc() = 0;                  // 36
    virtual uint32_t GetName3Crc() = 0;                        // 37
    virtual uint32_t GetName5Crc() = 0;                        // 38
    virtual uint32_t GetSwappedName3Crc() = 0;                 // 39
    virtual uint32_t GetSwappedName5Crc() = 0;                 // 40
    virtual uint32_t GetName7Crc() = 0;                        // 41
    virtual uint32_t GetName8Crc() = 0;                        // 42
    virtual uint32_t GetSwappedName8Crc() = 0;                 // 43
    virtual uint32_t GetName9Crc() = 0;                        // 44
    virtual void *GetRef() = 0;                                // 45
    virtual int32_t IndexOfTarget(cIIKTarget *target) = 0;     // 46
    virtual uint32_t GetTargetCount() = 0;                     // 47
    virtual bool FindTagged(uint32_t crc, uint32_t tag) = 0;   // 48
    virtual bool AnyTargetAccepts(uint32_t crc) = 0;           // 49
    virtual bool HasFlag(uint32_t flag) = 0;                   // 50
};

class cIKChain : public virtual cIIKChain {
public:
    static constexpr uint32_t kSize = 0x170;
    static constexpr int32_t kFaceOffset = 0x16c; // the virtual base's static place (the adapters' distance)
    static constexpr uint32_t kTypeId = 0x7d55b13e;
    static constexpr uint32_t kVersion = 8;

    // 0x9e7de0 (cdecl): a new chain, as its face.
    static cIIKChain *Create();

    // 0x9e7550 (ret 4, the most-derived flag): no owner, no R, nine empty names, no targets, the CRCs 0.
    cIKChain();
    // 0x9e77e0: the owner cleared (not released), R released, every target removed, the names destroyed last to first.
    // noexcept(false): a target's throw (slot 7, in RemoveTargetAt) leaves the destructor, the rest as it is.
    virtual ~cIKChain() noexcept(false); // primary slot 0: the deleting destructor 0x9e7bd0
    cIKChain(const cIKChain &) = delete;
    cIKChain &operator=(const cIKChain &) = delete;

    // ---- the face cIIKChain (this = object + 0x16c) ----
    bool QueryInterface(uint32_t riid, void **ppv) override;                                    // 0, 0x9e7f70
    uint32_t AddRef() override;                                                                 // 1, 0x9e7cc0
    uint32_t Release() override;                                                                // 2, 0x9e82c0
    void Read(ifaces::cIGZPersistReader *reader) override;                                      // 3, 0x9e7fe0
    cPersistTypeInfo GetTypeInfo() override;                                                    // 4, 0x9e8880
    void Write(ifaces::cIGZPersistWriter *writer) override;                                     // 5, 0x9e8a50
    void *GetOwnerInfo() override;                                                           // 6, 0x9e83c0
    cIGZPersistSerializableReferent *SetOwner(cIGZPersistSerializableReferent *owner) override; // 7, 0x9e83e0
    uint32_t SetName(const char *name) override;                                                // 8, 0x9e8620
    uint32_t SetName3(const char *name) override;                                               // 9, 0x9e8460
    uint32_t SetName5(const char *name) override;                                               // 10, 0x9e8530
    uint32_t SetName7(const char *name) override;                                               // 11, 0x9e87f0
    uint32_t SetName8(const char *name) override;                                               // 12, 0x9e86f0
    uint32_t SetName9(const char *name) override;                                               // 13, 0x9e85f0
    uint32_t SetNameCrc(uint32_t crc) override;                                                 // 14, 0x9e8690
    uint32_t SetSwappedNameCrc(uint32_t crc) override;                                          // 15, 0x9e86c0
    uint32_t SetName3Crc(uint32_t crc) override;                                                // 16, 0x9e8400
    uint32_t SetName5Crc(uint32_t crc) override;                                                // 17, 0x9e84d0
    uint32_t SetSwappedName3Crc(uint32_t crc) override;                                         // 18, 0x9e8430
    uint32_t SetSwappedName5Crc(uint32_t crc) override;                                         // 19, 0x9e8500
    void SetRef(void *ref) override;                                                            // 20, 0x9e85a0
    cIGZPersistSerializableReferent *AddTarget(cIIKTarget *target) override;                                            // 21, 0x9e7c00
    uint32_t RemoveTargetAt(uint32_t index) override;                                           // 22, 0x9e82f0
    cIIKTarget *GetTargetAt(uint32_t index) override;                                           // 23, 0x9e7e70
    cIIKTarget *GetTargetAtConst(uint32_t index) override;                                      // 24, 0x9e7e70
    cIGZPersistSerializableReferent *GetOwner() override;                                       // 25 (shared)
    const char *GetName() override;                                                             // 26, 0x9e7f10
    const char *GetSwappedName() override;                                                      // 27, 0x9e7f30
    const char *GetName3() override;                                                            // 28, 0x9e7cf0
    const char *GetSwappedName3() override;                                                     // 29, 0x9e7d10
    const char *GetName5() override;                                                            // 30, 0x9e7db0
    const char *GetSwappedName5() override;                                                     // 31, 0x9e7dd0
    const char *GetName7() override;                                                            // 32, 0x9e8860
    const char *GetName8() override;                                                            // 33, 0x9e8830
    const char *GetName9() override;                                                            // 34, 0x9e7ea0
    uint32_t GetNameCrc() override;                                                             // 35 (shared)
    uint32_t GetSwappedNameCrc() override;                                                      // 36 (shared)
    uint32_t GetName3Crc() override;                                                            // 37 (shared)
    uint32_t GetName5Crc() override;                                                            // 38 (shared)
    uint32_t GetSwappedName3Crc() override;                                                     // 39 (shared)
    uint32_t GetSwappedName5Crc() override;                                                     // 40 (shared)
    uint32_t GetName7Crc() override;                                                            // 41 (shared)
    uint32_t GetName8Crc() override;                                                            // 42 (shared)
    uint32_t GetSwappedName8Crc() override;                                                     // 43 (shared)
    uint32_t GetName9Crc() override;                                                            // 44 (shared)
    void *GetRef() override;                                                                    // 45, 0x9e7e60
    int32_t IndexOfTarget(cIIKTarget *target) override;                                         // 46, 0x9e7ec0
    uint32_t GetTargetCount() override;                                                         // 47, 0x9e7f50
    bool FindTagged(uint32_t crc, uint32_t tag) override;                                       // 48, 0x9e8930
    bool AnyTargetAccepts(uint32_t crc) override;                                               // 49, 0x9e89d0
    bool HasFlag(uint32_t flag) override;                                                       // 50, 0x9e7d30

    // Read's and Write's bodies with the image's eax (the slots return nothing, as the interface declares them; the
    // hooks' adapters pass it on).
    uint32_t ReadChain(ifaces::cIGZPersistReader *reader);
    uint32_t WriteChain(ifaces::cIGZPersistWriter *writer);

    uint32_t mRefCount;                       // +0x008
    cIGZPersistSerializableReferent *mOwner;  // +0x00c (weak)
    void *mRef;                               // +0x010 (R; counted through its face)
    // Built and destroyed by hand, as the image's constructor and destructor do.
    union { ::cRZString mName; };             // +0x014
    union { ::cRZString mSwappedName; };      // +0x034
    union { ::cRZString mName3; };            // +0x054
    union { ::cRZString mSwappedName3; };     // +0x074
    union { ::cRZString mName5; };            // +0x094
    union { ::cRZString mSwappedName5; };     // +0x0b4
    union { ::cRZString mName7; };            // +0x0d4
    union { ::cRZString mName8; };            // +0x0f4
    union { ::cRZString mName9; };            // +0x114
    cIIKTarget **mTargetsBegin;               // +0x134 (a std::vector of counted targets)
    cIIKTarget **mTargetsEnd;                 // +0x138
    cIIKTarget **mTargetsCapacity;            // +0x13c
    uint32_t mNameCrc;                        // +0x140
    uint32_t mSwappedNameCrc;                 // +0x144
    uint32_t mName3Crc;                       // +0x148
    uint32_t mName5Crc;                       // +0x14c
    uint32_t mSwappedName3Crc;                // +0x150
    uint32_t mSwappedName5Crc;                // +0x154
    uint32_t mName7Crc;                       // +0x158 (also FindTagged's tag 0xfb5b3383)
    uint32_t mName8Crc;                       // +0x15c (nonzero: the chain has flag 1; AnyTargetAccepts skips name 7)
    uint32_t mSwappedName8Crc;                // +0x160
    uint32_t mName9Crc;                       // +0x164 (FindTagged's tag 0xe9c7f1ad)
};
static_assert(sizeof(cIKChain) == cIKChain::kSize && offsetof(cIKChain, mRefCount) == 0x08 &&
                  offsetof(cIKChain, mOwner) == 0x0c && offsetof(cIKChain, mRef) == 0x10 &&
                  offsetof(cIKChain, mName) == 0x14 && offsetof(cIKChain, mName9) == 0x114 &&
                  offsetof(cIKChain, mTargetsBegin) == 0x134 && offsetof(cIKChain, mNameCrc) == 0x140 &&
                  offsetof(cIKChain, mName9Crc) == 0x164,
              "cIKChain layout");

// The RVA hooks' entry points (src/hook/tables/cIKChain.cpp): each the class's member, called qualified, `this` from
// the static distance of the face the image's body takes (object + 0x16c); the destructors take the object.
struct cIKChainAdapters {
    using Referent = cIGZPersistSerializableReferent;
    static void __fastcall Destruct(cIKChain *self, void *);                                              // 0x9e77e0
    static cIKChain *__fastcall DeletingDestructor(cIKChain *self, void *, uint32_t flags);              // 0x9e7bd0
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);                // 0x9e7f70
    static uint32_t __fastcall AddRef(void *face, void *);                                               // 0x9e7cc0
    static uint32_t __fastcall Release(void *face, void *);                                              // 0x9e82c0
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);              // 0x9e7fe0
    static SharedChannelTypeName *__fastcall GetTypeInfo(void *face, void *, SharedChannelTypeName *out); // 0x9e8880
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);             // 0x9e8a50
    static void *__fastcall GetOwnerInfo(void *face, void *);                                         // 0x9e83c0
    static Referent *__fastcall SetOwner(void *face, void *, Referent *owner);                           // 0x9e83e0
    static uint32_t __fastcall SetName(void *face, void *, const char *name);                            // 0x9e8620
    static uint32_t __fastcall SetName3(void *face, void *, const char *name);                           // 0x9e8460
    static uint32_t __fastcall SetName5(void *face, void *, const char *name);                           // 0x9e8530
    static uint32_t __fastcall SetName7(void *face, void *, const char *name);                           // 0x9e87f0
    static uint32_t __fastcall SetName8(void *face, void *, const char *name);                           // 0x9e86f0
    static uint32_t __fastcall SetName9(void *face, void *, const char *name);                           // 0x9e85f0
    static uint32_t __fastcall SetNameCrc(void *face, void *, uint32_t crc);                             // 0x9e8690
    static uint32_t __fastcall SetSwappedNameCrc(void *face, void *, uint32_t crc);                      // 0x9e86c0
    static uint32_t __fastcall SetName3Crc(void *face, void *, uint32_t crc);                            // 0x9e8400
    static uint32_t __fastcall SetName5Crc(void *face, void *, uint32_t crc);                            // 0x9e84d0
    static uint32_t __fastcall SetSwappedName3Crc(void *face, void *, uint32_t crc);                     // 0x9e8430
    static uint32_t __fastcall SetSwappedName5Crc(void *face, void *, uint32_t crc);                     // 0x9e8500
    static void __fastcall SetRef(void *face, void *, void *ref);                                        // 0x9e85a0
    static cIGZPersistSerializableReferent *__fastcall AddTarget(void *face, void *, cIIKTarget *target);                        // 0x9e7c00
    static uint32_t __fastcall RemoveTargetAt(void *face, void *, uint32_t index);                       // 0x9e82f0
    static cIIKTarget *__fastcall GetTargetAt(void *face, void *, uint32_t index);                       // 0x9e7e70
    static const char *__fastcall GetName(void *face, void *);                                           // 0x9e7f10
    static const char *__fastcall GetSwappedName(void *face, void *);                                    // 0x9e7f30
    static const char *__fastcall GetName3(void *face, void *);                                          // 0x9e7cf0
    static const char *__fastcall GetSwappedName3(void *face, void *);                                   // 0x9e7d10
    static const char *__fastcall GetName5(void *face, void *);                                          // 0x9e7db0
    static const char *__fastcall GetSwappedName5(void *face, void *);                                   // 0x9e7dd0
    static const char *__fastcall GetName7(void *face, void *);                                          // 0x9e8860
    static const char *__fastcall GetName8(void *face, void *);                                          // 0x9e8830
    static const char *__fastcall GetName9(void *face, void *);                                          // 0x9e7ea0
    static void *__fastcall GetRef(void *face, void *);                                                  // 0x9e7e60
    static int32_t __fastcall IndexOfTarget(void *face, void *, cIIKTarget *target);                     // 0x9e7ec0
    static uint32_t __fastcall GetTargetCount(void *face, void *);                                       // 0x9e7f50
    static bool __fastcall FindTagged(void *face, void *, uint32_t crc, uint32_t tag);                   // 0x9e8930
    static bool __fastcall AnyTargetAccepts(void *face, void *, uint32_t crc);                           // 0x9e89d0
    static bool __fastcall HasFlag(void *face, void *, uint32_t flag);                                   // 0x9e7d30
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag last on the stack), by a C name
// the linker resolves (/alternatename in cIKChain.cpp). A code address.
extern "C" const uint8_t AN_cIKChain_Constructor; // 0x9e7550

} // namespace nGZSceneDBAnim
