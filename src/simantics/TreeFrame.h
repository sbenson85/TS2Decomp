#pragma once
#include "game/owned.h"
#include <cstddef>
#include <cstdint>
#include <vector>

namespace rz {
template <uint32_t BlockSize> class cRZFastFixedAllocator2;
} // namespace rz

TS2_OWNED_STATIC(rz::cRZFastFixedAllocator2<0x3c>, 1016994); // cRZFastAllocator<cTSTreeStackElem> pool

// cTSTreeStackElem (1.18.0.187): one frame of the SimAntics call stack, the object the interpreter (cTSTreeSim,
// TreeSim.h) runs a BHAV tree on. Implements cITSTreeStackElem (iid 0x7a53b3dd; vtable 0xdd771c, 43 slots). Blocks
// are 0x3c bytes from the pool cRZFastAllocator<cTSTreeStackElem> (global allocator 0x1016994; the stack's NewFrame
// takes the block and initialises it, the deleting destructor gives it back).
//
//   +0x00 vtable
//   +0x04 reference count (the stack holds one reference per pushed frame)
//   +0x08 u16 tree id (BHAV id of the tree this frame runs; 0xffff for none, e.g. the bottom frame CallTree pushes).
//         Bit 15 is the pause bit (slots 22/23); the id proper is the low 15 bits.
//   +0x0a u16 stack object id (the id of the object the tree runs on; inherited by pushed frames)
//   +0x0c u16 node index (the node the frame is on; 0xfffd and 0xfffe mean "return true / false", 0xfffc is the
//         "no target" marker whose use throws 0x44c)
//   +0x0e   alignment
//   +0x10 u32 resume state (0 when the frame has no pending callee; slot 19)
//   +0x14 u8 local count   +0x15 u8 argument count (lengths of the vectors at +0x30 and +0x24)
//   +0x16 u8 read-only data switch (never written by the creator; PushTree copies the caller's)
//   +0x18 u16 run object id   +0x1a u16 "running on" object id   +0x1c u16 call mode: copied from the calling frame
//         into every pushed frame (PushTree arguments 5..7)
//   +0x1e u8 byte1e
//   +0x20 owner: the scope object that resolves tree ids for the frame (TreeOwner, slot 23 GetTree)
//   +0x24 vector<u16> arguments    +0x30 vector<u16> locals    (zero-filled by SetArgCount / SetLocalCount)
//
// Slots below are declared on cITSTreeStackElem and implemented on cTSTreeStackElem; the vtable slot and RVA are in
// the comments. All 43 slots (including shared-body getters/setters) are emitted in our compiler vtable and exercised
// through it in tests/simantics_treeframe.cpp; only the non-shared RVAs are hooked in SimAnticsTreeSim.cpp.
// The saved-game format version a stream says it carries (the frame and stack Read functions branch on it).
uint32_t TreeStreamVersion(void *stream);

class cTSTreeStackElem;

