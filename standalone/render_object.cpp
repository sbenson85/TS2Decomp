// render_object: milestone O's standalone program (docs/roadmap.md, O; the lane list in docs/subsystems/scenegraph.md,
// "Milestone O"). Renders one static object from the game's packages into a 256x256 image with a fixed camera: the
// thumbnail path the game takes (cTSUIThumbnailFactorySceneBased, vtable 0xe022d4: set-up vf14 0x7cc088, load vf24
// 0x7cc350, render vf16 0x7cc8a3), with our classes where we have them and the classes' interfaces where we do not.
//
//   render_object <Sims3D dir> [cres-name [out.bmp]]
//     defaults: sculptureChinaVase_cres (group 0x1c0532fa), render_object.bmp
//
// Built from our sources with no game image, as gmdc_decode is. It is not expected to link yet: every GameAddress and
// OriginalFunction still reachable from here is an unresolved symbol, and that list is milestone O's work. Measure it with
// a forced link (cmake -DTS2_NOIMAGE_FORCE=ON, then tools/noimage.py on the map; never run the forced exe).
//
// The path:
//  1. Start-up (what WinMain, GZFrameWork_Startup and the directors' OnStart do): a small framework (function table,
//     slots nobody should call trap) that keeps the system services by id, the root COM director with the classes the
//     path creates (ours by their Create, the rest by their factory's RVA so the link names them), then the services
//     in the game's order: event system, message server, canvas (cCanvasW32, hidden, 256x256) and cGZCanvas, the DX
//     graphic system (real d3d9.dll) and cGZGraphicSystem, the persist resource manager with the object packages as
//     segments, and the scene-graph system (its Init registers the scene-graph factory, the material and texture
//     managers, the display list, the render group manager, the file parser and the LOD store).
//  2. The device: device 0's settings (windowed, one back buffer) applied, which creates the IDirect3DDevice9.
//  3. The scene, as the thumbnail factory's set-up builds it: a scene node, a viewer (cViewerRefNode) and a transform
//     node as its children, and an ambient and a directional light (white) under light-reference nodes; the viewer
//     drawing to the device's own targets (mode 1 with no texture), from a fixed camera, cleared to a sky blue.
//  4. The model, as its load does: the CRES key from its name (StringKeyParser::ParseKey, type 0xe519c933), the resource
//     from the manager (slot 3, iid 0xe519c92c), cloned (slot 15) and added under the transform; the CRES's chain
//     (shape ref node -> SHPE -> GMND -> GMDC, TXMT -> TXTR, LIFO) is resolved by the scene-graph factory as the clone
//     is made and drawn. A viewer in the CRES (the thumbnail CRES has one) is used instead of ours, as the factory does.
//  5. One frame, as its render does: the viewer's render (slot 123) between the device's BeginScene and EndScene.
//  6. The back buffer read back (GetRenderTargetData) and written as a 24-bit BMP. The game reads a thumbnail back
//     through a cGZBuffer and the cached state service's ReadPixels (vf17 0x7cbd67); a BMP of the back buffer is this
//     program's glue, not the game's.
#include "compgeom/TriangleSet.h"
#include "game/import_slots.h"
#include "gz/CommandParser.h"
#include "gz/cCanvasW32.h"
#include "gz/cDeviceDX.h"
#include "gz/cDisplayMonitorW32.h"
#include "gz/cEventSystemService.h"
#include "gz/cFileParser.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZDrawSystem.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZFontSys.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cGraphicSystemDX.h"
#include "gz/cSurfaceDX.h"
#include "gz/cPixelFormatIterator.h"
#include "gz/cTextureDX.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cIGZSystemService.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZString.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGShaderAttributes.h"
#include "sg/cApplyFFLightStates.h"
#include "sg/cApplyRenderTarget.h"
#include "sg/cApplyShaderProgramConstants.h"
#include "sg/cAttributeFFTextureMatrix.h"
#include "sg/cCompositionTreeNode.h"
#include "sg/cDataListExtension.h"
#include "sg/cDataListItem.h"
#include "sg/cDisplayList.h"
#include "sg/cFrameCache.h"
#include "sg/cImageData.h"
#include "sg/cLevelInfo.h"
#include "sg/cLightRefNode.h"
#include "sg/cMaterialAttributes.h"
#include "sg/cProceduralTexture.h"
#include "sg/cRenderGroupManager.h"
#include "sg/cRenderTargetTexture.h"
#include "sg/cShapeRefNode.h"
#include "sg/cStandardLight.h"
#include "sg/cTextureImage.h"
#include "sg/cViewerRefNode.h"
#include "sg/cGeometryDataContainerClass.h"
#include "sg/cGeometryNode.h"
#include "sg/cLODLevels.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cResourceNode.h"
#include "sg/cShader.h"
#include "sg/cShaderDynamicRectPreRenderStrategy.h"
#include "sg/cShaderInit.h"
#include "sg/cShape.h"
#include "sg/cSceneGraphFactory.h"
#include "sg/cSceneGraphSystem.h"
#include "sg/cSceneNode.h"
#include "sg/cTransformNode.h"
#include "sg/cValidateRenderShaderContext.h"

