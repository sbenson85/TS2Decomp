#pragma once
#include "game/owned.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "ui/cITSUIActionQueue.h"
#include "ui/cITSWinActionQueueIcon.h"

#include <cstddef>
#include <cstdint>
#include <list>

TS2_OWNED_STATIC(uint32_t, 10de538); // ui_queue

// cTSUIActionQueue (0x30 bytes; RVAs 1.18.0.187): the selected Sim's interactions on the screen in live mode, an icon
// (cTSWinActionQueueIcon) for each: the queue in a row, the sub queue in a column that starts from the row's first icon.
// Every tick it looks at the Sim's interactions anew; the icons no longer used wait in a pool.
//   +0x00 cTSUIService (the game's vtable 0xdecd6c, 7 slots)
//   +0x08 cITSUIActionQueue (0xdecd8c, 7 slots)
//
// A real class. The COM director's factory (class 0x6d3c721e) is hooked and is the only creator, so nothing reaches the
// game's own tables.
class cTSUIActionQueue : public cTSUIService, public cITSUIActionQueue {
public:
    static constexpr uint32_t kSize = 0x30;
    static constexpr uint32_t kFaceOffset = 8;
    static constexpr uint32_t kOriginalVTable = 0xdecd6c;
    static constexpr uint32_t kOriginalQueueVTable = 0xdecd8c;

    static const void *OwnVTable();
    static const void *OwnQueueVTable();

    static cITSUIActionQueue *__cdecl Create(); // 0x6c892f: the COM director's factory

    cTSUIActionQueue();                    // 0x6c8723
    ~cTSUIActionQueue() noexcept override; // 0x6c877a (deleting: slot 6, 0x6c87a2)

    // cIGZUnknown (both faces)
    bool QueryInterface(uint32_t riid, void **ppv) override; // slot 0, 0x6c919c
    uint32_t AddRef() override { return cTSUIService::AddRef(); }
    uint32_t Release() override { return cTSUIService::Release(); }

    // cTSUIService
    bool Shutdown() override;               // slot 4, 0x6c92ff
    bool OnTick(uint32_t counter) override; // slot 5, 0x6c8c6a

    // cITSUIActionQueue
    bool Add(cITSInteraction *interaction) override; // slot 3, 0x6c87c1
    void SetVisible(bool visible) override;          // slot 4, 0x6c9284
    bool IsVisible() override { return mVisible; }   // slot 5, folded 0x149cd0
    void KeepRightOf(int32_t x) override;            // slot 6, 0x6c926d

private:
    using IconRef = cRZAutoRefCount<cITSWinActionQueueIcon>;

    // 0x6c8b17: the first time, the places from the script and some icons for the pool; true.
    bool Prepare();
    // 0x6c8a1e: an icon, from the pool or a new one, that shows the interaction. False when there is none.
    bool MakeIcon(cITSInteraction *interaction, uint32_t riid, void **ppv);
    // 0x6c8972: the icon that shows the interaction, taken out of the queue when `remove`. False when there is none.
    bool FindIcon(cITSInteraction *interaction, uint32_t riid, void **ppv, bool remove);
    void RecycleIcons(); // 0x6c91e1: takes the queue's icons off the screen and into the pool
    void DestroyIcons(); // 0x6c8893: these and the pool's
    void Arrange();      // puts the queue's icons in their places

    // Both lists hold icons only, never null.
    std::list<IconRef> mIcons; // +0xc: the queue's, in its order
    std::list<IconRef> mPool;  // +0x14
    bool mPrepared = false;    // +0x1c
    bool mVisible = false;     // +0x1d
    // Where the row starts, and the room between its icons. Prepare sets them.
    // DEVIATION(init): 0x6c8723 leaves the four unset, and KeepRightOf reads the first maybe before that.
    int32_t mScriptLeft = 0; // +0x20
    int32_t mLeft = 0;       // +0x24: that, or further right for the panel
    int32_t mTop = 0;        // +0x28
    int32_t mSpacing = 0;    // +0x2c

    friend struct cTSUIActionQueueLayout;
    friend struct cTSUIActionQueueTestAccess; // the differential tests read the members
};
static_assert(sizeof(cTSUIActionQueue) == cTSUIActionQueue::kSize, "size");
struct cTSUIActionQueueLayout {
    static_assert(offsetof(cTSUIActionQueue, mIcons) == 0xc, "layout");
    static_assert(offsetof(cTSUIActionQueue, mPool) == 0x14, "layout");
    static_assert(offsetof(cTSUIActionQueue, mPrepared) == 0x1c, "layout");
    static_assert(offsetof(cTSUIActionQueue, mVisible) == 0x1d, "layout");
    static_assert(offsetof(cTSUIActionQueue, mScriptLeft) == 0x20, "layout");
    static_assert(offsetof(cTSUIActionQueue, mSpacing) == 0x2c, "layout");
};

extern "C" const uint8_t cTSUIActionQueue_Constructor; // 0x6c8723
extern "C" const uint8_t cTSUIActionQueue_Destructor;  // 0x6c877a

extern "C" const OwnedVTable ts2_cTSUIActionQueue_vftable;
extern "C" const OwnedVTable ts2_cTSUIActionQueue_queue_vftable;
inline const void *cTSUIActionQueue::OwnVTable() { return &ts2_cTSUIActionQueue_vftable; }
inline const void *cTSUIActionQueue::OwnQueueVTable() { return &ts2_cTSUIActionQueue_queue_vftable; }
