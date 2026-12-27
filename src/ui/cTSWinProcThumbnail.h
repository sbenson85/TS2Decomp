#pragma once
#include "game/owned.h"
#include "gz/cIGZMessageTarget2.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "rz/MessageIdSet.h"
#include "rz/cRZWinProc4.h"

#include <cstddef>
#include <cstdint>

class cIGZBuffer;
class cIGZString;
class cIGZWin;
class cIGZWinBitmap;
class cITSObjectSelector;
namespace ifaces {
class cIGZWin;
}

// Control interface at +8 of cTSWinProcThumbnail (iid 0x2d4f4421, game vtable 0xdf887c, 13 slots).
// Moved here from src/ui/cTSWinTextNotification.h when cTSWinProcThumbnail was reimplemented.
class cITSWinProcThumbnail : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x2d4f4421;

    virtual void *AsWinProc() = 0;                                         // 3 (folded 0x5bde30)
    virtual bool AttachToChild(cIGZWin *parent, uint32_t childId) = 0;     // 4 (0x75e901)
    virtual void *GetWindow() = 0;                                         // 5 (folded 0x149cf0)
    virtual bool SetObject(cIGZUnknown *object) = 0;                       // 6 (0x75eedb)
    virtual bool SetObjectInfo(cITSObjectSelector *info) = 0;              // 7 (0x75ef1e)
    virtual bool SetImageKey(cIGZUnknown *person) = 0;                     // 8 (0x75ef43)
    virtual bool UpdateThumbnail(const uint32_t *color) = 0;               // 9 (0x75ee1f)
    virtual void SetUseSmallIcon(bool smallIcon) = 0;                      // 10 (folded 0x44cfc0)
    // Whether cITSUIThumbnailService may answer from its cache (useCache of its slots 10 and 22).
    virtual void SetUsesCache(bool on) = 0;                                // 11 (0x75eed1)
    virtual void SetCaption(const cIGZString *text) = 0;                   // 12 (0x75ef8e)
};

// cTSWinProcThumbnail (0x4c bytes; RVAs 1.18.0.187): window procedure that binds a thumbnail bitmap, optional
// shadow bitmap, and background bitmap to a cTSObject or cITSObjectSelector, refreshes them through
// cTSUIThumbnailService on object-changed messages (0xc7), and forwards mouse clicks to the parent window.
//
// Faces (RTTI order):
//   +0x00 cRZWinProc4 (game vtable 0xdf8814, 25 slots)
//   +0x08 cITSWinProcThumbnail (game vtable 0xdf887c, 13 slots)
//   +0x0c cIGZMessageTarget2 (game vtable 0xdf88b4, 4 slots)
//
// Standalone shape: constructor, destructor, helper, and own virtual slots are hooked to ours. Adjustor thunks
// (0x75eaff at +8, 0x75eb07 at +12) are compiler-emitted. Folded slots (0x5bde30 AsWinProc, 0x149cf0 GetWindow,
// 0x44cfc0 SetUseSmallIcon) are overridden on our vtable and never hooked.
class cTSWinProcThumbnail : public cRZWinProc4, public cITSWinProcThumbnail, public cIGZMessageTarget2 {
public:
    static constexpr uint32_t kSize = 0x4c;
    static constexpr uint32_t kOriginalVTable = 0xdf8814;
    static constexpr uint32_t kOriginalThumbVTable = 0xdf887c;
    static constexpr uint32_t kOriginalMessageVTable = 0xdf88b4;

    static constexpr uint32_t kMsgObjectChanged = 0xc7;
    static constexpr uint32_t kDirtyKindPrimary = 0x6c27daef;
    static constexpr uint32_t kDirtyKindSecondary = 0xac2950c1;
    static constexpr uint32_t kMsgThumbMouseDown = 0x2d924258;
    static constexpr uint32_t kMsgThumbMouseDownR = 0x4d92425c;

