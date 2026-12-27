// nGZSceneDBAnim::cAnimManager (lane 261124q). Layout and the hook decision: src/sg/cAnimManager.h.
#include "sg/cAnimManager.h"

#include "gz/cIGZString.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName

#include <algorithm>

namespace nGZSceneDBAnim {

using nGZSceneGraph::cExtension;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cIObjectGraphNode;
using nGZSceneGraph::cISceneNode;

static_assert(sizeof(cAnimManager) == 0x78, "cAnimManager size (the factory allocates 0x78)");

// 0xa25970: new and the constructor (most-derived), answered as the cIExtension.
cIGZUnknown *__cdecl cAnimManager::Create()
{
    cAnimManager *const manager = new cAnimManager;
    cIExtension *const face = static_cast<cIAnimManager *>(manager);
    return face;
}

// 0xa25380: cExtension's part (0xa3b7d0), then every member empty.
cAnimManager::cAnimManager() = default;

// 0xa254a0: Detach's body (0xa25fe0, so the queues are told and the timer drops the listener), then the members
// (pending, active, removed, the queues released, the timer released) and cExtension's part.
cAnimManager::~cAnimManager() { cAnimManager::Detach(); }

// ---- the referent face ----

// 0xa25dd0 (ret 8): a null out answers false; kIid the cIAnimManager face, counted; anything else cExtension's.
bool cAnimManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != cIAnimManager::kIid) return cExtension::QueryInterface(iid, out);
    *out = static_cast<cIAnimManager *>(this);
    cExtension::AddRef();
    return true;
}

// 0x3b7bd0 (ret 4, folded with another class's): the class's record read, cExtension's (0x9dc310), the name released.
// A manager keeps nothing in the file.
void cAnimManager::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cExtension::Read(reader);
    if (info.mName) info.mName->Release();
}

// 0xa26130 (hidden out): {"cAnimManager" (a new counted cRZString), the class id, version 2}.
cPersistTypeInfo cAnimManager::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cAnimManager");
    info.mTypeId = kClassId;
    info.mVersion = kVersion;
    return info;
}

// 0xa261e0 (ret 4): the class's record (0xa26130 directly) through the writer's slot 28, its name released; then
// cExtension's Write (0xa3c210).
void cAnimManager::Write(ifaces::cIGZPersistWriter *writer)
{
    cPersistTypeInfo info = cAnimManager::GetTypeInfo();
    writer->WriteTypeInfo(&info);
    if (info.mName) info.mName->Release();
    cExtension::WriteExtension(writer);
}

// ---- cIExtension ----

// Slot 15 is the folded `xor eax, eax; ret` (0x2a58eb): no copy.
cIExtension *cAnimManager::Clone() { return nullptr; }

// 0xa260b0 (ret 4): kIid, else cExtension's 0xa3c130.
bool cAnimManager::IsKindOf(uint32_t iid)
{
    if (iid == cIAnimManager::kIid) return true;
    return cExtension::IsKindOf(iid);
}

// 0xa25946: the extension's type name.
const char *cAnimManager::GetTypeName() { return "anim_manager"; }

// ---- cIAnimManager ----

void cAnimManager::EraseFirst(std::vector<cIChoreoQueue *> &list, cIChoreoQueue *queue)
{
    const auto found = std::find(list.begin(), list.end(), queue);
    if (found != list.end()) list.erase(found);
}

void cAnimManager::PushUnique(std::vector<cIChoreoQueue *> &list, cIChoreoQueue *queue)
{
    if (std::find(list.begin(), list.end(), queue) == list.end()) list.push_back(queue);
}

// 0xa25f20 (ret 4): off the old timer's listeners (found by this face), the new one held (counted, skipped when the same),
// then on its listeners.
void cAnimManager::SetTimer(cIAnimTimer *timer)
{
    cIAnimManager *const listener = this;
    if (mTimer.Get()) mTimer->RemoveListenerAt(mTimer->FindListener(listener));
    mTimer.Assign(timer);
    if (mTimer.Get()) mTimer->AddListener(listener);
}

// 0xa25fe0: the deferred work done, every queue removed (the count taken first) and those removals done, the timer
// dropped, and the manager taken off its owner node.
void cAnimManager::Detach()
{
    Flush();
    const int32_t count = QueueCount();
    for (int32_t i = 0; uint32_t(i) < uint32_t(count); ++i) RemoveQueue(GetQueue(i));
    Flush();
    SetTimer(nullptr);
    if (GetOwner()) {
        cIExtension *const extension = static_cast<cIAnimManager *>(this);
        GetOwner()->RemoveExtension(extension);
    }
}

// 0xa25820 (ret 8): with a timer, each queue of list 0 (indexed, the list read again each pass) updated with (ticks, 0,
// applyOutlets, cancelDone, 0), then each of list 1 (its end taken first) with (ticks, 1, applyOutlets, false, 0);
// Flush either way.
void cAnimManager::Update(bool applyOutlets, bool cancelDone)
{
    if (Timer()) {
        const int32_t ticks = Timer()->GetTicks();
        for (size_t i = 0; i < mActive[0].size(); ++i) mActive[0][i]->Update(ticks, 0, applyOutlets, cancelDone, 0);
        cIChoreoQueue *const *const end = mActive[1].data() + mActive[1].size();
        for (cIChoreoQueue *const *queue = mActive[1].data(); queue != end; ++queue) (*queue)->Update(ticks, 1, applyOutlets, false, 0);
    }
    Flush();
}

