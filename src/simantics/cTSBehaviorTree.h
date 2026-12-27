#pragma once
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZUnknown.h"
#include "rz/cRZString.h"
#include "simantics/SimAnticsParams.h"
#include "simantics/cTSBehaviorNode.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
class cTSBehavior;
} // namespace ifaces

// A vector of reference-counted interface pointers (MSVC std::vector layout: begin, end, capacity limit).
// Elements are cIGZUnknown-style objects: slot 1 is AddRef, slot 2 Release. The three helpers below are the
// shared functions the tree calls; they are used by many other classes, which is why they are hooked here
// only where they are byte-identical.
struct RefPtrVector {
    void **mFirst; // +0
    void **mLast;  // +4
    void **mEnd;   // +8

    uint32_t Size() const { return static_cast<uint32_t>(mLast - mFirst); }
    void Clear() noexcept;   // 0x176f00: Release every element (slot 2), then the end follows the begin; storage kept
    void Destroy() noexcept; // 0x14c060: Release every element, free the storage (sized delete; blocks of 0x1000 bytes
                             // and more carry the pre-aligned pointer in the dword before them), all three pointers zero
    // 0x14aac0 (__thiscall, ret 8; src/simantics/RefPtrVectorGrow.cpp): std::vector<counted pointer>::_Emplace_reallocate
    // over operator new, the push_back growth path: puts a copy of *value at `where` into a bigger block (1.5 times the
    // capacity, at least one more element; blocks of 0x1000 bytes and more are aligned as in Destroy), copies the old
    // elements over (each counted again), releases the old ones and frees the old block. Returns the new element's address.
    // When counting throws, what the new block holds is released and the block freed before the error goes on.
    void **EmplaceReallocate(void **where, void *const *value);
};

static_assert(sizeof(RefPtrVector) == 12, "RefPtrVector layout");

// Primitive-set / validator interface held by cTSBehaviorTree::mPrimitives (+0x3c).
// Slots 5-7 are called by cTSBehavior (DescribeNode, DescribePrimitive, GetPrimitiveName); slot 8 is called by
// cTSBehaviorTree::CheckNode (0x46c470) to validate primitive nodes (opcode < 0x100).
class cITSBehaviorPrimitives : public cIGZUnknown {
public:
    // UNKNOWN: slots 3 and 4 of the primitive set; only slots 5-8 are called anywhere in src/
    virtual void UnidentifiedSlot3() = 0;                                                                   // slot 3
    virtual void UnidentifiedSlot4() = 0;                                                                   // slot 4
    virtual void DescribeNode(cIGZUnknown *behavior, uint32_t a, cIGZUnknown *node, cIGZString *out) = 0;   // slot 5
    virtual void DescribePrimitive(cIGZUnknown *behavior, uint32_t a, uint32_t b, cIGZString *out) = 0;     // slot 6
    virtual void GetPrimitiveName(uint32_t opcode, cIGZString *out) = 0;                                    // slot 7
    virtual uint8_t CheckNode(cITSBehaviorNode *node) = 0;                                                  // slot 8
};

// Graph visitor interface passed to cTSBehaviorTree::VisitGraph (slot 35, 0x46e3f0).
class cITSBehaviorTreeVisitor {
public:
    virtual void Begin() = 0;                                                                               // slot 0
    virtual void OnNode(uint16_t nodeIndex, uint16_t trueTarget, uint16_t falseTarget) = 0;                 // slot 1
    virtual void OnBackEdge(uint16_t parentIndex, uint16_t parentDepth,
                            uint16_t nodeIndex, uint16_t nodeDepth) = 0;                                    // slot 2
    virtual void OnUnreachableNode(uint16_t nodeIndex) = 0;                                                 // slot 3
    virtual void End() = 0;                                                                                 // slot 4
};

