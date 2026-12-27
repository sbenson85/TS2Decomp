// cTSBehavior (lane GU): an object's behaviour context in the standalone shape. Layout and slot list in cTSBehavior.h.
#include "simantics/cTSBehavior.h"

#include "game/game.h"
#include "game/vtable.h"
#include "gz/cIGZString.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZTextFile.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cTSAnimTable.h"
#include "ts/cTSObjectFileRef.h"

#include "ifaces/BconTable.h"
#include "ifaces/PersistResourceManager.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/cIGZPersistDBSegment.h"
#include "ifaces/cIGZPersistResource.h"
#include "ifaces/cITSBehaviorDumpTarget.h"
#include "ifaces/cITSBehaviorNode.h"
#include "ifaces/cITSBehaviorPrimitives.h"
#include "ifaces/cITSBehaviorTree.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSStringSet.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>

namespace {

using Tree = ifaces::cITSBehaviorTree;
using Node = ifaces::cITSBehaviorNode;
using Primitives = ifaces::cITSBehaviorPrimitives;
using DumpTarget = ifaces::cITSBehaviorDumpTarget;
using Persist = ifaces::cITSPersistSystem;

constexpr uint32_t kStringSetType = 0x53545223;  // "STR#"
constexpr uint32_t kStringSetGroup = 0x7fe59fd0;
constexpr uint32_t kStringSetInstance = 0x8b;
constexpr uint32_t kStringSetIid = 0xfb4cb0de;
constexpr uint32_t kConstantsIid = 0x5b267c89;
constexpr uint32_t kSaveIid = 0x656b8f0c;
constexpr uint32_t kPersistResourceIid = 0x456b8f1d;
constexpr uint32_t kCheckClassId = 0x5b561442;
constexpr uint32_t kCheckIid = 0x3b56143a;
constexpr uint32_t kErrorTreeId = 0x7fff;

// The persist system, the resource service every tree and constants lookup goes through.
Persist *PersistService() { return As<Persist>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>()); }

// A resource key {type, group, instance, 0} (four words) as the services' key types.
const ::cGZPersistResourceKey *AsResourceKey(const uint32_t *key) { return reinterpret_cast<const ::cGZPersistResourceKey *>(key); }
const ::Key16 *AsKey16(const uint32_t *key) { return reinterpret_cast<const ::Key16 *>(key); }

// The tree resource key {BHAV, group, id sign-extended, 0} of a tree id in the given group.
void MakeTreeKey(uint32_t (&key)[4], uint32_t group, uint32_t treeId)
{
    key[0] = cTSBehavior::kTreeType;
    key[1] = group;
    key[2] = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(treeId)));
    key[3] = 0;
}

// The nodes of a tree are plain COM objects (reference counted through cIGZUnknown's slots).
cIGZUnknown *NodeAt(cIGZUnknown *tree, int32_t index) { return static_cast<cIGZUnknown *>(As<Tree>(tree)->GetNode(index)); }

// A node's operand block as the node's CopyParamTo writes it: 0x18 bytes, the operands are eight shorts at +4.
struct NodeOperands {
    uint32_t mHeader;
    int16_t mOperand[8];
    uint32_t mTrailer;
};
static_assert(sizeof(NodeOperands) == 0x18, "operand block size");

const NodeOperands *CopyNodeOperands(Node *node, NodeOperands *buf)
{
    return reinterpret_cast<const NodeOperands *>(node->CopyParamTo(reinterpret_cast<ifaces::XPrimParam *>(buf)));
}

} // namespace

// ---- life ----

cTSBehavior::cTSBehavior()
    : mRefCount(0), mGlobalSource(nullptr), mSemiGlobalSource(nullptr), mSemiGlobalGroup(0), mPrivateSource(nullptr),
      mPrivateGroup(0), mPrimitives(nullptr)
{
    // mGlobalGroup (+0x0c) and mOwner (+0x20) are left as the heap had them, as the factory 0x469e70 leaves them.
}

cTSBehavior *cTSBehavior::Create() { return new cTSBehavior; }

// 0x469560 (slot 50 with the delete): the held pointers released last member first.
cTSBehavior::~cTSBehavior()
{
    if (mPrimitives) mPrimitives->Release();
    if (mPrivateSource) mPrivateSource->Release();
    if (mSemiGlobalSource) mSemiGlobalSource->Release();
    if (mGlobalSource) mGlobalSource->Release();
}

// ---- cIGZUnknown ----

// 0x46d020
bool cTSBehavior::QueryInterface(uint32_t riid, void **out)
{
    switch (riid) {
    case 1:
    case kInterfaceId:
        *out = this;
        AddRef();
        return true;
    }
    return false;
}

// folded 0x148fb0
uint32_t cTSBehavior::AddRef() { return ++mRefCount; }

// folded 0x46dba0: the last reference deletes (slot 50 with flag 1).
uint32_t cTSBehavior::Release()
{
    if (mRefCount <= 1) {
        delete this;
        return 0;
    }
    return --mRefCount;
}

// ---- setup ----

