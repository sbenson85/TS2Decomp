// nTSSG::cTSSGSystem: the shader options, the scene's lights and the inside-object option (lane 261124p). See
// src/sg/cTSSGSystem.h for the layout and what each does.
#include "sg/cTSSGSystem.h"
#include "sg/cTSSGSystemHelpers.h"
#include "sg/cTSSGSystemRefs.h"
#include "sg/cTSConfigMaterialSettings.h"
#include "sg/cUserLight.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/RenderStates.h"
#include "gz/cFileParser.h"
#include "gz/cGZAny.h"
#include "gz/cIBaseParser.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPropertySet.h"
#include "ifaces/cITSConfigurationChangeManager.h"
#include "ifaces/cTSSimulator.h"
#include "gz/PadSlots.h"
#include "misc/SmallVirtuals.h" // nRZSceneGraph::cBranchNodesIIDFilter
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZCmdLine.h"
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "sg/SGLightInterfaces.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SgSystemService.h"
#include "sg/cIAnimManager.h"
#include "sg/cIAnimTimer.h"
#include "sg/cIPerson.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightRefNode.h"
#include "sg/cMaterialParser.h"
#include "sg/cObjectModule.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cSceneManager.h"
#include "ts/cTSCatalog.h" // GZStringList
#include "world/cWorldDB.h"

#include <new>

namespace {

// ReadShaderOptions (byte-verified against unpacked image).
constexpr uint32_t kShaderOptionFiles = 0x0c9f79c6;     // the search-path option of the shader option files
constexpr uint32_t kPackedSourceType = 0xcd7fe87a;      // the packed-resource parser source's resource type
constexpr char kUseShadersName[] = "useShaders";        // 0xdae778
constexpr char kNoShadersSwitch[] = "noShaders";        // 0xdaeeb0, 9 characters
constexpr size_t kNoShadersLength = 9;
constexpr char kAppInDebugModeName[] = "appInDebugMode"; // 0xdaeebc
constexpr char kTrueText[] = "true";                    // 0xda2d44
constexpr char kFalseText[] = "false";                  // 0xda2d3c

// SetUpLights.
constexpr uint32_t kLightNodeClass = 0x253d2018, kLightNodeIid = 0x053d200a;
constexpr uint32_t kWireframeStyleClass = 0xac06a676, kWireframeStyleIid = 0x0c069ecb;
constexpr uint32_t kAmbientLightClass = 0xc9c81b9b, kAmbientLightIid = 0xea932e72;
constexpr float kWhite[3] = {1.0f, 1.0f, 1.0f};         // 0xff797c (single reference, only read in SetUpLights)
constexpr float kOne = 1.0f;                            // 0x3f800000

// SetInsideObjectOnlyOnSelectedSimLevel.
constexpr uint32_t kInsideNodeIid = 0x7d14eb66;

// nTSSG::cIPerson's slot 15 as 0x254490 calls it: it pushes its argument's whole word, where cIPerson declares a bool.
struct InsideObjectWordSlot : padslots::PadAfter<cIGZUnknown, 12> {
    virtual void SetInsideObjectOnlyOnSelectedSimLevel(uint32_t on) = 0; // 15
};

using nTSSG::VirtualBase;
void *VirtualBaseOrNull(void *ptr, int entry) { return ptr ? VirtualBase(ptr, 4, entry) : nullptr; }

// The framework (fetched first) gives `ref` the object of `clsid` as `iid`; the old object is released (through its
// counted face, the virtual base `releaseEntry`, or itself when negative) and cleared before the request.
void Acquire(void *&ref, uint32_t clsid, uint32_t iid, int releaseEntry = -1)
{
    cIGZCOM *framework = GZCOM();
    if (void *old = ref) {
        ref = nullptr;
        As<cIGZUnknown>(releaseEntry < 0 ? old : VirtualBase(old, 4, releaseEntry))->Release();
    }
    framework->GetClassObject(clsid, iid, &ref);
}

// A counted local the framework fills (released at the end of its scope).
struct LocalRef {
    void *p = nullptr;
    LocalRef(uint32_t clsid, uint32_t iid) { Acquire(p, clsid, iid); }
    ~LocalRef()
    {
        if (p) As<cIGZUnknown>(p)->Release();
    }
    LocalRef(const LocalRef &) = delete;
    LocalRef &operator=(const LocalRef &) = delete;
};

// Assigns `object` to `ref` (AddRef on the new one, Release on the old, nothing when they are the same).
void Assign(nTSSG::SGRef &ref, void *object)
{
    void *old = ref.mObject;
    if (object == old) return;
    if (object) As<cIGZUnknown>(object)->AddRef();
    ref.mObject = object;
    if (old) As<cIGZUnknown>(old)->Release();
}

// A node range (the scene's GetSceneNodes, a node's MakeIterator44): the cursor, begin and end iterators, each counted.
struct NodeRange {
    nGZSceneGraph::cISceneNodeIterator *mCursor = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mBegin = nullptr;
    nGZSceneGraph::cISceneNodeIterator *mEnd = nullptr;
    NodeRange() = default;
    NodeRange(const NodeRange &) = delete;
    NodeRange &operator=(const NodeRange &) = delete;
    ~NodeRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCursor) mCursor->Release();
    }
    bool AtEnd() { return mCursor->IsEqual(mEnd); }
    nGZSceneGraph::cISceneNode *Get() { return mCursor->Get(); }
    void Next() { mCursor->Next(); }
};
static_assert(sizeof(NodeRange) == sizeof(nGZSceneGraph::cSceneNodeRange));

