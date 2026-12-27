// cTSWinProcThumbnail (src/ui/cTSWinProcThumbnail.h).
#include "ui/cTSWinProcThumbnail.h"

#include "gz/PadSlots.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZWin.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesE.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSHoverProxyFilter.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIServiceManager.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcThumbnail_vftable=??_7cTSWinProcThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcThumbnail_thumb_vftable=??_7cTSWinProcThumbnail@@6BcITSWinProcThumbnail@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcThumbnail_msg_vftable=??_7cTSWinProcThumbnail@@6BcIGZMessageTarget2@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcThumbnail_Constructor=??0cTSWinProcThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcThumbnail_Destructor=??1cTSWinProcThumbnail@@UAE@XZ")

namespace {

// Typed caller view for cITSUIThumbnailService covering the four slots called by cTSWinProcThumbnail::RefreshThumbnail
// (0x75eb0f). Slot indices and argument counts match cTSUIThumbnailService's vtable (1.18.0.187).
class cITSUIThumbnailServicePortalView : public padslots::PadAfter<cIGZUnknown, 7> {
public:
    // slot 10 (0x72a258, ret 0x1c): fetches/renders portal object thumbnail.
    virtual bool GetPortalThumbnail(cITSObjectSelector *source, uint32_t width, uint32_t height, uint32_t iid,
                                    void **out, uint8_t secondaryFlag, uint8_t smallIcon) = 0;
};

class cITSUIThumbnailServiceShadowView : public padslots::PadAfter<cITSUIThumbnailServicePortalView, 11> {
public:
    // slot 22 (0x729e4c, ret 0x24): fetches/renders portal shadow thumbnail.
    virtual bool GetShadowThumbnail(cITSObjectSelector *source, uint32_t width, uint32_t height, int32_t offsetX,
                                    int32_t offsetY, uint32_t iid, void **out, uint8_t secondaryFlag,
                                    uint8_t smallIcon) = 0;
};

class cITSUIThumbnailServiceRenderView : public padslots::PadAfter<cITSUIThumbnailServiceShadowView, 6> {
public:
    // slot 29 (0x7277e5, ret 0x20): renders object thumbnail from selector.
    virtual bool RenderObjectThumbnail(uint8_t *isCached, cITSObjectSelector *source, uint32_t width, uint32_t height,
                                       uint32_t iid, void **out, uint8_t one, uint32_t option) = 0;
};

class cITSUIThumbnailServiceThumbView : public padslots::PadAfter<cITSUIThumbnailServiceRenderView, 3> {
public:
    // slot 33 (0x7274bc, ret 0x20): renders thumbnail from live object instance.
    virtual bool GetObjectInstanceThumbnail(uint8_t *isCached, cIGZUnknown *object, uint32_t width, uint32_t height,
                                            uint32_t iid, void **out, uint8_t one, uint32_t option) = 0;
};

// Typed caller view for cTSObject::GetObjectInfo (slot 61, 0x530a10).
class cTSObjectInfoView : public padslots::PadAfter<cIGZUnknown, 58> {
public:
    virtual cITSObjectSelector *GetObjectInfo() = 0; // slot 61 (+0xf4)
};

// Typed caller view for cITSPerson::AsTSObject (slot 8, folded 0x512840: returns this - 0x2f0).
class cITSPersonObjectView : public padslots::PadAfter<cIGZUnknown, 5> {
public:
    virtual cTSObjectInfoView *AsTSObject() = 0; // slot 8 (+0x20)
};

cIGZWin *PublicWin(void *win)
{
    return reinterpret_cast<cIGZWin *>(win);
}

ifaces::cIGZWin *WinOf(cIGZWinBitmap *bmp)
{
    return reinterpret_cast<ifaces::cIGZWin *>(bmp->GetWindow());
}

cTSWinProcThumbnail *FromThumbFace(cITSWinProcThumbnail *face)
{
    return static_cast<cTSWinProcThumbnail *>(face);
}

cTSWinProcThumbnail *FromMsgFace(cIGZMessageTarget2 *face)
{
    return static_cast<cTSWinProcThumbnail *>(face);
}

} // namespace

