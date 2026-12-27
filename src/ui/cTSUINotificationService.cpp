#include "ui/cTSUINotificationService.h"

#include <new>

#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "ui/cTSUINotificationQueue.h"
#include "ui/cTSWinNotification.h"

#pragma comment(linker, "/alternatename:_ts2_cTSUINotificationService_vftable=??_7cTSUINotificationService@@6BcTSUIService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUINotificationService_service_vftable=??_7cTSUINotificationService@@6BcITSUINotificationService@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSUINotificationService_msg_vftable=??_7cTSUINotificationService@@6BcIGZMessageTarget2@@@")

namespace {

cTSUINotificationService *FromServiceFace(void *face)
{
    return static_cast<cTSUINotificationService *>(static_cast<cITSUINotificationService *>(face));
}

cTSUINotificationService *FromMessageFace(void *face)
{
    return static_cast<cTSUINotificationService *>(static_cast<cIGZMessageTarget2 *>(face));
}

} // namespace

// 0x6c22cc
cTSUINotificationService::cTSUINotificationService()
{
    mMessageIds.insert(kMsgSetPaused);
    mMessageIds.insert(kMsgClearA);
    mMessageIds.insert(kMsgClearB);
    mMessageIds.insert(kMsgClearC);
}

// 0x6c235f
cTSUINotificationService::~cTSUINotificationService() noexcept = default;

// 0x6c249b
cITSUINotificationService *__cdecl cTSUINotificationService::Create() { return new cTSUINotificationService; }

// 0x6c262e
bool cTSUINotificationService::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSUINotificationService::kIid) {
        *ppv = static_cast<cITSUINotificationService *>(this);
        AddRef();
        return true;
    }
    return cTSUIService::QueryInterface(riid, ppv);
}

// 0x6c24de
bool cTSUINotificationService::Init()
{
    cIGZCOM *com = GZCOM();
    mStrategy.Assign(nullptr);
    if (com->GetClassObject(cITSUINotificationQueue::kClassId, cITSUINotificationPresentationStrategy::kIid,
                            mStrategy.AsPPVoid())) {
        mStrategy->Start();
    }
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

// 0x6c281e
bool cTSUINotificationService::Shutdown()
{
    if (mStrategy) {
        mStrategy->Stop();
        mStrategy.Assign(nullptr);
    }
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    return true;
}

// 0x6c261d
bool cTSUINotificationService::OnTick(uint32_t)
{
    if (mStrategy) mStrategy->Update();
    return true;
}

// 0x6c2755
int16_t cTSUINotificationService::CreateTextNotification(uint32_t layoutId, const cIGZString *text, void *info,
                                                         uint32_t objectId)
{
    if (!mStrategy) return -1;
    cRZAutoRefCount<cITSWinTextNotification> textWin;
    cIGZCOM *com = GZCOM();
    if (com->GetClassObject(cITSWinTextNotification::kClassId, cITSWinTextNotification::kIid, textWin.AsPPVoid()) &&
        textWin->LoadLayout(layoutId) && textWin->SetContent(text, info, objectId)) {
        return static_cast<int16_t>(mStrategy->AddNotification(textWin->AsNotification()));
    }
    return -1;
}

// 0x6c2534
bool cTSUINotificationService::UpdateTextNotification(uint16_t id, const cIGZString *text, void *info,
                                                      uint32_t objectId, bool append)
{
    if (!mStrategy) return false;
    cITSWinNotification *notif = mStrategy->FindNotification(id);
    if (!notif) return false;
    cRZAutoRefCount<cITSWinTextNotification> textWin;
    if (!notif->QueryInterface(cITSWinTextNotification::kIid, textWin.AsPPVoid())) return false;
    cRZString combined;
    if (append) textWin->GetText(&combined);
    combined.Append(*text);
    if (textWin->SetContent(&combined, info, objectId)) {
        mStrategy->Acknowledge(id);
        return true;
    }
    return false;
}

// 0x6c2688
bool cTSUINotificationService::SetNotificationPair(uint16_t id, uint32_t first, uint32_t second)
{
    if (!mStrategy) return false;
    cITSWinNotification *notif = mStrategy->FindNotification(id);
    if (!notif) return false;
    notif->SetPair(first, second);
    return true;
}

// 0x6c26fd
bool cTSUINotificationService::SetNotificationTimeout(uint16_t id, uint32_t timeout)
{
    if (!mStrategy) return false;
    cITSWinNotification *notif = mStrategy->FindNotification(id);
    if (!notif) return false;
    if (notif->GetTimeout() != timeout) {
        notif->SetTimeout(timeout);
        mStrategy->Acknowledge(id);
    }
    return true;
}

// 0x6c26b4
bool cTSUINotificationService::SetNotificationPriority(uint16_t id, uint32_t priority)
{
    if (!mStrategy) return false;
    cITSWinNotification *notif = mStrategy->FindNotification(id);
    if (!notif) return false;
    if (notif->GetUserValue() != priority) {
        notif->SetUserValue(priority);
        mStrategy->Acknowledge(id);
    }
    return true;
}

// 0x6c248a
bool cTSUINotificationService::DismissNotification(uint16_t id)
{
    if (!mStrategy) return false;
    return mStrategy->Dismiss(id);
}

// 0x6c267b
void cTSUINotificationService::ClearNotifications()
{
    if (mStrategy) mStrategy->Clear();
}

// 0x6c2746
void cTSUINotificationService::SetNotificationsVisible(bool visible)
{
    if (mStrategy) mStrategy->SetVisible(visible);
}

// 0x6c23d0
bool cTSUINotificationService::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> stdMsg;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, stdMsg.AsPPVoid())) {
        return false;
    }
    switch (stdMsg->GetType()) {
    case kMsgClearA:
    case kMsgClearB:
    case kMsgClearC:
        ClearNotifications();
        return true;
    case kMsgSetPaused:
        if (mStrategy) mStrategy->SetFlags(1u, stdMsg->GetData1() == 0);
        return true;
    default:
        return false;
    }
}