// Named interface for cTSTreeStackElem (iid 0x7a53b3dd; 43-slot vtable matching 0xdd771c).
class cITSTreeStackElem {
public:
    virtual bool QueryInterface(uint32_t iid, void **out) = 0;              // slot 0, 0x577b50
    virtual uint32_t AddRef() = 0;                                          // slot 1, 0x148fb0
    virtual uint32_t Release() = 0;                                         // slot 2, 0x4dc540
    virtual uint16_t GetWord18() = 0;                                       // slot 3, 0x4e51e0
    virtual void SetWord18(uint32_t value) = 0;                             // slot 4, 0x4e80a0
    virtual uint16_t GetWord1a() = 0;                                       // slot 5, 0x44c6c0
    virtual void SetWord1a(uint32_t value) = 0;                             // slot 6, 0x44d000
    virtual uint16_t GetWord1c() = 0;                                       // slot 7, 0x46bf40
    virtual void SetWord1c(uint32_t value) = 0;                             // slot 8, 0x46e2f0
    virtual int32_t GetTreeId() = 0;                                        // slot 9, 0x577400: -1 for 0xffff, else low 15 bits
    virtual void SetTreeId(uint32_t id) = 0;                                // slot 10, 0x578420
    virtual uint16_t *GetStackObjectIdAddress() = 0;                        // slot 11, 0x46bff0
    virtual uint16_t GetStackObjectId() = 0;                                // slot 12, 0x4328e0
    virtual void SetStackObjectId(uint32_t id) = 0;                         // slot 13, 0x4350e0
    virtual uint16_t GetNodeIndex() = 0;                                    // slot 14, 0x433660
    virtual void SetNodeIndex(uint32_t index) = 0;                          // slot 15, 0x435620
    virtual uint8_t GetFlag16() = 0;                                        // slot 16, 0x577030
    virtual void SetFlag16(uint32_t value) = 0;                             // slot 17, 0x578290
    virtual int32_t GetResumeState() = 0;                                   // slot 18, 0x149cf0
    virtual void SetResumeState(int32_t state) = 0;                         // slot 19, 0x1eeb80
    virtual void *GetOwner() = 0;                                           // slot 20, 0x15e550
    virtual void SetOwner(void *owner) = 0;                                 // slot 21, 0x458280
    virtual bool IsPaused() = 0;                                            // slot 22, 0x576e50
    virtual void SetPaused(uint8_t paused) = 0;                             // slot 23, 0x578260
    virtual uint8_t GetByte1e() = 0;                                        // slot 24, 0x5772a0
    virtual void SetByte1e(uint32_t value) = 0;                             // slot 25, 0x5782a0
    virtual uint8_t GetArgCount() = 0;                                      // slot 26, 0x149cd0
    virtual uint8_t GetLocalCount() = 0;                                    // slot 27, 0x16db30
    virtual void SetArgCount(uint8_t count) = 0;                            // slot 28, 0x578350
    virtual void SetLocalCount(uint8_t count) = 0;                          // slot 29, 0x5782e0
    virtual uint32_t GetArg(int32_t index) = 0;                             // slot 30, 0x5773c0
    virtual uint32_t GetLocal(int32_t index) = 0;                           // slot 31, 0x5772c0
    virtual void SetArg(int32_t index, uint32_t value) = 0;                 // slot 32, 0x5783c0
    virtual void SetArgs(int32_t count, const uint16_t *values) = 0;        // slot 33, 0x5783e0
    virtual void SetLocal(uint32_t index, uint32_t value) = 0;              // slot 34, 0x5782b0; eax-ignored: original leaves scratch eax, callers ignore return
    virtual uint16_t *GetArgAddress(uint32_t index) = 0;                    // slot 35, 0x5779f0
    virtual uint16_t *GetLocalAddress(uint32_t index) = 0;                  // slot 36, 0x5779c0
    virtual void GetTreeName(void *name) = 0;                               // slot 37, 0x577420: owner->GetTreeName(id, name), or "No behavior"
    virtual bool Write(void *stream, void *ownerWriter) = 0;                // slot 38, 0x578520
    virtual bool Read(void *stream, void *ownerReader, uint32_t defaultWord) = 0; // slot 39, 0x577cf0
    virtual cTSTreeStackElem *Self40() = 0;                                 // slot 40, 0x1413e0 (returns this, same folded body as slot 41)
    virtual cTSTreeStackElem *Self() = 0;                                   // slot 41, 0x1413e0 (returns this)
    virtual cTSTreeStackElem *Destroy(uint32_t flags) = 0;                  // slot 42, 0x575d70 (deleting destructor)
};

// Our vtable's address as a link-time constant (TreeFrame.cpp, /alternatename).
extern "C" const OwnedVTable ts2_cTSTreeStackElem_vftable;

class cTSTreeStackElem : public cITSTreeStackElem {
public:
    static constexpr uint32_t kVTable = 0xdd771c;
    static constexpr uint32_t kIidUnknown = 1;
    static constexpr uint32_t kIidFrame = 0x7a53b3dd;

    static const void *OwnVTable() { return &ts2_cTSTreeStackElem_vftable; }

    // Takes a block from the pool and initialises it the way the stack's NewFrame does (reference count 0).
    // The user-provided ctor leaves scalar fields untouched so +0xe, +0xf, +0x16, +0x17, +0x1f keep pool contents.
    static cTSTreeStackElem *NewBlock();

    cTSTreeStackElem();
    ~cTSTreeStackElem() = default;

