#include "difftest.h"
#include "game/game.h"
#include "gz/GZCOM.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZMessageTarget.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "rz/cRZVariant.h"
#include "shape.h"
#include "slot_call.h"
#include "ui/cGZWinDragAndDropManager.h"
#include "vt_pairs.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace {

// ---- Small bit-safe helpers (zero pointer-to-pointer reinterpret_cast) ----

uint32_t PtrToU32(const void *p)
{
    return std::bit_cast<uint32_t>(p);
}

void *U32ToPtr(uint32_t v)
{
    return std::bit_cast<void *>(v);
}

template <class T> void WriteAt(void *base, size_t offset, T value)
{
    std::memcpy(static_cast<uint8_t *>(base) + offset, &value, sizeof(value));
}

template <class T> T ReadAt(const void *base, size_t offset)
{
    T out{};
    std::memcpy(&out, static_cast<const uint8_t *>(base) + offset, sizeof(out));
    return out;
}

// ---- RAII guard for mapped image globals ----

template <uint32_t Rva> struct ImageGlobalGuard {
    uint32_t saved;
    explicit ImageGlobalGuard(const void *replacement)
    {
        uint32_t *slot = GameAddress<uint32_t>(Rva);
        saved = *slot;
        *slot = PtrToU32(replacement);
    }
    ~ImageGlobalGuard()
    {
        *GameAddress<uint32_t>(Rva) = saved;
    }
    ImageGlobalGuard(const ImageGlobalGuard &) = delete;
    ImageGlobalGuard &operator=(const ImageGlobalGuard &) = delete;
};

constexpr uint32_t kFrameworkGlobalRva = 0x10c9378u;
constexpr uint32_t kCOMDirectorVTableRva = 0x10c9390u;   // GetCOMDirector() object at 0x10c9390 (+0 vtable)
constexpr uint32_t kCOMDirectorCOMFieldRva = 0x10c93c0u; // GetCOMDirector() + 0x30 (mCOM)
constexpr uint32_t kCOMDirectorGuardRva = 0x10c93f4u;    // GetCOMDirector() init guard
constexpr uint32_t kCachedWinMgrGlobalRva = 0x10f51acu;

// ---- Shared event log for comparing both sides ----

struct EventLog {
    std::vector<std::string> entries;
    void Clear() { entries.clear(); }
    void Push(const std::string &s) { entries.push_back(s); }
    bool operator==(const EventLog &o) const { return entries == o.entries; }
};

std::string FormatLog(const EventLog &log)
{
    std::string out;
    for (size_t i = 0; i < log.entries.size(); ++i) {
        if (i) out += "; ";
        out += log.entries[i];
    }
    return out;
}

// ---- Fake cIGZBuffer ----

struct FakeBuffer : public cIGZBuffer {
    EventLog *log = nullptr;
    std::string tag;
    uint32_t refCount = 1;
    uint32_t width = 32;
    uint32_t height = 24;
    cGZRect bounds{0, 0, 32, 24};
    uint32_t transparentColor = 0x11223344u;

    FakeBuffer(EventLog *l, const char *t, uint32_t w = 32, uint32_t h = 24)
        : log(l), tag(t), width(w), height(h), bounds{0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h)}
    {
    }

    void Log(const char *msg)
    {
        if (log) log->Push(tag + "." + msg);
    }

    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid == cIGZBuffer::kIid || riid == 1) {
            *ppv = static_cast<cIGZBuffer *>(this);
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        ++refCount;
        Log("AddRef");
        return refCount;
    }
    uint32_t Release() override
    {
        --refCount;
        Log("Release");
        return refCount;
    }
    bool Init(uint32_t w, uint32_t h, uint32_t format, uint32_t bits) override
    {
        width = w;
        height = h;
        bounds = {0, 0, static_cast<int32_t>(w), static_cast<int32_t>(h)};
        char buf[96];
        std::snprintf(buf, sizeof(buf), "Init(%u,%u,%u,%u)", w, h, format, bits);
        Log(buf);
        return true;
    }
    bool Shutdown() override { return true; }
    bool Uninitialize() override { return true; }
    bool Lock(uint32_t) override { return true; }
    bool Unlock(uint32_t) override { return true; }
    bool IsLocked() override { return false; }
    uint32_t GetWidth() override
    {
        Log("GetWidth");
        return width;
    }
    uint32_t GetHeight() override
    {
        Log("GetHeight");
        return height;
    }
    cGZRect GetBounds() override
    {
        Log("GetBounds");
        return bounds;
    }
    const cGZRect *GetBoundsPtr() override
    {
        Log("GetBoundsPtr");
        return &bounds;
    }
    uint32_t GetMemoryUsage() override { return 0; }
    cGZColorType GetColorType() override { return {9, 32}; }
    cGZColorType GetNativeColorType() override { return {9, 32}; }
    uint32_t GetBitsPerPixel() override { return 32; }
    uint32_t GetBytesPerPixel() override { return 4; }
    bool Fill(uint32_t value, const cGZRect *clip) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "Fill(0x%x,%d)", value, clip != nullptr ? 1 : 0);
        Log(buf);
        return true;
    }
    bool FillCoords(uint32_t, int32_t, int32_t, int32_t, int32_t, const cGZRect *) override { return true; }
    bool FillRect(uint32_t, const cGZRect *, const cGZRect *) override { return true; }
    uint32_t GetPixel(uint32_t, uint32_t) override { return 0; }
    void SetPixel(uint32_t, uint32_t, uint32_t) override {}
    void SetTransparency(uint32_t) override {}
    bool GetTransparency() override { return false; }
    bool IsPixelTransparent(uint32_t, uint32_t) override { return false; }
    bool GetTransparentColor(uint32_t *colour) override
    {
        if (colour) *colour = transparentColor;
        Log("GetTransparentColor");
        return true;
    }
    void RemoveTransparency() override {}
    bool DrawLine(int32_t, int32_t, int32_t, int32_t, uint32_t, int32_t) override { return true; }
    bool Blt(cIGZBuffer *source, const cGZRect *srcRect, const cGZRect *dstRect, const cGZRect *clip) override
    {
        char buf[128];
        std::snprintf(buf, sizeof(buf), "Blt(%d,%d,%d,%d->%d,%d,%d,%d,%d,%d)", srcRect->left, srcRect->top,
                      srcRect->right, srcRect->bottom, dstRect->left, dstRect->top, dstRect->right, dstRect->bottom,
                      source != nullptr ? 1 : 0, clip != nullptr ? 1 : 0);
        Log(buf);
        return true;
    }
    uint32_t ConvertRGBValueToNative(uint8_t, uint8_t, uint8_t) override { return 0; }
    bool ConvertNativeValueToRGB(uint32_t, uint8_t *, uint8_t *, uint8_t *) override { return false; }
    uint32_t ConvertRGBAValueToNative(uint8_t, uint8_t, uint8_t, uint8_t) override { return 0; }
    bool ConvertNativeValueToRGBA(uint32_t, uint8_t *, uint8_t *, uint8_t *, uint8_t *) override { return false; }
    void *GetColorSurfaceBits() override { return nullptr; }
    uint32_t GetColorSurfaceStride() override { return 0; }
    uint32_t GetChangeCounter() override { return 0; }
    cIGZUnknown *GetHardwareCache() override { return nullptr; }
    bool SetHardwareCache(cIGZUnknown *) override { return false; }
    bool IsReady() override { return true; }
};

// ---- Fake cIGZDrawContext ----

struct FakeDrawContext : public cIGZDrawContext {
    EventLog *log = nullptr;
    uint32_t refCount = 1;

    explicit FakeDrawContext(EventLog *l) : log(l) {}

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refCount; }
    uint32_t Release() override { return --refCount; }
    void PushTransform() override {}
    void ResetClip() override {}
    void IntersectClip(const cGZRect *) override {}
    void IntersectClipAbsolute(const cGZRect *) override {}
    void Translate(const cGZPoint *) override {}
    void SetOrigin(const cGZPoint *) override {}
    void PopTransform() override {}
    void PushState() override {}
    void PopState() override {}
    cGZRect *GetBounds(cGZRect *r) override { return r; }
    cGZRect *GetClip(cGZRect *r) override { return r; }
    cGZPoint *GetOrigin(cGZPoint *p) override { return p; }
    int32_t GetTransformDepth() override { return 0; }
    bool HasTarget() override { return true; }
    void SetTarget(cIGZBuffer *) override {}
    cIGZDrawContextEngine *GetEngine() override { return nullptr; }
    void ResetState() override {}
    void SetColorAt(uint32_t, uint32_t) override {}
    void SetColor(uint32_t) override {}
    void SetBlendMode(uint32_t) override {}
    void SetPremultipliedAlpha(uint8_t) override {}
    void SetTextureModulate(uint8_t) override {}
    void SetAntialias(uint8_t) override {}
    void SetLineWidth(float) override {}
    void ClearGradient() override {}
    void SetGradient(const float *, float, float) override {}
    void ClearTexture() override {}
    void SetTexture(cIGZUnknown *, float, float, float, float) override {}
    void ClearTextureClip() override {}
    void SetTextureClip(const cGZRect *) override {}
    void FillClip() override {}
    void DrawPoint(int32_t, int32_t) override {}
    void DrawLine(int32_t, int32_t, int32_t, int32_t) override {}
    void FillRect(const cGZRect *) override {}
    void FillEllipse(int32_t, int32_t, int32_t, int32_t) override {}
    void DrawEllipse(int32_t, int32_t, int32_t, int32_t) override {}
    void DrawTextureStretched(cIGZUnknown *texture, const cGZRect *src, const cGZRect *dst) override
    {
        if (!log) return;
        const char *texTag = texture ? static_cast<FakeBuffer *>(texture)->tag.c_str() : "null";
        char buf[160];
        std::snprintf(buf, sizeof(buf), "DC.DrawTextureStretched(%s,[%d,%d,%d,%d]->[%d,%d,%d,%d])", texTag, src->left,
                      src->top, src->right, src->bottom, dst->left, dst->top, dst->right, dst->bottom);
        log->Push(buf);
    }
    void DrawTextureClipped(cIGZUnknown *, const cGZRect *, const cGZRect *, int32_t, int32_t) override {}
    void Flush() override {}
    bool InBatch() override { return false; }
    void BeginBatch() override {}
    void EndBatch() override {}
    void DrawPrimitives(uint32_t, const float *, int32_t) override {}
    void DrawPrimitivesAbsolute(uint32_t, const float *, int32_t) override {}
    bool LockSurface(cGZDrawSurface *, uint32_t) override { return false; }
    void UnlockSurface() override {}
};

// ---- Fake cIGZWin (concrete minimal implementation of cIGZWin for recording & tree simulation) ----

struct FakeWin : public cIGZWin {
    EventLog *log = nullptr;
    std::string tag;
    uint32_t refCount = 1;
    uint32_t id = 0;
    uint32_t flags = cGZWin::kFlagVisible | cGZWin::kFlagEnabled;
    int32_t width = 40;
    int32_t height = 30;
    int32_t offsetX = 10;
    int32_t offsetY = 20;
    cGZRect screenRect{0, 0, 100, 100};
    FakeWin *parent = nullptr;
    std::vector<ifaces::cIGZWin *> children;
    cIGZBuffer *buffer = nullptr;
    bool allowMsgTargetQI = true;
    void *expectedDragMgr = nullptr;

    FakeWin(EventLog *l, const char *t, uint32_t winId = 0) : log(l), tag(t), id(winId) {}

