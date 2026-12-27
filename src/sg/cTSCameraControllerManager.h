#pragma once
// cTSCameraControllerManager (lane 261125e, row CMB-2): the camera controller manager (class 0x6afa13be, made by the
// factory 0xcc3040 the COM director lists; asked as cITSCameraControllerManager 0x8afa11d4). It keeps the camera
// controllers the configuration file makes (Live, Build, Neighborhood, FirstPerson, CameraMan, CreateASim and the smooth
// ones), one of them active: the active one gets the frames (Update), the input (through the input device map its
// bindings fill) and the view's canvas events, and the manager repeats its ViewerUpdated to its own listeners.
//
// Standalone shape (docs/standalone-shape.md): our class with the game's layout. The factory is hooked and builds ours,
// so the constructor 0xcc2710, the destructors 0xcc27f0 / 0xcc2930 and every slot are in effect through it; the behaviour
// template's bodies are ours (gz/cAbstractBehaviorTypeST.h; the cell 0x1107858 and the registry 0xcc3550 in
// ts/TSBehaviorCopies.cpp).
//
// Layout (0x34 bytes; vtable 0xeb88a0, 42 slots):
//   +0    vtable
//   +4    the behaviour template's count word: only its active bit is used (the manager counts itself at +8)
//   +8    the reference count (AddRef 0x145260, Release 0xcc3680)
//   +0xc  the hold count (Hold / Unhold / IsHeld)
//   +0x10 the controllers (std::vector of counted pointers, the allocator service's heap; realloc 0xcc24d0)
//   +0x1c the active controller's index (-1: none)
//   +0x20 the input device map the active controller's bindings are registered in (class 0xbc168268)
//   +0x24 the viewer
//   +0x28 the configuration's file parser (class 0x5cf9459a)
//   +0x2c the camera parser state (class 0xcb12bac8)
//   +0x30 the controller active before the current one
#include "gz/cAbstractBehaviorTypeST.h"
#include "gz/cFileParser.h"     // nGZCommandParser::cIFileParser
#include "gz/cInputDeviceMap.h" // nGZEvent::cIInputDeviceMap
#include "rz/GameAllocator.h"   // GZServiceAllocator
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSCameraParserState.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cTSCameraGenericController.h"
#include "ts/CountedRef.h"
#include "ts/TSBehaviorCopies.h" // CopyTraits, CameraControllerManagerRegistryFor, the cell 0x1107858

#include <cstddef>
#include <cstdint>
#include <vector>

using CameraControllerManagerBehaviorTraits =
    nTS::behavior_copies::CopyTraits<ts2_rva_1107858, &nTS::behavior_copies::CameraControllerManagerRegistryFor>;