// cITSBehaviorTree (interface id 0x5b267c7c): the 38-slot primary interface of cTSBehaviorTree (vtable 0xdc9020),
// deriving from cIGZSerializable (slots 0..5).
class cITSBehaviorTree : public cIGZSerializable {
public:
    virtual int16_t GetFormatVersion() = 0;                                                                 // slot 6,  0x46bf40 (shared)
    virtual void SetFormatVersion(int16_t version) = 0;                                                     // slot 7,  0x46e2f0 (shared)
    virtual uint32_t GetTreeVersion() = 0;                                                                  // slot 8,  0x15f390 (shared)
    virtual void SetTreeVersion(uint32_t version) = 0;                                                      // slot 9,  0x1f9ac0 (shared)
    virtual uint8_t GetTreeType() = 0;                                                                      // slot 10, 0x46a260 (shared)
    virtual void SetTreeType(uint8_t type) = 0;                                                             // slot 11, 0x46de50 (shared)
    virtual uint8_t GetArgCount() = 0;                                                                      // slot 12, 0x46bd30
    virtual void SetArgCount(uint8_t count) = 0;                                                            // slot 13, 0x46e260 (shared)
    virtual uint8_t GetLocalCount() = 0;                                                                    // slot 14, 0x46a7d0
    virtual void SetLocalCount(uint32_t v) = 0;                                                             // slot 15, 0x46e150
    virtual uint8_t GetFlags() = 0;                                                                         // slot 16, 0x41c610 (shared)
    virtual void SetFlags(uint32_t v) = 0;                                                                  // slot 17, 0x46e0d0
    virtual uint8_t GetCacheFlags() = 0;                                                                    // slot 18, 0x1bcdd0 (shared)
    virtual void SetCacheFlags(uint8_t flags) = 0;                                                          // slot 19, 0x46e0c0 (shared)
    virtual uint16_t GetNodeCount() = 0;                                                                    // slot 20, 0x46a190
    virtual void SetNodeCount(uint16_t count) = 0;                                                          // slot 21, 0x300a0 (shared: no-op)
    virtual cITSBehaviorNode *GetNode(uint32_t index) = 0;                                                  // slot 22, 0x46a170
    // UNKNOWN: slot 23 is folded 0x12e40 (xor eax, eax; ret 4); nothing in src/ calls it
    virtual cITSBehaviorNode *UnidentifiedSlot23(uint32_t index) = 0;                                       // slot 23, 0x12e40 (shared: null)
    virtual bool AddNode(uint32_t opcode, uint32_t trueTarget, uint32_t falseTarget,
                         const XPrimParam *param) = 0;                                                      // slot 24, 0x469910
    // UNKNOWN: slot 25 is folded 0x18a7a0 (xor al, al; ret 4); nothing in src/ calls it
    virtual bool UnidentifiedSlot25(uint32_t index) = 0;                                                    // slot 25, 0x18a7a0 (shared: false)
    virtual void ClearNodes() = 0;                                                                          // slot 26, 0x469c90
    virtual bool IsJumpTarget(int32_t index) = 0;                                                           // slot 27, 0x46c3f0
    virtual uint8_t CheckNode(int16_t index) = 0;                                                           // slot 28, 0x46c470
    virtual cITSBehaviorPrimitives *GetPrimitives() = 0;                                                    // slot 29, 0x1674b0 (shared)
    virtual void SetPrimitives(cITSBehaviorPrimitives *primitives) = 0;                                     // slot 30, 0x46e120 (shared)
    virtual void ExportTo(cITSBehaviorTree *dest) = 0;                                                      // slot 31, 0x469cb0
    virtual cIGZString *GetName() = 0;                                                                      // slot 32, 0x1c8800 (shared)
    virtual cIGZString *SetName(const cIGZString *name) = 0;                                                // slot 33, 0x46e170
    virtual void AnalyseFlags(ifaces::cTSBehavior *provider) = 0;                                           // slot 34, 0x469a30
    virtual void VisitGraph(cITSBehaviorTreeVisitor *visitor) = 0;                                          // slot 35, 0x46e3f0
    virtual cITSBehaviorTree *AsBehaviorTree() = 0;                                                         // slot 36, 0x1413e0 (shared: this)
    virtual cITSBehaviorTree *AsBehaviorTreeConst() = 0;                                                    // slot 37, 0x1413e0 (shared: this)
};