    ifaces::cIGZWin *AsIface() { return As<ifaces::cIGZWin>(static_cast<cIGZWin *>(this)); }

    void Log(const std::string &msg)
    {
        if (log) log->Push(tag + "." + msg);
    }

    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid == cIGZMessageTarget::kIid && allowMsgTargetQI) {
            *ppv = static_cast<cIGZMessageTarget *>(this);
            AddRef();
            Log("QI(MsgTarget)=1");
            return true;
        }
        if (riid == cIGZWin::kIid || riid == 1) {
            *ppv = static_cast<cIGZWin *>(this);
            AddRef();
            return true;
        }
        Log("QI=0");
        return false;
    }
    uint32_t AddRef() override
    {
        ++refCount;
        Log("AddRef");
        return refCount;
    }
    uint32_t Release() override
    {
        --refCount;
        Log("Release");
        return refCount;
    }
    bool DoMessage(cGZMessage *message) override
    {
        WindowMessage *wm = AsWindowMessage(message);
        char buf[96];
        std::snprintf(buf, sizeof(buf), "DoMessage(0x%x,data=%d,%d,%u)", wm->id, wm->object != nullptr ? 1 : 0,
                      wm->param2, wm->param3);
        Log(buf);
        return true;
    }

    bool Activate() override { return true; }
    bool Teardown() override { return true; }
    ifaces::cIGZWinMgr *GetWinMgr() override { return nullptr; }
    bool AttachWinMgr(ifaces::cIGZWinMgr *) override { return true; }
    cIGZKeyboard *GetKeyboard() override { return nullptr; }
    bool SetKeyboard(cIGZKeyboard *) override { return true; }
    ifaces::cIGZWin *GetMainWindow() override { return nullptr; }
    ifaces::cIGZWin *GetParent() override
    {
        Log("GetParent");
        return parent ? parent->AsIface() : nullptr;
    }
    bool SetParent(ifaces::cIGZWin *) override { return true; }
    uint32_t CountChildrenMatching(WindowFilter *) override { return 0; }
    uint32_t CountChildrenWithID(uint32_t) override { return 0; }
    uint32_t GetChildCount() override { return static_cast<uint32_t>(children.size()); }
    uint32_t CountMatchingInTree(WindowFilter *) override { return 0; }
    uint32_t CountWithIDInTree(uint32_t) override { return 0; }
    uint32_t GetDescendantCount() override { return 0; }
    bool InsertChild(ifaces::cIGZWin *child) override
    {
        children.push_back(child);
        Log("InsertChild");
        return true;
    }
    bool RemoveChild(ifaces::cIGZWin *child) override
    {
        auto it = std::find(children.begin(), children.end(), child);
        if (it != children.end()) children.erase(it);
        Log("RemoveChild");
        return true;
    }
    bool DestroyWindow(ifaces::cIGZWin *) override { return true; }
    bool RemoveAndDestroyChild(ifaces::cIGZWin *) override { return true; }
    bool DestroyChildren() override { return true; }
    bool HasChildWithID(uint32_t) override { return false; }
    bool HasChild(ifaces::cIGZWin *child) override
    {
        const bool found = std::find(children.begin(), children.end(), child) != children.end();
        Log(found ? "HasChild=1" : "HasChild=0");
        return found;
    }
    bool IsDescendantOf(ifaces::cIGZWin *) override { return false; }
    bool IsAncestorOf(ifaces::cIGZWin *) override { return false; }
    bool BringToFront() override { return true; }
    bool MoveToEnd() override { return true; }
    bool BringChildToFrontByID(uint32_t) override { return true; }
    bool BringChildToFront(ifaces::cIGZWin *) override { return true; }
    bool MoveChildToEnd(ifaces::cIGZWin *) override { return true; }
    bool MoveChildTowardStart(ifaces::cIGZWin *) override { return true; }
    bool MoveChildTowardEnd(ifaces::cIGZWin *) override { return true; }
    bool MoveNextTo(ifaces::cIGZWin *, bool) override { return true; }
    bool MoveChildNextTo(ifaces::cIGZWin *, ifaces::cIGZWin *, bool) override { return true; }
    bool VisitChildren(uint32_t iid, ChildVisitor visitor, void *context) override
    {
        const bool isOrigVisitor = (PtrToU32(std::bit_cast<void *>(visitor)) == PtrToU32(GameAddress<void>(0x9701e6)));
        const bool isOursVisitor = (std::bit_cast<void *>(visitor) == cGZWinDragAndDropManager::FindTargetVisitorWord());
        char buf[96];
        std::snprintf(buf, sizeof(buf), "VisitChildren(0x%x,known=%d,ctx=%d)", iid,
                      (isOrigVisitor || isOursVisitor) ? 1 : 0, (context == expectedDragMgr) ? 1 : 0);
        Log(buf);
        for (ifaces::cIGZWin *child : children) {
            if (!visitor(this, 0, child, context)) break;
        }
        return true;
    }
    ifaces::cIGZWin *GetChildWindowFromID(uint32_t) override { return nullptr; }
    ifaces::cIGZWin *GetChildWindowFromIDRecursive(uint32_t targetId) override
    {
        char buf[64];
        std::snprintf(buf, sizeof(buf), "GetChildWindowFromIDRecursive(0x%x)", targetId);
        Log(buf);
        for (ifaces::cIGZWin *child : children) {
            FakeWin *fw = static_cast<FakeWin *>(As<cIGZWin>(child));
            if (fw->id == targetId) return child;
        }
        return nullptr;
    }
    ifaces::cIGZWin *FindChild(WindowFilter *) override { return nullptr; }
    ifaces::cIGZWin *FindInTree(WindowFilter *) override { return nullptr; }
    bool GetMatchingChildInterface(WindowFilter *, uint32_t, void **) override { return false; }
    bool GetChildInterface(uint32_t, uint32_t, void **) override { return false; }
    bool GetMatchingInterfaceInTree(WindowFilter *, uint32_t, void **) override { return false; }
    bool GetChildInterfaceRecursive(uint32_t, uint32_t, void **) override { return false; }
    ifaces::cIGZWin *WindowAtPoint(int32_t, int32_t) override { return nullptr; }
    ifaces::cIGZWin *FindVisibleWindowAt(int32_t, int32_t) override { return nullptr; }
    ifaces::cIGZWin *FindActiveWindowAt(int32_t, int32_t) override { return nullptr; }
    int32_t GetWidth() override
    {
        Log("GetWidth");
        return width;
    }
    int32_t GetHeight() override
    {
        Log("GetHeight");
        return height;
    }
    int32_t GetLeft() override { return 0; }
    int32_t GetTop() override { return 0; }
    int32_t GetRight() override { return width; }
    int32_t GetBottom() override { return height; }
    void GetArea(int32_t *out) override { std::memset(out, 0, 16); }
    int32_t *GetAreaPtr() override { return nullptr; }
    int32_t *GetAnchorAreaPtr() override { return nullptr; }
    void GetScreenArea(int32_t *out) override { std::memset(out, 0, 16); }
    int32_t *GetScreenAreaPtr() override { return nullptr; }
    void SetWidth(int32_t w) override { width = w; }
    void SetHeight(int32_t h) override { height = h; }
    void SetSize(int32_t w, int32_t h) override
    {
        width = w;
        height = h;
    }
    void SetAreaRect(const int32_t *) override {}
    void SetArea(int32_t, int32_t, int32_t, int32_t) override {}
    void SetAnchorArea(const int32_t *) override {}
    void MoveTo(int32_t, int32_t) override {}
    void MoveBy(int32_t, int32_t) override {}
    bool FitRect(int32_t *, int32_t) override { return false; }
    void UpdateAnchors() override {}
    void PlaceRelativeTo(ifaces::cIGZWin *, uint32_t, int32_t, int32_t) override {}
    bool IsAlignedWith(ifaces::cIGZWin *, uint32_t) override { return false; }
    uint32_t GetAlignment(ifaces::cIGZWin *) override { return 0; }
    void FitToChildren(bool, bool) override {}
    void ScreenToWindow(int32_t *, int32_t *) override {}
    void AddOffset(int32_t *x, int32_t *y) override
    {
        *x += offsetX;
        *y += offsetY;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "AddOffset(%d,%d)", *x, *y);
        Log(buf);
    }
    bool ConvertPointTo(ifaces::cIGZWin *, int32_t *x, int32_t *y) override
    {
        *x += offsetX;
        *y += offsetY;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "ConvertPointTo(%d,%d)", *x, *y);
        Log(buf);
        return true;
    }
    bool ContainsScreenPoint(int32_t x, int32_t y) override
    {
        const bool inside = x >= screenRect.left && x < screenRect.right && y >= screenRect.top && y < screenRect.bottom;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "ContainsScreenPoint(%d,%d)=%d", x, y, inside ? 1 : 0);
        Log(buf);
        return inside;
    }
    uint32_t GetID() override { return id; }
    void SetID(uint32_t v) override { id = v; }
    uint32_t GetStyle() override { return 0; }
    bool SetStyle(uint32_t) override { return true; }
    bool IsFlagSet(uint32_t mask) override
    {
        const bool set = (flags & mask) == mask;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "IsFlagSet(0x%x)=%d", mask, set ? 1 : 0);
        Log(buf);
        return set;
    }
    uint32_t SetFlag(uint32_t mask, uint32_t value) override
    {
        if (value)
            flags |= mask;
        else
            flags &= ~mask;
        char buf[64];
        std::snprintf(buf, sizeof(buf), "SetFlag(0x%x,%u)", mask, value);
        Log(buf);
        return flags;
    }
    void SetVisible(uint32_t) override {}
    void Hide() override {}
    bool IsVisible() override { return (flags & cGZWin::kFlagVisible) != 0; }
    bool IsVisibleInTree() override { return IsVisible(); }
    bool IsEnabled() override { return (flags & cGZWin::kFlagEnabled) != 0; }
    cIGZString *GetCaption() override { return nullptr; }
    bool SetCaption(const cIGZString *) override { return true; }
    uint32_t GetKey() override { return 0; }
    void SetKey(uint32_t) override {}
    bool HasKey(uint32_t, uint32_t) override { return false; }
    uint32_t PackKey(uint32_t, uint32_t) override { return 0; }
    ifaces::cIGZWin *FindChildWithKey(uint32_t, uint32_t) override { return nullptr; }
    bool RouteMouseMessage(WindowMessage *) override { return false; }
    void UpdateCursor() override {}
    void SetCursor(cIGZCursor *, bool) override {}
    void SetUserData(uint32_t) override {}
    uint32_t GetUserData() override { return 0; }
    bool Draw() override { return true; }
    bool DrawTree() override { return true; }
    void UpdateScreenArea() override {}
    void SetNeedsRedraw() override {}
    void Invalidate() override {}
    cIGZDrawContext *GetDrawContext() override { return nullptr; }
    cIGZBuffer *GetTargetBuffer() override { return nullptr; }
    void UpdateClip() override {}
    void UpdateClipInTree() override {}
    void UpdateLocalArea() override {}
    void UpdateLocalAreaInTree() override {}
    int32_t *GetLocalAreaPtr() override { return nullptr; }
    bool SetActiveChain(bool) override { return true; }
    cIGZBuffer *GetBuffer() override
    {
        Log("GetBuffer");
        return buffer;
    }
    bool GetBackgroundColorValue(uint32_t *) override { return false; }
    uint32_t GetNativeBackgroundColor() override { return 0; }
    void GetBackgroundRGB(uint8_t *, uint8_t *, uint8_t *) override {}
    bool SetBackgroundColorValue(uint32_t) override { return true; }
    void SetNativeBackgroundColor(uint32_t) override {}
    void SetBackgroundColor(uint8_t, uint8_t, uint8_t) override {}
    uint32_t ConvertRGBToNative(uint8_t, uint8_t, uint8_t) override { return 0; }
    void SetDelays(uint32_t, uint32_t) override {}
    void GetDelays(uint32_t *, uint32_t *) override {}
    void SetTag(uint32_t) override {}
    void GetTag(uint32_t *) override {}
    bool GetProperty(uint32_t, ifaces::cIGZVariant **) override { return false; }
    bool SetProperty(uint32_t, ifaces::cIGZVariant *) override { return true; }
    bool VisitProperties(PropertyVisitor, void *) override { return true; }
    bool AddMessageHook(ifaces::cIGZWinMessageFilter *hook) override
    {
        Log(hook != nullptr ? "AddMessageHook(1)" : "AddMessageHook(0)");
        return true;
    }
    bool RemoveMessageHook(ifaces::cIGZWinMessageFilter *hook) override
    {
        Log(hook != nullptr ? "RemoveMessageHook(1)" : "RemoveMessageHook(0)");
        return true;
    }
    void SetSizeFrom(const int32_t *) override {}
    void CenterIn(const int32_t *) override {}
    void CenterInOptional(const int32_t *) override {}
    bool ContainsPoint(uint32_t, uint32_t) override { return false; }
    bool ContainsParentPoint(int32_t, int32_t) override { return false; }
    bool DrawWindow(WinDrawState *) override { return true; }
    bool DrawBuffer(WinDrawState *) override { return true; }
    bool DrawTreeInto(WinDrawState *) override { return true; }
    bool NeedsRedraw() override { return false; }
    void SetBackgroundColorRaw(uint32_t) override {}
    uint32_t GetBackgroundColorRaw() override { return 0; }
    uint32_t GetBackgroundColor() override { return 0; }
    uint32_t ColorFromRGB(uint32_t) override { return 0; }
    uint32_t ColorToRGB(uint32_t) override { return 0; }
    cIGZUnknown *GetOwner() override { return nullptr; }
    void SetOwner(cIGZUnknown *) override {}
    bool OwnerHandles(WindowMessage *) override { return false; }
    bool CallMessageHooks(WindowMessage *) override { return false; }
    bool HandleMessage(WindowMessage *) override { return false; }
    bool OnKeyChar(uint8_t) override { return false; }
    bool OnKeyDown(uint32_t, uint32_t) override { return false; }
    bool OnKeyUp(uint32_t, uint32_t) override { return false; }
    bool OnFocusGained(ifaces::cIGZWin *) override { return false; }
    bool OnFocusLost(ifaces::cIGZWin *) override { return false; }
    bool OnMouseDown(int32_t, int32_t, uint32_t) override { return false; }
    bool OnMouseDownR(int32_t, int32_t, uint32_t) override { return false; }
    bool OnMouseUp(int32_t, int32_t, uint32_t) override { return false; }
    bool OnMouseUpR(int32_t, int32_t, uint32_t) override { return false; }
    bool OnMouseMove(int32_t, int32_t, uint32_t) override { return false; }
    bool OnMouseWheel(int32_t, int32_t, uint32_t, int32_t) override { return false; }
    bool OnCaptureChanged(ifaces::cIGZWin *, ifaces::cIGZWin *) override { return false; }
    bool OnMouseEnter(uint32_t) override { return false; }
    bool OnMouseExit(uint32_t) override { return false; }
    bool OnTick(uint32_t) override { return false; }
    bool OnCommand(uint32_t, uint32_t) override { return false; }
    bool SendWindowMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendMessageStruct(ifaces::cIGZWin *, WindowMessage *) override { return false; }
    bool PostWindowMessage(ifaces::cIGZWin *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }
    bool PostMessageStruct(ifaces::cIGZWin *, WindowMessage *) override { return false; }
    bool IsBufferPixelTransparent(int32_t, int32_t) override { return false; }
    bool CreateBuffer(int32_t, int32_t) override { return false; }
};