    // 43-slot vtable matching 0xdd771c (compiler-emitted; no raw mVTable field).
    bool QueryInterface(uint32_t iid, void **out) override;              // slot 0, 0x577b50
    uint32_t AddRef() override;                                          // slot 1
    uint32_t Release() override;                                         // slot 2
    uint16_t GetWord18() override;                                       // slot 3
    void SetWord18(uint32_t value) override;                             // slot 4
    uint16_t GetWord1a() override;                                       // slot 5
    void SetWord1a(uint32_t value) override;                             // slot 6
    uint16_t GetWord1c() override;                                       // slot 7
    void SetWord1c(uint32_t value) override;                             // slot 8
    int32_t GetTreeId() override;                                        // slot 9, 0x577400
    void SetTreeId(uint32_t id) override;                                // slot 10, 0x578420
    uint16_t *GetStackObjectIdAddress() override;                        // slot 11
    uint16_t GetStackObjectId() override;                                // slot 12
    void SetStackObjectId(uint32_t id) override;                         // slot 13
    uint16_t GetNodeIndex() override;                                    // slot 14
    void SetNodeIndex(uint32_t index) override;                          // slot 15
    uint8_t GetFlag16() override;                                        // slot 16
    void SetFlag16(uint32_t value) override;                             // slot 17, 0x578290
    int32_t GetResumeState() override;                                   // slot 18
    void SetResumeState(int32_t state) override;                         // slot 19
    void *GetOwner() override;                                           // slot 20
    void SetOwner(void *owner) override;                                 // slot 21
    bool IsPaused() override;                                            // slot 22, 0x576e50
    void SetPaused(uint8_t paused) override;                             // slot 23, 0x578260
    uint8_t GetByte1e() override;                                        // slot 24
    void SetByte1e(uint32_t value) override;                             // slot 25, 0x5782a0
    uint8_t GetArgCount() override;                                      // slot 26
    uint8_t GetLocalCount() override;                                    // slot 27
    void SetArgCount(uint8_t count) override;                            // slot 28, 0x578350
    void SetLocalCount(uint8_t count) override;                          // slot 29, 0x5782e0
    uint32_t GetArg(int32_t index) override;                             // slot 30, 0x5773c0
    uint32_t GetLocal(int32_t index) override;                           // slot 31, 0x5772c0
    void SetArg(int32_t index, uint32_t value) override;                 // slot 32, 0x5783c0
    void SetArgs(int32_t count, const uint16_t *values) override;        // slot 33, 0x5783e0
    void SetLocal(uint32_t index, uint32_t value) override;              // slot 34, 0x5782b0; eax-ignored: original leaves scratch eax, callers ignore return
    uint16_t *GetArgAddress(uint32_t index) override;                    // slot 35, 0x5779f0
    uint16_t *GetLocalAddress(uint32_t index) override;                  // slot 36, 0x5779c0
    void GetTreeName(void *name) override;                               // slot 37, 0x577420
    bool Write(void *stream, void *ownerWriter) override;                // slot 38, 0x578520
    bool Read(void *stream, void *ownerReader, uint32_t defaultWord) override; // slot 39, 0x577cf0
    cTSTreeStackElem *Self40() override;                                 // slot 40, 0x1413e0
    cTSTreeStackElem *Self() override;                                   // slot 41, 0x1413e0
    cTSTreeStackElem *Destroy(uint32_t flags) override;                  // slot 42, 0x575d70

