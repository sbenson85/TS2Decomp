// Neighbourhood camera commands (docs/ui-testing.md, "Neighbourhood camera"): read, place and pin the neighbourhood
// view's camera, so a scenario that clicks on the neighbourhood sees the same view every run.
//
//   camera                          log the active controller, the point (current and target), zoom level and current
//                                   zoom, heading index and current heading, velocity, and whether the manager is held
//   camera set X Y Z [ZOOM [HEAD]]  the point's target (the camera's own SetTargetPoint, which keeps it inside the
//                                   terrain), the zoom level and heading index (the settings interface's SetZoomLevel /
//                                   SetHeadingIndex), then every smoothed value at its target (SnapToTargets)
//   camera snap                     SnapToTargets alone: ends a fly-in or pan where it was heading
//   camera pin [X Y Z ZOOM HEAD]    from now on, each tick: when the targets differ from the pinned ones (the current
//                                   targets when none are given), set them again and snap; so the fly-in, edge
//                                   scrolling and panning leave the view where it is
//   camera unpin
//
// What moves the camera (src/sg/cTSCameraSmoothSims1Controller.h): the point, zoom and heading are smoothed values,
// each frame stepping their current value toward a target. The neighbourhood's arrival sets the targets of a fly-in
// (the bookmark restored when the neighbourhood loads, message 0xb6); the velocity (+0x1a8: arrow keys, edge scroll,
// mouse pan) moves the point's target (own slot 4); the mouse wheel and zoom keys the zoom level. A run whose mouse
// rests at the client edge, or whose first frames are slower, ends somewhere else.
//
// The controller: the scene-graph system cached in game cell 0x10cc458 (nTSSG::GetCachedStateService's), its slot 53
// the camera controller manager (cITSCameraControllerManager), GetActiveController; the neighbourhood view's is
// nTSSG::cCameraNeighborhood (ours, src/sg/cCameraNeighborhood.h), found by dynamic_cast. Lots' cameras are other
// classes: the commands then say so and do nothing.
#include "control.h"

#include "game/game.h"
#include "hook/log.h"
#include "sg/cCameraNeighborhood.h"
#include "sg/cITSCameraControllerManager.h"

#define NOMINMAX
#include <windows.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <typeinfo>

