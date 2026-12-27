// Differential tests for cTSWinProcGrid, cTSWinProcPopup, and cTSWinProcCustomerPopup (lane 261219bc, U1b).
// Every class is built with its real constructor and dispatches through compiler-emitted vtables on our side
// versus the game's original constructors/vtables on the original side, sharing the same heap and fake UI world.

#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ui_world_fx.h"
#include "vt_pairs.h"

#include "gz/cIGZMessageTarget.h"
#include "gz/cIGZWinScrollbar2.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZStopwatch.h"
#include "rz/cRZString.h"
#include "ui/cTSWinProcCustomerPopup.h"
#include "ui/cTSWinProcGrid.h"
#include "ui/cTSWinProcPopup.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <new>
#include <string>
#include <vector>

namespace grid_popup_test {

using cc_test::cfx::Fake;
using cc_test::cfx::gLog;
using cc_test::cfx::Hex;
using cc_test::cfx::Log;

// Register all 8 vtable pairs locally (never edit tests/vt_pairs.cpp).
const vtpair::Entry kVtPairs[] = {
    {"cTSWinProcGrid+0", cTSWinProcGrid::kOriginalVTable, &cTSWinProcGrid::OwnVTable},
    {"cTSWinProcGrid+8", cTSWinProcGrid::kOriginalGridVTable, &cTSWinProcGrid::OwnGridVTable},
    {"cTSWinProcGrid+12", cTSWinProcGrid::kOriginalMsgTargetVTable, &cTSWinProcGrid::OwnMsgTargetVTable},
    {"cTSWinProcPopup+0", cTSWinProcPopup::kOriginalVTable, &cTSWinProcPopup::OwnVTable},
    {"cTSWinProcPopup+8", cTSWinProcPopup::kOriginalFaceVTable, &cTSWinProcPopup::OwnFaceVTable},
    {"cTSWinProcCustomerPopup+0", cTSWinProcCustomerPopup::kOriginalVTable, &cTSWinProcCustomerPopup::OwnVTable},
    {"cTSWinProcCustomerPopup+8", cTSWinProcCustomerPopup::kOriginalPopupVTable,
     &cTSWinProcCustomerPopup::OwnPopupVTable},
    {"cTSWinProcCustomerPopup+144", cTSWinProcCustomerPopup::kOriginalCustomerVTable,
     &cTSWinProcCustomerPopup::OwnCustomerVTable},
};
REGISTER_VT_PAIRS(kVtPairs);

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

template <class R, class... A> R CallSlot(void *face, unsigned slot, A... a)
{
    auto fn = reinterpret_cast<R(__thiscall *)(void *, A...)>((*static_cast<void ***>(face))[slot]);
    return fn(face, a...);
}

uint32_t ReadU32(const void *p, size_t off)
{
    uint32_t v = 0;
    std::memcpy(&v, static_cast<const uint8_t *>(p) + off, 4);
    return v;
}

void *ReadVt(const void *obj)
{
    void *vt = nullptr;
    std::memcpy(&vt, obj, sizeof vt);
    return vt;
}

void WriteVt(void *obj, const void *vt) { std::memcpy(obj, &vt, sizeof vt); }

uint32_t U(const void *p) { return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(p)); }
std::string B(bool v) { return v ? "true" : "false"; }

std::string Fmt(const char *tag, uint32_t a = 0, uint32_t b = 0, uint32_t c = 0)
{
    char buf[96];
    std::snprintf(buf, sizeof(buf), "%s(%08x,%08x,%08x)", tag, a, b, c);
    return buf;
}

bool SameLogs(difftest::Context &ctx, const char *what, const std::vector<std::string> &orig,
              const std::vector<std::string> &ours)
{
    ++ctx.cases;
    for (size_t i = 0; i < orig.size() && i < ours.size(); ++i) {
        if (orig[i] != ours[i]) {
            ctx.Fail("%s differs at %zu:\n  orig=[%s]\n  ours=[%s]", what, i, orig[i].c_str(), ours[i].c_str());
            return false;
        }
    }
    if (orig.size() != ours.size()) {
        ctx.Fail("%s log length: orig=%zu ours=%zu", what, orig.size(), ours.size());
        return false;
    }
    return true;
}

// Deterministic fake performance counter shared by both original (patched 0x1c95c4) and ours (sPerformanceCounterOverride).
uint64_t gFakeTicks = 1000;
void FakePerfCounterOurs(uint64_t *out) { *out = gFakeTicks; }
int32_t __cdecl FakePerfCounterOrig(uint64_t *out)
{
    *out = gFakeTicks;
    return 1;
}

// Compute expected sound key hashes using verified StringKeyParser::Crc24 (0x9cbbdd) rather than duplicating
// the CRC24 algorithm, cross-checking cTSWinProcPopup's constexpr SoundKeyHash against the engine's CRC24.
uint32_t ExpectedSoundKey(const char *name) { return StringKeyParser::Crc24(name, true) | 0xff000000u; }

struct FakeWin;
std::map<void *, FakeWin *> gFakeWinByPtr;

// Stateful fake window for multi-step UI layout and message tests.
struct FakeWin {
    Fake fake;
    uint32_t id = 0;
    int32_t left = 0, top = 0, right = 100, bottom = 50;
    int32_t screenOffX = 0, screenOffY = 0;
    int32_t screenRectCache[4] = {};
    uint32_t flags = 3; // bit 0 = visible, bit 1 = enabled
    FakeWin *parent = nullptr;
    std::vector<FakeWin *> children;
    std::map<uint32_t, void *> childInterfaces;
    cRZString caption;
    bool destroyResult = true;
    bool logGeometry = true;

    FakeWin(const std::string &name, uint32_t winId, int32_t l, int32_t t, int32_t r, int32_t b)
        : fake(name.c_str()), id(winId), left(l), top(t), right(r), bottom(b)
    {
        gFakeWinByPtr[fake.get()] = this;
        InitHandlers();
    }

    ~FakeWin() { gFakeWinByPtr.erase(fake.get()); }

    FakeWin(const FakeWin &) = delete;
    FakeWin &operator=(const FakeWin &) = delete;

    void *get() { return fake.get(); }
    ifaces::cIGZWin *win() { return static_cast<ifaces::cIGZWin *>(fake.get()); }

    void AddChild(FakeWin *child)
    {
        child->parent = this;
        children.push_back(child);
    }

    void SetCaptionText(const char *text) { caption.FromChar(text); }

    int32_t ScreenLeft() const { return left + screenOffX; }
    int32_t ScreenTop() const { return top + screenOffY; }
    int32_t ScreenRight() const { return right + screenOffX; }
    int32_t ScreenBottom() const { return bottom + screenOffY; }

    FakeWin *FindById(uint32_t targetId)
    {
        for (FakeWin *c : children) {
            if (FakeWin *found = c->FindById(targetId)) return found;
        }
        return id == targetId ? this : nullptr;
    }

    FakeWin *FindMatching(void *predicate)
    {
        auto callPred = reinterpret_cast<bool(__thiscall *)(void *, void *)>((*static_cast<void ***>(predicate))[0]);
        if (callPred(predicate, get())) return this;
        for (FakeWin *c : children) {
            if (FakeWin *found = c->FindMatching(predicate)) return found;
        }
        return nullptr;
    }

    bool VisibleInTree() const
    {
        for (const FakeWin *w = this; w != nullptr; w = w->parent) {
            if ((w->flags & 1u) == 0) return false;
        }
        return true;
    }

    std::string RectStr() const
    {
        return "[" + std::to_string(left) + "," + std::to_string(top) + "," + std::to_string(right) + "," +
               std::to_string(bottom) + "]";
    }

