#include "sg/cMaterialParser.h"
#include "sg/cTSConfigMaterialSettings.h"

#include "game/vtable.h"
#include "gz/cGZAny.h"              // gz::AnyBoolean, gz::AnyUint32 (the defaults and the reparse value)
#include "gz/cGZPropertyManager.h"  // cIGZPropertyManagerString (the settings' watches)
#include "gz/cIGZMessage2Standard.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPropertySet.h"     // cIGZPropertySetString, GZServiceString
#include "misc/UtilitiesE.h"        // GetMaterialParserCached
#include "rz/Singleton_20ddfb.h"    // RZFramework

#pragma comment(linker, "/alternatename:_cTSConfigMaterialSettings_Constructor=??0cTSConfigMaterialSettings@@QAE@XZ")

extern "C" const int cTSConfigMaterialSettings_Anchor = 1;

namespace {

constexpr uint32_t kPropertyManagerId = 0x0ac1887e; // the settings (cGZPropertyManager.h)
constexpr uint32_t kPropertySetIid = 0x4bb0d269;    // cIGZPropertySetString

// A service from the framework (none without a framework or a service), released when it goes.
template <class T> struct ServiceRef {
    T *p = nullptr;
    ServiceRef(uint32_t id, uint32_t iid)
    {
        if (cIGZFrameWork *const framework = RZFramework())
            framework->GetSystemService(id, iid, reinterpret_cast<void **>(&p));
    }
    ServiceRef(const ServiceRef &) = delete;
    ServiceRef &operator=(const ServiceRef &) = delete;
    ~ServiceRef()
    {
        if (p) p->Release();
    }
};

// The material parser's variables (the unnamed group). The parser is used unchecked, as the original does.
void SetParserVariable(const char *name, const char *value) { GetMaterialParserCached()->SetPair(nullptr, name, value); }

void RemoveParserVariable(const char *name) { GetMaterialParserCached()->RemovePair(nullptr, name); }

// One setting watched: `type` is the message the manager sends this target when `name` changes; `defaultValue` the
// value the setting takes when it has none.
void Watch(cIGZPropertyManagerString *manager, cIGZMessageTarget2 *target, uint32_t type, const char *name,
           cIGZAny &&defaultValue)
{
    const GZServiceString key(name);
    manager->AddNotification(target, type, &key, &defaultValue);
}

} // namespace

cTSConfigMaterialSettings::cTSConfigMaterialSettings() = default;

cTSConfigMaterialSettings::~cTSConfigMaterialSettings() = default;

bool cTSConfigMaterialSettings::QueryInterface(uint32_t riid, void **out) { return rz::cRZUnknown::QueryInterface(riid, out); }

uint32_t cTSConfigMaterialSettings::AddRef() { return rz::cRZUnknown::AddRef(); }

uint32_t cTSConfigMaterialSettings::Release() { return rz::cRZUnknown::Release(); }

bool cTSConfigMaterialSettings::Init()
{
    const ServiceRef<cIGZPropertyManagerString> settings(kPropertyManagerId, cIGZPropertyManagerString::kIid);
    cIGZPropertyManagerString *const manager = settings.p;
    cIGZMessageTarget2 *const target = MessageTarget();
    // ORIGINAL-BUG: the property manager is not null-checked.
    Watch(manager, target, kSpecHighlights, "specHighlights", gz::AnyBoolean(1));
    Watch(manager, target, kUseShaders, "useShaders", gz::AnyBoolean(1));
    Watch(manager, target, kUsePS30, "usePS30", gz::AnyBoolean(1));
    Watch(manager, target, kRaiseLightSnowFF, "raiseLightSnowFF", gz::AnyBoolean(0));
    Watch(manager, target, kReduceBoneWeights, "reduceBoneWeights", gz::AnyBoolean(0));
    Watch(manager, target, kMorph, "morph", gz::AnyBoolean(1));
    Watch(manager, target, kVS2LoopsFunctional, "vs2LoopsFunctional", gz::AnyBoolean(0));
    Watch(manager, target, kSimpleTerrain, "simpleTerrain", gz::AnyBoolean(0));
    Watch(manager, target, kFlagSkinnedObjects, "flagSkinnedObjects", gz::AnyBoolean(0));
    Watch(manager, target, kGPUCompositing, "gpuCompositing", gz::AnyBoolean(0));
    Watch(manager, target, kImageDataSizeReductionOnLoad, "imageDataSizeReductionOnLoad", gz::AnyUint32(0));
    Watch(manager, target, kBumpMapping, "bumpMapping", gz::AnyBoolean(1));
    Watch(manager, target, kCausticsEnabled, "causticsEnabled", gz::AnyBoolean(1));
    Watch(manager, target, kUseLODs, "useLODs", gz::AnyBoolean(0));
    ReparseShaders();
    return true;
}

bool cTSConfigMaterialSettings::Shutdown()
{
    const ServiceRef<cIGZPropertyManagerString> settings(kPropertyManagerId, cIGZPropertyManagerString::kIid);
    // ORIGINAL-BUG: 0xb3a740 does not null-check the property manager before RemoveAllNotifications.
    settings.p->RemoveAllNotifications(MessageTarget());
    return true;
}