namespace {

constexpr uint32_t kSgSystemCache = 0x10cc458;
constexpr int kSgSystemCameraManager = 53;

template <typename Fn> Fn Slot(void *object, int slot) { return reinterpret_cast<Fn>((*static_cast<void ***>(object))[slot]); }

cITSCameraControllerManager *Manager()
{
    __try {
        void *system = *GameAddress<void *>(kSgSystemCache);
        if (!system) return nullptr;
        return Slot<cITSCameraControllerManager *(__thiscall *)(void *)>(system, kSgSystemCameraManager)(system);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

cITSCameraGenericController *Active(cITSCameraControllerManager *manager)
{
    __try {
        return manager->GetActiveController();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr;
    }
}

nTSSG::cCameraNeighborhood *HoodCamera(cITSCameraGenericController *generic)
{
    __try {
        return dynamic_cast<nTSSG::cCameraNeighborhood *>(generic);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return nullptr; // an object of the image's classes (a reference run): not ours to cast
    }
}

const char *TypeName(cITSCameraGenericController *generic)
{
    __try {
        return typeid(*generic).name();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return "?";
    }
}

struct Pose {
    nGZCompGeom::Vec3 point;
    int32_t zoom, heading;
};

Pose Targets(nTSSG::cCameraNeighborhood *cam) { return {cam->mPoint.mTarget, cam->mZoomLevel, cam->mHeadingIndex}; }

DWORD Apply(nTSSG::cCameraNeighborhood *cam, const Pose &pose, bool setZoom, bool setHeading)
{
    __try {
        cam->SetTargetPoint(&pose.point);
        if (setZoom) cam->SetZoomLevel(pose.zoom);
        if (setHeading) cam->SetHeadingIndex(pose.heading);
        cam->SnapToTargets();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

DWORD Snap(nTSSG::cCameraNeighborhood *cam)
{
    __try {
        cam->SnapToTargets();
        return 0;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return GetExceptionCode();
    }
}

bool Same(const Pose &a, const Pose &b)
{
    const float d = std::fabs(a.point.x - b.point.x) + std::fabs(a.point.y - b.point.y) + std::fabs(a.point.z - b.point.z);
    return d < 0.01f && a.zoom == b.zoom && a.heading == b.heading;
}

bool gPinned = false;
Pose gPin{};
uint32_t gPinApplied = 0;

nTSSG::cCameraNeighborhood *Find(const char *what, bool quiet = false)
{
    cITSCameraControllerManager *manager = Manager();
    if (!manager) {
        if (!quiet) Log("control: %s: no camera controller manager yet (frame %u)", what, ControlFrame());
        return nullptr;
    }
    cITSCameraGenericController *generic = Active(manager);
    if (!generic) {
        if (!quiet) Log("control: %s: no active camera controller (frame %u)", what, ControlFrame());
        return nullptr;
    }
    nTSSG::cCameraNeighborhood *cam = HoodCamera(generic);
    if (!cam && !quiet) Log("control: %s: the active camera is not the neighbourhood's (%s; frame %u)", what, TypeName(generic), ControlFrame());
    return cam;
}

void LogCamera(const char *what, nTSSG::cCameraNeighborhood *cam)
{
    cITSCameraControllerManager *manager = Manager();
    bool held = false;
    __try {
        held = manager && manager->IsHeld();
    } __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    const nGZCompGeom::Vec3 &c = cam->mPoint.mCurrent, &t = cam->mPoint.mTarget;
    Log("control: %s: point %.2f %.2f %.2f (target %.2f %.2f %.2f) zoom level %d (current %.3f) heading %d (current %.3f) velocity "
        "%.2f %.2f %.2f%s%s (frame %u)",
        what, c.x, c.y, c.z, t.x, t.y, t.z, cam->mZoomLevel, cam->mZoom.mCurrent, cam->mHeadingIndex, cam->mMove.mCurrent, cam->mVelocityX,
        cam->mVelocityY, cam->mVelocityZ, held ? " held" : "", gPinned ? " pinned" : "", ControlFrame());
}

} // namespace

void CameraOnFrame(uint32_t frame)
{
    if (!gPinned) return;
    nTSSG::cCameraNeighborhood *cam = Find("camera pin", true);
    if (!cam) return;
    const Pose found = Targets(cam);
    if (Same(found, gPin) && Same({cam->mPoint.mCurrent, gPin.zoom, gPin.heading}, gPin)) return;
    const bool log = gPinApplied < 20 || (gPinApplied + 1) % 500 == 0;
    if (log)
        Log("control: camera pin: found target %.3f %.3f %.3f zoom level %d heading %d, current %.3f %.3f %.3f (frame %u)", found.point.x,
            found.point.y, found.point.z, found.zoom, found.heading, cam->mPoint.mCurrent.x, cam->mPoint.mCurrent.y, cam->mPoint.mCurrent.z, frame);
    if (DWORD fault = Apply(cam, gPin, true, true)) {
        Log("control: camera pin: raised exception 0x%08lx at frame %u; unpinned", fault, frame);
        gPinned = false;
        return;
    }
    if (++gPinApplied <= 20 || gPinApplied % 500 == 0) LogCamera(("camera pin: re-applied (" + std::to_string(gPinApplied) + ")").c_str(), cam);
}

bool CameraCommand(const std::string &command)
{
    if (command != "camera" && command.rfind("camera ", 0) != 0) return false;
    const std::string args = command.size() > 7 ? command.substr(7) : "";
    if (args == "unpin") {
        gPinned = false;
        Log("control: camera unpinned (re-applied %u times; frame %u)", gPinApplied, ControlFrame());
        return true;
    }
    nTSSG::cCameraNeighborhood *cam = Find("camera");
    if (!cam) return true;
    if (args.empty()) {
        LogCamera("camera", cam);
        return true;
    }
    if (args == "snap") {
        if (DWORD fault = Snap(cam)) Log("control: camera snap raised exception 0x%08lx", fault);
        else LogCamera("camera snapped", cam);
        return true;
    }
    const bool set = args.rfind("set ", 0) == 0, pin = args == "pin" || args.rfind("pin ", 0) == 0;
    if (!set && !pin) {
        Log("control: camera: unknown \"%s\" (set X Y Z [ZOOM [HEADING]], snap, pin [X Y Z ZOOM HEADING], unpin)", args.c_str());
        return true;
    }
    Pose pose = Targets(cam);
    float v[5];
    int n = 0;
    const char *p = args.c_str() + (set ? 4 : 3);
    while (n < 5) {
        char *end = nullptr;
        const float f = std::strtof(p, &end);
        if (end == p) break;
        v[n++] = f;
        p = end;
    }
    if ((set && n < 3) || (pin && n != 0 && n != 5)) {
        Log("control: camera %s: expected %s", set ? "set" : "pin", set ? "X Y Z [ZOOM [HEADING]]" : "nothing or X Y Z ZOOM HEADING");
        return true;
    }
    if (n >= 3) pose.point = {v[0], v[1], v[2]};
    if (n >= 4) pose.zoom = static_cast<int32_t>(v[3]);
    if (n >= 5) pose.heading = static_cast<int32_t>(v[4]);
    if (DWORD fault = Apply(cam, pose, n >= 4, n >= 5)) {
        Log("control: camera %s raised exception 0x%08lx", set ? "set" : "pin", fault);
        return true;
    }
    if (pin) {
        gPin = Targets(cam); // as the camera kept them (the point inside the terrain)
        gPinned = true;
        gPinApplied = 0;
    }
    LogCamera(set ? "camera set" : "camera pinned", cam);
    return true;
}