// A light node's common set-up (light, mask -1, name, kind 2), then the scene manager's group (fetched after the
// set-up) takes it (AddChild, slot 45).
void AddLightNode(nGZSceneGraph::cILightRefNode *node, nGZSceneGraph::cILight *light, const char *name,
                  nTSSG::cISceneManager *sceneManager, bool overlay)
{
    node->SetLight(light);
    node->RemoveLayerBits(0xffffffffu);
    node->AddLayer(name);
    node->SetLightFlag(2u);
    nGZSceneGraph::cICompositionTreeNode *group =
        overlay ? static_cast<nGZSceneGraph::cICompositionTreeNode *>(sceneManager->GetViewer())
                : static_cast<nGZSceneGraph::cICompositionTreeNode *>(sceneManager->GetScene());
    group->AddChild(node);
}

// A new nTSSG::cUserLight (0x68 bytes) of `kind`, as its light face (null when the allocation fails). Its constructor is
// ours (src/sg/cUserLight.cpp), called by its hook name as the game's (thiscall, the most-derived flag last).
nGZSceneGraph::cILight *NewUserLight(uint32_t kind, const nGZGraphic4::cAlphaBlendState *blend)
{
    nTSSG::cUserLight *light = nullptr;
    if (void *memory = ::operator new(nTSSG::cUserLight::kSize))
        light = reinterpret_cast<nTSSG::cUserLight *(__thiscall *)(void *, uint32_t)>(
            const_cast<uint8_t *>(&cUserLight_Constructor))(memory, 1u);
    // ORIGINAL-BUG: the new light is used without a null check.
    light->SetKind(kind);
    if (blend) light->SetBlendState(blend);
    return static_cast<nGZSceneGraph::cILight *>(light);
}

} // namespace