// ---- Fake cIGZWinMgr ----

struct FakeWinMgr : public cIGZWinMgr {
    EventLog *log = nullptr;
    uint32_t refCount = 1;
    cIGZUnknown *mainWindow = nullptr;
    cIGZUnknown *captureWindow = nullptr;
    cIGZUnknown *focusWindow = nullptr;
    std::vector<cIGZUnknown *> registered;

    explicit FakeWinMgr(EventLog *l) : log(l) {}

    void Log(const std::string &s)
    {
        if (log) log->Push("WM." + s);
    }

    bool QueryInterface(uint32_t riid, void **ppv) override
    {
        if (riid == cIGZWinMgr::kIid || riid == 1) {
            *ppv = static_cast<cIGZWinMgr *>(this);
            AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override { return ++refCount; }
    uint32_t Release() override { return --refCount; }
    cIGZUnknown *GetMainWindow() override
    {
        Log("GetMainWindow");
        return mainWindow;
    }
    bool SetMainWindow(cIGZUnknown *w) override
    {
        mainWindow = w;
        return true;
    }
    bool QueryMainWindow(uint32_t, void **) override { return false; }
    void UpdateMainWindow() override {}
    bool SendInputEvent(uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendMouseInput(uint32_t, int32_t, int32_t, uint32_t) override { return false; }
    bool SendInputEvent2(uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendWinMessage(cIGZUnknown *, uint32_t, uint32_t, uint32_t, uint32_t) override { return false; }
    bool SendWinMessageStruct(cIGZUnknown *, const WinMessage *) override { return false; }
    void PostWinMessage(cIGZUnknown *, uint32_t, uint32_t, uint32_t, uint32_t) override {}
    void PostWinMessageStruct(cIGZUnknown *, const WinMessage *) override {}
    void DispatchPostedMessages() override {}
    bool DispatchMouseEvent(MouseEvent *) override { return false; }
    bool DispatchKeyEvent(const KeyEvent *) override { return false; }
    uint32_t GetCanvasState() override { return 0; }
    bool RegisterWindow(cIGZUnknown *w) override
    {
        if (std::find(registered.begin(), registered.end(), w) == registered.end()) registered.push_back(w);
        return true;
    }
    bool UnregisterWindow(cIGZUnknown *w) override
    {
        auto it = std::find(registered.begin(), registered.end(), w);
        if (it != registered.end()) registered.erase(it);
        return true;
    }
    void OnWindowRemoved(cIGZUnknown *) override {}
    bool DestroyWindow(cIGZUnknown *) override { return true; }
    bool IsWindowRegistered(cIGZUnknown *w) override
    {
        const bool ok = std::find(registered.begin(), registered.end(), w) != registered.end();
        Log(ok ? "IsWindowRegistered=1" : "IsWindowRegistered=0");
        return ok;
    }
    cIGZUnknown *WindowAtPoint(int32_t, int32_t) override { return nullptr; }
    bool SetMouseOverWindow(cIGZUnknown *) override { return false; }
    cIGZUnknown *GetMouseOverWindow() override { return nullptr; }
    cIGZUnknown *GetCanvas() override { return nullptr; }
    void AddTimerWindow(cIGZUnknown *) override {}
    void RemoveTimerWindow(cIGZUnknown *) override {}
    cIGZUnknown *GetCapture() override
    {
        Log("GetCapture");
        return captureWindow;
    }
    bool SetCapture(cIGZUnknown *w) override
    {
        captureWindow = w;
        Log("SetCapture");
        return true;
    }
    bool ReleaseCapture(cIGZUnknown *w) override
    {
        if (captureWindow == w) captureWindow = nullptr;
        Log("ReleaseCapture");
        return true;
    }
    uint32_t ShowCursor(uint32_t) override { return 0; }
    cIGZUnknown *GetCursorManager() override { return nullptr; }
    void GetCursorPos(int32_t *, int32_t *) override {}
    void GetCursorPosIn(cIGZUnknown *, int32_t *, int32_t *) override {}
    void SetCursorPos(int32_t, int32_t) override {}
    cIGZUnknown *GetFocus() override { return focusWindow; }
    cIGZUnknown *SetFocus(cIGZUnknown *w) override
    {
        cIGZUnknown *prev = focusWindow;
        focusWindow = w;
        Log("SetFocus");
        return prev;
    }
    cIGZKeyboard *GetKeyboard() override { return nullptr; }
    void AddMessageHook(cIGZUnknown *) override {}
    void RemoveMessageHook(cIGZUnknown *) override {}
    uint32_t DoModal(cIGZUnknown *) override { return 0; }
    bool IsModal() override { return false; }
    uint32_t GetModalDepth() override { return 0; }
    uint32_t DoMessageBox(const cIGZString *, const cIGZString *, uint32_t, uint32_t, uint32_t) override { return 0; }
    bool Unused46(uint32_t, uint32_t, uint32_t) override { return false; }
    bool Unused47(uint32_t, uint32_t, uint32_t) override { return false; }
    float GetUIScale(const int32_t *) override { return 1.0f; }
    void ScaleDown(int32_t *, int32_t *) override {}
    void ScaleUp(int32_t *, int32_t *) override {}
    void ScaleRectDown(int32_t *) override {}
    void ScaleRectUp(int32_t *) override {}
    void SetDesignHeight(float) override {}
    void ApplyUIScale() override {}
    void ReloadUIScale() override {}
    bool Unused56() override { return false; }
    void Unused57(uint32_t) override {}
    bool Unused58() override { return false; }
    void Unused59(uint32_t) override {}
    bool Unused60() override { return false; }
    void Unused61(uint32_t) override {}
    void Unused62() override {}
    bool PostModalResult(cIGZUnknown *, uint32_t) override { return false; }
    void UpdateAllWindows() override {}
    bool DestroyWindowNow(cIGZUnknown *) override { return false; }
    bool FlushDeferredDestroys() override { return false; }
    bool IsDestroyDeferred(cIGZUnknown *) override { return false; }
    int32_t BeginDeferDestroy() override { return 0; }
    int32_t EndDeferDestroy() override { return 0; }
    void SendTimerMessages() override {}
    bool CallMessageHooks(const WinMessage *) override { return false; }
    void SetModalResult(uint32_t, uint32_t) override {}
    uint32_t RunModalLoop(cIGZUnknown *, void *, uint32_t, uint32_t) override { return 0; }
};

// ---- Fake Framework (slot 26 = GetSystemService) & Fake COMDirector / GZCOM (slot 12 / slot 3) ----

struct FakeFramework {
    void **vptr = vt;
    void *vt[32]{};
    FakeWinMgr *winMgr = nullptr;

    static bool __fastcall GetSystemService(FakeFramework *self, void *, uint32_t serviceId, uint32_t riid, void **out)
    {
        if (serviceId == 0xa417445eu && riid == cIGZWinMgr::kIid && self->winMgr) {
            self->winMgr->AddRef();
            *out = static_cast<cIGZWinMgr *>(self->winMgr);
            return true;
        }
        *out = nullptr;
        return false;
    }

    explicit FakeFramework(FakeWinMgr *wm) : winMgr(wm)
    {
        vt[5] = std::bit_cast<void *>(&GetSystemService);
    }
};

struct FakeGZCOM {
    void **vptr = vt;
    void *vt[16]{};
    FakeBuffer *bufferToReturn = nullptr;
    EventLog *log = nullptr;

    static bool __fastcall GetClassObject(FakeGZCOM *self, void *, uint32_t clsid, uint32_t riid, void **out)
    {
        if (self->log) {
            char buf[64];
            std::snprintf(buf, sizeof(buf), "GZCOM.GetClassObject(0x%x,0x%x)", clsid, riid);
            self->log->Push(buf);
        }
        if (clsid == cGZBuffer::kClassId && riid == cIGZBuffer::kIid && self->bufferToReturn) {
            self->bufferToReturn->AddRef();
            *out = static_cast<cIGZBuffer *>(self->bufferToReturn);
            return true;
        }
        *out = nullptr;
        return false;
    }

    FakeGZCOM(FakeBuffer *buf, EventLog *l) : bufferToReturn(buf), log(l)
    {
        vt[3] = std::bit_cast<void *>(&GetClassObject);
    }
};

struct FakeCOMDirector {
    void **vptr = vt;
    void *vt[16]{};
    FakeGZCOM *com = nullptr;

    static void *__fastcall GetGZCOM(void *self, void *)
    {
        return ReadAt<void *>(self, 0x30);
    }

    explicit FakeCOMDirector(FakeGZCOM *c) : com(c)
    {
        vt[12] = std::bit_cast<void *>(&GetGZCOM);
    }
};

// ---- Dual-side harness for cGZWinDragAndDropManager ----

constexpr uint32_t kFaceOffsets[5] = {0, 4, 8, 12, 36};
constexpr uint32_t kFaceGameVTables[5] = {
    cGZWinDragAndDropManager::kVTable,
    cGZWinDragAndDropManager::kFilterVTable,
    cGZWinDragAndDropManager::kServiceVTable,
    cGZWinDragAndDropManager::kUnknownVTable,
    cGZWinDragAndDropManager::kWinVTable,
};

using OrigCreateFn = cIGZSystemService *(__cdecl *)();
using OrigCtorFn = void *(__thiscall *)(void *);

bool CompareDragData(const cGZWinDragData *a, const cGZWinDragData *b, const void *srcA, const void *srcB,
                     const void *tgtA, const void *tgtB, const void *dbA, const void *dbB, const void *abA,
                     const void *abB, std::string &why)
{
    if ((a == nullptr) != (b == nullptr)) {
        why = "mDragData nullness mismatch";
        return false;
    }
    if (!a) return true;
    auto checkPtr = [&](const char *name, const void *pa, const void *pb, const void *expA, const void *expB) {
        if (pa == nullptr && pb == nullptr) return true;
        if (pa == expA && pb == expB) return true;
        if (pa == pb) return true;
        why = std::string("mDragData.") + name + " mismatch";
        return false;
    };
    if (a->mDragType != b->mDragType) { why = "mDragType"; return false; }
    if (a->mVariant.GetType() != b->mVariant.GetType()) { why = "mVariant.type"; return false; }
    if (!checkPtr("mSourceWin", a->mSourceWin.Get(), b->mSourceWin.Get(), srcA, srcB)) return false;
    if (a->mOriginX != b->mOriginX || a->mOriginY != b->mOriginY) { why = "mOrigin"; return false; }
    if (!checkPtr("mTargetWin", a->mTargetWin.Get(), b->mTargetWin.Get(), tgtA, tgtB)) return false;
    if (a->mCurrentX != b->mCurrentX || a->mCurrentY != b->mCurrentY) { why = "mCurrent"; return false; }
    if (!checkPtr("mDragBuffer", a->mDragBuffer.Get(), b->mDragBuffer.Get(), dbA, dbB)) return false;
    if (!checkPtr("mDropBuffer", a->mDropBuffer.Get(), b->mDropBuffer.Get(), abA, abB)) return false;
    if (a->mDropState != b->mDropState) { why = "mDropState"; return false; }
    if (a->mPendingDrag != b->mPendingDrag) { why = "mPendingDrag"; return false; }
    if (a->mButtonType != b->mButtonType) { why = "mButtonType"; return false; }
    return true;
}

bool CompareObjects(const void *origObj, const void *ourObj, std::string &why)
{
    // Verify all 5 vtable words match their respective face pairs.
    for (int f = 0; f < 5; ++f) {
        const uint32_t origVt = ReadAt<uint32_t>(origObj, kFaceOffsets[f]);
        const uint32_t ourVt = ReadAt<uint32_t>(ourObj, kFaceOffsets[f]);
        if (origVt != PtrToU32(GameAddress<void>(kFaceGameVTables[f]))) {
            why = "orig vtable mismatch at face " + std::to_string(f);
            return false;
        }
        if (vtpair::ToGame(ourVt) != origVt) {
            why = "our vtable mismatch at face " + std::to_string(f);
            return false;
        }
    }
    const auto *a = static_cast<const cGZWinDragAndDropManager *>(origObj);
    const auto *b = static_cast<const cGZWinDragAndDropManager *>(ourObj);
    if (a->mServiceId != b->mServiceId || a->mPriority != b->mPriority || a->mTickPriority != b->mTickPriority ||
        a->mRunning != b->mRunning) {
        why = "cRZSystemService fields mismatch";
        return false;
    }
    if (a->cRZUnknownMT::mRefCount != b->cRZUnknownMT::mRefCount) {
        why = "cRZUnknownMT::mRefCount mismatch";
        return false;
    }
    if (a->mInitialized != b->mInitialized || a->mSavedSourceOwnBuffer != b->mSavedSourceOwnBuffer) {
        why = "mInitialized/mSavedSourceOwnBuffer mismatch";
        return false;
    }
    if ((a->mDragData == nullptr) != (b->mDragData == nullptr)) {
        why = "mDragData presence mismatch";
        return false;
    }
    if (a->mDragWindows.size() != b->mDragWindows.size()) {
        why = "mDragWindows.size() mismatch";
        return false;
    }
    if (a->mFlags != b->mFlags) {
        why = "cGZWin::mFlags mismatch";
        return false;
    }
    for (int i = 0; i < 4; ++i) {
        if (a->mArea[i] != b->mArea[i] || a->mScreenArea[i] != b->mScreenArea[i] ||
            a->mLocalArea[i] != b->mLocalArea[i]) {
            why = "cGZWin geometry mismatch";
            return false;
        }
    }
    return true;
}

} // namespace

// -----------------------------------------------------------------------------
// 1. Create (0x92f74b), Constructor (0x96f35b), Destructor (0x96f407), Deleting Destructor (0x96f4e7),
//    Init (0x96ffcd), Shutdown (0x970291)
// -----------------------------------------------------------------------------
DIFF_TEST(DragAndDrop_CreateAndLifecycle, 0x92f74b)
{
    EventLog logA, logB;
    FakeWinMgr wmA(&logA), wmB(&logB);
    FakeFramework fwA(&wmA), fwB(&wmB);
    auto origCreate = ctx.Original<cIGZSystemService *(__cdecl *)()>(0x92f74b);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96f35b);

    // Test Create (0x92f74b) returns +8 face (cIGZSystemService) and destroys via Release -> deleting dtor.
    {
        ++ctx.cases;
        cIGZSystemService *svcA = nullptr;
        cIGZSystemService *svcB = nullptr;
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
            svcA = origCreate();
        }
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
            svcB = cGZWinDragAndDropManager::Create();
        }
        if (!svcA || !svcB) {
            ctx.Fail("Create returned null");
            return;
        }
        void *baseA = static_cast<uint8_t *>(static_cast<void *>(svcA)) - 8;
        void *baseB = static_cast<uint8_t *>(static_cast<void *>(svcB)) - 8;
        std::string why;
        if (!CompareObjects(baseA, baseB, why)) {
            ctx.Fail("After Create: %s", why.c_str());
            return;
        }

        // Shutdown before Init returns false on all 3 Init/Shutdown faces (+0 slot 4, +8 slot 9, +36 slot 5).
        const uint32_t shA = slotcall::Slot(svcA, 9);
        const uint32_t shB = slotcall::Slot(svcB, 9);
        if ((shA & 0xff) != 0 || (shB & 0xff) != 0 || slotcall::gStackSkew != 0) {
            ctx.Fail("Shutdown before Init mismatch");
            return;
        }

        // Init via +8 slot 8, then second Init via +36 slot 4 (Activate), then Shutdown via +36 slot 5 (Teardown).
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
            const uint32_t r1A = slotcall::Slot(svcA, 8);
            const uint32_t r2A = slotcall::Slot(static_cast<uint8_t *>(baseA) + 36, 4);
            if ((r1A & 0xff) != 1 || (r2A & 0xff) != 1) { ctx.Fail("orig Init returned 0"); return; }
        }
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
            const uint32_t r1B = slotcall::Slot(svcB, 8);
            const uint32_t r2B = slotcall::Slot(static_cast<uint8_t *>(baseB) + 36, 4);
            if ((r1B & 0xff) != 1 || (r2B & 0xff) != 1) { ctx.Fail("our Init returned 0"); return; }
        }
        if (!CompareObjects(baseA, baseB, why)) {
            ctx.Fail("After Init: %s", why.c_str());
            return;
        }
        // Verify flags 0x40000, 0x20000, 0x4, and 0x4000 (Activate) are set.
        const auto *objB = static_cast<const cGZWinDragAndDropManager *>(baseB);
        if ((objB->mFlags & (cGZWin::kFlagClearBuffer | cGZWin::kFlagTransparent | cGZWin::kFlagBlended |
                             cGZWin::kFlagActivated)) !=
            (cGZWin::kFlagClearBuffer | cGZWin::kFlagTransparent | cGZWin::kFlagBlended | cGZWin::kFlagActivated)) {
            ctx.Fail("Init flags missing: 0x%x", objB->mFlags);
            return;
        }

        // Add a drag window so Shutdown clears mDragWindows too and releases the held reference.
        FakeWin winA(&logA, "w"), winB(&logB, "w");
        slotcall::Slot(baseA, 13, PtrToU32(winA.AsIface()), 1u);
        slotcall::Slot(baseB, 13, PtrToU32(winB.AsIface()), 1u);
        logA.Clear();
        logB.Clear();

        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
            const uint32_t rA = slotcall::Slot(static_cast<uint8_t *>(baseA) + 36, 5);
            if ((rA & 0xff) != 1) { ctx.Fail("orig Shutdown returned 0"); return; }
        }
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
            const uint32_t rB = slotcall::Slot(static_cast<uint8_t *>(baseB) + 36, 5);
            if ((rB & 0xff) != 1) { ctx.Fail("our Shutdown returned 0"); return; }
        }
        if (!CompareObjects(baseA, baseB, why) || logA != logB || winA.refCount != winB.refCount ||
            winA.refCount != 1u) {
            ctx.Fail("After Shutdown: %s | refA=%u refB=%u | A=%s | B=%s", why.c_str(), winA.refCount, winB.refCount,
                     FormatLog(logA).c_str(), FormatLog(logB).c_str());
            return;
        }
        if (static_cast<const cGZWinDragAndDropManager *>(baseA)->mWinMgr != nullptr ||
            static_cast<const cGZWinDragAndDropManager *>(baseB)->mWinMgr != nullptr) {
            ctx.Fail("Shutdown did not clear mWinMgr");
            return;
        }

        // Destroy via AddRef + Release on +36 face (exercises folded AddRef/Release overrides and deleting dtor).
        const uint32_t a1 = slotcall::Slot(static_cast<uint8_t *>(baseA) + 36, 1);
        const uint32_t b1 = slotcall::Slot(static_cast<uint8_t *>(baseB) + 36, 1);
        if (a1 != b1 || a1 != 1) { ctx.Fail("AddRef mismatch"); return; }
        const uint32_t a2 = slotcall::Slot(static_cast<uint8_t *>(baseA) + 36, 2);
        const uint32_t b2 = slotcall::Slot(static_cast<uint8_t *>(baseB) + 36, 2);
        if (a2 != b2 || a2 != 0) { ctx.Fail("Release mismatch"); return; }
    }

    // Test placement construction (0x96f35b) + non-deleting dtor (flags=0) via +12 slot 3 and +36 slot 170.
    for (int dtorFace : {3, 4}) {
        ++ctx.cases;
        alignas(8) uint8_t bufA[sizeof(cGZWinDragAndDropManager)]{};
        alignas(8) uint8_t bufB[sizeof(cGZWinDragAndDropManager)]{};
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
            origCtor(bufA);
        }
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
            cGZWinDragAndDropManagerAdapters::Construct(bufB, nullptr);
        }
        std::string why;
        if (!CompareObjects(bufA, bufB, why)) {
            ctx.Fail("Placement ctor mismatch: %s", why.c_str());
            return;
        }
        // Register a live drag window so the non-deleting destructor exercises mDragWindows release-on-destroy.
        FakeWin winA(&logA, "dw"), winB(&logB, "dw");
        slotcall::Slot(bufA, 13, PtrToU32(winA.AsIface()), 1u);
        slotcall::Slot(bufB, 13, PtrToU32(winB.AsIface()), 1u);
        logA.Clear();
        logB.Clear();

        const unsigned dtorSlot = (dtorFace == 3) ? 3u : 170u;
        const uint32_t dA = slotcall::Slot(bufA + kFaceOffsets[dtorFace], dtorSlot, 0u);
        const uint32_t dB = slotcall::Slot(bufB + kFaceOffsets[dtorFace], dtorSlot, 0u);
        if (dA != PtrToU32(bufA) || dB != PtrToU32(bufB) || slotcall::gStackSkew != 0 || logA != logB ||
            winA.refCount != winB.refCount || winA.refCount != 1u) {
            ctx.Fail("Deleting dtor(0) face %d mismatch: refA=%u refB=%u | A=%s | B=%s", dtorFace, winA.refCount,
                     winB.refCount, FormatLog(logA).c_str(), FormatLog(logB).c_str());
            return;
        }
    }
}

