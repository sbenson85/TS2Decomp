#pragma once
#include "game/owned.h"
#include "gz/cIGZUnknown.h"
#include "rz/RZFastFixedAllocators.h"
#include "simantics/SimAnticsParams.h"

#include <cstddef>
#include <cstdint>

namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces

// The pool's global allocator object (0x1012908: cRZFastAllocator<cTSBehaviorNode>, 0x10-byte blocks).
TS2_OWNED_STATIC(rz::cRZFastAllocator<rz::pooled::cTSBehaviorNode>, 1012908);

inline rz::cRZFastAllocator<rz::pooled::cTSBehaviorNode> &BehaviorNodePool()
{
    return ts2_rva_1012908;
}

// cITSBehaviorNode (interface id 0x1b2497eb): the 26-slot interface of cTSBehaviorNode (vtable 0xdc8fb4).
// Slot 25 is the virtual deleting destructor (0x469680).
class cITSBehaviorNode : public cIGZUnknown {
public:
    virtual uint16_t GetOpcode() = 0;                                         // slot 3,  0x46c100
    virtual uint16_t *GetOpcodeWord() = 0;                                    // slot 4,  0x46c110 (4 B)
    virtual void SetOpcode(uint32_t opcode) = 0;                              // slot 5,  0x46e300
    virtual uint16_t GetTrueTarget() = 0;                                     // slot 6,  0x432e30 (shared)
    virtual uint16_t *GetTrueTargetPtr() = 0;                                 // slot 7,  0x142840 (shared, 4 B)
    virtual uint16_t GetFalseTarget() = 0;                                    // slot 8,  0x4328e0 (shared)
    virtual uint16_t *GetFalseTargetPtr() = 0;                                // slot 9,  0x46bff0 (shared, 4 B)
    virtual void SetTrueTarget(uint32_t v) = 0;                               // slot 10, 0x4351b0 (shared)
    virtual void SetFalseTarget(uint32_t v) = 0;                              // slot 11, 0x4350e0 (shared)
    virtual uint32_t GetOperandCount() = 0;                                   // slot 12, 0x1559c0 (shared: 8)
    virtual uint16_t GetOperand(int32_t index) = 0;                           // slot 13, 0x46bc80
    virtual void SetOperand(int32_t index, uint32_t v) = 0;                   // slot 14, 0x46e180
    virtual XPrimParam *CopyParamTo(XPrimParam *dest) = 0;                    // slot 15, 0x46c330
    virtual XPrimParam *GetParam() = 0;                                       // slot 16, 0x145770 (shared, 4 B)
    virtual void CopyParamFrom(const XPrimParam *src) = 0;                    // slot 17, 0x46e3c0
    virtual bool GetFlag() = 0;                                               // slot 18, 0x46a270
    virtual void SetFlag(bool value) = 0;                                     // slot 19, 0x46de60
    virtual bool Write(ifaces::cIGZOStream *stream) = 0;                      // slot 20, 0x46ef30
    virtual bool Read(ifaces::cIGZIStream *stream, int32_t version) = 0;      // slot 21, 0x46d2b0
    virtual cITSBehaviorNode *AsBehaviorNode() = 0;                           // slot 22, 0x1413e0 (shared: this)
    virtual cITSBehaviorNode *AsBehaviorNodeConst() = 0;                      // slot 23, 0x1413e0 (shared: this)
    virtual uint32_t GetClassId() = 0;                                        // slot 24, 0x46a110 (0xeb54985f)
    virtual ~cITSBehaviorNode() = default;                                    // slot 25, 0x469680
};

// cTSBehaviorNode (1.18.0.187): one node of a SimAntics (BHAV) tree. Standalone shape: real C++ class
// deriving from cITSBehaviorNode (compiler-emitted vtable, 26 slots, original 0xdc8fb4). Blocks are 16 bytes
// from cRZFastAllocator<cTSBehaviorNode> (owned static 0x1012908). Created by cTSBehaviorNode::Create
// (0x469fe0, COM class 0xeb54985f) and inline in cTSBehaviorTree::AddNode / Read.
//
//   +0x00 vtable
//   +0x04 u16 reference count (starts at 0 from ctor; AddNode/Read increment to 1)
//   +0x06 u16 opcode word: the low 15 bits are the primitive opcode, bit 15 is a flag (slots 18/19)
//   +0x08 u16 true target (jump index; the reader maps the old byte values 0xfd..0xff to 0xfffc..0xfffe)
//   +0x0a u16 false target
//   +0x0c operand object (an XPrimParam subclass built by XPrimParam::BuildForOpcode), owned
class cTSBehaviorNode : public cITSBehaviorNode {
public:
    static constexpr uint32_t kOriginalVTable = 0xdc8fb4;
    static constexpr uint32_t kClassId = 0xeb54985f;
    static constexpr uint32_t kIidUnknown = 1;
    static constexpr uint32_t kIidBehaviorNode = 0x1b2497eb; // cITSBehaviorNode