// 0x46c350 (slot 3): each given source with its own group (the source's slot 11), the owner word, the primitive set, then
// the breakpoints applied to every source.
bool cTSBehavior::Init(uint32_t owner, cIGZUnknown *primitives, cTSBehaviorSource *global, cTSBehaviorSource *privateSource,
                       cTSBehaviorSource *semiGlobal)
{
    if (global) SetGlobalSource(global->GetGroup(), global);
    if (semiGlobal) SetSemiGlobalSource(semiGlobal->GetGroup(), semiGlobal);
    if (privateSource) SetPrivateSource(privateSource->GetGroup(), privateSource);
    mOwner = owner;
    cIGZUnknown *old = mPrimitives;
    if (primitives != old) {
        if (primitives) primitives->AddRef();
        mPrimitives = primitives;
        if (old) old->Release();
    }
    ApplyAllBreakpoints();
    return true;
}

// 0x46e0e0 (slot 6): the group is stored only when the source changes, before the reference moves.
void cTSBehavior::SetGlobalSource(uint32_t group, cTSBehaviorSource *source)
{
    cTSBehaviorSource *old = mGlobalSource;
    if (old != source) {
        mGlobalGroup = group;
        if (source) source->AddRef();
        mGlobalSource = source;
        if (old) old->Release();
    }
}

// 0x46e2b0 (slot 7): the group after the reference moves (only when the source changes).
void cTSBehavior::SetSemiGlobalSource(uint32_t group, cTSBehaviorSource *source)
{
    cTSBehaviorSource *old = mSemiGlobalSource;
    if (old != source) {
        if (source) source->AddRef();
        mSemiGlobalSource = source;
        if (old) old->Release();
        mSemiGlobalGroup = group;
    }
}

// 0x46e270 (slot 8)
void cTSBehavior::SetPrivateSource(uint32_t group, cTSBehaviorSource *source)
{
    cTSBehaviorSource *old = mPrivateSource;
    if (old != source) {
        if (source) source->AddRef();
        mPrivateSource = source;
        if (old) old->Release();
        mPrivateGroup = group;
    }
}

// ---- getters ----

uint32_t cTSBehavior::GetGlobalGroup() { return mGlobalGroup; }                       // folded 0x145770
uint32_t cTSBehavior::GetSemiGlobalGroup() { return mSemiGlobalGroup; }               // folded 0x149d00
uint32_t cTSBehavior::GetPrivateGroup() { return mPrivateGroup; }                     // folded 0x147d00
cTSBehaviorSource *cTSBehavior::GetGlobalSource() { return mGlobalSource; }           // folded 0x46390
cTSBehaviorSource *cTSBehavior::GetSemiGlobalSource() { return mSemiGlobalSource; }   // folded 0x149cf0
cTSBehaviorSource *cTSBehavior::GetPrivateSource() { return mPrivateSource; }         // folded 0x148ba0
cIGZUnknown *cTSBehavior::GetPrimitives() { return mPrimitives; }                     // folded 0x15e970
uint32_t cTSBehavior::GetOwner() { return mOwner; }                                   // folded 0x15e550
cITSBehavior *cTSBehavior::AsBehavior() { return this; }                              // folded 0x1413e0
cITSBehavior *cTSBehavior::AsBehavior2() { return this; }                             // folded 0x1413e0
void cTSBehavior::Nothing28() {}                                                      // folded 0x140fe0
void cTSBehavior::Nothing42() {}                                                      // folded 0x140fe0

// 0x46a730 (slot 12): the group of the source that holds an id (16 bits, signed): 0 outside 0x100..0x2710.
uint32_t cTSBehavior::GetGroupForId(int16_t treeId)
{
    if (static_cast<uint16_t>(treeId - 0x100) <= 0x2610) {
        const int16_t id = treeId;
        if (id <= 0xfff) return mGlobalGroup;
        if (id <= 0x1fff) return mPrivateGroup;
        return mSemiGlobalGroup;
    }
    return 0;
}

// The first id of a kind (slots 13, 18 and 31 inline it, slot 44 returns it).
static uint32_t BaseIdOf(int16_t kind)
{
    uint32_t id = 0;
    switch (kind) {
    case 0: id = 0; break;
    case 1: id = 0x100; break;
    case 2: id = 0x1000; break;
    case 3: id = 0x2000; break;
    }
    return id;
}

// 0x46a780 (slot 13): through slot 12 (a virtual call, as the original's tail jump).
uint32_t cTSBehavior::GetGroupForKind(uint32_t kind) { return GetGroupForId(BaseIdOf(static_cast<int16_t>(kind))); }

// 0x46bd90 (slot 17): the source that holds an id, as slot 12.
cTSBehaviorSource *cTSBehavior::GetSourceForId(int16_t treeId)
{
    if (static_cast<uint16_t>(treeId - 0x100) <= 0x2610) {
        const int16_t id = treeId;
        if (id <= 0xfff) return mGlobalSource;
        if (id <= 0x1fff) return mPrivateSource;
        return mSemiGlobalSource;
    }
    return nullptr;
}

// 0x46bde0 (slot 18)
cTSBehaviorSource *cTSBehavior::GetSourceForKind(uint32_t kind) { return GetSourceForId(BaseIdOf(static_cast<int16_t>(kind))); }

// 0x46a700, 0x46be60, 0x46bd60 (slots 19..21): a kind's source name through slot 44 and slot 22.
bool cTSBehavior::GetGlobalSourceName(cIGZString *out) { return GetSourceName(static_cast<uint16_t>(GetBaseIdForKind(1)), out); }
bool cTSBehavior::GetSemiGlobalSourceName(cIGZString *out) { return GetSourceName(static_cast<uint16_t>(GetBaseIdForKind(3)), out); }
bool cTSBehavior::GetPrivateSourceName(cIGZString *out) { return GetSourceName(static_cast<uint16_t>(GetBaseIdForKind(2)), out); }