// -----------------------------------------------------------------------------
// 2. QueryInterface, AddRef, Release across all 5 faces
// -----------------------------------------------------------------------------
DIFF_TEST(DragAndDrop_QueryInterfaceAndRefCount, 0x970065)
{
    EventLog logA, logB;
    FakeWinMgr wmA(&logA), wmB(&logB);
    FakeFramework fwA(&wmA), fwB(&wmB);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96f35b);

    alignas(8) uint8_t bufA[sizeof(cGZWinDragAndDropManager)]{};
    alignas(8) uint8_t bufB[sizeof(cGZWinDragAndDropManager)]{};
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        origCtor(bufA);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        ::new (bufB) cGZWinDragAndDropManager;
    }

    const uint32_t iids[] = {
        cIGZWinDragAndDropManager::kIid, // +0
        cIGZWinMessageFilter::kIid,      // +4
        cIGZSystemService::kIID,         // +8
        cIGZWin::kIid,                   // +36
        1u,                              // cIGZUnknown: NOT answered
        cIGZMessageTarget::kIid,         // NOT answered
        0xdeadbeefu,                     // unknown
    };

    for (int f = 0; f < 5; ++f) {
        for (uint32_t iid : iids) {
            ++ctx.cases;
            void *outA = U32ToPtr(0xccccccccu);
            void *outB = U32ToPtr(0xccccccccu);
            const uint32_t rA = slotcall::Slot(bufA + kFaceOffsets[f], 0, iid, PtrToU32(&outA));
            const uint32_t rB = slotcall::Slot(bufB + kFaceOffsets[f], 0, iid, PtrToU32(&outB));
            if ((rA & 0xff) != (rB & 0xff) || slotcall::gStackSkew != 0) {
                ctx.Fail("QI face %d iid 0x%x ret mismatch", f, iid);
                return;
            }
            if ((rA & 0xff) != 0) {
                const uint32_t offA = PtrToU32(outA) - PtrToU32(bufA);
                const uint32_t offB = PtrToU32(outB) - PtrToU32(bufB);
                if (offA != offB) {
                    ctx.Fail("QI face %d iid 0x%x offset mismatch: %u vs %u", f, iid, offA, offB);
                    return;
                }
            } else if (outA != outB) {
                ctx.Fail("QI fail modified out");
                return;
            }
        }
        // AddRef then Release on each face.
        ++ctx.cases;
        const uint32_t arA = slotcall::Slot(bufA + kFaceOffsets[f], 1);
        const uint32_t arB = slotcall::Slot(bufB + kFaceOffsets[f], 1);
        const uint32_t rlA = slotcall::Slot(bufA + kFaceOffsets[f], 2);
        const uint32_t rlB = slotcall::Slot(bufB + kFaceOffsets[f], 2);
        if (arA != arB || rlA != rlB) {
            ctx.Fail("AddRef/Release face %d mismatch", f);
            return;
        }
    }

    // Clean up non-deleting.
    slotcall::Slot(bufA + 12, 3, 0u);
    slotcall::Slot(bufB + 12, 3, 0u);
}