// 0x75e6d8 (274 B)
cTSWinProcThumbnail::cTSWinProcThumbnail()
{
    mMessageIds.insert(kMsgObjectChanged);
}

// 0x75e7ea (243 B; deleting dtor 0x75e8e2)
cTSWinProcThumbnail::~cTSWinProcThumbnail() noexcept = default;

// 0x75eac2 (61 B; +8 thunk 0x75eaff, +12 thunk 0x75eb07)
bool cTSWinProcThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid == cITSWinProcThumbnail::kIID) {
        *ppv = static_cast<cITSWinProcThumbnail *>(this);
        AddRef();
        return true;
    }
    return cRZWinProc4::QueryInterface(riid, ppv);
}

// 0x75ea4b (119 B, +0 slot 3)
bool cTSWinProcThumbnail::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (mWindow) {
        if (auto *parent = mWindow->GetParent()) {
            if (message->id == WindowMessage::kMouseDown) {
                PostWindowMessageWords(PublicWin(parent), kMsgThumbMouseDown, mWindow->GetID(), 0, 0);
                return true;
            }
            if (message->id == WindowMessage::kMouseDownR) {
                PostWindowMessageWords(PublicWin(parent), kMsgThumbMouseDownR, mWindow->GetID(), 0, 0);
                return true;
            }
        }
    }
    return cRZWinProc4::DoWinProcMessage(window, message);
}

// 0x75efa3 (759 B, +0 slot 6)
bool cTSWinProcThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mMessageIds.AddNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mWindow.Assign(window);
    if (!mWindow) return false;

    cTSUIPropertyTable props;
    if (props.LoadFromChild(PublicWin(mWindow.Get()), kControlProperties)) {
        if (props.Has("kShadowOffsetX")) {
            mShadowOffsetX = static_cast<int32_t>(props.GetNumber("kShadowOffsetX", false));
        }
        if (props.Has("kShadowOffsetY")) {
            mShadowOffsetY = static_cast<int32_t>(props.GetNumber("kShadowOffsetY", false));
        }
    }

    mWindow->GetChildInterfaceRecursive(kControlThumbBmp, cIGZWinBitmap::kIID, mThumbBmp.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlShadowBmp, cIGZWinBitmap::kIID, mShadowBmp.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kControlBgBmp, cIGZWinBitmap::kIID, mBgBmp.AsPPVoid());

    if (mThumbBmp) mThumbBmp->GetImage(cIGZBuffer::kIid, mThumbMask.AsPPVoid());
    if (mShadowBmp) mShadowBmp->GetImage(cIGZBuffer::kIid, mShadowMask.AsPPVoid());
    if (mBgBmp) mBgBmp->GetImage(cIGZBuffer::kIid, mBgMask.AsPPVoid());

    if (mBgBmp) {
        cRZAutoRefCount<cIGZBuffer> bgBuf;
        cIGZCOM *com = GZCOM();
        if (static_cast<uint8_t>(com->GetClassObject(kClassIdGZBuffer, cIGZBuffer::kIid, bgBuf.AsPPVoid())) != 0) {
            if (mBgMask) {
                const cGZColorType colorType = mBgMask->GetNativeColorType();
                bgBuf->Init(mBgMask->GetWidth(), mBgMask->GetHeight(), colorType.format, colorType.bits);
            } else {
                auto *bgWin = WinOf(mBgBmp.Get());
                const uint32_t width = static_cast<uint32_t>(bgWin->GetWidth());
                const uint32_t height = static_cast<uint32_t>(bgWin->GetHeight());
                bgBuf->Init(width, height, 9, ColorFormatBits(9));
            }
            // Original passes the cIGZBuffer pointer directly to cIGZWinBitmap::SetImage (slot 4).
            mBgBmp->SetImage(reinterpret_cast<cIGZLegacyImage *>(bgBuf.Get()));
        }
    }

    cRZAutoRefCount<cTSHoverProxyFilter> filter(new cTSHoverProxyFilter(PublicWin(mWindow.Get())));
    if (filter) {
        mWindow->AddMessageHook(filter.Get());
    }
    return true;
}