// cTSPersistResourceImpl (vtable 0xdc4b0c, 13 slots, 0x14 bytes): abstract base implementing the key accessors of
// cIGZPersistResource (AddRef/Release stay pure virtual; slot 12 is the virtual deleting destructor 0x437b40).
// Inherited at +4 by cTSBehaviorTree and cEdithObjectFunctionTable.
class cTSPersistResourceImpl : public cIGZPersistResource {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc4b0c;
    static constexpr uint32_t kIidUnknown = 1;
    static constexpr uint32_t kIidPersistResource = 0x456b8f1d;

    cTSPersistResourceImpl() : mKey{} {}
    virtual ~cTSPersistResourceImpl() {} // slot 12, 0x437b40

    bool QueryInterface(uint32_t riid, void **out) override;                // slot 0,  0x437e30 (shared)
    cGZPersistResourceKey GetKey() override;                                // slot 3,  0x437d70
    bool SetKey(const cGZPersistResourceKey &key) override;                 // slot 4,  0x437fb0
    uint32_t GetType() override;                                            // slot 5,  0x147a30 (shared)
    uint32_t GetGroup() override;                                           // slot 6,  0x46390  (shared)
    uint32_t GetInstance() override;                                        // slot 7,  0x145770 (shared)
    bool SetType(uint32_t type) override;                                   // slot 8,  0x437fc0 (shared)
    bool SetGroup(uint32_t group) override;                                 // slot 9,  0x1eefc0 (shared)
    bool SetInstance(uint32_t instance) override;                           // slot 10, 0x1eeb70 (shared)
    uint32_t GetRefCount() override;                                        // slot 11, 0x6c6b0  (shared: 0)

    cGZPersistResourceKey mKey; // +0x04 (+0x08 in cTSBehaviorTree)
};

static_assert(sizeof(cTSPersistResourceImpl) == 0x14, "cTSPersistResourceImpl layout");
static_assert(offsetof(cTSPersistResourceImpl, mKey) == 4, "cTSPersistResourceImpl layout");

// cTSBehaviorTree (1.18.0.187): a SimAntics BHAV resource, a list of cTSBehaviorNode plus the header of the
// tree. Resource type 0x42484156 ("BHAV"). Standalone shape: real C++ 2-face MI class deriving from
// cITSBehaviorTree (+0, vtable 0xdc9020, 38 slots) and cTSPersistResourceImpl (+4, vtable 0xdc90bc, 13 slots).
// The object is 0x60 bytes, created only by COM factory Create (0x46a020, registered in cTSSimCOMDirector).
//
//   +0x00 vtable (cITSBehaviorTree, original 0xdc9020)
//   +0x04 cTSPersistResourceImpl subobject (vtable 0xdc90bc; mKey at +0x08..+0x17)
//   +0x18 reference count (dword; AddRef/Release shared across both faces via compiler adjustor thunks)
//   +0x1c i16 format word: the BHAV signature read from the file, 0x8001..0x8009 (as signed 16 bits: -32767..-32759).
//         A positive value is the old format, which had no signature and started with the node count; the word
//         is then left holding that count.
//   +0x1e u16 node count (the count stored in the file; AddNode/Clear keep it equal to the vector size)
//   +0x20 u8 tree type          (0 for the old format)
//   +0x21 u8 argument count     (4)
//   +0x22 u8 local count        (4)
//   +0x23 u8 flags: bit 0 is cleared on reading; AnalyseFlags recomputes bits 0..2 (1 = analysed, 2 and 4 = what
//         the nodes reach)
//   +0x24 u8 cache flags        (formats from 0x8009 on)
//   +0x25..0x27 padding
//   +0x28 u32 tree version      (0xffff8009 from the constructor, 0 in the old format)
//   +0x2c vector of cTSBehaviorNode pointers (each held with a reference)
//   +0x38 owned interface pointer, released by the destructor (never written in the code of this class)
//   +0x3c owned primitive-set / validator pointer (mPrimitives), released by the destructor; CheckNode calls slot 8
//   +0x40 cRZString (0x20 bytes): the tree's name (at most 0x40 bytes, a NUL-terminated field in the file)
class cTSBehaviorTree : public cITSBehaviorTree, public cTSPersistResourceImpl {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc9020;
    static constexpr uint32_t kOriginalPersistVTable = 0xdc90bc;
    static constexpr uint32_t kClassId = 0x42484156;