    static constexpr uint32_t kControlThumbBmp = 1;
    static constexpr uint32_t kControlShadowBmp = 2;
    static constexpr uint32_t kControlBgBmp = 3;
    static constexpr uint32_t kControlProperties = 4;

    static constexpr uint32_t kClassIdGZBuffer = 0xc470d325;
    static constexpr uint32_t kDefaultBgColor = 0xff000000u;
    static constexpr uint32_t kLockFlagsReadWrite = 0x8001u;
    static constexpr uint32_t kFlagLoading = 0x40u;

    static const void *OwnVTable();
    static const void *OwnThumbVTable();
    static const void *OwnMessageVTable();

    cTSWinProcThumbnail();                    // 0x75e6d8
    ~cTSWinProcThumbnail() noexcept override; // 0x75e7ea (deleting dtor 0x75e8e2)

    cTSWinProcThumbnail(const cTSWinProcThumbnail &) = delete;
    cTSWinProcThumbnail &operator=(const cTSWinProcThumbnail &) = delete;

    // cIGZUnknown (all 3 faces; compiler emits +8 and +12 adjustor thunks)
    bool QueryInterface(uint32_t riid, void **ppv) override; // +0 slot 0, 0x75eac2 (thunks 0x75eaff, 0x75eb07)
    uint32_t AddRef() override { return cRZWinProc4::AddRef(); }
    uint32_t Release() override { return cRZWinProc4::Release(); }

    // cRZWinProc4 overrides (+0)
    bool DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message) override; // slot 3, 0x75ea4b
    bool OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 6, 0x75efa3
    bool OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message) override;    // slot 7, 0x75f29a

    // cITSWinProcThumbnail overrides (+8)
    void *AsWinProc() override { return static_cast<cRZWinProc4 *>(this); }          // slot 3 (folded 0x5bde30)
    bool AttachToChild(cIGZWin *parent, uint32_t childId) override;                  // slot 4, 0x75e901
    void *GetWindow() override { return mWindow.Get(); }                             // slot 5 (folded 0x149cf0)
    bool SetObject(cIGZUnknown *object) override;                                    // slot 6, 0x75eedb
    bool SetObjectInfo(cITSObjectSelector *info) override;                           // slot 7, 0x75ef1e
    bool SetImageKey(cIGZUnknown *person) override;                                  // slot 8, 0x75ef43
    bool UpdateThumbnail(const uint32_t *color) override;                            // slot 9, 0x75ee1f
    void SetUseSmallIcon(bool smallIcon) override { mUseSmallIcon = smallIcon; }     // slot 10 (folded 0x44cfc0)
    void SetUsesCache(bool on) override { mUsesCache = on; }                         // slot 11, 0x75eed1
    void SetCaption(const cIGZString *text) override;                                // slot 12, 0x75ef8e

    // cIGZMessageTarget2 overrides (+12)
    bool DoMessage(void *message) override;                                          // slot 3, 0x75e980

    // Internal helper (0x75eb0f, 784 B): renders/fetches main and shadow thumbnails into bound bitmap children.
    bool RefreshThumbnail();

    MessageIdSet mMessageIds;                        // +0x10 (subscribes to 0xc7)
    cRZAutoRefCount<ifaces::cIGZWin> mWindow;        // +0x18
    cRZAutoRefCount<cIGZWinBitmap> mThumbBmp;        // +0x1c (child 1, iid 0xc12cea13)
    cRZAutoRefCount<cIGZBuffer> mThumbMask;          // +0x20 (child 1 image, iid 0x20732180)
    cRZAutoRefCount<cIGZWinBitmap> mShadowBmp;       // +0x24 (child 2, iid 0xc12cea13)
    cRZAutoRefCount<cIGZBuffer> mShadowMask;         // +0x28 (child 2 image, iid 0x20732180)
    cRZAutoRefCount<cIGZWinBitmap> mBgBmp;           // +0x2c (child 3, iid 0xc12cea13)
    cRZAutoRefCount<cIGZBuffer> mBgMask;             // +0x30 (child 3 image, iid 0x20732180)
    cRZAutoRefCount<cIGZUnknown> mObject;            // +0x34
    cRZAutoRefCount<cITSObjectSelector> mObjectInfo; // +0x38
    uint32_t mBgColor = kDefaultBgColor;             // +0x3c
    int32_t mShadowOffsetX = 5;                      // +0x40
    int32_t mShadowOffsetY = 5;                      // +0x44
    bool mUseSmallIcon = true;                       // +0x48 (written by slot 10 SetUseSmallIcon)
    bool mUsesCache = true;                          // +0x49 (written by slot 11 SetUsesCache)
};