// 0x75f29a (115 B, +0 slot 7)
bool cTSWinProcThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mMessageIds.RemoveNotifications(static_cast<cIGZMessageTarget2 *>(this), nullptr);
    mWindow.Assign(nullptr);
    mObject.Assign(nullptr);
    mObjectInfo.Assign(nullptr);
    mThumbBmp.Assign(nullptr);
    mThumbMask.Assign(nullptr);
    mShadowBmp.Assign(nullptr);
    mShadowMask.Assign(nullptr);
    mBgBmp.Assign(nullptr);
    mBgMask.Assign(nullptr);
    return true;
}

// 0x75e901 (127 B, +8 slot 4)
bool cTSWinProcThumbnail::AttachToChild(cIGZWin *parent, uint32_t childId)
{
    if (!parent) return false;
    cRZAutoRefCount<cIGZWinGen> child;
    if (!parent->GetChildInterfaceRecursive(childId, cIGZWinGen::kIID, child.AsPPVoid())) {
        return false;
    }
    return child->SetWinProc(this);
}

// 0x75eedb (67 B, +8 slot 6)
bool cTSWinProcThumbnail::SetObject(cIGZUnknown *object)
{
    cITSObjectSelector *info = nullptr;
    if (object) {
        mObject.Assign(object);
        info = static_cast<cTSObjectInfoView *>(object)->GetObjectInfo();
    } else {
        mObject.Assign(nullptr);
    }
    mObjectInfo.Assign(info);
    return RefreshThumbnail();
}

// 0x75ef1e (37 B, +8 slot 7)
bool cTSWinProcThumbnail::SetObjectInfo(cITSObjectSelector *info)
{
    mObject.Assign(nullptr);
    mObjectInfo.Assign(info);
    return RefreshThumbnail();
}

// 0x75ef43 (75 B, +8 slot 8)
bool cTSWinProcThumbnail::SetImageKey(cIGZUnknown *person)
{
    cITSObjectSelector *info = nullptr;
    mObject.Assign(nullptr);
    if (person) {
        // Calls cITSPerson slot 8 (0x512840 in original: this - 0x2f0) to get the cTSObject face.
        cTSObjectInfoView *obj = static_cast<cITSPersonObjectView *>(person)->AsTSObject();
        info = obj->GetObjectInfo();
    }
    mObjectInfo.Assign(info);
    return RefreshThumbnail();
}

// 0x75ee1f (178 B, +8 slot 9)
bool cTSWinProcThumbnail::UpdateThumbnail(const uint32_t *color)
{
    if (mBgBmp && *color != mBgColor) {
        mBgColor = *color;
        cRZAutoRefCount<cIGZBuffer> buf;
        if (mBgBmp->GetImage(cIGZBuffer::kIid, buf.AsPPVoid())) {
            if (buf->Lock(kLockFlagsReadWrite)) {
                buf->Fill(mBgColor, nullptr);
                buf->Unlock(kLockFlagsReadWrite);
            }
            if (mBgMask) {
                ui_image::ApplyAlphaMask(mBgMask.Get(), buf.Get());
            }
            WinOf(mBgBmp.Get())->Invalidate();
        }
    }
    return false;
}

// 0x75ef8e (18 B, +8 slot 12)
void cTSWinProcThumbnail::SetCaption(const cIGZString *text)
{
    if (mWindow) {
        mWindow->SetCaption(const_cast<cIGZString *>(text));
    }
}

