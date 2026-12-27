#include "gz/cGZWin.h"
#include "game/vtable.h"

#include <cstring>
#include <new>
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZVariant.h"
#include "ifaces/cIGZWinMgr.h"
#include "ifaces/cIGZWinMessageFilter.h"
#include "misc/UtilitiesC.h"
#include "rz/QueryInterfaces.h"

// The containers at +0x98 (a map) and +0xa0/+0xa8 (lists) are the library's, used in place: the same MSVC 14.40
// STL, so the same 8-byte headers and the same clear and iterator code. The lists' elements are counted filter
// references (the element destructor 0x142196 releases a non-null pointer).
static_assert(sizeof(std::map<uint32_t, ifaces::cIGZVariant *>) == 8, "map header must be the 8 bytes the original uses");
static_assert(sizeof(std::list<cGZWin::MessageHook>) == 8, "list header must be the 8 bytes the original uses");

// Our vtable under a C name (cGZWin::OwnVTable, the header): the compiler's table for the class.
#pragma comment(linker, "/alternatename:_ts2_cGZWin_vftable=??_7cGZWin@@6B@")
#pragma comment(linker, "/alternatename:_cGZWin_ConstructWithMgr=??0cGZWin@@QAE@PAVcIGZWinMgr@ifaces@@PAVcIGZKeyboard@@@Z")

// 0x92f60e
cGZWin *__cdecl cGZWin::Create() { return new (std::nothrow) cGZWin; }

// 0x92ff2a (343 bytes). The window manager, its keyboard and the clip area are left for AttachWinMgr and the
// first layout to set.
cGZWin::cGZWin()
    : mRefCount(0), mID(0), mAnchorArea{}, mScreenArea{}, mLocalArea{}, mChildren(new ChildList()), mParent(nullptr),
      mUserData(0), mBuffer(nullptr), mTargetBuffer(nullptr), mDrawContext(nullptr), mNeedsRedraw(true),
      mDrawsIntoWindowBuffer(false), mDescendantRootChanged(true), mCursor(nullptr), mOwner(nullptr), mCallingHooks(false), mDelays{500, 500}, mKey(0), mDragOrigin{}, mArea{},
      mBufferArea{}, mFlags(kInitialFlags), mStyle(0), mTag(kNoTag), mBackgroundColor(0)
{
    cGZWin::AttachWinMgr(static_cast<ifaces::cIGZWinMgr *>(GetCachedServiceObjectD()));
    if (mWinMgr) {
        mWinMgr->RegisterWindow(this);
        mKeyboard = static_cast<cIGZKeyboard *>(mWinMgr->GetKeyboard());
    }
}

// 0x92fded (317 bytes). Constructed with an explicit window manager and keyboard (used for the root window in
// cGZWinMgrBase::Init). Registers with winMgr when non-null.
cGZWin::cGZWin(ifaces::cIGZWinMgr *winMgr, cIGZKeyboard *keyboard)
    : mWinMgr(winMgr), mKeyboard(keyboard), mRefCount(0), mID(0), mAnchorArea{}, mScreenArea{}, mLocalArea{},
      mClipArea{}, mChildren(new ChildList()), mParent(nullptr), mUserData(0), mBuffer(nullptr),
      mTargetBuffer(nullptr), mDrawContext(nullptr), mNeedsRedraw(true), mDrawsIntoWindowBuffer(false),
      mDescendantRootChanged(true), mCursor(nullptr), mOwner(nullptr), mCallingHooks(false), mDelays{500, 500},
      mKey(0), mDragOrigin{}, mArea{}, mBufferArea{}, mFlags(kInitialFlags), mStyle(0), mTag(kNoTag),
      mBackgroundColor(0)
{
    if (mWinMgr) {
        mWinMgr->RegisterWindow(this);
    }
}

// 0x933f49 (23 bytes): records the mouse drag origin point (+0xc0/+0xc4).
void cGZWin::SetDragOrigin(int32_t x, int32_t y)
{
    mDragOrigin[0] = x;
    mDragOrigin[1] = y;
}

