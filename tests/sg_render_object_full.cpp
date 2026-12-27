// Milestone O(a) (docs/subsystems/scenegraph/milestones-n-o.md): one object's whole render path, the original code against
// ours, compared by the Direct3D 9 call stream.
#include "code_patch.h"
#include "difftest.h"
#include "gmdc_package_fx.h"
#include "sgfx.h"
#include "test_helpers.h"
#include "ts_services_fixture.h"

#include "gz/CommandParser.h"
#include "gz/cFileParser.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZSystemService.h"
#include "rz/COMDirectors.h"
#include "rz/cRZCriticalSection.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "compgeom/TriangleSet.h"
#include "d3d9_world_fx.h"
#include "reach_census.h"
#include "gz/cCanvasW32.h"
#include "gz/cDeviceDX.h"
#include "gz/cDisplayMonitorW32.h"
#include "gz/cConnectionManager.h"
#include "gz/cEventSystemService.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZDrawFontRenderer.h"
#include "gz/cGZDrawSystem.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGraphicSystemDX.h"
#include "gz/cIGZFontSys.h"
#include "gz/cPixelFormatIterator.h"
#include "gz/PixelFormatStore.h"
#include "app/StaticInitAllocators.h"
#include "app/StaticInitConstructed.h"
#include "std/StdInstances.h"
#include "gz/cSurfaceDX.h"
#include "gz/cTextureDX.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cVertexFormat.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGShaderAttributes.h"
#include "sg/cApplyFFLightStates.h"
#include "sg/cApplyShaderProgramConstants.h"
#include "sg/cMaterialManager.h"
#include "sg/cRenderGroupManager.h"
#include "sg/cTextureManager.h"
#include "sg/cApplyRenderTarget.h"
#include "sg/cAttributeFFTextureMatrix.h"
#include "sg/cCompositionTreeNode.h"
#include "sg/cDataListExtension.h"
#include "sg/cDataListItem.h"
#include "sg/cDisplayList.h"
#include "sg/cFrameCache.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryNode.h"
#include "sg/cImageData.h"
#include "sg/cLODLevels.h"
#include "sg/cLevelInfo.h"
#include "sg/cLightRefNode.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cProceduralTexture.h"
#include "sg/cMaterialManager.h"
#include "sg/cRenderGroupManager.h"
#include "sg/cStringPool.h"
#include "sg/cTextureManager.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cResourceNode.h"
#include "sg/cSceneGraphFactory.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cSceneNode.h"
#include "sg/cShader.h"
#include "sg/cShaderDynamicRectPreRenderStrategy.h"
#include "sg/cShaderInit.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cStandardLight.h"
#include "sg/cTextureImage.h"
#include "sg/cTransformNode.h"
#include "sg/cValidateRenderShaderContext.h"
#include "sg/cViewerRefNode.h"

