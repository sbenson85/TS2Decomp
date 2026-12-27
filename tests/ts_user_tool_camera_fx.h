#pragma once
// What the camera tools work with (over tests/user_tool_object_fx.h): the scene window with its two window faces, the window
// manager and its cursors, the camera controllers (the active one a Sims 1 camera or not), the pictures the tools put on the
// window, the scene's ray cast, and the few GDI calls the arrow is drawn with.
//
// A test holds CameraServices for its whole length and calls Reset at the start of each run.
#include "user_tool_made_fx.h"
#include "user_tool_record_fx.h"

#include "gz/LoadUIScript.h"
#include "gz/cIEventHeader.h"
#include "gz/cIGZBuffer.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cIGZCOM.h"
#include "gz/cRZCursor.h"
#include "rz/StaticGetters.h" // GZCOM
#include "ts/cTSUserToolCamera.h"
#include "ui/cTSCursorDynamicW32.h"

#include <cstddef>
#include <cstdint>
#include <cstring>

namespace cameratoolfx {

using namespace madefx;
using recordfx::Cell;

constexpr uint32_t kSims1CameraIid = 0xeaf75329;
constexpr int32_t kSide = 32;

// A camera controller: its table, that of its virtual bases, and its behaviour face, which has the count.
struct Controller {
    void **vt;
    const int32_t *bases;
    Plain behaviour;
};

struct CameraWorld {
    Plain scene, window, windows, cursors; // the scene window and its cIGZWin face; the window manager and its cursors
    Plain cameras, com, resources, resource, icon, iconWindow, iconParent, image, controls, markWindow, toolbar, root, strategies, strategy;
    Controller controller;
    bool sims1, noIconClass, noImage, imageLocks, noIconParent, noWindowFace, noDC, noScript;
    bool noToolbar, buildMode, rotatesSims1Way;
    int32_t panelMode;
    int32_t width, height;    // of whichever window is asked
    int32_t scale;            // of the pictures
    uint32_t format;          // of the arrow's picture
    uint32_t pixels[kSide][kSide];
    uint32_t unlocked[kSide][kSide]; // what there is of them without the lock
    bool locked;
    uint32_t transparent;     // what the picture's colour becomes
    cIGZCursor *cursor;       // the one added
    uint8_t maskBits[kSide * kSide / 8];
    float ray[6];
    int hit;                  // -1: the ray meets nothing
    Plain hitNode;
    bool hitIsObject;
    float distance, transform[7];
    uint64_t sent, drawn, centred; // for RequireOccurred over the whole test
};
inline CameraWorld gCamera;
inline CameraWorld &C() { return gCamera; }

template <class T> T *As(Plain &fake) { return reinterpret_cast<T *>(&fake); }

inline uint32_t HashOf(const void *bytes, size_t count)
{
    uint32_t hash = 2166136261u;
    for (size_t i = 0; i < count; ++i) hash = (hash ^ static_cast<const uint8_t *>(bytes)[i]) * 16777619u;
    return hash;
}

struct CameraTables {
    Table scene, window, windows, cursors, cameras, controller, behaviour, com, resources, resource, icon, child, image, controls, toolbar, root,
        strategies, node, sceneSystem = T().sceneSystem;