    cTSBehaviorNode();
    ~cTSBehaviorNode() override;
    cTSBehaviorNode(const cTSBehaviorNode &) = delete;
    cTSBehaviorNode &operator=(const cTSBehaviorNode &) = delete;

    static cTSBehaviorNode *Create(); // 0x469fe0 (__cdecl): pool new + construct
    static void *operator new(size_t size);
    static void operator delete(void *block);
    static void *operator new(size_t, void *where) noexcept { return where; }
    static void operator delete(void *, void *) noexcept {}

    bool QueryInterface(uint32_t iid, void **out) override;              // slot 0,  0x46d0b0
    uint32_t AddRef() override;                                          // slot 1,  0x469a20 (shared)
    uint32_t Release() override;                                         // slot 2,  0x46dbc0
    uint16_t GetOpcode() override;                                       // slot 3,  0x46c100
    uint16_t *GetOpcodeWord() override;                                  // slot 4,  0x46c110 (4 B; unhooked)
    void SetOpcode(uint32_t opcode) override;                            // slot 5,  0x46e300
    uint16_t GetTrueTarget() override;                                   // slot 6,  0x432e30 (shared; unhooked)
    uint16_t *GetTrueTargetPtr() override;                               // slot 7,  0x142840 (shared; unhooked)
    uint16_t GetFalseTarget() override;                                  // slot 8,  0x4328e0 (shared; unhooked)
    uint16_t *GetFalseTargetPtr() override;                              // slot 9,  0x46bff0 (shared; unhooked)
    void SetTrueTarget(uint32_t v) override;                             // slot 10, 0x4351b0 (shared; unhooked)
    void SetFalseTarget(uint32_t v) override;                            // slot 11, 0x4350e0 (shared; unhooked)
    uint32_t GetOperandCount() override;                                 // slot 12, 0x1559c0 (shared; unhooked)
    uint16_t GetOperand(int32_t index) override;                         // slot 13, 0x46bc80
    void SetOperand(int32_t index, uint32_t v) override;                 // slot 14, 0x46e180
    XPrimParam *CopyParamTo(XPrimParam *dest) override;                  // slot 15, 0x46c330
    XPrimParam *GetParam() override;                                     // slot 16, 0x145770 (shared; unhooked)
    void CopyParamFrom(const XPrimParam *src) override;                  // slot 17, 0x46e3c0
    bool GetFlag() override;                                             // slot 18, 0x46a270
    void SetFlag(bool value) override;                                   // slot 19, 0x46de60
    bool Write(ifaces::cIGZOStream *stream) override;                    // slot 20, 0x46ef30
    bool Read(ifaces::cIGZIStream *stream, int32_t version) override;    // slot 21, 0x46d2b0
    cITSBehaviorNode *AsBehaviorNode() override;                         // slot 22, 0x1413e0 (shared; unhooked)
    cITSBehaviorNode *AsBehaviorNodeConst() override;                    // slot 23, 0x1413e0 (shared; unhooked)
    uint32_t GetClassId() override;                                      // slot 24, 0x46a110

    uint16_t mRefCount;   // +0x04
    uint16_t mOpcode;     // +0x06
    uint16_t mTrue;       // +0x08
    uint16_t mFalse;      // +0x0a
    XPrimParam *mParam;   // +0x0c
};

static_assert(sizeof(cTSBehaviorNode) == 0x10, "cTSBehaviorNode layout");
static_assert(offsetof(cTSBehaviorNode, mRefCount) == 4, "cTSBehaviorNode layout");
static_assert(offsetof(cTSBehaviorNode, mOpcode) == 6, "cTSBehaviorNode layout");
static_assert(offsetof(cTSBehaviorNode, mTrue) == 8, "cTSBehaviorNode layout");
static_assert(offsetof(cTSBehaviorNode, mFalse) == 0xa, "cTSBehaviorNode layout");
static_assert(offsetof(cTSBehaviorNode, mParam) == 0xc, "cTSBehaviorNode layout");

// Qualified non-virtual forwarders for the RVA hook table (src/hook/tables/SimAnticsParams.cpp).
struct cTSBehaviorNodeAdapters {
    using Self = cTSBehaviorNode;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);
    static uint32_t __fastcall Release(Self *self, void *);
    static uint16_t __fastcall GetOpcode(Self *self, void *);
    static void __fastcall SetOpcode(Self *self, void *, uint32_t opcode);
    static uint16_t __fastcall GetOperand(Self *self, void *, int32_t index);
    static void __fastcall SetOperand(Self *self, void *, int32_t index, uint32_t v);
    static XPrimParam *__fastcall CopyParamTo(Self *self, void *, XPrimParam *dest);
    static void __fastcall CopyParamFrom(Self *self, void *, const XPrimParam *src);
    static bool __fastcall GetFlag(Self *self, void *);
    static void __fastcall SetFlag(Self *self, void *, uint32_t value);
    static bool __fastcall Write(Self *self, void *, ifaces::cIGZOStream *stream);
    static bool __fastcall Read(Self *self, void *, ifaces::cIGZIStream *stream, int32_t version);
    static uint32_t __fastcall GetClassId(Self *self, void *);
    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);
};