// 0x930094 (141 bytes). The children are destroyed through the window manager before the window leaves it.
cGZWin::~cGZWin()
{
    cGZWin::DestroyChildren();
    cGZWin::Teardown();
    ServiceQueryHolder winMgr;
    winMgr.QueryWithIdsA();
    if (winMgr.mObject) {
        ifaces::cIGZWinMgr *manager = As<ifaces::cIGZWinMgr>(winMgr.mObject);
        manager->OnWindowRemoved(this);
        manager->UnregisterWindow(this);
    }
    delete mChildren;
    winMgr.ReleaseObject();
}

// 0x9325d8 (shared with the windows that add no interface of their own)
bool cGZWin::QueryInterface(uint32_t riid, void **ppv)
{
    return qi::GZWinQueryInterface(this, nullptr, riid, ppv);
}

// slot 89 (folded, 0x208280)
cIGZString *cGZWin::GetCaption()
{
    return &mCaption;
}

// slot 81 (folded, 0x4799d0)
bool cGZWin::SetStyle(uint32_t style)
{
    mStyle = style;
    return true;
}

// slot 26, 0x931c18: `ancestor` among the parents. (The slot itself is the 2 bytes at 0x931c10 that jump there.)
bool cGZWin::IsDescendantOf(ifaces::cIGZWin *ancestor)
{
    for (ifaces::cIGZWin *window = GetParent(); window; window = As<ifaces::cIGZWin>(window->GetParent())) {
        if (window == ancestor) return true;
    }
    return false;
}

// 0x931862 (8 bytes)
void cGZWin::SetNeedsRedraw()
{
    mNeedsRedraw = true;
}

// 0x931727 (12 bytes)
uint32_t cGZWin::GetBackgroundColor()
{
    return mBackgroundColor | 0xff000000u;
}

// 0x9317b7 (13 bytes)
int32_t cGZWin::GetWidth()
{
    // Wrapping subtraction, as the machine code does (signed overflow would be undefined in C++).
    return static_cast<int32_t>(static_cast<uint32_t>(mArea[2]) - static_cast<uint32_t>(mArea[0]));
}

// 0x93174e (13 bytes)
int32_t cGZWin::GetHeight()
{
    return static_cast<int32_t>(static_cast<uint32_t>(mArea[3]) - static_cast<uint32_t>(mArea[1]));
}

// 0x933038 (13 bytes)
void cGZWin::SetTag(uint32_t tag)
{
    mTag = tag;
}

// 0x931792 (15 bytes)
void cGZWin::GetTag(uint32_t *out)
{
    *out = mTag;
}

// 0x931733 (16 bytes). The original leaves the upper bits of eax as the mask's; only al is the result.
bool cGZWin::IsFlagSet(uint32_t mask)
{
    return (mFlags & mask) != 0;
}

// 0x931716 (17 bytes)
bool cGZWin::GetBackgroundColorValue(uint32_t *out)
{
    *out = mBackgroundColor;
    return true;
}

// 0x9311ac (18 bytes)
void cGZWin::GetScreenArea(int32_t *out)
{
    std::memcpy(out, mScreenArea, sizeof mScreenArea);
}

// 0x931197 (21 bytes)
void cGZWin::GetArea(int32_t *out)
{
    std::memcpy(out, mArea, sizeof mArea);
}

// 0x933327 (21 bytes): window coordinates to screen coordinates.
void cGZWin::AddOffset(int32_t *x, int32_t *y)
{
    *x = static_cast<int32_t>(static_cast<uint32_t>(*x) + static_cast<uint32_t>(mScreenArea[0]));
    *y = static_cast<int32_t>(static_cast<uint32_t>(*y) + static_cast<uint32_t>(mScreenArea[1]));
}

// 0x931c61 (17 bytes)
uint32_t cGZWin::PackKey(uint32_t lo, uint32_t hi)
{
    return (hi << 16) | static_cast<uint16_t>(lo);
}

