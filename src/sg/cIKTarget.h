#pragma once
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h" // cIGZPersistSerializableReferent
#include "sg/cSharedChannel.h"   // SharedChannelTypeName: the persist type record

#include <cstddef>
#include <cstdint>

// nGZSceneDBAnim::cIKTarget (lane 261118n; real C++ inheritance since lane 261123n): an IK target, 0xf4 bytes, made by
// its class factory Create (registered with the COM director, class id 0xeb2a8e03). RVAs are 1.18.0.187. The RTTI's
// bases: virtual cIIKTarget (on cIGZPersistSerializableReferent, on cIGZUnknown). An IK chain (cIKChain) holds its
// targets and is each one's owner; animations' IK records are read through the targets' read-only twin,
// cIKTargetConstProxy, which answers the same 30 slots from a packed record.
//
// Layout (0xf4 bytes; the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xe638e0, 1 slot: the deleting destructor 0x9e9100)
//   +0x04 vbptr (the image's 0xe63960: word 1 = the face (+0xf0), relative to +4)
//   +0x08 reference count
//   +0x0c owner: the chain that holds the target, as its persist face; weak (never AddRef'd or released; the
//         destructor clears it)
//   +0x10 a dword flag (streamed as a signed word; the const proxy keeps it as a byte)
//   +0x14 name, +0x34 side-swapped name (built from the name), +0x54, +0x74, +0x94, +0xb4 four more names (cRZString)
//   +0xd4 .. +0xe8 the NameCrc of each of the six names, in order (C1..C6)
//   +0xec vtordisp of the face (= vbtable word 1 - 0xec)
//   +0xf0 the face (cIIKTarget; the image's vtable 0xe638e8, 30 slots). The most-derived constructor first stores the
//         interface's vtable 0xe63864 there.
//
// Every face slot of the image is a vtordisp thunk `sub ecx, [ecx - 4]; jmp body` fused with its body in one db
// function, so a body's `this` is the face; the bodies are hooked, through cIKTargetAdapters. Bodies the image shares
// with other classes' vtables, not hooked (our overrides below, reached through our own tables): AddRef, Release, the
// getters of names 4..6 (slots 19..21) and of the six CRCs (slots 22..27).
namespace nGZSceneDBAnim {

// cIIKTarget (iid 0xeb2a8dfb; the image's own table 0xe63864): an IK target's interface. The persist slots 3..6 are
// cIGZPersistSerializableReferent's; slot 6 asks the owner.
class cIIKTarget : public cIGZPersistSerializableReferent {
public:
    virtual cIGZPersistSerializableReferent *SetOwner(cIGZPersistSerializableReferent *owner) = 0; // 7
    virtual uint32_t SetFlag(uint32_t flag) = 0;                                                    // 8
    virtual uint32_t SetName(const char *name) = 0;                                                 // 9
    virtual uint32_t SetName3(const char *name) = 0;                                                // 10
    virtual uint32_t SetName4(const char *name) = 0;                                                // 11
    virtual uint32_t SetName5(const char *name) = 0;                                                // 12
    virtual uint32_t SetName6(const char *name) = 0;                                                // 13
    virtual cIGZPersistSerializableReferent *GetOwner() = 0;                                        // 14
    virtual uint32_t GetFlag() = 0;                                                                 // 15
    virtual const char *GetName() = 0;                                                              // 16
    virtual const char *GetSwappedName() = 0;                                                       // 17
    virtual const char *GetName3() = 0;                                                             // 18
    virtual const char *GetName4() = 0;                                                             // 19
    virtual const char *GetName5() = 0;                                                             // 20
    virtual const char *GetName6() = 0;                                                             // 21
    virtual uint32_t GetCrc1() = 0;                                                                 // 22
    virtual uint32_t GetCrc2() = 0;                                                                 // 23
    virtual uint32_t GetCrc3() = 0;                                                                 // 24
    virtual uint32_t GetCrc4() = 0;                                                                 // 25
    virtual uint32_t GetCrc5() = 0;                                                                 // 26
    virtual uint32_t GetCrc6() = 0;                                                                 // 27
    virtual bool Matches(uint32_t crc, uint32_t tag) = 0;                                           // 28
    virtual bool Accepts(uint32_t crc) = 0;                                                         // 29
};

class cIKTarget : public virtual cIIKTarget {
public:
    static constexpr uint32_t kSize = 0xf4;
    static constexpr int32_t kFaceOffset = 0xf0; // the virtual base's static place (the adapters' distance)
    static constexpr uint32_t kTypeId = 0xeb2a8e03;
    static constexpr uint32_t kVersion = 2;

