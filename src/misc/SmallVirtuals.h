#pragma once
#include <cstddef>
#include <cstdint>
#include <unordered_map>

#include "game/owned.h"
#include "gz/cInputDeviceMap.h" // nGZEvent::cIEventHeader
#include "rz/RZFrameworkHelpers.h"
#include "rz/cRZSocketError.h" // for tests/vt_pairs.cpp
#include "sg/cCompositionTreeIterators.h"

// Small polymorphic classes (RVAs 1.18.0.187): real C++ classes with compiler-emitted vtables matching the original
// binary's slot order and calling conventions; the game's slot RVAs are hooked through *Adapters structs.

// --- speed-built (src/misc/SmallVirtuals.cpp) ---

namespace nGZEvent {
// The empty event (vtable 0xd9ca78, 7 slots): a vtable and nothing else.
class cNullEvent : public cIEventHeader {
public:
    static constexpr uint32_t kVTable = 0xd9ca78;
    static constexpr uint32_t kEventType = 0x7b256782;

    ~cNullEvent() override = default;                                       // slot 0, 0x154e80
    cIEventHeader *Assign(const cIEventHeader *) override { return this; }  // slot 1, shared 0x300a0 (ret 4)
    cIEventHeader *CopyFrom(const cIEventHeader *) override { return this; } // slot 2, shared 0x300a0 (ret 4)
    uint32_t GetEventType() const override;                                 // slot 3, 0x157710: the type id
    uint32_t GetSize() const override { return sizeof(cNullEvent); }        // slot 4, shared 0x155a00: 4
    uint32_t GetBodySize() const override { return 0; }                     // slot 5, shared 0x6c6b0: 0
    cIEventHeader *CloneInto(void *dest) const override;                    // slot 6, 0x1559b0 (ret 4): builds cNullEvent at dest
};
static_assert(sizeof(cNullEvent) == 4, "layout");

struct cNullEventAdapters {
    static uint32_t __fastcall GetEventType(const cNullEvent *self);
    static cIEventHeader *__fastcall CloneInto(const cNullEvent *self, void *, void *dest);
};
} // namespace nGZEvent

namespace nTSSG {
// The scene's objects (vtable 0xdb608c, one slot; a real class since lane 261209i): the walk visits the nodes that
// have the flag 0xf (their slot 48), and passes over the rest (their children are still walked). The lighting
// manager and the lot imposters build one on the stack for their scene walks. Ours has the base's destructor slot too
// (the game's table has only Classify; nothing deletes one through it).
class cTSSGObjectsFilter : public nGZSceneGraph::cIBranchNodesStrategy {
public:
    static constexpr uint32_t kHiddenFlag = 0xf;
    // Slot 0, 0x3ac280 (ret 4): 0 (kVisit) when the node has the flag, else 1 (kSkipNode). The original widens the
    // answer to all of eax (sete into a cleared register).
    uint32_t Classify(const nGZSceneGraph::cICompositionTreeNode *node) override;
};

// Visits a node only if it is an object imposter candidate (cIResourceNode, slot 25 with 0xe519c92c) whose tag (slot 26)
// is non-null; skips (1, kSkipNode) null nodes, non-candidates, and candidates with a null tag. Vtable 0xdbb3bc (1 slot;
// inherits cIBranchNodesStrategy's destructor slot in ours as cTSSGObjectsFilter does).
class cObjectImposterFilter : public nGZSceneGraph::cIBranchNodesStrategy {
public:
    static constexpr uint32_t kVTable = 0xdbb3bc;
    // Slot 0, 0x3f8950 (ret 4): 1 (kSkipNode) or 0 (kVisit) in eax.
    uint32_t Classify(const nGZSceneGraph::cICompositionTreeNode *node) override;
};
static_assert(sizeof(cObjectImposterFilter) == 4, "layout");

struct cObjectImposterFilterAdapters {
    static uint32_t __fastcall Classify(cObjectImposterFilter *self, void *, const nGZSceneGraph::cICompositionTreeNode *node);
};
} // namespace nTSSG

// The image's vtables of the two filters (0xe7cf54, 0xe7cf60: the owned statics ts2_own_vt_e7cf54/60 in SmallVirtuals.cpp,
// aliased in an image-free build). Only filters the game built, or that are still built by hand with the image's table
// (the iterator callers that keep their own inline filter), carry them; ours carry the compiler's.
TS2_OWNED_STATIC(const OwnedVTable, e7cf54);
TS2_OWNED_STATIC(const OwnedVTable, e7cf60);