// -----------------------------------------------------------------------------
// 3. DragData (0x96f321, 0x96f3cb, 0x96f44a), BeginDrag (0x970342), CancelDrag (0x96f6ca), EndDrag (0x96f9f1),
//    IsDragging (0x970052), SetDragData (0x970280), InitDragData (0x96f778), ClearDragData (0x96f72b),
//    AttachDragWindow (0x96f5fb), SendDragMessage (0x9701a9)
// -----------------------------------------------------------------------------
DIFF_TEST(DragAndDrop_DragDataAndBasicOps, 0x970342)
{
    EventLog logA, logB;
    FakeWinMgr wmA(&logA), wmB(&logB);
    FakeFramework fwA(&wmA), fwB(&wmB);
    FakeWin mainA(&logA, "main"), mainB(&logB, "main");
    FakeWin srcA(&logA, "src"), srcB(&logB, "src");
    FakeWin tgtA(&logA, "tgt"), tgtB(&logB, "tgt");
    FakeBuffer dbA(&logA, "db", 48, 36), dbB(&logB, "db", 48, 36);
    FakeBuffer abA(&logA, "ab", 64, 40), abB(&logB, "ab", 64, 40);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96f35b);
    wmA.mainWindow = &mainA;
    wmB.mainWindow = &mainB;
    wmA.RegisterWindow(&srcA);
    wmA.RegisterWindow(&tgtA);
    wmB.RegisterWindow(&srcB);
    wmB.RegisterWindow(&tgtB);

    alignas(8) uint8_t bufA[sizeof(cGZWinDragAndDropManager)]{};
    alignas(8) uint8_t bufB[sizeof(cGZWinDragAndDropManager)]{};
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        origCtor(bufA);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        ::new (bufB) cGZWinDragAndDropManager;
    }

    // Before Init: BeginDrag, CancelDrag, EndDrag return false; IsDragging false; GetDragData null; SetDragData safe.
    ++ctx.cases;
    cGZWinDragData tmpA, tmpB;
    if ((slotcall::Slot(bufA, 5, PtrToU32(&tmpA), 0u) & 0xff) != (slotcall::Slot(bufB, 5, PtrToU32(&tmpB), 0u) & 0xff)) {
        ctx.Fail("BeginDrag uninit mismatch"); return;
    }
    if ((slotcall::Slot(bufA, 6) & 0xff) != (slotcall::Slot(bufB, 6) & 0xff)) { ctx.Fail("CancelDrag uninit"); return; }
    if ((slotcall::Slot(bufA, 7) & 0xff) != (slotcall::Slot(bufB, 7) & 0xff)) { ctx.Fail("EndDrag uninit"); return; }
    if ((slotcall::Slot(bufA, 8) & 0xff) != (slotcall::Slot(bufB, 8) & 0xff)) { ctx.Fail("IsDragging uninit"); return; }
    if (slotcall::Slot(bufA, 9) != 0 || slotcall::Slot(bufB, 9) != 0) { ctx.Fail("GetDragData uninit"); return; }
    slotcall::Slot(bufA, 10, PtrToU32(&tmpA));
    slotcall::Slot(bufB, 10, PtrToU32(&tmpB));

    // Init both.
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        slotcall::Slot(bufA, 3);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        slotcall::Slot(bufB, 3);
    }

    // InitDragData (slot 11) with buffers, then BeginDrag(waitForMove=false) -> attaches to mainWin with buffer size.
    ++ctx.cases;
    cRZVariant varA(static_cast<uint32_t>(0x12345678u));
    cRZVariant varB(static_cast<uint32_t>(0x12345678u));
    slotcall::Slot(bufA, 11, PtrToU32(&tmpA), 0x1111u, PtrToU32(&varA), PtrToU32(srcA.AsIface()),
                   cGZWinDragData::kButtonLeft, 5u, 7u, PtrToU32(&dbA), PtrToU32(&abA));
    slotcall::Slot(bufB, 11, PtrToU32(&tmpB), 0x1111u, PtrToU32(&varB), PtrToU32(srcB.AsIface()),
                   cGZWinDragData::kButtonLeft, 5u, 7u, PtrToU32(&dbB), PtrToU32(&abB));
    std::string why;
    if (!CompareDragData(&tmpA, &tmpB, srcA.AsIface(), srcB.AsIface(), tgtA.AsIface(), tgtB.AsIface(), &dbA, &dbB,
                         &abA, &abB, why)) {
        ctx.Fail("InitDragData mismatch: %s", why.c_str());
        return;
    }

    // BeginDrag(null) and BeginDrag(dragType==0) return true and don't start dragging.
    ++ctx.cases;
    if ((slotcall::Slot(bufA, 5, 0u, 0u) & 0xff) != 1 || (slotcall::Slot(bufB, 5, 0u, 0u) & 0xff) != 1) {
        ctx.Fail("BeginDrag(null) ret"); return;
    }
    cGZWinDragData zeroA, zeroB;
    if ((slotcall::Slot(bufA, 5, PtrToU32(&zeroA), 0u) & 0xff) != 1 ||
        (slotcall::Slot(bufB, 5, PtrToU32(&zeroB), 0u) & 0xff) != 1) {
        ctx.Fail("BeginDrag(zero) ret"); return;
    }
    if ((slotcall::Slot(bufA, 8) & 0xff) != 0 || (slotcall::Slot(bufB, 8) & 0xff) != 0) {
        ctx.Fail("IsDragging after zero"); return;
    }

    // BeginDrag with waitForMove=false -> AttachDragWindow with db size (48x36).
    ++ctx.cases;
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        slotcall::Slot(bufA, 5, PtrToU32(&tmpA), 0u);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        slotcall::Slot(bufB, 5, PtrToU32(&tmpB), 0u);
    }
    if ((slotcall::Slot(bufA, 8) & 0xff) != 1 || (slotcall::Slot(bufB, 8) & 0xff) != 1) {
        ctx.Fail("IsDragging after BeginDrag"); return;
    }
    if (!CompareObjects(bufA, bufB, why) || logA != logB) {
        ctx.Fail("BeginDrag(false) mismatch: %s | A=%s | B=%s", why.c_str(), FormatLog(logA).c_str(),
                 FormatLog(logB).c_str());
        return;
    }

    // SetDragData (slot 10) including self-assignment!
    ++ctx.cases;
    auto *ddA = static_cast<cGZWinDragData *>(U32ToPtr(slotcall::Slot(bufA, 9)));
    auto *ddB = static_cast<cGZWinDragData *>(U32ToPtr(slotcall::Slot(bufB, 9)));
    if (!CompareDragData(ddA, ddB, srcA.AsIface(), srcB.AsIface(), tgtA.AsIface(), tgtB.AsIface(), &dbA, &dbB, &abA,
                         &abB, why)) {
        ctx.Fail("BeginDrag DragData mismatch: %s", why.c_str());
        return;
    }
    slotcall::Slot(bufA, 10, PtrToU32(ddA));
    slotcall::Slot(bufB, 10, PtrToU32(ddB));
    if (!CompareDragData(ddA, ddB, srcA.AsIface(), srcB.AsIface(), tgtA.AsIface(), tgtB.AsIface(), &dbA, &dbB, &abA,
                         &abB, why)) {
        ctx.Fail("SetDragData(self) DragData mismatch: %s", why.c_str());
        return;
    }
    ddA->mTargetWin = tgtA.AsIface();
    ddB->mTargetWin = tgtB.AsIface();
    ddA->mCurrentX = 111;
    ddA->mCurrentY = 222;
    ddB->mCurrentX = 111;
    ddB->mCurrentY = 222;

    // BeginDrag while already dragging -> calls CancelDrag (sends kMsgDragCanceled), then sets waitForMove=true.
    // Also test HasCapture -> ReleaseCapture during CancelDrag.
    wmA.captureWindow = static_cast<cGZWin *>(static_cast<cGZWinDragAndDropManager *>(static_cast<void *>(bufA)));
    wmB.captureWindow = static_cast<cGZWin *>(static_cast<cGZWinDragAndDropManager *>(static_cast<void *>(bufB)));
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        slotcall::Slot(bufA, 5, PtrToU32(&tmpA), 1u);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        slotcall::Slot(bufB, 5, PtrToU32(&tmpB), 1u);
    }
    if (!CompareObjects(bufA, bufB, why) || logA != logB) {
        ctx.Fail("BeginDrag(re-enter) mismatch: %s | A=%s | B=%s", why.c_str(), FormatLog(logA).c_str(),
                 FormatLog(logB).c_str());
        return;
    }

    // CancelDrag while mPendingDrag==true: does NOT send kMsgDragCanceled, still clears drag data!
    ++ctx.cases;
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        slotcall::Slot(bufA, 6);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        slotcall::Slot(bufB, 6);
    }
    if (logA != logB || (slotcall::Slot(bufA, 8) & 0xff) != 0 || (slotcall::Slot(bufB, 8) & 0xff) != 0) {
        ctx.Fail("CancelDrag(pending) mismatch");
        return;
    }

    // AttachDragWindow with null mDragBuffer -> default 16x16 size, and EndDrag -> kMsgDragDropped.
    ++ctx.cases;
    tmpA.mDragBuffer = nullptr;
    tmpB.mDragBuffer = nullptr;
    mainA.children.clear();
    mainB.children.clear();
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        slotcall::Slot(bufA, 5, PtrToU32(&tmpA), 0u);
        slotcall::Slot(bufA, 7);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        slotcall::Slot(bufB, 5, PtrToU32(&tmpB), 0u);
        slotcall::Slot(bufB, 7);
    }
    if (!CompareObjects(bufA, bufB, why) || logA != logB) {
        ctx.Fail("BeginDrag(noBuf)+EndDrag mismatch: %s", why.c_str());
        return;
    }

    slotcall::Slot(bufA, 4);
    slotcall::Slot(bufB, 4);
    slotcall::Slot(bufA + 12, 3, 0u);
    slotcall::Slot(bufB + 12, 3, 0u);
}