#include <windows.h>

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {

using drawfx::P;
using Factory = void *(__cdecl *)();
using CreateFn = bool(__cdecl *)(uint32_t, void **);

difftest::Context *gCtx = nullptr;
bool gOriginal = false;
std::string gSims3D; // ...\Base\TSData\Res\Sims3D

// ---- the class tables ----
// The original side: the game's directors' tables (comdir::kSteps), the factory called at its RVA.
struct GameClass {
    uint32_t rva;
    bool direct;
};
std::map<uint32_t, GameClass> gGameClasses;
// The classes our side still took from the game (no replacement yet), with their creators: reported, not compared
// (both sides make them the same way).
std::map<uint32_t, uint32_t> gStillGame;
void MakeGameClasses()
{
    if (!gGameClasses.empty()) return;
    for (const comdir::DirectorSpec &d : comdir::kDirectorSpecs)
        for (uint16_t i = 0; i < d.stepCount; ++i) {
            const comdir::Step &s = comdir::kSteps[d.firstStep + i];
            if (s.op == comdir::kAddCls || s.op == comdir::kAddClsIfSimProbe || s.op == comdir::kAddClsDirect)
                gGameClasses.emplace(s.a, GameClass{s.b, s.op == comdir::kAddClsDirect});
        }
}

// ---- the framework and the COM registry (stand-ins, both sides) ----
struct StandIn {
    void **vtable;
};
StandIn gFramework, gCOM, gDirector;
void *gFrameworkTable[40], *gCOMTable[12], *gDirectorTable[16];
std::map<uint32_t, cIGZSystemService *> gServices;

template <char Table, int Slot> void __fastcall Unexpected(void *, void *)
{
    std::printf("  render object full: an unexpected %s call, slot %d\n", Table == 'F' ? "framework" : "COM", Slot);
    std::fflush(stdout);
    std::abort();
}
template <char Table, size_t... Slot> void FillUnexpected(void **table, std::index_sequence<Slot...>)
{
    ((table[Slot] = reinterpret_cast<void *>(&Unexpected<Table, int(Slot)>)), ...);
}

// The framework's window face (cIGZFrameWorkW32, 0x23ea70a1): the canvas's Init hands it the main window, as the game's
// framework keeps it (standalone/render_object.cpp's).
class WindowFace final : public cIGZFrameWorkW32 {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (iid != kIID) return false;
        *ppv = this;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    cIGZFrameWork *AsIGZFrameWork() override { return nullptr; }
    void *GetWindowsInstance() override { return ::GetModuleHandleA(nullptr); }
    void *GetMainHWND() override { return mHwnd; }
    void SetMainHWND(void *hwnd) override { mHwnd = hwnd; }

    static constexpr uint32_t kIID = 0x23ea70a1;
    void *mHwnd = nullptr;
};
WindowFace gWindowFace;

// The font system service (0x20673960): the graphic system's Init hands it the font renderer and its Shutdown takes it
// back. A render draws no text (standalone/render_object.cpp's).
class FontSysStandIn final : public cIGZFontSys, public cIGZSystemService {
public:
    bool QueryInterface(uint32_t iid, void **ppv) override
    {
        if (iid == cIGZFontSys::kIid || iid == 1) *ppv = static_cast<cIGZFontSys *>(this);
        else if (iid == cIGZSystemService::kIID) *ppv = static_cast<cIGZSystemService *>(this);
        else return false;
        return true;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    bool Init() override { return true; }
    bool Shutdown() override { return true; }
    void SetFontRenderer(cIGZFontRenderer *renderer) override
    {
        drawfx::Note("font renderer", renderer != nullptr);
        mRenderer = renderer;
    }

    uint32_t GetServiceID() override { return cIGZFontSys::kServiceId; }
    void SetServiceID(uint32_t) override {}
    int32_t GetServicePriority() override { return 0; }
    bool IsServiceRunning() override { return mRunning; }
    void SetServiceRunning(bool running) override { mRunning = running; }
    bool OnTick(uint32_t) override { return true; }
    bool OnIdle(uint32_t) override { return true; }
    int32_t GetServiceTickPriority() override { return 0; }

    bool SetEncoding(uint32_t) override { return Unasked("SetEncoding"); }
    void SetQuality(uint32_t) override { Unasked("SetQuality"); }
    void SetSizeRange(uint32_t, uint32_t, const cIGZString *) override { Unasked("SetSizeRange"); }
    cIGZFont *GetFontByGroup(uint32_t, uint32_t, uint32_t, uint32_t, bool) override { return Unasked("GetFontByGroup"); }
    cIGZFont *LoadFont(const cIGZString *, uint32_t, uint32_t, bool) override { return Unasked("LoadFont"); }
    cIGZFont *FindFont(const cIGZString *, uint32_t, uint32_t, uint32_t, bool) override { return Unasked("FindFont"); }
    uint32_t ReleaseFont(cIGZFont *) override { return Unasked("ReleaseFont"); }
    bool AddFont(cIGZFont *) override { return Unasked("AddFont"); }
    bool AddFontFile(const cIGZString *) override { return Unasked("AddFontFile"); }
    uint32_t AddFontDirectory(const cIGZString *) override { return Unasked("AddFontDirectory"); }
    bool UnidentifiedSlot16(uint32_t) override { return Unasked("UnidentifiedSlot16"); }
    bool RemoveFamily(const cIGZString *) override { return Unasked("RemoveFamily"); }
    uint32_t ListFamilies(cGZFontFamilyInfo *, uint32_t) override { return Unasked("ListFamilies"); }
    uint32_t ListFonts(cIGZFont **, uint32_t) override { return Unasked("ListFonts"); }
    bool AddAlias(const cIGZString *, const cIGZString *) override { return Unasked("AddAlias"); }
    uint32_t GetAliases(const cIGZString *, cIGZString **, uint32_t) override { return Unasked("GetAliases"); }
    bool HasFamily(const cIGZString *, uint32_t, uint32_t) override { return Unasked("HasFamily"); }
    bool ResolveAlias(const cIGZString *, cIGZString *) override { return Unasked("ResolveAlias"); }

private:
    struct Aborts {
        template <class T> operator T() const { return T{}; }
    };
    [[noreturn]] static Aborts Unasked(const char *what)
    {
        std::printf("  render object full: an unexpected font system call, %s\n", what);
        std::fflush(stdout);
        std::abort();
    }

    cIGZFontRenderer *mRenderer = nullptr;
    bool mRunning = false;
};
FontSysStandIn gFontSys;

bool __fastcall FrameworkQueryInterface(StandIn *, void *, uint32_t iid, void **ppv)
{
    drawfx::Note("framework QueryInterface", iid);
    if (!ppv) return false;
    *ppv = nullptr;
    return gWindowFace.QueryInterface(iid, ppv);
}
uint32_t __fastcall StaticCount(StandIn *, void *) { return 1; }
bool __fastcall FrameworkAddSystemService(StandIn *, void *, cIGZSystemService *service)
{
    if (!service) return false;
    const uint32_t id = service->GetServiceID();
    drawfx::Note("add service", id);
    if (gServices.count(id)) return false;
    service->AddRef();
    gServices[id] = service;
    return true;
}
bool __fastcall FrameworkRemoveSystemService(StandIn *, void *, cIGZSystemService *service)
{
    for (auto it = gServices.begin(); it != gServices.end(); ++it)
        if (it->second == service) {
            gServices.erase(it);
            service->Release();
            return true;
        }
    return false;
}
bool __fastcall FrameworkGetSystemService(StandIn *, void *, uint32_t serviceId, uint32_t iid, void **ppv)
{
    drawfx::Note("get service", {serviceId, iid});
    if (!ppv) return false;
    const auto found = gServices.find(serviceId);
    if (found == gServices.end()) return false;
    return found->second->QueryInterface(iid, ppv);
}
bool __fastcall FrameworkAddToTick(StandIn *, void *, cIGZSystemService *) { return true; }
bool __fastcall FrameworkRemoveFromTick(StandIn *, void *, cIGZSystemService *) { return true; }
uint8_t __fastcall FrameworkIsTickEnabled(StandIn *, void *) { return 0; }
void __fastcall FrameworkToggleTick(StandIn *, void *, uint32_t) {}
void *__fastcall FrameworkGetCOMObject(StandIn *, void *) { return &gCOM; }
void *__fastcall FrameworkNoStream(StandIn *, void *) { return nullptr; }

// The side's class: ours from our table, the original's from the game's (its factory at its RVA).
std::map<uint32_t, Factory> gOurClasses, gSharedClasses;
bool __fastcall COMGetClassObject(StandIn *, void *, uint32_t classId, uint32_t iid, void **ppv)
{
    drawfx::Note("class object", {classId, iid});
    *ppv = nullptr;
    const auto shared = gSharedClasses.find(classId);
    if (shared != gSharedClasses.end() || !gOriginal) {
        const auto ours = shared != gSharedClasses.end() ? shared : gOurClasses.find(classId);
        if (ours != gOurClasses.end()) {
            auto *object = static_cast<cIGZUnknown *>(ours->second());
            if (object->QueryInterface(iid, ppv)) return true;
            object->AddRef();
            object->Release();
            return false;
        }
    }
    const auto game = gGameClasses.find(classId);
    if (game == gGameClasses.end()) {
        drawfx::Note("no class", classId);
        return false;
    }
    if (!gOriginal) gStillGame.emplace(classId, game->second.rva);
    if (game->second.direct) return gCtx->Original<CreateFn>(game->second.rva)(iid, ppv);
    auto *object = static_cast<cIGZUnknown *>(gCtx->Original<Factory>(game->second.rva)());
    if (object->QueryInterface(iid, ppv)) return true;
    object->AddRef();
    object->Release();
    return false;
}
void *__fastcall DirectorCOM(StandIn *, void *) { return &gCOM; }
void *__cdecl StandGZCOM() { return &gCOM; }

void StandUpFramework()
{
    FillUnexpected<'F'>(gFrameworkTable, std::make_index_sequence<40>());
    FillUnexpected<'C'>(gCOMTable, std::make_index_sequence<12>());
    FillUnexpected<'D'>(gDirectorTable, std::make_index_sequence<16>());
    gFrameworkTable[0] = reinterpret_cast<void *>(&FrameworkQueryInterface);
    gFrameworkTable[1] = gFrameworkTable[2] = reinterpret_cast<void *>(&StaticCount);
    gFrameworkTable[3] = reinterpret_cast<void *>(&FrameworkAddSystemService);
    gFrameworkTable[4] = reinterpret_cast<void *>(&FrameworkRemoveSystemService);
    gFrameworkTable[5] = reinterpret_cast<void *>(&FrameworkGetSystemService);
    gFrameworkTable[9] = reinterpret_cast<void *>(&FrameworkAddToTick);
    gFrameworkTable[10] = reinterpret_cast<void *>(&FrameworkRemoveFromTick);
    gFrameworkTable[17] = reinterpret_cast<void *>(&FrameworkIsTickEnabled);
    gFrameworkTable[18] = reinterpret_cast<void *>(&FrameworkToggleTick);
    gFrameworkTable[23] = reinterpret_cast<void *>(&FrameworkGetCOMObject);
    gFrameworkTable[31] = gFrameworkTable[32] = reinterpret_cast<void *>(&FrameworkNoStream);
    gCOMTable[1] = gCOMTable[2] = reinterpret_cast<void *>(&StaticCount);
    gCOMTable[3] = reinterpret_cast<void *>(&COMGetClassObject);
    gDirectorTable[1] = gDirectorTable[2] = reinterpret_cast<void *>(&StaticCount);
    gDirectorTable[12] = reinterpret_cast<void *>(&DirectorCOM);
    gFramework.vtable = gFrameworkTable;
    gCOM.vtable = gCOMTable;
    gDirector.vtable = gDirectorTable;
}

template <typename Fn, int Slot, typename... Args> auto Call(void *object, Args... args)
{
    return reinterpret_cast<Fn>((*static_cast<void ***>(object))[Slot])(object, args...);
}

cIGZSystemService *AddService(void *object, const char *name)
{
    cIGZSystemService *service = nullptr;
    if (!object ||
        !Call<bool(__thiscall *)(void *, uint32_t, void **), 0>(object, cIGZSystemService::kIID, reinterpret_cast<void **>(&service))) {
        drawfx::Note("no service face", 0);
        return nullptr;
    }
    sgfx::MarkStep(*gCtx, name);
    const bool added = FrameworkAddSystemService(&gFramework, nullptr, service);
    const bool init = added && service->Init();
    drawfx::Note("service started", {uint32_t(added), uint32_t(init)});
    service->SetServiceRunning(true);
    return service;
}

// ---- the packages ----
cGZPersistDBSegment *OpenPackage(const std::string &path)
{
    auto *file = new cGZDBSegmentPackedFile;
    file->AddRef();
    cGZPersistDBSegment *segment = file;
    cRZString name(path);
    const bool i1 = segment->Init(), i2 = i1 && segment->SetPath(name), i3 = i2 && segment->Open(true, false);
    if (!i3) {
        drawfx::Note("cannot open a package", 0);
        return nullptr;
    }
    return segment;
}

// The material scripts (standalone/render_object.cpp's PackedShaderSource: "packed:/<name>" is the MATSHAD resource).
class PackedShaderSource final : public nGZCommandParser::cIParserSource {
public:
    static constexpr uint32_t kShaderType = 0xcd7fe87a;
    explicit PackedShaderSource(cGZPersistDBSegment *package) : mPackage(package) {}
    bool QueryInterface(uint32_t riid, void **out) override
    {
        if (riid != 1 || !out) return false;
        *out = this;
        AddRef();
        return true;
    }
    uint32_t AddRef() override { return ++mCount; }
    uint32_t Release() override { return --mCount; }
    bool AcceptsPath(const char *) override { return true; }
    bool Exists(const char *path) override { return Size(KeyOf(path)) != 0; }
    bool ReadFile(const char *path, nGZCommandParser::FileData *out) override
    {
        const cGZPersistResourceKey key = KeyOf(path);
        uint32_t size = Size(key);
        drawfx::Note("script", {key.instance, key.resource, size});
        if (!size) return false;
        out->resize(size + 1);
        if (!mPackage->ReadRecord(key, out->data(), &size)) return false;
        out->resize(size + 1);
        (*out)[size] = 0;
        return true;
    }
    void ResolvePath(const char *path, const char *relativeTo, cIGZString *out) override
    {
        if (HasScheme(path)) {
            out->FromChar(path);
            return;
        }
        std::string full = relativeTo && HasScheme(relativeTo) ? relativeTo : kScheme;
        full.resize(full.rfind('/') + 1);
        full += path;
        out->FromChar(full.c_str());
    }
    bool CanonicalPath(const char *path, cIGZString *out) override
    {
        out->FromChar(path);
        return true;
    }

private:
    static constexpr char kScheme[] = "packed:/";
    static bool HasScheme(const char *path) { return std::strncmp(path, kScheme, sizeof(kScheme) - 1) == 0; }
    static cGZPersistResourceKey KeyOf(const char *path)
    {
        if (HasScheme(path)) path += sizeof(kScheme) - 1;
        std::string name(path);
        const size_t dot = name.rfind('.');
        if (dot != std::string::npos) name.resize(dot);
        StringKeyParser::Result parsed{};
        StringKeyParser::ParseKey(&parsed, name.c_str(), kShaderType, nullptr);
        return {parsed.value, parsed.id, parsed.hash24, parsed.crc32};
    }
    uint32_t Size(const cGZPersistResourceKey &key)
    {
        const uint32_t size = mPackage->GetRecordSize(key);
        return size == 0xffffffffu ? 0 : size;
    }
    cGZPersistDBSegment *mPackage;
    uint32_t mCount = 0;
};

// ---- the classes ----
// The binary reader's class (the game's factory 0x9b3030 makes one the same way): a new reader, uncounted.
void *__cdecl NewBinaryReader()
{
    return new (std::nothrow) cGZPersistBinaryReader;
}

struct ClassEntry {
    uint32_t classId;
    Factory factory;
};
template <class Fn> Factory F(Fn fn) { return reinterpret_cast<Factory>(fn); }

// Both sides: the framework layer under the scene graph (the DX graphic system's resources, the draw contexts, the
// file parser, the triangle sets, the binary reader). Verified on their own (the gz_* tests); here they are the
// common ground both sides' scene graphs stand on, as the DX layer is.
const ClassEntry kShared[] = {
    {nGZCommandParser::cFileParser::kClassId, F(&nGZCommandParser::cFileParser::Create)},
    {cGZBuffer::kClassId, F(&cGZBuffer::Create)},
    {0x0ae6320e, F(&cGZDrawContext::Create)},
    {0xab300b20, F(&cGZDrawContextAsBuffer::Create)},
    {0x8b3255f9, F(&cGZDrawFontRenderer::Create)},
    {nGZSceneGraph::cSceneGraphFactory::kReaderClass, &NewBinaryReader},
    {0xfcfe5320, F(&nGZCompGeom::cTriangleSetShape::Create)},
    {0x3b75b71b, F(&nGZGraphic4::cImageSurfaceDX::New)},
    {0x7b75b73a, F(&nGZGraphic4::cDepthStencilSurfaceDX::New)},
    {0x5b75b757, F(&nGZGraphic4::cRenderTargetDX::New)},
    {0x4dee64d7, F(&nGZGraphic4::cLockableRenderTargetDX::New)},
    {0xbb782354, F(&nGZGraphic4::cPixelFormatIterator::CreateEmpty)},
    {0xbb892198, F(&nGZGraphic4::cTextureDX::New)},
    {0xe944343d, F(&nGZGraphic4::cCubeTextureDX::New)},
    {0x3bffec52, F(&nGZGraphic4::cStaticVertexComponentArrayDX::New)},
    {0xbbfffce5, F(&nGZGraphic4::cDynamicVertexComponentArrayDX::New)},
    {0x9bfff0ea, F(&nGZGraphic4::cStaticVertexIndexArrayDX::New)},
    {0x9c043807, F(&nGZGraphic4::cDynamicVertexIndexArrayDX::New)},
    {nGZGraphic4::cDisplayMonitorW32::kClass, F(&nGZGraphic4::cDisplayMonitorW32::Create)},
};
// Our side only: the scene-graph classes (the original side has the game's, by the directors' tables).
const ClassEntry kOurs[] = {
    {nGZSceneGraph::cSceneNode::kClassId, F(&nGZSceneGraph::cSceneNode::Create)},
    {0x65246462, F(&nGZSceneGraph::cTransformNode::Create)},
    {nGZSceneGraph::cResourceNode::kClassId, F(&nGZSceneGraph::cResourceNode::Create)},
    {0x7ba3838c, F(&nGZSceneGraph::cGeometryNode::Create)},
    {0xac4f8687, F(&nGZSceneGraph::cGeometryDataContainer::Create)},
    {nGZSceneGraph::cCompositionTreeNode::kClassId, F(&nGZSceneGraph::cCompositionTreeNode::Create)},
    {nGZSceneGraph::cDataListExtension::kClassId, F(&nGZSceneGraph::cDataListExtension::Create)},
    {nGZSceneGraph::cDataListItem::kClassId, F(&nGZSceneGraph::cDataListItem::Create)},
    {nGZSceneGraph::cLODLevelsStore::kClassId, F(&nGZSceneGraph::cLODLevelsStore::Create)},
    {0x8c6828aa, &nGZSceneGraph::cLODLevelsTable::Create},
    {0x65074b5e, F(&nGZSceneGraph::cSceneGraphSystem::Create)},
    {0xe5259c1b, F(&nGZSceneGraph::cSceneGraphFactory::Create)},
    {0x49596978, F(&nGZSceneGraph::cMaterialDefinition::Create)},
    {0xebfb3834, F(&nGZSceneGraph::cShader::Create)},
    {0x7c17ff25, F(&nGZSceneGraph::cShaderInit::Create)},
    {0xfc6eb1f7, F(&nGZSceneGraph::cShape::Create)},
    {0xdca76dbb, F(&nGZSceneGraph::cViewerRefNode::Create)},
    {0x65245517, F(&nGZSceneGraph::cShapeRefNode::Create)},
    {0x1c4a276c, F(&nGZSceneGraph::cImageData::Create)},
    {0xed534136, F(&nGZSceneGraph::cLevelInfo::Create)},
    {0x49d02f15, F(&nGZSceneGraph::cDisplayListAdapters::Create)},
    {0x0bcf4e33, F(&nGZSceneGraph::cFrameCache::Create)},
    {0x4973819d, F(&nGZSceneGraph::cRenderGroupManagerAdapters::Create)},
    {0xaad7c8cf, F(&nGZSceneGraph::CreateMaterialAttributes)},
    {0x2a956dad, F(&nGZSceneGraph::cTextureImage::NewTexture)},
    {0x4a956dd2, F(&nGZSceneGraph::cTextureImage::NewCube)},
    {0x2b96cc2b, F(&nGZSceneGraph::cRenderTargetTexture::New)},
    {0x6b81dfe9, F(&nGZSceneGraph::cProceduralTexture::New)},
    {0x2d2f66ad, F(&nGZSceneGraph::cValidateRenderShaderContext::Create)},
    {0xec181829, F(&nGZSceneGraph::cApplyRenderTarget::Create)},
    {0xec0819ae, F(&nGZSceneGraph::cApplyFFLightStates::Create)},
    {0xaa60fff1, F(&nGZSceneGraph::cApplyShaderProgramConstants::Create)}, // the material's shader-constant binder
    {0xca0ca1d9, F(&nGZSceneGraph::cFFApplyTransforms::Create)},
    {0x2a8b1e9b, F(&nGZSceneGraph::cAttributeColorScalar::Create)},
    {0x89ff754b, F(&nGZSceneGraph::cAttributeFFMaterial::Create)},
    {0x8aa6d94b, F(&nGZSceneGraph::cAttributeFFTextureMatrix::Create)},
    {0x1c992c0e, F(&nGZSceneGraph::cAnimatedTextureMatrix::Create)},
    {0x7ca91c19, F(&nGZSceneGraph::cAnimatedTiledTexture::Create)},
    {0xcd30a7c0, F(&nGZSceneGraph::cFFDepthOffset::Create)},
    {0x6ced5005, F(&nGZSceneGraph::cShaderDynamicRectPreRenderStrategy::Create)},
    {0xc9c81b9b, F(&nGZSceneGraph::cAmbientLight::Create)},
    {0xc9c81ba3, F(&nGZSceneGraph::cDirectionalLight::Create)},
    {0x253d2018, F(&nGZSceneGraph::cLightRefNode::Create)},
};
void MakeClassTables()
{
    if (!gSharedClasses.empty()) return;
    for (const ClassEntry &e : kShared) gSharedClasses.emplace(e.classId, e.factory);
    for (const ClassEntry &e : kOurs) gOurClasses.emplace(e.classId, e.factory);
}
template <class T> T *NewObject(uint32_t classId, uint32_t iid)
{
    void *object = nullptr;
    if (!COMGetClassObject(&gCOM, nullptr, classId, iid, &object)) drawfx::Note("cannot create", classId);
    return static_cast<T *>(object);
}

// ---- the objects ----
struct Object {
    const char *name, *kind;
};
constexpr Object kObjects[] = {
    {"sculptureChinaVase_cres", "plain"},
    {"sculptureUrn_cres", "alpha"},
    {"sculptureVenus_cres", "several materials"},
};
constexpr unsigned kObjectCount = sizeof(kObjects) / sizeof(kObjects[0]);
constexpr uint32_t kCresType = 0xe519c933;
constexpr uint32_t kCresIid = nGZSceneGraph::cIResourceNode::kIid;
constexpr uint32_t kViewerIid = 0x5ca76db6;
constexpr uint32_t kWidth = 256, kHeight = 256;

struct Reach {
    census::Hits load[2], draw[2]; // [0] the original side, [1] ours
};
Reach gReach[kObjectCount];
const std::vector<uint32_t> kSkip{0x1ae18d}; // the stand-in

std::vector<cGZPersistDBSegment *> gPackages; // the object packages, opened once (read-only), segments of each side's manager
cGZPersistDBSegment *gMaterials = nullptr;
unsigned gObject = 0;

// ---- the scene (standalone/render_object.cpp's) ----
void SetUpViewer(nGZSceneGraph::cIViewerRefNode *viewer)
{
    viewer->ResizeEntries(1);
    viewer->SetViewport(0, 0.0f, 0.0f, 1.0f, 1.0f);
    viewer->SetPerspective(0, 0.3491f);
    const nGZSceneGraph::cViewerClearInfo clear{3, {0.25f, 0.5f, 0.75f, 1.0f}, 1.0f, 0};
    viewer->SetClearInfo(&clear);
    const nGZSceneGraph::cRigidTransform placement{{0.0f, 8.0f, 1.1f, 0.0f, 0.0f, 1.0f, 0.0f}};
    viewer->SetEntryPlacement(0, &placement);
}
void AddLight(nGZSceneGraph::cISceneNode *scene, uint32_t classId, float intensity)
{
    auto *light = NewObject<nGZSceneGraph::cIStandardLight>(classId, nGZSceneGraph::cIStandardLight::kIid);
    auto *node = NewObject<nGZSceneGraph::cILightRefNode>(0x253d2018, nGZSceneGraph::cILightRefNode::kIid);
    if (!light || !node) return;
    const float white[3] = {1.0f, 1.0f, 1.0f};
    light->SetColor(white);
    light->SetIntensity(intensity);
    node->SetLight(light);
    scene->AddChild(node);
}
nGZSceneGraph::cIViewerRefNode *FindViewer(nGZSceneGraph::cICompositionTreeNode *root)
{
    for (auto *child = root->GetFirstChild(); child; child = child->GetNextSibling()) {
        void *viewer = nullptr;
        if (child->QueryInterface(kViewerIid, &viewer)) return static_cast<nGZSceneGraph::cIViewerRefNode *>(viewer);
    }
    return nullptr;
}

// ---- the image's writable state, each side from the same start ----
// A side leaves the image's statics as the game would after a session: caches of services it shut down (the graphic
// services' manager cells, the behaviour types' connection managers, the singletons). Each side therefore starts from
// one copy of the writable sections taken before the first, except shared runtime state whose heap blocks, OS locks or
// FLS per-thread pointers live on across sides: the game's memory layer (the block pools and their lock, the general
// allocator, the allocator service's cell) and the image's statically-linked CRT/STL state (locks, stdio, current and
// initial locale/multibyte tables, heap handle). Rolling CRT locale globals (0x10e002c) back after side 0 frees a
// previous test's locale block while FLS ptd->_locinfo still points at the new one causes __acrt_add_locale_ref to
// dereference freed memory on side 1.
class ImageState {
public:
    ImageState()
    {
        const auto *base = reinterpret_cast<uint8_t *>(gCtx->image.Base());
        const auto *nt = reinterpret_cast<const IMAGE_NT_HEADERS32 *>(base + reinterpret_cast<const IMAGE_DOS_HEADER *>(base)->e_lfanew);
        const IMAGE_SECTION_HEADER *section = IMAGE_FIRST_SECTION(nt);
        for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++section) {
            if (!(section->Characteristics & IMAGE_SCN_MEM_WRITE)) continue;
            const uint32_t size = (std::max)(section->Misc.VirtualSize, section->SizeOfRawData);
            uint8_t *at = const_cast<uint8_t *>(base) + section->VirtualAddress;
            copies_.push_back({at, std::vector<uint8_t>(at, at + size)});
        }
        std::memcpy(savedClassicLocale_, gCtx->image.At<uint8_t>(kClassicLocale), sizeof(savedClassicLocale_));
    }
    ~ImageState()
    {
        // StaticInitHT_OnImageTable expects the image's classic locale object (0x10df6cc) as it was before the test.
        std::memcpy(gCtx->image.At<uint8_t>(kClassicLocale), savedClassicLocale_, sizeof(savedClassicLocale_));
    }
    void Restore()
    {
        struct Range {
            uint32_t rva, size;
        };
        static constexpr Range kKept[] = {
            {0x10cb088, 0x10 + 0x518},         // pools, lock, allocator
            {0x10c95d4, 8},                    // allocator service cell
            {0x104f49c, 0x104fed0 - 0x104f49c}, // image CRT/STL .data (locks, stdio, FLS, initial locale/multibyte)
            {0x10df5e8, 0x10e0388 - 0x10df5e8}, // image CRT/STL .bss (STL locks/locale, UCRT locks, stdio, current locale/multibyte, heap)
        };
        std::vector<std::vector<uint8_t>> kept;
        for (const Range &r : kKept) kept.emplace_back(gCtx->image.At<uint8_t>(r.rva), gCtx->image.At<uint8_t>(r.rva) + r.size);
        for (const Copy &c : copies_) std::memcpy(c.at, c.bytes.data(), c.bytes.size());
        for (size_t i = 0; i < std::size(kKept); ++i) std::memcpy(gCtx->image.At<uint8_t>(kKept[i].rva), kept[i].data(), kKept[i].size);
    }

private:
    static constexpr uint32_t kClassicLocale = 0x10df6cc;
    struct Copy {
        uint8_t *at;
        std::vector<uint8_t> bytes;
    };
    std::vector<Copy> copies_;
    uint8_t savedClassicLocale_[8] = {};
};
ImageState *gImageState = nullptr;

// ---- one side ----
void Build(uint32_t seed, drawfx::Cells &cells)
{
    if (gImageState) gImageState->Restore();
    // Our render-group registry cache is a C++ static, not the image cell the restore resets: the previous run's
    // registry died with its scene-graph system, so look it up afresh as the original does in a fresh image.
    nGZSceneGraph::gRenderGroupRegistry = nullptr;
    gObject = seed;
    gServices.clear();
    gWindowFace.mHwnd = nullptr;
    d3d9world::gWorld.BeginSide();
    cells.Set(0x10c9378, &gFramework);
    cells.Set(0x10c937c, &gFramework);
    cells.Set(0x10c9390, P(gDirectorTable));
    cells.Set(0x10c93f4, 0x80000000u);
}

// Our scene graph's function-local-static singletons (the texture and material managers, the string pool) live once per
// process, as the game's do; the original side's live in the image, which every run restores to its unbuilt state. So
// on our side each run gets a manager of its own, built on first use as the static would be and never destroyed (the
// original's go to the redirected atexit, so neither side destroys them in a run).
template <class T> T *gFresh = nullptr;
template <class T> T *__cdecl FreshSingleton()
{
    if (!gFresh<T>) gFresh<T> = ::new T;
    return gFresh<T>;
}

struct FreshSingletons {
    shape::CodePatch textures{shape::CodeOf(&nGZSceneGraph::cTextureManager::Get), shape::CodeOf(&FreshSingleton<nGZSceneGraph::cTextureManager>)};
    shape::CodePatch materials{shape::CodeOf(&nGZSceneGraph::cMaterialManager::Get), shape::CodeOf(&FreshSingleton<nGZSceneGraph::cMaterialManager>)};
    shape::CodePatch strings{shape::CodeOf(&nGZSceneGraph::cStringPool::Instance), shape::CodeOf(&FreshSingleton<nGZSceneGraph::cStringPool>)};
    FreshSingletons()
    {
        gFresh<nGZSceneGraph::cTextureManager> = nullptr;
        gFresh<nGZSceneGraph::cMaterialManager> = nullptr;
        gFresh<nGZSceneGraph::cStringPool> = nullptr;
    }
};

// The graphics layer (ours on both sides: the comparison is of the scene graph above it) has statics of its own: the
// vertex format and declaration managers. A run's formats and declarations, and the declaration manager's element
// scratch (a vector that keeps its capacity: a block from before the side's heap start), belong to that run, so each run,
// either side's, gets fresh ones.
struct FreshGraphicsSingletons {
    shape::CodePatch formats{shape::CodeOf(&nGZGraphic4::cVertexFormatsManager::Instance), shape::CodeOf(&FreshSingleton<nGZGraphic4::cVertexFormatsManager>)};
    shape::CodePatch declarations{shape::CodeOf(&nGZGraphic4::cVertexDeclarationsManagerDX::Instance), shape::CodeOf(&FreshSingleton<nGZGraphic4::cVertexDeclarationsManagerDX>)};
    FreshGraphicsSingletons()
    {
        gFresh<nGZGraphic4::cVertexFormatsManager> = nullptr;
        gFresh<nGZGraphic4::cVertexDeclarationsManagerDX> = nullptr;
    }
};

// The event system's connection manager is a function-local static on an image cell whose first use registers its
// destructor with the CRT's atexit; in a test the image goes back to its unbuilt state after every run, so a process-exit
// destructor would find a cleared (and six times registered) manager. Each run instead gets a manager of its own,
// built on first use as the static would be and destroyed with the run's services.
nGZEvent::cConnectionManager *gRunConnections = nullptr;
nGZEvent::cConnectionManager *__fastcall RunConnectionManager(void *, void *)
{
    if (!gRunConnections)
        gRunConnections = nGZEvent::cConnectionManagerAdapters::Construct(::operator new(nGZEvent::cConnectionManager::kSize), nullptr);
    return gRunConnections;
}

struct RunConnections {
    shape::CodePatch patch;
    explicit RunConnections(nGZEvent::cEventSystemService *service)
        : patch(shape::VirtualMemberCode(&nGZEvent::cEventSystemService::GetConnectionManager, *reinterpret_cast<void *const *const *>(service)),
                shape::CodeOf(&RunConnectionManager))
    {
        gRunConnections = nullptr;
    }
    ~RunConnections()
    {
        if (!gRunConnections) return;
        nGZEvent::cConnectionManagerAdapters::Destruct(gRunConnections, nullptr);
        ::operator delete(gRunConnections);
        gRunConnections = nullptr;
    }
};

void Run(bool original)
{
    FreshGraphicsSingletons freshGraphics;
    gOriginal = original;
    std::optional<FreshSingletons> fresh;
    if (!original) fresh.emplace();
    const census::Db &db = census::Load();
    const uintptr_t base = uintptr_t(gCtx->image.Base());
    Reach &reach = gReach[gObject];
    const int side = original ? 0 : 1;
    std::vector<cIGZSystemService *> started;
    auto add = [&](void *object, const char *name) {
        if (cIGZSystemService *s = AddService(object, name)) started.push_back(s);
    };

    // The image is mapped without its static initialisers: build its 50 fixed-size pools (the class operator news'
    // pools) as the game's XC entries do, with our entries (src/app/StaticInitAllocators.cpp), and take them down after.
    size_t poolCount = 0;
    const staticinit::AllocatorStatic *pools = staticinit::AllocatorStatics(&poolCount);
    for (size_t i = 0; i < poolCount; ++i) pools[i].build(reinterpret_cast<void *>(base + pools[i].storage));

    // 1. Start-up, in the game's order (standalone/render_object.cpp): the framework layer is ours on both sides.
    nGZEvent::cEventSystemService *const events = nGZEvent::cEventSystemService::Create();
    std::optional<RunConnections> connections;
    if (events) connections.emplace(events);
    add(events, "event system");
    add(cGZMessageServer2::Create(), "message server");
    add(new cGZPropertyManagerString, "settings");
    auto *canvas = nGZGraphic4::cCanvasW32::Create();
    add(canvas, "window canvas");
    const HWND window = static_cast<HWND>(canvas->GetHwnd());
    d3d9world::Window(window);
    d3d9world::Desktop();
    canvas->SetSize(int32_t(kWidth), int32_t(kHeight));
    ShowWindow(window, SW_HIDE);
    auto *graphics = nGZGraphic4::cGraphicSystemDX::Create();
    add(graphics, "DX graphic system");
    add(nGZGraphic4::cGZCanvas::Create(), "canvas");
    add(&gFontSys, "font system");
    add(cGZDrawSystem::Create(), "draw system");
    add(nGZGraphic4::cGZGraphicSystem::Create(), "graphic system");

    auto *manager = new cGZPersistResourceManager;
    manager->AddRef();
    add(manager, "resource manager");
    // The object packages, opened afresh each run: the manager's Shutdown closes and shuts down every segment it holds.
    gPackages.clear();
    for (int i = 0; i <= 10; ++i) {
        char name[32];
        std::snprintf(name, sizeof(name), i < 10 ? "\\Objects0%d.package" : "\\Textures.package", i);
        const std::string path = gSims3D + name;
        if (GetFileAttributesA(path.c_str()) == INVALID_FILE_ATTRIBUTES) continue;
        if (cGZPersistDBSegment *segment = OpenPackage(path)) gPackages.push_back(segment);
    }
    for (cGZPersistDBSegment *package : gPackages) drawfx::Note("package added", manager->AddSegmentToBack(package) != 0);

    // The scene-graph system: the side's (the original's factory at its RVA, or ours).
    sgfx::MarkStep(*gCtx, "scene graph system");
    void *system = original ? gCtx->Original<Factory>(0xa4cb40)() : static_cast<void *>(nGZSceneGraph::cSceneGraphSystem::Create());
    cIGZSystemService *sgService = AddService(system, "scene graph system");
    auto *graph = static_cast<nGZSceneGraph::cISceneGraphSystemPrivate *>(system);
    sgfx::MarkStep(*gCtx, "shader scripts");
    PackedShaderSource source(gMaterials);
    nGZCommandParser::cIFileParser *files = graph->GetFileParser();
    files->GetParser()->SetSource(&source);
    files->AddFile("packed:/config.matShad", 5);
    bool ran = false;
    try {
        ran = files->RunFiles();
    } catch (const nGZCommandParser::cError &error) {
        drawfx::Note("script error", 0);
        std::printf("  %s: shader scripts: %s\n", original ? "original" : "ours", error.mMessage.c_str());
    }
    drawfx::Note("scripts ran", ran);

    // 2. The device: the window's client area the image size, device 0 windowed with one back buffer.
    sgfx::MarkStep(*gCtx, "device");
    {
        RECT rect = {0, 0, LONG(kWidth), LONG(kHeight)};
        AdjustWindowRectEx(&rect, DWORD(GetWindowLongW(window, GWL_STYLE)), FALSE, DWORD(GetWindowLongW(window, GWL_EXSTYLE)));
        SetWindowPos(window, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    nGZGraphic4::cDeviceDX *device = graphics->GetDevice(0);
    nGZGraphic4::cDeviceSettings settings = device->GetSettings();
    settings.mBackBufferCount = 1;
    const bool applied = device->ApplySettings(&settings);
    drawfx::Note("device", {uint32_t(applied), uint32_t(device->GetD3DDevice() != nullptr)});
    if (applied && device->GetD3DDevice()) {
        // 3. The scene.
        sgfx::MarkStep(*gCtx, "scene");
        auto *scene = NewObject<nGZSceneGraph::cISceneNode>(nGZSceneGraph::cSceneNode::kClassId, nGZSceneGraph::cISceneNode::kIid);
        auto *viewer = NewObject<nGZSceneGraph::cIViewerRefNode>(0xdca76dbb, kViewerIid);
        auto *transform = NewObject<nGZSceneGraph::cITransformNode>(0x65246462, nGZSceneGraph::cITransformNode::kIid);
        if (scene && viewer && transform) {
            scene->AddChild(viewer);
            scene->AddChild(transform);
            SetUpViewer(viewer);
            AddLight(scene, 0xc9c81b9b, 0.6f);
            AddLight(scene, 0xc9c81ba3, 0.8f);

            // 4. The model.
            sgfx::MarkStep(*gCtx, "model");
            nGZSceneGraph::cIResourceNode *model = nullptr;
            {
                census::Armed armed(db, base, reach.load[side], kSkip);
                StringKeyParser::Result key{};
                StringKeyParser::ParseKey(&key, kObjects[gObject].name, kCresType, nullptr);
                void *resource = nullptr;
                if (manager->GetResource(*reinterpret_cast<const cGZPersistResourceKey *>(&key), kCresIid, &resource, 0, 0) && resource)
                    static_cast<nGZSceneGraph::cIResourceNode *>(resource)->Clone(1, kCresIid, reinterpret_cast<void **>(&model), nullptr);
                drawfx::Note("model", {uint32_t(resource != nullptr), uint32_t(model != nullptr)});
                if (model) {
                    if (auto *own = FindViewer(model)) {
                        drawfx::Note("own viewer", 1);
                        scene->RemoveChild(viewer);
                        viewer = own;
                        SetUpViewer(viewer);
                    }
                    const float origin[3] = {0.0f, 0.0f, 0.0f};
                    transform->SetTranslation(origin);
                    transform->AddChild(model);
                }
            }

            // 5. One frame.
            sgfx::MarkStep(*gCtx, "frame");
            {
                census::Armed armed(db, base, reach.draw[side], kSkip);
                device->BeginScene();
                viewer->Render();
                device->EndScene();
            }
        }
    }

    // 6. Shut down as the framework would, the scene graph first, then the services in reverse.
    sgfx::MarkStep(*gCtx, "shutdown");
    drawfx::Note("shutting down", 0);
    if (sgService) drawfx::Note("shutdown", sgService->Shutdown());
    for (auto it = started.rbegin(); it != started.rend(); ++it) drawfx::Note("service shutdown", (*it)->Shutdown());
    for (cGZPersistDBSegment *package : gPackages) package->Release();
    gPackages.clear();
    connections.reset();
    d3d9world::gWorld.NoteEnd();
    for (size_t i = poolCount; i-- > 0;) pools[i].destroy(reinterpret_cast<void *>(base + pools[i].storage));
}

// The scene graph's and the graphic system's shutdowns release their objects by walking pointer-keyed containers (the
// device resource manager's std::set<cIDeviceResource *>, among others), so the order in which distinct objects go
// follows heap addresses: it differs between the sides (the original's objects come from the image's allocators) and
// even between two runs of the same side, and neither the game nor the player can tell one order from another. Each
// release of a device resource also syncs with the GPU first (cDeviceResourceManagerDX::Remove's WaitForGpu: clear the
// sync surface to a colour that steps each time, lock it, touch a byte), so the sync passes interleave with whichever
// resource goes next. So, from the "shutting down" note on only, the calls are compared object by object: a stable sort
// on the object a call is made on (a texels note on the surface it reads; other notes as one stream of their own) keeps
// each object's calls, and each sync pass, in their order, and any missing, extra, repeated or reordered call on one
// object still differs, as does anything before the shutdown.
void SortShutdownByObject(drawfx::Log &log)
{
    const auto from = std::find_if(log.begin(), log.end(), [](const drawfx::Call &c) { return !c.iface && std::strcmp(c.note, "shutting down") == 0; });
    const auto key = [](const drawfx::Call &c) -> uint32_t {
        if (c.iface) return c.object;
        if (std::strcmp(c.note, "texels") == 0 && !c.words.empty()) return c.words[0];
        return 0;
    };
    std::stable_sort(from, log.end(), [&](const drawfx::Call &a, const drawfx::Call &b) { return key(a) < key(b); });
}

census::Hits Union(const census::Hits &a, const census::Hits &b)
{
    census::Hits u = a;
    u.insert(b.begin(), b.end());
    return u;
}

} // namespace

// Why a side's stream cannot stand as a render, or null when it can: the device notes it applied with a D3D device, the
// model notes it resolved and was cloned, and at least one DrawIndexedPrimitive was made.
const char *MissingStep(const drawfx::Log &log)
{
    const auto noted = [&](const char *note) {
        return std::any_of(log.begin(), log.end(), [&](const drawfx::Call &c) {
            return !c.iface && std::strcmp(c.note, note) == 0 && c.words.size() == 2 && c.words[0] && c.words[1];
        });
    };
    if (!noted("device")) return "the device did not apply";
    if (!noted("model")) return "the model did not resolve";
    const bool drew = std::any_of(log.begin(), log.end(), [](const drawfx::Call &c) {
        return c.iface && c.slot < c.iface->count && std::strcmp(c.iface->slots[c.slot].name, "DrawIndexedPrimitive") == 0;
    });
    return drew ? nullptr : "no DrawIndexedPrimitive";
}

// Cited at 0xa65fb0, the cViewerRefNode factory (class 0xdca76dbb): the viewer this test builds and whose Render is the
// frame, so the full path is entered through it on both sides.
DIFF_TEST(SG_Render_Object_Full, 0xa65fb0)
{
    const std::wstring game = gmdcfx::GameDir();
    if (game.empty()) {
        std::printf("  SKIP SG_Render_Object_Full: no game copy (local/game)\n");
        return;
    }
    char narrow[MAX_PATH * 2] = {};
    WideCharToMultiByte(CP_ACP, 0, game.c_str(), -1, narrow, sizeof narrow, nullptr, nullptr);
    gSims3D = std::string(narrow) + "\\Base\\TSData\\Res\\Sims3D";
    gCtx = &ctx;
    MakeGameClasses();
    MakeClassTables();
    StandUpFramework();
    svcfx::AllocatorScope allocator;
    // The packed-file header magic ('DBPF' read as a word) is a static initialiser's value, so the mapped image has a zero.
    uint32_t *const magic = ctx.image.At<uint32_t>(0x10f5030);
    const uint32_t savedMagic = *magic;
    *magic = 0x46504244;
    struct RestoreMagic {
        uint32_t *cell, value;
        ~RestoreMagic() { *cell = value; }
    } restoreMagic{magic, savedMagic};
    gMaterials = OpenPackage(gSims3D + "\\..\\Materials\\Materials.package");
    if (!gMaterials) {
        std::printf("  SKIP SG_Render_Object_Full: no Materials.package\n");
        return;
    }
    if (GetFileAttributesA((gSims3D + "\\Objects00.package").c_str()) == INVALID_FILE_ATTRIBUTES) {
        std::printf("  SKIP SG_Render_Object_Full: no Objects00.package\n");
        return;
    }
    const census::Db &db = census::Load();
    if (!db.loaded) std::printf("  census off: %s\n", db.where.c_str());
    for (Reach &r : gReach)
        for (int s = 0; s < 2; ++s) {
            r.load[s].clear();
            r.draw[s].clear();
        }
    testhelp::AtexitRedirect atexit(ctx); // the original's function-local statics (its managers, its string pool)
    shape::StandIn com{0x1ae18d, &GZCOM, &StandGZCOM};
    d3d9world::Win32Passthrough win32;
    d3d9world::Direct3DPatch d3d;
    // The image is mapped without running its static initialisers, so its 56 format objects are unbuilt;
    // both sides' (shared, ours) format manager reads our own statics instead, as the standalone build does.
    struct StoreScope {
        nGZGraphic4::PixelFormatStoreProvider saved = nGZGraphic4::CurrentPixelFormatStoreProvider();
        StoreScope() { nGZGraphic4::SetPixelFormatStoreProvider(&nGZGraphic4::StandaloneStore); }
        ~StoreScope() { nGZGraphic4::SetPixelFormatStoreProvider(saved); }
    } formats;
    // The block pools' lock (built by an XC initialiser the mapped image never ran); the pools themselves are made on
    // first use (ours: the RZ layer is shared), and the image's cells are put back after.
    struct BlockPoolScope {
        void **pools = gCtx->image.At<void *>(0x10cb088);
        void *saved[2] = {pools[0], pools[1]};
        cRZCriticalSection *lock = gCtx->image.At<cRZCriticalSection>(0x10cb090);
        alignas(4) uint8_t savedLock[sizeof(cRZCriticalSection)];
        BlockPoolScope()
        {
            std::memcpy(savedLock, lock, sizeof(savedLock));
            lock->Construct();
        }
        ~BlockPoolScope()
        {
            pools[0] = saved[0];
            pools[1] = saved[1];
            std::memcpy(lock, savedLock, sizeof(savedLock));
        }
    } blockPools;
    // The name -> value tables (the command parser's enum names: vertex usages, light types "user0".., cull modes, ..)
    // that start-up's XC initialisers build from the image's entry arrays (slots 582-620 and the other NameValues
    // slots; the standalone fills the same tables, standalone/owned_graphics.cpp). The mapped image never ran them, so
    // every material script failed on its first enum and both sides drew nothing. Built before the image snapshot so
    // each side starts from them; destroyed and the image's bytes put back after.
    struct NameTablesScope {
        struct Saved {
            uint32_t storage;
            uint8_t bytes[sizeof(NameValueTable)];
        };
        std::vector<Saved> saved;
        NameTablesScope()
        {
            size_t n = 0;
            const staticinit::ConstructedStatic *entries = staticinit::ConstructedStatics(&n);
            for (size_t i = 0; i < n; ++i) {
                const staticinit::ConstructedStatic &e = entries[i];
                if (e.kind != staticinit::ConstructedKind::NameValues)
                    continue;
                Saved s{e.storage, {}};
                std::memcpy(s.bytes, GameAddress<NameValueTable>(e.storage), sizeof(s.bytes));
                saved.push_back(s);
                GameAddress<NameValueTable>(e.storage)->Construct(GameAddress<const NameValueEntry>(e.arg));
            }
        }
        ~NameTablesScope()
        {
            for (auto it = saved.rbegin(); it != saved.rend(); ++it) {
                std::destroy_at(GameAddress<NameValueTable>(it->storage));
                std::memcpy(GameAddress<NameValueTable>(it->storage), it->bytes, sizeof(it->bytes));
            }
        }
    } nameTables;
    nGZSceneGraph::cIRenderGroupRegistry *const savedRegistry = nGZSceneGraph::gRenderGroupRegistry;
    ImageState imageState;
    gImageState = &imageState;
    {
        drawfx::Cells cells;
        for (uint32_t seed = 0; seed < kObjectCount; ++seed) {
            auto side = [&](bool original) {
                std::snprintf(sgfx::gSideMark, sizeof(sgfx::gSideMark), "render object full: %s, seed %u", original ? "original" : "ours", seed);
                ctx.Mark(sgfx::gSideMark);
                return drawfx::Side([&] { Build(seed, cells); }, [&] { Run(original); });
            };
            auto a = side(true);
            auto b = side(false);
            SortShutdownByObject(a.first);
            SortShutdownByObject(b.first);
            // A debugging aid: with SROF_DUMP set, each side's normalised stream goes to srof_<seed>_{orig,ours}.txt in the
            // working directory.
            if (std::getenv("SROF_DUMP")) {
                for (int k = 0; k < 2; ++k) {
                    char name[64];
                    std::snprintf(name, sizeof(name), "srof_%u_%s.txt", seed, k ? "ours" : "orig");
                    if (FILE *f = std::fopen(name, "w")) {
                        for (const auto &c : (k ? b : a).first) std::fprintf(f, "%s\n", drawfx::Describe(c).c_str());
                        std::fclose(f);
                    }
                }
            }
            // Equal streams prove nothing when neither side drew: each side must have a device, the model and a draw.
            for (int k = 0; k < 2; ++k) {
                const char *who = k ? "ours" : "original";
                if (const char *missing = MissingStep((k ? b : a).first))
                    ctx.Fail("render object full, seed %u (%s): %s", seed, who, missing);
            }
            std::vector<std::string> errors = a.second;
            errors.insert(errors.end(), b.second.begin(), b.second.end());
            drawfx::Same(ctx, a.first, b.first, "render object full", seed, errors);
        }
    }
    imageState.Restore();
    gImageState = nullptr;
    nGZSceneGraph::gRenderGroupRegistry = savedRegistry;
    for (const auto &[classId, creator] : gStillGame)
        std::printf("  ours still took class %08x from the game (creator 0x%x)\n", classId, creator);

    for (unsigned i = 0; i < kObjectCount; ++i) {
        const Reach &r = gReach[i];
        std::printf("  object %s (%s)\n", kObjects[i].name, kObjects[i].kind);
        if (!db.loaded) continue;
        census::Print("load", census::Measure(db, r.load[0], r.load[1]), db, 0);
        census::Print("draw", census::Measure(db, r.draw[0], r.draw[1]), db, 0);
        census::Print("total", census::Measure(db, Union(r.load[0], r.draw[0]), Union(r.load[1], r.draw[1])), db, 8);
    }
}