    CameraTables()
    {
        Refs(scene)
            .On(0, [](Plain *self, void *, uint32_t iid, void **out) -> uint32_t {
                Log("scene window asked for %#x", iid);
                if (C().noWindowFace) return fuzz::DirtyBool(false);
                self->count.Add();
                *out = self;
                return fuzz::DirtyBool(true);
            })
            .On(15, [](Plain *, void *) -> void * { return &C().window; })
            .On(17, [](Plain *, void *, uint32_t cursor) -> void { Log("window cursor %#x", cursor); })
            .On(18, [](Plain *, void *, uint32_t cursor, int32_t priority) -> void {
                Log("window cursor %#x at priority %d", cursor, priority);
            })
            .On(21, [](Plain *, void *, float *out, int32_t x, int32_t y) -> void * {
                Log("ray through %d %d", x, y);
                std::memcpy(out, C().ray, sizeof(C().ray));
                return out;
            })
            .On(35, [](Plain *, void *) -> void * { return &C().root; })
            .On(47, [](Plain *, void *, uint32_t frozen) -> void { Log("cursor frozen %u", frozen & 0xff); });
        window.On(6, [](Plain *, void *) -> void * { return &C().windows; })
            .On(19, [](Plain *, void *, Plain *added) -> uint32_t {
                Log("window gets %s", Name(added).c_str());
                return fuzz::DirtyBool(true);
            });
        child
            .On(11, [](Plain *, void *) -> void * { return C().noIconParent ? nullptr : &C().iconParent; })
            .On(21, [](Plain *self, void *, Plain *window) -> uint32_t {
                Log("%s destroys %s", Name(self).c_str(), Name(window).c_str());
                return fuzz::DirtyBool(true);
            })
            .On(49, [](Plain *, void *) -> int32_t { return C().width; })
            .On(50, [](Plain *, void *) -> int32_t { return C().height; })
            .On(62, [](Plain *self, void *, int32_t w, int32_t h) -> void { Log("%s is %d by %d", Name(self).c_str(), w, h); })
            .On(66, [](Plain *self, void *, int32_t x, int32_t y) -> void { Log("%s goes to %d %d", Name(self).c_str(), x, y); })
            .On(83, [](Plain *self, void *, uint32_t mask, uint32_t on) -> uint32_t {
                Log("%s flag %#x %u", Name(self).c_str(), mask, on & 0xff);
                return 0;
            });
        windows
            .On(30, [](Plain *, void *, Plain *window) -> uint32_t {
                Log("%s captures the mouse", Name(window).c_str());
                return fuzz::DirtyBool(true);
            })
            .On(31, [](Plain *, void *, Plain *window) -> uint32_t {
                Log("%s lets the mouse go", Name(window).c_str());
                return fuzz::DirtyBool(true);
            })
            .On(32, [](Plain *, void *, uint32_t show) -> uint32_t {
                Log("cursor shown %u", show & 0xff);
                return 0;
            })
            .On(33, [](Plain *, void *) -> void * { return &C().cursors; })
            .On(36, [](Plain *, void *, int32_t x, int32_t y) -> void { Log("mouse put at %d %d", x, y); })
            .On(49, [](Plain *, void *, int32_t *x, int32_t *y) -> void { *x /= C().scale, *y = *y / C().scale - 1; });
        cursors
            .On(6, [](Plain *, void *, cIGZCursor *cursor, uint32_t id) -> uint32_t {
                const uint32_t count = cursor->AddRef();
                Log("cursor %#x added, held %u times", id, count);
                C().cursor = cursor;
                return fuzz::DirtyBool(true);
            })
            .On(7, [](Plain *, void *, uint32_t id) -> uint32_t {
                Log("cursor %#x removed", id);
                if (C().cursor) C().cursor->Release();
                C().cursor = nullptr;
                return fuzz::DirtyBool(true);
            });

        cameras.On(37, [](Plain *, void *) -> void * { return &C().controller; });
        Refs(behaviour)
            .On(0, [](Plain *self, void *, uint32_t iid, void **out) -> uint32_t {
                Log("camera asked for %#x", iid);
                if (!C().sims1) return fuzz::DirtyBool(false);
                self->count.Add();
                *out = &C().controller;
                return fuzz::DirtyBool(true);
            })
            .On(4, [](Plain *, void *, uint32_t event, uint32_t zero, const nGZEvent::cIEventHeader *data) -> uint32_t {
                const uint32_t words = (data->GetSize() - 4) / 4;
                Log("camera event %#x %u: type %#x %s", event, zero, data->GetEventType(), Words(data + 1, int(words)).c_str());
                ++C().sent;
                return fuzz::DirtyBool(false);
            });

        com.On(3, [](Plain *, void *, uint32_t classId, uint32_t iid, void **out) -> uint32_t {
            Log("new %#x %#x", classId, iid);
            if (C().noIconClass) return fuzz::DirtyBool(false);
            C().icon.count.Add();
            *out = &C().icon;
            return fuzz::DirtyBool(true);
        });
        // A picture is loaded as a resource, which is asked for its buffer.
        resources.On(3, [](Plain *, void *, const uint32_t *key, uint32_t iid, void **out, uint32_t a, uint32_t b) -> uint32_t {
            Log("load %s as %#x, %u %u", Words(key, 4).c_str(), iid, a, b);
            if (C().noImage) return fuzz::DirtyBool(false);
            C().resource.count.Add();
            *out = &C().resource;
            return fuzz::DirtyBool(true);
        });
        Refs(resource).On(4, [](Plain *, void *, uint32_t iid, void **out) -> uint32_t {
            Log("the picture as %#x", iid);
            C().image.count.Add();
            *out = &C().image;
            return fuzz::DirtyBool(true);
        });
        Refs(icon)
            .On(3, [](Plain *, void *) -> void * { return &C().iconWindow; })
            .On(4, [](Plain *, void *, Plain *image) -> void { Log("icon shows %s", Name(image).c_str()); })
            .On(11, [](Plain *, void *, uint32_t mask, uint32_t on) -> void { Log("icon flag %#x %u", mask, on & 0xff); });
        Refs(image)
            .On(6, [](Plain *, void *, uint32_t flags) -> uint32_t {
                Log("image locked %#x", flags);
                C().locked = C().imageLocks;
                return fuzz::DirtyBool(C().imageLocks);
            })
            .On(7, [](Plain *, void *, uint32_t flags) -> uint32_t {
                Log("image unlocked %#x", flags);
                C().locked = false;
                return fuzz::DirtyBool(true);
            })
            .On(9, [](Plain *, void *) -> uint32_t { return 41; })
            .On(10, [](Plain *, void *) -> uint32_t { return 43; })
            .On(15, [](Plain *, void *, uint32_t *out) -> void * {
                out[0] = C().format, out[1] = C().format == 5 ? 16 : 32;
                return out;
            })
            .On(23, [](Plain *, void *, uint32_t colour) -> void { Log("image transparent where %#x", colour); })
            .On(30, [](Plain *, void *, uint32_t r, uint32_t g, uint32_t b) -> uint32_t {
                return (r & 0xff) << 16 | (g & 0xff) << 8 | (b & 0xff) | 0x5000000;
            })
            .On(34, [](Plain *, void *) -> void * { return C().locked ? C().pixels : C().unlocked; })
            .On(35, [](Plain *, void *) -> uint32_t { return sizeof(C().pixels[0]); });
        Refs(controls).On(7, [](Plain *, void *, uint32_t id) -> void * {
            Log("control window %u", id);
            return &C().markWindow;
        });

        toolbar.On(23, [](Plain *, void *) -> int32_t { return C().panelMode; })
            .On(35, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(C().rotatesSims1Way); })
            .On(71, [](Plain *, void *) -> uint32_t { return fuzz::DirtyBool(C().buildMode); });