// -----------------------------------------------------------------------------
// 4. SetWindowDraggableByID (0x96f509) & SetWindowDraggable (0x96f546)
// -----------------------------------------------------------------------------
DIFF_TEST(DragAndDrop_DraggableWindows, 0x96f546)
{
    EventLog logA, logB;
    FakeWinMgr wmA(&logA), wmB(&logB);
    FakeFramework fwA(&wmA), fwB(&wmB);
    FakeWin mainA(&logA, "main", 1), mainB(&logB, "main", 1);
    FakeWin childA(&logA, "child", 0x42), childB(&logB, "child", 0x42);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96f35b);
    mainA.children.push_back(childA.AsIface());
    mainB.children.push_back(childB.AsIface());

    alignas(8) uint8_t bufA[sizeof(cGZWinDragAndDropManager)]{};
    alignas(8) uint8_t bufB[sizeof(cGZWinDragAndDropManager)]{};
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        origCtor(bufA);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        ::new (bufB) cGZWinDragAndDropManager;
    }

    // Null root with null mainWin -> false.
    ++ctx.cases;
    if ((slotcall::Slot(bufA, 12, 0x42u, 0u, 1u) & 0xff) != 0 || (slotcall::Slot(bufB, 12, 0x42u, 0u, 1u) & 0xff) != 0) {
        ctx.Fail("null mainWin returned non-zero"); return;
    }

    wmA.mainWindow = &mainA;
    wmB.mainWindow = &mainB;

    // Missing child -> false.
    ++ctx.cases;
    if ((slotcall::Slot(bufA, 12, 0x99u, 0u, 1u) & 0xff) != 0 || (slotcall::Slot(bufB, 12, 0x99u, 0u, 1u) & 0xff) != 0) {
        ctx.Fail("missing child returned non-zero"); return;
    }

    // Found child via null root (GetMainWindow): first enable returns false, second returns true!
    ++ctx.cases;
    const uint32_t r1A = slotcall::Slot(bufA, 12, 0x42u, 0u, 1u);
    const uint32_t r1B = slotcall::Slot(bufB, 12, 0x42u, 0u, 1u);
    const uint32_t r2A = slotcall::Slot(bufA, 12, 0x42u, PtrToU32(mainA.AsIface()), 1u);
    const uint32_t r2B = slotcall::Slot(bufB, 12, 0x42u, PtrToU32(mainB.AsIface()), 1u);
    // Disable present -> true; disable absent -> true.
    const uint32_t r3A = slotcall::Slot(bufA, 12, 0x42u, PtrToU32(mainA.AsIface()), 0u);
    const uint32_t r3B = slotcall::Slot(bufB, 12, 0x42u, PtrToU32(mainB.AsIface()), 0u);
    const uint32_t r4A = slotcall::Slot(bufA, 13, PtrToU32(childA.AsIface()), 0u);
    const uint32_t r4B = slotcall::Slot(bufB, 13, PtrToU32(childB.AsIface()), 0u);

    if ((r1A & 0xff) != (r1B & 0xff) || (r1A & 0xff) != 0 || (r2A & 0xff) != (r2B & 0xff) || (r2A & 0xff) != 1 ||
        (r3A & 0xff) != (r3B & 0xff) || (r3A & 0xff) != 1 || (r4A & 0xff) != (r4B & 0xff) || (r4A & 0xff) != 1 ||
        logA != logB || childA.refCount != childB.refCount) {
        ctx.Fail("DraggableWindows mismatch | A=%s | B=%s", FormatLog(logA).c_str(), FormatLog(logB).c_str());
        return;
    }

    slotcall::Slot(bufA + 12, 3, 0u);
    slotcall::Slot(bufB + 12, 3, 0u);
}

// -----------------------------------------------------------------------------
// 5. FilterMessage (0x96f7e0) + PrepareSourceBufferFlag (0x9702f5)
// -----------------------------------------------------------------------------
DIFF_TEST(DragAndDrop_FilterMessage, 0x96f7e0)
{
    EventLog logA, logB;
    FakeWinMgr wmA(&logA), wmB(&logB);
    FakeFramework fwA(&wmA), fwB(&wmB);
    FakeWin mainA(&logA, "main"), mainB(&logB, "main");
    FakeWin w1A(&logA, "w1"), w1B(&logB, "w1");
    FakeWin w2A(&logA, "w2"), w2B(&logB, "w2");
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96f35b);
    wmA.mainWindow = &mainA;
    wmB.mainWindow = &mainB;
    wmA.RegisterWindow(&w1A);
    wmB.RegisterWindow(&w1B);

    alignas(8) uint8_t bufA[sizeof(cGZWinDragAndDropManager)]{};
    alignas(8) uint8_t bufB[sizeof(cGZWinDragAndDropManager)]{};
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        origCtor(bufA);
        slotcall::Slot(bufA, 3);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        ::new (bufB) cGZWinDragAndDropManager;
        slotcall::Slot(bufB, 3);
    }

    auto callFilter = [&](FakeWin &winA, FakeWin &winB, WindowMessage msg) -> bool {
        ++ctx.cases;
        uint32_t rA = 0, rB = 0;
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
            rA = slotcall::Slot(bufA + 4, 3, PtrToU32(winA.AsIface()), PtrToU32(&msg));
        }
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
            rB = slotcall::Slot(bufB + 4, 3, PtrToU32(winB.AsIface()), PtrToU32(&msg));
        }
        std::string why;
        if ((rA & 0xff) != (rB & 0xff) || slotcall::gStackSkew != 0 || logA != logB || !CompareObjects(bufA, bufB, why)) {
            ctx.Fail("FilterMessage(id=0x%x) mismatch: %s | A=%s | B=%s", msg.id, why.c_str(),
                     FormatLog(logA).c_str(), FormatLog(logB).c_str());
            return false;
        }
        return true;
    };

    // Unregistered window -> ignored.
    WindowMessage m{};
    m.id = WindowMessage::kMouseDown;
    m.param1 = 10;
    m.param2 = 20;
    if (!callFilter(w1A, w1B, m)) return;

    // Register w1 and w2.
    slotcall::Slot(bufA, 13, PtrToU32(w1A.AsIface()), 1u);
    slotcall::Slot(bufB, 13, PtrToU32(w1B.AsIface()), 1u);
    slotcall::Slot(bufA, 13, PtrToU32(w2A.AsIface()), 1u);
    slotcall::Slot(bufB, 13, PtrToU32(w2B.AsIface()), 1u);

    // kMouseDown -> sets pending drag; kMouseMove within threshold (<=3 px) -> false.
    if (!callFilter(w1A, w1B, m)) return;
    m.id = WindowMessage::kMouseMove;
    m.param1 = 13;
    m.param2 = 17;
    if (!callFilter(w1A, w1B, m)) return;

    // kMouseMove on a DIFFERENT registered window w2 -> clears mPendingDrag, returns false.
    m.param1 = 50;
    m.param2 = 50;
    if (!callFilter(w2A, w2B, m)) return;

    // Re-trigger kMouseDown on w1, then kMouseMove > 3 px on Y -> starts drag!
    w1A.flags |= cGZWin::kFlagOwnBuffer;
    w1B.flags |= cGZWin::kFlagOwnBuffer;
    m.id = WindowMessage::kMouseDown;
    m.param1 = 10;
    m.param2 = 20;
    if (!callFilter(w1A, w1B, m)) return;
    m.id = WindowMessage::kMouseMove;
    m.param1 = 10;
    m.param2 = 24;
    if (!callFilter(w1A, w1B, m)) return;

    // kKeyDown while dragging -> CancelDrag; kKeyDown while not dragging -> no-op.
    m.id = WindowMessage::kKeyDown;
    if (!callFilter(w1A, w1B, m)) return;
    if (!callFilter(w1A, w1B, m)) return;

    // kMouseDown then kMouseUp -> CancelDrag.
    m.id = WindowMessage::kMouseDown;
    if (!callFilter(w1A, w1B, m)) return;
    m.id = WindowMessage::kMouseUp;
    if (!callFilter(w1A, w1B, m)) return;

    // Unhandled message id -> false.
    m.id = WindowMessage::kTick;
    if (!callFilter(w1A, w1B, m)) return;

    slotcall::Slot(bufA, 4);
    slotcall::Slot(bufB, 4);
    slotcall::Slot(bufA + 12, 3, 0u);
    slotcall::Slot(bufB + 12, 3, 0u);
}

