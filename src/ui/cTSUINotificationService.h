#pragma once
#include <cstddef>
#include <cstdint>

#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "rz/MessageIdSet.h"
#include "ts/cTSFamilyRelationshipArray.h" // cRZAutoRefCount
#include "ui/cTSUINotificationPresentationStrategy.h"
#include "ui/cTSWinTextNotification.h"

class cIGZString;
class cITSWinNotification;

// Public service interface for UI notifications (iid 0x4bc50829, vtable 0xdec8fc, 12 slots).
class cITSUINotificationService : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x4bc50829;

    // eax-width: 0x6c2755 sets `or eax, -1` on failure and `mov ax, si` on success (16-bit id / -1 sentinel).
    virtual int16_t CreateTextNotification(uint32_t layoutId, const cIGZString *text, void *info,
                                           uint32_t objectId) = 0; // 3 (0x6c2755)
    virtual bool UpdateTextNotification(uint16_t id, const cIGZString *text, void *info, uint32_t objectId,
                                        bool append) = 0;          // 4 (0x6c2534)
    virtual bool SetNotificationPair(uint16_t id, uint32_t first, uint32_t second) = 0; // 5 (0x6c2688)
    virtual bool SetNotificationTimeout(uint16_t id, uint32_t timeout) = 0;             // 6 (0x6c26fd)
    virtual bool SetNotificationPriority(uint16_t id, uint32_t priority) = 0;           // 7 (0x6c26b4)
    virtual bool DismissNotification(uint16_t id) = 0;                                  // 8 (0x6c248a)
    virtual void ClearNotifications() = 0;                                              // 9 (0x6c267b)
    virtual void SetNotificationsVisible(bool visible) = 0;                             // 10 (0x6c2746)
    virtual cITSUINotificationPresentationStrategy *GetStrategy() = 0;                  // 11 (folded 0x46390)
};

// cTSUINotificationService (0x1c bytes; RVAs 1.18.0.187): owns the active presentation strategy (normally
// cTSUINotificationQueue, class 0xbcdeca5), forwards notification CRUD calls to it, and listens to pause/clear
// framework messages.
// Faces (RTTI order): cTSUIService at +0 (vtable 0xdec8dc, 7 slots), cITSUINotificationService at +8 (vtable
// 0xdec8fc, 12 slots), cIGZMessageTarget2 at +0xc (vtable 0xdec930, 4 slots).
class cTSUINotificationService : public cTSUIService, public cITSUINotificationService, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x1c;
    static constexpr uint32_t kServiceFaceOffset = 0x08;
    static constexpr uint32_t kMessageTargetOffset = 0x0c;
    static constexpr uint32_t kOriginalVTable = 0xdec8dc;
    static constexpr uint32_t kOriginalServiceVTable = 0xdec8fc;
    static constexpr uint32_t kOriginalMessageTargetVTable = 0xdec930;

    static constexpr uint32_t kMsgSetPaused = 0xcbccdece;
    static constexpr uint32_t kMsgClearA = 0xcdafda21;
    static constexpr uint32_t kMsgClearB = 0x000000b5;
    static constexpr uint32_t kMsgClearC = 0x000000cc;

    static const void *OwnVTable();              // +0 (0xdec8dc)
    static const void *OwnServiceVTable();       // +8 (0xdec8fc)
    static const void *OwnMessageTargetVTable(); // +0xc (0xdec930)

    cTSUINotificationService();           // 0x6c22cc
    ~cTSUINotificationService() noexcept override; // 0x6c235f (deleting: slot 6, 0x6c23b1)
    cTSUINotificationService(const cTSUINotificationService &) = delete;
    cTSUINotificationService &operator=(const cTSUINotificationService &) = delete;

    static cITSUINotificationService *__cdecl Create(); // 0x6c249b: the COM director's factory (class 0x4bc50824)

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **ppv) override; // 0, 0x6c262e (thunks 0x6c266b, 0x6c2673)
    uint32_t AddRef() override { return cTSUIService::AddRef(); }   // 1
    uint32_t Release() override { return cTSUIService::Release(); } // 2

    // cTSUIService
    bool Init() override;                   // 3, 0x6c24de
    bool Shutdown() override;               // 4, 0x6c281e
    bool OnTick(uint32_t counter) override; // 5, 0x6c261d

    // cITSUINotificationService (+8)
    int16_t CreateTextNotification(uint32_t layoutId, const cIGZString *text, void *info,
                                   uint32_t objectId) override; // 3, 0x6c2755
    bool UpdateTextNotification(uint16_t id, const cIGZString *text, void *info, uint32_t objectId,
                                bool append) override;          // 4, 0x6c2534
    bool SetNotificationPair(uint16_t id, uint32_t first, uint32_t second) override; // 5, 0x6c2688
    bool SetNotificationTimeout(uint16_t id, uint32_t timeout) override;             // 6, 0x6c26fd
    bool SetNotificationPriority(uint16_t id, uint32_t priority) override;           // 7, 0x6c26b4
    bool DismissNotification(uint16_t id) override;                                  // 8, 0x6c248a
    void ClearNotifications() override;                                              // 9, 0x6c267b
    void SetNotificationsVisible(bool visible) override;                             // 10, 0x6c2746
    cITSUINotificationPresentationStrategy *GetStrategy() override { return mStrategy.Get(); } // 11 (0x46390)

    // cIGZMessageTarget2 (+0xc)
    bool DoMessage(void *message) override; // 3, 0x6c23d0

    cRZAutoRefCount<cITSUINotificationPresentationStrategy> mStrategy; // +0x10
    MessageIdSet mMessageIds;                                          // +0x14
};
static_assert(offsetof(cTSUINotificationService, mStrategy) == 0x10);
static_assert(offsetof(cTSUINotificationService, mMessageIds) == 0x14);
static_assert(sizeof(cTSUINotificationService) == cTSUINotificationService::kSize);

