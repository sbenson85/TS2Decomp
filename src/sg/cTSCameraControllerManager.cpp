#include "sg/cTSCameraControllerManager.h"

#include "game/vtable.h" // As
#include "gz/cIGZCOM.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZString.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZIStream.h"
#include "ifaces/cIGZOStream.h"
#include "rz/Singleton_20ddfb.h" // RZFramework
#include "rz/StaticGetters.h"    // GZCOM
#include "rz/cRZString.h"

#include <cstring>
#include <new>

namespace {

// Classes the manager makes through the COM director (GetClassObject's class and interface ids).
constexpr uint32_t kBaseParserClass = 0xeaaad987, kBaseParserIid = 0x095035f4; // the camera configuration's parser
constexpr uint32_t kFileParserClass = 0x5cf9459a, kFileParserIid = 0x1cf94583;
constexpr uint32_t kBindingsClass = 0xbc168268;
// The view (its canvas events), a framework system service.
constexpr uint32_t kViewServiceId = 0xfb6372ee, kViewServiceIid = 0x5b637209;
// The configuration language's versions the parser accepts.
constexpr uint32_t kParserVersionMin = 1, kParserVersionMax = 4;
// The flags the configuration file is added to the file parser with.
constexpr uint32_t kConfigFileFlags = 3;
// The controller whose state the save keeps.
constexpr const char *kSavedController = "Live";
constexpr uint8_t kStateVersion = 1;


// The base parser, released through its virtual cIGZUnknown base.
struct BaseParserRef {
    nGZCommandParser::cIBaseParser *p = nullptr;
    BaseParserRef() = default;
    BaseParserRef(const BaseParserRef &) = delete;
    BaseParserRef &operator=(const BaseParserRef &) = delete;
    ~BaseParserRef()
    {
        if (p) p->Release();
    }
    void Reset()
    {
        if (nGZCommandParser::cIBaseParser *const old = p) {
            p = nullptr;
            old->Release();
        }
    }
};

// The view service (its event behaviour; null when there is no framework or no view), released when it goes.
struct ViewRef {
    nGZEvent::cIAbstractBehavior *p = nullptr;
    ViewRef()
    {
        if (cIGZFrameWork *const framework = RZFramework())
        {
            void *raw = nullptr;
            framework->GetSystemService(kViewServiceId, kViewServiceIid, &raw);
            p = static_cast<nGZEvent::cIAbstractBehavior *>(raw);
        }
    }
    ViewRef(const ViewRef &) = delete;
    ViewRef &operator=(const ViewRef &) = delete;
    ~ViewRef()
    {
        if (p) p->Release();
    }
};

// A COM class's interface into a counted slot (emptied first).
template <class T> void MakeClass(fx::CountedRef<T> &slot, uint32_t classId, uint32_t iid)
{
    cIGZCOM *const director = GZCOM();
    slot.Reset();
    void *raw = nullptr;
    director->GetClassObject(classId, iid, &raw);
    slot.Adopt(static_cast<T *>(raw));
}

} // namespace

// ---- life ---------------------------------------------------------------------------------------------------------

cTSCameraControllerManager::~cTSCameraControllerManager()
{
    mBindings.Reset();
    mControllers.clear();
}

cITSCameraControllerManager *__cdecl cTSCameraControllerManagerAdapters::Create()
{
    return new (std::nothrow) cTSCameraControllerManager;
}

nGZEvent::cAttributeIDRange *__fastcall cTSCameraControllerManagerAdapters::GetEventIds(void *self, void *,
                                                                                       nGZEvent::cAttributeIDRange *out)
{
    // The template's state only: the same on the manager and on its template base mid-destruction.
    [[msvc::forceinline_calls]] *out = static_cast<cTSCameraControllerManager *>(self)->Behavior::GetEventIds();
    return out;
}

// ---- cIGZUnknown --------------------------------------------------------------------------------------------------

bool cTSCameraControllerManager::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    cITSCameraControllerManager *const self = this;
    if (riid == cITSCameraControllerManager::kIid) {
        *out = self;
        AddRef();
        return true;
    }
    // The behaviour's answers (0x148310).
    switch (riid) {
    case 1:
    case kIidBehavior2:
        *out = self;
        AddRef();
        return true;
    case kIidBehaviorType:
        *out = self;
        return true;
    }
    return false;
}

uint32_t cTSCameraControllerManager::AddRef() { return ++mOwnRefCount; }

uint32_t cTSCameraControllerManager::Release()
{
    if (--mOwnRefCount == 0) {
        delete this;
        return 0;
    }
    return mOwnRefCount;
}

// ---- the behaviour ------------------------------------------------------------------------------------------------