#include <windows.h>
#include <d3d9.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace {

constexpr uint32_t kWidth = 256, kHeight = 256; // the render target and window client size
constexpr uint32_t kCresType = 0xe519c933;       // CRES, also the resource node's class id
constexpr uint32_t kCresIid = nGZSceneGraph::cIResourceNode::kIid;       // what the thumbnail factory asks the manager and the clone for

// Interface ids the thumbnail factory asks the scene-graph classes for.
constexpr uint32_t kSceneIid = nGZSceneGraph::cISceneNode::kIid;
constexpr uint32_t kViewerIid = 0x5ca76db6;
constexpr uint32_t kTransformIid = nGZSceneGraph::cITransformNode::kIid;

// The scene-graph classes the path creates through COM, with their factories. Ours are named by their Create; the rest
// by the factory's RVA (OriginalFunction), so the forced link names each one (src/rz/COMDirectorData.cpp has the game's
// whole table; the table's own entries resolve through the image base and would hide them from the measurement).
using Factory = void *(__cdecl *)();
template <uint32_t Rva> void *__cdecl NotOursYet() { return OriginalFunction<Factory, Rva>()(); }

// The binary reader's class (the game's factory 0x9b3030 makes one the same way): a new reader, uncounted (the director
// asks it for the interface, which counts it).
void *__cdecl NewBinaryReader()
{
    return new (std::nothrow) cGZPersistBinaryReader;
}

struct ClassEntry {
    uint32_t classId;
    Factory factory;
};

