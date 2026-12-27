#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZUnknown.h"

class cITSWinNotification;

// The face a notification queue presents its windows through (iid 0xabcde447, vtable 0xdfeddc, 15 slots including the
// deleting destructor). The base class below does nothing with any of it; cTSUINotificationQueue overrides the lot.
class cITSUINotificationPresentationStrategy : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xabcde447;

    virtual bool Start() = 0;                                              // 3 (folded 0x144910)
    virtual void Update() = 0;                                             // 4 (folded 0x140fe0)
    virtual bool Stop() = 0;                                               // 5 (folded 0x144910)
    virtual void SetFlags(uint32_t mask, bool on) = 0;                     // 6 (folded 0x629fbf)
    virtual bool HasFlags(uint32_t mask) = 0;                              // 7 (folded 0x6298ff)
    virtual int32_t AddNotification(cITSWinNotification *notification) = 0; // 8 (folded 0x1b8091)
    virtual bool Dismiss(uint16_t id) = 0;                                 // 9 (folded 0x18a7a0)
    virtual cITSWinNotification *FindNotification(uint16_t id) = 0;        // 10 (0x12e40)
    virtual void Acknowledge(uint16_t id) = 0;                             // 11 (folded 0x300a0)
    virtual void Clear() = 0;                                              // 12 (folded 0x140fe0)
    virtual void SetVisible(bool visible) = 0;                             // 13 (folded 0x300a0)
};

// cTSUINotificationPresentationStrategy: the do-nothing base of the notification queue (cTSUINotificationQueue's
// constructor runs ours, 0x7acd01, and its destructor 0x7acd19). It holds a reference count that starts at 0 (the first
// AddRef makes it 1), a set of flag bits and the visible switch. RVAs are 1.18.0.187.
class cTSUINotificationPresentationStrategy : public cITSUINotificationPresentationStrategy {
public:
    static constexpr uint32_t kSize = 0x10;

    static const void *OwnVTable(); // +0 (0xdfeddc)

    cTSUINotificationPresentationStrategy();                              // 0x7acd01
    virtual ~cTSUINotificationPresentationStrategy() noexcept = default; // 0x7acd19 (deleting: slot 14, 0x7acd20)
    cTSUINotificationPresentationStrategy(const cTSUINotificationPresentationStrategy &) = delete;
    cTSUINotificationPresentationStrategy &operator=(const cTSUINotificationPresentationStrategy &) = delete;

    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x7acd3f
    uint32_t AddRef() override { return ++mRefCount; }        // 1 (folded 0x148fb0)
    uint32_t Release() override;                              // 2 (folded 0x7acd61)

    bool Start() override { return true; }                    // 3 (folded 0x144910)
    void Update() override {}                                 // 4 (folded 0x140fe0)
    bool Stop() override { return true; }                     // 5 (folded 0x144910)
    void SetFlags(uint32_t mask, bool on) override            // 6 (folded 0x629fbf)
    {
        mFlags = on ? (mFlags | mask) : (mFlags & ~mask);
    }
    bool HasFlags(uint32_t mask) override { return (mFlags & mask) != 0; } // 7 (folded 0x6298ff)
    int32_t AddNotification(cITSWinNotification *) override { return -1; } // 8 (folded 0x1b8091)
    bool Dismiss(uint16_t) override { return false; }                     // 9 (folded 0x18a7a0)
    cITSWinNotification *FindNotification(uint16_t) override { return nullptr; } // 10 (0x12e40)
    void Acknowledge(uint16_t) override {}                                // 11 (folded 0x300a0)
    void Clear() override {}                                              // 12 (folded 0x140fe0)
    void SetVisible(bool) override {}                                     // 13 (folded 0x300a0)

protected:
    uint32_t mRefCount; // +4
    uint32_t mFlags;    // +8
    bool mVisible;      // +0xC
};
static_assert(sizeof(cTSUINotificationPresentationStrategy) == cTSUINotificationPresentationStrategy::kSize);

// The game's cTSUINotificationQueue (not ported yet) derives from this class: its constructor and destructor call ours at
// 0x7acd01 / 0x7acd19 and its query-interface slot calls 0x7acd3f, so these adapters stand in for them until it is ported.
namespace cTSUINotificationPresentationStrategyAdapters {
void *__fastcall Construct(void *self, void *);                                // 0x7acd01
void __fastcall Destruct(void *self, void *);                                  // 0x7acd19
bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv); // 0x7acd3f
} // namespace cTSUINotificationPresentationStrategyAdapters

extern "C" const OwnedVTable ts2_cTSUINotificationPresentationStrategy_vftable;
inline const void *cTSUINotificationPresentationStrategy::OwnVTable()
{
    return &ts2_cTSUINotificationPresentationStrategy_vftable;
}
