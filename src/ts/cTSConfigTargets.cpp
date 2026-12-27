#include "ts/cTSConfigTargets.h"

#include "gz/cCanvasW32.h"         // cICanvasW32Behavior (the window service)
#include "gz/cFloatEvents.h"
#include "gz/cGZAny.h"
#include "gz/cGZEventReflector.h"  // AsAttributeValue
#include "gz/cGZPropertyManager.h" // cIGZPropertyManagerString (the settings)
#include "gz/cIGZMessage2Standard.h"
#include "gz/GraphicServices.h"    // SetCurrentDeviceFlag (the device flags)
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cVector4fEvent.h"
#include "misc/UtilitiesE.h"       // GetMaterialParserCached, GetCachedQueriedObject
#include "rz/Singleton_20ddfb.h"   // RZFramework
#include "rz/StaticGetters.h"      // GetDirectorFrameworkObject
#include "sg/DetailObject.h"       // nGZSceneGraph::GetDetailObject
#include "sg/SGUtilities.h"        // FindNodeOfKindByName, MakeBoxMesh
#include "sg/cDisplayListCensorRenderStrategy.h" // cITSDisplayListRenderStrategy
#include "sg/cGeometryNode.h"
#include "sg/cIDisplayList.h"      // cIDisplayList
#include "sg/cIViewerRefNode.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cMaterialManager.h"
#include "sg/cMaterialParser.h"    // cIMaterialParser
#include "sg/cShapeRefNode.h"
#include "sg/cSubsetBindingIterator.h"

namespace {

constexpr uint32_t kMessageTargetIid = 0x452294aa;
constexpr uint32_t kWindowServiceId = 0xfb6372ee;      // the window (cCanvasW32.h)
constexpr uint32_t kWindowBehaviorIid = 0x5b637209;
constexpr uint32_t kPropertyManagerId = 0x0ac1887e;    // the settings (cGZPropertyManager.h)
constexpr uint32_t kPowerFlag4 = 4, kPowerFlag10 = 0x10;
constexpr uint32_t kDeviceFlag1 = 1, kDeviceFlag40 = 0x40;
constexpr uint32_t kCensorRenderStrategyClassId = 0x0bf07804u;
constexpr uint32_t kCensorRenderStrategyIid = 0x2ca4c07du;

constexpr uint32_t kShapeRefNodeClassId = 0x65245517u;
constexpr uint32_t kShapeClassId = 0xfc6eb1f7u;

constexpr char kPostProcessingShape[] = "PostProcessingShapeRef";
constexpr char kPostProcessingMaterial[] = "postprocessingmaterial";
// The shape's attributes the effects' parameters are (film grain and letterbox share one and differ by index).
constexpr uint32_t kBloomAttribute = 0x09f5fdc0u;
constexpr uint32_t kVignetteAttribute = 0x09f5fdbcu;
constexpr uint32_t kScalarEffectAttribute = 0x09f5fdb0u;

// A counted object, released when it goes.
template <class T> struct CountedRef {
    T *p = nullptr;
    CountedRef() = default;
    CountedRef(const CountedRef &) = delete;
    CountedRef &operator=(const CountedRef &) = delete;
    ~CountedRef()
    {
        if (p) p->Release();
    }
    T *operator->() const { return p; }
};

// A service from the framework (none without a framework or a service).
template <class T> struct ServiceRef : CountedRef<T> {
    ServiceRef(uint32_t id, uint32_t iid)
    {
        if (cIGZFrameWork *const framework = RZFramework()) {
            void *service = nullptr;
            framework->GetSystemService(id, iid, &service);
            this->p = static_cast<T *>(service);
        }
    }
};

// A new object of the class `classId`, made by the class factory.
template <class T> struct NewObject : CountedRef<T> {
    explicit NewObject(uint32_t classId)
    {
        void *made = nullptr;
        GZCOM()->GetClassObject(classId, T::kIid, &made);
        this->p = static_cast<T *>(made);
    }
};

// `target` is told of the setting `name` with `message`; `defaultValue` (a gz::Any*) is the setting's until it is set.
template <class Value>
void Watch(cIGZPropertyManagerString *settings, cIGZMessageTarget2 *target, uint32_t message, const char *name,
           Value defaultValue)
{
    GZServiceString key(name);
    settings->AddNotification(target, message, &key, &defaultValue);
}

// The post-processing shape's node in the viewer's scene.
bool FindPostProcessingShape(nGZSceneGraph::cIViewerRefNode *scene, CountedRef<nGZSceneGraph::cIShapeRefNode> &found)
{
    void *node = nullptr;
    const bool isThere = nGZSceneGraph::FindNodeOfKindByName(kPostProcessingShape, scene, -1,
                                                             nGZSceneGraph::cIShapeRefNode::kIid, &node);
    found.p = static_cast<nGZSceneGraph::cIShapeRefNode *>(node);
    return isThere;
}

// The place of the parameter `name`, of the type `Event` carries, among the material's attributes, into `index`.
template <class Event>
void FindParameter(nGZSceneGraph::cIMaterialAttributes *attributes, const char *name, int32_t &index)
{
    nGZSceneGraph::AttributeRef found;
    attributes->FindAttribute(&found, name, Event::kType);
    if (found.mName && found.mWidth == sizeof(Event::mValue)) index = static_cast<int32_t>(found.mIndex);
}

template <class Event>
void SetParameter(nGZSceneGraph::cIViewerRefNode *scene, uint32_t attribute, int32_t index, const Event &value)
{
    if (!scene) return;
    CountedRef<nGZSceneGraph::cIShapeRefNode> shapeRef;
    if (FindPostProcessingShape(scene, shapeRef) && index >= 0)
        shapeRef->SetAttribute(attribute, static_cast<uint32_t>(index), nGZEvent::AsAttributeValue(&value));
}

// The value a setting message carries: the byte (or word) at +4 of its second data pointer.
uint8_t SettingByte(cIGZMessage2Standard *message) { return static_cast<const uint8_t *>(message->GetVoid2())[4]; }
uint32_t SettingWord(cIGZMessage2Standard *message)
{
    return *reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(message->GetVoid2()) + 4);
}

} // namespace