    static constexpr uint32_t kIidTree = 0x5b267c7c;
    static constexpr uint32_t kIidSerializable = 0xe4fda3d4;

    cTSBehaviorTree();
    ~cTSBehaviorTree() override; // +4 slot 12 (0x469551 -> 0x469740)
    cTSBehaviorTree(const cTSBehaviorTree &) = delete;
    cTSBehaviorTree &operator=(const cTSBehaviorTree &) = delete;

    static cTSBehaviorTree *Create(); // 0x46a020 (__cdecl): new + construct

    // cIGZUnknown (both faces; +4 adjustor thunks emitted by compiler: 0x46d116, 0x165e38, 0x437f9b)
    bool QueryInterface(uint32_t iid, void **out) override;                 // slot 0,  0x46d0e0
    uint32_t AddRef() override;                                             // slot 1,  0x165e30 (shared)
    uint32_t Release() override;                                            // slot 2,  0x437f80 (shared)

    // cIGZSerializable (+0 slots 3..5)
    bool Write(ifaces::cIGZOStream *stream) override;                       // slot 3,  0x46ef80
    bool Read(ifaces::cIGZIStream *stream) override;                        // slot 4,  0x46d530
    uint32_t GetGZCLSID() override;                                         // slot 5,  0x46a120 ("BHAV")

    // cITSBehaviorTree (+0 slots 6..37)
    int16_t GetFormatVersion() override;                                    // slot 6,  0x46bf40 (shared)
    void SetFormatVersion(int16_t version) override;                        // slot 7,  0x46e2f0 (shared)
    uint32_t GetTreeVersion() override;                                     // slot 8,  0x15f390 (shared)
    void SetTreeVersion(uint32_t version) override;                         // slot 9,  0x1f9ac0 (shared)
    uint8_t GetTreeType() override;                                         // slot 10, 0x46a260 (shared)
    void SetTreeType(uint8_t type) override;                                // slot 11, 0x46de50 (shared)
    uint8_t GetArgCount() override;                                         // slot 12, 0x46bd30
    void SetArgCount(uint8_t count) override;                               // slot 13, 0x46e260 (shared)
    uint8_t GetLocalCount() override;                                       // slot 14, 0x46a7d0
    void SetLocalCount(uint32_t v) override;                                // slot 15, 0x46e150
    uint8_t GetFlags() override;                                            // slot 16, 0x41c610 (shared)
    void SetFlags(uint32_t v) override;                                     // slot 17, 0x46e0d0
    uint8_t GetCacheFlags() override;                                       // slot 18, 0x1bcdd0 (shared)
    void SetCacheFlags(uint8_t flags) override;                             // slot 19, 0x46e0c0 (shared)
    uint16_t GetNodeCount() override;                                       // slot 20, 0x46a190
    void SetNodeCount(uint16_t count) override;                             // slot 21, 0x300a0  (shared)
    cITSBehaviorNode *GetNode(uint32_t index) override;                     // slot 22, 0x46a170
    cITSBehaviorNode *UnidentifiedSlot23(uint32_t index) override;          // slot 23, 0x12e40  (shared)
    bool AddNode(uint32_t opcode, uint32_t trueTarget, uint32_t falseTarget,
                 const XPrimParam *param) override;                         // slot 24, 0x469910
    bool UnidentifiedSlot25(uint32_t index) override;                       // slot 25, 0x18a7a0 (shared)
    void ClearNodes() override;                                             // slot 26, 0x469c90
    bool IsJumpTarget(int32_t index) override;                              // slot 27, 0x46c3f0
    uint8_t CheckNode(int16_t index) override;                              // slot 28, 0x46c470
    cITSBehaviorPrimitives *GetPrimitives() override;                       // slot 29, 0x1674b0 (shared)
    void SetPrimitives(cITSBehaviorPrimitives *primitives) override;        // slot 30, 0x46e120 (shared)
    void ExportTo(cITSBehaviorTree *dest) override;                         // slot 31, 0x469cb0
    cIGZString *GetName() override;                                         // slot 32, 0x1c8800 (shared)
    cIGZString *SetName(const cIGZString *name) override;                   // slot 33, 0x46e170
    void AnalyseFlags(ifaces::cTSBehavior *provider) override;              // slot 34, 0x469a30
    void VisitGraph(cITSBehaviorTreeVisitor *visitor) override;             // slot 35, 0x46e3f0
    cITSBehaviorTree *AsBehaviorTree() override;                            // slot 36, 0x1413e0 (shared)
    cITSBehaviorTree *AsBehaviorTreeConst() override;                       // slot 37, 0x1413e0 (shared)