    void InitHandlers()
    {
        namespace S = uiworld::slot;
        uiworld::CountRefs(fake);
        fake.On(S::kQueryInterface, 2, [this](void *, const uint32_t *a) {
            Log(fake.obj.label + ".QI(" + Hex(a[0]) + ")");
            if (a[0] == 0x22ba0121u || a[0] == 1u) {
                void *self = get();
                std::memcpy(reinterpret_cast<void *>(a[1]), &self, sizeof self);
                CallSlot<uint32_t>(self, S::kAddRef);
                return 1u;
            }
            return 0u;
        });
        fake.On(S::kWinGetParent, 0, [this](void *, const uint32_t *) { return parent ? U(parent->get()) : 0u; });
        fake.On(S::kWinInsertChild, 1, [this](void *, const uint32_t *a) {
            void *ptr = reinterpret_cast<void *>(a[0]);
            auto *child = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
            if (auto it = gFakeWinByPtr.find(ptr); it != gFakeWinByPtr.end()) it->second->parent = this;
            Log(fake.obj.label + ".InsertChild(" + (child ? child->label : "null") + ")");
            return 1u;
        });
        fake.On(S::kWinRemoveChild, 1, [this](void *, const uint32_t *a) {
            void *ptr = reinterpret_cast<void *>(a[0]);
            auto *child = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
            if (auto it = gFakeWinByPtr.find(ptr); it != gFakeWinByPtr.end() && it->second->parent == this) {
                it->second->parent = nullptr;
            }
            Log(fake.obj.label + ".RemoveChild(" + (child ? child->label : "null") + ")");
            return 1u;
        });
        fake.On(S::kWinDestroyWindow, 1, [this](void *, const uint32_t *a) {
            auto *child = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
            Log(fake.obj.label + ".DestroyWindow(" + (child ? child->label : "null") + ")");
            return destroyResult ? 1u : 0u;
        });
        fake.On(S::kWinBringToFront, 0, [this](void *, const uint32_t *) {
            Log(fake.obj.label + ".BringToFront");
            return 1u;
        });
        fake.On(S::kWinVisitChildren, 3, [this](void *, const uint32_t *a) {
            auto fn = reinterpret_cast<bool(__cdecl *)(void *, uint32_t, void *, void *)>(a[1]);
            void *ctxPtr = reinterpret_cast<void *>(a[2]);
            for (FakeWin *c : children) {
                if (!fn(get(), a[0], c->get(), ctxPtr)) return 0u;
            }
            return 1u;
        });
        fake.On(S::kWinGetDirectChildById, 1, [this](void *, const uint32_t *a) {
            for (FakeWin *c : children) {
                if (c->id == a[0]) return U(c->get());
            }
            return 0u;
        });
        fake.On(S::kWinGetChildById, 1, [this](void *, const uint32_t *a) {
            FakeWin *found = FindById(a[0]);
            return found ? U(found->get()) : 0u;
        });
        fake.On(S::kWinFindInTree, 1, [this](void *, const uint32_t *a) {
            FakeWin *found = FindMatching(reinterpret_cast<void *>(a[0]));
            return found ? U(found->get()) : 0u;
        });
        fake.On(S::kWinGetChildInterfaceDirect, 3, [this](void *, const uint32_t *a) {
            auto forwardQi = [&](void *target) -> uint32_t {
                void *out = nullptr;
                const bool ok = CallSlot<bool>(target, S::kQueryInterface, a[1], &out);
                if (ok) std::memcpy(reinterpret_cast<void *>(a[2]), &out, sizeof out);
                return ok ? 1u : 0u;
            };
            auto it = childInterfaces.find(a[0]);
            if (it != childInterfaces.end() && it->second != nullptr) return forwardQi(it->second);
            for (FakeWin *c : children) {
                if (c->id == a[0]) return forwardQi(c->get());
            }
            return 0u;
        });
        fake.On(S::kWinGetChildInterface, 3, [this](void *, const uint32_t *a) {
            auto forwardQi = [&](void *target) -> uint32_t {
                void *out = nullptr;
                const bool ok = CallSlot<bool>(target, S::kQueryInterface, a[1], &out);
                if (ok) std::memcpy(reinterpret_cast<void *>(a[2]), &out, sizeof out);
                return ok ? 1u : 0u;
            };
            auto it = childInterfaces.find(a[0]);
            if (it != childInterfaces.end() && it->second != nullptr) return forwardQi(it->second);
            if (FakeWin *found = FindById(a[0])) return forwardQi(found->get());
            return 0u;
        });
        fake.On(S::kWinGetWidth, 0, [this](void *, const uint32_t *) { return uint32_t(right - left); });
        fake.On(S::kWinGetHeight, 0, [this](void *, const uint32_t *) { return uint32_t(bottom - top); });
        fake.On(S::kWinGetLeft, 0, [this](void *, const uint32_t *) { return uint32_t(left); });
        fake.On(S::kWinGetTop, 0, [this](void *, const uint32_t *) { return uint32_t(top); });
        fake.On(S::kWinGetRight, 0, [this](void *, const uint32_t *) { return uint32_t(right); });
        fake.On(S::kWinGetBottom, 0, [this](void *, const uint32_t *) { return uint32_t(bottom); });
        fake.On(S::kWinGetArea, 1, [this](void *, const uint32_t *a) {
            int32_t *out = reinterpret_cast<int32_t *>(a[0]);
            out[0] = left;
            out[1] = top;
            out[2] = right;
            out[3] = bottom;
            return 0u;
        });
        fake.On(S::kWinGetScreenArea, 1, [this](void *, const uint32_t *a) {
            int32_t *out = reinterpret_cast<int32_t *>(a[0]);
            out[0] = ScreenLeft();
            out[1] = ScreenTop();
            out[2] = ScreenRight();
            out[3] = ScreenBottom();
            return 0u;
        });
        fake.On(S::kWinGetScreenAreaPtr, 0, [this](void *, const uint32_t *) {
            screenRectCache[0] = ScreenLeft();
            screenRectCache[1] = ScreenTop();
            screenRectCache[2] = ScreenRight();
            screenRectCache[3] = ScreenBottom();
            return U(screenRectCache);
        });
        fake.On(S::kWinSetWidth, 1, [this](void *, const uint32_t *a) {
            right = left + static_cast<int32_t>(a[0]);
            if (logGeometry) Log(fake.obj.label + ".SetWidth(" + std::to_string(int32_t(a[0])) + ")");
            return 0u;
        });
        fake.On(S::kWinSetHeight, 1, [this](void *, const uint32_t *a) {
            bottom = top + static_cast<int32_t>(a[0]);
            if (logGeometry) Log(fake.obj.label + ".SetHeight(" + std::to_string(int32_t(a[0])) + ")");
            return 0u;
        });
        fake.On(S::kWinSetSize, 2, [this](void *, const uint32_t *a) {
            right = left + static_cast<int32_t>(a[0]);
            bottom = top + static_cast<int32_t>(a[1]);
            if (logGeometry) {
                Log(fake.obj.label + ".SetSize(" + std::to_string(int32_t(a[0])) + "," +
                    std::to_string(int32_t(a[1])) + ")");
            }
            return 0u;
        });
        fake.On(S::kWinSetAreaRect, 1, [this](void *, const uint32_t *a) {
            const int32_t *r = reinterpret_cast<const int32_t *>(a[0]);
            left = r[0];
            top = r[1];
            right = r[2];
            bottom = r[3];
            if (logGeometry) Log(fake.obj.label + ".SetAreaRect(" + RectStr() + ")");
            return 0u;
        });
        fake.On(S::kWinSetArea, 4, [this](void *, const uint32_t *a) {
            left = static_cast<int32_t>(a[0]);
            top = static_cast<int32_t>(a[1]);
            right = static_cast<int32_t>(a[2]);
            bottom = static_cast<int32_t>(a[3]);
            if (logGeometry) Log(fake.obj.label + ".SetArea(" + RectStr() + ")");
            return 0u;
        });
        fake.On(S::kWinMoveTo, 2, [this](void *, const uint32_t *a) {
            const int32_t w = right - left;
            const int32_t h = bottom - top;
            left = static_cast<int32_t>(a[0]);
            top = static_cast<int32_t>(a[1]);
            right = left + w;
            bottom = top + h;
            if (logGeometry) Log(fake.obj.label + ".MoveTo(" + std::to_string(left) + "," + std::to_string(top) + ")");
            return 0u;
        });
        fake.On(S::kWinMoveBy, 2, [this](void *, const uint32_t *a) {
            const int32_t dx = static_cast<int32_t>(a[0]);
            const int32_t dy = static_cast<int32_t>(a[1]);
            left += dx;
            top += dy;
            right += dx;
            bottom += dy;
            if (logGeometry) Log(fake.obj.label + ".MoveBy(" + std::to_string(dx) + "," + std::to_string(dy) + ")");
            return 0u;
        });
        fake.On(S::kWinAddOffset, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) += ScreenLeft();
            *reinterpret_cast<int32_t *>(a[1]) += ScreenTop();
            return 0u;
        });
        fake.On(S::kWinContainsScreenPoint, 2, [this](void *, const uint32_t *a) {
            const int32_t x = static_cast<int32_t>(a[0]);
            const int32_t y = static_cast<int32_t>(a[1]);
            return (x >= ScreenLeft() && x <= ScreenRight() && y >= ScreenTop() && y <= ScreenBottom()) ? 1u : 0u;
        });
        fake.On(S::kWinGetID, 0, [this](void *, const uint32_t *) { return id; });
        fake.On(S::kWinSetID, 1, [this](void *, const uint32_t *a) {
            id = a[0];
            Log(fake.obj.label + ".SetID(" + Hex(id) + ")");
            return 0u;
        });
        fake.On(S::kWinIsFlagSet, 1, [this](void *, const uint32_t *a) { return (flags & a[0]) != 0 ? 1u : 0u; });
        fake.On(S::kWinSetFlag, 2, [this](void *, const uint32_t *a) {
            if ((a[1] & 0xffu) != 0) flags |= a[0];
            else flags &= ~a[0];
            Log(fake.obj.label + ".SetFlag(" + Hex(a[0]) + "," + std::to_string(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(S::kWinSetVisible, 1, [this](void *, const uint32_t *a) {
            if ((a[0] & 0xffu) != 0) flags |= 1u;
            else flags &= ~1u;
            Log(fake.obj.label + ".SetVisible(" + std::to_string(a[0] & 0xffu) + ")");
            return 0u;
        });
        fake.On(S::kWinHide, 0, [this](void *, const uint32_t *) {
            flags &= ~1u;
            Log(fake.obj.label + ".Hide");
            return 0u;
        });
        fake.On(S::kWinIsVisible, 0, [this](void *, const uint32_t *) { return (flags & 1u) != 0 ? 1u : 0u; });
        fake.On(S::kWinIsVisibleInTree, 0, [this](void *, const uint32_t *) { return VisibleInTree() ? 1u : 0u; });
        fake.On(S::kWinGetCaption, 0, [this](void *, const uint32_t *) { return U(caption.AsInterface()); });
        fake.On(S::kWinInvalidate, 0, [this](void *, const uint32_t *) {
            Log(fake.obj.label + ".Invalidate");
            return 1u;
        });
    }
};

// Stateful fake scrollbar (cIGZWinScrollbar2, iid 0x4b42da53).
struct FakeScrollbar {
    Fake fake;
    FakeWin win;
    int32_t value = 0;
    int32_t maxVal = 5;
    bool getMaxOk = true;
    void *containerImg = nullptr;
    void *thumbImg = nullptr;

    explicit FakeScrollbar(const std::string &name, uint32_t winId, int32_t l, int32_t t, int32_t r, int32_t b)
        : fake((name + ".sb").c_str()), win(name, winId, l, t, r, b)
    {
        namespace S = uiworld::slot;
        uiworld::CountRefs(fake);
        fake.On(S::kQueryInterface, 2, [this](void *, const uint32_t *a) {
            Log(fake.obj.label + ".QI(" + Hex(a[0]) + ")");
            if (a[0] == cIGZWinScrollbar2::kIID || a[0] == 1u) {
                void *self = fake.get();
                std::memcpy(reinterpret_cast<void *>(a[1]), &self, sizeof self);
                CallSlot<uint32_t>(self, S::kAddRef);
                return 1u;
            }
            return 0u;
        });
        fake.On(S::kScrollbarGetWindow, 0, [this](void *, const uint32_t *) { return U(win.get()); });
        fake.On(S::kScrollbarSetVertical, 1, [this](void *, const uint32_t *a) {
            Log(fake.obj.label + ".SetVertical(" + std::to_string(a[0]) + ")");
            return 1u;
        });
        fake.On(S::kScrollbarSetValue, 2, [this](void *, const uint32_t *a) {
            value = static_cast<int32_t>(a[0]);
            Log(fake.obj.label + ".SetValue(" + std::to_string(value) + "," + std::to_string(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(S::kScrollbarValue, 0, [this](void *, const uint32_t *) { return uint32_t(value); });
        fake.On(S::kScrollbarSetMinValue, 2, [this](void *, const uint32_t *a) {
            Log(fake.obj.label + ".SetMinValue(" + std::to_string(int32_t(a[0])) + "," +
                std::to_string(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(S::kScrollbarSetMaxValue, 2, [this](void *, const uint32_t *a) {
            maxVal = static_cast<int32_t>(a[0]);
            Log(fake.obj.label + ".SetMaxValue(" + std::to_string(maxVal) + "," + std::to_string(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(S::kScrollbarGetMaxValue, 1, [this](void *, const uint32_t *a) {
            if (!getMaxOk) return 0u;
            *reinterpret_cast<int32_t *>(a[0]) = maxVal;
            return 1u;
        });
        fake.On(S::kScrollbarSetVisibleRange, 2, [this](void *, const uint32_t *a) {
            Log(fake.obj.label + ".SetVisibleRange(" + std::to_string(int32_t(a[0])) + "," +
                std::to_string(a[1] & 0xffu) + ")");
            return 1u;
        });
        fake.On(S::kScrollbarSetContainerImage, 1, [this](void *, const uint32_t *a) {
            containerImg = reinterpret_cast<void *>(a[0]);
            auto *obj = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
            Log(fake.obj.label + ".SetContainerImage(" + (obj ? obj->label : "null") + ")");
            return 1u;
        });
        fake.On(S::kScrollbarGetContainerImage, 0, [this](void *, const uint32_t *) { return U(containerImg); });
        fake.On(S::kScrollbarSetThumbImage, 1, [this](void *, const uint32_t *a) {
            thumbImg = reinterpret_cast<void *>(a[0]);
            auto *obj = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
            Log(fake.obj.label + ".SetThumbImage(" + (obj ? obj->label : "null") + ")");
            return 1u;
        });
        fake.On(S::kScrollbarGetThumbImage, 0, [this](void *, const uint32_t *) { return U(thumbImg); });
    }
};

// Stateful fake thumbnail winproc answering cTSWinProcGridThumbnail (0x11670ab9).
struct FakeThumbProc {
    Fake fake;
    uint32_t itemId = 0;
    bool answerThumb = true;

    FakeThumbProc(const std::string &name, uint32_t id) : fake(name.c_str()), itemId(id)
    {
        namespace S = uiworld::slot;
        uiworld::CountRefs(fake);
        fake.On(S::kQueryInterface, 2, [this](void *, const uint32_t *a) {
            if (answerThumb && a[0] == 0x11670ab9u) {
                void *self = fake.get();
                std::memcpy(reinterpret_cast<void *>(a[1]), &self, sizeof self);
                CallSlot<uint32_t>(self, S::kAddRef);
                return 1u;
            }
            return 0u;
        });
        fake.On(S::kThumbGetItemId, 0, [this](void *, const uint32_t *) { return itemId; });
        fake.On(S::kThumbSetSelected, 1, [this](void *, const uint32_t *a) {
            Log(fake.obj.label + ".SetSelected(" + std::to_string(a[0] & 0xffu) + ")");
            return 0u;
        });
    }
};

// ---- Popup virtual hook recorders (shared between original vtable copy and our test subclass) ----

uint32_t gPopupScriptId = 0x12345678u;
uint32_t __fastcall RecPopupGetScript(void *)
{
    Log("popup.GetScriptInstance");
    return gPopupScriptId;
}
void __fastcall RecPopupBeforeShow(void *) { Log("popup.OnBeforeShow"); }
void __fastcall RecPopupBeforeHide(void *) { Log("popup.OnBeforeHide"); }

class TestPopup : public cTSWinProcPopup {
public:
    uint32_t GetScriptInstance() override
    {
        Log("popup.GetScriptInstance");
        return gPopupScriptId;
    }
    void OnBeforeShow() override { Log("popup.OnBeforeShow"); }
    void OnBeforeHide() override { Log("popup.OnBeforeHide"); }
};

// ---- Grid virtual hook recorders (shared between original vtable copy and our test subclass) ----

struct GridHooksState {
    uint32_t itemCount = 10;
    bool populateFailsAtMod = false;
    uint32_t failPopulateIndex = 0xffffffffu;
    uint32_t maxCreateCells = 100;
    uint32_t createdCells = 0;
    std::vector<std::unique_ptr<FakeWin>> cellWins;
    std::vector<std::unique_ptr<FakeThumbProc>> cellProcs;
    std::map<uint32_t, uint32_t> idToIndex; // if non-empty, overrides GetItemIndex
    bool allowReentrantCmd = false;
    uint32_t reentrantCmdId = 0;

    void Reset()
    {
        createdCells = 0;
        cellWins.clear();
        cellProcs.clear();
    }
};
GridHooksState *gGridState = nullptr;

uint32_t __fastcall RecGridGetItemCount(void *) { return gGridState->itemCount; }
bool __fastcall RecGridPopulateCell(void *, void *, cTSWinProcGrid::GridCell *cell, uint32_t index)
{
    Log("grid.PopulateCell(" + std::to_string(index) + ")");
    if (gGridState->populateFailsAtMod && index == gGridState->failPopulateIndex) return false;
    if (cell && cell->mWinProc) {
        for (auto &tp : gGridState->cellProcs) {
            if (tp->fake.get() == cell->mWinProc.Get()) tp->itemId = index;
        }
    }
    return true;
}
bool __fastcall RecGridCreateCell(void *, void *, ifaces::cIGZWin *parent, cTSWinProcGrid::GridCell *cell)
{
    const uint32_t n = gGridState->createdCells;
    Log("grid.CreateCell(" + std::to_string(n) + ",hasParent=" + B(parent != nullptr) + ")");
    if (n >= gGridState->maxCreateCells) return false;
    ++gGridState->createdCells;
    auto w = std::make_unique<FakeWin>("cellW" + std::to_string(n), 0x8000u + n, 0, 0, 40, 30);
    if (auto it = gFakeWinByPtr.find(parent); it != gFakeWinByPtr.end()) w->parent = it->second;
    auto p = std::make_unique<FakeThumbProc>("cellP" + std::to_string(n), n);
    cell->mWindow.Assign(w->win());
    cell->mWinProc.Assign(static_cast<cIGZWinProc *>(p->fake.get()));
    gGridState->cellWins.push_back(std::move(w));
    gGridState->cellProcs.push_back(std::move(p));
    return true;
}
uint32_t __fastcall RecGridGetItemIndex(void *, void *, uint32_t itemId)
{
    if (!gGridState->idToIndex.empty()) {
        auto it = gGridState->idToIndex.find(itemId);
        return it != gGridState->idToIndex.end() ? it->second : 0xffffffffu;
    }
    return itemId;
}
void __fastcall RecGridOnSizeChanged(void *) { Log("grid.OnSizeChanged"); }

// Re-entrancy probe for OnCommand (0x748b8a): calls OnCommand recursively once inside OnGridCommand.
bool __fastcall RecGridOnGridCommandReentrant(void *self, void *, ifaces::cIGZWin *win, const WindowMessage *msg)
{
    Log("grid.OnGridCommand(" + Hex(static_cast<uint32_t>(msg->param2)) + ")");
    if (gGridState->allowReentrantCmd) {
        gGridState->allowReentrantCmd = false;
        WindowMessage nested = *msg;
        nested.param2 = static_cast<int32_t>(gGridState->reentrantCmdId);
        const bool r = CallSlot<bool>(self, 13, win, &nested);
        Log("grid.nestedOnCommand(" + Hex(gGridState->reentrantCmdId) + ")=" + B(r));
    }
    return true;
}

class TestGrid : public cTSWinProcGrid {
public:
    uint32_t GetItemCount() override { return gGridState->itemCount; }
    bool PopulateCell(GridCell *cell, uint32_t index) override { return RecGridPopulateCell(this, nullptr, cell, index); }
    bool CreateCell(ifaces::cIGZWin *parent, GridCell *cell) override
    {
        return RecGridCreateCell(this, nullptr, parent, cell);
    }
    uint32_t GetItemIndex(uint32_t itemId) override { return RecGridGetItemIndex(this, nullptr, itemId); }
    void OnSizeChanged() override { Log("grid.OnSizeChanged"); }
};

struct PopupWorld {
    uiworld::Cells cells;
    Fake framework{"framework"}, winMgr{"winMgr"}, msgServer{"msgServer"}, soundSys{"soundSys"};
    FakeWin mainWin{"mainWin", 1, 0, 0, 800, 600};
    int32_t cursorX = 50, cursorY = 50;
    int32_t scaleDx = 0, scaleDy = 0;

    explicit PopupWorld(difftest::Context &ctx) : cells(ctx)
    {
        namespace S = uiworld::slot;
        uiworld::CountRefs(winMgr);
        uiworld::CountRefs(msgServer);
        uiworld::CountRefs(soundSys);

        framework.On(S::kFrameworkGetSystemService, 3, [](void *, const uint32_t *a) {
            Log("framework.GetSystemService(" + Hex(a[0]) + "," + Hex(a[1]) + ")");
            void *none = nullptr;
            std::memcpy(reinterpret_cast<void *>(a[2]), &none, sizeof none);
            return 0u;
        });
        winMgr.On(S::kWinMgrGetMainWindow, 0, [this](void *, const uint32_t *) {
            Log("winMgr.GetMainWindow");
            return U(mainWin.get());
        });
        winMgr.On(S::kWinMgrGetCursorPos, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) = cursorX;
            *reinterpret_cast<int32_t *>(a[1]) = cursorY;
            return 0u;
        });
        winMgr.On(S::kWinMgrScaleUp, 2, [this](void *, const uint32_t *a) {
            *reinterpret_cast<int32_t *>(a[0]) += scaleDx;
            *reinterpret_cast<int32_t *>(a[1]) += scaleDy;
            return 0u;
        });
        msgServer.On(S::kMsgServerAddNotification, 2, [](void *, const uint32_t *a) {
            auto *t = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
            Log("msgServer.AddNotification(" + (t ? t->label : "null") + "," + Hex(a[1]) + ")");
            return 1u;
        });
        msgServer.On(S::kMsgServerRemoveNotification, 2, [](void *, const uint32_t *a) {
            auto *t = reinterpret_cast<cc_test::cfx::Obj *>(a[0]);
            Log("msgServer.RemoveNotification(" + (t ? t->label : "null") + "," + Hex(a[1]) + ")");
            return 1u;
        });
        soundSys.On(S::kSndSysPostEvent, 5, [](void *, const uint32_t *a) {
            Log("soundSys.PostEvent(" + Hex(a[0]) + "," + Hex(a[1]) + "," + Hex(a[2]) + "," + Hex(a[3]) + "," +
                Hex(a[4]) + ")");
            return 1u;
        });

        cells.Set(uiworld::kCellFramework, framework.get());
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        cells.Set(uiworld::kCellMsgServer, msgServer.get());
        cells.Set(uiworld::kCellSoundSys, soundSys.get());
        cells.Set(uiworld::kCellPopupOpenSound, ExpectedSoundKey("ui_softwindow_open"));
        cells.Set(uiworld::kCellPopupCloseSound, ExpectedSoundKey("ui_softwindow_close"));
        // Stopwatch calibration: 0 overhead, mode 4 scale = 1.0f.
        cells.Set(cRZStopwatch::kOverheadRva, 0u);
        cells.Set(cRZStopwatch::kOverheadRva + 4, 0u);
        cells.Set(cRZStopwatch::kScalesRva + 2 * 4, 0x3f800000u); // 1.0f for mode 4
    }
};

struct StopwatchOverrideGuard {
    shape::CodePatch origCounter;
    StopwatchOverrideGuard() : origCounter(0x1c95c4, shape::CodeOf(&FakePerfCounterOrig))
    {
        cRZStopwatch::sPerformanceCounterOverride = &FakePerfCounterOurs;
    }
    ~StopwatchOverrideGuard() { cRZStopwatch::sPerformanceCounterOverride = nullptr; }
};

} // namespace grid_popup_test

using namespace grid_popup_test;

// =========================================================================================================
// 1. cTSWinProcCustomerPopup: ctor (0 & non-zero), vtables, GetScriptInstance, GetPopup, QI (3 faces), dtor
// =========================================================================================================

DIFF_TEST(TSWinProcCustomerPopup_LifecycleAndQI, 0x6f0bfe)
{
    // Also covers: 0x6f1015, 0x6f13fd, 0x6f2dd5, 0x6f2e15, 0x6f2e1d.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        for (uint32_t scriptArg : {0u, 0x12345678u, 0xabba8006u}) {
            void *obj = nullptr;
            if (side == 0) {
                obj = GameNew(cTSWinProcCustomerPopup::kSize);
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x6f0bfe)(obj, scriptArg);
            } else {
                obj = static_cast<void *>(new cTSWinProcCustomerPopup(scriptArg));
            }
            const auto expectSide = side ? vtpair::Side::Ours : vtpair::Side::Original;
            if (!vtpair::IsTableOf(ReadU32(obj, 0), expectSide, cTSWinProcCustomerPopup::kOriginalVTable) ||
                !vtpair::IsTableOf(ReadU32(obj, 8), expectSide, cTSWinProcCustomerPopup::kOriginalPopupVTable) ||
                !vtpair::IsTableOf(ReadU32(obj, 0x90), expectSide, cTSWinProcCustomerPopup::kOriginalCustomerVTable)) {
                ctx.Fail("cTSWinProcCustomerPopup vtables mismatch (side %d)", side);
                return;
            }
            void *popupFace = static_cast<uint8_t *>(obj) + 8;
            void *custFace = static_cast<uint8_t *>(obj) + 0x90;

            Log("script=" + Hex(CallSlot<uint32_t>(obj, 25)));
            void *gotPopup = CallSlot<void *>(custFace, 3);
            Log("getPopupOff=" + std::to_string(static_cast<uint8_t *>(gotPopup) - static_cast<uint8_t *>(obj)));

            // Ref hold so QI Release never reaches 0 early.
            CallSlot<uint32_t>(obj, 1);
            void *faces[3] = {obj, popupFace, custFace};
            const uint32_t iids[] = {cITSWinProcCustomerPopup::kIID, cITSWinProcPopup::kIID, 1u, 0xdeadbeefu};
            for (int f = 0; f < 3; ++f) {
                Log("qiNull=" + B(CallSlot<bool>(faces[f], 0, cITSWinProcCustomerPopup::kIID,
                                                 static_cast<void **>(nullptr))));
                for (uint32_t iid : iids) {
                    void *out = reinterpret_cast<void *>(uintptr_t(0x5a5a5a5au));
                    const bool ok = CallSlot<bool>(faces[f], 0, iid, &out);
                    const intptr_t rel = ok ? static_cast<uint8_t *>(out) - static_cast<uint8_t *>(obj) : -1;
                    Log(Fmt("qi", uint32_t(f), iid, ok ? uint32_t(rel) : 0xffffffffu) +
                        " refs=" + std::to_string(ReadU32(obj, 4)));
                    if (ok) CallSlot<uint32_t>(out, 2);
                }
            }
            // AddRef/Release via all 3 faces.
            Log("addRef8=" + std::to_string(CallSlot<uint32_t>(popupFace, 1)));
            Log("addRef90=" + std::to_string(CallSlot<uint32_t>(custFace, 1)));
            Log("rel90=" + std::to_string(CallSlot<uint32_t>(custFace, 2)));
            Log("rel8=" + std::to_string(CallSlot<uint32_t>(popupFace, 2)));

            // Deleting destructor frees cleanly.
            CallSlot<void *>(obj, 5, 1u);
        }
        logs[side] = gLog;
    }
    SameLogs(ctx, "cTSWinProcCustomerPopup", logs[0], logs[1]);
}

// =========================================================================================================
// 2. cTSWinProcPopup: ctor, QI, DoWinProcMessage, OnGenMessage5/6, LoadWindow, DestroyWindow,
//    Show/Hide/IsShown, RequestShow, setters, OnTick (all branches)
// =========================================================================================================

DIFF_TEST(TSWinProcPopup_LifecycleShowHideTick, 0x748d50)
{
    // Also covers: 0x748def, 0x748e86, 0x748f64, 0x7496dc, 0x749879, 0x7498ce, 0x748f8d, 0x748f02, 0x748f39,
    // 0x748fa8, 0x7495da, 0x748ffe, 0x74955a, 0x7495a7, 0x7495b9, 0x748ea8, 0x74965d, 0x74957a, 0x749596.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    StopwatchOverrideGuard swGuard;

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        gFakeTicks = 1000;
        PopupWorld world(ctx);

        void *origVtCopy[30];
        void *popup = nullptr;
        if (side == 0) {
            popup = GameNew(cTSWinProcPopup::kSize);
            ctx.Original<void *(__thiscall *)(void *)>(0x748d50)(popup);
            if (!vtpair::IsTableOf(ReadU32(popup, 0), vtpair::Side::Original, cTSWinProcPopup::kOriginalVTable) ||
                !vtpair::IsTableOf(ReadU32(popup, 8), vtpair::Side::Original, cTSWinProcPopup::kOriginalFaceVTable)) {
                ctx.Fail("cTSWinProcPopup ctor vtable mismatch");
                return;
            }
            std::memcpy(origVtCopy, ReadVt(popup), sizeof(origVtCopy));
            origVtCopy[25] = reinterpret_cast<void *>(&RecPopupGetScript);
            origVtCopy[26] = reinterpret_cast<void *>(&RecPopupBeforeShow);
            origVtCopy[27] = reinterpret_cast<void *>(&RecPopupBeforeHide);
            WriteVt(popup, origVtCopy);
        } else {
            popup = static_cast<void *>(static_cast<cTSWinProcPopup *>(new TestPopup()));
        }
        void *face = static_cast<uint8_t *>(popup) + 8;

        // QI on both faces.
        CallSlot<uint32_t>(popup, 1);
        for (int f = 0; f < 2; ++f) {
            void *qf = f == 0 ? popup : face;
            Log("qiNull=" + B(CallSlot<bool>(qf, 0, cITSWinProcPopup::kIID, static_cast<void **>(nullptr))));
            for (uint32_t iid : {cITSWinProcPopup::kIID, 1u, 0x42424242u}) {
                void *out = nullptr;
                const bool ok = CallSlot<bool>(qf, 0, iid, &out);
                Log("qi(" + std::to_string(f) + "," + Hex(iid) + ")=" + B(ok) + " off=" +
                    std::to_string(ok ? static_cast<uint8_t *>(out) - static_cast<uint8_t *>(popup) : -1));
                if (ok) CallSlot<uint32_t>(out, 2);
            }
        }

        // Empty-window checks.
        Log("isShown0=" + B(CallSlot<bool>(face, 7)));
        Log("destroy0=" + B(CallSlot<bool>(face, 4)));
        Log("ptrDelta0=" + std::to_string(CallSlot<int32_t>(popup, 29)));
        CallSlot<void>(face, 17, int32_t(12)); // SetPointerHeightDelta with no pointer
        CallSlot<void>(face, 6);               // Show with no window
        CallSlot<void>(face, 5);               // Hide with no window
        Log("tickNoWin=" + B(CallSlot<bool>(popup, 24, static_cast<void *>(nullptr))));

        // LoadWindow: with WinMgr, and without WinMgr.
        gPopupScriptId = 0x55aa1122u;
        Log("loadWithMgr=" + B(CallSlot<bool>(face, 3)));
        world.cells.Set(uiworld::kCellWinMgrCache, 0u);
        Log("loadNoMgr=" + B(CallSlot<bool>(face, 3)));
        world.cells.Set(uiworld::kCellWinMgrCache, world.winMgr.get());

        // Build popup window hierarchy: popupWin -> bodyWin(id 1), pointerWin(id 2) -> ptrChild1(id 1).
        FakeWin grandParent("grandParent", 10, 0, 0, 800, 600);
        FakeWin parentWin("parentWin", 11, 0, 0, 800, 600);
        grandParent.AddChild(&parentWin);
        FakeWin popupWin("popupWin", 20, 10, 20, 210, 170);
        FakeWin bodyWin("bodyWin", 1, 5, 10, 195, 110);
        FakeWin pointerWin("pointerWin", 2, 10, 115, 190, 145);
        FakeWin ptrChild1("ptrChild1", 1, 20, 0, 60, 20);
        pointerWin.AddChild(&ptrChild1);
        popupWin.AddChild(&bodyWin);
        popupWin.AddChild(&pointerWin);
        parentWin.AddChild(&popupWin);

        // OnGenMessage5: null window, then pointerAtBottom=true, then pointerAtBottom=false, then no pointer, then no body.
        WindowMessage msg{};
        Log("gen5Null=" + B(CallSlot<bool>(popup, 6, static_cast<void *>(nullptr), &msg)));
        Log("gen5Bottom=" + B(CallSlot<bool>(popup, 6, popupWin.get(), &msg)));
        Log("ptrDeltaBottom=" + std::to_string(CallSlot<int32_t>(popup, 29)));
        CallSlot<void>(face, 17, int32_t(15)); // SetPointerHeightDelta(+15)
        Log("ptrDeltaAfterSet=" + std::to_string(CallSlot<int32_t>(popup, 29)));

        // Re-attach with pointerAtBottom=false and different body/pointer control IDs.
        CallSlot<void>(face, 19, 2u, false); // SetPointerControl(2, false)
        CallSlot<void>(face, 18, 1u);        // SetBodyControlId(1)
        bodyWin.top = 40;
        bodyWin.bottom = 140;
        pointerWin.top = 10;
        pointerWin.bottom = 35;
        Log("gen5Top=" + B(CallSlot<bool>(popup, 6, popupWin.get(), &msg)));
        Log("bodyBottomMargin=" + std::to_string(static_cast<int32_t>(ReadU32(popup, 0x78))));

        // Re-attach with pointer having no child 1, and with missing body.
        pointerWin.children.clear();
        CallSlot<void>(face, 18, 999u); // body missing
        Log("gen5NoBody=" + B(CallSlot<bool>(popup, 6, popupWin.get(), &msg)));
        CallSlot<void>(face, 19, 999u, true); // pointer missing
        Log("gen5NoPtr=" + B(CallSlot<bool>(popup, 6, popupWin.get(), &msg)));

        // Restore full hierarchy for Show / Hide / DoWinProcMessage / OnTick.
        pointerWin.AddChild(&ptrChild1);
        CallSlot<void>(face, 18, 1u);
        CallSlot<void>(face, 19, 2u, true);
        CallSlot<bool>(popup, 6, popupWin.get(), &msg);

        // Show & Hide (with soundSys, already-shown/hidden no-op, without soundSys).
        CallSlot<void>(face, 8, int32_t(100), int32_t(100), 80u); // SetAnchorPosition
        CallSlot<void>(face, 6);                                  // Show
        Log("isShownAfterShow=" + B(CallSlot<bool>(face, 7)));
        CallSlot<void>(face, 6); // Show again -> no-op
        // DoWinProcMessage: unrelated id vs kMsgHidePopup.
        msg.id = 0x11111111u;
        Log("doMsgOther=" + B(CallSlot<bool>(popup, 3, popupWin.get(), &msg)));
        msg.id = cTSWinProcPopup::kMsgHidePopup;
        Log("doMsgHide=" + B(CallSlot<bool>(popup, 3, popupWin.get(), &msg)));
        Log("isShownAfterMsgHide=" + B(CallSlot<bool>(face, 7)));
        CallSlot<void>(face, 5); // Hide again -> no-op

        // Show/Hide without sound system.
        world.cells.Set(uiworld::kCellSoundSys, 0u);
        CallSlot<void>(face, 6);
        CallSlot<void>(face, 5);
        world.cells.Set(uiworld::kCellSoundSys, world.soundSys.get());

        // Setters: SetParentWindow, SetAvoidRect, UnionAvoidRect, SetAvoidPlacement, SetAutoHide, SetMinX, SetMaxX.
        CallSlot<void *>(face, 9, parentWin.get());
        int32_t r1[4] = {100, 100, 200, 200};
        int32_t r2[4] = {80, 120, 220, 180};
        int32_t r3[4] = {110, 90, 190, 250};
        CallSlot<void>(face, 10, r1);
        CallSlot<void>(face, 15, r2); // expands left & right
        CallSlot<void>(face, 15, r3); // expands top & bottom
        CallSlot<void>(face, 11, true, 0x10u);
        CallSlot<void>(face, 12, true);
        CallSlot<void>(face, 13, int32_t(10));
        CallSlot<void>(face, 14, int32_t(790));
        Log("avoidRect=" + std::to_string(int32_t(ReadU32(popup, 0x7c))) + "," +
            std::to_string(int32_t(ReadU32(popup, 0x80))) + "," +
            std::to_string(int32_t(ReadU32(popup, 0x84))) + "," +
            std::to_string(int32_t(ReadU32(popup, 0x88))));

        // RequestShow & OnTick hover delay paths.
        FakeWin triggerWin("triggerWin", 30, 50, 50, 150, 150);
        FakeWin triggerWin2("triggerWin2", 31, 50, 50, 150, 150);
        // 1) RequestShow(null) -> stopwatch not started.
        CallSlot<void>(face, 16, static_cast<void *>(nullptr), 500u);
        CallSlot<bool>(popup, 24, popupWin.get());
        // 2) RequestShow(trigger, 500), cursor inside, elapsed=200 (<500) -> still hidden; RequestShow same trigger -> no restart.
        world.cursorX = 100;
        world.cursorY = 100;
        CallSlot<void>(face, 16, triggerWin.get(), 500u);
        gFakeTicks = 1200;
        CallSlot<void>(face, 16, triggerWin.get(), 500u); // same trigger while running -> no-op
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownAt200=" + B(CallSlot<bool>(face, 7)));
        // 2b) RequestShow(triggerWin2, 500) while running -> DIFFERENT trigger MUST restart stopwatch!
        CallSlot<void>(face, 16, triggerWin2.get(), 500u);
        gFakeTicks = 1500; // only 300ms since restart (would be 500ms if not restarted!)
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownAfterSwitch300=" + B(CallSlot<bool>(face, 7)));
        // 3) elapsed=500 since restart (1700) -> Show()!
        gFakeTicks = 1700;
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownAt500=" + B(CallSlot<bool>(face, 7)));
        // 4) RequestShow while already shown -> no-op.
        CallSlot<void>(face, 16, triggerWin.get(), 500u);

        // OnTick while shown: cursor inside raw avoidRect -> stays shown.
        world.cursorX = 150;
        world.cursorY = 150;
        world.scaleDx = 500;
        world.scaleDy = 500;
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownCursorRawIn=" + B(CallSlot<bool>(face, 7)));

        // Cursor outside raw avoidRect, but ScaleUp lands inside -> stays shown.
        world.cursorX = 10;
        world.cursorY = 10;
        world.scaleDx = 120;
        world.scaleDy = 120;
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownCursorScaledIn=" + B(CallSlot<bool>(face, 7)));

        // Cursor outside both with autoHide=false -> stays shown even if parent hidden.
        CallSlot<void>(face, 12, false);
        world.scaleDx = 0;
        world.scaleDy = 0;
        grandParent.flags &= ~1u;
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownAutoHideOff=" + B(CallSlot<bool>(face, 7)));

        // autoHide=true with hidden ancestor -> Hide()!
        CallSlot<void>(face, 12, true);
        world.cursorX = 150;
        world.cursorY = 150;
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownHiddenAncestor=" + B(CallSlot<bool>(face, 7)));

        // Re-show with visible ancestor, then move cursor outside both rects -> Hide()!
        grandParent.flags |= 1u;
        CallSlot<void>(face, 6);
        world.cursorX = 5;
        world.cursorY = 5;
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownCursorOut=" + B(CallSlot<bool>(face, 7)));

        // OnTick hidden + running + cursor outside trigger -> stops stopwatch.
        CallSlot<void>(face, 16, triggerWin.get(), 100u);
        world.cursorX = 5;
        world.cursorY = 5;
        CallSlot<bool>(popup, 24, popupWin.get());
        gFakeTicks += 1000;
        world.cursorX = 100;
        world.cursorY = 100;
        CallSlot<bool>(popup, 24, popupWin.get());
        Log("shownAfterStopped=" + B(CallSlot<bool>(face, 7)));

        // DestroyWindow: with parent returning true, then false, then null parent.
        parentWin.destroyResult = true;
        Log("destroyTrue=" + B(CallSlot<bool>(face, 4)));
        parentWin.destroyResult = false;
        Log("destroyFalse=" + B(CallSlot<bool>(face, 4)));
        popupWin.parent = nullptr;
        Log("destroyNoParent=" + B(CallSlot<bool>(face, 4)));

        // OnGenMessage6: releases all 5 slots and removes notification; second call with null window is safe.
        Log("gen6=" + B(CallSlot<bool>(popup, 7, popupWin.get(), &msg)));
        Log("gen6Again=" + B(CallSlot<bool>(popup, 7, popupWin.get(), &msg)));

        // Re-populate all 5 held slots so ~cTSWinProcPopup (0x748def) actually releases every held object in dtor!
        CallSlot<bool>(popup, 6, popupWin.get(), &msg);
        CallSlot<void *>(face, 9, parentWin.get());
        CallSlot<void>(face, 16, triggerWin.get(), 100u);

        // Destroy popup cleanly.
        if (side == 0) {
            // Restore original vtable before calling deleting dtor.
            WriteVt(popup, ctx.image.At(cTSWinProcPopup::kOriginalVTable));
        }
        CallSlot<void *>(popup, 5, 1u);
        logs[side] = gLog;
    }
    SameLogs(ctx, "cTSWinProcPopup_LifecycleShowHideTick", logs[0], logs[1]);
}

// =========================================================================================================
// 3. cTSWinProcPopup::UpdateLayout (0x74904d) & SnapWindowToAnchor (0x741b8f / 0x748eeb)
// =========================================================================================================

DIFF_TEST(TSWinProcPopup_UpdateLayoutAndSnapAnchor, 0x74904d)
{
    // Also covers: 0x741b8f, 0x748eeb.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));
    StopwatchOverrideGuard swGuard;

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        PopupWorld world(ctx);

        // --- Direct SnapWindowToAnchor (0x741b8f) edge cases ---
        {
            FakeWin root("snapRoot", 100, 0, 0, 800, 600);
            FakeWin targetVis("targetVis", 0x1234, 200, 150, 260, 190);
            FakeWin targetHid("targetHid", 0x5678, 300, 250, 360, 290);
            targetHid.flags &= ~1u; // hidden: FindInTree filter rejects it, falls back to GetChildWindowFromIDRecursive!
            FakeWin dupHid("dupHid", 0x7777, 15, 25, 45, 55);
            dupHid.flags &= ~1u; // hidden duplicate first in tree
            FakeWin dupVis("dupVis", 0x7777, 420, 310, 480, 350); // visible duplicate second in tree
            FakeWin decoy("decoy", 0x9999, 10, 10, 20, 20);
            root.AddChild(&decoy);
            root.AddChild(&targetVis);
            root.AddChild(&targetHid);
            root.AddChild(&dupHid);
            root.AddChild(&dupVis);

            FakeWin pop("snapPop", 200, 10, 20, 110, 120);
            FakeWin anchor("snapAnchor", cTSWinProcPopup::kAnchorControlId, 30, 40, 50, 60);
            pop.AddChild(&anchor);

            auto callSnap = [&](ifaces::cIGZWin *w, ifaces::cIGZWin *r, uint32_t aid) {
                if (side == 0) {
                    return ctx.Original<bool(__cdecl *)(ifaces::cIGZWin *, ifaces::cIGZWin *, uint32_t)>(0x741b8f)(
                        w, r, aid);
                }
                return SnapWindowToAnchor(w, r, aid);
            };

            // Missing anchor child
            Log("snapNoAnchor=" + B(callSnap(pop.win(), root.win(), 0xbbbb)));
            // Valid "%08x:%c%c" hitting visible target via FindInTree
            anchor.SetCaptionText("00001234:lt");
            Log("snapVis=" + B(callSnap(pop.win(), root.win(), cTSWinProcPopup::kAnchorControlId)) + pop.RectStr());
            // Valid "%08x" hitting hidden target via GetChildWindowFromIDRecursive fallback
            anchor.SetCaptionText("00005678");
            const bool rHid = callSnap(pop.win(), root.win(), cTSWinProcPopup::kAnchorControlId);
            Log("snapHidFallback=" + B(rHid) + pop.RectStr());
            // Duplicate ID (hidden first, visible second): FindInTree filter MUST skip dupHid and pick dupVis!
            anchor.SetCaptionText("00007777:cm");
            const bool rDup = callSnap(pop.win(), root.win(), cTSWinProcPopup::kAnchorControlId);
            Log("snapDupVis=" + B(rDup) + pop.RectStr());
            // Non-existent target ID
            anchor.SetCaptionText("0000fedc:cm");
            Log("snapMiss=" + B(callSnap(pop.win(), root.win(), cTSWinProcPopup::kAnchorControlId)));
            // Zero target ID
            anchor.SetCaptionText("00000000");
            Log("snapZero=" + B(callSnap(pop.win(), root.win(), cTSWinProcPopup::kAnchorControlId)));
            // Null root -> uses WinMgr()->GetMainWindow()
            world.mainWin.AddChild(&targetVis);
            anchor.SetCaptionText("00001234:rb");
            Log("snapNullRoot=" + B(callSnap(pop.win(), nullptr, cTSWinProcPopup::kAnchorControlId)) + pop.RectStr());
            world.mainWin.children.clear();
        }

        // --- UpdateLayout (0x74904d) & SnapToAnchor (0x748eeb) ---
        void *popup = nullptr;
        if (side == 0) {
            popup = GameNew(cTSWinProcPopup::kSize);
            ctx.Original<void *(__thiscall *)(void *)>(0x748d50)(popup);
        } else {
            popup = static_cast<void *>(static_cast<cTSWinProcPopup *>(new TestPopup()));
        }
        void *face = static_cast<uint8_t *>(popup) + 8;

        // No window: UpdateLayout is a safe no-op.
        CallSlot<void>(popup, 28);

        FakeWin popupWin("popupWin", 20, 0, 0, 200, 150);
        FakeWin bodyWin("bodyWin", 1, 10, 10, 190, 100);
        FakeWin pointerWin("pointerWin", 2, 15, 105, 185, 140);
        FakeWin ptrChild1("ptrChild1", 1, 20, 0, 60, 20);
        pointerWin.AddChild(&ptrChild1);
        popupWin.AddChild(&bodyWin);
        popupWin.AddChild(&pointerWin);

        WindowMessage msg{};
        CallSlot<bool>(popup, 6, popupWin.get(), &msg);

        // Case A: pointerAtBottom=true, anchor placement (mUseAvoidRect=false), anchorWidth wide vs narrow.
        CallSlot<void>(face, 8, int32_t(400), int32_t(300), 50u);
        CallSlot<void>(popup, 28);
        Log("layoutA1=" + popupWin.RectStr() + " ptr=" + pointerWin.RectStr());

        CallSlot<void>(face, 8, int32_t(400), int32_t(300), 300u); // wider than body-2*inset -> clamped
        CallSlot<void>(popup, 28);
        Log("layoutA2=" + popupWin.RectStr() + " ptr=" + pointerWin.RectStr());

        // Case B: pointerAtBottom=false.
        CallSlot<void>(face, 19, 2u, false);
        bodyWin.top = 40;
        bodyWin.bottom = 130;
        pointerWin.top = 5;
        pointerWin.bottom = 35;
        CallSlot<bool>(popup, 6, popupWin.get(), &msg);
        CallSlot<void>(face, 8, int32_t(400), int32_t(300), 60u);
        CallSlot<void>(popup, 28);
        Log("layoutB=" + popupWin.RectStr() + " ptr=" + pointerWin.RectStr() + " body=" + bodyWin.RectStr());

        // Case C & E & G: NO pointer window — exercises else if (mUseAvoidRect) placement for all 4 flag combos
        // AND the 3-attempt intersection flip loop (vertical flip both flags, horizontal flip both flags, max attempts)!
        CallSlot<void>(face, 19, 999u, true);
        CallSlot<bool>(popup, 6, popupWin.get(), &msg);

        int32_t avoidMid[4] = {350, 250, 450, 350};
        CallSlot<void>(face, 10, avoidMid);
        for (uint32_t flags : {0u, 0x10u, 0x800000u, 0x800010u}) {
            CallSlot<void>(face, 11, true, flags);
            CallSlot<void>(popup, 28);
            Log("layoutC_" + Hex(flags) + "=" + popupWin.RectStr());
        }

        // Intersection flip loop: horizontal overlap (avoid left/right overlaps clamped popup, vertical does not enclose)
        // with kAlignRightOfAvoid both set and clear!
        int32_t avoidRightEdge[4] = {650, 260, 790, 300};
        CallSlot<void>(face, 10, avoidRightEdge);
        CallSlot<void>(face, 11, true, 0x10u); // right-of-avoid gets clamped back left onto avoidRightEdge -> flips left!
        CallSlot<void>(popup, 28);
        Log("layoutE_horizFlipR=" + popupWin.RectStr());

        int32_t avoidLeftEdge[4] = {10, 260, 150, 300};
        CallSlot<void>(face, 10, avoidLeftEdge);
        CallSlot<void>(face, 11, true, 0u); // left-of-avoid gets clamped back right onto avoidLeftEdge -> flips right!
        CallSlot<void>(popup, 28);
        Log("layoutE_horizFlipL=" + popupWin.RectStr());

        // Vertical overlap: avoidRect strictly taller than popup (or strictly shorter inside popup) -> flips Y!
        int32_t avoidTallBottom[4] = {300, 400, 450, 595};
        CallSlot<void>(face, 10, avoidTallBottom);
        CallSlot<void>(face, 11, true, 0x800010u); // below-avoid clamped up onto tall avoid -> flips above!
        CallSlot<void>(popup, 28);
        Log("layoutE_vertFlipB=" + popupWin.RectStr());

        int32_t avoidTallTop[4] = {300, 5, 450, 220};
        CallSlot<void>(face, 10, avoidTallTop);
        CallSlot<void>(face, 11, true, 0x10u); // above-avoid clamped down onto tall avoid -> flips below!
        CallSlot<void>(popup, 28);
        Log("layoutE_vertFlipT=" + popupWin.RectStr());

        // Huge avoidRect with non-zero parent screen offset so MoveTo still leaves the screen rect intersecting
        // avoidRect on iterations 1, 2, and 3, exercising all 3 flip attempts cleanly and stopping at attempts == 0.
        popupWin.screenOffX = -100;
        popupWin.screenOffY = -100;
        int32_t avoidHuge[4] = {-10, -10, 850, 850};
        CallSlot<void>(face, 10, avoidHuge);
        CallSlot<void>(face, 11, true, 0u);
        CallSlot<void>(popup, 28);
        Log("layoutE_huge=" + popupWin.RectStr());
        popupWin.screenOffX = 0;
        popupWin.screenOffY = 0;

        // Body present without pointer and mUseAvoidRect=false.
        CallSlot<void>(face, 11, false, 0u);
        CallSlot<void>(popup, 28);
        Log("layoutG_noPtr=" + popupWin.RectStr());

        // Re-attach pointer for Case D (screen clamping with pointer) & Case F (anchor snap).
        CallSlot<void>(face, 19, 2u, true);
        CallSlot<bool>(popup, 6, popupWin.get(), &msg);

        // Case D: screen clamping (left < minX, left < 0, right > maxX, right > mainW, top < 0, bottom > mainH).
        CallSlot<void>(face, 11, false, 0u);
        CallSlot<void>(face, 13, int32_t(25));  // minX = 25
        CallSlot<void>(face, 14, int32_t(775)); // maxX = 775
        CallSlot<void>(face, 8, int32_t(5), int32_t(-50), 40u);
        CallSlot<void>(popup, 28);
        Log("layoutD_leftTop=" + popupWin.RectStr());

        CallSlot<void>(face, 8, int32_t(790), int32_t(590), 40u);
        CallSlot<void>(popup, 28);
        Log("layoutD_rightBot=" + popupWin.RectStr());

        // Clear min/max to test 0 and mainW edges + ORIGINAL-BUG bottom overflow.
        CallSlot<void>(face, 13, static_cast<int32_t>(0x80000000u));
        CallSlot<void>(face, 14, 0x7fffffff);
        CallSlot<void>(face, 8, int32_t(-50), int32_t(650), 40u);
        CallSlot<void>(popup, 28);
        Log("layoutD_screenClamp=" + popupWin.RectStr());

        // Case F: anchor snap child 0xaaaa present inside popupWin + SnapToAnchor (slot 20).
        FakeWin snapTarget("snapTarget", 0x4321, 320, 240, 350, 270);
        world.mainWin.AddChild(&snapTarget);
        FakeWin anchorChild("anchorChild", cTSWinProcPopup::kAnchorControlId, 10, 10, 20, 20);
        anchorChild.SetCaptionText("00004321:cm");
        popupWin.AddChild(&anchorChild);
        CallSlot<void>(face, 11, false, 0u);
        CallSlot<void>(popup, 28);
        Log("layoutF_anchor=" + popupWin.RectStr());
        CallSlot<void>(face, 20, world.mainWin.get());
        Log("snapSlot20=" + popupWin.RectStr());
        world.mainWin.children.clear();

        CallSlot<bool>(popup, 7, popupWin.get(), &msg);
        CallSlot<void *>(popup, 5, 1u);
        logs[side] = gLog;
    }
    SameLogs(ctx, "cTSWinProcPopup_UpdateLayoutAndSnapAnchor", logs[0], logs[1]);
}

// =========================================================================================================
// 4. cTSWinProcGrid: ctor/dtor, vtables, QI (all 3 faces), populated cross-side container destroy,
//    AttachToWindow, GetWindowId, GetScrollbar*ImageId, IsAlternateToolbarMode
// =========================================================================================================

DIFF_TEST(TSWinProcGrid_LifecycleQIAndContainers, 0x74644d)
{
    // Also covers: 0x74668e, 0x601ed7, 0x74703e, 0x747044, 0x746fa0, 0x74705f, 0x746d19.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        uiworld::Cells cells(ctx);
        Fake toolbar("toolbar");
        int32_t panelMode = 0, seasonView = 0;
        toolbar.On(uiworld::slot::kToolbarPanelMode, 0, [&](void *, const uint32_t *) { return uint32_t(panelMode); });
        toolbar.On(uiworld::slot::kToolbarSeasonView, 0,
                   [&](void *, const uint32_t *) { return uint32_t(seasonView); });
        cells.Set(uiworld::kCellToolbar, toolbar.get());

        void *grid = nullptr;
        if (side == 0) {
            grid = GameNew(cTSWinProcGrid::kSize);
            ctx.Original<void *(__thiscall *)(void *)>(0x74644d)(grid);
        } else {
            grid = static_cast<void *>(new cTSWinProcGrid());
        }
        const auto expectSide = side ? vtpair::Side::Ours : vtpair::Side::Original;
        if (!vtpair::IsTableOf(ReadU32(grid, 0), expectSide, cTSWinProcGrid::kOriginalVTable) ||
            !vtpair::IsTableOf(ReadU32(grid, 8), expectSide, cTSWinProcGrid::kOriginalGridVTable) ||
            !vtpair::IsTableOf(ReadU32(grid, 12), expectSide, cTSWinProcGrid::kOriginalMsgTargetVTable)) {
            ctx.Fail("cTSWinProcGrid ctor vtable mismatch (side %d)", side);
            return;
        }
        void *gridFace = static_cast<uint8_t *>(grid) + 8;
        void *msgFace = static_cast<uint8_t *>(grid) + 12;

        // Check initial fields written by constructor.
        Log("initFields=" + std::to_string(ReadU32(grid, 0x1c)) + "," + std::to_string(ReadU32(grid, 0x20)) + "," +
            std::to_string(ReadU32(grid, 0x34)) + "," + std::to_string(ReadU32(grid, 0x44)) + "," +
            std::to_string(ReadU32(grid, 0x48)) + "," + std::to_string(ReadU32(grid, 0x4c)) + "," +
            std::to_string(ReadU32(grid, 0x50)) + "," + Hex(ReadU32(grid, 0xa8)));

        // QI on all 3 faces.
        CallSlot<uint32_t>(grid, 1);
        void *faces[3] = {grid, gridFace, msgFace};
        for (int f = 0; f < 3; ++f) {
            Log("qiNull=" + B(CallSlot<bool>(faces[f], 0, cITSWinProcGrid::kIID, static_cast<void **>(nullptr))));
            for (uint32_t iid : {cITSWinProcGrid::kIID, cIGZMessageTarget::kIid, 1u, 0x99999999u}) {
                void *out = nullptr;
                const bool ok = CallSlot<bool>(faces[f], 0, iid, &out);
                Log("qi(" + std::to_string(f) + "," + Hex(iid) + ")=" + B(ok) + " off=" +
                    std::to_string(ok ? static_cast<uint8_t *>(out) - static_cast<uint8_t *>(grid) : -1));
                if (ok) CallSlot<uint32_t>(out, 2);
            }
        }

        // Default virtuals + DoMessage + Track/Thumb image IDs.
        cGZMessage gm{};
        Log("doMsg=" + B(CallSlot<bool>(msgFace, 3, &gm)));
        Log("itemCount=" + std::to_string(CallSlot<uint32_t>(grid, 25)));
        Log("itemIdx=" + std::to_string(CallSlot<uint32_t>(grid, 31, 42u)));
        Log("trackImg=" + Hex(CallSlot<uint32_t>(grid, 42)));
        Log("thumbImg=" + Hex(CallSlot<uint32_t>(grid, 43)));

        // GetWindowId (null vs bound) & AttachToWindow (null, scriptId=0, scriptId=0x5555).
        auto getWinId = [&](void *g) {
            if (side == 0) return ctx.Original<uint32_t(__thiscall *)(void *)>(0x746fa0)(g);
            return static_cast<cTSWinProcGrid *>(g)->GetWindowId();
        };
        auto attachWin = [&](void *g, ifaces::cIGZWinGen *wg, uint32_t sid) {
            if (side == 0) return ctx.Original<bool(__thiscall *)(void *, ifaces::cIGZWinGen *, uint32_t)>(0x74705f)(g, wg, sid);
            return static_cast<cTSWinProcGrid *>(g)->AttachToWindow(wg, sid);
        };
        Log("winIdNull=" + Hex(getWinId(grid)));
        FakeWin idWin("idWin", 0x4567u, 0, 0, 100, 100);
        static_cast<cTSWinProcGrid *>(grid)->mWindow.Assign(idWin.win());
        Log("winIdBound=" + Hex(getWinId(grid)));
        static_cast<cTSWinProcGrid *>(grid)->mWindow.Assign(nullptr);
        Fake winGen("winGen");
        winGen.On(uiworld::slot::kWinGenSetWinProc, 1, [&](void *, const uint32_t *a) {
            Log("winGen.SetWinProc(same=" + B(reinterpret_cast<void *>(a[0]) == grid) + ")");
            return 1u;
        });
        Log("attachNull=" + B(attachWin(grid, nullptr, 0x1111u)));
        const bool attZero1 = attachWin(grid, static_cast<ifaces::cIGZWinGen *>(winGen.get()), 0u);
        Log("attachZero1=" + B(attZero1) + " sid=" + Hex(ReadU32(grid, 0x9c)));
        const bool attId = attachWin(grid, static_cast<ifaces::cIGZWinGen *>(winGen.get()), 0x7777u);
        Log("attachId=" + B(attId) + " sid=" + Hex(ReadU32(grid, 0x9c)));
        const bool attZero2 = attachWin(grid, static_cast<ifaces::cIGZWinGen *>(winGen.get()), 0u);
        Log("attachZero2=" + B(attZero2) + " sid=" + Hex(ReadU32(grid, 0x9c)));

        // IsAlternateToolbarMode across PanelMode x SeasonView combos.
        for (int32_t pm : {0, 2, 3, 4, 5}) {
            for (int32_t sv : {0, 1, 2, 3}) {
                panelMode = pm;
                seasonView = sv;
                const bool alt = side == 0 ? ctx.Original<bool(__cdecl *)()>(0x746d19)()
                                           : cTSWinProcGrid::IsAlternateToolbarMode();
                Log("alt(" + std::to_string(pm) + "," + std::to_string(sv) + ")=" + B(alt));
            }
        }

        CallSlot<void *>(grid, 5, 1u);
        logs[side] = gLog;
    }
    if (!SameLogs(ctx, "TSWinProcGrid_LifecycleQI", logs[0], logs[1])) return;

    // Cross-side allocator-boundary test: populated mWindow, mCells, mActiveCommands, mSelectedIds built by one side,
    // destroyed by the other via both flags=1 (heap delete) and flags=0 (in-place dtor, no operator delete).
    // Verifies CRT std::allocator ABI parity (0 leaked blocks) AND identical Release side-effect logs across all paths.
    std::vector<std::string> destroyLogs[4];
    for (int builtBy = 0; builtBy < 2; ++builtBy) {
        for (int destroyedBy = 0; destroyedBy < 2; ++destroyedBy) {
            FakeWin mw("mw", 99, 0, 0, 100, 100);
            FakeWin w0("cw0", 1, 0, 0, 10, 10), w1("cw1", 2, 0, 0, 10, 10);
            FakeThumbProc p0("cp0", 10), p1("cp1", 20);
            gLog.clear();
            difftest::AllocationCounter count;
            void *raw = GameNew(cTSWinProcGrid::kSize);
            if (builtBy == 0) ctx.Original<void *(__thiscall *)(void *)>(0x74644d)(raw);
            else ::new (raw) cTSWinProcGrid();

            auto *g = static_cast<cTSWinProcGrid *>(raw);
            g->mWindow.Assign(mw.win());
            cTSWinProcGrid::GridCell c0, c1;
            c0.mWindow.Assign(w0.win());
            c0.mWinProc.Assign(static_cast<cIGZWinProc *>(p0.fake.get()));
            c1.mWindow.Assign(w1.win());
            c1.mWinProc.Assign(static_cast<cIGZWinProc *>(p1.fake.get()));
            g->mCells.push_back(c0);
            g->mCells.push_back(c1);
            for (uint32_t k = 0; k < 20; ++k) g->mActiveCommands[k * 13u + 1u] = (k & 1u) != 0;
            for (uint32_t s = 0; s < 16; ++s) g->mSelectedIds.insert(s * 7u + 3u);
            c0.mWindow.Assign(nullptr);
            c0.mWinProc.Assign(nullptr);
            c1.mWindow.Assign(nullptr);
            c1.mWinProc.Assign(nullptr);

            gLog.clear();
            if (destroyedBy == 0) {
                ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x601ed7)(raw, 1u);
            } else {
                cTSWinProcGridAdapters::DeletingDestructor(g, nullptr, 1u);
            }
            count.Stop();
            destroyLogs[builtBy * 2 + destroyedBy] = gLog;
            ++ctx.cases;
            if (count.Blocks() != 0) {
                ctx.Fail("cTSWinProcGrid cross-side destroy (built=%d, destroyed=%d) leaked %lld blocks", builtBy,
                         destroyedBy, count.Blocks());
                return;
            }
        }
    }
    for (int i = 1; i < 4; ++i) {
        if (!SameLogs(ctx, "TSWinProcGrid_CrossSideRelease", destroyLogs[0], destroyLogs[i])) return;
    }

    // Deleting destructor 0x601ed7 with flags=0 (in-place destruction on stack storage; skips operator delete).
    std::vector<std::string> flags0Logs[2];
    for (int side = 0; side < 2; ++side) {
        FakeWin mw("mw0", 99, 0, 0, 100, 100);
        FakeWin w0("cw0", 1, 0, 0, 10, 10);
        FakeThumbProc p0("cp0", 10);
        alignas(8) uint8_t stackBuf[cTSWinProcGrid::kSize];
        difftest::AllocationCounter count;
        if (side == 0) ctx.Original<void *(__thiscall *)(void *)>(0x74644d)(stackBuf);
        else ::new (stackBuf) cTSWinProcGrid();

        auto *g = reinterpret_cast<cTSWinProcGrid *>(stackBuf);
        g->mWindow.Assign(mw.win());
        cTSWinProcGrid::GridCell c0;
        c0.mWindow.Assign(w0.win());
        c0.mWinProc.Assign(static_cast<cIGZWinProc *>(p0.fake.get()));
        g->mCells.push_back(c0);
        g->mActiveCommands[7u] = true;
        g->mSelectedIds.insert(3u);
        c0.mWindow.Assign(nullptr);
        c0.mWinProc.Assign(nullptr);

        gLog.clear();
        void *ret = side == 0 ? ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x601ed7)(stackBuf, 0u)
                              : static_cast<void *>(cTSWinProcGridAdapters::DeletingDestructor(g, nullptr, 0u));
        count.Stop();
        flags0Logs[side] = gLog;
        ++ctx.cases;
        if (ret != stackBuf) {
            ctx.Fail("cTSWinProcGrid deleting dtor flags=0 returned wrong pointer (side %d)", side);
            return;
        }
        if (count.Blocks() != 0) {
            ctx.Fail("cTSWinProcGrid deleting dtor flags=0 leaked %lld blocks (side %d)", count.Blocks(), side);
            return;
        }
    }
    SameLogs(ctx, "TSWinProcGrid_DeletingDtorFlags0", flags0Logs[0], flags0Logs[1]);
}

// =========================================================================================================
// 5. cTSWinProcGrid: non-virtual helpers (flags, selection, scrolling, visibility, margins, expand button,
//    SyncCellSelection, SyncAllCellSelections, PruneInvalidSelections, SetScrollbarOrientation)
// =========================================================================================================

DIFF_TEST(TSWinProcGrid_HelpersSelectionAndScroll, 0x747d0e)
{
    // Also covers: 0x7467f7, 0x746838, 0x74689f, 0x746e3d, 0x746ebb, 0x746ecd, 0x746ee5, 0x746fb2, 0x746fc6,
    // 0x746fdf, 0x746ff7, 0x74708e, 0x7470b8, 0x747d75, 0x747d8b, 0x747e1c, 0x7486c3, 0x7486e4, 0x748759,
    // 0x748775, 0x7467e0.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        GridHooksState state;
        state.itemCount = 12;
        gGridState = &state;

        uiworld::Cells cells(ctx);
        Fake winMgr("winMgr"), cursorMgr("cursorMgr");
        FakeWin mainWin("mainWin", 1, 0, 0, 1024, 768);
        cursorMgr.On(uiworld::slot::kCursorPushAuto, 1, [](void *, const uint32_t *a) {
            Log("cursorMgr.PushAuto(" + Hex(a[0]) + ")");
            return 1u;
        });
        cursorMgr.On(uiworld::slot::kCursorPopAuto, 0, [](void *, const uint32_t *) {
            Log("cursorMgr.PopAuto");
            return 1u;
        });
        winMgr.On(uiworld::slot::kWinMgrGetMainWindow, 0, [&](void *, const uint32_t *) { return U(mainWin.get()); });
        winMgr.On(uiworld::slot::kWinMgrGetCursorManager, 0,
                  [&](void *, const uint32_t *) { return U(cursorMgr.get()); });
        winMgr.On(uiworld::slot::kWinMgrPostWinMessage, 5, [](void *, const uint32_t *a) {
            Log("winMgr.PostWinMessage(id=" + Hex(a[1]) + ",a=" + Hex(a[2]) + ",b=" + Hex(a[3]) + ")");
            return 0u;
        });
        winMgr.On(13, 2, [](void *, const uint32_t *a) {
            const auto *m = reinterpret_cast<const WindowMessage *>(a[1]);
            Log("winMgr.PostWinMessageStruct(id=" + Hex(m->id) + ",p1=" + Hex(static_cast<uint32_t>(m->param1)) +
                ",p2=" + Hex(static_cast<uint32_t>(m->param2)) + ",p3=" + Hex(static_cast<uint32_t>(m->param3)) + ")");
            return 0u;
        });
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());

        void *origVt[46];
        void *grid = nullptr;
        if (side == 0) {
            grid = GameNew(cTSWinProcGrid::kSize);
            std::memset(grid, 0, cTSWinProcGrid::kSize); // original 0x74644d leaves MarginPair arrays uninitialized (DEVIATION(init))
            ctx.Original<void *(__thiscall *)(void *)>(0x74644d)(grid);
            std::memcpy(origVt, ReadVt(grid), sizeof(origVt));
            origVt[25] = reinterpret_cast<void *>(&RecGridGetItemCount);
            origVt[27] = reinterpret_cast<void *>(&RecGridPopulateCell);
            origVt[28] = reinterpret_cast<void *>(&RecGridCreateCell);
            origVt[31] = reinterpret_cast<void *>(&RecGridGetItemIndex);
            origVt[41] = reinterpret_cast<void *>(&RecGridOnSizeChanged);
            WriteVt(grid, origVt);
        } else {
            grid = static_cast<void *>(static_cast<cTSWinProcGrid *>(new TestGrid()));
        }
        auto *g = static_cast<cTSWinProcGrid *>(grid);

        FakeWin rootWin("rootWin", 0x999, 0, 0, 400, 200);
        FakeWin expBtn("expBtn", 0x1009, 360, 10, 390, 30);
        FakeScrollbar sb0("sb0", 0x1008, 10, 170, 390, 190);
        FakeScrollbar sb1("sb1", 0x2008, 10, 170, 390, 190);
        g->mWindow.Assign(rootWin.win());
        g->mExpandBtn[0].Assign(expBtn.win());
        g->mScrollbar[0].Assign(static_cast<cIGZWinScrollbar2 *>(sb0.fake.get()));
        g->mScrollbar[1].Assign(static_cast<cIGZWinScrollbar2 *>(sb1.fake.get()));
        g->mVisibleCellCount = 4;
        g->mMaxCells[0] = 4;
        g->mMaxCells[1] = 8;
        g->mRows[0] = 1;
        g->mRows[1] = 2;

        // Populate 4 cells matching mVisibleCellCount = 4 (cell 2 has non-thumb proc to test QI failure).
        FakeWin cw0("cw0", 1, 0, 0, 40, 30), cw1("cw1", 2, 0, 0, 40, 30), cw2("cw2", 3, 0, 0, 40, 30),
            cw3("cw3", 4, 0, 0, 40, 30);
        FakeThumbProc tp0("tp0", 1u), tp1("tp1", 2u), tp2("tp2", 3u), tp3("tp3", 4u);
        tp2.answerThumb = false;
        cTSWinProcGrid::GridCell cellsArr[4];
        cellsArr[0].mWindow.Assign(cw0.win());
        cellsArr[0].mWinProc.Assign(static_cast<cIGZWinProc *>(tp0.fake.get()));
        cellsArr[1].mWindow.Assign(cw1.win());
        cellsArr[1].mWinProc.Assign(static_cast<cIGZWinProc *>(tp1.fake.get()));
        cellsArr[2].mWindow.Assign(cw2.win());
        cellsArr[2].mWinProc.Assign(static_cast<cIGZWinProc *>(tp2.fake.get()));
        cellsArr[3].mWindow.Assign(cw3.win());
        cellsArr[3].mWinProc.Assign(static_cast<cIGZWinProc *>(tp3.fake.get()));
        g->mCells.assign(cellsArr, cellsArr + 4);
        for (auto &c : cellsArr) {
            c.mWindow.Assign(nullptr);
            c.mWinProc.Assign(nullptr);
        }

        // Helper wrappers dispatching to original RVA vs ours.
        auto hasFlags = [&](uint32_t m, bool all) {
            return side == 0 ? ctx.Original<bool(__thiscall *)(void *, uint32_t, bool)>(0x7467f7)(grid, m, all)
                             : g->HasFlags(m, all);
        };
        auto setFlags = [&](uint32_t m, bool v) {
            if (side == 0) ctx.Original<void(__thiscall *)(void *, uint32_t, bool)>(0x747d0e)(grid, m, v);
            else g->SetFlags(m, v);
        };
        auto getSelMode = [&]() {
            return side == 0 ? ctx.Original<uint8_t(__thiscall *)(void *)>(0x746ff7)(grid) : g->GetSelectionMode();
        };
        auto setSelMode = [&](uint32_t mode) {
            if (side == 0) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x747e1c)(grid, mode);
            else g->SetSelectionMode(mode);
        };
        auto setItemSel = [&](uint32_t id, bool sel, bool keep, bool scroll) {
            return side == 0 ? ctx.Original<bool(__thiscall *)(void *, uint32_t, bool, bool, bool)>(0x747d8b)(
                                   grid, id, sel, keep, scroll)
                             : g->SetItemSelected(id, sel, keep, scroll);
        };
        auto clearSel = [&]() {
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x7486c3)(grid);
            else g->ClearSelection();
        };
        auto isItemSel = [&](uint32_t id) {
            return side == 0 ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x7470b8)(grid, id)
                             : g->IsItemSelected(id);
        };
        auto getFirstId = [&]() {
            return side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x746fc6)(grid) : g->GetFirstSelectedId();
        };
        auto getFirstIdx = [&]() {
            return side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x746fb2)(grid)
                             : g->GetFirstSelectedIndex();
        };
        auto getFirstCellIdx = [&]() {
            return side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *)>(0x746fdf)(grid)
                             : g->GetFirstSelectedCellIndex();
        };
        auto isIdxVis = [&](uint32_t idx) {
            return side == 0 ? ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x74708e)(grid, idx)
                             : g->IsIndexVisible(idx);
        };
        auto scrollToFirst = [&]() {
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x746ebb)(grid);
            else g->ScrollToFirstSelected();
        };
        auto scrollToId = [&](uint32_t id) {
            if (side == 0) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x746ecd)(grid, id);
            else g->ScrollToItemId(id);
        };
        auto scrollToIdx = [&](uint32_t idx) {
            if (side == 0) ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x746ee5)(grid, idx);
            else g->ScrollToIndex(idx);
        };
        auto pruneSel = [&]() {
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x748775)(grid);
            else g->PruneInvalidSelections();
        };
        auto syncCell = [&](const cTSWinProcGrid::GridCell *c) {
            if (side == 0) ctx.Original<void(__thiscall *)(void *, const void *)>(0x7486e4)(grid, c);
            else g->SyncCellSelection(c);
        };
        auto syncAll = [&]() {
            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0x748759)(grid);
            else g->SyncAllCellSelections();
        };
        auto setSbOrient = [&](int32_t o) {
            if (side == 0) ctx.Original<void(__thiscall *)(void *, int32_t)>(0x747d75)(grid, o);
            else g->SetScrollbarOrientation(o);
        };
        auto updateExpBtn = [&](bool canExp) {
            if (side == 0) ctx.Original<void(__thiscall *)(void *, bool)>(0x746e3d)(grid, canExp);
            else g->UpdateExpandButton(canExp);
        };
        auto computeVis = [&](uint32_t mode) {
            return side == 0 ? ctx.Original<uint32_t(__thiscall *)(void *, uint32_t)>(0x746838)(grid, mode)
                             : g->ComputeVisibleCellCount(mode);
        };
        auto measureMargins = [&](ifaces::cIGZWin *cont, uint32_t thumbId, uint32_t mode) {
            if (side == 0) {
                ctx.Original<void(__thiscall *)(void *, ifaces::cIGZWin *, uint32_t, uint32_t)>(0x74689f)(
                    grid, cont, thumbId, mode);
            } else {
                g->MeasureLayoutMargins(cont, thumbId, mode);
            }
        };

        // HasFlags & SetFlags & SelectionMode
        Log("hf0=" + B(hasFlags(0x3u, false)) + "," + B(hasFlags(0x3u, true)) + "," + B(hasFlags(0x5u, true)));
        setFlags(cTSWinProcGrid::kFlagReverseScrollbar, true);
        setFlags(cTSWinProcGrid::kFlagVerticalScrollbar, true);
        setFlags(cTSWinProcGrid::kFlagVerticalScrollbar, false);
        for (uint32_t m : {0u, 1u, 2u, 3u}) {
            setSelMode(m);
            Log("selMode=" + std::to_string(getSelMode()));
        }
        setFlags(cTSWinProcGrid::kFlagSelectionMask, false);
        Log("selAfterClear=" + std::to_string(getSelMode()));
        setFlags(cTSWinProcGrid::kFlagSelectionSingle, true);
        Log("selAfterSingle=" + std::to_string(getSelMode()));
        setFlags(cTSWinProcGrid::kFlagSelectionMulti, true);
        Log("selAfterMulti=" + std::to_string(getSelMode()));
        setFlags(cTSWinProcGrid::kFlagSelectionMask, true);
        Log("selAfterMask=" + std::to_string(getSelMode()));

        // Empty selection queries
        Log("emptySel=" + Hex(getFirstId()) + "," + Hex(getFirstIdx()) + "," + Hex(getFirstCellIdx()));
        pruneSel();
        scrollToFirst();

        // SetItemSelected across modes and flags (valid item IDs < itemCount=12)
        setSelMode(2); // multi
        Log("sel1=" + B(setItemSel(1u, true, false, false)));
        Log("sel1again=" + B(setItemSel(1u, true, false, false)));
        Log("sel5keep=" + B(setItemSel(5u, true, true, true)) + " page=" + std::to_string(g->mCurrentPage));
        Log("sel8replace=" + B(setItemSel(8u, true, false, true)) + " page=" + std::to_string(g->mCurrentPage));
        Log("sel2keep=" + B(setItemSel(2u, true, true, false)));
        Log("is2=" + B(isItemSel(2u)) + " is8=" + B(isItemSel(8u)) + " is999=" + B(isItemSel(999u)));
        Log("first=" + std::to_string(getFirstId()) + "," + std::to_string(getFirstIdx()) + "," +
            std::to_string(getFirstCellIdx()));

        // Deselect absent & present
        Log("desel999=" + B(setItemSel(999u, false, false, false)));
        Log("desel8=" + B(setItemSel(8u, false, false, false)));
        Log("desel8again=" + B(setItemSel(8u, false, false, false)));
        Log("selInvalid=" + B(setItemSel(999u, true, false, false)));

        // Switching mode 2 -> 1 trims multi-selection to first element; mode 1 -> 0 clears all.
        setItemSel(1u, true, true, false);
        setItemSel(4u, true, true, false);
        setSelMode(1);
        Log("afterTrim1=" + std::to_string(g->mSelectedIds.size()) + "," + std::to_string(getFirstId()));
        Log("selInMode1=" + B(setItemSel(6u, true, true, false)) + " n=" + std::to_string(g->mSelectedIds.size()));
        setSelMode(0);
        Log("afterTrim0=" + std::to_string(g->mSelectedIds.size()));
        Log("selInMode0=" + B(setItemSel(1u, true, false, false)));

        // SyncCellSelection & SyncAllCellSelections (empty cell + populated cells)
        setSelMode(2);
        setItemSel(1u, true, false, false);
        cTSWinProcGrid::GridCell emptyCell;
        syncCell(&emptyCell);
        emptyCell.mWindow.Assign(cw0.win());
        syncCell(&emptyCell); // non-null window, null winproc
        emptyCell.mWindow.Assign(nullptr);
        syncAll();
        clearSel();
        Log("afterClear=" + std::to_string(g->mSelectedIds.size()));

        // PruneInvalidSelections: 1 valid item, 1 invalid item, then mix of valid and invalid IDs
        g->mSelectedIds.insert(2u);
        pruneSel();
        Log("prune1Valid=" + std::to_string(g->mSelectedIds.size()));
        g->mSelectedIds.clear();
        g->mSelectedIds.insert(199u);
        pruneSel();
        Log("prune1Invalid=" + std::to_string(g->mSelectedIds.size()));
        g->mSelectedIds.insert(1u);
        g->mSelectedIds.insert(199u); // invalid (>= 12)
        g->mSelectedIds.insert(2u);
        g->mSelectedIds.insert(250u); // invalid
        pruneSel();
        Log("afterPrune=" + std::to_string(g->mSelectedIds.size()));

        // IsIndexVisible & ScrollToIndex / ScrollToItemId / ScrollToFirstSelected (mScrollStep 0 and 2)
        g->mCurrentPage = 1;
        g->mScrollStep = 0;
        Log("visStep0=" + B(isIdxVis(3)) + "," + B(isIdxVis(4)) + "," + B(isIdxVis(7)) + "," + B(isIdxVis(8)));
        scrollToIdx(5); // already visible -> no SetPage
        scrollToIdx(10);
        Log("pageAfterScroll10=" + std::to_string(g->mCurrentPage));
        g->mScrollStep = 2;
        Log("visStep2=" + B(isIdxVis(3)) + "," + B(isIdxVis(4)) + "," + B(isIdxVis(7)) + "," + B(isIdxVis(8)));
        g->mCurrentPage = 0;
        scrollToId(9u); // off-page non-zero target -> advances mCurrentPage
        Log("pageAfterScroll9=" + std::to_string(g->mCurrentPage));
        scrollToId(1u);
        Log("pageAfterScroll1=" + std::to_string(g->mCurrentPage));
        scrollToId(999u); // invalid -> no-op
        g->mSelectedIds.clear();
        g->mSelectedIds.insert(9u);
        g->mCurrentPage = 0;
        scrollToFirst(); // scrolls from page 0 to item 9's page
        Log("pageAfterScrollFirst=" + std::to_string(g->mCurrentPage));

        // SetScrollbarOrientation
        setSbOrient(1);
        Log("sbOrient1=" + Hex(g->mFlags));
        setSbOrient(0);
        Log("sbOrient0=" + Hex(g->mFlags));

        // SetExpandButtonVisible & UpdateExpandButton
        CallSlot<void>(grid, 44, false);
        CallSlot<void>(grid, 44, true);
        g->mPreferredExpanded = 1;
        g->mExpanded = 0;
        updateExpBtn(true);
        Log("exp1=" + std::to_string(g->mExpanded));
        updateExpBtn(false);
        Log("exp0=" + std::to_string(g->mExpanded));
        setFlags(cTSWinProcGrid::kFlagHideExpandButton, true);
        updateExpBtn(true);

        // ComputeVisibleCellCount (with and without ResizeThumbArea, with and without mThumbArea)
        FakeWin thumbArea("thumbArea", 0x1006, 10, 10, 210, 110);
        g->mThumbArea[0].Assign(thumbArea.win());
        g->mCellWidth = 40;
        g->mCellHeight = 30;
        setFlags(cTSWinProcGrid::kFlagResizeThumbArea, true);
        Log("visCountResize=" + std::to_string(computeVis(0)));
        setFlags(cTSWinProcGrid::kFlagResizeThumbArea, false);
        Log("visCountFixed=" + std::to_string(computeVis(0)));

        // MeasureLayoutMargins (container missing thumbArea zeroes all 6 pairs, then populated container with all controls)
        FakeWin emptyCont("emptyCont", 0x9999, 0, 0, 300, 150);
        measureMargins(emptyCont.win(), 0x1006u, 0);
        Log("marginsZero=" + std::to_string(g->mGridOrigin[0].first) + "," +
            std::to_string(g->mGridMargins[0].first) + "," + std::to_string(g->mCornerOffsets[0].first));
        FakeWin cont("cont", 0x1000, 0, 0, 300, 150);
        FakeWin prevB("prevB", 0x1004, 5, 50, 25, 80);
        FakeWin nextB("nextB", 0x1005, 270, 50, 290, 80);
        FakeWin hdr("hdr", 0x1007, 200, 5, 280, 20);
        FakeWin crn("crn", 0x100a, 280, 130, 295, 145);
        cont.AddChild(&thumbArea);
        g->mPrevBtn[0].Assign(prevB.win());
        g->mNextBtn[0].Assign(nextB.win());
        g->mHeaderWin[0].Assign(hdr.win());
        g->mCornerWin[0].Assign(crn.win());
        measureMargins(cont.win(), 0x1006u, 0);
        Log("margins=" + std::to_string(g->mGridMargins[0].first) + "," + std::to_string(g->mGridMargins[0].second) +
            "," + std::to_string(g->mNavButtonOffsets[0].first) + "," +
            std::to_string(g->mNavButtonOffsets[0].second) + "," +
            std::to_string(g->mExpandBtnOffsets[0].first) + "," + std::to_string(g->mHeaderOffsets[0].first) + "," +
            std::to_string(g->mScrollbarMargins[0].first) + "," + std::to_string(g->mScrollbarMargins[0].second) +
            "," + std::to_string(g->mCornerOffsets[0].first));

        if (side == 0) WriteVt(grid, ctx.image.At(cTSWinProcGrid::kOriginalVTable));
        CallSlot<void *>(grid, 5, 1u);
        logs[side] = gLog;
    }
    SameLogs(ctx, "TSWinProcGrid_HelpersSelectionAndScroll", logs[0], logs[1]);
}