// 0x46be30 (slot 22): the name of the source holding an id (the source's slot 14).
bool cTSBehavior::GetSourceName(uint32_t treeId, cIGZString *out)
{
    cTSBehaviorSource *source = GetSourceForId(treeId);
    if (source && out) {
        source->GetDisplayName(out);
        return true;
    }
    return false;
}

// 0x46a130 (slot 44)
uint32_t cTSBehavior::GetBaseIdForKind(uint32_t kind)
{
    uint32_t id = 0;
    switch (static_cast<int16_t>(kind)) {
    case 0: id = 0; break;
    case 1: id = 0x100; break;
    case 2: id = 0x1000; break;
    case 3: id = 0x2000; break;
    }
    return id;
}

// 0x46a800 (slot 45): the last id of a kind.
uint32_t cTSBehavior::GetMaxIdForKind(uint32_t kind)
{
    uint32_t id = 0;
    switch (static_cast<int16_t>(kind)) {
    case 0: id = 0; break;
    case 1: id = 0xfff; break;
    case 2: id = 0x1fff; break;
    case 3: id = 10000; break;
    }
    return id;
}

// 0x46f1c0 (__cdecl; slot 46 0x46a280 forwards): the kind's name into out (slot 4).
__declspec(noinline) void cTSBehavior::KindName(uint32_t kind, cIGZString *out)
{
    const char *text;
    switch (static_cast<int16_t>(kind)) {
    case 0: text = "Primitives"; break;
    case 1: text = "Global"; break;
    case 2: text = "Private"; break;
    case 3: text = "Semi-global"; break;
    default: text = "unknown"; break;
    }
    out->FromChar(text);
}

void cTSBehavior::GetKindName(uint32_t kind, cIGZString *out) { KindName(kind, out); }

// 0x46f230 (__cdecl; slot 47 0x46c000 forwards): the kind of an id (16 bits, unsigned compares).
__declspec(noinline) uint32_t cTSBehavior::KindForId(uint16_t treeId)
{
    if (static_cast<uint16_t>(treeId) > 0xff) {
        if (static_cast<uint16_t>(treeId - 0x100) <= 0xeff) return 1;
        if (static_cast<uint16_t>(treeId - 0x2000) <= 0x710) return 3;
        return static_cast<uint16_t>(treeId - 0x1000) > 0xfff ? 0 : 2;
    }
    return 0;
}

uint32_t cTSBehavior::GetKindForId(uint32_t treeId) { return KindForId(treeId); }

// ---- trees and resources ----

// 0x46a1a0 (slot 23): the tree resource {BHAV, group, id} from the resource cache (GetCachedSingletonC, slot 72), told the
// primitive set (tree slot 30). The cache keeps it alive: the reference taken here is released before it is returned.
cIGZUnknown *cTSBehavior::GetTree(uint32_t treeId)
{
    uint32_t key[4];
    MakeTreeKey(key, GetGroupForId(treeId), treeId);
    void *treeOut = nullptr;
    void *cache = GetCachedSingletonC();
    cIGZUnknown *result;
    const bool found = As<ifaces::SimServiceC>(cache)->GetResource(key, kTreeIid, &treeOut);
    cIGZUnknown *tree = static_cast<cIGZUnknown *>(treeOut);
    if (!found) {
        result = nullptr;
    } else {
        As<Tree>(tree)->SetPrimitives(mPrimitives);
        result = tree;
    }
    if (tree) tree->Release();
    return result;
}

// 0x469820 (slot 24): a tree made by the resource database (the service's slot 3, then slot 7 with the tree interface), told
// the primitive set and `name` (tree slots 30 and 33), then asked for `iid` (its slot 0) when the database said so.
bool cTSBehavior::CreateTree(uint32_t treeId, uint32_t iid, void **out, cIGZString *name)
{
    uint32_t key[4];
    MakeTreeKey(key, GetGroupForId(treeId), treeId);
    void *treeOut = nullptr;
    const bool made = PersistService()->GetResourceManager()->GetNewResource(AsResourceKey(key), kTreeIid, &treeOut, 0u, 0u);
    cIGZUnknown *tree = static_cast<cIGZUnknown *>(treeOut);
    // ORIGINAL-BUG: the tree is used without a null test; a database that answers false without writing one crashes here.
    As<Tree>(tree)->SetPrimitives(mPrimitives);
    As<Tree>(tree)->SetName(name);
    bool result = false;
    if (made) result = tree->QueryInterface(iid, out);
    if (tree) tree->Release();
    return result;
}

// 0x46dc40 (slot 25): the cached tree resource told to drop the key (its slot 26), and the database's cache entry removed
// (slot 10). Always true.
bool cTSBehavior::UncacheTree(uint32_t treeId)
{
    uint32_t key[4];
    MakeTreeKey(key, GetGroupForId(treeId), treeId);
    Persist *service = PersistService();
    void *resourceOut = nullptr;
    const bool haveSegment = service->GetResourceManager()->FindSegmentWithKey(AsResourceKey(key), &resourceOut);
    cIGZUnknown *resource = static_cast<cIGZUnknown *>(resourceOut);
    if (haveSegment)
        As<ifaces::cIGZPersistDBSegment>(resource)->DeleteRecord(AsResourceKey(key));
    service->GetResourceManager()->ForgetResource(key);
    if (resource) resource->Release();
    return true;
}

