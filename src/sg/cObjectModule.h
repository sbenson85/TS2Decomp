#pragma once
// nTSSG::cObjectModule (lane 261123t): the scene graph's object module, the director's 0x3a5896f3 component that keeps a
// scene node (a portal node, nTSSG::cIPortalNode) for each placed object. The object system hands it each object as it
// is added (AddTSObject: a node of the object's kind made through the director framework, tagged "<name>_objt" and
// tied to the object) and removed (RemoveTSObject: the node detached and queued). Flush lets the queued nodes go. It
// listens to the world's and the game's messages: a floor or water change refreshes the objects of the tiles around it,
// a lot load or a mode change refreshes the nodes' state through the state service, and a reset reruns every node's
// slot 111. RVAs are 1.18.0.187 (0x288ca0-0x28a700).
//
// Standalone shape (docs/standalone-shape.md): our class with the game's layout. The COM creator 0x289680 is hooked and
// builds ours (and the constructor 0x288ca0, which only the creator calls), so the destructor and every slot are in
// effect through it.
//
// Layout (0x44 bytes, the compiler's, checked below):
//   +0x00 primary vtable (the image's 0xdb1ed0; the aggregate face's 0xdb1eec, the cIObjectModule face's 0xdb1f2c): QueryInterface, AddRef, Release, DoMessage, the deleting destructor,
//         Flush
//   +0x04 vbptr (the image's 0xdb1f54): word 1 the aggregate face at +0x34, word 2 the cIObjectModule face at +0x3c
//   +0x08 reference count
//   +0x0c the object nodes (each counted through its virtual base)
//   +0x18 the nodes waiting for Flush (counted the same way)
//   +0x24 the message ids it registers for (std::set<uint32_t>)
//   +0x2c dirty: set by Refresh, cleared by the reset (0x8b) and RebuildFromDirector
//   +0x30 vtordisp, +0x34 the aggregate face (cIEdithObjectModuleAggregate, 15 slots); +0x38 vtordisp, +0x3c the
//   cIObjectModule face (10 slots), +0x40 its vbptr
#include "gz/cIGZMessageTarget2.h"
#include "rz/GameAllocator.h" // GZServiceAllocator
#include "gz/cIGZUnknown.h"

#include <cstddef>
#include <cstdint>
#include <set>
#include "rz/MessageIdSet.h"
#include <vector>

class cITSObject;
class cITSObjectFileRef;
class cITSObjectSelector;

namespace nTSSG {

class cIPortalNode;
class cObjectModule;

// The object editor's ("Edith") side of the module: the object system adds and removes objects through it. iid
// 0xba477a89 (also answered for 1, the unknown). Slots 3 and 6-12 are the image's shared constant bodies (what calls them
// is not known yet; their names are descriptive).
class cIEdithObjectModuleAggregate : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xba477a89;
    // 3: false (the shared `xor al,al; ret 0x10`).
    // UNKNOWN: slot 3 of vtable 0xdb1eec is the shared body 0x28971f (false); its xrefs are vtable slots only.
    virtual bool UnidentifiedEdithSlot3(uint32_t iid, void **out, cITSObjectSelector *selector, cIGZUnknown *leadPart) = 0;
    // 4: a node for a new object (an nTSSG::cTSObject's face; its slots 7, 8, 61, 98 and 234 are called).
    virtual void AddTSObject(void *object) = 0;
    // 5: Flush (the argument is not read).
    virtual void FlushPending(cITSObject *unused) = 0;
    // 6: nothing (the shared `ret 4`).
    // UNKNOWN: slot 6 of vtable 0xdb1eec is the shared body 0x258684 (nothing); its xrefs are vtable slots only.
    virtual void UnidentifiedEdithSlot6(cITSObject *object) = 0;
    // 7: the object's node detached and queued for Flush.
    virtual void RemoveTSObject(void *object) = 0;
    // 8: false (the shared `xor al,al; ret`).
    // UNKNOWN: slot 8 of vtable 0xdb1eec is the shared body 0x25d659 (false); its xrefs are vtable slots only.
    virtual bool UnidentifiedEdithSlot8() = 0;
    // 9-12: true (the shared `mov al,1; ret 4`).
    // UNKNOWN: slot 9 of vtable 0xdb1eec is the shared body 0x2899ac (true); its xrefs are vtable slots only.
    virtual bool UnidentifiedEdithSlot9(cITSObjectFileRef *fileRef) = 0;
    // UNKNOWN: slot 10 of vtable 0xdb1eec is the shared body 0x2899ac (true); its xrefs are vtable slots only.
    virtual bool UnidentifiedEdithSlot10(cITSObjectFileRef *fileRef) = 0;
    // UNKNOWN: slot 11 of vtable 0xdb1eec is the shared body 0x2899ac (true); its xrefs are vtable slots only.
    virtual bool UnidentifiedEdithSlot11(void *segment) = 0;
    // UNKNOWN: slot 12 of vtable 0xdb1eec is the shared body 0x2899ac (true); its xrefs are vtable slots only.
    virtual bool UnidentifiedEdithSlot12(void *segment) = 0;
    // 13, 14: the module (one body, behind the shared thunk 0x2891fd).
    virtual cObjectModule *GetModule() = 0;
    virtual cObjectModule *GetModuleAgain() = 0;
};