const ClassEntry kClasses[] = {
    // ours
    {nGZSceneGraph::cSceneNode::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cSceneNode::Create)},
    {0x65246462, reinterpret_cast<Factory>(&nGZSceneGraph::cTransformNode::Create)},
    {nGZSceneGraph::cResourceNode::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cResourceNode::Create)},
    {0x7ba3838c, reinterpret_cast<Factory>(&nGZSceneGraph::cGeometryNode::Create)},
    {0xac4f8687, reinterpret_cast<Factory>(&nGZSceneGraph::cGeometryDataContainer::Create)},
    {nGZSceneGraph::cCompositionTreeNode::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cCompositionTreeNode::Create)},
    {nGZSceneGraph::cDataListExtension::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cDataListExtension::Create)}, // 0xa990b0
    {nGZSceneGraph::cDataListItem::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cDataListItem::Create)},           // 0xac6d50
    {nGZSceneGraph::cLODLevelsStore::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cLODLevelsStore::Create)},
    {nGZCommandParser::cFileParser::kClassId, reinterpret_cast<Factory>(&nGZCommandParser::cFileParser::Create)},
    {cGZBuffer::kClassId, reinterpret_cast<Factory>(&cGZBuffer::Create)},
    {0x0ae6320e, reinterpret_cast<Factory>(&cGZDrawContext::Create)},                // 0x8bf7d0
    {0xab300b20, reinterpret_cast<Factory>(&cGZDrawContextAsBuffer::Create)},        // 0x8c22a0
    {0x8c6828aa, &nGZSceneGraph::cLODLevelsTable::Create},                                // 0xab6fa0
    {0x65074b5e, reinterpret_cast<Factory>(&nGZSceneGraph::cSceneGraphSystem::Create)}, // 0xa4cb40
    {0xe5259c1b, reinterpret_cast<Factory>(&nGZSceneGraph::cSceneGraphFactory::Create)}, // 0xa4d600
    {nGZSceneGraph::cSceneGraphFactory::kReaderClass, &NewBinaryReader},                    // 0x9b3030
    {0xfcfe5320, reinterpret_cast<Factory>(&nGZCompGeom::cTriangleSetShape::Create)},     // 0x196560 (GMDC meshes)
    {0x3b75b71b, reinterpret_cast<Factory>(&nGZGraphic4::cImageSurfaceDX::New)},         // 0x161d40
    {0x7b75b73a, reinterpret_cast<Factory>(&nGZGraphic4::cDepthStencilSurfaceDX::New)},  // 0x161ce0
    {0x5b75b757, reinterpret_cast<Factory>(&nGZGraphic4::cRenderTargetDX::New)},         // 0x161e00
    {0x4dee64d7, reinterpret_cast<Factory>(&nGZGraphic4::cLockableRenderTargetDX::New)}, // 0x161da0
    {0x49596978, reinterpret_cast<Factory>(&nGZSceneGraph::cMaterialDefinition::Create)}, // 0xaadf20 (TXMT)
    {0xebfb3834, reinterpret_cast<Factory>(&nGZSceneGraph::cShader::Create)},             // 0xaa4fa0
    {0x7c17ff25, reinterpret_cast<Factory>(&nGZSceneGraph::cShaderInit::Create)},         // 0xaa82a0
    {0xfc6eb1f7, reinterpret_cast<Factory>(&nGZSceneGraph::cShape::Create)},              // 0xa5d3b0 (SHPE)
    {0xdca76dbb, reinterpret_cast<Factory>(&nGZSceneGraph::cViewerRefNode::Create)},            // 0xa65fb0
    {0x65245517, reinterpret_cast<Factory>(&nGZSceneGraph::cShapeRefNode::Create)},             // 0xa55270
    {0x1c4a276c, reinterpret_cast<Factory>(&nGZSceneGraph::cImageData::Create)},                // 0xab1590 (TXTR)
    {0xed534136, reinterpret_cast<Factory>(&nGZSceneGraph::cLevelInfo::Create)},                // 0xab15f0 (LIFO)
    {0x49d02f15, reinterpret_cast<Factory>(&nGZSceneGraph::cDisplayListAdapters::Create)},      // 0xaa0e00
    {0x0bcf4e33, reinterpret_cast<Factory>(&nGZSceneGraph::cFrameCache::Create)},               // 0xaa0e60
    {0x4973819d, reinterpret_cast<Factory>(&nGZSceneGraph::cRenderGroupManagerAdapters::Create)}, // 0xaa37f0
    {0xaad7c8cf, reinterpret_cast<Factory>(&nGZSceneGraph::CreateMaterialAttributes)},          // 0xaaa3c0
    {0x2a956dad, reinterpret_cast<Factory>(&nGZSceneGraph::cTextureImage::NewTexture)},         // 0xab4e50
    {0x4a956dd2, reinterpret_cast<Factory>(&nGZSceneGraph::cTextureImage::NewCube)},            // 0xab4d30
    {0x2b96cc2b, reinterpret_cast<Factory>(&nGZSceneGraph::cRenderTargetTexture::New)},         // 0xab4df0
    {0x6b81dfe9, reinterpret_cast<Factory>(&nGZSceneGraph::cProceduralTexture::New)},           // 0xab4d90
    {0xbb782354, reinterpret_cast<Factory>(&nGZGraphic4::cPixelFormatIterator::CreateEmpty)},       // 0x15ea00
    {0xbb892198, reinterpret_cast<Factory>(&nGZGraphic4::cTextureDX::New)},                         // 0x163600
    {0xe944343d, reinterpret_cast<Factory>(&nGZGraphic4::cCubeTextureDX::New)},                     // 0x1648a0
    {0x3bffec52, reinterpret_cast<Factory>(&nGZGraphic4::cStaticVertexComponentArrayDX::New)},      // 0x165fa0
    {0xbbfffce5, reinterpret_cast<Factory>(&nGZGraphic4::cDynamicVertexComponentArrayDX::New)},     // 0x165ea0
    {0x9bfff0ea, reinterpret_cast<Factory>(&nGZGraphic4::cStaticVertexIndexArrayDX::New)},          // 0x166000
    {0x9c043807, reinterpret_cast<Factory>(&nGZGraphic4::cDynamicVertexIndexArrayDX::New)},         // 0x165f20
    {nGZGraphic4::cDisplayMonitorW32::kClass, reinterpret_cast<Factory>(&nGZGraphic4::cDisplayMonitorW32::Create)}, // 0x1545c0
    // the material shader's controllers (the SceneGraph director's shader classes)
    {0x2d2f66ad, reinterpret_cast<Factory>(&nGZSceneGraph::cValidateRenderShaderContext::Create)},          // 0xac3370
    {0xec181829, reinterpret_cast<Factory>(&nGZSceneGraph::cApplyRenderTarget::Create)},                    // 0xac31a0
    {0xec0819ae, reinterpret_cast<Factory>(&nGZSceneGraph::cApplyFFLightStates::Create)},                   // 0xac3140
    {0xaa60fff1, reinterpret_cast<Factory>(&nGZSceneGraph::cApplyShaderProgramConstants::Create)},          // 0xac3200
    {0xca0ca1d9, reinterpret_cast<Factory>(&nGZSceneGraph::cFFApplyTransforms::Create)},                    // 0xac32d0
    {0x2a8b1e9b, reinterpret_cast<Factory>(&nGZSceneGraph::cAttributeColorScalar::Create)},                 // 0xac3240
    {0x89ff754b, reinterpret_cast<Factory>(&nGZSceneGraph::cAttributeFFMaterial::Create)},                  // 0xac3260
    {0x8aa6d94b, reinterpret_cast<Factory>(&nGZSceneGraph::cAttributeFFTextureMatrix::Create)},             // 0xac32a0
    {0x9cb89ab9, reinterpret_cast<Factory>(&nGZSceneGraph::cAnimColorScalarAlpha::Create)},                 // 0xac30c0
    {0x1c992c0e, reinterpret_cast<Factory>(&nGZSceneGraph::cAnimatedTextureMatrix::Create)},                // 0xac30e0
    {0x7ca91c19, reinterpret_cast<Factory>(&nGZSceneGraph::cAnimatedTiledTexture::Create)},                 // 0xac3100
    {0xcd30a7c0, reinterpret_cast<Factory>(&nGZSceneGraph::cFFDepthOffset::Create)},                        // 0xac32f0
    {0x6ced5005, reinterpret_cast<Factory>(&nGZSceneGraph::cShaderDynamicRectPreRenderStrategy::Create)},   // 0xaa8b30
    // the thumbnail scene's lights
    {0xc9c81b9b, reinterpret_cast<Factory>(&nGZSceneGraph::cAmbientLight::Create)},     // 0xa47ab0
    {0xc9c81ba3, reinterpret_cast<Factory>(&nGZSceneGraph::cDirectionalLight::Create)}, // 0xa47b10
    {0x253d2018, reinterpret_cast<Factory>(&nGZSceneGraph::cLightRefNode::Create)},     // 0xa61a80
    // not ours yet: none (NotOursYet<Rva> stays for the next class the path needs)
};