// 0x933f35 (20 bytes)
void cGZWin::SetActivated(uint32_t value)
{
    SetFlag(kFlagActivated, value);
}

// 0x933b29 (14 bytes)
bool cGZWin::IsActivated()
{
    return IsFlagSet(kFlagActivated);
}

// 0x9330c1 (195 bytes), slot 5.
bool cGZWin::Teardown()
{
    if (!IsActivated()) return true;
    SetActivated(0);

    if (mFlags & kFlagTimerWindow) { // setting the flag registered with mWinMgr, so the manager is there
        mWinMgr->RemoveTimerWindow(this);
        mFlags &= ~kFlagTimerWindow;
    }

    if (mOwner) {
        mOwner->Release();
        mOwner = nullptr;
    }

    mMessageHooks.clear();
    mRemovedHooks.clear();

    Hide();
    DestroyChildren();
    SetActiveChain(false);

    for (auto &property : mProperties)
        if (property.second) property.second->Release();
    mProperties.clear();
    return true;
}

// 0x9352d8 (81 bytes)
bool SetChildFlagNotify(ifaces::cIGZWin *window, uint32_t key, uint32_t value, uint32_t notify)
{
    auto *child = As<ifaces::cIGZWin>(window->GetChildWindowFromIDRecursive(key));
    if (!child) return false;
    // Only the low byte of `value` is compared, as the original does (cmp al, byte ptr [arg]); the full word is
    // passed on to SetFlag.
    bool flag = child->IsFlagSet(cGZWin::kFlagVisible);
    if (static_cast<uint8_t>(flag) != static_cast<uint8_t>(value)) {
        child->SetFlag(cGZWin::kFlagVisible, value);
        if (static_cast<uint8_t>(notify) != 0) child->Invalidate();
    }
    return true;
}

// 0x9317d9 (64 bytes), slot 4.
bool cGZWin::Activate()
{
    if (!IsActivated()) {
        SetActivated(1);
        // a visible window that draws into its own buffer
        constexpr uint32_t kVisibleOwnBuffer = kFlagOwnBuffer | kFlagVisible;
        if ((mFlags & kVisibleOwnBuffer) == kVisibleOwnBuffer) SetActiveChain(true);
        UpdateClipInTree();
    }
    return true;
}

// 0x9330b0 (17 bytes)
void cGZWin::SetVisible(uint32_t visible)
{
    SetFlag(kFlagVisible, visible);
}

// 0x9317cc (13 bytes)
void cGZWin::Hide()
{
    SetFlag(kFlagVisible, 0u);
}

// 0x932be5 (28 bytes)
void cGZWin::SetCursor(cIGZCursor *cursor, bool apply)
{
    mCursor = cursor;
    if (apply) UpdateCursor();
}

// 0x5c8be0 (13 bytes)
void cGZWin::SetBackgroundColorRaw(uint32_t color)
{
    mBackgroundColor = color;
}

// 0x932c79 (15 bytes)
bool cGZWin::SetBackgroundColorValue(uint32_t color)
{
    mBackgroundColor = color;
    return true;
}

// 0x9316ef (39 bytes): the colour's bytes, 0x00rrggbb.
void cGZWin::GetBackgroundRGB(uint8_t *red, uint8_t *green, uint8_t *blue)
{
    // Read as the colour's bytes (little-endian: blue, green, red, alpha), each one after the previous store, since
    // the outputs may alias the colour.
    const uint8_t *bytes = reinterpret_cast<const uint8_t *>(&mBackgroundColor);
    *red = bytes[2];
    *green = bytes[1];
    *blue = bytes[0];
}

// 0x932c18 (34 bytes)
void cGZWin::SetBackgroundColor(uint8_t red, uint8_t green, uint8_t blue)
{
    mBackgroundColor = (static_cast<uint32_t>(red) << 16) | (static_cast<uint32_t>(green) << 8) | blue;
}

// ---- cGZWinAdapters: the hook rows' entry points ----

cGZWin *__fastcall cGZWinAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZWin();
}