    // cTSPersistResourceImpl override (+4 slot 11; slots 3..10 inherited from cTSPersistResourceImpl)
    uint32_t GetRefCount() override;                                        // +4 slot 11, 0x149d00 (shared)

    uint32_t mRefCount;                    // +0x18
    int16_t mVersion;                      // +0x1c
    uint16_t mNodeCount;                   // +0x1e
    uint8_t mType;                         // +0x20
    uint8_t mArgCount;                     // +0x21
    uint8_t mLocalCount;                   // +0x22
    uint8_t mFlags;                        // +0x23
    uint8_t mCacheFlags;                   // +0x24
    uint32_t mTreeVersion;                 // +0x28
    RefPtrVector mNodes;                   // +0x2c
    // UNKNOWN: zeroed in ctor (0x46a020) and released in dtor (0x469740); no other method of cTSBehaviorTree reads or writes it
    cIGZUnknown *mUnidentified38;          // +0x38
    cITSBehaviorPrimitives *mPrimitives;   // +0x3c
    cRZString mName;                       // +0x40
};

static_assert(sizeof(cTSBehaviorTree) == 0x60, "cTSBehaviorTree layout");
static_assert(offsetof(cTSBehaviorTree, mRefCount) == 0x18, "cTSBehaviorTree layout");
static_assert(offsetof(cTSBehaviorTree, mVersion) == 0x1c, "cTSBehaviorTree layout");
static_assert(offsetof(cTSBehaviorTree, mTreeVersion) == 0x28, "cTSBehaviorTree layout");
static_assert(offsetof(cTSBehaviorTree, mNodes) == 0x2c, "cTSBehaviorTree layout");
static_assert(offsetof(cTSBehaviorTree, mPrimitives) == 0x3c, "cTSBehaviorTree layout");
static_assert(offsetof(cTSBehaviorTree, mName) == 0x40, "cTSBehaviorTree layout");

// Qualified non-virtual forwarders for the RVA hook table (src/hook/tables/cTSBehaviorTree.cpp).
struct cTSBehaviorTreeAdapters {
    using Self = cTSBehaviorTree;
    static uint32_t __fastcall GetGZCLSID(Self *self, void *);
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);
    static uint8_t __fastcall GetArgCount(Self *self, void *);
    static uint8_t __fastcall GetLocalCount(Self *self, void *);
    static void __fastcall SetLocalCount(Self *self, void *, uint32_t v);
    static void __fastcall SetFlags(Self *self, void *, uint32_t v);
    static uint16_t __fastcall GetNodeCount(Self *self, void *);
    static cITSBehaviorNode *__fastcall GetNode(Self *self, void *, uint32_t index);
    static bool __fastcall AddNode(Self *self, void *, uint32_t opcode, uint32_t trueTarget,
                                   uint32_t falseTarget, const XPrimParam *param);
    static void __fastcall ClearNodes(Self *self, void *);
    static bool __fastcall IsJumpTarget(Self *self, void *, int32_t index);
    static uint8_t __fastcall CheckNode(Self *self, void *, int16_t index);
    static void __fastcall ExportTo(Self *self, void *, cITSBehaviorTree *dest);
    static cIGZString *__fastcall SetName(Self *self, void *, const cIGZString *name);
    static void __fastcall AnalyseFlags(Self *self, void *, ifaces::cTSBehavior *provider);
    static void __fastcall VisitGraph(Self *self, void *, cITSBehaviorTreeVisitor *visitor);
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};