// 0x46dd10 (slot 26): the tree written back: the service's record for the key (slot 34 with the save interface), opened
// (slot 28), the tree's persist face keyed (slot 4) and saved into it (service slot 16).
bool cTSBehavior::SaveTree(uint32_t treeId)
{
    cIGZUnknown *tree = GetTree(treeId);
    if (tree) tree->AddRef();
    bool result;
    if (!tree) {
        result = false;
    } else {
        Persist *service = PersistService();
        uint32_t key[4];
        MakeTreeKey(key, GetGroupForId(treeId), treeId);
        void *recordOut = nullptr;
        result = service->FindSegment(AsResourceKey(key), kSaveIid, &recordOut);
        cIGZUnknown *record = static_cast<cIGZUnknown *>(recordOut);
        if (result) {
            result = service->IsSegmentWritable(As<ifaces::cIGZPersistDBSegment>(record));
            if (result) {
                cIGZUnknown *persist = nullptr;
                tree->QueryInterface(kPersistResourceIid, reinterpret_cast<void **>(&persist));
                Persist *saver = PersistService();
                As<ifaces::cIGZPersistResource>(persist)->SetKey(key);
                result = saver->SaveResource(As<ifaces::cIGZPersistResource>(persist), record);
                if (persist) persist->Release();
            }
        }
        if (record) record->Release();
    }
    if (tree) tree->Release();
    return result;
}

// 0x46dbe0 (slot 27): the database's cache entry removed (slot 10), then whether the tree loads again.
bool cTSBehavior::ReloadTree(uint32_t treeId)
{
    uint32_t key[4];
    MakeTreeKey(key, GetGroupForId(treeId), treeId);
    PersistService()->GetResourceManager()->ForgetResource(key);
    return GetTree(treeId) != nullptr;
}

// 0x46a2a0 (slot 29): the constants resource {BCON, group, id} from the resource cache (its slot 72), its answer passed on.
uint32_t cTSBehavior::GetConstants(uint32_t id, uint32_t iid, void **out)
{
    void *cache = GetCachedSingletonC();
    uint32_t key[4];
    key[1] = GetGroupForId(id);
    key[2] = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int16_t>(id)));
    key[0] = kConstantsType;
    key[3] = 0;
    return As<ifaces::SimServiceC>(cache)->GetResource(key, iid, out);
}

// 0x46a3b0 (slot 30): the tree's size (tree slot 8) shifted up 16 bits, plus the size of every tree reachable through its
// calls (node opcodes from 0x100, node slot 3), the tree itself included: a depth-first walk over two static vectors (the
// original's are function statics at 0x10daa00 / 0x10daa10, emptied on entry).
uint32_t cTSBehavior::GetTreeSize(uint32_t treeId)
{
    static std::vector<uint16_t> pending;
    static std::vector<uint16_t> visited;
    pending.clear();
    visited.clear();
    pending.push_back(static_cast<uint16_t>(treeId));
    while (!pending.empty()) {
        const uint16_t id = pending.back();
        pending.pop_back();
        if (std::find(visited.begin(), visited.end(), id) != visited.end()) continue;
        visited.push_back(id);
        cIGZUnknown *tree = GetTree(id);
        if (!tree) continue;
        tree->AddRef();
        for (int32_t i = 0; i < static_cast<int16_t>(As<Tree>(tree)->GetNodeCount()); ++i) {
            cIGZUnknown *node = NodeAt(tree, i);
            if (node) node->AddRef();
            if (static_cast<int16_t>(As<Node>(node)->GetOpcode()) >= 0x100) pending.push_back(As<Node>(node)->GetOpcode());
            if (node) node->Release();
        }
        tree->Release();
    }
    uint32_t size = 0;
    cIGZUnknown *root = GetTree(treeId);
    if (root) root->AddRef();
    if (root) size = As<Tree>(root)->GetSize() << 16;
    for (const uint16_t id : visited) {
        cIGZUnknown *tree = GetTree(id);
        if (tree) tree->AddRef();
        if (tree) size += As<Tree>(tree)->GetSize();
        if (tree) tree->Release();
    }
    if (root) root->Release();
    return size;
}

// 0x46c010 (slot 31): the id looked up (source slot 22, type BHAV) in the private, the semi-global and the global source, in
// that order, until one answers a non-zero word; the flags skip the global and the semi-global source. The word is the result.
uint32_t cTSBehavior::FindTree(cIGZString *name, bool skipGlobal, bool skipSemiGlobal)
{
    uint32_t found = 0; // the sources write 16 bits; the word is what the callers get
    const int32_t kinds[3] = {2, 3, 1};
    for (int i = 0; i < 3; ++i) {
        if (i == 1 && skipSemiGlobal) continue;
        if (i == 2 && skipGlobal) continue;
        cTSBehaviorSource *source = GetSourceForId(BaseIdOf(static_cast<int16_t>(kinds[i])));
        if (source) source->GetInstanceForName(kTreeType, name, reinterpret_cast<uint16_t *>(&found));
        if (static_cast<uint16_t>(found) != 0) break;
    }
    return found;
}

// ---- names and text ----