cGZWin *__fastcall cGZWinAdapters::ConstructWithMgr(void *memory, void *, ifaces::cIGZWinMgr *winMgr,
                                                    cIGZKeyboard *keyboard)
{
    return ::new (memory) cGZWin(winMgr, keyboard);
}

void __fastcall cGZWinAdapters::Destruct(cGZWin *self, void *)
{
    self->cGZWin::~cGZWin();
}

cGZWin *__fastcall cGZWinAdapters::DeletingDestructor(cGZWin *self, void *, uint32_t flags)
{
    self->cGZWin::~cGZWin();
    if (flags & 1) ::operator delete(self, sizeof(cGZWin));
    return self;
}

void __fastcall cGZWinAdapters::SetNeedsRedraw(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetNeedsRedraw();
}

uint32_t __fastcall cGZWinAdapters::GetBackgroundColor(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetBackgroundColor();
}

int32_t __fastcall cGZWinAdapters::GetWidth(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetWidth();
}

int32_t __fastcall cGZWinAdapters::GetHeight(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetHeight();
}

void __fastcall cGZWinAdapters::SetTag(cGZWin *self, void *, uint32_t tag)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetTag(tag);
}

void __fastcall cGZWinAdapters::GetTag(cGZWin *self, void *, uint32_t *out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetTag(out);
}

bool __fastcall cGZWinAdapters::IsFlagSet(cGZWin *self, void *, uint32_t mask)
{
    [[msvc::forceinline_calls]] return self->cGZWin::IsFlagSet(mask);
}

bool __fastcall cGZWinAdapters::IsDescendantOf(cGZWin *self, void *, ifaces::cIGZWin *ancestor)
{
    [[msvc::forceinline_calls]] return self->cGZWin::IsDescendantOf(ancestor);
}

bool __fastcall cGZWinAdapters::GetBackgroundColorValue(cGZWin *self, void *, uint32_t *out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetBackgroundColorValue(out);
}

void __fastcall cGZWinAdapters::GetScreenArea(cGZWin *self, void *, int32_t *out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetScreenArea(out);
}

void __fastcall cGZWinAdapters::GetArea(cGZWin *self, void *, int32_t *out)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetArea(out);
}

void __fastcall cGZWinAdapters::AddOffset(cGZWin *self, void *, int32_t *x, int32_t *y)
{
    [[msvc::forceinline_calls]] return self->cGZWin::AddOffset(x, y);
}

bool __fastcall cGZWinAdapters::Teardown(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::Teardown();
}

bool __fastcall cGZWinAdapters::Activate(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::Activate();
}

void __fastcall cGZWinAdapters::SetVisible(cGZWin *self, void *, uint32_t visible)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetVisible(visible);
}

void __fastcall cGZWinAdapters::Hide(cGZWin *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWin::Hide();
}

void __fastcall cGZWinAdapters::SetCursor(cGZWin *self, void *, cIGZCursor *cursor, bool apply)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetCursor(cursor, apply);
}

void __fastcall cGZWinAdapters::SetBackgroundColorRaw(cGZWin *self, void *, uint32_t color)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetBackgroundColorRaw(color);
}

bool __fastcall cGZWinAdapters::SetBackgroundColorValue(cGZWin *self, void *, uint32_t color)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetBackgroundColorValue(color);
}

void __fastcall cGZWinAdapters::GetBackgroundRGB(cGZWin *self, void *, uint8_t *red, uint8_t *green, uint8_t *blue)
{
    [[msvc::forceinline_calls]] return self->cGZWin::GetBackgroundRGB(red, green, blue);
}

void __fastcall cGZWinAdapters::SetBackgroundColor(cGZWin *self, void *, uint8_t red, uint8_t green, uint8_t blue)
{
    [[msvc::forceinline_calls]] return self->cGZWin::SetBackgroundColor(red, green, blue);
}

uint32_t __fastcall cGZWinAdapters::PackKey(cGZWin *self, void *, uint32_t lo, uint32_t hi)
{
    [[msvc::forceinline_calls]] return self->cGZWin::PackKey(lo, hi);
}