        // Origin and direction lie behind the ray's table.
        root.On(92, [](Plain *, void *, float *distance, Plain *strategy, const uint8_t *ray) -> void * {
            Log("ray cast from %08x by %s: %s", Bits(*distance), Name(strategy).c_str(), Words(ray + 4, 6).c_str());
            if (C().hit < 0) return nullptr;
            *distance = C().distance;
            return &C().hitNode;
        });
        node.On(54, [](Plain *, void *, void *out) -> void * {
            std::memcpy(out, C().transform, sizeof(C().transform));
            return out;
        });
        strategies.On(3, [](Plain *, void *) -> void * { return &C().strategy; });
        sceneSystem.On(46, [](Plain *, void *) -> void * { return &C().strategies; })
            .On(53, [](Plain *, void *) -> void * { return &C().cameras; });
    }
};
inline CameraTables &CameraT()
{
    static CameraTables tables;
    return tables;
}

struct CameraStands {
    static cIGZCOM *__cdecl Com() { return As<cIGZCOM>(C().com); }
    static bool __cdecl LoadScript(uint32_t instance, cIGZUnknown *parent, cIGZWinProc *proc, cIGZScriptableControlSet **out,
                                   bool screenSized)
    {
        Log("load script %#x on %s with %s, %d; instead of %s", instance, Name(parent).c_str(), Name(proc).c_str(),
            screenSized, Name(*out).c_str());
        if (C().noScript) return false;
        C().controls.count.Add();
        *out = As<cIGZScriptableControlSet>(C().controls);
        return true;
    }
    // The interface of the object the node is part of, counted, or null.
    static nGZSceneGraph::NodeInterfaceRef *__fastcall Nearest(nGZSceneGraph::NodeInterfaceRef *self, void *, Plain *node,
                                                               uint32_t iid)
    {
        Log("%s is part of %#x: %d", Name(node).c_str(), iid, C().hitIsObject);
        void *found = nullptr;
        if (C().hitIsObject) {
            FakeModel &model = W().model[C().hit];
            model.count.Add();
            found = &model;
        }
        std::memcpy(static_cast<void *>(self), &found, sizeof(found));
        return self;
    }