    // +0x00 vtable (compiler-emitted)
    uint32_t mRefCount;           // +0x04
    uint16_t mTreeWord;           // +0x08 tree id | pause bit
    uint16_t mStackObjectId;      // +0x0a
    uint16_t mNodeIndex;          // +0x0c
    uint8_t mPaddingAfterNode[2]; // +0x0e (alignment; NewBlock leaves the pool's contents)
    uint32_t mResumeState;        // +0x10
    uint8_t mLocalCount;          // +0x14
    uint8_t mArgCount;            // +0x15
    // Set: an Expression (0x5890c0) may change only temporaries, parameters and locals; the reader (0x531700) hands it
    // every other left operand without a destination. The tree calls in src/ pass 0 except cTSObject's event trees,
    // which pass on their caller's flag; pushed frames inherit it.
    uint8_t mReadOnlyData;        // +0x16 (slots 16 and 17, GetFlag16 / SetFlag16)
    uint8_t mPaddingAfterReadOnly; // +0x17 (alignment)
    // The object the tree runs on (Lua's GetRunningObjectId; PushTree's runObjectId), and the one it is about
    // (GetRunningOnObjectId; PushTree's stackObjectId as the run was started). Pushed frames inherit both.
    uint16_t mRunObjectId;        // +0x18 (slots 3 and 4, GetWord18 / SetWord18)
    uint16_t mRunningOnObjectId;  // +0x1a (slots 5 and 6, GetWord1a / SetWord1a)
    // Who started the run: 1 an object's event trees, 2 an interaction's check tree, 3 StartTree and the inventory's
    // trees, 4 the trees the module and the find primitive call directly. Only passed on to pushed frames: nothing in
    // src/ decides by it.
    uint16_t mCallMode;           // +0x1c (slots 7 and 8, GetWord1c / SetWord1c)
    // UNKNOWN: zeroed by NewBlock; only its own accessors touch it (slots 24 and 25), and nothing in src/ calls them. It
    // is not saved.
    uint8_t mUnidentified1e;      // +0x1e
    uint8_t mPaddingAfter1e;      // +0x1f (alignment)
    void *mOwner;                 // +0x20
    std::vector<uint16_t> mArgs;   // +0x24
    std::vector<uint16_t> mLocals; // +0x30
};

static_assert(sizeof(cTSTreeStackElem) == 0x3c, "cTSTreeStackElem layout");
static_assert(offsetof(cTSTreeStackElem, mTreeWord) == 8, "cTSTreeStackElem layout");
static_assert(offsetof(cTSTreeStackElem, mNodeIndex) == 0xc, "cTSTreeStackElem layout");
static_assert(offsetof(cTSTreeStackElem, mResumeState) == 0x10, "cTSTreeStackElem layout");
static_assert(offsetof(cTSTreeStackElem, mLocalCount) == 0x14, "cTSTreeStackElem layout");
static_assert(offsetof(cTSTreeStackElem, mRunObjectId) == 0x18, "cTSTreeStackElem layout");
static_assert(offsetof(cTSTreeStackElem, mOwner) == 0x20, "cTSTreeStackElem layout");
static_assert(offsetof(cTSTreeStackElem, mArgs) == 0x24, "cTSTreeStackElem layout");
static_assert(offsetof(cTSTreeStackElem, mLocals) == 0x30, "cTSTreeStackElem layout");

// Hook-table adapters (src/hook/tables/SimAnticsTreeSim.cpp): direct non-virtual calls to cTSTreeStackElem's overrides,
// avoiding MSVC vcall thunks on virtual member pointers.
struct cTSTreeStackElemAdapters {
    using Self = cTSTreeStackElem;
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);
    static int32_t __fastcall GetTreeId(Self *self, void *);
    static void __fastcall SetTreeId(Self *self, void *, uint32_t id);
    static void __fastcall SetFlag16(Self *self, void *, uint32_t value);
    static bool __fastcall IsPaused(Self *self, void *);
    static void __fastcall SetPaused(Self *self, void *, uint8_t paused);
    static void __fastcall SetByte1e(Self *self, void *, uint32_t value);
    static void __fastcall SetArgCount(Self *self, void *, uint8_t count);
    static void __fastcall SetLocalCount(Self *self, void *, uint8_t count);
    static uint32_t __fastcall GetArg(Self *self, void *, int32_t index);
    static uint32_t __fastcall GetLocal(Self *self, void *, int32_t index);
    static void __fastcall SetArg(Self *self, void *, int32_t index, uint32_t value);
    static void __fastcall SetArgs(Self *self, void *, int32_t count, const uint16_t *values);
    static void __fastcall SetLocal(Self *self, void *, uint32_t index, uint32_t value); // eax-ignored: original leaves scratch eax, callers ignore return
    static uint16_t *__fastcall GetArgAddress(Self *self, void *, uint32_t index);
    static uint16_t *__fastcall GetLocalAddress(Self *self, void *, uint32_t index);
    static void __fastcall GetTreeName(Self *self, void *, void *name);
    static bool __fastcall Write(Self *self, void *, void *stream, void *ownerWriter);
    static bool __fastcall Read(Self *self, void *, void *stream, void *ownerReader, uint32_t defaultWord);
    static cTSTreeStackElem *__fastcall Destroy(Self *self, void *, uint32_t flags);
};
