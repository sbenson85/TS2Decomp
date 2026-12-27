#include "sg/cTSSGSystemHelpers.h"

#include "app/AppInit.h"
#include "gz/PropCommands.h"
#include "gz/cGZAny.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZPersistDBRecord.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cIBaseParser.h"
#include "ts/cITSCheatSystem.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSWeatherInfo.h"
#include "misc/UtilitiesE.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "gz/cIGZString.h"
#include "sg/cMaterialParser.h"
#include "sg/cApplyUserLightState.h"
#include "sg/cAttributeEdithShapeColor.h"
#include "sg/cShaderInit.h"
#include "gz/cRZAutoRefCount.h"
#include "gz/CommandParser.h" // EnumTable
#include "game/owned.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSEffectsManager.h"

#include <cstring>
#include <new>
#include <string>

// Alias used by test stand-ins to patch the constructor symbol directly.
#pragma comment(linker, "/alternatename:_cPackedResourceParserSource_Constructor=??0cPackedResourceParserSource@nTSCommon@@QAE@I@Z")

TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10d9ff8); // the user light kinds (tsUserLight)

namespace nTSCommon {

namespace {
constexpr uint32_t kGZUnknownIid = 1; // cIGZUnknown's interface id
} // namespace

cPackedResourceParserSource::cPackedResourceParserSource(uint32_t resourceType) : mResourceType(resourceType) {}

bool cPackedResourceParserSource::QueryInterface(uint32_t riid, void **out)
{
    if (!out) return false;
    if (riid == kGZUnknownIid || riid == kInterfaceId) {
        *out = static_cast<nGZCommandParser::cIParserSource *>(this);
        AddRef();
        return true;
    }
    return false;
}

uint32_t cPackedResourceParserSource::AddRef() { return rz::cRZRefCount::AddRef(); }

uint32_t cPackedResourceParserSource::Release() { return rz::cRZRefCount::Release(); }

namespace {

// The paths this source answers: "packed:/" then a resource key (0x10dae058; its length is the image's 0x1078c6c, 8).
constexpr char kPackedPrefix[] = "packed:/";
constexpr size_t kPackedPrefixLength = sizeof(kPackedPrefix) - 1;

// The persist resource manager, a counted reference (released by the caller); null without a framework.
cIGZPersistResourceManager *AcquireResourceManager()
{
    void *manager = nullptr;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(kPersistResourceManagerService, kPersistResourceManagerIid, &manager);
    return static_cast<cIGZPersistResourceManager *>(manager);
}

} // namespace

// 0xb3ab60 (vf3)
bool cPackedResourceParserSource::AcceptsPath(const char *path)
{
    return std::strncmp(path, kPackedPrefix, kPackedPrefixLength) == 0;
}

// 0xb3a8c0: the key a packed path names. The prefix is skipped and any extension (from the last '.') dropped; the rest
// is parsed as a resource key of this source's type.
cGZPersistResourceKey cPackedResourceParserSource::MakeKey(const char *path) const
{
    std::string name(path + kPackedPrefixLength);
    const size_t dot = name.rfind('.');
    if (dot != std::string::npos) name.resize(dot);
    StringKeyParser::Result parsed = {};
    StringKeyParser::ParseKey(&parsed, name.c_str(), mResourceType, nullptr);
    return cGZPersistResourceKey{parsed.value, parsed.id, parsed.hash24, parsed.crc32};
}

// 0xb3a840 (vf4)
// ORIGINAL-BUG: Exists and ReadFile call the resource manager unchecked. Without a framework or the persist resource
// manager service it is null and the call crashes. Ours does the same.
bool cPackedResourceParserSource::Exists(const char *path)
{
    const cGZPersistResourceKey key = MakeKey(path);
    cIGZPersistResourceManager *manager = AcquireResourceManager();
    const bool found = manager->TestForKey(key) != 0;
    ReleaseHeldObject(manager);
    return found;
}

// 0xb3aa20 (vf5): the resource's bytes into *out, with a terminating zero after them.
bool cPackedResourceParserSource::ReadFile(const char *path, nGZCommandParser::FileData *out)
{
    cIGZPersistResourceManager *manager = AcquireResourceManager();
    const cGZPersistResourceKey key = MakeKey(path);
    cIGZPersistDBRecord *record = nullptr;
    bool read = false;
    if (manager->OpenRecord(key, &record, 0)) {
        out->resize(record->GetSize() + 1);
        // The answer is the low byte of the count read, as the original's: an empty resource, or one whose size is a
        // multiple of 256, reads as failure.
        read = static_cast<uint8_t>(record->ReadBytes(out->data(), static_cast<uint32_t>(out->size() - 1))) != 0;
        record->Close();
    }
    if (record) record->Release();
    ReleaseHeldObject(manager);
    return read;
}

// 0xb3ab80 (vf6): path taken relative to the directory of relativeTo (up to and with its last '/'). relativeTo is a
// packed path, so it always has one; the original reads through strrchr's answer unchecked (a crash without), ours
// takes none of relativeTo then.
void cPackedResourceParserSource::ResolvePath(const char *path, const char *relativeTo, cIGZString *out)
{
    const char *slash = std::strrchr(relativeTo, '/');
    const std::string directory(relativeTo, slash ? slash + 1 - relativeTo : 0);
    out->FromChar((directory + path).c_str());
}

bool cPackedResourceParserSource::CanonicalPath(const char *, cIGZString *) { return false; }

cPackedResourceParserSource *__fastcall cPackedResourceParserSourceAdapters::Construct(void *memory, void *,
                                                                                       uint32_t resourceType)
{
    return ::new (memory) cPackedResourceParserSource(resourceType);
}

void __fastcall cPackedResourceParserSourceAdapters::Destructor(cPackedResourceParserSource *self, void *)
{
    self->cPackedResourceParserSource::~cPackedResourceParserSource();
}

cPackedResourceParserSource *__fastcall cPackedResourceParserSourceAdapters::DeletingDestructor(
    cPackedResourceParserSource *self, void *, uint32_t flags)
{
    self->cPackedResourceParserSource::~cPackedResourceParserSource();
    if (flags & 1) ::operator delete(self, sizeof(cPackedResourceParserSource));
    return self;
}

bool __fastcall cPackedResourceParserSourceAdapters::AcceptsPath(cPackedResourceParserSource *self, void *,
                                                                 const char *path)
{
    [[msvc::forceinline_calls]] return self->cPackedResourceParserSource::AcceptsPath(path);
}

bool __fastcall cPackedResourceParserSourceAdapters::Exists(cPackedResourceParserSource *self, void *, const char *path)
{
    [[msvc::forceinline_calls]] return self->cPackedResourceParserSource::Exists(path);
}

bool __fastcall cPackedResourceParserSourceAdapters::ReadFile(cPackedResourceParserSource *self, void *,
                                                              const char *path, nGZCommandParser::FileData *out)
{
    [[msvc::forceinline_calls]] return self->cPackedResourceParserSource::ReadFile(path, out);
}

void __fastcall cPackedResourceParserSourceAdapters::ResolvePath(cPackedResourceParserSource *self, void *,
                                                                 const char *path, const char *relativeTo,
                                                                 cIGZString *out)
{
    [[msvc::forceinline_calls]] self->cPackedResourceParserSource::ResolvePath(path, relativeTo, out);
}

cGZPersistResourceKey *__fastcall cPackedResourceParserSourceAdapters::MakeKey(const cPackedResourceParserSource *self,
                                                                               void *, cGZPersistResourceKey *out,
                                                                               const char *path)
{
    *out = self->MakeKey(path);
    return out;
}

} // namespace nTSCommon