// 0x46b950 (slot 32): a node's text: what the primitive set writes (its slot 5), else the tree or primitive name and the
// operands, then the result copied into out (slot 17).
void cTSBehavior::DescribeNode(uint32_t a, cIGZUnknown *node, cIGZString *out)
{
    const uint32_t length = out->Strlen();
    const char *data = out->Data();
    cRZString text;
    text.mString.assign(data, length);
    if (mPrimitives) {
        As<Primitives>(mPrimitives)->DescribeNode(this, a, node, &text);
    } else {
        text.mString.clear();
    }
    if (text.Strlen() == 0) {
        Node *n = As<Node>(node);
        if (static_cast<int16_t>(n->GetOpcode()) < 0x100) {
            text.mString.append("Prim #", 6);
            text.Sprintf("%s%d", text.mString.c_str(), static_cast<int32_t>(static_cast<int16_t>(n->GetOpcode())));
        } else {
            cRZString name;
            GetTreeName(n->GetOpcode(), name.AsInterface());
            text.mString.append(name.mString.data(), name.mString.size());
        }
        text.mString.append("(", 1);
        NodeOperands first;
        const NodeOperands *check = CopyNodeOperands(n, &first);
        if (reinterpret_cast<const int32_t *>(check)[1] == -1 && reinterpret_cast<const int32_t *>(check)[2] == -1) {
            text.mString.append("default", 7);
        } else {
            NodeOperands o[8];
            const NodeOperands *p7 = CopyNodeOperands(n, &o[0]);
            const NodeOperands *p6 = CopyNodeOperands(n, &o[1]);
            const NodeOperands *p5 = CopyNodeOperands(n, &o[2]);
            const NodeOperands *p4 = CopyNodeOperands(n, &o[3]);
            const NodeOperands *p3 = CopyNodeOperands(n, &o[4]);
            const NodeOperands *p2 = CopyNodeOperands(n, &o[5]);
            const NodeOperands *p1 = CopyNodeOperands(n, &o[6]);
            const NodeOperands *p0 = CopyNodeOperands(n, &o[7]);
            text.Sprintf("%s %d,%d,%d,%d,%d,%d,%d,%d", text.mString.c_str(), int32_t(p0->mOperand[0]),
                         int32_t(p1->mOperand[1]), int32_t(p2->mOperand[2]), int32_t(p3->mOperand[3]),
                         int32_t(p4->mOperand[4]), int32_t(p5->mOperand[5]), int32_t(p6->mOperand[6]),
                         int32_t(p7->mOperand[7]));
        }
        text.mString.append(")", 1);
    }
    out->Copy(*text.AsInterface());
}

// 0x46bc50 (slot 33): the primitive set's text (its slot 6), or out emptied (slot 26) when there is none.
void cTSBehavior::DescribePrimitive(uint32_t a, uint32_t b, cIGZString *out)
{
    if (mPrimitives) {
        As<Primitives>(mPrimitives)->DescribePrimitive(this, a, b, out);
        return;
    }
    out->Erase(0, 0xffffffffu);
}

// 0x46c120 (slot 34): a tree's name: primitives by the primitive set (slot 7), 0x7fff the error text, a loaded tree's own
// name (its slot 32 into out's slot 16), else the source's resource name (slots 16, 19, 23) or the empty string.
void cTSBehavior::GetTreeName(uint32_t treeId, cIGZString *out)
{
    const int16_t id = static_cast<int16_t>(treeId);
    if (id < 0x100) {
        As<Primitives>(mPrimitives)->GetName(treeId, out);
        return;
    }
    if (id == kErrorTreeId) {
        cRZString error("***error***");
        out->Copy(*error.AsInterface());
        return;
    }
    cIGZUnknown *tree = GetTree(treeId);
    if (tree) tree->AddRef();
    if (tree) {
        *out = *static_cast<const cIGZString *>(As<Tree>(tree)->GetName());
        tree->Release();
        return;
    }
    cTSBehaviorSource *source = GetSourceForId(treeId);
    if (source && source->IsOpen()) {
        cITSPersistDBRecord *record = nullptr;
        if (source->OpenRecord(kTreeType, treeId, &record)) {
            source->GetRecordName(record, out);
        } else {
            out->FromChar("");
        }
        if (record) static_cast<cIGZUnknown *>(static_cast<void *>(record))->Release();
        return;
    }
    out->FromChar("");
}

// 0x46a300 (slot 35): the constants resource's name (its slot 13), or out cleared (slot 17 from an empty string).
void cTSBehavior::GetConstantsName(uint32_t id, cIGZString *out)
{
    cIGZUnknown *constants = nullptr;
    if (!static_cast<uint8_t>(GetConstants(id, kConstantsIid, reinterpret_cast<void **>(&constants)))) {
        cRZString empty;
        out->Copy(*empty.AsInterface());
    } else {
        As<ifaces::BconTable>(constants)->GetName(out);
    }
    if (constants) constants->Release();
}

// 0x469dd0 (slot 36): the count of a fixed string set (STR# 0x8b in group 0x7fe59fd0; its slot 5), 0 when it isn't there.
uint16_t cTSBehavior::GetStringCount()
{
    uint32_t key[4] = {kStringSetType, kStringSetGroup, kStringSetInstance, 0};
    void *stringsOut = nullptr;
    uint16_t count;
    const bool haveStrings = PersistService()->GetResource(AsKey16(key), kStringSetIid, &stringsOut, 0u, 0u);
    cIGZUnknown *strings = static_cast<cIGZUnknown *>(stringsOut);
    if (haveStrings) {
        count = static_cast<uint16_t>(As<ifaces::cITSStringSet>(strings)->GetStringCount(0));
    } else {
        count = 0;
    }
    if (strings) strings->Release();
    return count;
}