static_assert(sizeof(cTSWinProcThumbnail) == cTSWinProcThumbnail::kSize, "cTSWinProcThumbnail size");
static_assert(offsetof(cTSWinProcThumbnail, mMessageIds) == 0x10, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mWindow) == 0x18, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mThumbBmp) == 0x1c, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mThumbMask) == 0x20, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mShadowBmp) == 0x24, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mShadowMask) == 0x28, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mBgBmp) == 0x2c, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mBgMask) == 0x30, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mObject) == 0x34, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mObjectInfo) == 0x38, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mBgColor) == 0x3c, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mShadowOffsetX) == 0x40, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mShadowOffsetY) == 0x44, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mUseSmallIcon) == 0x48, "layout");
static_assert(offsetof(cTSWinProcThumbnail, mUsesCache) == 0x49, "layout");

extern "C" const uint8_t cTSWinProcThumbnail_Constructor; // 0x75e6d8
extern "C" const uint8_t cTSWinProcThumbnail_Destructor;  // 0x75e7ea

extern "C" const OwnedVTable ts2_cTSWinProcThumbnail_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcThumbnail_thumb_vftable;
extern "C" const OwnedVTable ts2_cTSWinProcThumbnail_msg_vftable;
inline const void *cTSWinProcThumbnail::OwnVTable() { return &ts2_cTSWinProcThumbnail_vftable; }
inline const void *cTSWinProcThumbnail::OwnThumbVTable() { return &ts2_cTSWinProcThumbnail_thumb_vftable; }
inline const void *cTSWinProcThumbnail::OwnMessageVTable() { return &ts2_cTSWinProcThumbnail_msg_vftable; }

struct cTSWinProcThumbnailAdapters {
    using Self = cTSWinProcThumbnail;
    using ThumbFace = cITSWinProcThumbnail;
    using MsgFace = cIGZMessageTarget2;

    static Self *__fastcall DeletingDestructor(Self *self, void *, uint32_t flags);                        // 0x75e8e2
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t riid, void **ppv);                  // 0x75eac2
    static bool __fastcall DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window,
                                            WindowMessage *message);                                       // 0x75ea4b
    static bool __fastcall OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                          // 0x75efa3
    static bool __fastcall OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window,
                                         WindowMessage *message);                                          // 0x75f29a
    static bool __fastcall RefreshThumbnail(Self *self, void *);                                           // 0x75eb0f

    static bool __fastcall AttachToChild(ThumbFace *face, void *, cIGZWin *parent, uint32_t childId);      // 0x75e901
    static bool __fastcall SetObject(ThumbFace *face, void *, cIGZUnknown *object);                        // 0x75eedb
    static bool __fastcall SetObjectInfo(ThumbFace *face, void *, cITSObjectSelector *info);               // 0x75ef1e
    static bool __fastcall SetImageKey(ThumbFace *face, void *, cIGZUnknown *person);                      // 0x75ef43
    static bool __fastcall UpdateThumbnail(ThumbFace *face, void *, const uint32_t *color);                // 0x75ee1f
    static void __fastcall SetUsesCache(ThumbFace *face, void *, uint32_t on);                             // 0x75eed1
    static void __fastcall SetCaption(ThumbFace *face, void *, const cIGZString *text);                    // 0x75ef8e

    static bool __fastcall DoMessage(MsgFace *face, void *, void *message);                                // 0x75e980
};