namespace nTSSG {

namespace {

constexpr uint32_t kPropertyServiceId = 0x0ac1887e;
constexpr uint32_t kPropertySetIid = 0x4bb0d269;
constexpr uint32_t kCheatSystemServiceId = 0x2a4915ea;
constexpr uint32_t kCheatSystemIid = 0x4a490e00;
constexpr uint32_t kNeighborhoodModeId = 0xabea28c7u;
constexpr uint32_t kSeasonsOptionBit = 0x80u;

struct HeldServiceRef {
    ScopedRef ref{nullptr};
    HeldServiceRef(uint32_t serviceId, uint32_t iid)
    {
        if (cIGZFrameWork *framework = RZFramework())
            framework->GetSystemService(serviceId, iid, &ref.mObject);
    }
    HeldServiceRef(const HeldServiceRef &) = delete;
    HeldServiceRef &operator=(const HeldServiceRef &) = delete;
    ~HeldServiceRef() { ref.ReleaseObject(); }
};

struct HeldWeatherRef {
    ifaces::cITSWeatherInfo *ptr = nullptr;
    HeldWeatherRef()
    {
        ptr = static_cast<ifaces::cITSWeatherInfo *>(TSGlobals()->GetWeatherInfo());
        if (ptr) ptr->AddRef();
    }
    HeldWeatherRef(const HeldWeatherRef &) = delete;
    HeldWeatherRef &operator=(const HeldWeatherRef &) = delete;
    ~HeldWeatherRef()
    {
        if (ptr) ptr->Release();
    }
};

struct HeldExprFunc {
    gzexpr::cIExpressionFunction *face = nullptr;
    explicit HeldExprFunc(gzexpr::cExpressionFunction *fn) : face(fn)
    {
        if (face) face->AddRef();
    }
    HeldExprFunc(const HeldExprFunc &) = delete;
    HeldExprFunc &operator=(const HeldExprFunc &) = delete;
    ~HeldExprFunc()
    {
        if (face) face->Release();
    }
};

struct HeldCommand {
    gzcmd::cICommand *cmd = nullptr;
    explicit HeldCommand(gzcmd::cICommand *c) : cmd(c)
    {
        if (cmd) cmd->AddRef();
    }
    HeldCommand(const HeldCommand &) = delete;
    HeldCommand &operator=(const HeldCommand &) = delete;
    ~HeldCommand()
    {
        if (cmd) cmd->Release();
    }
};

gzexpr::Value Scalar(float x) { return gzexpr::Value{{x, 0.0f, 0.0f, 0.0f}, 1}; }

void RegisterCheatDirect(nGZCommandParser::cICommand *cheat)
{
    const HeldServiceRef cheats(kCheatSystemServiceId, kCheatSystemIid);
    if (cheats.ref.mObject)
        static_cast<cITSCheatSystem *>(cheats.ref.mObject)->AddCommand(cheat);
}

} // namespace

// ---- Expression functions ----

gzexpr::Value cNeighborhoodTypeFunction::Evaluate(const char **, void *)
{
    int32_t kind = 0;
    auto *gsc = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    if (gsc->GetNeighborhoodInfo() != nullptr) {
        auto *gsc2 = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
        kind = static_cast<int32_t>(gsc2->GetNeighborhoodInfo()->GetKind());
    }
    return Scalar(static_cast<float>(kind));
}
// DEVIATION(prose): 0x2490f0 our wording
const char *cNeighborhoodTypeFunction::GetHelp() { return "Gives the kind of neighborhood that is loaded"; }
const char *cNeighborhoodTypeFunction::GetName() { return "tsNeighborhoodType"; }

gzexpr::Value cIsInNeighborhoodFunction::Evaluate(const char **, void *)
{
    auto *gsc = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    return Scalar(gsc->GetModeId() == kNeighborhoodModeId ? 1.0f : 0.0f);
}
// DEVIATION(prose): 0x2490e0 our wording
const char *cIsInNeighborhoodFunction::GetHelp() { return "Tells neighborhood view (1) from a lot (0)"; }
const char *cIsInNeighborhoodFunction::GetName() { return "tsIsInNeighborhood"; }

gzexpr::Value cHasSnowFunction::Evaluate(const char **, void *)
{
    const HeldWeatherRef weather;
    uint32_t intensity = 0;
    if (weather.ptr && weather.ptr->GetPrecipitationKind() == 1)
        intensity = weather.ptr->GetPrecipitationIntensity();
    return Scalar(static_cast<float>(intensity));
}
// DEVIATION(prose): 0x2490c0 our wording
const char *cHasSnowFunction::GetHelp() { return "Gives how hard it is snowing on this lot"; }
const char *cHasSnowFunction::GetName() { return "tsHasSnow"; }

gzexpr::Value cSeasonEnumFunction::Evaluate(const char **, void *)
{
    const HeldWeatherRef weather;
    uint32_t season = 1;
    if (!appinit::HasOptionBits(kSeasonsOptionBit) || !weather.ptr) {
        ifaces::cITSGameStateController *gsc = TSGlobals()->GetGameStateController();
        const uint32_t kind = gsc->GetNeighborhoodInfo()->GetKind();
        if (kind == 5) season = 0;
        else if (kind == 6) season = 2;
    } else {
        season = weather.ptr->GetSeason();
    }
    return Scalar(static_cast<float>(season));
}
// DEVIATION(prose): 0x249100 our wording
const char *cSeasonEnumFunction::GetHelp() { return "Gives the season as a number"; }
const char *cSeasonEnumFunction::GetName() { return "tsSeasonEnum"; }

gzexpr::Value cHasHailFunction::Evaluate(const char **, void *)
{
    const HeldWeatherRef weather;
    uint32_t intensity = 0;
    if (weather.ptr && weather.ptr->GetPrecipitationKind() == 3)
        intensity = weather.ptr->GetPrecipitationIntensity();
    return Scalar(static_cast<float>(intensity));
}
// DEVIATION(prose): 0x2490a0 our wording
const char *cHasHailFunction::GetHelp() { return "Gives how hard it is hailing on this lot"; }
const char *cHasHailFunction::GetName() { return "tsHasHail"; }

gzexpr::Value cHasRainFunction::Evaluate(const char **, void *)
{
    const HeldWeatherRef weather;
    uint32_t intensity = 0;
    if (weather.ptr && weather.ptr->GetWeatherField25() == 2)
        intensity = weather.ptr->GetWeatherField27();
    return Scalar(static_cast<float>(intensity));
}
// DEVIATION(prose): 0x2490b0 our wording
const char *cHasRainFunction::GetHelp() { return "Gives how hard it is raining on this lot"; }
const char *cHasRainFunction::GetName() { return "tsHasRain"; }

gzexpr::Value cFrozenPondFunction::Evaluate(const char **, void *)
{
    const HeldWeatherRef weather;
    uint32_t frozen = 0;
    if (weather.ptr) frozen = weather.ptr->GetPondFrozenState();
    return Scalar(frozen == 1 ? 1.0f : 0.0f);
}
// DEVIATION(prose): 0x249090 our wording
const char *cFrozenPondFunction::GetHelp() { return "Tells whether ponds are due to freeze"; }
const char *cFrozenPondFunction::GetName() { return "tsFrozenPond"; }

gzexpr::Value cIsCloudyFunction::Evaluate(const char **, void *)
{
    const HeldWeatherRef weather;
    uint32_t clarity = 0;
    if (weather.ptr && appinit::HasOptionBits(kSeasonsOptionBit))
        clarity = weather.ptr->GetSkyClarity();
    return Scalar(clarity == 1 ? 1.0f : 0.0f);
}
// DEVIATION(prose): 0x2490d0 our wording
const char *cIsCloudyFunction::GetHelp() { return "Tells whether the sky is overcast"; }
const char *cIsCloudyFunction::GetName() { return "tsIsCloudy"; }

// ---- Material parser commands ----

namespace {
// The user light kinds tsUserLight names (cApplyUserLightState's kinds): shapeColorLight 7, shadeLight 8,
// additiveLight 9, projectiveTextureLight 10, terrainShadeLight 11, weatherLight 12.
nGZCommandParser::EnumTable &UserLightKindNames() { return ts2_rva_10d9ff8; }
} // namespace

// 0x24a140: in a shader block, `tsEdithShapeColor` adds a part that colours the item from its material's rug object
// (cAttributeEdithShapeColor) to the block's pass.
void cEdithShapeColorCommand::Execute(nGZCommandParser::cIArguments *arguments)
{
    const auto *state = static_cast<nGZSceneGraph::cMaterialParser *>(mState);
    if (state->mBlock != 4) return;
    arguments->CheckSwitchesUsed();
    const cRZAutoRefCount<cAttributeEdithShapeColor> part(new cAttributeEdithShapeColor);
    auto *shader = reinterpret_cast<nGZSceneGraph::cShaderInit *>(state->mShader.Get());
    shader->AddPartB(state->mPassIndex, reinterpret_cast<nGZSceneGraph::cIShaderObject *>(part.Get()));
}
const char *cEdithShapeColorCommand::GetName() { return "tsEdithShapeColor"; }

// 0x3a5460: in a shader block, `tsUserLight <kind> <index>` adds a part that hands the item's index-th light of that
// kind to the device (cApplyUserLightState) to the block's pass.
void cUserLightCommand::Execute(nGZCommandParser::cIArguments *arguments)
{
    const auto *state = static_cast<nGZSceneGraph::cMaterialParser *>(mState);
    if (state->mBlock != 4) return;
    arguments->CheckSwitchesUsed();
    const char *const *values = arguments->PositionalExactly(2);
    const int32_t kind = UserLightKindNames().Lookup(values[0]);
    const uint32_t index = nGZSceneGraph::ParserFace(state).EvalUint(values[1]);
    const cRZAutoRefCount<cApplyUserLightState> part(new cApplyUserLightState(kind, index));
    auto *shader = reinterpret_cast<nGZSceneGraph::cShaderInit *>(state->mShader.Get());
    shader->AddPartB(state->mPassIndex, reinterpret_cast<nGZSceneGraph::cIShaderObject *>(part.Get()));
}
const char *cUserLightCommand::GetName() { return "tsUserLight"; }

// ---- Registration & utility functions ----

void __cdecl RegisterMaterialSettingsProperties(void *settings)
{
    const HeldServiceRef propSet(kPropertyServiceId, kPropertySetIid);
    nGZCommandParser::RegisterPropCommands(static_cast<nGZCommandParser::cIBaseParser *>(settings),
                                           static_cast<cIGZPropertySetString *>(propSet.ref.mObject));
}

void __cdecl RegisterCheatIfTestingEnabled(void *cheat)
{
    const HeldServiceRef propMgr(kPropertyServiceId, cIGZPropertyManagerString::kIid);
    auto *manager = static_cast<cIGZPropertyManagerString *>(propMgr.ref.mObject);
    bool hasKey = false;
    if (manager) {
        const GZServiceString key("testingCheatsEnabled");
        hasKey = manager->GetPropertySet()->HasProperty(&key);
    }
    if (hasKey) {
        gz::AnyBoolean enabled(0);
        {
            const GZServiceString key("testingCheatsEnabled");
            manager->GetPropertySet()->GetPropertyValue(&key, &enabled);
        }
        if (enabled.mValue != 0) RegisterCheatDirect(static_cast<nGZCommandParser::cICommand *>(cheat));
    }
}

void __cdecl RegisterUserLightCommand()
{
    const HeldCommand command(new cUserLightCommand());
    GetMaterialParserCached()->RegisterCommand(command.cmd);
}

// ORIGINAL-BUG: 0x3a65a0 unregisters "userLight", whereas cUserLightCommand::GetName() returns "tsUserLight".
void __cdecl UnregisterUserLightCommand() { GetMaterialParserCached()->UnregisterCommand("userLight"); }

void __cdecl RegisterEffectsExpressionFunctions()
{
    const HeldExprFunc fn(new cNeighborhoodTypeFunction());
    auto *effects = static_cast<cITSEffectsManager *>(GetCachedEffectsManager());
    auto *parser = static_cast<ifaces::cIBaseParser *>(effects->GetRendererBase());
    parser->RegisterMetaCommand(fn.face);
}

void __cdecl RegisterMaterialParserExtensions()
{
    const HeldExprFunc isInNhood(new cIsInNeighborhoodFunction());
    nGZSceneGraph::cIMaterialParser *const parser = GetMaterialParserCached();
    parser->RegisterMetaCommand(isInNhood.face);
    const HeldExprFunc hasSnow(new cHasSnowFunction());
    parser->RegisterMetaCommand(hasSnow.face);
    const HeldExprFunc seasonEnum(new cSeasonEnumFunction());
    parser->RegisterMetaCommand(seasonEnum.face);
    const HeldExprFunc hasHail(new cHasHailFunction());
    parser->RegisterMetaCommand(hasHail.face);
    const HeldExprFunc hasRain(new cHasRainFunction());
    parser->RegisterMetaCommand(hasRain.face);
    const HeldExprFunc frozenPond(new cFrozenPondFunction());
    parser->RegisterMetaCommand(frozenPond.face);
    const HeldExprFunc isCloudy(new cIsCloudyFunction());
    parser->RegisterMetaCommand(isCloudy.face);
    const HeldCommand edithColor(new cEdithShapeColorCommand());
    parser->RegisterCommand(edithColor.cmd);
}

void __cdecl DumpAnimTrackRecordsToString(cIGZString *target) { target->FromChar(""); }

} // namespace nTSSG