// The module's own face. iid 0xfa5896fa. Slots 0-9.
class cIObjectModule : public virtual cIEdithObjectModuleAggregate {
public:
    static constexpr uint32_t kIid = 0xfa5896fa;
    virtual void Register() = 0;                            // 0: listens for the message ids
    virtual void Shutdown() = 0;                            // 1: stops listening, Flush, no nodes left
    virtual void Show() = 0;                                // 2: each node's slot 89
    virtual void Hide() = 0;                                // 3: each node's slot 90
    virtual void AddPending(cIPortalNode *node) = 0;        // 4: queued for Flush
    virtual void RefreshNodes() = 0;                        // 5: each node's slot 83
    virtual void UpdatePositions() = 0;                     // 6: each placed owner's position to its node (slot 92)
    virtual void SetNodesParameter(uint32_t value) = 0;     // 7: each node's slot 88 with `value`
    virtual void SetNodesEnabled(uint8_t enabled) = 0;      // 8: each person's dynamics stopped (enabled) or started
    virtual void GetNodes(void *out) = 0;                   // 9: a copy of the node vector
};

// C4250: cObjectModule's overrides of the virtual bases' slots are inherited "via dominance", which is the intent.
#pragma warning(push)
#pragma warning(disable : 4250)
class cObjectModule : public cIGZMessageTarget2, public virtual cIObjectModule {
public:
    static constexpr uint32_t kClsid = 0x3a5896f3;
    static constexpr size_t kSize = 0x44;
    // 0x289700 (cdecl): the class id the nTSSG COM director registers (its constructor 0x244e30, ours, holds it as data).
    static uint32_t __cdecl ClassId();
    // The faces' static places (the adapters' distances).
    static constexpr int32_t kAggregate = 0x34, kFace = 0x3c;

    // Messages (DoMessage).
    static constexpr uint32_t kFloorChangeMessage = 0xab4cf0b5;  // a floor elevation change (0x6ab8193d data)
    static constexpr uint32_t kLotObjectsMessage = 0x2b4d18fb;   // data 1: the low word an object id (RefreshById)
    static constexpr uint32_t kResetMessage = 0x8b;              // every node's slot 111, then as kResumeMessage
    static constexpr uint32_t kFloorChange2Message = 0x0b4cf016; // the 0x6ab8193d data asked for, nothing done
    static constexpr uint32_t kPauseMessage = 0x323a2b18;        // debug bits 0xb off, 0x13 on; rebuild when dirty
    static constexpr uint32_t kModeMessage = 0x522ced95;         // refresh in mode 3 / sub-mode 1
    static constexpr uint32_t kResumeMessage = 0xb2506ce0;       // debug bits 0xb on, 0x13 off; refresh unless dirty
    static constexpr uint32_t kRefreshMessage = 0xb23b7d66;      // refresh
    static constexpr uint32_t kModeDataMessage = 0xb23b7d6f;     // refresh in mode 3 / sub-mode 1 or data 2 == 1
    static constexpr uint32_t kWaterChangeMessage = 0xcb7042a4;  // a water elevation change (0x4b70433e data)

    // A node, counted through its virtual base (its vbptr at +4, word 1: the cIGZUnknown, slots 1 / 2). The vectors'
    // elements: copied, assigned and destroyed as the image's vector code does.
    struct NodeRef {
        cIPortalNode *p = nullptr;
        NodeRef() = default;
        explicit NodeRef(cIPortalNode *node) : p(node)
        {
            if (p) AddRefNode(p);
        }
        NodeRef(const NodeRef &other) : p(other.p)
        {
            if (p) AddRefNode(p);
        }
        NodeRef &operator=(const NodeRef &other)
        {
            if (this != &other && other.p != p) {
                if (other.p) AddRefNode(other.p);
                cIPortalNode *const old = p;
                p = other.p;
                if (old) ReleaseNode(old);
            }
            return *this;
        }
        ~NodeRef()
        {
            if (p) ReleaseNode(p);
        }
    };
    using NodeVector = std::vector<NodeRef, GZServiceAllocator<NodeRef>>;

    // A node's virtual base, the unknown its interfaces are asked through (null for a null node).
    static cIGZUnknown *NodeUnknown(cIPortalNode *node);
    static void AddRefNode(cIPortalNode *node);
    static void ReleaseNode(cIPortalNode *node);

    // 0x288ca0 (__thiscall, ret 4: the most-derived flag): the virtual bases' vtables and vbptrs when most-derived, the
    // class's vtables and vtordisps, the members empty, then the ten message ids.
    cObjectModule();
    // 0x288ef0: the class's vtables and vtordisps back, then the ids, the queued nodes and the nodes. Primary slot 4
    // (the deleting destructor 0x288ff0).
    virtual ~cObjectModule();