// 0xa260d0 (ret 4): passed to every queue (the count taken first).
void cAnimManager::OnTimerWrap(int32_t delta)
{
    const int32_t count = QueueCount();
    for (int32_t i = 0; uint32_t(i) < uint32_t(count); ++i) GetQueue(i)->OnTimerWrap(delta);
}

// 0xa258e4 (both slots, ret 4): unchecked.
cIChoreoQueue *cAnimManager::GetQueueConst(int32_t index) { return mQueues[index].Get(); }
cIChoreoQueue *cAnimManager::GetQueue(int32_t index) { return mQueues[index].Get(); }

// 0xa255f0 (ret 4): held (counted) at the end, then told its manager (this face).
void cAnimManager::AddQueue(cIChoreoQueue *queue)
{
    {
        fx::CountedRef<cIChoreoQueue> held(queue);
        mQueues.push_back(held);
    }
    queue->SetManager(this);
}

// 0xa257c2 (ret 4): put on the removals once.
void cAnimManager::RemoveQueue(cIChoreoQueue *queue) { PushUnique(mRemoved, queue); }

// 0xa258fd (both slots, ret 8): unchecked.
cIChoreoQueue *cAnimManager::GetActiveConst(int32_t index, int32_t list) { return mActive[list][index]; }
cIChoreoQueue *cAnimManager::GetActive(int32_t index, int32_t list) { return mActive[list][index]; }

// 0xa256b7 (ret 8): a pending deactivation on `list` cancelled (the first), then on the list unless it is there.
void cAnimManager::Activate(cIChoreoQueue *queue, int32_t list)
{
    EraseFirst(mPending[list], queue);
    if (IndexOfActive(queue, list) == -1) mActive[list].push_back(queue);
}

// 0xa25760 (ret 8): put on `list`'s pending deactivations once.
void cAnimManager::Deactivate(cIChoreoQueue *queue, int32_t list) { PushUnique(mPending[list], queue); }

// 0xa25b20: the deferred work.
//   1. For list 1 then list 0, each pending queue taken off its active list (a queue deactivated on list 0 also off
//      list 1, first); the pending list emptied.
//   2. Each removed queue taken off both active lists, stopped (Stop(true)), taken off its owner node, told it has no
//      manager, and its reference dropped (the queues after it shifted down, counted); the removals emptied.
void cAnimManager::Flush()
{
    for (int32_t list = kListCount - 1; list >= 0; --list) {
        for (cIChoreoQueue *queue : mPending[list]) {
            if (list == 0) EraseFirst(mActive[1], queue);
            EraseFirst(mActive[list], queue);
        }
        mPending[list].clear();
    }
    for (cIChoreoQueue *queue : mRemoved) {
        for (int32_t list = 0; list < kListCount; ++list) EraseFirst(mActive[list], queue);
        queue->Stop(true);
        cIExtension *const extension = queue;
        if (extension->GetOwner()) extension->GetOwner()->RemoveExtension(extension);
        queue->SetManager(nullptr);
        const int32_t index = IndexOfQueue(queue);
        if (index != -1) mQueues.erase(mQueues.begin() + index);
    }
    mRemoved.clear();
}

// 0xa25e40: the owner node (cIExtension slot 17) asked for cISceneNode; the answer's reference dropped at once (the
// node keeps the manager, so it outlives the call).
cISceneNode *cAnimManager::GetSceneNode()
{
    if (!GetOwnerConst()) return nullptr;
    cISceneNode *node = nullptr;
    const bool found = GetOwnerConst()->QueryInterface(cISceneNode::kIid, reinterpret_cast<void **>(&node));
    if (node) node->Release();
    return found ? node : nullptr;
}

cIAnimTimer *cAnimManager::Timer() { return mTimer.Get(); }

// 0xa25a20 (ret 4): the first index holding it within QueueCount, or -1.
int32_t cAnimManager::IndexOfQueue(cIChoreoQueue *queue)
{
    const int32_t count = QueueCount();
    for (int32_t i = 0; uint32_t(i) < uint32_t(count); ++i) {
        if (mQueues[i].Get() == queue) return i;
    }
    return -1;
}

int32_t cAnimManager::QueueCount() { return int32_t(mQueues.size()); }

// 0xa25a55 (ret 8): the first index holding it within ActiveCount(list), or -1.
int32_t cAnimManager::IndexOfActive(cIChoreoQueue *queue, int32_t list)
{
    const int32_t count = ActiveCount(list);
    for (int32_t i = 0; uint32_t(i) < uint32_t(count); ++i) {
        if (mActive[list][i] == queue) return i;
    }
    return -1;
}

int32_t cAnimManager::ActiveCount(int32_t list) { return int32_t(mActive[list].size()); }

} // namespace nGZSceneDBAnim