// ---- the framework (cIGZFrameWork as the path uses it) ----

struct StandIn {
    void **vtable;
};

// Every slot the path does not use stops the program, naming the table and the slot.
template <char Table, int Slot> void __fastcall Unexpected(void *, void *)
{
    std::fprintf(stderr, "render_object: an unexpected %s call, slot %d\n", Table == 'F' ? "framework" : "COM", Slot);
    std::abort();
}
template <char Table, size_t... Slot> void FillUnexpected(void **table, std::index_sequence<Slot...>)
{
    ((table[Slot] = reinterpret_cast<void *>(&Unexpected<Table, int(Slot)>)), ...);
}

StandIn gFramework;
StandIn gCOM;
void *gFrameworkTable[40];
void *gCOMTable[12];
std::map<uint32_t, cIGZSystemService *> gServices; // by service id, counted

// The framework's window face (cIGZFrameWorkW32, 0x23ea70a1): the canvas's Init hands it the main window, as the game's
// framework keeps it. Nothing here asks for the framework back through it.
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

private:
    void *mHwnd = nullptr;
};
WindowFace gWindowFace;

// The font system service (0x20673960): the graphic system's Init hands it the font renderer and its Shutdown takes it
// back. A render draws no text, so the rest of the font system is not stood up.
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
    void SetFontRenderer(cIGZFontRenderer *renderer) override { mRenderer = renderer; }

    uint32_t GetServiceID() override { return cIGZFontSys::kServiceId; }
    void SetServiceID(uint32_t) override {}
    int32_t GetServicePriority() override { return 0; }
    bool IsServiceRunning() override { return mRunning; }
    void SetServiceRunning(bool running) override { mRunning = running; }
    bool OnTick(uint32_t) override { return true; }
    bool OnIdle(uint32_t) override { return true; }
    int32_t GetServiceTickPriority() override { return 0; }

    // Text: never asked for by a render.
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
        std::fprintf(stderr, "render_object: an unexpected font system call, %s\n", what);
        std::abort();
    }

    cIGZFontRenderer *mRenderer = nullptr;
    bool mRunning = false;
};
FontSysStandIn gFontSys;

bool __fastcall FrameworkQueryInterface(StandIn *, void *, uint32_t iid, void **ppv)
{
    if (!ppv) return false;
    *ppv = nullptr;
    return gWindowFace.QueryInterface(iid, ppv);
}
uint32_t __fastcall StaticCount(StandIn *, void *) { return 1; }

bool __fastcall FrameworkAddSystemService(StandIn *, void *, cIGZSystemService *service)
{
    if (!service) return false;
    const uint32_t id = service->GetServiceID();
    if (gServices.count(id)) return false;
    service->AddRef();
    gServices[id] = service;
    return true;
}

bool __fastcall FrameworkGetSystemService(StandIn *, void *, uint32_t serviceId, uint32_t iid, void **ppv)
{
    if (!ppv) return false;
    const auto found = gServices.find(serviceId);
    if (found == gServices.end()) return false;
    return found->second->QueryInterface(iid, ppv);
}

bool __fastcall FrameworkAddToTick(StandIn *, void *, cIGZSystemService *) { return true; } // one frame, no loop
bool __fastcall FrameworkRemoveFromTick(StandIn *, void *, cIGZSystemService *) { return true; }
uint8_t __fastcall FrameworkIsTickEnabled(StandIn *, void *) { return 0; } // no tick loop: the canvas paints nothing
void __fastcall FrameworkToggleTick(StandIn *, void *, uint32_t) {} // the canvas pauses and resumes a loop there is not
void *__fastcall FrameworkGetCOMObject(StandIn *, void *) { return &gCOM; }
// No standard streams: a report goes to the debugger (and to RZSTD_OUTPUT_FILE_PATH when it is set).
void *__fastcall FrameworkNoStream(StandIn *, void *) { return nullptr; }