void cTSCameraControllerManager::OnEvent(uint32_t type, uint32_t arg1, void *data, cIGZUnknown *arg3)
{
    Behavior::OnEvent(type, arg1, data, arg3);
    if (type == kCanvasEvent) {
        // The view gained (1) or lost (2) the focus: every controller told.
        const uint32_t code = static_cast<const uint32_t *>(data)[1];
        if (code == 1) {
            for (uint32_t i = 0; i < mControllers.size(); ++i) mControllers[i].Get()->UnidentifiedSlot6(1);
        } else if (code == 2) {
            for (uint32_t i = 0; i < mControllers.size(); ++i) mControllers[i].Get()->UnidentifiedSlot6(0);
        }
    } else if (type == kViewerUpdated) {
        // The active controller moved the camera: the manager's own listeners hear it.
        NotifyListeners(kViewerUpdated, 0, data);
    }
}

// ---- cITSCameraControllerManager ----------------------------------------------------------------------------------

bool cTSCameraControllerManager::Init()
{
    MakeClass(mParserState, cITSCameraParserState::kClassId, cITSCameraParserState::kIid);
    BaseParserRef parser;
    {
        cIGZCOM *const director = GZCOM();
        parser.Reset();
        void *raw = nullptr;
        director->GetClassObject(kBaseParserClass, kBaseParserIid, &raw);
        parser.p = static_cast<nGZCommandParser::cIBaseParser *>(raw);
    }
    MakeClass(mFileParser, kFileParserClass, kFileParserIid);
    // ORIGINAL-BUG: the file parser, the parser state and the base parser are used without a check that they were made.
    mFileParser.Get()->Init();
    mFileParser.Get()->SetParser(parser.p, 0);
    mParserState.Get()->Init();
    mParserState.Get()->RegisterCommands(parser.p);
    parser.p->SetVersionRange(int32_t(kParserVersionMin), int32_t(kParserVersionMax));
    ViewRef view;
    if (view.p) view.p->Connect(kCanvasEvent, this, kCanvasEvent);
    return true;
}

bool cTSCameraControllerManager::Shutdown()
{
    ViewRef view;
    if (view.p) view.p->Disconnect(kCanvasEvent, this, kCanvasEvent);
    SetActive(-1);
    if (mFileParser.Get()) {
        mFileParser.Get()->Shutdown();
        mFileParser.Reset();
    }
    if (mParserState.Get()) {
        mParserState.Get()->Shutdown();
        mParserState.Reset();
    }
    mBindings.Reset();
    mViewer.Reset();
    mPrevious.Reset();
    mControllers.clear();
    return true;
}

void cTSCameraControllerManager::LoadConfig(cIGZString *path)
{
    mFileParser.Get()->AddFile(path->ToChar(), kConfigFileFlags);
    mParserState.Get()->ClearDefinitions();
    mFileParser.Get()->RunFiles();
    mParserState.Get()->ApplyDefinitions(this);
    if (!mControllers.empty()) SetActive(0);
}

void cTSCameraControllerManager::ActivateNext()
{
    const uint32_t count = static_cast<uint32_t>(mControllers.size());
    if (count == 0) return;
    if (static_cast<int32_t>(count - 1) <= mActiveIndex)
        SetActive(0);
    else
        SetActive(mActiveIndex + 1);
}

void cTSCameraControllerManager::ActivatePrevious()
{
    const uint32_t count = static_cast<uint32_t>(mControllers.size());
    if (count == 0) return;
    if (mActiveIndex < 1)
        SetActive(static_cast<int32_t>(count - 1));
    else
        SetActive(mActiveIndex - 1);
}

bool cTSCameraControllerManager::ActivateController(const char *name)
{
    const int32_t index = FindController(name);
    if (index < 0) return false;
    SetActive(index);
    return true;
}

void cTSCameraControllerManager::SetActive(int32_t index)
{
    if (index == mActiveIndex || mControllers.empty()) return;
    if (mActiveIndex >= 0) {
        // The one going: its messages off, ViewerUpdated no longer heard, kept as the previous one.
        const ControllerRef old(GetActiveController());
        if (old.Get()) {
            old.Get()->EnableMessages(false, mViewer.Get());
            old.Get()->Disconnect(kViewerUpdated, this, kViewerUpdated);
            mPrevious.Assign(old.Get());
        }
    }
    mActiveIndex = index;
    if (index >= 0) {
        const ControllerRef active(GetActiveController());
        if (active.Get()) {
            active.Get()->Connect(kViewerUpdated, this, kViewerUpdated);
            active.Get()->EnableMessages(true, mViewer.Get());
        }
    }
    BindCurrent();
}

void cTSCameraControllerManager::BindCurrent()
{
    if (mControllers.empty() || mActiveIndex < 0) return;
    MakeClass(mBindings, kBindingsClass, nGZEvent::cIInputDeviceMap::kIid);
    // The controllers register their bindings through the map's slot 7 (cITSCameraBindingTable names only that slot).
    mControllers[mActiveIndex].Get()->RegisterBindings(As<cITSCameraBindingTable>(mBindings.Get()));
}

void cTSCameraControllerManager::AddController(cITSCameraGenericController *controller)
{
    // ORIGINAL-BUG: a null controller is told its manager before anything else.
    controller->SetManager(this);
    const ControllerRef held(controller);
    mControllers.push_back(held);
}