namespace cTSUINotificationServiceAdapters {

void *__fastcall Construct(void *self, void *) { return ::new (self) cTSUINotificationService(); }

void __fastcall Destruct(void *self, void *)
{
    static_cast<cTSUINotificationService *>(self)->cTSUINotificationService::~cTSUINotificationService();
}

cTSUINotificationService *__fastcall DeletingDestruct(void *self, void *, uint32_t flags)
{
    auto *service = static_cast<cTSUINotificationService *>(self);
    service->cTSUINotificationService::~cTSUINotificationService();
    if (flags & 1) ::operator delete(service, cTSUINotificationService::kSize);
    return service;
}

bool __fastcall QueryInterface(void *self, void *, uint32_t riid, void **ppv)
{
    return static_cast<cTSUINotificationService *>(self)->cTSUINotificationService::QueryInterface(riid, ppv);
}

bool __fastcall Init(void *self, void *)
{
    return static_cast<cTSUINotificationService *>(self)->cTSUINotificationService::Init();
}

bool __fastcall Shutdown(void *self, void *)
{
    return static_cast<cTSUINotificationService *>(self)->cTSUINotificationService::Shutdown();
}

bool __fastcall OnTick(void *self, void *, uint32_t counter)
{
    return static_cast<cTSUINotificationService *>(self)->cTSUINotificationService::OnTick(counter);
}

int16_t __fastcall CreateTextNotification(void *face, void *, uint32_t layoutId, const cIGZString *text, void *info,
                                          uint32_t objectId)
{
    return FromServiceFace(face)->cTSUINotificationService::CreateTextNotification(layoutId, text, info, objectId);
}

bool __fastcall UpdateTextNotification(void *face, void *, uint16_t id, const cIGZString *text, void *info,
                                       uint32_t objectId, uint32_t append)
{
    return FromServiceFace(face)->cTSUINotificationService::UpdateTextNotification(id, text, info, objectId,
                                                                                   (append & 0xff) != 0);
}

bool __fastcall SetNotificationPair(void *face, void *, uint16_t id, uint32_t first, uint32_t second)
{
    return FromServiceFace(face)->cTSUINotificationService::SetNotificationPair(id, first, second);
}

bool __fastcall SetNotificationTimeout(void *face, void *, uint16_t id, uint32_t timeout)
{
    return FromServiceFace(face)->cTSUINotificationService::SetNotificationTimeout(id, timeout);
}

bool __fastcall SetNotificationPriority(void *face, void *, uint16_t id, uint32_t priority)
{
    return FromServiceFace(face)->cTSUINotificationService::SetNotificationPriority(id, priority);
}

bool __fastcall DismissNotification(void *face, void *, uint16_t id)
{
    return FromServiceFace(face)->cTSUINotificationService::DismissNotification(id);
}

void __fastcall ClearNotifications(void *face, void *)
{
    FromServiceFace(face)->cTSUINotificationService::ClearNotifications();
}

void __fastcall SetNotificationsVisible(void *face, void *, uint32_t visible)
{
    FromServiceFace(face)->cTSUINotificationService::SetNotificationsVisible((visible & 0xff) != 0);
}

bool __fastcall DoMessage(void *face, void *, void *message)
{
    return FromMessageFace(face)->cTSUINotificationService::DoMessage(message);
}

} // namespace cTSUINotificationServiceAdapters