    // 0x9e9180 (cdecl): a new target, as its face. 0x9e91c0: the type id.
    static cIIKTarget *Create();
    static uint32_t TypeId();

    // 0x9e8d30 (ret 4, the most-derived flag): no owner, flag 0, six empty names, CRCs 0.
    cIKTarget();
    // 0x9e8ed0: the owner cleared (not released), the names destroyed last to first.
    virtual ~cIKTarget(); // primary slot 0: the deleting destructor 0x9e9100
    cIKTarget(const cIKTarget &) = delete;
    cIKTarget &operator=(const cIKTarget &) = delete;

    // ---- the face cIIKTarget (this = object + 0xf0) ----
    bool QueryInterface(uint32_t riid, void **ppv) override;                                         // 0, 0x9e91e0
    uint32_t AddRef() override;                                                                      // 1 (shared)
    uint32_t Release() override;                                                                     // 2 (shared)
    void Read(ifaces::cIGZPersistReader *reader) override;                                           // 3, 0x9e9250
    cPersistTypeInfo GetTypeInfo() override;                                                         // 4, 0x9e9540
    void Write(ifaces::cIGZPersistWriter *writer) override;                                          // 5, 0x9e9670
    void *GetOwnerInfo() override;                                                                // 6, 0x9e9350
    cIGZPersistSerializableReferent *SetOwner(cIGZPersistSerializableReferent *owner) override;      // 7, 0x9e9430
    uint32_t SetFlag(uint32_t flag) override;                                                        // 8, 0x9e94c0
    uint32_t SetName(const char *name) override;                                                     // 9, 0x9e9390
    uint32_t SetName3(const char *name) override;                                                    // 10, 0x9e9480
    uint32_t SetName4(const char *name) override;                                                    // 11, 0x9e9450
    uint32_t SetName5(const char *name) override;                                                    // 12, 0x9e94e0
    uint32_t SetName6(const char *name) override;                                                    // 13, 0x9e9400
    cIGZPersistSerializableReferent *GetOwner() override;                                            // 14, 0x9e91d0
    uint32_t GetFlag() override;                                                                     // 15, 0x9e9510
    const char *GetName() override;                                                                  // 16, 0x9e9130
    const char *GetSwappedName() override;                                                           // 17, 0x9e9150
    const char *GetName3() override;                                                                 // 18, 0x9e9370
    const char *GetName4() override;                                                                 // 19 (shared)
    const char *GetName5() override;                                                                 // 20 (shared)
    const char *GetName6() override;                                                                 // 21 (shared)
    uint32_t GetCrc1() override;                                                                     // 22 (shared)
    uint32_t GetCrc2() override;                                                                     // 23 (shared)
    uint32_t GetCrc3() override;                                                                     // 24 (shared)
    uint32_t GetCrc4() override;                                                                     // 25 (shared)
    uint32_t GetCrc5() override;                                                                     // 26 (shared)
    uint32_t GetCrc6() override;                                                                     // 27 (shared)
    bool Matches(uint32_t crc, uint32_t tag) override;                                               // 28, 0x9e95f0
    bool Accepts(uint32_t crc) override;                                                             // 29, 0x9e9640

    // Read's and Write's bodies with the image's eax (the slots return nothing, as the interface declares them; the
    // hooks' adapters pass it on).
    uint32_t ReadTarget(ifaces::cIGZPersistReader *reader);
    uint32_t WriteTarget(ifaces::cIGZPersistWriter *writer);