uint32_t __fastcall COMGetClassObject(StandIn *, void *, uint32_t classId, uint32_t iid, void **ppv)
{
    return reinterpret_cast<rz::cGZCOMDirector *>(GetCOMDirector())->GetClassObject(classId, iid, ppv);
}

// The canvas's CreateWindowEx and ShowWindow: it creates its window visible and shows it again; here it stays hidden.
HWND WINAPI CreateHidden(DWORD exStyle, const char *className, const char *title, DWORD style, int x, int y, int width,
                         int height, HWND parent, HMENU menu, HINSTANCE instance, void *param)
{
    return CreateWindowExA(exStyle, className, title, style & ~WS_VISIBLE, x, y, width, height, parent, menu, instance,
                           param);
}
BOOL WINAPI KeepHidden(HWND window, int) { return ShowWindow(window, SW_HIDE); }

void StandUpFramework()
{
    FillUnexpected<'F'>(gFrameworkTable, std::make_index_sequence<std::size(gFrameworkTable)>());
    FillUnexpected<'C'>(gCOMTable, std::make_index_sequence<std::size(gCOMTable)>());
    gFrameworkTable[0] = reinterpret_cast<void *>(&FrameworkQueryInterface);
    gFrameworkTable[1] = gFrameworkTable[2] = reinterpret_cast<void *>(&StaticCount);
    gFrameworkTable[3] = reinterpret_cast<void *>(&FrameworkAddSystemService);
    gFrameworkTable[5] = reinterpret_cast<void *>(&FrameworkGetSystemService);
    gFrameworkTable[9] = reinterpret_cast<void *>(&FrameworkAddToTick);
    gFrameworkTable[10] = reinterpret_cast<void *>(&FrameworkRemoveFromTick);
    gFrameworkTable[17] = reinterpret_cast<void *>(&FrameworkIsTickEnabled);
    gFrameworkTable[18] = reinterpret_cast<void *>(&FrameworkToggleTick);
    gFrameworkTable[23] = reinterpret_cast<void *>(&FrameworkGetCOMObject);
    gFrameworkTable[31] = gFrameworkTable[32] = reinterpret_cast<void *>(&FrameworkNoStream);
    gCOMTable[1] = gCOMTable[2] = reinterpret_cast<void *>(&StaticCount);
    gCOMTable[3] = reinterpret_cast<void *>(&COMGetClassObject);
    gFramework.vtable = gFrameworkTable;
    gCOM.vtable = gCOMTable;
    ts2_rva_10c9378 = ts2_rva_10c937c = &gFramework;

    auto *director = reinterpret_cast<rz::cGZCOMDirector *>(GetCOMDirector());
    for (const ClassEntry &entry : kClasses) director->AddCls(entry.classId, reinterpret_cast<void *>(entry.factory));
}

template <typename Fn, int Slot, typename... Args> auto Call(void *object, Args... args)
{
    return reinterpret_cast<Fn>((*static_cast<void ***>(object))[Slot])(object, args...);
}

// A new object's cIGZSystemService face, added to the framework and started (Init), as the framework's start-up does.
cIGZSystemService *AddService(void *object, const char *name)
{
    cIGZSystemService *service = nullptr;
    if (!object || !Call<bool(__thiscall *)(void *, uint32_t, void **), 0>(object, cIGZSystemService::kIID,
                                                                            reinterpret_cast<void **>(&service))) {
        std::fprintf(stderr, "render_object: %s has no system service face\n", name);
        std::exit(1);
    }
    if (!FrameworkAddSystemService(&gFramework, nullptr, service) || !service->Init()) {
        std::fprintf(stderr, "render_object: %s did not start\n", name);
        std::exit(1);
    }
    service->SetServiceRunning(true);
    return service;
}

// ---- the resource manager and its segments ----

// One package as a segment of the manager, the way the game's AddPathSegment (0xca4f70) opens one; the manager's slot 29
// appends it to its list (slot 28 would put it first).
cGZPersistDBSegment *OpenPackage(const std::string &path)
{
    auto *file = new cGZDBSegmentPackedFile;
    file->AddRef();
    cGZPersistDBSegment *segment = file;
    cRZString name(path);
    if (!segment->Init() || !segment->SetPath(name) || !segment->Open(true, false)) {
        std::fprintf(stderr, "render_object: cannot open %s\n", path.c_str());
        return nullptr;
    }
    return segment;
}
bool AddPackage(cGZPersistResourceManager &manager, const std::string &path)
{
    cGZPersistDBSegment *segment = OpenPackage(path);
    return segment && manager.AddSegmentToBack(segment) != 0;
}

// ---- the shader scripts ----