// 0x75e980 (203 B, +12 slot 3)
bool cTSWinProcThumbnail::DoMessage(void *message)
{
    if (!IsWindowVisibleInHierarchy(PublicWin(mWindow.Get())) || !message) {
        return false;
    }
    cRZAutoRefCount<cIGZMessage2Standard> msg;
    if (!static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, msg.AsPPVoid())) {
        return false;
    }
    if (msg->GetType() != kMsgObjectChanged) {
        return false;
    }
    if (mObjectInfo) {
        const uint32_t kind = msg->GetData1();
        if (kind == kDirtyKindPrimary || kind == kDirtyKindSecondary) {
            const uint32_t objGuid = static_cast<uint32_t>(mObjectInfo->GetGUID());
            if (msg->GetData2() == objGuid) {
                RefreshThumbnail();
            }
        }
    }
    return true;
}

// 0x75eb0f (784 B)
bool cTSWinProcThumbnail::RefreshThumbnail()
{
    bool updated = false;
    if (!GetUIServiceManager()) return false;
    auto *thumbSvc = reinterpret_cast<cITSUIThumbnailServiceThumbView *>(GetUIServiceManager()->GetService3());
    if (!thumbSvc) return false;

    if (mThumbBmp) {
        uint8_t isCached = 0;
        uint32_t width = 0;
        uint32_t height = 0;
        if (mThumbMask) {
            width = mThumbMask->GetWidth();
            height = mThumbMask->GetHeight();
        } else {
            width = static_cast<uint32_t>(WinOf(mThumbBmp.Get())->GetWidth());
            height = static_cast<uint32_t>(WinOf(mThumbBmp.Get())->GetHeight());
        }

        cRZAutoRefCount<cIGZBuffer> buf;
        if (mObjectInfo && mObjectInfo->IsPortalType()) {
            thumbSvc->GetPortalThumbnail(mObjectInfo.Get(), width, height, cIGZBuffer::kIid, buf.AsPPVoid(),
                                         mUsesCache ? 1u : 0u, mUseSmallIcon ? 1u : 0u);
        } else if (mObject) {
            thumbSvc->GetObjectInstanceThumbnail(&isCached, mObject.Get(), width, height, cIGZBuffer::kIid,
                                                 buf.AsPPVoid(), 1u, 0u);
        } else if (mObjectInfo) {
            thumbSvc->RenderObjectThumbnail(&isCached, mObjectInfo.Get(), width, height, cIGZBuffer::kIid,
                                            buf.AsPPVoid(), 1u, 0u);
        }

        if (buf) {
            if (mThumbMask) ui_image::ApplyAlphaMask(mThumbMask.Get(), buf.Get());
            // Original passes the cIGZBuffer pointer directly to cIGZWinBitmap::SetImage (slot 4).
            mThumbBmp->SetImage(reinterpret_cast<cIGZLegacyImage *>(buf.Get()));
            WinOf(mThumbBmp.Get())->SetVisible(1);
            WinOf(mThumbBmp.Get())->Invalidate();
            WinOf(mThumbBmp.Get())->SetFlag(kFlagLoading, isCached == 0 ? 1u : 0u);
            updated = true;
        } else {
            WinOf(mThumbBmp.Get())->Hide();
        }
    }

    if (mShadowBmp) {
        uint32_t width = 0;
        uint32_t height = 0;
        if (mShadowMask) {
            width = mShadowMask->GetWidth();
            height = mShadowMask->GetHeight();
        } else {
            width = static_cast<uint32_t>(WinOf(mShadowBmp.Get())->GetWidth());
            height = static_cast<uint32_t>(WinOf(mShadowBmp.Get())->GetHeight());
        }

        cRZAutoRefCount<cIGZBuffer> shadowBuf;
        if (mObjectInfo && mObjectInfo->IsPortalType()) {
            thumbSvc->GetShadowThumbnail(mObjectInfo.Get(), width, height, mShadowOffsetX, mShadowOffsetY,
                                         cIGZBuffer::kIid, shadowBuf.AsPPVoid(), mUsesCache ? 1u : 0u,
                                         mUseSmallIcon ? 1u : 0u);
        }

        if (shadowBuf) {
            if (mShadowMask) ui_image::ApplyAlphaMask(mShadowMask.Get(), shadowBuf.Get());
            // Original passes the cIGZBuffer pointer directly to cIGZWinBitmap::SetImage (slot 4).
            mShadowBmp->SetImage(reinterpret_cast<cIGZLegacyImage *>(shadowBuf.Get()));
            WinOf(mShadowBmp.Get())->SetVisible(1);
            WinOf(mShadowBmp.Get())->Invalidate();
        } else {
            WinOf(mShadowBmp.Get())->Hide();
        }
    }
    return updated;
}