void cTSConfigMaterialSettings::ReparseShaders()
{
    const ServiceRef<cIGZPropertySetString> settings(kPropertyManagerId, kPropertySetIid);
    if (!settings.p) return;
    const GZServiceString key("reparseShaders");
    gz::AnyBoolean reparse(1);
    settings.p->SetProperty(&key, &reparse);
}

void cTSConfigMaterialSettings::SetReduceBoneWeights(bool on)
{
    if (on) SetParserVariable("stdMatReduceBoneWeights", "true");
    else RemoveParserVariable("stdMatReduceBoneWeights");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetBumpMapping(bool on)
{
    SetParserVariable("bumpMapping", on ? "true" : "false");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetCausticsEnabled(bool on)
{
    SetParserVariable("causticsEnabled", on ? "true" : "false");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetFlagSkinnedObjects(bool on)
{
    SetParserVariable("flagSkinnedObjects", on ? "true" : "false");
    ReparseShaders();
}

// GPU compositing on: the CPU compositing variable removed.
void cTSConfigMaterialSettings::SetGPUCompositing(bool on)
{
    if (on) RemoveParserVariable("useCPUCompositingTextures");
    else SetParserVariable("useCPUCompositingTextures", "true");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetMorph(bool on)
{
    if (on) RemoveParserVariable("stdMatMorphState");
    else SetParserVariable("stdMatMorphState", "false");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetRaiseLightSnowFF(bool on)
{
    if (on) SetParserVariable("kRaiseLightSnowFF", "true");
    else RemoveParserVariable("kRaiseLightSnowFF");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetSimpleTerrain(bool on)
{
    SetParserVariable("simpleTerrain", on ? "true" : "false");
    ReparseShaders();
}

// Specular highlights off: the specular power forced to "0".
void cTSConfigMaterialSettings::SetSpecHighlights(bool on)
{
    if (on) RemoveParserVariable("stdMatSpecPower");
    else SetParserVariable("stdMatSpecPower", "0");
    ReparseShaders();
}

// Levels of detail on: the eye gizmo disabled.
void cTSConfigMaterialSettings::SetUseLODs(bool on)
{
    if (on) SetParserVariable("eyeGizmoEnable", "false");
    else RemoveParserVariable("eyeGizmoEnable");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetUsePS30(bool on)
{
    if (on) RemoveParserVariable("kUsePS30");
    else SetParserVariable("kUsePS30", "0");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetUseShaders(bool on)
{
    if (on) RemoveParserVariable("kUseShaderPrograms");
    else SetParserVariable("kUseShaderPrograms", "0");
    ReparseShaders();
}

void cTSConfigMaterialSettings::SetVS2LoopsFunctional(bool on)
{
    SetParserVariable("vs2LoopsFunctional", on ? "true" : "false");
    ReparseShaders();
}

bool cTSConfigMaterialSettings::DoMessage(void *message)
{
    if (!message) return false;
    cIGZMessage2Standard *standard = nullptr;
    // ORIGINAL-BUG: the query's result is not checked; a message without the standard interface faults on the null
    // `standard` (the property manager only sends standard messages).
    static_cast<cIGZUnknown *>(message)->QueryInterface(cIGZMessage2Standard::kIid, reinterpret_cast<void **>(&standard));
    void (cTSConfigMaterialSettings::*setter)(bool) = nullptr;
    bool handled = true;
    switch (standard->GetType()) {
    case kReduceBoneWeights: setter = &cTSConfigMaterialSettings::SetReduceBoneWeights; break;
    case kBumpMapping: setter = &cTSConfigMaterialSettings::SetBumpMapping; break;
    case kCausticsEnabled: setter = &cTSConfigMaterialSettings::SetCausticsEnabled; break;
    case kFlagSkinnedObjects: setter = &cTSConfigMaterialSettings::SetFlagSkinnedObjects; break;
    case kGPUCompositing: setter = &cTSConfigMaterialSettings::SetGPUCompositing; break;
    case kMorph: setter = &cTSConfigMaterialSettings::SetMorph; break;
    case kRaiseLightSnowFF: setter = &cTSConfigMaterialSettings::SetRaiseLightSnowFF; break;
    case kSimpleTerrain: setter = &cTSConfigMaterialSettings::SetSimpleTerrain; break;
    case kSpecHighlights: setter = &cTSConfigMaterialSettings::SetSpecHighlights; break;
    case kUseLODs: setter = &cTSConfigMaterialSettings::SetUseLODs; break;
    case kUsePS30: setter = &cTSConfigMaterialSettings::SetUsePS30; break;
    case kUseShaders: setter = &cTSConfigMaterialSettings::SetUseShaders; break;
    case kVS2LoopsFunctional: setter = &cTSConfigMaterialSettings::SetVS2LoopsFunctional; break;
    case kImageDataSizeReductionOnLoad: ReparseShaders(); break;
    default: handled = false; break;
    }
    // A setting's value: the byte at +4 of the message's second data pointer (a property value).
    if (setter && standard->HasData2()) {
        if (const void *const value = standard->GetVoid2()) (this->*setter)(static_cast<const uint8_t *>(value)[4] != 0);
    }
    if (standard) standard->Release();
    return handled;
}