// 0x46be90 (slot 39): asks the framework's object (class 0x5b561442) about the private source: it loads the instance's
// strings from the source and, when that answers 0, copies string `index` into out.
bool cTSBehavior::CheckFramework(uint32_t instance, uint32_t index, void *out)
{
    cTSBehaviorSource *source = GetPrivateSource();
    cIGZUnknown *checker = nullptr;
    cIGZCOM *framework = GZCOM();
    framework->GetClassObject(kCheckClassId, kCheckIid, &checker);
    bool result;
    if (static_cast<cITSAnimTable *>(checker)->LoadFromFile(source, instance) != 0) {
        result = false;
    } else {
        result = static_cast<cITSAnimTable *>(checker)->GetStringInto(out, index);
    }
    if (checker) checker->Release();
    return result;
}

// ---- breakpoints ----

cTSBehaviorBreakpoints &cTSBehavior::Breakpoints() { return ts2_rva_10da9f4; }

// 0x46d7f0 (slot 4): every node's breakpoint flag of the tree cleared (node slot 19), then set again for each breakpoint of
// this source and tree; a breakpoint past the tree's nodes is dropped. True when one was dropped.
bool cTSBehavior::ApplyBreakpoints(uint32_t treeId)
{
    cTSBehaviorSource *source = GetSourceForId(treeId);
    cRZString name;
    GetSourceName(treeId, name.AsInterface());
    bool dropped = false;
    cIGZUnknown *tree;
    if (source && (tree = GetTree(treeId)) != nullptr) {
        for (int32_t i = 0; i < static_cast<int16_t>(As<Tree>(tree)->GetNodeCount()); ++i) {
            cIGZUnknown *node = NodeAt(tree, i);
            if (node) node->AddRef();
            As<Node>(node)->SetFlag(0u);
            if (node) node->Release();
        }
        cTSBehaviorBreakpoints &list = Breakpoints();
        auto it = list.begin();
        while (it != list.end()) {
            if (it->mName.AsInterface()->CompareTo(*name.AsInterface(), false) == 0 &&
                it->mTreeId == static_cast<int16_t>(treeId)) {
                if (it->mNode < 0 || it->mNode >= static_cast<int16_t>(As<Tree>(tree)->GetNodeCount())) {
                    it = list.erase(it);
                    dropped = true;
                    continue;
                }
                As<Node>(NodeAt(tree, it->mNode))->SetFlag(1u);
            }
            ++it;
        }
    }
    return dropped;
}

// 0x46da40 (__cdecl): every breakpoint of a source applied (slot 4 of its tree); the walk starts over after a tree dropped
// one.
void cTSBehavior::ApplySourceBreakpoints(cTSBehavior *self, cTSBehaviorSource *source)
{
    if (!source) return;
    cRZString name;
    source->GetDisplayName(name.AsInterface());
    cTSBehaviorBreakpoints &list = Breakpoints();
    auto it = list.begin();
    while (it != list.end()) {
        if (it->mName.AsInterface()->CompareTo(*name.AsInterface(), false) == 0) {
            cIGZUnknown *tree = self->GetTree(static_cast<uint16_t>(it->mTreeId));
            if (tree) tree->AddRef();
            if (tree && it->mNode >= 0 && it->mNode < static_cast<int16_t>(As<Tree>(tree)->GetNodeCount()) &&
                self->ApplyBreakpoints(static_cast<uint16_t>(it->mTreeId))) {
                tree->Release();
                it = list.begin();
                continue;
            }
            if (tree) tree->Release();
        }
        ++it;
    }
}

// 0x46d7c0 (slot 5): the breakpoints of the global, private and semi-global sources applied, when there are any.
void cTSBehavior::ApplyAllBreakpoints()
{
    const cTSBehaviorBreakpoints &list = Breakpoints();
    if (list.begin() == list.end()) return;
    ApplySourceBreakpoints(this, mGlobalSource);
    ApplySourceBreakpoints(this, mPrivateSource);
    ApplySourceBreakpoints(this, mSemiGlobalSource);
}

// 0x46de90 (slot 40): a breakpoint at (source name, tree, node) added (on) or removed (off), then the tree's breakpoints
// applied again (slot 4).
void cTSBehavior::SetBreakpoint(uint32_t treeId, uint8_t node, bool on)
{
    GetSourceForId(treeId);
    cRZString name;
    GetSourceName(treeId, name.AsInterface());
    cTSBehaviorBreakpoints &list = Breakpoints();
    auto it = list.begin();
    for (; it != list.end(); ++it) {
        if (it->mName.AsInterface()->CompareTo(*name.AsInterface(), false) == 0 &&
            it->mTreeId == static_cast<int16_t>(treeId) && it->mNode == static_cast<int32_t>(node))
            break;
    }
    if (it != list.end()) {
        if (!on) list.erase(it);
    } else if (on) {
        cTSBehaviorBreakpoint added;
        added.mName.Copy(*name.AsInterface());
        added.mTreeId = static_cast<int16_t>(treeId);
        added.mNode = node;
        list.push_back(added);
    }
    ApplyBreakpoints(treeId);
}