namespace nTSSG {

void cTSSGSystem::ReadShaderOptions()
{
    auto *scene = As<nGZSceneGraph::cISceneGraphSystem>(mScene.mObject);
    nGZSceneGraph::cIMaterialParser *settings = scene->GetMaterialParser();
    nGZCommandParser::cIFileParser *parser = scene->GetFileParser();
    // An object the framework hands out and nothing uses (held to the end).
    struct HeldRef {
        ScopedRef ref{nullptr};
        ~HeldRef() { ref.ReleaseObject(); }
    } unused;
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(0x056b906eu, 0x656b8efcu, &unused.ref.mObject);
    RegisterMaterialSettingsProperties(VirtualBaseOrNull(settings, 2));

    GZStringList files;
    appinit::GetAppOptionList(kShaderOptionFiles, &files, 1, 0, 0xffffffff);
    // The first file that exists is parsed; with none, the first one a packed-resource source has.
    bool found = false;
    for (const GZString &file : files) {
        cRZString path(file.c_str());
        if (cRZFile::PathExists(*path.AsInterface())) {
            parser->AddFile(path.ToChar(), 5u);
            found = true;
            break;
        }
    }
    if (!found) {
        for (const GZString &file : files) {
            cRZString path(file.c_str());
            nTSCommon::cPackedResourceParserSource *source = nullptr;
            if (void *memory = ::operator new(sizeof(nTSCommon::cPackedResourceParserSource)))
                source = ::new (memory) nTSCommon::cPackedResourceParserSource(kPackedSourceType);
            if (source) source->AddRef();
            // The packed name: "packed:/" and the file's name part.
            cRZString packed;
            {
                cRZFileName parts(path);
                cRZString *name = parts.GetNameSplit();
                packed.mString = "packed:/";
                packed.mString += name->mString;
            }
            // ORIGINAL-BUG: the source is used without a null check.
            const bool has = source->Exists(packed.ToChar());
            if (has) {
                path.mString = packed.mString;
                // ORIGINAL-BUG: the settings are used without a null check.
                As<nGZCommandParser::cIBaseParser>(VirtualBase(settings, 4, 2))->SetSource(source);
                parser->AddFile(path.ToChar(), 5u);
            }
            if (source) source->Release();
            if (has) break;
        }
    }

    cIGZCmdLine *commandLine = RZFramework()->CommandLine();
    ScopedRef properties{nullptr};
    if (cIGZFrameWork *framework = RZFramework())
        framework->GetSystemService(0x0ac1887eu, 0x4bb0d269u, &properties.mObject);
    bool noShaders;
    {
        cRZString name;
        name.mString.assign(kNoShadersSwitch, kNoShadersLength);
        noShaders = commandLine->IsSwitchPresent(*name.AsInterface());
    }
    if (noShaders) {
        GZServiceString name(kUseShadersName);
        gz::AnyBoolean value(0);
        // ORIGINAL-BUG: the property set is used without a null check.
        As<cIGZPropertySetString>(properties.mObject)->SetProperty(&name, &value);
    }

    // Ours (src/sg/cTSConfigMaterialSettings.cpp): its constructor called by its hook name, as the game's.
    cTSConfigMaterialSettings *materialSettings = nullptr;
    if (void *memory = ::operator new(cTSConfigMaterialSettings::kSize))
        materialSettings = cTSConfigMaterialSettingsConstructor()(memory);
    Assign(mMaterialSettings, materialSettings);
    // A failed allocation is not checked: Init runs on the reference whatever it holds.
    static_cast<cTSConfigMaterialSettings *>(mMaterialSettings.mObject)->Init();

    if (scene->GetFileParser()->IsDirty()) {
        const bool debug = TSGlobals()->TestingCheatsEnabled() != 0;
        nGZSceneGraph::cIMaterialParser *sceneSettings = scene->GetMaterialParser();
        sceneSettings->SetPair(nullptr, kAppInDebugModeName, debug ? kTrueText : kFalseText);
        scene->GetFileParser()->RunFiles();
    }
    properties.ReleaseObject();
}

void cTSSGSystem::SetUpLights()
{
    auto *world = As<nTSWorld::cIWorldDB>(GetWorldDB());
    const int32_t minLevel = world->GetMinLevel();
    const int32_t maxLevel = world->GetMaxLevel();
    auto *sceneManager = As<cISceneManager>(mSceneManager.mObject);
    sceneManager->CreateScene(minLevel, maxLevel);
    {
        cITSGlobals *app = TSGlobals();
        auto *configMgr = As<ifaces::cITSConfigurationChangeManager>(app->GetConfigurationChangeManager());
        configMgr->SetViewer(sceneManager->GetViewer());
    }

    // The scene's two light helpers: mAnimManager goes to the main group, mAnimTimer links to it and to the animation system.
    Acquire(mAnimManager.mObject, 0x5afeef66, 0x3afeef61, 1);
    sceneManager->GetScene()->AddExtension(
        As<nGZSceneGraph::cIExtension>(VirtualBaseOrNull(mAnimManager.mObject, 1)));
    Acquire(mAnimTimer.mObject, 0xea675064, 0xea67505d, 1);
    // ORIGINAL-BUG: mAnimTimer and mAnimManager are used without a null check.
    As<nGZSceneDBAnim::cIAnimTimer>(VirtualBase(mAnimTimer.mObject, 4, 2))
        ->AddCallback(reinterpret_cast<void *>(&cTSSGSystem::LightLinkCallback));
    auto *timerFace = As<nGZSceneDBAnim::cIAnimTimer>(VirtualBaseOrNull(mAnimTimer.mObject, 2));
    auto *animMgr = As<nGZSceneDBAnim::cIAnimManager>(mAnimManager.mObject);
    animMgr->SetTimer(timerFace);
    mAnimSystem->AddManager(animMgr);
    mAnimSystem->AddTimer(timerFace);

    {
        LocalRef node(kLightNodeClass, kLightNodeIid);
        LocalRef style(kWireframeStyleClass, kWireframeStyleIid);
        auto *lightNode = As<nGZSceneGraph::cILightRefNode>(node.p);
        auto *drawStyle = As<nGZSceneGraph::cIDrawStateLight>(style.p);
        lightNode->SetLight(drawStyle);
        drawStyle->SetSecondFlag(0u);
        lightNode->RemoveLayerBits(0xffffffffu);
        lightNode->AddLayer("WireframeStyle"); // 0xdae440
        lightNode->SetLightFlag(2u);
        sceneManager->GetScene()->AddChild(lightNode);
    }
    {
        LocalRef node(kLightNodeClass, kLightNodeIid);
        nGZGraphic4::cAlphaBlendState blend;
        blend.mId = 0x11;
        blend.mSize = 0xc;
        blend.mEnabled = 1;
        blend.mSource = 4;
        blend.mDest = 1;
        blend.mOperation = 0;
        // The user light is never released here (the node or the group keeps it).
        nGZSceneGraph::cILight *light = NewUserLight(9, &blend);
        AddLightNode(As<nGZSceneGraph::cILightRefNode>(node.p), light, "Additive", sceneManager, false); // 0xdae450
    }
    {
        LocalRef node(kLightNodeClass, kLightNodeIid);
        nGZSceneGraph::cILight *light = NewUserLight(7, nullptr);
        AddLightNode(As<nGZSceneGraph::cILightRefNode>(node.p), light, "ShapeColor", sceneManager, true); // 0xda7ae8
    }
    {
        LocalRef node(kLightNodeClass, kLightNodeIid);
        nGZSceneGraph::cILight *light = NewUserLight(0xc, nullptr);
        AddLightNode(As<nGZSceneGraph::cILightRefNode>(node.p), light, "WeatherLight", sceneManager, true); // 0xdae45c
    }
    {
        LocalRef node(kLightNodeClass, kLightNodeIid);
        LocalRef lightRef(kAmbientLightClass, kAmbientLightIid);
        auto *light = As<nGZSceneGraph::cIStandardLight>(lightRef.p);
        light->SetColor(kWhite);
        light->SetIntensity(kOne);
        AddLightNode(As<nGZSceneGraph::cILightRefNode>(node.p), light, "WhiteAmbient", sceneManager, false); // 0xdae46c
    }
    // The hover and fence highlight lights: colours 2 and 3 (their last three components).
    for (uint32_t index : {2u, 3u}) {
        LocalRef node(kLightNodeClass, kLightNodeIid);
        LocalRef lightRef(kAmbientLightClass, kAmbientLightIid);
        auto *light = As<nGZSceneGraph::cIStandardLight>(lightRef.p);
        const Color4 color = GetColor(index);
        const float rgb[3] = {color.v[1], color.v[2], color.v[3]};
        light->SetColor(rgb);
        light->SetIntensity(kOne);
        AddLightNode(As<nGZSceneGraph::cILightRefNode>(node.p), light,
                     index == 2 ? "Hover" : "FenceHighlight", // 0xdae47c, 0xdae484
                     sceneManager, false);
        if (index == 2) Assign(mPulseLight, lightRef.p);
    }
    mLightsSetUp = 1;
}

void __cdecl cTSSGSystem::LightLinkCallback(int32_t delta)
{
    if (GetCachedSimulator()) As<ifaces::cTSSimulator>(GetCachedSimulator())->AdvanceCounters(delta);
    // The system comes from its own cache cell, asked for again after the first call (no null check that time).
    auto *system = CachedService<cITSSGSystem, ts2_rva_10cc458, 0x9a353ce8, 0xfa353cdb>();
    if (!system) return;
    system->AdvanceCounters(delta);
    system = CachedService<cITSSGSystem, ts2_rva_10cc458, 0x9a353ce8, 0xfa353cdb>();
    if (system->GetUnidentifiedC0()) {
        auto *state = static_cast<cITSSGSystem *>(GetCachedStateService());
        As<cIObjectModule>(state->GetUnidentifiedC0())->SetNodesParameter(delta);
    }
}

void __stdcall cTSSGSystem::SetInsideObjectOnlyOnSelectedSimLevel(uint32_t on)
{
    auto *scene = As<nGZSceneGraph::cISceneGraphSystem>(GetCachedSceneGraphSystem());
    if (!scene) return;
    NodeRange nodes;
    const nGZSceneGraph::cSceneNodeRange range = scene->GetSceneNodes();
    nodes.mCursor = range.mCurrent;
    nodes.mBegin = range.mBegin;
    nodes.mEnd = range.mEnd;
    while (!nodes.AtEnd()) {
        nRZSceneGraph::cBranchNodesIIDFilter filter(kInsideNodeIid);
        {
            NodeRange children;
            nodes.Get()->MakeIterator44(&children, 0u, &filter);
            while (!children.AtEnd()) {
                void *person = nullptr;
                nGZSceneGraph::cICompositionTreeNode *child = children.Get();
                // ORIGINAL-BUG: the face is used without a null check when the child answers yes.
                if (child->QueryInterface(cIPerson::kIid, &person))
                    As<InsideObjectWordSlot>(person)->SetInsideObjectOnlyOnSelectedSimLevel(on);
                if (person) As<cIGZUnknown>(VirtualBase(person, 4, 1))->Release();
                children.Next();
            }
        }
        nodes.Next();
    }
}

} // namespace nTSSG