// =========================================================================================================
// 6. cTSWinProcGrid: OnGenMessage5/6, DoWinProcMessage, OnCommand (re-entry guard), OnGridCommand,
//    OnItemSelected, SetPage, PrevPage, NextPage, ResetAndRefresh, DestroyCell, SetCellIndex,
//    IsValidItemId, GetAvailableWidth, SetExpanded, BindScrollbar (with LoadUIImageResource hit & miss)
// =========================================================================================================

DIFF_TEST(TSWinProcGrid_MessagesPagingAndCommands, 0x7479f0)
{
    // Also covers: 0x746d79, 0x74892f, 0x748c31, 0x748b8a, 0x746d50, 0x747fb5, 0x746c39, 0x746f3d,
    // 0x7470d4, 0x7470e3, 0x746819, 0x748af4, 0x748c8f, 0x747ecc, 0x746af3, 0x7486ac, 0x74704a.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        GridHooksState state;
        state.itemCount = 10;
        gGridState = &state;

        uiworld::Cells cells(ctx);
        Fake winMgr("winMgr"), cursorMgr("cursorMgr"), toolbar("toolbar"), resMgr("resMgr"), bufRes("bufRes"),
            imgBuf("imgBuf");
        FakeWin mainWin("mainWin", 1, 0, 0, 1024, 768);
        bool haveMainWin = true;
        bool loadResOk = true;
        uiworld::CountRefs(winMgr);
        uiworld::CountRefs(resMgr);
        uiworld::CountRefs(bufRes);
        uiworld::CountRefs(imgBuf);

        toolbar.On(uiworld::slot::kToolbarPanelMode, 0, [](void *, const uint32_t *) { return 0u; });
        toolbar.On(uiworld::slot::kToolbarSeasonView, 0, [](void *, const uint32_t *) { return 0u; });
        cursorMgr.On(uiworld::slot::kCursorPushAuto, 1, [](void *, const uint32_t *a) {
            Log("cursorMgr.PushAuto(" + Hex(a[0]) + ")");
            return 1u;
        });
        cursorMgr.On(uiworld::slot::kCursorPopAuto, 0, [](void *, const uint32_t *) {
            Log("cursorMgr.PopAuto");
            return 1u;
        });
        winMgr.On(uiworld::slot::kWinMgrGetMainWindow, 0,
                  [&](void *, const uint32_t *) { return haveMainWin ? U(mainWin.get()) : 0u; });
        winMgr.On(uiworld::slot::kWinMgrGetCursorManager, 0,
                  [&](void *, const uint32_t *) { return U(cursorMgr.get()); });
        winMgr.On(uiworld::slot::kWinMgrPostWinMessage, 5, [](void *, const uint32_t *a) {
            Log("winMgr.PostWinMessage(id=" + Hex(a[1]) + ",a=" + Hex(a[2]) + ",b=" + Hex(a[3]) + ")");
            return 0u;
        });
        winMgr.On(13, 2, [](void *, const uint32_t *a) {
            const auto *m = reinterpret_cast<const WindowMessage *>(a[1]);
            Log("winMgr.PostWinMessageStruct(id=" + Hex(m->id) + ",p1=" + Hex(static_cast<uint32_t>(m->param1)) +
                ",p2=" + Hex(static_cast<uint32_t>(m->param2)) + ",p3=" + Hex(static_cast<uint32_t>(m->param3)) + ")");
            return 0u;
        });
        resMgr.On(3, 5, [&](void *, const uint32_t *a) {
            const uint32_t *key = reinterpret_cast<const uint32_t *>(a[0]);
            Log("resMgr.GetResource(" + Hex(key[1]) + "," + Hex(key[2]) + ")");
            if (!loadResOk) return 0u;
            void *r = bufRes.get();
            std::memcpy(reinterpret_cast<void *>(a[2]), &r, sizeof r);
            CallSlot<uint32_t>(r, uiworld::slot::kAddRef);
            return 1u;
        });
        bufRes.On(4, 2, [&](void *, const uint32_t *a) {
            void *img = imgBuf.get();
            std::memcpy(reinterpret_cast<void *>(a[1]), &img, sizeof img);
            CallSlot<uint32_t>(img, uiworld::slot::kAddRef);
            return 1u;
        });
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        cells.Set(uiworld::kCellToolbar, toolbar.get());
        cells.Set(0x10f51a8u, resMgr.get());

        void *origVt[46];
        void *grid = nullptr;
        if (side == 0) {
            grid = GameNew(cTSWinProcGrid::kSize);
            std::memset(grid, 0, cTSWinProcGrid::kSize); // original 0x74644d leaves MarginPair arrays uninitialized (DEVIATION(init))
            ctx.Original<void *(__thiscall *)(void *)>(0x74644d)(grid);
            std::memcpy(origVt, ReadVt(grid), sizeof(origVt));
            origVt[25] = reinterpret_cast<void *>(&RecGridGetItemCount);
            origVt[27] = reinterpret_cast<void *>(&RecGridPopulateCell);
            origVt[28] = reinterpret_cast<void *>(&RecGridCreateCell);
            origVt[31] = reinterpret_cast<void *>(&RecGridGetItemIndex);
            origVt[41] = reinterpret_cast<void *>(&RecGridOnSizeChanged);
            WriteVt(grid, origVt);
        } else {
            grid = static_cast<void *>(static_cast<cTSWinProcGrid *>(new TestGrid()));
        }
        auto *g = static_cast<cTSWinProcGrid *>(grid);

        // Build full standard grid window tree including parent (so PostWindowMessageWords posts kMsgSelectionChanged),
        // 0x3000 properties + 0x4000 overlay + 0x1000/0x2000 containers.
        FakeWin gridParent("gridParent", 0x4ff, 0, 0, 800, 600);
        gridParent.fake.On(6, 0, [&](void *, const uint32_t *) { return U(winMgr.get()); });
        FakeWin root("gridRoot", 0x500, 100, 50, 600, 300);
        gridParent.AddChild(&root);
        FakeWin propsHolder("propsHolder", 0x3000, 0, 0, 10, 10);
        const char *kProps[] = {
            "kExpandedRows=3",           "kCollapsedRows=2",          "kExpandedColumns=5",
            "kCollapsedColumns=4",       "kExpandedThumbMarginX=8",   "kCollapsedThumbMarginX=6",
            "kExpandedThumbMarginY=9",   "kCollapsedThumbMarginY=7",  "kAllowHorizontalResizing=true",
            "kAllowVerticalResizing=false", "kIgnoreKeyModsOnSelection=true", "kThumbnailScriptID=0x11223344",
            "ignoredLineWithoutEquals",
        };
        std::vector<std::unique_ptr<FakeWin>> propWins;
        for (size_t i = 0; i < sizeof(kProps) / sizeof(kProps[0]); ++i) {
            auto pw = std::make_unique<FakeWin>("prop" + std::to_string(i), 0x3100u + uint32_t(i), 0, 0, 10, 10);
            pw->SetCaptionText(kProps[i]);
            propsHolder.AddChild(pw.get());
            propWins.push_back(std::move(pw));
        }
        FakeWin overlay("overlay", 0x4000, 0, 0, 100, 100);
        FakeWin cont0("cont0", 0x1000, 0, 0, 400, 120);
        FakeWin cont1("cont1", 0x2000, 0, 0, 400, 200);
        FakeWin thumb0("thumb0", 0x1006, 20, 10, 360, 90);
        FakeWin thumb1("thumb1", 0x2006, 20, 10, 360, 170);
        FakeWin hdr0("hdr0", 0x1007, 10, 0, 100, 15);
        FakeWin hdr1("hdr1", 0x2007, 10, 0, 100, 15);
        FakeWin prev0("prev0", 0x1004, 2, 40, 18, 60);
        FakeWin next0("next0", 0x1005, 380, 40, 396, 60);
        FakeWin prev1("prev1", 0x2004, 2, 80, 18, 100);
        FakeWin next1("next1", 0x2005, 380, 80, 396, 100);
        FakeWin exp0("exp0", 0x1009, 360, 2, 390, 18);
        FakeWin exp1("exp1", 0x2009, 360, 2, 390, 18);
        FakeScrollbar sb0("sb0", 0x1008, 20, 95, 360, 110);
        FakeScrollbar sb1("sb1", 0x2008, 20, 175, 360, 190);
        cont0.AddChild(&thumb0);
        cont0.AddChild(&hdr0);
        cont0.AddChild(&prev0);
        cont0.AddChild(&next0);
        cont0.AddChild(&exp0);
        cont1.AddChild(&thumb1);
        cont1.AddChild(&hdr1);
        cont1.AddChild(&prev1);
        cont1.AddChild(&next1);
        cont1.AddChild(&exp1);
        root.AddChild(&propsHolder);
        root.AddChild(&overlay);
        root.AddChild(&cont0);
        root.AddChild(&cont1);
        root.childInterfaces[0x1008u] = sb0.fake.get();
        root.childInterfaces[0x2008u] = sb1.fake.get();

        // OnGenMessage5: null window, then full root (also exercises BindStandardControls & BindScrollbar with image load).
        WindowMessage msg{};
        Log("gen5Null=" + B(CallSlot<bool>(grid, 6, static_cast<void *>(nullptr), &msg)));
        Log("gen5Root=" + B(CallSlot<bool>(grid, 6, root.get(), &msg)));
        Log("props=" + std::to_string(g->mRows[0]) + "," + std::to_string(g->mRows[1]) + "," +
            std::to_string(g->mMaxCells[0]) + "," + std::to_string(g->mMaxCells[1]) + "," +
            std::to_string(g->mThumbMarginX[0]) + "," + std::to_string(g->mThumbMarginX[1]) + "," +
            std::to_string(g->mThumbMarginY[0]) + "," + std::to_string(g->mThumbMarginY[1]) + "," +
            Hex(g->mFlags) + "," + Hex(g->mThumbnailScriptId));

        // BindScrollbar when images already set vs missing with loadResOk=false vs missing control.
        auto bindSb = [&](uint32_t cid) {
            cRZAutoRefCount<cIGZWinScrollbar2> out;
            const bool ok = side == 0
                                ? ctx.Original<bool(__thiscall *)(void *, ifaces::cIGZWin *, uint32_t, uint32_t,
                                                                  void **)>(0x746af3)(
                                      grid, root.win(), cid, cIGZWinScrollbar2::kIID, out.AsPPVoid())
                                : g->BindScrollbar(root.win(), cid, cIGZWinScrollbar2::kIID, out.AsPPVoid());
            return ok;
        };
        Log("bindSbExisting=" + B(bindSb(0x1008u)));
        sb0.containerImg = nullptr;
        sb0.thumbImg = nullptr;
        loadResOk = false;
        Log("bindSbNoRes=" + B(bindSb(0x1008u)));
        Log("bindSbMiss=" + B(bindSb(0x9999u)));
        loadResOk = true;

        // GetAvailableWidth: resize flag on/off, null mainWin, null winMgr, null mWindow.
        Log("availOn=" + std::to_string(CallSlot<int32_t>(grid, 33)));
        haveMainWin = false;
        Log("availNoMain=" + std::to_string(CallSlot<int32_t>(grid, 33)));
        haveMainWin = true;
        cells.Set(uiworld::kCellWinMgrCache, 0u);
        Log("availNoMgr=" + std::to_string(CallSlot<int32_t>(grid, 33)));
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        g->mFlags &= ~cTSWinProcGrid::kFlagAllowHorizontalResizing;
        Log("availOff=" + std::to_string(CallSlot<int32_t>(grid, 33)));
        g->mFlags |= cTSWinProcGrid::kFlagAllowHorizontalResizing;

        // IsValidItemId (below, at, and above itemCount=10)
        Log("valid=" + B(CallSlot<bool>(grid, 32, 9u)) + "," + B(CallSlot<bool>(grid, 32, 10u)) + "," +
            B(CallSlot<bool>(grid, 32, 11u)));

        // Populate 4 cells and test SetPage / PrevPage / NextPage / ResetAndRefresh / ShowCell / HideCell / SetCellIndex.
        g->mVisibleCellCount = 4;
        g->mScrollStep = 0;
        for (int i = 0; i < 4; ++i) {
            cTSWinProcGrid::GridCell cell;
            RecGridCreateCell(grid, nullptr, thumb0.win(), &cell);
            g->mCells.push_back(cell);
        }

        // Page 0, Page 1, Page 2 (partial page: cells 2..3 hidden), Page 99 (clamped back to 2), fail populate on index 5.
        CallSlot<void>(grid, 26, 0u);
        CallSlot<void>(grid, 26, 1u);
        CallSlot<void>(grid, 26, 2u);
        CallSlot<void>(grid, 26, 99u);
        Log("pageClamped=" + std::to_string(g->mCurrentPage));

        // Exact boundary itemCount == 8 (2 full pages of 4): tests startIndex == itemCount clamping,
        // startIndex + mVisibleCellCount == itemCount next-button edge, and NextPage exact boundary!
        state.itemCount = 8;
        CallSlot<void>(grid, 26, 2u);
        Log("pageExactClamp=" + std::to_string(g->mCurrentPage));
        CallSlot<void>(grid, 37); // NextPage at last exact page -> must NOT advance
        Log("nextAtExactEnd=" + std::to_string(g->mCurrentPage));
        state.itemCount = 10;

        state.populateFailsAtMod = true;
        state.failPopulateIndex = 5u;
        CallSlot<void>(grid, 26, 1u);
        state.populateFailsAtMod = false;

        // Reversed scrollbar + non-zero mScrollStep + single-page hiding scrollbar + hide disabled nav buttons.
        g->mFlags |= cTSWinProcGrid::kFlagReverseScrollbar | cTSWinProcGrid::kFlagHideDisabledNavButtons |
                     cTSWinProcGrid::kFlagHideDisabledScrollbar;
        g->mScrollStep = 2;
        CallSlot<void>(grid, 26, 1u);
        state.itemCount = 3; // single page <= visibleCellCount (4) -> hides scrollbar
        CallSlot<void>(grid, 26, 0u);
        state.itemCount = 10;
        g->mFlags &= ~cTSWinProcGrid::kFlagReverseScrollbar;

        // PrevPage & NextPage
        g->mCurrentPage = 1;
        CallSlot<void>(grid, 36);
        Log("afterPrev=" + std::to_string(g->mCurrentPage));
        CallSlot<void>(grid, 37);
        Log("afterNext=" + std::to_string(g->mCurrentPage));

        // ResetAndRefresh (false and true)
        CallSlot<void>(grid, 38, false);
        Log("afterResetFalse=" + std::to_string(g->mCurrentPage));
        CallSlot<void>(grid, 38, true);

        // SetExpanded (0 -> 1 with savePreference=true, then 1 -> 0 with savePreference=false)
        CallSlot<void>(grid, 45, 1u, true);
        Log("expState1=" + std::to_string(g->mExpanded) + "," + std::to_string(g->mPreferredExpanded));
        CallSlot<void>(grid, 45, 0u, false);
        Log("expState0=" + std::to_string(g->mExpanded) + "," + std::to_string(g->mPreferredExpanded));

        // DoWinProcMessage: scrollbar normal, reversed (ok & fail), null scrollbar; item selected; fallthrough.
        msg.id = cTSWinProcGrid::kMsgScrollbarChanged;
        sb0.value = 2;
        Log("doMsgSb=" + B(CallSlot<bool>(grid, 3, root.get(), &msg)) + " p=" + std::to_string(g->mCurrentPage));
        g->mFlags |= cTSWinProcGrid::kFlagReverseScrollbar;
        sb0.maxVal = 5;
        sb0.value = 1;
        sb0.getMaxOk = true;
        Log("doMsgSbRev=" + B(CallSlot<bool>(grid, 3, root.get(), &msg)) + " p=" + std::to_string(g->mCurrentPage));
        sb0.getMaxOk = false;
        Log("doMsgSbRevFail=" + B(CallSlot<bool>(grid, 3, root.get(), &msg)) + " p=" +
            std::to_string(g->mCurrentPage));
        sb0.getMaxOk = true;
        g->mFlags &= ~cTSWinProcGrid::kFlagReverseScrollbar;

        // OnItemSelected via DoWinProcMessage (valid item ID 2 & invalid ID 99; modes 0/1/2/3, ctrl bit 2, ignoreMods).
        msg.id = cTSWinProcGrid::kMsgItemSelected;
        msg.param1 = 2;
        for (uint32_t mode : {0u, 1u, 2u, 3u}) {
            g->SetSelectionMode(mode);
            for (bool ignoreMods : {false, true}) {
                if (ignoreMods) g->mFlags |= cTSWinProcGrid::kFlagIgnoreKeyModsOnSelection;
                else g->mFlags &= ~cTSWinProcGrid::kFlagIgnoreKeyModsOnSelection;
                for (int32_t mods : {0, 2}) {
                    msg.param2 = mods;
                    Log("itemSel(" + std::to_string(mode) + "," + B(ignoreMods) + "," + std::to_string(mods) + ")=" +
                        B(CallSlot<bool>(grid, 3, root.get(), &msg)) + " n=" +
                        std::to_string(g->mSelectedIds.size()));
                    // Click again to test toggle/already-selected branch
                    Log("itemSel2=" + B(CallSlot<bool>(grid, 3, root.get(), &msg)) + " n=" +
                        std::to_string(g->mSelectedIds.size()));
                }
            }
        }
        msg.param1 = 99; // invalid item id -> OnItemSelected returns false
        Log("itemSelInvalid=" + B(CallSlot<bool>(grid, 3, root.get(), &msg)));

        // Fallthrough message
        msg.id = 0x12345678u;
        Log("doMsgOther=" + B(CallSlot<bool>(grid, 3, root.get(), &msg)));

        // OnCommand: non-grid cmd, normal grid cmds, and re-entry guard (same id blocked, different id allowed).
        msg.param1 = 0x11111111;
        msg.param2 = 0x1004;
        Log("cmdOther=" + B(CallSlot<bool>(grid, 13, root.get(), &msg)));

        msg.param1 = static_cast<int32_t>(cTSWinProcGrid::kCommandGrid);
        for (uint32_t cid : {0x1004u, 0x1005u, 0x1009u, 0x2004u, 0x2005u, 0x2009u, 0x3304u, 0x3305u, 0x3309u,
                             0x5504u, 0x5505u, 0x5509u, 0x9999u}) {
            msg.param2 = static_cast<int32_t>(cid);
            Log("cmd(" + Hex(cid) + ")=" + B(CallSlot<bool>(grid, 13, root.get(), &msg)));
        }

        // Re-entry test: temporarily override slot 39 on both sides to call OnCommand recursively.
        void *savedVt = ReadVt(grid);
        void *reVt[46];
        std::memcpy(reVt, savedVt, sizeof(reVt));
        reVt[39] = reinterpret_cast<void *>(&RecGridOnGridCommandReentrant);
        WriteVt(grid, reVt);
        msg.param1 = static_cast<int32_t>(cTSWinProcGrid::kCommandGrid);
        msg.param2 = 0x1004;
        state.allowReentrantCmd = true;
        state.reentrantCmdId = 0x1004u; // same ID -> blocked
        Log("cmdReSame=" + B(CallSlot<bool>(grid, 13, root.get(), &msg)));
        state.allowReentrantCmd = true;
        state.reentrantCmdId = 0x1005u; // different ID -> allowed
        Log("cmdReDiff=" + B(CallSlot<bool>(grid, 13, root.get(), &msg)));
        WriteVt(grid, savedVt);

        // Ensure mSelectedIds is non-empty before OnGenMessage6 so clearing it is observed.
        g->mSelectedIds.insert(1u);
        // OnGenMessage6 destroys all cells and clears containers.
        Log("gen6=" + B(CallSlot<bool>(grid, 7, root.get(), &msg)));
        Log("afterGen6=" + std::to_string(g->mCells.size()) + "," + std::to_string(g->mSelectedIds.size()) + "," +
            B(g->mWindow.Get() == nullptr));

        // DestroyCell on empty cell + SetPage with null window.
        cTSWinProcGrid::GridCell emptyCell;
        CallSlot<void>(grid, 29, &emptyCell);
        CallSlot<void>(grid, 26, 0u);

        if (side == 0) WriteVt(grid, ctx.image.At(cTSWinProcGrid::kOriginalVTable));
        CallSlot<void *>(grid, 5, 1u);
        logs[side] = gLog;
    }
    SameLogs(ctx, "TSWinProcGrid_MessagesPagingAndCommands", logs[0], logs[1]);
}