    // cIGZUnknown (primary; the faces' slots 0-2 reach these through the compiler's vtordisp thunks).
    bool QueryInterface(uint32_t riid, void **out) override; // 0x289ab0
    uint32_t AddRef() override;                              // 0x145260 (the image's shared counted AddRef)
    uint32_t Release() override;                             // 0x28a0b0

    // cIGZMessageTarget2 (primary slot 3), 0x289220.
    bool DoMessage(void *message) override;

    // Primary slot 5, 0x289530: each queued node whose owner is set is taken off its owner (the owner's slot 10), its
    // unknown's slot 3 told 0 and its 0x1d517d52 face's slot 6 run; then every queued node leaves the node vector, and
    // the queue is emptied.
    virtual void Flush();

    // cIEdithObjectModuleAggregate (this = object + 0x34 in the image).
    bool UnidentifiedEdithSlot3(uint32_t iid, void **out, cITSObjectSelector *selector, cIGZUnknown *leadPart) override;
    void AddTSObject(void *object) override;          // 0x289730 (after 0x289727)
    void FlushPending(cITSObject *unused) override;  // 0x2899a0 (after 0x28998a)
    void UnidentifiedEdithSlot6(cITSObject *object) override;
    void RemoveTSObject(void *object) override;       // 0x2899c0 (after 0x2899b4)
    bool UnidentifiedEdithSlot8() override;
    bool UnidentifiedEdithSlot9(cITSObjectFileRef *fileRef) override;
    bool UnidentifiedEdithSlot10(cITSObjectFileRef *fileRef) override;
    bool UnidentifiedEdithSlot11(void *segment) override;
    bool UnidentifiedEdithSlot12(void *segment) override;
    cObjectModule *GetModule() override;              // 0x289210 (4 bytes)
    cObjectModule *GetModuleAgain() override;

    // cIObjectModule (this = object + 0x3c in the image).
    void Register() override;                          // 0x289710 (after 0x289706)
    void Shutdown() override;                          // 0x28a3e0 (after 0x28a3cc)
    void Show() override;                              // 0x289a70 (after 0x289a60)
    void Hide() override;                              // 0x289650 (after 0x289639)
    void AddPending(cIPortalNode *node) override;      // 0x289060 (after 0x289050)
    void RefreshNodes() override;                      // 0x28a280 (after 0x28a26b)
    void UpdatePositions() override;                   // 0x28a360 (after 0x28a349)
    void SetNodesParameter(uint32_t value) override;   // 0x2891d0 (after 0x2891ba)
    void SetNodesEnabled(uint8_t enabled) override;    // 0x289110 (after 0x2890fd)
    void GetNodes(void *out) override;                 // 0x289010 (the face's body)

    // Members the slots and DoMessage use (thiscall in the image).
    void RemoveObject(cIPortalNode *node);                     // 0x28a0d0: every element holding `node` erased
    void Refresh();                                            // 0x28a610: dirty, then Notify with the game mode
    void Notify(void *mode);                                   // 0x28a2b0: the state service told of each node
    void RebuildFromDirector();                                // 0x28a1e0
    void RefreshById(uint32_t id, uint32_t kind);              // 0x28a450
    void RefreshTileObjects(const int32_t *tile);              // 0x289b30
    void CollectTileObjectIds(int32_t x, int32_t y);           // 0x289dd0
    void ResetNodes();                                         // 0x28a420: each node's slot 111

    cIGZUnknown *Aggregate() { return static_cast<cIEdithObjectModuleAggregate *>(this); }
    cIObjectModule *Face() { return this; }

    uint32_t mRefCount = 0;            // +0x08
    NodeVector mObjects;               // +0x0c
    NodeVector mPending;               // +0x18
    MessageIdSet mMessageIds;    // +0x24
    uint8_t mDirty = 0;                // +0x2c
};
#pragma warning(pop)

static_assert(sizeof(cObjectModule) == cObjectModule::kSize && offsetof(cObjectModule, mRefCount) == 0x8 &&
                  offsetof(cObjectModule, mObjects) == 0xc && offsetof(cObjectModule, mPending) == 0x18 &&
                  offsetof(cObjectModule, mMessageIds) == 0x24 && offsetof(cObjectModule, mDirty) == 0x2c,
              "cObjectModule layout");

// The hook entries' targets.
struct cObjectModuleAdapters {
    // 0x289680 (cdecl): the COM creator, a new module's aggregate face (reached through the cIObjectModule face; null
    // when the allocation fails).
    static cIEdithObjectModuleAggregate *__cdecl Create();
};

// The compiler's constructor (`??0cObjectModule@nTSSG@@QAE@XZ`, thiscall with the most-derived flag, ret 4), named for
// the linker: the hook on 0x288ca0, which only the creator calls.
extern "C" const uint8_t L261123t_cObjectModule_Constructor;

} // namespace nTSSG