// 0x46c3e0 (slot 41): the breakpoint file read by the loader.
void cTSBehavior::LoadBreakpoints(cIGZString *file) { LoadBreakpointFile(file); }

// 0x46f290: the list emptied, then read from a text file: a count line, and per breakpoint three lines (the source's name,
// the tree id, the node index).
void cTSBehavior::LoadBreakpointFile(cIGZString *file)
{
    cTSBehaviorBreakpoints &list = Breakpoints();
    list.clear();
    cRZTextFile text(*file);
    cRZString line;
    text.ReadLine(*line.AsInterface());
    for (int count = atoi(line.ToChar()); count > 0; --count) {
        cTSBehaviorBreakpoint breakpoint;
        text.ReadLine(*breakpoint.mName.AsInterface());
        text.ReadLine(*line.AsInterface());
        breakpoint.mTreeId = atoi(line.ToChar());
        text.ReadLine(*line.AsInterface());
        breakpoint.mNode = atoi(line.ToChar());
        list.push_back(breakpoint);
    }
}

// 0x46c5a0 (slot 43): the private trees dumped, then, unless the target says to dump only those, the semi-global and
// global ones.
void cTSBehavior::DumpTrees(cIGZUnknown *target)
{
    DumpSourceTrees(this, GetSourceForId(0x1000), target);
    if (!As<DumpTarget>(target)->DumpOnlyPrivate()) {
        if (cTSBehaviorSource *semi = GetSourceForId(0x2000)) DumpSourceTrees(this, semi, target);
        if (cTSBehaviorSource *global = GetSourceForId(0x100)) DumpSourceTrees(this, global, target);
    }
}

// 0x46c610: one source's trees written to the target's file: the source's name, then every node of every tree. The target
// says whether sources already dumped are skipped (the list it keeps is the original's, a begin/end/capacity triple),
// whether each source gets its own file (base path + name + ".txt", written) or all share one (appended), and whether
// nodes are named.
void cTSBehavior::DumpSourceTrees(cTSBehavior *self, cTSBehaviorSource *source, cIGZUnknown *target)
{
    struct SourceList {
        cTSBehaviorSource **mFirst, **mLast, **mEnd;
    };
    DumpTarget *dump = As<DumpTarget>(target);
    const SourceList *dumped = static_cast<const SourceList *>(dump->GetDumpedSources());
    const bool found = std::find(dumped->mFirst, dumped->mLast, source) != dumped->mLast;
    if (dump->SkipDumpedSources() && found) return;

    cRZString name;
    source->GetDisplayName(name.AsInterface());
    std::string path = dump->GetBasePath();
    const char *mode = "a";
    if (dump->OneFilePerSource()) {
        path += name.mString + ".txt";
        mode = "w";
    }
    FILE *file = fopen(path.c_str(), mode);
    if (!file) return;
    // ORIGINAL-BUG: the original hands the name (a cRZString) to fprintf by value, so %s takes its first word, the vtable
    // pointer, and prints the vtable's bytes up to a zero byte. Ours prints the name.
    fprintf(file, "%s\n", name.mString.c_str());

    ServiceBlockVector keys{};
    const uint32_t count = PersistService()->ListKeys(&keys, source->GetGroup(), kTreeType);
    const uint32_t *entry = static_cast<const uint32_t *>(keys.mFirst);
    for (uint32_t i = 0; i < count; ++i, entry += 4) {
        const bool byName = dump->UseNames() != 0;
        const int id = static_cast<int16_t>(entry[2]); // printed signed: ids above 0x7fff come out negative
        cIGZUnknown *tree = self->GetTree(static_cast<uint16_t>(id));
        tree->AddRef(); // ORIGINAL-BUG: unchecked, as in DumpNode
        const int nodes = static_cast<int16_t>(As<Tree>(tree)->GetNodeCount());
        for (int node = 0; node < nodes; ++node) DumpNode(file, self, id, node, byName);
        tree->Release();
    }
    fprintf(file, "\n");
    fclose(file);
    keys.FreeBlock();
}