// =========================================================================================================
// 7. cTSWinProcGrid::UpdateLayout (0x747151), BindStandardControls (0x747fce), BindAlternateControls (0x748347)
// =========================================================================================================

DIFF_TEST(TSWinProcGrid_UpdateLayoutAndControls, 0x747151)
{
    // Also covers: 0x747fce, 0x748347.
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    std::vector<std::string> logs[2];
    for (int side = 0; side < 2; ++side) {
        gLog.clear();
        GridHooksState state;
        state.itemCount = 15;
        gGridState = &state;

        uiworld::Cells cells(ctx);
        Fake winMgr("winMgr"), cursorMgr("cursorMgr"), toolbar("toolbar");
        FakeWin mainWin("mainWin", 1, 0, 0, 1024, 768);
        int32_t panelMode = 0, seasonView = 0;
        uiworld::CountRefs(winMgr);
        cursorMgr.On(uiworld::slot::kCursorPushAuto, 1, [](void *, const uint32_t *a) {
            Log("cursorMgr.PushAuto(" + Hex(a[0]) + ")");
            return 1u;
        });
        cursorMgr.On(uiworld::slot::kCursorPopAuto, 0, [](void *, const uint32_t *) {
            Log("cursorMgr.PopAuto");
            return 1u;
        });
        winMgr.On(uiworld::slot::kWinMgrGetMainWindow, 0, [&](void *, const uint32_t *) { return U(mainWin.get()); });
        winMgr.On(uiworld::slot::kWinMgrGetCursorManager, 0,
                  [&](void *, const uint32_t *) { return U(cursorMgr.get()); });
        winMgr.On(uiworld::slot::kWinMgrPostWinMessage, 5, [](void *, const uint32_t *a) {
            Log("winMgr.PostWinMessage(id=" + Hex(a[1]) + ")");
            return 0u;
        });
        toolbar.On(uiworld::slot::kToolbarPanelMode, 0, [&](void *, const uint32_t *) { return uint32_t(panelMode); });
        toolbar.On(uiworld::slot::kToolbarSeasonView, 0,
                   [&](void *, const uint32_t *) { return uint32_t(seasonView); });
        cells.Set(uiworld::kCellWinMgrCache, winMgr.get());
        cells.Set(uiworld::kCellToolbar, toolbar.get());

        void *origVt[46];
        void *grid = nullptr;
        if (side == 0) {
            grid = GameNew(cTSWinProcGrid::kSize);
            std::memset(grid, 0, cTSWinProcGrid::kSize); // original 0x74644d leaves MarginPair arrays uninitialized (DEVIATION(init))
            ctx.Original<void *(__thiscall *)(void *)>(0x74644d)(grid);
            std::memcpy(origVt, ReadVt(grid), sizeof(origVt));
            origVt[25] = reinterpret_cast<void *>(&RecGridGetItemCount);
            origVt[27] = reinterpret_cast<void *>(&RecGridPopulateCell);
            origVt[28] = reinterpret_cast<void *>(&RecGridCreateCell);
            origVt[31] = reinterpret_cast<void *>(&RecGridGetItemIndex);
            origVt[41] = reinterpret_cast<void *>(&RecGridOnSizeChanged);
            WriteVt(grid, origVt);
        } else {
            grid = static_cast<void *>(static_cast<cTSWinProcGrid *>(new TestGrid()));
        }
        auto *g = static_cast<cTSWinProcGrid *>(grid);
        void *gridFace = static_cast<uint8_t *>(grid) + 8;

        // Null window -> no-op.
        CallSlot<void>(gridFace, 3);

        // Full standard + alternate control trees under root.
        FakeWin root("root", 0x500, 100, 100, 600, 400);
        FakeWin overlay("overlay", 0x4000, 0, 0, 100, 100);
        root.AddChild(&overlay);

        // Standard controls (0x1000..0x100a, 0x2000..0x200a)
        FakeWin sCont0("sCont0", 0x1000, 0, 0, 400, 120), sCont1("sCont1", 0x2000, 0, 0, 400, 200);
        FakeWin sLeft0("sLeft0", 0x1001, 0, 0, 20, 120), sMid0("sMid0", 0x1002, 20, 0, 380, 120),
            sRight0("sRight0", 0x1003, 380, 0, 400, 120);
        FakeWin sPrev0("sPrev0", 0x1004, 5, 40, 20, 70), sNext0("sNext0", 0x1005, 380, 40, 395, 70);
        FakeWin sThumb0("sThumb0", 0x1006, 25, 10, 375, 90), sHdr0("sHdr0", 0x1007, 300, 2, 370, 12);
        FakeWin sExp0("sExp0", 0x1009, 360, 2, 390, 18), sCrn0("sCrn0", 0x100a, 385, 105, 398, 118);
        FakeScrollbar sSb0("sSb0", 0x1008, 25, 95, 375, 110);
        sSb0.containerImg = reinterpret_cast<void *>(1);
        sSb0.thumbImg = reinterpret_cast<void *>(1);

        FakeWin sLeft1("sLeft1", 0x2001, 0, 0, 20, 200), sMid1("sMid1", 0x2002, 20, 0, 380, 200),
            sRight1("sRight1", 0x2003, 380, 0, 400, 200);
        FakeWin sPrev1("sPrev1", 0x2004, 5, 80, 20, 110), sNext1("sNext1", 0x2005, 380, 80, 395, 110);
        FakeWin sThumb1("sThumb1", 0x2006, 25, 10, 375, 170), sHdr1("sHdr1", 0x2007, 300, 2, 370, 12);
        FakeWin sExp1("sExp1", 0x2009, 360, 2, 390, 18), sCrn1("sCrn1", 0x200a, 385, 185, 398, 198);
        FakeScrollbar sSb1("sSb1", 0x2008, 25, 175, 375, 190);
        sSb1.containerImg = reinterpret_cast<void *>(1);
        sSb1.thumbImg = reinterpret_cast<void *>(1);

        for (FakeWin *w : {&sLeft0, &sMid0, &sRight0, &sPrev0, &sNext0, &sThumb0, &sHdr0, &sExp0, &sCrn0})
            sCont0.AddChild(w);
        for (FakeWin *w : {&sLeft1, &sMid1, &sRight1, &sPrev1, &sNext1, &sThumb1, &sHdr1, &sExp1, &sCrn1})
            sCont1.AddChild(w);
        root.AddChild(&sCont0);
        root.AddChild(&sCont1);
        root.childInterfaces[0x1008u] = sSb0.fake.get();
        root.childInterfaces[0x2008u] = sSb1.fake.get();

        // Alternate controls (0x3300..0x330a, 0x5500..0x550a)
        FakeWin aCont0("aCont0", 0x3300, 0, 0, 400, 120), aCont1("aCont1", 0x5500, 0, 0, 400, 200);
        FakeWin aLeft0("aLeft0", 0x3301, 0, 0, 20, 120), aMid0("aMid0", 0x3302, 20, 0, 380, 120),
            aRight0("aRight0", 0x3303, 380, 0, 400, 120);
        FakeWin aPrev0("aPrev0", 0x3304, 5, 40, 20, 70), aNext0("aNext0", 0x3305, 380, 40, 395, 70);
        FakeWin aThumb0("aThumb0", 0x3306, 25, 10, 375, 90), aHdr0("aHdr0", 0x3307, 300, 2, 370, 12);
        FakeWin aExp0("aExp0", 0x3309, 360, 2, 390, 18), aCrn0("aCrn0", 0x330a, 385, 105, 398, 118);
        FakeScrollbar aSb0("aSb0", 0x3308, 25, 95, 375, 110);
        aSb0.containerImg = reinterpret_cast<void *>(1);
        aSb0.thumbImg = reinterpret_cast<void *>(1);

        FakeWin aLeft1("aLeft1", 0x5501, 0, 0, 20, 200), aMid1("aMid1", 0x5502, 20, 0, 380, 200),
            aRight1("aRight1", 0x5503, 380, 0, 400, 200);
        FakeWin aPrev1("aPrev1", 0x5504, 5, 80, 20, 110), aNext1("aNext1", 0x5505, 380, 80, 395, 110);
        FakeWin aThumb1("aThumb1", 0x5506, 25, 10, 375, 170), aHdr1("aHdr1", 0x5507, 300, 2, 370, 12);
        FakeWin aExp1("aExp1", 0x5509, 360, 2, 390, 18), aCrn1("aCrn1", 0x550a, 385, 185, 398, 198);
        FakeScrollbar aSb1("aSb1", 0x5508, 25, 175, 375, 190);
        aSb1.containerImg = reinterpret_cast<void *>(1);
        aSb1.thumbImg = reinterpret_cast<void *>(1);

        for (FakeWin *w : {&aLeft0, &aMid0, &aRight0, &aPrev0, &aNext0, &aThumb0, &aHdr0, &aExp0, &aCrn0})
            aCont0.AddChild(w);
        for (FakeWin *w : {&aLeft1, &aMid1, &aRight1, &aPrev1, &aNext1, &aThumb1, &aHdr1, &aExp1, &aCrn1})
            aCont1.AddChild(w);
        root.AddChild(&aCont0);
        root.AddChild(&aCont1);
        root.childInterfaces[0x3308u] = aSb0.fake.get();
        root.childInterfaces[0x5508u] = aSb1.fake.get();

        // Bind via OnGenMessage5 (binds standard controls).
        WindowMessage msg{};
        CallSlot<bool>(grid, 6, root.get(), &msg);
        g->mMaxCells[0] = 6;
        g->mMaxCells[1] = 12;
        g->mRows[0] = 2;
        g->mRows[1] = 3;

        // 1) Standard mode, all 4 combinations of BottomToTop x RowMajor, with horizontal+vertical resizing & ResizeThumbArea.
        for (uint32_t combo = 0; combo < 4; ++combo) {
            g->mFlags = cTSWinProcGrid::kDefaultFlags | cTSWinProcGrid::kFlagAllowHorizontalResizing |
                        cTSWinProcGrid::kFlagAllowVerticalResizing | cTSWinProcGrid::kFlagResizeThumbArea;
            if (combo & 1u) g->mFlags |= cTSWinProcGrid::kFlagRowMajor;
            else g->mFlags &= ~cTSWinProcGrid::kFlagRowMajor;
            if (combo & 2u) g->mFlags |= cTSWinProcGrid::kFlagBottomToTop;
            else g->mFlags &= ~cTSWinProcGrid::kFlagBottomToTop;

            CallSlot<void>(gridFace, 3);
            Log("combo" + std::to_string(combo) + " vis=" + std::to_string(g->mVisibleCellCount) +
                " cells=" + std::to_string(g->mCells.size()) + " root=" + root.RectStr() +
                " cont0=" + sCont0.RectStr() + " thumb0=" + sThumb0.RectStr() + " mid0=" + sMid0.RectStr() +
                " right0=" + sRight0.RectStr() + " overlay=" + overlay.RectStr());
        }

        // Calling UpdateLayout again with no size change -> OnSizeChanged NOT fired.
        CallSlot<void>(gridFace, 3);

        // 2) Horizontal resizing OFF -> centers cells in thumb area, ResizeThumbArea OFF.
        g->mFlags &= ~(cTSWinProcGrid::kFlagAllowHorizontalResizing | cTSWinProcGrid::kFlagAllowVerticalResizing |
                       cTSWinProcGrid::kFlagResizeThumbArea);
        CallSlot<void>(gridFace, 3);
        Log("noResize vis=" + std::to_string(g->mVisibleCellCount));

        // 3) Narrow width where midBg width <= 0 -> hides midBg!
        g->mFlags |= cTSWinProcGrid::kFlagAllowHorizontalResizing;
        sLeft0.right = 300;
        sRight0.left = 100;
        sRight0.right = 400;
        CallSlot<void>(gridFace, 3);
        Log("midHidden=" + B(!sMid0.VisibleInTree()));
        sLeft0.right = 20;
        sRight0.left = 380;
        sRight0.right = 400;

        // 4) Switch to alternate toolbar mode (panelMode=3, seasonView=2) -> calls BindAlternateControls!
        panelMode = 3;
        seasonView = 2;
        CallSlot<void>(gridFace, 3);
        Log("altBound=" + B((g->mFlags & cTSWinProcGrid::kFlagAlternateControls) != 0));

        // 5) Switch back to standard mode -> calls BindStandardControls!
        panelMode = 0;
        CallSlot<void>(gridFace, 3);
        Log("stdRebound=" + B((g->mFlags & cTSWinProcGrid::kFlagAlternateControls) == 0));

        // 6) BindAlternateControls fallback when 0x3308 scrollbar is missing -> falls back to BindStandardControls!
        root.childInterfaces.erase(0x3308u);
        panelMode = 4;
        seasonView = 2;
        CallSlot<void>(gridFace, 3);
        Log("altFallback=" + B((g->mFlags & cTSWinProcGrid::kFlagAlternateControls) != 0));

        // 7) Expanded mode (mPreferredExpanded=1) + detached header re-attached on mode switch + growing cell count!
        root.childInterfaces[0x3308u] = aSb0.fake.get();
        g->mPreferredExpanded = 1;
        g->mExpanded = 1;
        g->mMaxCells[1] = 18;
        g->mRows[1] = 3;
        state.itemCount = 25;
        panelMode = 3;
        seasonView = 2;
        CallSlot<void>(gridFace, 3);
        Log("expandedAlt cells=" + std::to_string(g->mCells.size()) + " exp=" + std::to_string(g->mExpanded));

        CallSlot<bool>(grid, 7, root.get(), &msg);
        if (side == 0) WriteVt(grid, ctx.image.At(cTSWinProcGrid::kOriginalVTable));
        CallSlot<void *>(grid, 5, 1u);
        logs[side] = gLog;
    }
    SameLogs(ctx, "TSWinProcGrid_UpdateLayoutAndControls", logs[0], logs[1]);
}