// The material parser's files as the game serves them when no loose copy exists (its packed-resource source 0xb3a7c0,
// not ours yet): "packed:/<name>" is the MATSHAD resource (type 0xcd7fe87a) keyed by the name, read from the materials
// package. Includes name their files bare and resolve into the same scheme.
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
    uint32_t Release() override { return --mCount; } // a static: never deleted
    bool AcceptsPath(const char *) override { return true; }
    bool Exists(const char *path) override { return Size(KeyOf(path)) != 0; }
    bool ReadFile(const char *path, nGZCommandParser::FileData *out) override
    {
        const cGZPersistResourceKey key = KeyOf(path);
        uint32_t size = Size(key);
        if (!size) {
            std::fprintf(stderr, "render_object: no shader script %s (%08x %08x %08x %08x)\n", path, unsigned(key.type),
                         unsigned(key.group), unsigned(key.instance), unsigned(key.resource));
            return false;
        }
        out->resize(size + 1);
        if (!mPackage->ReadRecord(key, out->data(), &size)) return false;
        out->resize(size + 1);
        (*out)[size] = 0;
        return true;
    }
    // A bare name is in the directory of the script that includes it ("effects/config" names "effects/particles").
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
        if (dot != std::string::npos) name.resize(dot); // the resource is named without its extension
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

// The shader scripts the game runs at start-up (cTSSGSystem::ReadShaderOptions): config.matShad through the scene-graph
// system's file parser, whose parser is the material parser.
bool ReadShaderScripts(nGZSceneGraph::cSceneGraphSystem *system, const std::string &package)
{
    cGZPersistDBSegment *segment = OpenPackage(package);
    if (!segment) return false;
    static PackedShaderSource source(segment);
    nGZCommandParser::cIFileParser *files = system->GetFileParser();
    files->GetParser()->SetSource(&source);
    files->AddFile("packed:/config.matShad", 5);
    try {
        return files->RunFiles();
    } catch (const nGZCommandParser::cError &error) {
        std::fprintf(stderr, "render_object: shader scripts: %s\n", error.mMessage.c_str());
        return false;
    }
}

// ---- the image ----

bool WriteBmp(const char *path, IDirect3DDevice9 *device)
{
    IDirect3DSurface9 *back = nullptr, *copy = nullptr;
    D3DSURFACE_DESC desc{};
    bool ok = SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) &&
              SUCCEEDED(back->GetDesc(&desc)) &&
              SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM,
                                                            &copy, nullptr)) &&
              SUCCEEDED(device->GetRenderTargetData(back, copy));
    if (ok && desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8) {
        std::fprintf(stderr, "render_object: back buffer format %u is not 32-bit\n", unsigned(desc.Format));
        ok = false;
    }
    D3DLOCKED_RECT locked{}; // locked only for a format it can write, so every lock is unlocked below
    if (ok) ok = SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY));
    if (ok) {
        const uint32_t row = (desc.Width * 3 + 3) & ~3u;
        std::vector<uint8_t> pixels(size_t(row) * desc.Height);
        for (uint32_t y = 0; y < desc.Height; ++y) {
            const auto *src = static_cast<const uint8_t *>(locked.pBits) + size_t(y) * locked.Pitch;
            uint8_t *dst = pixels.data() + size_t(desc.Height - 1 - y) * row; // bottom-up
            for (uint32_t x = 0; x < desc.Width; ++x) std::memcpy(dst + x * 3, src + x * 4, 3);
        }
        BITMAPFILEHEADER file{};
        BITMAPINFOHEADER info{};
        file.bfType = 0x4d42;
        file.bfOffBits = sizeof(file) + sizeof(info);
        file.bfSize = file.bfOffBits + uint32_t(pixels.size());
        info.biSize = sizeof(info);
        info.biWidth = LONG(desc.Width);
        info.biHeight = LONG(desc.Height);
        info.biPlanes = 1;
        info.biBitCount = 24;
        info.biSizeImage = uint32_t(pixels.size());
        FILE *out = nullptr;
        ok = fopen_s(&out, path, "wb") == 0 && out != nullptr;
        if (ok) {
            ok = std::fwrite(&file, sizeof(file), 1, out) == 1 && std::fwrite(&info, sizeof(info), 1, out) == 1 &&
                 std::fwrite(pixels.data(), 1, pixels.size(), out) == pixels.size();
            std::fclose(out);
        }
        copy->UnlockRect();
    }
    if (copy) copy->Release();
    if (back) back->Release();
    return ok;
}

// ---- the viewer (cViewerRefNode, through its interface as the thumbnail factory sets it up) ----

// One view over the whole of the device's targets (the viewer has no textures or surfaces of its own), a 20-degree
// perspective, colour and depth cleared.
void SetUpViewer(nGZSceneGraph::cIViewerRefNode *viewer)
{
    viewer->ResizeEntries(1);
    viewer->SetViewport(0, 0.0f, 0.0f, 1.0f, 1.0f);
    viewer->SetPerspective(0, 0.3491f);
    // Glue: a sky-blue backdrop rather than the factory's transparent black, so the image shows the object's outline.
    const nGZSceneGraph::cViewerClearInfo clear{3, {0.25f, 0.5f, 0.75f, 1.0f}, 1.0f, 0};
    viewer->SetClearInfo(&clear);
    // Glue: a fixed camera in place of the factory's framing. The scene is z-up and objects face +y, so the camera
    // stands 8 units out along +y, 1.1 up, turned half a turn about z to look back along -y (the translation, then the
    // rotation as a quaternion x, y, z, w). At the 20-degree view that frames about 2.8 units, a pedestal statue.
    const nGZSceneGraph::cRigidTransform placement{{0.0f, 8.0f, 1.1f, 0.0f, 0.0f, 1.0f, 0.0f}};
    viewer->SetEntryPlacement(0, &placement);
}

