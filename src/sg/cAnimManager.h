#pragma once
// nGZSceneDBAnim::cAnimManager (lane 261124q, row SDB-2): the extension a scene node keeps for the choreography queues
// animating under it (interface sg/cIAnimManager.h). Class id 0x5afeef66 (the scene-db director's factory 0xa25970),
// interface id 0x3afeef61; the extension's type name (cIExtension slot 25) is "anim_manager".
//
// The game's object (0x78 bytes) is cExtension's part (src/sg/cExtension.h), then:
//   +0x18 mTimer     the timer it listens to (counted)
//   +0x1c mQueues    vector of the queues (counted)
//   +0x28 mRemoved   vector of queues to remove at the next Flush
//   +0x34 mActive[2] the two active lists (vectors, uncounted)
//   +0x4c mPending[2] the queues to take off each active list at the next Flush
//   +0x64 the vtordisp, +0x68 the virtual base cIExtension (vtable 0xe67b3c)
//   +0x6c the vtordisp, +0x70 the virtual base cIAnimManager (vtable 0xe67bac, 19 slots; its own vbptr at +0x74)
// Ours is our compiler's class with the same bases (cBoneDataExtension's shape). It is a leaf: the constructor 0xa25380
// is called by the factory alone and the vtables 0xe67b14 / 0xe67bac are referenced by the constructor and the
// destructor alone, so the factory is hooked and nothing else is (every other body "in effect through callers").
//
// The game's bodies call their own slots through the face's vtable (the class is the only implementation, so ours call
// them directly); the observable calls are the timer's, the queues', the owner node's and the writer's.
#include "sg/cExtension.h"
#include "sg/cIAnimManager.h"
#include "ts/CountedRef.h"

#include <cstdint>
#include <vector>

namespace nGZSceneDBAnim {

// C4250 ("inherits ... via dominance"): intended, as cBoneDataExtension's.
#pragma warning(push)
#pragma warning(disable : 4250)
class cAnimManager : public nGZSceneGraph::cExtension, public virtual cIAnimManager {
public:
    static constexpr uint32_t kClassId = 0x5afeef66;
    static constexpr uint32_t kVersion = 2; // the type-info record's version (0xa26130)
    static constexpr int32_t kListCount = 2;

    // 0xa25970 (__cdecl): the COM director's factory for kClassId: a new manager (count 0), as its cIExtension (reached
    // through the cIAnimManager face's vbptr).
    static cIGZUnknown *__cdecl Create();

    cAnimManager();                                   // 0xa25380
    cAnimManager(const cAnimManager &) = delete;
    cAnimManager &operator=(const cAnimManager &) = delete;
    ~cAnimManager() override;                         // 0xa254a0 (deleting 0xa255c0): Detach's body first

    // ---- the referent face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xa25dd0: kIid, else cExtension's
    void Read(ifaces::cIGZPersistReader *reader) override;  // 0x3b7bd0 (folded): its record, then cExtension's
    cPersistTypeInfo GetTypeInfo() override; // 0xa26130: {"cAnimManager", kClassId, 2}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 0xa261e0

    // ---- cIExtension ----
    nGZSceneGraph::cIExtension *Clone() override; // 15: folded `return 0` (0x2a58eb): a manager is never cloned
    bool IsKindOf(uint32_t iid) override;         // 23: 0xa260b0
    const char *GetTypeName() override;           // 25: 0xa25946, "anim_manager"

    // ---- cIAnimManager ----
    void SetTimer(cIAnimTimer *timer) override;                          // 0: 0xa25f20
    void Detach() override;                                              // 1: 0xa25fe0
    void Update(bool applyOutlets, bool cancelDone) override;            // 2: 0xa25820
    void OnTimerWrap(int32_t delta) override;                            // 3: 0xa260d0
    cIChoreoQueue *GetQueueConst(int32_t index) override;                // 4: 0xa258e4
    cIChoreoQueue *GetQueue(int32_t index) override;                     // 5: 0xa258e4
    void AddQueue(cIChoreoQueue *queue) override;                        // 6: 0xa255f0
    void RemoveQueue(cIChoreoQueue *queue) override;                     // 7: 0xa257c2
    cIChoreoQueue *GetActiveConst(int32_t index, int32_t list) override; // 8: 0xa258fd
    cIChoreoQueue *GetActive(int32_t index, int32_t list) override;      // 9: 0xa258fd
    void Activate(cIChoreoQueue *queue, int32_t list) override;          // 10: 0xa256b7
    void Deactivate(cIChoreoQueue *queue, int32_t list) override;        // 11: 0xa25760
    void Flush() override;                                               // 12: 0xa25b20
    nGZSceneGraph::cISceneNode *GetSceneNode() override;                 // 13: 0xa25e40
    cIAnimTimer *Timer() override;                                       // 14: 0x25b800 (folded getter)
    int32_t IndexOfQueue(cIChoreoQueue *queue) override;                 // 15: 0xa25a20
    int32_t QueueCount() override;                                       // 16: 0xa25ac6
    int32_t IndexOfActive(cIChoreoQueue *queue, int32_t list) override;  // 17: 0xa25a55
    int32_t ActiveCount(int32_t list) override;                          // 18: 0xa25ada

private:
    // The first queue equal to `queue` erased from `list` (a no-op without one); the game's inlined find and shift.
    static void EraseFirst(std::vector<cIChoreoQueue *> &list, cIChoreoQueue *queue);
    // `queue` appended to `list` unless it is there already.
    static void PushUnique(std::vector<cIChoreoQueue *> &list, cIChoreoQueue *queue);

    fx::CountedRef<cIAnimTimer> mTimer;                       // +0x18
    std::vector<fx::CountedRef<cIChoreoQueue>> mQueues;       // +0x1c
    std::vector<cIChoreoQueue *> mRemoved;                    // +0x28
    std::vector<cIChoreoQueue *> mActive[kListCount];         // +0x34
    std::vector<cIChoreoQueue *> mPending[kListCount];        // +0x4c
};
#pragma warning(pop)

} // namespace nGZSceneDBAnim