namespace cTSUINotificationServiceAdapters {
void *__fastcall Construct(void *self, void *);                                                // 0x6c22cc
void __fastcall Destruct(void *self, void *);                                                  // 0x6c235f
cTSUINotificationService *__fastcall DeletingDestruct(void *self, void *, uint32_t flags);     // 0x6c23b1
bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv);                 // 0x6c262e
bool __fastcall Init(void *self, void *);                                                      // 0x6c24de
bool __fastcall Shutdown(void *self, void *);                                                  // 0x6c281e
bool __fastcall OnTick(void *self, void *, uint32_t counter);                                  // 0x6c261d
// eax-width: 0x6c2755 sets `or eax, -1` on failure and `mov ax, si` on success (16-bit id / -1 sentinel).
int16_t __fastcall CreateTextNotification(void *face, void *, uint32_t layoutId, const cIGZString *text, void *info,
                                          uint32_t objectId);                                  // 0x6c2755
bool __fastcall UpdateTextNotification(void *face, void *, uint16_t id, const cIGZString *text, void *info,
                                       uint32_t objectId, uint32_t append);                    // 0x6c2534
bool __fastcall SetNotificationPair(void *face, void *, uint16_t id, uint32_t first, uint32_t second); // 0x6c2688
bool __fastcall SetNotificationTimeout(void *face, void *, uint16_t id, uint32_t timeout);     // 0x6c26fd
bool __fastcall SetNotificationPriority(void *face, void *, uint16_t id, uint32_t priority);   // 0x6c26b4
bool __fastcall DismissNotification(void *face, void *, uint16_t id);                          // 0x6c248a
void __fastcall ClearNotifications(void *face, void *);                                        // 0x6c267b
void __fastcall SetNotificationsVisible(void *face, void *, uint32_t visible);                 // 0x6c2746
bool __fastcall DoMessage(void *face, void *, void *message);                                    // 0x6c23d0
} // namespace cTSUINotificationServiceAdapters

extern "C" const OwnedVTable ts2_cTSUINotificationService_vftable;
extern "C" const OwnedVTable ts2_cTSUINotificationService_service_vftable;
extern "C" const OwnedVTable ts2_cTSUINotificationService_msg_vftable;
inline const void *cTSUINotificationService::OwnVTable() { return &ts2_cTSUINotificationService_vftable; }
inline const void *cTSUINotificationService::OwnServiceVTable() { return &ts2_cTSUINotificationService_service_vftable; }
inline const void *cTSUINotificationService::OwnMessageTargetVTable() { return &ts2_cTSUINotificationService_msg_vftable; }