// A white light of the given class (ambient or directional) under a light-reference node in the scene, as the thumbnail
// factory lights its scene.
void AddLight(rz::cGZCOMDirector *com, nGZSceneGraph::cISceneNode *scene, uint32_t classId, float intensity)
{
    nGZSceneGraph::cIStandardLight *light = nullptr;
    nGZSceneGraph::cILightRefNode *node = nullptr;
    if (!com->GetClassObject(classId, nGZSceneGraph::cIStandardLight::kIid, reinterpret_cast<void **>(&light)) ||
        !com->GetClassObject(0x253d2018, nGZSceneGraph::cILightRefNode::kIid, reinterpret_cast<void **>(&node))) {
        std::fprintf(stderr, "render_object: cannot create light 0x%08x\n", unsigned(classId));
        return;
    }
    const float white[3] = {1.0f, 1.0f, 1.0f};
    light->SetColor(white);
    light->SetIntensity(intensity);
    node->SetLight(light);
    scene->AddChild(node);
}

// The CRES's own viewer, when it has one (a direct child that answers the viewer interface), as the factory's load asks.
nGZSceneGraph::cIViewerRefNode *FindViewer(nGZSceneGraph::cICompositionTreeNode *root)
{
    for (auto *child = root->GetFirstChild(); child; child = child->GetNextSibling()) {
        void *viewer = nullptr;
        if (child->QueryInterface(kViewerIid, &viewer)) return static_cast<nGZSceneGraph::cIViewerRefNode *>(viewer);
    }
    return nullptr;
}

} // namespace