    // GDI
    static void *__stdcall GetDC(void *window)
    {
        Log("get DC of %s", Name(window).c_str());
        return C().noDC ? nullptr : reinterpret_cast<void *>(uintptr_t(0xdc0));
    }
    static int32_t __stdcall ReleaseDC(void *, void *dc)
    {
        Log("DC %#x released", unsigned(uintptr_t(dc)));
        return 1;
    }
    static void *__stdcall CreateDIBSection(void *dc, const void *info, uint32_t usage, void **bits, void *, uint32_t)
    {
        Log("mask made for %#x: %s, %u", unsigned(uintptr_t(dc)), Words(info, 12).c_str(), usage);
        *bits = C().maskBits;
        return reinterpret_cast<void *>(uintptr_t(0xb01));
    }
    static void *__stdcall CreateCompatibleBitmap(void *dc, int32_t width, int32_t height)
    {
        Log("bitmap made for %#x: %d %d", unsigned(uintptr_t(dc)), width, height);
        return reinterpret_cast<void *>(uintptr_t(0xb02));
    }
    static int32_t __stdcall DeleteObject(void *object)
    {
        Log("%#x deleted", unsigned(uintptr_t(object)));
        return 1;
    }
    static int32_t __stdcall DestroyCursor(void *cursor)
    {
        Log("cursor %#x destroyed", unsigned(uintptr_t(cursor)));
        return 1;
    }
    static int32_t __stdcall SetDIBits(void *dc, void *bitmap, uint32_t first, uint32_t rows, const void *pixels,
                                       const void *info, uint32_t usage)
    {
        ++C().drawn;
        Log("draws on %#x by %#x: rows %u %u, usage %u, pixels %08x", unsigned(uintptr_t(bitmap)), unsigned(uintptr_t(dc)),
            first, rows, usage, HashOf(pixels, kSide * kSide));
        Log("  as %s, colours %08x", Words(info, 10).c_str(), HashOf(static_cast<const uint8_t *>(info) + 40, 1024));
        return int32_t(rows);
    }
};

struct CameraServices {
    Cell toolbar{0x10cc28c, nullptr};
    Cell windows{0x10f51ac, &gCamera.windows};
    // The resource manager, in the two caches it has.
    Cell resources{0x10cc2d8, &gCamera.resources}, moreResources{0x10f51a8, &gCamera.resources};
    shape::StandIn com{0x1ae18d, &GZCOM, &CameraStands::Com};
    shape::StandIn loadScript{0xb41b50, &LoadUIScript, &CameraStands::LoadScript};
    shape::StandIn nearest{0x256d10, &nGZSceneGraph::NodeInterfaceRef::AssignNearestOfKind, &CameraStands::Nearest};
    Cell getDC{0xd9a518, reinterpret_cast<const void *>(&CameraStands::GetDC)};
    Cell releaseDC{0xd9a514, reinterpret_cast<const void *>(&CameraStands::ReleaseDC)};
    Cell createSection{0xd9a09c, reinterpret_cast<const void *>(&CameraStands::CreateDIBSection)};
    Cell createBitmap{0xd9a0a4, reinterpret_cast<const void *>(&CameraStands::CreateCompatibleBitmap)};
    Cell deleteObject{0xd9a0a8, reinterpret_cast<const void *>(&CameraStands::DeleteObject)};
    Cell destroyCursor{0xd9a5ac, reinterpret_cast<const void *>(&CameraStands::DestroyCursor)};
    Cell setBits{0xd9a0a0, reinterpret_cast<const void *>(&CameraStands::SetDIBits)};