cTSConfigTargets::cTSConfigTargets() = default;

cTSConfigTargets::~cTSConfigTargets() = default; // +0x30, then +0x2c, then the material handle

bool cTSConfigTargets::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kMessageTargetIid) return rz::cRZUnknown::QueryInterface(riid, out);
    *out = static_cast<cIGZMessageTarget2 *>(this);
    AddRef();
    return true;
}

uint32_t cTSConfigTargets::AddRef() { return rz::cRZUnknown::AddRef(); }

uint32_t cTSConfigTargets::Release() { return rz::cRZUnknown::Release(); }

bool cTSConfigTargets::Init() { return true; }

bool cTSConfigTargets::Shutdown()
{
    if (cIGZUnknown *const old = mRenderStrategy.p) {
        mRenderStrategy.p = nullptr;
        old->Release();
    }
    StopWatching();
    return true;
}

void cTSConfigTargets::Invalidate()
{
    if (mRenderStrategy.p) static_cast<nTSSG::cITSDisplayListRenderStrategy *>(mRenderStrategy.p)->EnsureSurfaces();
}

void cTSConfigTargets::StartWatching()
{
    if (mWatching) return;
    mWatching = 1;
    const ServiceRef<cIGZPropertyManagerString> service(kPropertyManagerId, cIGZPropertyManagerString::kIid);
    // ORIGINAL-BUG: the property manager is not null-checked.
    cIGZPropertyManagerString *const settings = service.p;
    cIGZMessageTarget2 *const target = MessageTarget();
    Watch(settings, target, kPowerFlag10Message, "simInBackground", gz::AnyBoolean(0));
    Watch(settings, target, kPowerFlag4Message, "sleepInBackground", gz::AnyBoolean(1));
    Watch(settings, target, kDeviceFlag1Message, "deviceVsynch", gz::AnyBoolean(1));
    Watch(settings, target, kPostProcessingMessage, "enablePostProcessing", gz::AnyBoolean(0));
    Watch(settings, target, kAntialiasingSupportMessage, "antialiasingSupport", gz::AnyUint32(1));
    Watch(settings, target, kAntialiasingQualityMessage, "antialiasingQuality", gz::AnyUint32(0));
    Watch(settings, target, kDeviceFlag40Message, "dynamicRenderStrategy", gz::AnyUint32(0));
    Watch(settings, target, kNhoodWaterReflectionMessage, "nhoodWaterReflection", gz::AnyBoolean(0));
    Watch(settings, target, kMirrorReflectionsMessage, "reflectionWithExtraViewer", gz::AnyBoolean(0));
    Watch(settings, target, kUseTurboRectMessage, "useTurboRect", gz::AnyBoolean(0));
    Watch(settings, target, kDebugRenderResMessage, "debugRenderRes", gz::AnyFloat32(1.0f));
}