class cTSCameraControllerManager
    : public nGZEvent::cAbstractBehaviorTypeST<cITSCameraControllerManager, CameraControllerManagerBehaviorTraits> {
public:
    using Behavior = nGZEvent::cAbstractBehaviorTypeST<cITSCameraControllerManager, CameraControllerManagerBehaviorTraits>;

    static constexpr size_t kSize = 0x34;
    static constexpr uint32_t kClassId = 0x6afa13be;
    static constexpr uint32_t kIidBehavior2 = 0x3b253dc7;
    static constexpr uint32_t kIidBehaviorType = 0xfb859324;
    // The view's canvas event (its word at +4: 1 the view gained the focus, 2 lost it) and the controllers' ViewerUpdated.
    static constexpr uint32_t kCanvasEvent = 0x1b637474;
    static constexpr uint32_t kViewerUpdated = 0xeb0ec49a;
    static constexpr uint32_t kMaxFrameMs = 100;

    using ControllerRef = fx::CountedRef<cITSCameraGenericController>;
    using ControllerList = std::vector<ControllerRef, GZServiceAllocator<ControllerRef>>;

    cTSCameraControllerManager() = default; // 0xcc2710
    ~cTSCameraControllerManager() override; // 0xcc27f0 (members); 0xcc2930 the deleting destructor

    // cIGZUnknown
    bool QueryInterface(uint32_t riid, void **out) override; // 0xcc3510
    uint32_t AddRef() override;                              // 0x145260 (shared)
    uint32_t Release() override;                             // 0xcc3680

    // cIAbstractBehavior
    void OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3) override; // 0xcc30f0

    // cITSCameraControllerManager
    bool Init() override;                                                   // 0xcc3250
    bool Shutdown() override;                                               // 0xcc3c70
    void LoadConfig(cIGZString *path) override;                             // 0xcc3940
    void ActivateNext() override;                                           // 0xcc3990
    void ActivatePrevious() override;                                       // 0xcc39c0
    bool ActivateController(const char *name) override;                     // 0xcc3b50
    void SetActive(int32_t index) override;                                 // 0xcc39f0
    void AddController(cITSCameraGenericController *controller) override;   // 0xcc2950
    void RemoveController(int32_t index) override;                          // 0xcc36a0
    void SetViewer(nGZSceneGraph::cIViewerRefNode *viewer) override;        // 0xcc3c10
    void Update(uint32_t ms) override;                                      // 0xcc3da0
    void Hold() override;                                                   // 0xcc3d90
    void Unhold() override;                                                 // 0xcc37f0
    bool TranslateInput(const nGZEvent::cInputRecord *record) override;     // 0xcc2eb0
    void SetClearColor(uint8_t red, uint8_t green, uint8_t blue) override;  // 0xcc3b80
    bool SaveState(ifaces::cIGZOStream *stream) override;                   // 0xcc3800
    bool LoadState(ifaces::cIGZIStream *stream) override;                   // 0xcc33e0
    void SetControllerParam(const char *name, uint32_t value) override;     // 0xcc29f0
    nGZSceneGraph::cIViewerRefNode *GetViewer() override;                   // shared_vf_15e970
    uint32_t GetControllerCount() override;                                 // 0x806c60 (shared)
    int32_t FindController(const char *name) override;                      // 0xcc31f0
    cITSCameraGenericController *GetController(uint32_t index) override;    // 0xcc2df0
    cITSCameraGenericController *GetActiveController() override;            // 0xcc2e80
    int32_t GetActiveIndex() override;                                      // 0x147d00 (shared)
    bool IsHeld() override;                                                 // 0xcc33d0
    cITSCameraGenericController *GetPreviousController() override;          // shared_vf_1457d0

    // 0xcc2e20 (thiscall): a fresh input device map for the active controller to register its bindings in.
    void BindCurrent();

    uint32_t mOwnRefCount = 0;                                    // +8
    uint32_t mHoldCount = 0;                                      // +0xc
    ControllerList mControllers;                                  // +0x10
    int32_t mActiveIndex = -1;                                    // +0x1c
    fx::CountedRef<nGZEvent::cIInputDeviceMap> mBindings;         // +0x20
    fx::CountedRef<nGZSceneGraph::cIViewerRefNode> mViewer;       // +0x24
    fx::CountedRef<nGZCommandParser::cIFileParser> mFileParser;   // +0x28
    fx::CountedRef<cITSCameraParserState> mParserState;           // +0x2c
    ControllerRef mPrevious;                                      // +0x30
};

// The hooks' entry points (src/hook/tables/cTSCameraControllerManager.cpp).
struct cTSCameraControllerManagerAdapters {
    // 0xcc3040 (cdecl): the COM creator, a new manager (null when the allocation fails).
    static cITSCameraControllerManager *__cdecl Create();
    // 0xcc2a00 (slot 13 of the manager's table and of its behaviour template's own table 0xeb87f4, which only the
    // template's destructor 0xcc27e0 stores): the registry's event ids in a counted list.
    static nGZEvent::cAttributeIDRange *__fastcall GetEventIds(void *self, void *, nGZEvent::cAttributeIDRange *out);
};

static_assert(offsetof(cTSCameraControllerManager, mOwnRefCount) == 8, "cTSCameraControllerManager +8");
static_assert(offsetof(cTSCameraControllerManager, mHoldCount) == 0xc, "cTSCameraControllerManager +0xc");
static_assert(offsetof(cTSCameraControllerManager, mControllers) == 0x10, "cTSCameraControllerManager +0x10");
static_assert(offsetof(cTSCameraControllerManager, mActiveIndex) == 0x1c, "cTSCameraControllerManager +0x1c");
static_assert(offsetof(cTSCameraControllerManager, mBindings) == 0x20, "cTSCameraControllerManager +0x20");
static_assert(offsetof(cTSCameraControllerManager, mParserState) == 0x2c, "cTSCameraControllerManager +0x2c");
static_assert(offsetof(cTSCameraControllerManager, mPrevious) == 0x30, "cTSCameraControllerManager +0x30");
static_assert(sizeof(cTSCameraControllerManager) == cTSCameraControllerManager::kSize, "cTSCameraControllerManager size");