    uint32_t mRefCount;                       // +0x08
    cIGZPersistSerializableReferent *mOwner;  // +0x0c (weak)
    uint32_t mFlag;                           // +0x10
    // Built and destroyed by hand, as the image's constructor and destructor do.
    union { ::cRZString mName; };             // +0x14
    union { ::cRZString mSwappedName; };      // +0x34
    union { ::cRZString mName3; };            // +0x54
    union { ::cRZString mName4; };            // +0x74
    union { ::cRZString mName5; };            // +0x94
    union { ::cRZString mName6; };            // +0xb4
    uint32_t mCrc[6];                         // +0xd4: NameCrc of the names above, in order
};
static_assert(sizeof(cIKTarget) == cIKTarget::kSize && offsetof(cIKTarget, mRefCount) == 0x08 &&
                  offsetof(cIKTarget, mOwner) == 0x0c && offsetof(cIKTarget, mFlag) == 0x10 &&
                  offsetof(cIKTarget, mName) == 0x14 && offsetof(cIKTarget, mSwappedName) == 0x34 &&
                  offsetof(cIKTarget, mName6) == 0xb4 && offsetof(cIKTarget, mCrc) == 0xd4,
              "cIKTarget layout");

// The RVA hooks' entry points (src/hook/tables/cIKChain.cpp): each the class's member, called qualified, `this` from
// the static distance of the face the image's body takes (object + 0xf0); the destructors take the object.
struct cIKTargetAdapters {
    static void __fastcall Destruct(cIKTarget *self, void *);                                              // 0x9e8ed0
    static cIKTarget *__fastcall DeletingDestructor(cIKTarget *self, void *, uint32_t flags);              // 0x9e9100
    static bool __fastcall QueryInterface(void *face, void *, uint32_t riid, void **ppv);                  // 0x9e91e0
    static uint32_t __fastcall Read(void *face, void *, ifaces::cIGZPersistReader *reader);                // 0x9e9250
    static SharedChannelTypeName *__fastcall GetTypeInfo(void *face, void *, SharedChannelTypeName *out);  // 0x9e9540
    static uint32_t __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);               // 0x9e9670
    static void *__fastcall GetOwnerInfo(void *face, void *);                                           // 0x9e9350
    static cIGZPersistSerializableReferent *__fastcall SetOwner(void *face, void *,
                                                                cIGZPersistSerializableReferent *owner);   // 0x9e9430
    static uint32_t __fastcall SetFlag(void *face, void *, uint32_t flag);                                 // 0x9e94c0
    static uint32_t __fastcall SetName(void *face, void *, const char *name);                              // 0x9e9390
    static uint32_t __fastcall SetName3(void *face, void *, const char *name);                             // 0x9e9480
    static uint32_t __fastcall SetName4(void *face, void *, const char *name);                             // 0x9e9450
    static uint32_t __fastcall SetName5(void *face, void *, const char *name);                             // 0x9e94e0
    static uint32_t __fastcall SetName6(void *face, void *, const char *name);                             // 0x9e9400
    static cIGZPersistSerializableReferent *__fastcall GetOwner(void *face, void *);                       // 0x9e91d0
    static uint32_t __fastcall GetFlag(void *face, void *);                                                // 0x9e9510
    static const char *__fastcall GetName(void *face, void *);                                             // 0x9e9130
    static const char *__fastcall GetSwappedName(void *face, void *);                                      // 0x9e9150
    static const char *__fastcall GetName3(void *face, void *);                                            // 0x9e9370
    static bool __fastcall Matches(void *face, void *, uint32_t crc, uint32_t tag);                        // 0x9e95f0
    static bool __fastcall Accepts(void *face, void *, uint32_t crc);                                      // 0x9e9640
};

// The constructor's hook: our compiler's constructor (thiscall, the most-derived flag last on the stack), by a C name
// the linker resolves (/alternatename in cIKTarget.cpp). A code address.
extern "C" const uint8_t AN_cIKTarget_Constructor; // 0x9e8d30

} // namespace nGZSceneDBAnim