void cTSConfigTargets::StopWatching()
{
    const ServiceRef<cIGZPropertyManagerString> settings(kPropertyManagerId, cIGZPropertyManagerString::kIid);
    // ORIGINAL-BUG: the property manager is not null-checked.
    settings.p->RemoveAllNotifications(MessageTarget());
    mWatching = 0;
}

void cTSConfigTargets::AddPostProcessingShape()
{
    if (!mScene) return;
    CountedRef<nGZSceneGraph::cIShapeRefNode> present;
    if (FindPostProcessingShape(mScene, present)) return;

    // ORIGINAL-BUG: neither object the class factory makes is null-checked.
    const NewObject<nGZSceneGraph::cIShapeRefNode> shapeRef(kShapeRefNodeClassId);
    mScene->AddChild(shapeRef.p);
    shapeRef->SetTag(kPostProcessingShape);

    const NewObject<nGZSceneGraph::cIShape> shape(kShapeClassId);
    shapeRef->AddShape(shape.p);

    constexpr float kBoxLow[3] = {-10.0f, -10.0f, -10.0f};
    constexpr float kBoxHigh[3] = {10.0f, 10.0f, 10.0f};
    CountedRef<nGZSceneGraph::cIGeometryNode> box;
    nGZSceneGraph::MakeBoxMesh(&box.p, kBoxLow, kBoxHigh);
    shape->AddPart(box.p, 0);
    shape->BindMaterial(kPostProcessingMaterial, "subset0");

    // Where the bound material keeps the effects' parameters.
    nGZSceneGraph::SubsetBindingRange bindings;
    shape->GetSubsetBindings(&bindings, nullptr);
    if (!bindings.mCursor->IsEqual(bindings.mEnd)) {
        nGZSceneGraph::cIMaterialManager *const materials = GetCachedQueriedObject();
        nGZSceneGraph::cSubsetBinding binding;
        bindings.mCursor->Get(&binding);
        const nGZSceneGraph::MaterialInfo info = materials->GetInfo(static_cast<int32_t>(binding.mMaterial));
        auto *const attributes = static_cast<nGZSceneGraph::cIMaterialAttributes *>(info.parsed);
        if (attributes && !attributes->IsEmpty()) {
            FindParameter<nGZEvent::cVector4fEvent>(attributes, "cameraBloom", mIndices[kBloom]);
            FindParameter<nGZEvent::cVector3fEvent>(attributes, "cameraVignette", mIndices[kVignette]);
            FindParameter<nGZEvent::cFloatEvent>(attributes, "camerafilmgrain", mIndices[kFilmGrain]);
            FindParameter<nGZEvent::cFloatEvent>(attributes, "cameraletterbox", mIndices[kLetterbox]);
        }
    }
    if (bindings.mEnd) bindings.mEnd->Release();
    if (bindings.mBegin) bindings.mBegin->Release();
    if (bindings.mCursor) bindings.mCursor->Release();
}

void cTSConfigTargets::RemovePostProcessingShape()
{
    if (!mScene) return;
    CountedRef<nGZSceneGraph::cIShapeRefNode> shapeRef;
    if (FindPostProcessingShape(mScene, shapeRef)) shapeRef->GetParent()->RemoveChild(shapeRef.p);
    GetCachedQueriedObject()->Reset(kPostProcessingMaterial, 0);
}

void cTSConfigTargets::SetBloomParams(float a, float b, float c, float d)
{
    SetParameter(mScene, kBloomAttribute, mIndices[kBloom], nGZEvent::cVector4fEvent(a, b, c, d));
}

void cTSConfigTargets::SetVignetteParams(float a, float b, float c)
{
    SetParameter(mScene, kVignetteAttribute, mIndices[kVignette], nGZEvent::cVector3fEvent(a, b, c));
}

void cTSConfigTargets::SetFilmGrainParam(float a)
{
    SetParameter(mScene, kScalarEffectAttribute, mIndices[kFilmGrain], nGZEvent::cFloatEvent(a));
}

void cTSConfigTargets::SetLetterboxParam(float a)
{
    SetParameter(mScene, kScalarEffectAttribute, mIndices[kLetterbox], nGZEvent::cFloatEvent(a));
}