    void Reset(Rng &rng)
    {
        CameraWorld &c = gCamera;
        CameraTables &t = CameraT();
        W().sceneSystem.vt = t.sceneSystem.Slots();
        Place(c.scene, t.scene, "scene window");
        Place(c.window, t.window, "window");
        Place(c.windows, t.windows, "window manager");
        Place(c.cursors, t.cursors, "cursor manager");
        Place(c.cameras, t.cameras, "cameras");
        Place(c.com, t.com, "com");
        Place(c.resources, t.resources, "resources");
        Place(c.resource, t.resource, "resource");
        Place(c.icon, t.icon, "icon");
        Place(c.iconWindow, t.child, "icon window");
        Place(c.iconParent, t.child, "icon's parent");
        Place(c.image, t.image, "image");
        Place(c.controls, t.controls, "controls");
        Place(c.markWindow, t.child, "mark");
        Place(c.toolbar, t.toolbar, "toolbar");
        Place(c.root, t.root, "root");
        Place(c.strategies, t.strategies, "strategies");
        Place(c.strategy, T().plain, "strategy");
        Place(c.hitNode, t.node, "hit node");
        static const int32_t bases[] = {-4, int32_t(offsetof(Controller, behaviour)) - 4, 0x7000};
        c.controller.vt = nullptr;
        c.controller.bases = bases;
        Place(c.controller.behaviour, t.behaviour, "camera");

        c.sims1 = rng.Chance(85);
        c.noIconClass = rng.Chance(15);
        c.noImage = rng.Chance(15);
        c.imageLocks = rng.Chance(85);
        c.noIconParent = rng.Chance(15);
        c.noWindowFace = false;
        c.noDC = rng.Chance(10);
        c.noScript = rng.Chance(15);
        c.noToolbar = rng.Chance(15);
        *GameAddress<const void *>(0x10cc28c) = c.noToolbar ? nullptr : &c.toolbar;
        c.buildMode = rng.Chance(50);
        c.rotatesSims1Way = rng.Chance(50);
        c.panelMode = 6 + int32_t(rng.Below(6));
        c.width = int32_t(rng.Below(80));
        c.height = int32_t(rng.Below(80));
        c.scale = 1 + int32_t(rng.Below(2));
        static constexpr uint32_t kFormats[] = {8, 9, 9, 5};
        c.format = rng.Pick(kFormats);
        for (auto &row : c.pixels) {
            for (uint32_t &pixel : row) pixel = rng.Next() ^ (rng.Next() << 12);
        }
        std::memset(c.unlocked, 0x3c, sizeof(c.unlocked));
        c.locked = false;
        std::memset(c.maskBits, 0x5a, sizeof(c.maskBits));
        c.cursor = nullptr;
        for (float &word : c.ray) word = rng.Quarter(-9, 90);
        c.hit = rng.Chance(20) ? -1 : int(rng.Below(kObjects));
        c.hitIsObject = rng.Chance(50);
        c.distance = rng.Quarter(1, 60);
        for (float &word : c.transform) word = rng.Quarter(-9, 90);
    }
};

// A camera tool of the current side's, with its window and the cameras.
template <class T> struct MadeCamera : Made<T> {
    MadeCamera(difftest::Context &ctx, uint32_t constructor, uint32_t destructor, bool withCameras = true)
        : Made<T>(ctx, constructor, destructor)
    {
        T *const tool = this->Get();
        C().scene.count.Add();
        tool->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&C().scene);
        tool->mCameras = withCameras ? reinterpret_cast<cITSCameraControllerManager *>(&C().cameras) : nullptr;
        tool->mStartX = tool->mStartY = 0;
        tool->mMoved = false;
    }
    void GiveWindow()
    {
        if (this->Get()->mSceneGraphWin) return;
        C().scene.count.Add();
        this->Get()->mSceneGraphWin = reinterpret_cast<cITSWinSceneGraph *>(&C().scene);
    }
};

inline void LogCamera(const cTSUserToolCameraBase *tool)
{
    Log("tool: start %d %d moved %d dragging %d, cameras %s window %s", tool->mStartX, tool->mStartY, tool->mMoved,
        tool->mDragging, Name(tool->mCameras).c_str(), Name(tool->mSceneGraphWin).c_str());
}

// The tool from its factory: the class id, and its end by slot 16.
template <class T, class Prepare>
void CompareCameraCreated(difftest::Context &ctx, uint32_t factory, cIGZUnknown *(__cdecl *create)(), Prepare prepare)
{
    const auto original = ctx.Original<void *(__cdecl *)()>(factory);
    CameraServices services;
    CompareSeeded(ctx, 4, 300, [&](Rng &rng) {
        services.Reset(rng);
        const difftest::AllocationCounter allocations;
        void *const block = gSide ? static_cast<void *>(create()) : original();
        auto *const tool = static_cast<T *>(block);
        Log("table %d count %u window %s dragging %d holds %llu", HasTable(block, 0, T::kVTable), tool->mRefCount,
            Name(tool->mSceneGraphWin).c_str(), tool->mDragging, static_cast<unsigned long long>(allocations.Blocks()));
        void **const table = *static_cast<void ***>(block);
        Log("class %#x", reinterpret_cast<uint32_t(__thiscall *)(void *)>(table[15])(block));
        prepare(rng, tool);
        const uint32_t flags = rng.Below(4);
        void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[16])(block, flags);
        Log("flags %u returns the block %d", flags, result == block);
        if (!(flags & 1)) ::operator delete(block, sizeof(T));
        Log("left %llu", static_cast<unsigned long long>(allocations.Blocks()));
    });
}

// A member that is not virtual: the original at the RVA, or ours.
template <class R, class T, class... P, class... A>
R CallMember(difftest::Context &ctx, uint32_t rva, R (T::*member)(P...), T *tool, A... arguments)
{
    if (gSide) return (tool->*member)(arguments...);
    return ctx.Original<R(__thiscall *)(T *, P...)>(rva)(tool, arguments...);
}

} // namespace cameratoolfx
