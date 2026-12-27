#pragma once
// cITSCameraControllerManager: the camera controller manager's face (class 0x6afa13be queried as 0x8afa11d4; the common
// system's slot 3 answers it, ts/cTSCommonSystem.h; the camera controllers keep it at +0x28). The class is
// sg/cTSCameraControllerManager.h (lane 261125e); the face is cIAbstractBehavior's 15 slots followed by these, and the
// class's deleting destructor at 41.
#include "gz/cGZEventReflector.h" // nGZEvent::cIAbstractBehavior

#include <cstdint>

class cITSCameraGenericController; // sg/cTSCameraGenericController.h
class cIGZString;
namespace ifaces {
class cIGZIStream;
class cIGZOStream;
} // namespace ifaces
namespace nGZSceneGraph {
class cIViewerRefNode;
} // namespace nGZSceneGraph
namespace nGZEvent {
struct cInputRecord;
} // namespace nGZEvent

class cITSCameraControllerManager : public nGZEvent::cIAbstractBehavior {
public:
    static constexpr uint32_t kIid = 0x8afa11d4;

    virtual bool Init() = 0;                                              // 15 0xcc3250
    virtual bool Shutdown() = 0;                                          // 16 0xcc3c70
    // 17 0xcc3940: the camera configuration file at `path` run through the parser state, its controllers made; the
    // first one made active.
    virtual void LoadConfig(cIGZString *path) = 0;
    virtual void ActivateNext() = 0;                                      // 18 0xcc3990 (wraps to the first)
    virtual void ActivatePrevious() = 0;                                  // 19 0xcc39c0 (wraps to the last)
    // 20 0xcc3b50: the controller registered under `name` made the active one (the live camera asks for "CameraMan" /
    // "CameraManNH"); false when there is none.
    virtual bool ActivateController(const char *name) = 0;
    virtual void SetActive(int32_t index) = 0;                            // 21 0xcc39f0 (-1: none)
    virtual void AddController(cITSCameraGenericController *controller) = 0; // 22 0xcc2950
    virtual void RemoveController(int32_t index) = 0;                     // 23 0xcc36a0
    // 24 0xcc3c10: the viewer slot 33 answers, every controller placed on it (sg/cSceneManager.cpp).
    virtual void SetViewer(nGZSceneGraph::cIViewerRefNode *viewer) = 0;
    virtual void Update(uint32_t ms) = 0;                                 // 25 0xcc3da0: one frame (at most 100 ms)
    virtual void Hold() = 0;                                              // 26 0xcc3d90: the hold count (+0xc) up
    virtual void Unhold() = 0;                                            // 27 0xcc37f0: down, not below zero
    // 28 0xcc2eb0: an input record turned into events for the active controller (the binding table's slot 3).
    virtual bool TranslateInput(const nGZEvent::cInputRecord *record) = 0;
    virtual void SetClearColor(uint8_t red, uint8_t green, uint8_t blue) = 0; // 29 0xcc3b80
    virtual bool SaveState(ifaces::cIGZOStream *stream) = 0;              // 30 0xcc3800: the "Live" camera's state
    virtual bool LoadState(ifaces::cIGZIStream *stream) = 0;              // 31 0xcc33e0: the named camera's state
    // 32 0xcc29f0: forwarded to the parser state's slot 7 (a tail call).
    virtual void SetControllerParam(const char *name, uint32_t value) = 0;
    virtual nGZSceneGraph::cIViewerRefNode *GetViewer() = 0;              // 33 shared_vf_15e970 (+0x24)
    virtual uint32_t GetControllerCount() = 0;                            // 34 shared 0x806c60
    virtual int32_t FindController(const char *name) = 0;                 // 35 0xcc31f0: case-blind; -1 when none
    virtual cITSCameraGenericController *GetController(uint32_t index) = 0; // 36 0xcc2df0: null out of range
    virtual cITSCameraGenericController *GetActiveController() = 0;       // 37 0xcc2e80
    virtual int32_t GetActiveIndex() = 0;                                 // 38 shared 0x147d00 (+0x1c)
    // 39 0xcc33d0: the hold count (+0xc) above zero; while held, the camera controllers leave the viewer alone.
    virtual bool IsHeld() = 0;
    // 40 shared_vf_1457d0 (+0x30): the controller active before the current one (SetActive keeps it when it switches).
    virtual cITSCameraGenericController *GetPreviousController() = 0;
};