void cTSCameraControllerManager::RemoveController(int32_t index)
{
    const bool wasActive = mActiveIndex == index;
    if (wasActive) SetActive(-1);
    const ControllerRef held(GetController(static_cast<uint32_t>(index)));
    // ORIGINAL-BUG: an index out of range (a null controller) is told it has no manager all the same.
    held.Get()->SetManager(nullptr);
    mControllers.erase(mControllers.begin() + index);
    if (wasActive && !mControllers.empty()) SetActive(0);
}

void cTSCameraControllerManager::SetViewer(nGZSceneGraph::cIViewerRefNode *viewer)
{
    mViewer.Assign(viewer);
    for (uint32_t i = 0; i < mControllers.size(); ++i) mControllers[i].Get()->PlaceOnScene(viewer);
}

void cTSCameraControllerManager::Update(uint32_t ms)
{
    if (ms > kMaxFrameMs) ms = kMaxFrameMs;
    if (mActiveIndex >= 0 && !IsHeld()) mControllers[mActiveIndex].Get()->Update(ms, mViewer.Get());
    // The configuration file changed on disk: run it again.
    if (mFileParser.Get() && mFileParser.Get()->IsDirty()) {
        mParserState.Get()->ClearDefinitions();
        mFileParser.Get()->RunFiles();
        mParserState.Get()->ApplyDefinitions(this);
    }
}

void cTSCameraControllerManager::Hold() { ++mHoldCount; }

void cTSCameraControllerManager::Unhold()
{
    if (mHoldCount != 0) --mHoldCount;
}

bool cTSCameraControllerManager::TranslateInput(const nGZEvent::cInputRecord *record)
{
    if (mControllers.empty() || mActiveIndex < 0 || IsHeld()) return false;
    cITSCameraGenericController *const active = mControllers[mActiveIndex].Get();
    return mBindings.Get()->Translate(record, active);
}

void cTSCameraControllerManager::SetClearColor(uint8_t red, uint8_t green, uint8_t blue)
{
    nGZSceneGraph::cViewerClearInfo info;
    info.mColor[0] = 1.0f;
    info.mColor[1] = 0.0f;
    info.mColor[2] = 0.0f;
    info.mColor[3] = 0.0f;
    // ORIGINAL-BUG: no viewer check (the scene manager sets one before the colour).
    mViewer.Get()->GetClearInfo(&info);
    info.mColor[0] = 1.0f;
    info.mColor[1] = static_cast<float>(red) / 255.0f;
    info.mColor[2] = static_cast<float>(green) / 255.0f;
    info.mColor[3] = static_cast<float>(blue) / 255.0f;
    mViewer.Get()->SetClearInfo(&info);
}

bool cTSCameraControllerManager::SaveState(ifaces::cIGZOStream *stream)
{
    stream->SetUint8(kStateVersion);
    const int32_t index = FindController(kSavedController);
    if (index < 0) return false;
    stream->SetRZCharStr(kSavedController);
    return GetController(static_cast<uint32_t>(index))->SaveState(stream);
}

bool cTSCameraControllerManager::LoadState(ifaces::cIGZIStream *stream)
{
    uint8_t version = 0; // uninitialised in the original: a silent stream fails the version check
    stream->GetUint8(&version);
    if (version != kStateVersion) return false;
    cRZString name;
    stream->GetGZStr(&name);
    const int32_t index = FindController(name.ToChar());
    return index >= 0 ? GetController(static_cast<uint32_t>(index))->LoadState(stream) : false;
}

void cTSCameraControllerManager::SetControllerParam(const char *name, uint32_t value)
{
    if (mParserState.Get()) mParserState.Get()->RegisterCameraType(name, value);
}

nGZSceneGraph::cIViewerRefNode *cTSCameraControllerManager::GetViewer() { return mViewer.Get(); }

uint32_t cTSCameraControllerManager::GetControllerCount() { return static_cast<uint32_t>(mControllers.size()); }

int32_t cTSCameraControllerManager::FindController(const char *name)
{
    const uint32_t count = GetControllerCount();
    for (uint32_t i = 0; i < count; ++i) {
        cITSCameraGenericController *const controller = GetController(i);
        if (controller && _stricmp(controller->GetName(), name) == 0) return static_cast<int32_t>(i);
    }
    return -1;
}

cITSCameraGenericController *cTSCameraControllerManager::GetController(uint32_t index)
{
    if (index < mControllers.size() && static_cast<int32_t>(index) >= 0) return mControllers[index].Get();
    return nullptr;
}

cITSCameraGenericController *cTSCameraControllerManager::GetActiveController()
{
    return GetController(static_cast<uint32_t>(mActiveIndex));
}

int32_t cTSCameraControllerManager::GetActiveIndex() { return mActiveIndex; }

bool cTSCameraControllerManager::IsHeld() { return mHoldCount != 0; }

cITSCameraGenericController *cTSCameraControllerManager::GetPreviousController() { return mPrevious.Get(); }