namespace nRZSceneGraph {
// Branch node filters: by interface id (slot 25 of the node), and by a mask bit (slot 48) then interface id. Real
// classes: the compiler's vtable and destructor, the game's inline constructors (0xaea7a0, 0xaea7c0) hooked to build
// ours in place (src/sg/SGUtilitiesSkin.cpp).
class cBranchNodesIIDFilter : public nGZSceneGraph::cIBranchNodesStrategy {
public:
    static constexpr uint32_t kVTable = 0xe7cf54; // the game's table (slot 0 0xaeacb0, slot 1 the deleting destructor 0xaea800)
    explicit cBranchNodesIIDFilter(uint32_t iid) : mIID(iid) {}
    // Slot 0, 0xaeacb0 (ret 4): 1 (kSkipNode) for a node lacking the interface, else 0.
    uint32_t Classify(const nGZSceneGraph::cICompositionTreeNode *node) override;
    uint32_t mIID; // +4
};
static_assert(sizeof(cBranchNodesIIDFilter) == 8, "layout: the size 0xaea800 frees");

class cBranchNodesMaskBitAndIIDFilter : public nGZSceneGraph::cIBranchNodesStrategy {
public:
    static constexpr uint32_t kVTable = 0xe7cf60;
    cBranchNodesMaskBitAndIIDFilter(uint32_t maskBit, uint32_t iid) : mMaskBit(maskBit), mIID(iid) {}
    // Slot 0, 0xaeacd0 (ret 4): 2 (kSkipBranch) when the node's slot 48 answers true for the mask bit, else as above.
    uint32_t Classify(const nGZSceneGraph::cICompositionTreeNode *node) override;
    uint32_t mMaskBit; // +4
    uint32_t mIID;     // +8
};
static_assert(sizeof(cBranchNodesMaskBitAndIIDFilter) == 0xc, "layout: the size 0xaea820 frees");

// The game's table slots for the two (0xe7cf54 / 0xe7cf60 and what ts2_own_vt_* hold), as __fastcall adapters over the
// classes' bodies and destructors; the game destroys its own filters through the destructor members 0xaea7e0 / 0xaea7f0
// and the deleting slots 0xaea800 / 0xaea820.
struct cBranchNodesIIDFilterAdapters {
    static uint32_t __fastcall Classify(cBranchNodesIIDFilter *self, void *, const nGZSceneGraph::cICompositionTreeNode *node);
    static void __fastcall Destruct(cBranchNodesIIDFilter *self);
    static cBranchNodesIIDFilter *__fastcall DeletingDestructor(cBranchNodesIIDFilter *self, void *, uint32_t flags);
};
struct cBranchNodesMaskBitAndIIDFilterAdapters {
    static uint32_t __fastcall Classify(cBranchNodesMaskBitAndIIDFilter *self, void *,
                                        const nGZSceneGraph::cICompositionTreeNode *node);
    static void __fastcall Destruct(cBranchNodesMaskBitAndIIDFilter *self);
    static cBranchNodesMaskBitAndIIDFilter *__fastcall DeletingDestructor(cBranchNodesMaskBitAndIIDFilter *self, void *,
                                                                        uint32_t flags);
};
} // namespace nRZSceneGraph

// --- size-built (src/misc/SmallVirtuals.size.cpp) ---

// Window filter interface (RTTI base of cTSAnchorFilter, 1 slot; cTSWinProcUITool's search derives from the window's own
// view of it, cIGZWin::WindowFilter).
class cIGZWinFilter {
public:
    virtual bool IsIncluded(void *object) = 0; // slot 0 (ret 4)
};

// An anonymous-namespace filter of the UI (vtable 0xdf63bc, 1 slot): objects of type mType (slot 78) whose slot 87 answers true.
class cTSAnchorFilter : public cIGZWinFilter {
public:
    static constexpr uint32_t kVTable = 0xdf63bc;
    explicit cTSAnchorFilter(int32_t type = 0) : mType(type) {}
    bool IsIncluded(void *object) override; // slot 0, 0x74367d (ret 4)
    int32_t mType = 0; // +4
};
static_assert(sizeof(cTSAnchorFilter) == 8 && offsetof(cTSAnchorFilter, mType) == 4, "layout");

struct cTSAnchorFilterAdapters {
    static bool __fastcall IsIncluded(cTSAnchorFilter *self, void *, void *object);
};

// cRZLock (0x142248, the deleting destructor) is rz/cRZLock.h's.

// Game tip filter interface (RTTI base of cGameTipFilter, 1 slot).
class cITSGameTipFilter {
public:
    virtual bool IsIncluded(void *tip) = 0; // slot 0 (ret 4)
};

// The game tips filter (an anonymous-namespace class, vtable 0xde5d34, 1 slot): accepts a tip whose category bit (its
// slot 4) is set in the mask.
class cGameTipFilter : public cITSGameTipFilter {
public:
    static constexpr uint32_t kVTable = 0xde5d34;
    explicit cGameTipFilter(uint32_t categoryMask = 0) : mCategoryMask(categoryMask) {}
    bool IsIncluded(void *tip) override; // slot 0, 0x6549fa (ret 4): false for a null tip
    uint32_t mCategoryMask = 0;          // +4
};
static_assert(sizeof(cGameTipFilter) == 8 && offsetof(cGameTipFilter, mCategoryMask) == 4, "layout");

struct cGameTipFilterAdapters {
    static bool __fastcall IsIncluded(cGameTipFilter *self, void *, void *tip);
};

// The Sim portrait control of the UI (vtable 0xdfca00, 4 slots).
class cTSUISimCtrl {
public:
    static constexpr uint32_t kVTable = 0xdfca00;
    virtual ~cTSUISimCtrl(); // slot 0, 0x77f908; destructor 0x77f779
    // Slot 1, 0x7d4f42 (ret 8, folded shared_vf across unrelated UI classes so unhooked): holds the Sim (AddRef new,
    // Release old) and, when `refresh` is set, calls its own slot 3 (Refresh).
    virtual void SetSim(void *sim, bool refresh);
    virtual void SetSimAlias(void *sim, bool refresh) { cTSUISimCtrl::SetSim(sim, refresh); } // slot 2, folded 0x7d4f42 (ret 8)
    virtual void Refresh() {}                                                                 // slot 3, folded 0x140fe0 (ret 0)

    RZUnknownSlot mSim; // +4
};
static_assert(sizeof(cTSUISimCtrl) == 8 && offsetof(cTSUISimCtrl, mSim) == 4, "layout: the size 0x77f908 frees");

struct cTSUISimCtrlAdapters {
    static cTSUISimCtrl *__fastcall DeletingDestructor(cTSUISimCtrl *self, void *, uint32_t flags);
};