// -----------------------------------------------------------------------------
// 6. +36 Face Input Handlers: OnKeyDown (0x96fbd1), OnMouseDown/R (0x96fbf4), OnMouseUp (0x96febf),
//    OnMouseUpR (0x96fef9), OnCaptureChanged (0x96fba0), Draw (0x96ff38), DetachFromParent (0x9700d9)
// -----------------------------------------------------------------------------
DIFF_TEST(DragAndDrop_InputAndDraw, 0x96ff38)
{
    EventLog logA, logB;
    FakeWinMgr wmA(&logA), wmB(&logB);
    FakeFramework fwA(&wmA), fwB(&wmB);
    FakeWin parentA(&logA, "parent"), parentB(&logB, "parent");
    FakeWin srcA(&logA, "src"), srcB(&logB, "src");
    FakeBuffer dbA(&logA, "db", 20, 15), dbB(&logB, "db", 20, 15);
    FakeBuffer abA(&logA, "ab", 30, 25), abB(&logB, "ab", 30, 25);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96f35b);
    dbA.bounds = {2, 3, 22, 18};
    dbB.bounds = {2, 3, 22, 18};
    abA.bounds = {1, 2, 31, 27};
    abB.bounds = {1, 2, 31, 27};
    FakeDrawContext dcA(&logA), dcB(&logB);
    wmA.RegisterWindow(&srcA);
    wmB.RegisterWindow(&srcB);

    alignas(8) uint8_t bufA[sizeof(cGZWinDragAndDropManager)]{};
    alignas(8) uint8_t bufB[sizeof(cGZWinDragAndDropManager)]{};
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        origCtor(bufA);
        slotcall::Slot(bufA, 3);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        ::new (bufB) cGZWinDragAndDropManager;
        slotcall::Slot(bufB, 3);
    }

    auto *objA = static_cast<cGZWinDragAndDropManager *>(static_cast<void *>(bufA));
    auto *objB = static_cast<cGZWinDragAndDropManager *>(static_cast<void *>(bufB));
    objA->mDrawContext = &dcA;
    objB->mDrawContext = &dcB;
    objA->mLocalArea[0] = 5;
    objA->mLocalArea[1] = 7;
    objB->mLocalArea[0] = 5;
    objB->mLocalArea[1] = 7;

    // Draw when not dragging -> DetachFromParent (0x9700d9) removes from mParent and clears mParent.
    ++ctx.cases;
    objA->mParent = parentA.AsIface();
    objB->mParent = parentB.AsIface();
    slotcall::Slot(bufA + 36, 101);
    slotcall::Slot(bufB + 36, 101);
    if (objA->mParent != nullptr || objB->mParent != nullptr || logA != logB) {
        ctx.Fail("Draw(not dragging) mismatch");
        return;
    }

    // Draw when dragging: dropState=0 (db), dropState=1 (ab), dropState=2 (db), dropState=0 with null db.
    ++ctx.cases;
    objA->mDragData->mDragType = 1;
    objB->mDragData->mDragType = 1;
    objA->mDragData->mDragBuffer = &dbA;
    objB->mDragData->mDragBuffer = &dbB;
    objA->mDragData->mDropBuffer = &abA;
    objB->mDragData->mDropBuffer = &abB;
    for (uint32_t st : {0u, 1u, 2u}) {
        objA->mDragData->mDropState = st;
        objB->mDragData->mDropState = st;
        slotcall::Slot(bufA + 36, 101);
        slotcall::Slot(bufB + 36, 101);
    }
    objA->mDragData->mDropState = 0;
    objB->mDragData->mDropState = 0;
    objA->mDragData->mDragBuffer = nullptr;
    objB->mDragData->mDragBuffer = nullptr;
    slotcall::Slot(bufA + 36, 101);
    slotcall::Slot(bufB + 36, 101);
    if (logA != logB) {
        ctx.Fail("Draw(dragging) mismatch | A=%s | B=%s", FormatLog(logA).c_str(), FormatLog(logB).c_str());
        return;
    }

    auto resetDrag = [&](uint32_t btn, bool pending) {
        objA->mDragData->mDragType = 1;
        objB->mDragData->mDragType = 1;
        objA->mDragData->mSourceWin = srcA.AsIface();
        objB->mDragData->mSourceWin = srcB.AsIface();
        objA->mDragData->mButtonType = btn;
        objB->mDragData->mButtonType = btn;
        objA->mDragData->mPendingDrag = pending;
        objB->mDragData->mPendingDrag = pending;
    };

    auto runPair = [&](const char *label, auto fn) -> bool {
        ++ctx.cases;
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
            fn(bufA);
        }
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
            fn(bufB);
        }
        std::string why;
        if (logA != logB || !CompareObjects(bufA, bufB, why)) {
            ctx.Fail("%s mismatch: %s | A=%s | B=%s", label, why.c_str(), FormatLog(logA).c_str(),
                     FormatLog(logB).c_str());
            return false;
        }
        return true;
    };

    // OnKeyDown: non-ESC does nothing; ESC cancels.
    resetDrag(cGZWinDragData::kButtonLeft, false);
    if (!runPair("OnKeyDown(A)", [](uint8_t *b) { slotcall::Slot(b + 36, 151, 0x41u, 0u); })) return;
    if (!runPair("OnKeyDown(ESC)", [](uint8_t *b) { slotcall::Slot(b + 36, 151, 0x1bu, 0u); })) return;

    // OnMouseDown (155) and OnMouseDownR (156) cancel.
    resetDrag(cGZWinDragData::kButtonLeft, false);
    if (!runPair("OnMouseDown", [](uint8_t *b) { slotcall::Slot(b + 36, 155, 1u, 2u, 0u); })) return;
    resetDrag(cGZWinDragData::kButtonLeft, false);
    if (!runPair("OnMouseDownR", [](uint8_t *b) { slotcall::Slot(b + 36, 156, 1u, 2u, 0u); })) return;

    // OnMouseUp (157): wrong button -> no-op; left + active -> EndDrag; left + pending -> CancelDrag.
    resetDrag(cGZWinDragData::kButtonRight, false);
    if (!runPair("OnMouseUp(R)", [](uint8_t *b) { slotcall::Slot(b + 36, 157, 1u, 2u, 0u); })) return;
    resetDrag(cGZWinDragData::kButtonLeft, false);
    if (!runPair("OnMouseUp(L)", [](uint8_t *b) { slotcall::Slot(b + 36, 157, 1u, 2u, 0u); })) return;
    resetDrag(cGZWinDragData::kButtonLeft, true);
    if (!runPair("OnMouseUp(L,pend)", [](uint8_t *b) { slotcall::Slot(b + 36, 157, 1u, 2u, 0u); })) return;

    // OnMouseUpR (158): wrong button -> no-op; right + active -> EndDrag; right + pending -> CancelDrag.
    resetDrag(cGZWinDragData::kButtonLeft, false);
    if (!runPair("OnMouseUpR(L)", [](uint8_t *b) { slotcall::Slot(b + 36, 158, 1u, 2u, 0u); })) return;
    resetDrag(cGZWinDragData::kButtonRight, false);
    if (!runPair("OnMouseUpR(R)", [](uint8_t *b) { slotcall::Slot(b + 36, 158, 1u, 2u, 0u); })) return;
    resetDrag(cGZWinDragData::kButtonRight, true);
    if (!runPair("OnMouseUpR(R,pend)", [](uint8_t *b) { slotcall::Slot(b + 36, 158, 1u, 2u, 0u); })) return;

    // OnCaptureChanged (161): newCapture == self -> no-op; other -> CancelDrag.
    resetDrag(cGZWinDragData::kButtonLeft, false);
    if (!runPair("OnCaptureChanged(self)", [](uint8_t *b) { slotcall::Slot(b + 36, 161, 0u, PtrToU32(b + 36)); })) return;
    if (!runPair("OnCaptureChanged(other)", [](uint8_t *b) { slotcall::Slot(b + 36, 161, 0u, 0u); })) return;

    slotcall::Slot(bufA, 4);
    slotcall::Slot(bufB, 4);
    slotcall::Slot(bufA + 12, 3, 0u);
    slotcall::Slot(bufB + 12, 3, 0u);
}