bool cTSConfigTargets::DoMessage(void *message)
{
    if (!message) return false;
    cIGZMessage2Standard *standard = nullptr;
    bool handled = false;
    if (static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid,
                                                             reinterpret_cast<void **>(&standard))) {
        handled = true;
        switch (const uint32_t type = standard->GetType()) {
        case kAntialiasingSupportMessage:
        case kUseTurboRectMessage:
        case kAntialiasingQualityMessage:
        case kDebugRenderResMessage:
        case kNhoodWaterReflectionMessage: Invalidate(); break;
        case kDeviceFlag1Message:
            nGZGraphic4::SetCurrentDeviceFlag(kDeviceFlag1, SettingByte(standard));
            break;
        case kDeviceFlag40Message:
            nGZGraphic4::SetCurrentDeviceFlag(kDeviceFlag40, SettingWord(standard) == 1);
            Invalidate();
            break;
        case kPostProcessingMessage: {
            const bool on = SettingByte(standard) != 0;
            Invalidate();
            if (on) AddPostProcessingShape();
            else RemovePostProcessingShape();
            break;
        }
        case kPowerFlag4Message:
        case kPowerFlag10Message: {
            const bool on = SettingByte(standard) != 0;
            const uint32_t bit = type == kPowerFlag4Message ? kPowerFlag4 : kPowerFlag10;
            const ServiceRef<nGZGraphic4::cICanvasW32Behavior> window(kWindowServiceId, kWindowBehaviorIid);
            // ORIGINAL-BUG: the window service is not null-checked.
            const uint32_t flags = window.p->GetPowerFlags();
            window.p->SetPowerFlags(on ? flags | bit : flags & ~bit);
            break;
        }
        case kMirrorReflectionsMessage: {
            const bool on = SettingByte(standard) != 0;
            GetMaterialParserCached()->SetPair(nullptr, "mirrorReflectionsEnabled", on ? "true" : "false");
            Invalidate();
            break;
        }
        default: handled = false; break;
        }
    }
    if (standard) standard->Release();
    return handled;
}

void cTSConfigTargets::SetViewer(nGZSceneGraph::cIViewerRefNode *viewer)
{
    if (viewer != nullptr) {
        mScene = viewer;
        InstallRenderStrategy();
    } else {
        RestoreRenderStrategy();
        mScene = nullptr;
    }
}

void cTSConfigTargets::InstallRenderStrategy()
{
    if (mRenderStrategy.p == nullptr) {
        cIGZCOM *const com = GZCOM();
        void *obj = nullptr;
        com->GetClassObject(kCensorRenderStrategyClassId, kCensorRenderStrategyIid, &obj);
        mRenderStrategy.p = static_cast<cIGZUnknown *>(obj);
    }
    if (mRenderStrategy.p != nullptr) {
        static_cast<nTSSG::cITSDisplayListRenderStrategy *>(mRenderStrategy.p)->EnsureSurfaces();
        auto *const detail = static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject());
        auto *const previous = detail->GetRenderStrategy();
        if (static_cast<cIGZUnknown *>(previous) != mSavedRenderStrategy.p) {
            if (previous != nullptr) previous->AddRef();
            cIGZUnknown *const old = mSavedRenderStrategy.p;
            mSavedRenderStrategy.p = previous;
            if (old != nullptr) old->Release();
        }
        detail->SetRenderStrategy(static_cast<nGZSceneGraph::cIDisplayListRenderStrategy *>(mRenderStrategy.p));
    }
}

void cTSConfigTargets::RestoreRenderStrategy()
{
    if (mScene != nullptr && mSavedRenderStrategy.p != nullptr) {
        auto *const detail = static_cast<nGZSceneGraph::cIDisplayList *>(nGZSceneGraph::GetDetailObject());
        detail->SetRenderStrategy(static_cast<nGZSceneGraph::cIDisplayListRenderStrategy *>(mSavedRenderStrategy.p));
        if (cIGZUnknown *const old = mSavedRenderStrategy.p) {
            mSavedRenderStrategy.p = nullptr;
            old->Release();
        }
    }
}

cTSConfigTargets *__fastcall cTSConfigTargetsAdapters::Construct(void *self, void *)
{
    return ::new (self) cTSConfigTargets();
}

void __fastcall cTSConfigTargetsAdapters::Invalidate(cTSConfigTargets *self, void *) { self->Invalidate(); }