cTSWinProcThumbnail *__fastcall cTSWinProcThumbnailAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcThumbnail::~cTSWinProcThumbnail();
    if (flags & 1u) ::operator delete(self, Self::kSize);
    return self;
}

bool __fastcall cTSWinProcThumbnailAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->cTSWinProcThumbnail::QueryInterface(riid, ppv);
}

bool __fastcall cTSWinProcThumbnailAdapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                                              WindowMessage *message)
{
    return self->cTSWinProcThumbnail::DoWinProcMessage(window, message);
}

bool __fastcall cTSWinProcThumbnailAdapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                                           WindowMessage *message)
{
    return self->cTSWinProcThumbnail::OnGenMessage5(window, message);
}

bool __fastcall cTSWinProcThumbnailAdapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                                           WindowMessage *message)
{
    return self->cTSWinProcThumbnail::OnGenMessage6(window, message);
}

bool __fastcall cTSWinProcThumbnailAdapters::RefreshThumbnail(Self *self, void *)
{
    return self->cTSWinProcThumbnail::RefreshThumbnail();
}

bool __fastcall cTSWinProcThumbnailAdapters::AttachToChild(ThumbFace *face, void *, cIGZWin *parent, uint32_t childId)
{
    return FromThumbFace(face)->cTSWinProcThumbnail::AttachToChild(parent, childId);
}

bool __fastcall cTSWinProcThumbnailAdapters::SetObject(ThumbFace *face, void *, cIGZUnknown *object)
{
    return FromThumbFace(face)->cTSWinProcThumbnail::SetObject(object);
}

bool __fastcall cTSWinProcThumbnailAdapters::SetObjectInfo(ThumbFace *face, void *, cITSObjectSelector *info)
{
    return FromThumbFace(face)->cTSWinProcThumbnail::SetObjectInfo(info);
}

bool __fastcall cTSWinProcThumbnailAdapters::SetImageKey(ThumbFace *face, void *, cIGZUnknown *person)
{
    return FromThumbFace(face)->cTSWinProcThumbnail::SetImageKey(person);
}

bool __fastcall cTSWinProcThumbnailAdapters::UpdateThumbnail(ThumbFace *face, void *, const uint32_t *color)
{
    return FromThumbFace(face)->cTSWinProcThumbnail::UpdateThumbnail(color);
}

void __fastcall cTSWinProcThumbnailAdapters::SetUsesCache(ThumbFace *face, void *, uint32_t on)
{
    FromThumbFace(face)->cTSWinProcThumbnail::SetUsesCache((on & 0xffu) != 0);
}

void __fastcall cTSWinProcThumbnailAdapters::SetCaption(ThumbFace *face, void *, const cIGZString *text)
{
    FromThumbFace(face)->cTSWinProcThumbnail::SetCaption(text);
}

bool __fastcall cTSWinProcThumbnailAdapters::DoMessage(MsgFace *face, void *, void *message)
{
    return FromMsgFace(face)->cTSWinProcThumbnail::DoMessage(message);
}