// -----------------------------------------------------------------------------
// 7. OnMouseMove (0x96fc10), EnsureDragBuffers (0x96fa2d), FindTargetVisitor (0x9701e6), SendDragMessageStruct (0x9700fb)
// -----------------------------------------------------------------------------
DIFF_TEST(DragAndDrop_OnMouseMoveAndTargetSearch, 0x96fc10)
{
    EventLog logA, logB;
    FakeWinMgr wmA(&logA), wmB(&logB);
    FakeFramework fwA(&wmA), fwB(&wmB);
    FakeBuffer snapA(&logA, "snap", 40, 30), snapB(&logB, "snap", 40, 30);
    FakeBuffer srcBufA(&logA, "srcBuf", 40, 30), srcBufB(&logB, "srcBuf", 40, 30);
    FakeBuffer altBufA(&logA, "altBuf", 60, 50), altBufB(&logB, "altBuf", 60, 50);
    FakeGZCOM comA(&snapA, &logA), comB(&snapB, &logB);
    FakeCOMDirector dirA(&comA), dirB(&comB);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96f35b);

    FakeWin rootA(&logA, "root"), rootB(&logB, "root");
    FakeWin srcA(&logA, "src"), srcB(&logB, "src");
    FakeWin tgt1A(&logA, "tgt1"), tgt1B(&logB, "tgt1");
    FakeWin tgt2A(&logA, "tgt2"), tgt2B(&logB, "tgt2");
    FakeWin hiddenA(&logA, "hid"), hiddenB(&logB, "hid");
    FakeWin ignMouseA(&logA, "ign"), ignMouseB(&logB, "ign");

    srcA.parent = &rootA;
    srcB.parent = &rootB;
    srcA.buffer = &srcBufA;
    srcB.buffer = &srcBufB;
    hiddenA.flags = 0;
    hiddenB.flags = 0;
    ignMouseA.flags = cGZWin::kFlagVisible | cGZWin::kFlagIgnoresMouse;
    ignMouseB.flags = cGZWin::kFlagVisible | cGZWin::kFlagIgnoresMouse;
    tgt1A.screenRect = {0, 0, 100, 100};
    tgt1B.screenRect = {0, 0, 100, 100};
    tgt2A.screenRect = {10, 10, 60, 60};
    tgt2B.screenRect = {10, 10, 60, 60};
    tgt1A.children.push_back(tgt2A.AsIface());
    tgt1B.children.push_back(tgt2B.AsIface());

    wmA.RegisterWindow(&srcA);
    wmA.RegisterWindow(&tgt1A);
    wmA.RegisterWindow(&tgt2A);
    wmB.RegisterWindow(&srcB);
    wmB.RegisterWindow(&tgt1B);
    wmB.RegisterWindow(&tgt2B);

    alignas(8) uint8_t bufA[sizeof(cGZWinDragAndDropManager)]{};
    alignas(8) uint8_t bufB[sizeof(cGZWinDragAndDropManager)]{};
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        origCtor(bufA);
        slotcall::Slot(bufA, 3);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        ::new (bufB) cGZWinDragAndDropManager;
        slotcall::Slot(bufB, 3);
    }

    auto *objA = static_cast<cGZWinDragAndDropManager *>(static_cast<void *>(bufA));
    auto *objB = static_cast<cGZWinDragAndDropManager *>(static_cast<void *>(bufB));
    rootA.expectedDragMgr = bufA;
    rootB.expectedDragMgr = bufB;
    tgt1A.expectedDragMgr = bufA;
    tgt1B.expectedDragMgr = bufB;
    tgt2A.expectedDragMgr = bufA;
    tgt2B.expectedDragMgr = bufB;

    // Populate root children: src (skipped), self (skipped), hidden (skipped), ignMouse (skipped), tgt1 (contains tgt2).
    rootA.children = {srcA.AsIface(), As<ifaces::cIGZWin>(static_cast<cGZWin *>(objA)), hiddenA.AsIface(),
                      ignMouseA.AsIface(), tgt1A.AsIface()};
    rootB.children = {srcB.AsIface(), As<ifaces::cIGZWin>(static_cast<cGZWin *>(objB)), hiddenB.AsIface(),
                      ignMouseB.AsIface(), tgt1B.AsIface()};

    auto moveBoth = [&](int32_t x, int32_t y) -> bool {
        ++ctx.cases;
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            ImageGlobalGuard<kCOMDirectorGuardRva> gGuard(U32ToPtr(0x80000000u));
            ImageGlobalGuard<kCOMDirectorVTableRva> gDirVt(dirA.vt);
            ImageGlobalGuard<kCOMDirectorCOMFieldRva> gCom(&comA.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
            slotcall::Slot(bufA + 36, 159, static_cast<uint32_t>(x), static_cast<uint32_t>(y), 0u);
        }
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            ImageGlobalGuard<kCOMDirectorGuardRva> gGuard(U32ToPtr(0x80000000u));
            ImageGlobalGuard<kCOMDirectorVTableRva> gDirVt(dirB.vt);
            ImageGlobalGuard<kCOMDirectorCOMFieldRva> gCom(&comB.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
            slotcall::Slot(bufB + 36, 159, static_cast<uint32_t>(x), static_cast<uint32_t>(y), 0u);
        }
        std::string why;
        if (logA != logB || !CompareObjects(bufA, bufB, why)) {
            ctx.Fail("OnMouseMove(%d,%d) mismatch: %s | A=%s | B=%s", x, y, why.c_str(), FormatLog(logA).c_str(),
                     FormatLog(logB).c_str());
            return false;
        }
        return true;
    };

    // 1. Not dragging -> CancelDrag.
    if (!moveBoth(10, 10)) return;

    // 2. Pending drag -> returns true immediately.
    objA->mDragData->mDragType = 1;
    objB->mDragData->mDragType = 1;
    objA->mDragData->mSourceWin = srcA.AsIface();
    objB->mDragData->mSourceWin = srcB.AsIface();
    objA->mDragData->mOriginX = 10;
    objA->mDragData->mOriginY = 10;
    objB->mDragData->mOriginX = 10;
    objB->mDragData->mOriginY = 10;
    objA->mDragData->mPendingDrag = true;
    objB->mDragData->mPendingDrag = true;
    if (!moveBoth(10, 10)) return;

    // 3. Active drag with null buffers -> EnsureDragBuffers creates snapshot, resizes to 40x30, finds tgt2 (Enter+Move).
    objA->mDragData->mPendingDrag = false;
    objB->mDragData->mPendingDrag = false;
    objA->mSavedSourceOwnBuffer = true;
    objB->mSavedSourceOwnBuffer = true;
    if (!moveBoth(20, 20)) return;

    // 4. Move to (80, 80) -> transitions tgt2 -> tgt1 (Exit tgt2, Enter tgt1, Move tgt1), dropState=1 with altBuf (60x50).
    objA->mDragData->mDropBuffer = &altBufA;
    objB->mDragData->mDropBuffer = &altBufB;
    objA->mDragData->mDropState = 1;
    objB->mDragData->mDropState = 1;
    if (!moveBoth(80, 80)) return;

    // 5. Move outside all targets (200, 200) -> Exit tgt1, Move with null target.
    if (!moveBoth(200, 200)) return;

    // 6. Direct FindTargetVisitor edge cases (null child, null context).
    ++ctx.cases;
    auto origVisitor = ctx.Original<cIGZWin::ChildVisitor>(0x9701e6);
    if (origVisitor(nullptr, 0, nullptr, bufA) !=
        cGZWinDragAndDropManager::FindTargetVisitor(nullptr, 0, nullptr, objB)) {
        ctx.Fail("FindTargetVisitor(null child)"); return;
    }
    if (origVisitor(nullptr, 0, tgt1A.AsIface(), nullptr) !=
        cGZWinDragAndDropManager::FindTargetVisitor(nullptr, 0, tgt1B.AsIface(), nullptr)) {
        ctx.Fail("FindTargetVisitor(null ctx)"); return;
    }

    // 7. SendDragMessageStruct edge case: unregistered window / QI=false.
    ++ctx.cases;
    {
        WindowMessage wm{0x1234u, 0, 5, 6};
        tgt1A.allowMsgTargetQI = false;
        tgt1B.allowMsgTargetQI = false;
        auto origSendStruct =
            ctx.Original<void(__stdcall *)(ifaces::cIGZWin *, ifaces::cIGZWin *, WindowMessage *)>(0x9700fb);
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            origSendStruct(tgt1A.AsIface(), hiddenA.AsIface(), &wm);
        }
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            cGZWinDragAndDropManager::SendDragMessageStruct(tgt1B.AsIface(), hiddenB.AsIface(), &wm);
        }
        if (logA != logB) {
            ctx.Fail("SendDragMessageStruct edge mismatch");
            return;
        }
    }

    slotcall::Slot(bufA, 4);
    slotcall::Slot(bufB, 4);
    slotcall::Slot(bufA + 12, 3, 0u);
    slotcall::Slot(bufB + 12, 3, 0u);
}

// -----------------------------------------------------------------------------
// 8. Table-driven Slots Test across all 5 vtable faces (slotaudit coverage)
// -----------------------------------------------------------------------------
DIFF_TEST(DragAndDrop_Slots, 0x96ffcd)
{
    EventLog logA, logB;
    FakeWinMgr wmA(&logA), wmB(&logB);
    FakeFramework fwA(&wmA), fwB(&wmB);
    auto origCtor = ctx.Original<void *(__thiscall *)(void *)>(0x96f35b);

    alignas(8) uint8_t bufA[sizeof(cGZWinDragAndDropManager)]{};
    alignas(8) uint8_t bufB[sizeof(cGZWinDragAndDropManager)]{};
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
        origCtor(bufA);
    }
    {
        ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
        ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
        ::new (bufB) cGZWinDragAndDropManager;
    }

    struct SlotCase {
        const char *name;
        unsigned face;
        unsigned slot;
        unsigned argc;
        uint32_t args[4];
        bool byteRet;
    };

    void *qiOutA = nullptr;
    void *qiOutB = nullptr;
    WindowMessage dummyMsg{WindowMessage::kTick, 0, 0, 0};

    const SlotCase cases[] = {
        {"+0 Init", 0, 3, 0, {}, true},
        {"+0 IsDragging", 0, 8, 0, {}, true},
        {"+0 CancelDrag", 0, 6, 0, {}, true},
        {"+0 EndDrag", 0, 7, 0, {}, true},
        {"+0 SetWindowDraggableByID", 0, 12, 3, {0x123u, 0u, 1u}, true},
        {"+8 GetServiceID", 2, 3, 0, {}, false},
        {"+8 GetServicePriority", 2, 5, 0, {}, false},
        {"+8 GetServiceTickPriority", 2, 12, 0, {}, false},
        {"+8 Init", 2, 8, 0, {}, true},
        {"+36 Activate", 4, 4, 0, {}, true},
        {"+36 Draw", 4, 101, 0, {}, true},
        {"+36 OnKeyDown", 4, 151, 2, {0x1bu, 0u}, true},
        {"+36 OnMouseDown", 4, 155, 3, {0u, 0u, 0u}, true},
        {"+36 OnMouseDownR", 4, 156, 3, {0u, 0u, 0u}, true},
        {"+36 OnMouseUp", 4, 157, 3, {0u, 0u, 0u}, true},
        {"+36 OnMouseUpR", 4, 158, 3, {0u, 0u, 0u}, true},
        {"+36 OnMouseMove", 4, 159, 3, {0u, 0u, 0u}, true},
        {"+36 OnCaptureChanged", 4, 161, 2, {0u, 0u}, true},
        {"+36 Teardown", 4, 5, 0, {}, true},
        {"+8 Shutdown (uninit)", 2, 9, 0, {}, true},
        {"+0 Shutdown (uninit)", 0, 4, 0, {}, true},
    };

    for (const auto &c : cases) {
        ++ctx.cases;
        slotcall::gStackSkew = 0;
        uint32_t rA = 0, rB = 0;
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwA.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmA));
            rA = slotcall::CallChecked((*static_cast<void ***>(static_cast<void *>(bufA + kFaceOffsets[c.face])))[c.slot],
                                       bufA + kFaceOffsets[c.face], c.args, c.argc);
        }
        const int32_t skewA = slotcall::gStackSkew;
        slotcall::gStackSkew = 0;
        {
            ImageGlobalGuard<kFrameworkGlobalRva> gFw(&fwB.vptr);
            ImageGlobalGuard<kCachedWinMgrGlobalRva> gWm(static_cast<cIGZWinMgr *>(&wmB));
            rB = slotcall::CallChecked((*static_cast<void ***>(static_cast<void *>(bufB + kFaceOffsets[c.face])))[c.slot],
                                       bufB + kFaceOffsets[c.face], c.args, c.argc);
        }
        const int32_t skewB = slotcall::gStackSkew;
        const uint32_t mask = c.byteRet ? 0xffu : 0xffffffffu;
        if (skewA != 0 || skewB != 0 || (rA & mask) != (rB & mask)) {
            ctx.Fail("Slots case %s failed: skew=(%d,%d) ret=(0x%x,0x%x)", c.name, skewA, skewB, rA, rB);
            return;
        }
    }

    // Also exercise +4 FilterMessage and all 5 QueryInterface/AddRef/Release slots.
    // Keep a base ref so Release does not delete the stack-allocated buffers.
    slotcall::Slot(bufA, 1);
    slotcall::Slot(bufB, 1);
    for (int f = 0; f < 5; ++f) {
        ++ctx.cases;
        const uint32_t rA = slotcall::Slot(bufA + kFaceOffsets[f], 0, cIGZWin::kIid, PtrToU32(&qiOutA));
        const uint32_t rB = slotcall::Slot(bufB + kFaceOffsets[f], 0, cIGZWin::kIid, PtrToU32(&qiOutB));
        if ((rA & 0xff) != 1 || (rB & 0xff) != 1) { ctx.Fail("Slots QI face %d", f); return; }
        slotcall::Slot(bufA + kFaceOffsets[f], 2);
        slotcall::Slot(bufB + kFaceOffsets[f], 2);
    }
    ++ctx.cases;
    if ((slotcall::Slot(bufA + 4, 3, 0u, PtrToU32(&dummyMsg)) & 0xff) !=
        (slotcall::Slot(bufB + 4, 3, 0u, PtrToU32(&dummyMsg)) & 0xff)) {
        ctx.Fail("Slots +4 FilterMessage"); return;
    }

    slotcall::Slot(bufA + 12, 3, 0u);
    slotcall::Slot(bufB + 12, 3, 0u);
}