// 0x46ca20: one node as a line of text: its place (the tree's name or id, and the index), then what it is (a primitive or a
// call, with its operands and its branch targets).
void cTSBehavior::DumpNode(FILE *out, cTSBehavior *self, int treeId, int nodeIndex, bool byName)
{
    bool numeric = !byName;
    const uint16_t id = static_cast<uint16_t>(treeId); // the tree is looked up by its 16-bit id; the text prints treeId as given
    if (byName) {
        cRZString treeName;
        self->GetTreeName(id, treeName.AsInterface());
        if (treeName.mString.empty()) {
            numeric = true;
        } else {
            fprintf(out, "(%s).%03d ", treeName.mString.c_str(), nodeIndex);
        }
    }
    if (numeric) fprintf(out, "%05d.%03d ", treeId, nodeIndex);

    cIGZUnknown *treeObject = self->GetTree(id);
    treeObject->AddRef(); // ORIGINAL-BUG: a tree that is not there crashes here
    Tree *tree = As<Tree>(treeObject);
    cIGZUnknown *nodeObject = static_cast<cIGZUnknown *>(tree->GetNode(nodeIndex));
    if (!nodeObject) {
        fprintf(out, "non-existent\n");
        treeObject->Release();
        return;
    }
    nodeObject->AddRef();
    Node *node = As<Node>(nodeObject);

    cRZString nodeName;
    self->GetTreeName(node->GetOpcode(), nodeName.AsInterface());
    char first[0x40];
    char second[0x40];
    char target[0x100];
    if (tree->CheckNode(static_cast<int16_t>(nodeIndex))) {
        FormatTarget(node->GetTrueTarget(), first, sizeof first);
        snprintf(target, 0x40, "true:%s", first);
    } else {
        FormatTarget(node->GetTrueTarget(), first, sizeof first);
        FormatTarget(node->GetFalseTarget(), second, sizeof second);
        snprintf(target, sizeof target, "true:%s false:%s", first, second);
    }

    cRZString text;
    if (byName) {
        self->DescribeNode(id, nodeObject, text.AsInterface());
        fprintf(out, "%s %s\n", text.mString.c_str(), target);
    } else {
        NodeOperands block;
        const NodeOperands *check = CopyNodeOperands(node, &block);
        if (reinterpret_cast<const int32_t *>(check)[1] == -1 && reinterpret_cast<const int32_t *>(check)[2] == -1) {
            text.mString.append("(default)");
        } else {
            // The four shorts of the block's first eight bytes, one call each (the last of the four first).
            NodeOperands blocks[4];
            const int16_t d3 = reinterpret_cast<const int16_t *>(CopyNodeOperands(node, &blocks[0]))[3];
            const int16_t d2 = reinterpret_cast<const int16_t *>(CopyNodeOperands(node, &blocks[1]))[2];
            const int16_t d1 = reinterpret_cast<const int16_t *>(CopyNodeOperands(node, &blocks[2]))[1];
            const int16_t d0 = reinterpret_cast<const int16_t *>(CopyNodeOperands(node, &blocks[3]))[0];
            cRZString operands;
            operands.Sprintf("(%04X %04X %04X %04X)", int(d0), int(d1), int(d2), int(d3));
            text.mString.append(operands.mString);
        }
        if (static_cast<int16_t>(node->GetOpcode()) < 0x100) {
            fprintf(out, " prim %d %s %s (%s)\n", static_cast<int16_t>(node->GetOpcode()), text.mString.c_str(), target, nodeName.mString.c_str());
        } else {
            fprintf(out, " call %05d.%03d %s %s ", static_cast<int16_t>(node->GetOpcode()), 0, text.mString.c_str(), target);
            const uint32_t kind = KindForId(id);
            if (kind == 2) {
                fprintf(out, "(%s)\n", nodeName.mString.c_str());
            } else {
                cRZString kindName;
                KindName(kind, kindName.AsInterface());
                fprintf(out, "(%s::%s)\n", kindName.mString.c_str(), nodeName.mString.c_str());
            }
        }
    }
    nodeObject->Release();
    treeObject->Release();
}

// 0x46bf50: a branch target as text: the three special values by name, any other as a number. Truncated to `size`.
void cTSBehavior::FormatTarget(int value, char *dst, size_t size)
{
    char text[0x40];
    if (value == 0xfffc) {
        strcpy(text, "undefined");
    } else if (value == 0xfffd) {
        strcpy(text, "true");
    } else if (value == 0xfffe) {
        strcpy(text, "false");
    } else {
        snprintf(text, sizeof text, "%d", value);
    }
    strncpy(dst, text, size);
    dst[size - 1] = 0;
}

// ---- adapters (hooks kept for byte matches) ----

using A = cTSBehaviorAdapters;
[[msvc::forceinline_calls]] bool __fastcall A::QueryInterface(Self *self, void *, uint32_t riid, void **out) { return self->Self::QueryInterface(riid, out); }
[[msvc::forceinline_calls]] void __fastcall A::ApplyAllBreakpoints(Self *self, void *) { self->Self::ApplyAllBreakpoints(); }
[[msvc::forceinline_calls]] void __fastcall A::SetGlobalSource(Self *self, void *, uint32_t group, cTSBehaviorSource *source) { self->Self::SetGlobalSource(group, source); }
[[msvc::forceinline_calls]] void __fastcall A::SetSemiGlobalSource(Self *self, void *, uint32_t group, cTSBehaviorSource *source) { self->Self::SetSemiGlobalSource(group, source); }
[[msvc::forceinline_calls]] void __fastcall A::SetPrivateSource(Self *self, void *, uint32_t group, cTSBehaviorSource *source) { self->Self::SetPrivateSource(group, source); }
[[msvc::forceinline_calls]] uint32_t __fastcall A::GetGroupForId(Self *self, void *, int16_t treeId) { return self->Self::GetGroupForId(treeId); }
[[msvc::forceinline_calls]] cTSBehaviorSource *__fastcall A::GetSourceForId(Self *self, void *, int16_t treeId) { return self->Self::GetSourceForId(treeId); }
[[msvc::forceinline_calls]] bool __fastcall A::GetSourceName(Self *self, void *, uint32_t treeId, cIGZString *out) { return self->Self::GetSourceName(treeId, out); }
[[msvc::forceinline_calls]] void __fastcall A::DescribePrimitive(Self *self, void *, uint32_t a, uint32_t b, cIGZString *out) { self->Self::DescribePrimitive(a, b, out); }
[[msvc::forceinline_calls]] void __fastcall A::LoadBreakpoints(Self *self, void *, cIGZString *file) { self->Self::LoadBreakpoints(file); }
[[msvc::forceinline_calls]] uint32_t __fastcall A::GetKindForId(Self *self, void *, uint32_t treeId) { return self->Self::GetKindForId(treeId); }