int main(int argc, char **argv)
{
    if (argc < 2) {
        std::fprintf(stderr, "usage: render_object <Sims3D dir> [cres-name [out.bmp [Materials.package]]]\n");
        return 2;
    }
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string dir = argv[1];
    const char *cresName = argc > 2 ? argv[2] : "sculptureChinaVase_cres";
    const char *outPath = argc > 3 ? argv[3] : "render_object.bmp";
    // The shader scripts' package: the Sims3D directory's own by default. The game runs its newest pack's scripts
    // (EP9's config.matShad clamps a pixel-shader-3 device to the SM2.0 path; the base game's takes that path only for
    // pixel shader 2 exactly), so pass that pack's Materials.package to draw as the game does.
    const std::string materials = argc > 4 ? argv[4] : dir + "\\..\\Materials\\Materials.package";

    // 1. Start-up.
    StandUpFramework();
    AddService(nGZEvent::cEventSystemService::Create(), "the event system");
    AddService(cGZMessageServer2::Create(), "the message server");
    AddService(new cGZPropertyManagerString, "the settings"); // the property manager cTSAppFW adds
    ts2_rva_d9a530 = reinterpret_cast<void *>(&CreateHidden);
    ts2_rva_d9a538 = reinterpret_cast<void *>(&KeepHidden);
    auto *canvas = nGZGraphic4::cCanvasW32::Create();
    AddService(canvas, "the window canvas");
    canvas->SetSize(int32_t(kWidth), int32_t(kHeight));
    if (IsWindowVisible(static_cast<HWND>(canvas->GetHwnd()))) {
        std::fprintf(stderr, "render_object: the window is visible\n");
        return 1;
    }
    // The DX graphic system before the canvas: the canvas's Init listens to it (the game's framework adds every
    // service before it starts any).
    auto *graphics = nGZGraphic4::cGraphicSystemDX::Create();
    AddService(graphics, "the DX graphic system");
    AddService(nGZGraphic4::cGZCanvas::Create(), "the canvas");
    AddService(&gFontSys, "the font system");
    AddService(cGZDrawSystem::Create(), "the draw system");
    AddService(nGZGraphic4::cGZGraphicSystem::Create(), "the graphic system");

    static cGZPersistResourceManager manager;
    manager.AddRef();
    AddService(&manager, "the resource manager");
    // The packages the default object's chain spans (CRES and thumbnail CRES in 05, SHPE and TXTR in 06, GMND in 04,
    // GMDC in 03, TXMT in 02, LIFO in 09); every Objects0*.package so other objects work too, then the shared textures
    // (the environment cube maps reflective materials name).
    for (int i = 0; i <= 10; ++i) {
        char name[32];
        if (i < 10)
            std::snprintf(name, sizeof(name), "\\Objects0%d.package", i);
        else
            std::snprintf(name, sizeof(name), "\\Textures.package");
        const std::string path = dir + name;
        if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES && !AddPackage(manager, path)) return 1;
    }

    auto *sceneGraph = nGZSceneGraph::cSceneGraphSystem::Create();
    AddService(sceneGraph, "the scene-graph system");

    // 2. The device. A windowed device's back buffer takes the window's client size, and the canvas sizes the whole
    // window (frame included), so the client area is set to the image size here (glue: the game sizes its window
    // from the settings).
    {
        const HWND window = static_cast<HWND>(canvas->GetHwnd());
        RECT rect = {0, 0, LONG(kWidth), LONG(kHeight)};
        AdjustWindowRectEx(&rect, DWORD(GetWindowLongW(window, GWL_STYLE)), FALSE,
                           DWORD(GetWindowLongW(window, GWL_EXSTYLE)));
        SetWindowPos(window, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                     SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
    }
    nGZGraphic4::cDeviceDX *device = graphics->GetDevice(0);
    nGZGraphic4::cDeviceSettings settings = device->GetSettings();
    settings.mBackBufferCount = 1;
    if (!device->ApplySettings(&settings) || !device->GetD3DDevice()) {
        std::fprintf(stderr, "render_object: no Direct3D device\n");
        return 1;
    }
    // The shader scripts once the device exists: their caps queries (queryIntegerGraphicsDeviceCap and the boolean
    // one) read the device enumeration's limits, which only a created device fills (cDeviceEnumDX::Refresh); before
    // it every cap reads zero and every material takes the fixed-function path.
    if (!ReadShaderScripts(sceneGraph, materials))
        std::fprintf(stderr, "render_object: the shader scripts did not run\n");

    // 3. The scene.
    auto *com = reinterpret_cast<rz::cGZCOMDirector *>(GetCOMDirector());
    nGZSceneGraph::cISceneNode *scene = nullptr;
    nGZSceneGraph::cITransformNode *transform = nullptr;
    nGZSceneGraph::cIViewerRefNode *viewer = nullptr;
    if (!com->GetClassObject(nGZSceneGraph::cSceneNode::kClassId, kSceneIid, reinterpret_cast<void **>(&scene)) ||
        !com->GetClassObject(0xdca76dbb, kViewerIid, reinterpret_cast<void **>(&viewer)) ||
        !com->GetClassObject(0x65246462, kTransformIid, reinterpret_cast<void **>(&transform))) {
        std::fprintf(stderr, "render_object: cannot create the scene nodes\n");
        return 1;
    }
    scene->AddChild(viewer);
    scene->AddChild(transform);
    SetUpViewer(viewer);
    AddLight(com, scene, 0xc9c81b9b, 0.6f);
    AddLight(com, scene, 0xc9c81ba3, 0.8f);

    // 4. The model.
    StringKeyParser::Result key{};
    StringKeyParser::ParseKey(&key, cresName, kCresType, nullptr);
    std::printf("CRES %s: type 0x%08x group 0x%08x instance 0x%08x resource 0x%08x\n", cresName, unsigned(key.value),
                unsigned(key.id), unsigned(key.hash24), unsigned(key.crc32));
    void *resource = nullptr;
    if (!manager.GetResource(*reinterpret_cast<const cGZPersistResourceKey *>(&key), kCresIid, &resource, 0, 0) ||
        !resource) {
        std::fprintf(stderr, "render_object: no resource for %s\n", cresName);
        return 1;
    }
    nGZSceneGraph::cIResourceNode *model = nullptr;
    static_cast<nGZSceneGraph::cIResourceNode *>(resource)->Clone(1, kCresIid, reinterpret_cast<void **>(&model),
                                                                     nullptr);
    if (!model) {
        std::fprintf(stderr, "render_object: cannot clone %s\n", cresName);
        return 1;
    }
    if (auto *own = FindViewer(model)) { // the CRES carries its camera
        scene->RemoveChild(viewer);
        viewer = own;
        SetUpViewer(viewer);
    }
    const float origin[3] = {0.0f, 0.0f, 0.0f};
    transform->SetTranslation(origin);
    transform->AddChild(model);

    // 5. One frame.
    IDirect3DDevice9 *d3d = device->GetD3DDevice();
    device->BeginScene(); // glue: the game's frame (cDeviceDX's render-scene event) brackets the viewer's render
    viewer->Render();
    device->EndScene();

    // 6. The image.
    if (!WriteBmp(outPath, d3d)) {
        std::fprintf(stderr, "render_object: cannot write %s\n", outPath);
        return 1;
    }
    std::printf("wrote %s (%ux%u)\n", outPath, unsigned(kWidth), unsigned(kHeight));

    // 7. Shut down as the framework would: the scene-graph system empties its managers (the material manager's
    // entries release their shaders, which unregister from the manager's listener sets while those still exist).
    sceneGraph->Shutdown();
    return 0;
}
