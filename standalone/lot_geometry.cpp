// lot_geometry: milestone L's standalone program (docs/roadmap.md, L; docs/subsystems/world-lot.md, "Milestone L").
// Loads one saved lot (by default lot 6) from its package, builds the lot's geometry with the game's
// scene-graph managers (terrain, floors, walls, fences, roofs) and renders one frame of it into a 24-bit BMP, with
// standalone/render_object.cpp's start-up and device and the game's own lights.
//
//   lot_geometry <game dir> <neighbourhood dir> [lot number] [out.bmp]
//     <game dir> holds TSData\Res\Sims3D and TSData\Res\Materials (the base game's, or a pack's for its shader scripts)
//     <neighbourhood dir> a saved neighbourhood (its <name>_Neighborhood.package and Lots\<name>_Lot<n>.package)
//     [lot number] 6 when left out
//   Options, anywhere on the line:
//     --yaw <deg>            turns the camera about the lot's middle (0: off the front edge, along +y; 45: off a
//                            corner, the game's usual three-quarter view)
//     --pitch <deg>          how far down it looks (45)
//     --angles <a>,<b>,...   one picture for each yaw, named <out>-<yaw>.bmp; --diag is --angles 45,135,225,315
//     --walls <up|cutaway|down|roof>, --level <n>
//                            the game's view and level buttons. Either one shows the levels up to <n> (the top one when
//                            left out; a house on a foundation has its ground floor on 1) and, but for "roof", hides
//                            the roofs. The walls below level <n> stay up. With neither the lot is drawn whole: every
//                            level, walls up, roofs on.
//     --cutaway-point <x>,<y>
//                            cuts the walls around a point of the viewed level (in tiles) in place of the selected
//                            Sim's; may be given more than once, and means --walls cutaway
//
// Built from our sources with no game image, as render_object is; the POST_BUILD gate (tools/noimage.py) deletes the exe
// if it ever needs one. The few services that are not reimplemented, or still call the original, are stand-ins:
// lot_geometry_standins.h, lot_geometry_surroundings.h and lot_geometry_catalog.h say which, why, and what a lot would
// look like without them. A class asked for that kClasses has not is named on stderr, and the caller goes on without it.
//
// The path, as the game loads a lot (cTSLoadLotController's states 2 and 7, then the scene-graph system's messages):
//  1. Start-up: render_object's framework, COM director and services, with the game's persist system (cTSPersistSystem,
//     the resource manager the game adds) in place of the plain resource manager, the stand-ins, the world database
//     service (nTSWorld::cWorldDB) and the TS scene-graph system (nTSSG::cTSSGSystem) after the scene-graph system.
//  2. The device, the shader scripts (render_object's).
//  3. The managers: the TS scene-graph system's start-up messages (CreateManagers, SetUpLights) create and start the
//     terrain, floor, wall, fence and roof managers with the rest of the lot's managers.
//  4. The lot: the neighbourhood's package and the lot's as segments of the persist system; the lot's record (cTSLotInfo)
//     read from the neighbourhood, a cTSObjectFileRef bound to the lot's package, and the world database loaded from it.
//  5. The geometry: the scene-graph system's PostLoadLot (the world's size to the managers, terrain and floors rebuilt,
//     the walls loaded, the fences rebuilt), then the world-loaded message.
//  6. The scene manager's scene and viewer with a camera that frames the lot, lit by the lighting manager's outdoor and
//     room lights alone; the view and level buttons, if asked for; then for each picture the scene-graph system's
//     once-a-frame update and one frame between the device's BeginScene and EndScene, the back buffer written as a BMP.
//  7. The summaries: after the load, the world line; after the frame, the scene's nodes, depth and shapes, and a line
//     for each kind of surface (terrain, floors, walls, fences, roofs and their glass, the straight and the curved
//     pools, the rest): its nodes, draw elements, triangles and box. tests/lot_geometry_managers_acceptance.cpp prints
//     the same lines, from the same code (lot_geometry_summary.h), for the original's side and ours on lots 6, 16 and
//     19, so they compare directly.
#include "compgeom/TriangleSet.h"
#include "gz/CommandParser.h"
#include "gz/cCanvasW32.h"
#include "gz/cDeviceDX.h"
#include "gz/cDisplayMonitorW32.h"
#include "gz/cEventSystemService.h"
#include "gz/cBaseParser.h"
#include "gz/cFileParser.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZCanvas.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZDrawFontRenderer.h"
#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZDrawSystem.h"
#include "gz/cGZGraphicSystem.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZPersistBinaryReader.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZFontSys.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cGraphicSystemDX.h"
#include "gz/cSurfaceDX.h"
#include "gz/cPixelFormatIterator.h"
#include "gz/cTextureDX.h"
#include "gz/cVertexArrayDX.h"
#include "gz/cIGZSystemService.h"
#include "misc/ClassesRound4.h" // cGZBufferFontRenderer
#include "numerics/PerlinNoise.h"
#include "rz/RZCOMDllDirectorShape.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZCmdLine.h"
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
#include "sg/cMergedGeometryNode.h"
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
#include "sg/cAnimManager.h"
#include "sg/cAnimResource.h"
#include "sg/cAnimTarget.h"
#include "sg/cChannelStrategy.h"
#include "sg/cChannelStrategyQ.h"
#include "sg/cChannelType.h"
#include "sg/cChoreoHandlerEvent.h"
#include "sg/cCustomAnimTimer2.h"
#include "sg/cCustomStatisticsTraversal.h"
#include "sg/cLooseOctreePartitionNode.h"
#include "sg/cSceneDBAnimSystem.h"
#include "sg/cSceneManager.h"
#include "sg/nTSSGChannelFunction.h"
#include "rz/cRZMessage2Standard.h"
#include "sg/cTSSGSystem.h"
#include "sg/cLightMapManager.h"
#include "sg/cShadowManager.h"
#include "sg/cTerrain.h"
#include "sg/cFloor.h"
#include "sg/cFloorManager.h"
#include "sg/cWallManager.h"
#include "sg/cFenceManager.h"
#include "sg/cPoolManager.h"
#include "sg/cLotSkirt.h"
#include "sg/cRugManager.h"
#include "sg/cCurvedPoolManager.h"
#include "sg/cChoreoHandlerAnim.h"
#include "sg/cChoreoQueue.h"
#include "sg/cDiffusionLightExtension.h"
#include "sg/cTerrainCutoutObjectGeometryNode.h"
#include "sg/cTerrainCutoutObjectManager.h"
#include "sg/cAwningManager.h"
#include "sg/cSeasonManager.h"
#include "sg/cQueryStrategyManager.h"
#include "sg/cLightRigManager.h"
#include "sg/cTerrainSnowManager.h"
#include "sg/cLightingManager.h"
#include "sg/cRoofManager.h"
#include "sg/cLotImposterManager.h"
#include "sg/cVideoBroadcastManager.h"
#include "sg/c3DUIManager.h"
#include "sg/cAlphaSortBuilder.h"
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cCompactorBuilder.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cOptimizedGeometryBuilder.h"
#include "sg/cTangentSpaceBuilder.h"
#include "sg/cExplicitBoundNode.h"
#include "sg/cViewerRefNodeRecursive.h"
#include "sg/cFloorGeometryNode.h"
#include "sg/cFloorThicknessGeometryNode.h"
#include "sg/cWallGeometryNode.h"
#include "sg/cFenceGeometryNode.h"
#include "sg/cPoolGeometryNode.h"
#include "sg/cCurvedPoolGeometryNode.h"
#include "sg/cRugGeometryNode.h"
#include "sg/cAwningGeometryNode.h"
#include "sg/cPointLight.h"
#include "sg/cSpotLight.h"
#include "sg/cEnvironmentCubeLight.h"
#include "sg/cLinearFogLight.h"
#include "sg/cDrawStateLight.h"
#include "sg/cObjectModule.h"
#include "ts/cTSOverlayManager.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSCommonSystem.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSPersistDBRecord.h"
#include "ts/cTSKeyXlate.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSResourceFactoryForIGZSerializable.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cIGZFrameWorkHooks.h"
#include "ifaces/cILotSkirt.h"
#include "ts/cTSPersistSpeculativeLoader.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSResourceFactoryString.h"
#include "ts/cTSStringPool.h"
#include "ts/cTSStringSet.h"
#include "world/cPartitionManager.h"
#include "world/cProxyManager.h"
#include "world/cRoomManager.h"
#include "world/cWorldCurvedPool.h"
#include "world/cWorldDB.h"
#include "world/cWorldOutsideSupport.h"
#include "world/cWorldPool.h"
#include "world/cWorldRoof.h"
#include "world/cWorldTerrain.h"
#include "lot_geometry_catalog.h"
#include "lot_geometry_standins.h"
#include "lot_geometry_summary.h"

#include <windows.h>
#include <d3d9.h>

#include <intrin.h>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <map>
#include <new>
#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

// tests/lot_geometry_managers_acceptance.cpp includes this file for its parts (LOT_GEOMETRY_AS_FIXTURE): all but the
// program's heap and main.

#ifndef LOT_GEOMETRY_AS_FIXTURE
// The language service's cache cell, which the string sets read: the image's own in the test, the program's here (the
// cells the other programs need too are standalone/owned_statics.cpp's).
TS2_OWNED_STATIC(void *, 10f51c8){};

// ---- the program's heap ----

// The display list orders the opaque draws that share a sort key by the addresses of their materials and geometry
// (DrawItemOrder, as the game does), and where two roofs lie in one plane the order picks the pixel's colour. The
// process heap gives small blocks out in a random order, so two runs could differ there. `new` takes its blocks from a
// heap without that front end (one that Windows does not lock never has it, hence the lock here), where the same
// allocations get the same order in every run, and so the same picture.
// The speculative loader's thread frees its start block at a moment that differs between runs. If the main thread could
// take that block again, its later addresses would differ too, so a block freed by another thread is left unused: one
// small block for each thread started, as the loader is asked for nothing on these lots.
// An AddressSanitizer build keeps the library's `new`: ASan can't check the blocks of a private heap.
#ifndef __SANITIZE_ADDRESS__
namespace {

class ProgramHeap {
public:
    void *Allocate(size_t size)
    {
        AcquireSRWLockExclusive(&mLock);
        if (!mHeap) {
            mHeap = HeapCreate(HEAP_NO_SERIALIZE, 0, 0);
            mFirstThread = GetCurrentThreadId(); // the main thread: a constructor allocates before any other starts
        }
        void *block = mHeap ? HeapAlloc(mHeap, 0, size) : nullptr;
        ReleaseSRWLockExclusive(&mLock);
        return block;
    }
    // A block freed off the thread of the first allocation is kept on purpose (above). Reading mFirstThread without the
    // lock is safe: it is written once, before the first block exists, and a thread only has a block to free because
    // another one handed it over.
    void Free(void *block)
    {
        if (!block || GetCurrentThreadId() != mFirstThread) return;
        AcquireSRWLockExclusive(&mLock);
        HeapFree(mHeap, 0, block);
        ReleaseSRWLockExclusive(&mLock);
    }

private:
    SRWLOCK mLock = SRWLOCK_INIT;
    HANDLE mHeap = nullptr;
    DWORD mFirstThread = 0;
};
constinit ProgramHeap gHeap; // ready before any constructor allocates

} // namespace

void *operator new(size_t size)
{
    if (void *block = gHeap.Allocate(size)) return block;
    throw std::bad_alloc();
}
void operator delete(void *block) noexcept { gHeap.Free(block); }
void operator delete(void *block, size_t) noexcept { gHeap.Free(block); }
#endif
#endif

namespace {

constexpr uint32_t kWidth = 512, kHeight = 512; // the render target and window client size
// The TS scene-graph system's start-up steps (DoMessage).
constexpr uint32_t kCreateManagersMessage = 0xcf;
constexpr uint32_t kSetUpLightsMessage = 0xd4; // creates the scene with its viewer, frames and user lights
constexpr uint32_t kWorldLoadedMessage = 0x9a; // from here on it is updated every frame
constexpr uint32_t kFileRefClass = 0x0b54e37d, kFileRefIid = 0xeb54e473; // cTSObjectFileRef (the load controller's)
constexpr uint32_t kPackedFileKind = 1;                                    // SetUpSegment: a .package
constexpr uint32_t kLotInfoIid = 0x6bf97e03;                               // cITSLotInfo
constexpr uint32_t kBindAsLot = 4;                                         // BindFile's flags for a lot's package
constexpr uint32_t kBindAsRecordFile = 0;                                  // ... for a package read as records
constexpr uint32_t kViewerIid = 0x5ca76db6;
constexpr uint32_t kLightRefNodeClass = 0x253d2018;

// The classes the path creates through COM, with their factories, each named by its Create.
using Factory = void *(__cdecl *)();

// The binary reader's class (render_object's).
void *__cdecl NewBinaryReader()
{
    return new (std::nothrow) cGZPersistBinaryReader;
}

// The plain command parser's class.
void *__cdecl NewBaseParser()
{
    return static_cast<cIGZUnknown *>(new nGZCommandParser::cBaseParser);
}

struct ClassEntry {
    uint32_t classId;
    Factory factory;
};

const ClassEntry kClasses[] = {
    // render_object's (the scene graph, the graphics, the material shader's controllers, the lights)
    // ours
    {nGZSceneGraph::cSceneNode::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cSceneNode::Create)},
    {0x65246462, reinterpret_cast<Factory>(&nGZSceneGraph::cTransformNode::Create)},
    {0x2b70a71b, reinterpret_cast<Factory>(&cTSPersistDBRecord::Create)}, // a record held in memory (cTSObjectFileRef)
    {nGZSceneGraph::cResourceNode::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cResourceNode::Create)},
    {0x7ba3838c, reinterpret_cast<Factory>(&nGZSceneGraph::cGeometryNode::Create)},
    {0xac4f8687, reinterpret_cast<Factory>(&nGZSceneGraph::cGeometryDataContainer::Create)},
    {nGZSceneGraph::cCompositionTreeNode::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cCompositionTreeNode::Create)},
    {nGZSceneGraph::cDataListExtension::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cDataListExtension::Create)}, // 0xa990b0
    {nGZSceneGraph::cDataListItem::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cDataListItem::Create)},           // 0xac6d50
    {nGZSceneGraph::cLODLevelsStore::kClassId, reinterpret_cast<Factory>(&nGZSceneGraph::cLODLevelsStore::Create)},
    {nGZCommandParser::cFileParser::kClassId, reinterpret_cast<Factory>(&nGZCommandParser::cFileParser::Create)},
    {0xeaaad987, &NewBaseParser}, // 0xb027e0
    {0x8b3255f9, reinterpret_cast<Factory>(&cGZDrawFontRenderer::Create)}, // 0x8c32a0
    {0x08cda30b, reinterpret_cast<Factory>(&cGZBufferFontRenderer::Create)}, // 0x909fa3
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
    // the lights of the scene and of the thumbnail scene
    {0xc9c81b9b, reinterpret_cast<Factory>(&nGZSceneGraph::cAmbientLight::Create)},     // 0xa47ab0
    {0xc9c81ba3, reinterpret_cast<Factory>(&nGZSceneGraph::cDirectionalLight::Create)}, // 0xa47b10
    {kLightRefNodeClass, reinterpret_cast<Factory>(&nGZSceneGraph::cLightRefNode::Create)},     // 0xa61a80
    // the world database's parts (cWorldDB::Init)
    {nTSWorld::cProxyManager::kClassId, reinterpret_cast<Factory>(&nTSWorld::cProxyManager::Create)}, // 0x81ad10
    {0x4b58975b, reinterpret_cast<Factory>(&nTSWorld::cWorldTerrain::Create)},            // 0x801f90
    {0xab9406aa, reinterpret_cast<Factory>(&nTSWorld::cWorldRoofAdapters::Create)},       // 0x80e5e0
    {0x0c900fdb, reinterpret_cast<Factory>(&nTSWorld::cWorldPoolAdapters::Create)},       // 0x811220
    {0x916da14d, reinterpret_cast<Factory>(&nTSWorld::cWorldCurvedPoolAdapters::Create)}, // 0x812ed0
    {0x6ca2a642, reinterpret_cast<Factory>(&nTSWorld::cPartitionManager::Create)},        // 0x815910
    {nTSWorld::cRoomManager::kClassId, reinterpret_cast<Factory>(&nTSWorld::cRoomManager::Create)}, // 0x80b820
    {nTSWorld::cWorldOutsideSupport::kClassId,
     reinterpret_cast<Factory>(&nTSWorld::cWorldOutsideSupportAdapters::Create)}, // 0x81d980
    // the TS scene-graph system's managers (CreateManagers)
    {0xac22fa8d, reinterpret_cast<Factory>(&cTSOverlayManager::Create)},                         // 0xbdaf50
    {0x896d0177, reinterpret_cast<Factory>(&nTSSG::cLightMapManager::Create)},                   // 0x2c73f0
    {0x0bf9c04f, reinterpret_cast<Factory>(&nTSSG::cShadowManager::Create)},                     // 0x2e7ba0
    {0x6b3a33c7, reinterpret_cast<Factory>(&nTSSG::cTerrain::Create)},                           // 0x295800
    {0xe9945f8d, reinterpret_cast<Factory>(&nTSSG::cFloorManager::Create)},                      // 0x30ef90
    {0xe989cf03, reinterpret_cast<Factory>(&nTSSG::cWallManager::Create)},                       // 0x300c70
    {0xeab6b59e, reinterpret_cast<Factory>(&nTSSG::cFenceManager::Create)},                      // 0x307bb0
    {0xac7486ae, reinterpret_cast<Factory>(&nTSSG::cPoolManager::Create)},                       // 0x30c060
    {0xec439394, reinterpret_cast<Factory>(&nTSSG::cLotSkirt::Create)},                          // 0x2fadd0
    {0xef5e4e99, reinterpret_cast<Factory>(&nTSSG::cRugManager::Create)},                        // 0x319290
    {0xd16de942, reinterpret_cast<Factory>(&nTSSG::cCurvedPoolManager::Create)},                 // 0x32b8d0
    {0x31884107, reinterpret_cast<Factory>(&nTSSG::cTerrainCutoutObjectManager::Create)},        // 0x32ed60
    {0x504d1938, reinterpret_cast<Factory>(&nTSSG::cAwningManager::Create)},                     // 0x334310
    {0xf24e3352, reinterpret_cast<Factory>(&nTSSG::cSeasonManagerAdapters::Create)},             // 0x3362c0
    {0x4988a36a, reinterpret_cast<Factory>(&nTSSG::cQueryStrategyManager::Create)},              // 0x2c1010
    {0x696d3daf, reinterpret_cast<Factory>(&nTSSG::cLightRigManager::Create)},                   // 0x2c2af0
    {0x69512c6d, reinterpret_cast<Factory>(&nTSSG::cSceneManager::Create)},                      // 0x2be660
    {0x5224dfdf, reinterpret_cast<Factory>(&nTSSG::cTerrainSnowManager::Create)},                // 0x31b280
    {0x0b390bf7, reinterpret_cast<Factory>(&nTSSG::cLightingManager::Create)},                   // 0x2d83a0
    {0x2b940c24, reinterpret_cast<Factory>(&nTSSG::cRoofManager::Create)},                       // 0x313030
    {0xafd79c10, reinterpret_cast<Factory>(&nTSSG::cMergedGeometryNode::Create)},                // 0x34fc20
    {0x0bc4a38d, reinterpret_cast<Factory>(&nTSSG::cLotImposterManager::Create)},                // 0x367790
    {0x6c4f4a1a, reinterpret_cast<Factory>(&nTSSG::cVideoBroadcastManager::Create)},             // 0x2ab880
    {0x2c9a6255, reinterpret_cast<Factory>(&nTSSG::c3DUIManager::Create)},                       // 0x37ab30
    {0x8c360cf7, &lotstandins::LotImposterDisplay::Create}, // not image-free yet: its Update still calls 0x19d340
    {0xebfda967, reinterpret_cast<Factory>(&nGZSceneGraph::cLooseOctreePartitionNode::Create)},  // 0xb29820
    {nTSSG::cCustomStatisticsTraversal::kClassId,
     reinterpret_cast<Factory>(&nTSSG::cCustomStatisticsTraversal::Create)}, // 0x2b5990
    // the saved records (the lot's own, in the neighbourhood package)
    {cTSResourceFactoryForIGZSerializable::kClassId, reinterpret_cast<Factory>(&cTSResourceFactoryForIGZSerializable::Create)},
    {cTSResourceFactoryStringSet::kClassId, reinterpret_cast<Factory>(&cTSResourceFactoryStringSet::Create)}, // 0x1eba40
    {cTSResourceFactoryString::kClassId, reinterpret_cast<Factory>(&cTSResourceFactoryString::Create)}, // 0x1eb9e0
    {cTSResourceFactoryStringDescription::kClassId,
     reinterpret_cast<Factory>(&cTSResourceFactoryStringDescription::Create)}, // 0x1eba10
    {cTSLotInfo::kClassId, reinterpret_cast<Factory>(&cTSLotInfo::Create)},         // 0x4c9180
    {cTSBaseLotInfo::kClassId, reinterpret_cast<Factory>(&cTSBaseLotInfo::Create)}, // 0x4c9120
    // the geometry builders
    {nTSSG::cObjectModule::kClsid, reinterpret_cast<Factory>(&nTSSG::cObjectModuleAdapters::Create)}, // 0x289680
    {0xac689a41, reinterpret_cast<Factory>(&nGZSceneGraph::cAlphaSortBuilder::Create)}, // 0xa92550
    {0x1cfeceb8, reinterpret_cast<Factory>(&nGZSceneGraph::cBoundingVolumeBuilder::Create)}, // 0xa85090
    {0xdcdda078, reinterpret_cast<Factory>(&nGZSceneGraph::cCompactorBuilder::Create)}, // 0xa83930
    {0x9bffc10d, reinterpret_cast<Factory>(&nGZSceneGraph::cIndexedMeshBuilder::Create)}, // 0xa7ffa0
    {0x4d87df09, reinterpret_cast<Factory>(&nGZSceneGraph::cOptimizedGeometryBuilder::Create)}, // 0xa93ee0
    {0x5d054225, reinterpret_cast<Factory>(&nGZSceneGraph::cTangentSpaceBuilder::Create)}, // 0xa86bf0
    // the nodes the managers build a lot with
    {nTSSG::cFloor::kClassId, reinterpret_cast<Factory>(&nTSSG::CreateFloor)},                         // 0x2919f0
    {0x5d3a239c, reinterpret_cast<Factory>(&nGZSceneGraph::cExplicitBoundNode::Create)}, // 0xa4bc30
    {0x0c152b8e, reinterpret_cast<Factory>(&nGZSceneGraph::cViewerRefNodeRecursive::Create)}, // 0xa6ac70
    {0x8bcf8334, reinterpret_cast<Factory>(&nTSSG::cFloorGeometryNode::Create)}, // 0x2eefc0
    {0x6c4c96b3, reinterpret_cast<Factory>(&nTSSG::cFloorThicknessGeometryNode::Create)}, // 0x2f3b70
    {0x0b8f0c7b, reinterpret_cast<Factory>(&nTSSG::cWallGeometryNode::Create)}, // 0x33d500
    {0xcc2a8ea9, reinterpret_cast<Factory>(&nTSSG::cFenceGeometryNode::Create)}, // 0x347930
    {0x4f46c335, reinterpret_cast<Factory>(&nTSSG::cPoolGeometryNode::Create)}, // 0x353970
    {0x916df106, reinterpret_cast<Factory>(&nTSSG::cCurvedPoolGeometryNode::Create)}, // 0x329ba0
    {0x2f5e4ee0, reinterpret_cast<Factory>(&nTSSG::cRugGeometryNode::Create)}, // 0x317630
    {0x904d1b6a, reinterpret_cast<Factory>(&nTSSG::cAwningGeometryNode::Create)}, // 0x331fd0
    {0x71883050, reinterpret_cast<Factory>(&nTSSG::cTerrainCutoutObjectGeometryNode::Create)}, // 0x32dfa0
    // the lot's lights, and the roofs' noise
    {0xc9c81ba9, reinterpret_cast<Factory>(&nGZSceneGraph::cPointLight::Create)}, // 0xa47c90
    {0xc9c81bad, reinterpret_cast<Factory>(&nGZSceneGraph::cSpotLight::Create)}, // 0xa47cf0
    {0x6a97042f, reinterpret_cast<Factory>(&nGZSceneGraph::cEnvironmentCubeLight::Create)}, // 0xa47bd0
    {0xac06a66f, reinterpret_cast<Factory>(&nGZSceneGraph::cLinearFogLight::Create)}, // 0xa47c30
    {0xac06a676, reinterpret_cast<Factory>(&nGZSceneGraph::cDrawStateLight::Create)}, // 0xa47b70
    {nTSSG::cDiffusionLightExtension::kClassId, reinterpret_cast<Factory>(&nTSSG::cDiffusionLightExtension::Create)}, // 0x2ea3b0
    {0x9d332114, reinterpret_cast<Factory>(&nGZNumerics::cPerlinNoise::Create)}, // 0x98c450
    // its procedural animations
    {0x5afeef66, reinterpret_cast<Factory>(&nGZSceneDBAnim::cAnimManager::Create)},
    {0xfb00791d, reinterpret_cast<Factory>(&nGZSceneDBAnim::cAnimResource::Create)},
    {0xa9de45ba, reinterpret_cast<Factory>(&nGZSceneDBAnim::cAnimTarget::Create)},
    {0x1b115b24, reinterpret_cast<Factory>(&nGZSceneDBAnim::cChannelTypeQ::InstanceUnknown)},
    {nGZSceneDBAnim::cChannelStrategy::kClassId, &nGZSceneDBAnim::cChannelStrategy::InstanceUnknown},   // 0x9de110
    {nGZSceneDBAnim::cChannelStrategyQ::kClassId, &nGZSceneDBAnim::cChannelStrategyQ::InstanceUnknown}, // 0x9e0580
    // the viewer's animation queue
    {nGZSceneDBAnim::cChoreoQueue::kClassId, reinterpret_cast<Factory>(&nGZSceneDBAnim::cChoreoQueue::Create)}, // 0x9d3030
    {nGZSceneDBAnim::cChoreoHandlerAnim::kClassId,
     reinterpret_cast<Factory>(&nGZSceneDBAnim::cChoreoHandlerAnim::Create)}, // 0xa234d0
    {nGZSceneDBAnim::cChoreoHandlerEvent::kClassId, &nGZSceneDBAnim::cChoreoHandlerEvent::Create}, // 0xa24aa0
    {0xcc3504e1, reinterpret_cast<Factory>(&nTSSG::cSharedChannelFunction::Create)},
    {0xea675064, reinterpret_cast<Factory>(&nTSSG::cCustomAnimTimer2::Create)},
    // the persist system's string pool, its loader that reads ahead (on a thread) and object file references
    {cITSStringPool::kClassId, reinterpret_cast<Factory>(&cTSStringPool::Create)},              // 0xcd9000
    {SpecLoader::kClassId, reinterpret_cast<Factory>(&cTSPersistSpeculativeLoader::Create)}, // 0x1f7ba0
    {kFileRefClass, reinterpret_cast<Factory>(&cTSObjectFileRef::Create)}, // 0x1f2a00
};

// ---- the framework (cIGZFrameWork as the path uses it) ----

struct StandIn {
    void **vtable;
};

// Every slot the path does not use stops the program, naming the table and the slot.
template <char Table, int Slot> void __fastcall Unexpected(void *, void *)
{
    std::fprintf(stderr, "lot_geometry: an unexpected %s call, slot %d (from exe offset 0x%08x)\n",
                 Table == 'F' ? "framework" : "COM", Slot,
                 unsigned(reinterpret_cast<uintptr_t>(_ReturnAddress()) -
                          reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr)) + 0x400000));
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
// back. No font is loaded, so the rest of the font system is not stood up. The one font a lot's render looks for is the
// missing texture's (DrawMissingTextureName, which names the texture in "Lucida Console"): it is answered as the game
// answers for a font it has not got, and the picture then goes without the name.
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

    // Text: only FindFont is asked for by a render, and only for the missing texture's name. Null for that family, as
    // the game's answers with no font loaded, and the texture goes without its name. Only the family name is looked at,
    // not the group, size or style. The game's (0x91025c, src/gz/cGZFontSys.size.cpp:355) scores its loaded fonts and
    // falls back on the nearest when none has the name. Any other family stops the program: cTextureTextUpdateStrategy
    // uses the font it asks for without looking.
    bool SetEncoding(uint32_t) override { return Unasked("SetEncoding"); }
    void SetQuality(uint32_t) override { Unasked("SetQuality"); }
    void SetSizeRange(uint32_t, uint32_t, const cIGZString *) override { Unasked("SetSizeRange"); }
    cIGZFont *GetFontByGroup(uint32_t, uint32_t, uint32_t, uint32_t, bool) override { return Unasked("GetFontByGroup"); }
    cIGZFont *LoadFont(const cIGZString *, uint32_t, uint32_t, bool) override { return Unasked("LoadFont"); }
    cIGZFont *FindFont(const cIGZString *family, uint32_t, uint32_t, uint32_t, bool) override
    {
        if (!family || std::strcmp(family->ToChar(), "Lucida Console") != 0) return Unasked("FindFont");
        return nullptr;
    }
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
        std::fprintf(stderr, "lot_geometry: an unexpected font system call, %s\n", what);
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
// The start-up and shutdown steps the hooks wait for are the game's message loop's: this program calls what it needs.
bool __fastcall FrameworkAddHook(StandIn *, void *, ifaces::cIGZFrameWorkHooks *) { return true; }
bool __fastcall FrameworkRemoveHook(StandIn *, void *, ifaces::cIGZFrameWorkHooks *) { return true; }
uint8_t __fastcall FrameworkIsTickEnabled(StandIn *, void *) { return 0; } // no tick loop: the canvas paints nothing
void __fastcall FrameworkToggleTick(StandIn *, void *, uint32_t) {} // the canvas pauses and resumes a loop there is not
// The game's own switches (asset server, ini contexts, -noshaders): none are given.
cIGZCmdLine *__fastcall FrameworkCommandLine(StandIn *, void *)
{
    static cRZCmdLine empty;
    return &empty;
}
void *__fastcall FrameworkGetCOMObject(StandIn *, void *) { return &gCOM; }
lotstandins::AppCommon gAppCommon;
void *__fastcall FrameworkApplication(StandIn *, void *) { return &gAppCommon; }
// No standard streams: a report goes to the debugger (and to RZSTD_OUTPUT_FILE_PATH when it is set).
void *__fastcall FrameworkNoStream(StandIn *, void *) { return nullptr; }

uint32_t __fastcall COMGetClassObject(StandIn *, void *, uint32_t classId, uint32_t iid, void **ppv)
{
    const bool made = reinterpret_cast<rz::cGZCOMDirector *>(GetCOMDirector())->GetClassObject(classId, iid, ppv);
    // A class the path wants and kClasses has not: say which, once, as most callers do not check.
    static std::set<uint32_t> sMissing;
    if (!made && sMissing.insert(classId).second)
        std::fprintf(stderr, "lot_geometry: no class 0x%08x (interface 0x%08x)\n", classId, iid);
    return made;
}

// The canvas's CreateWindowEx and ShowWindow: it creates its window visible and shows it again; here it stays hidden.
HWND WINAPI CreateHidden(DWORD exStyle, const char *className, const char *title, DWORD style, int x, int y, int width,
                         int height, HWND parent, HMENU menu, HINSTANCE instance, void *param)
{
    return CreateWindowExA(exStyle, className, title, style & ~WS_VISIBLE, x, y, width, height, parent, menu, instance,
                           param);
}
BOOL WINAPI KeepHidden(HWND window, int) { return ShowWindow(window, SW_HIDE); }

// The window's client area, and with it the back buffer, as large as the picture.
void FitWindow(HWND window)
{
    RECT rect = {0, 0, LONG(kWidth), LONG(kHeight)};
    AdjustWindowRectEx(&rect, DWORD(GetWindowLongW(window, GWL_STYLE)), FALSE,
                       DWORD(GetWindowLongW(window, GWL_EXSTYLE)));
    SetWindowPos(window, nullptr, 0, 0, rect.right - rect.left, rect.bottom - rect.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}

void FillFrameworkTables()
{
    FillUnexpected<'F'>(gFrameworkTable, std::make_index_sequence<std::size(gFrameworkTable)>());
    FillUnexpected<'C'>(gCOMTable, std::make_index_sequence<std::size(gCOMTable)>());
    gFrameworkTable[0] = reinterpret_cast<void *>(&FrameworkQueryInterface);
    gFrameworkTable[1] = gFrameworkTable[2] = reinterpret_cast<void *>(&StaticCount);
    gFrameworkTable[3] = reinterpret_cast<void *>(&FrameworkAddSystemService);
    gFrameworkTable[5] = reinterpret_cast<void *>(&FrameworkGetSystemService);
    gFrameworkTable[7] = reinterpret_cast<void *>(&FrameworkAddHook);
    gFrameworkTable[8] = reinterpret_cast<void *>(&FrameworkRemoveHook);
    gFrameworkTable[9] = reinterpret_cast<void *>(&FrameworkAddToTick);
    gFrameworkTable[10] = reinterpret_cast<void *>(&FrameworkRemoveFromTick);
    gFrameworkTable[17] = reinterpret_cast<void *>(&FrameworkIsTickEnabled);
    gFrameworkTable[18] = reinterpret_cast<void *>(&FrameworkToggleTick);
    gFrameworkTable[21] = reinterpret_cast<void *>(&FrameworkCommandLine);
    gFrameworkTable[23] = reinterpret_cast<void *>(&FrameworkGetCOMObject);
    gFrameworkTable[37] = reinterpret_cast<void *>(&FrameworkApplication);
    gFrameworkTable[31] = gFrameworkTable[32] = reinterpret_cast<void *>(&FrameworkNoStream);
    gCOMTable[1] = gCOMTable[2] = reinterpret_cast<void *>(&StaticCount);
    gCOMTable[3] = reinterpret_cast<void *>(&COMGetClassObject);
    gFramework.vtable = gFrameworkTable;
    gCOM.vtable = gCOMTable;
}

void StandUpFramework()
{
    FillFrameworkTables();
    ts2_rva_10c9378 = ts2_rva_10c937c = &gFramework;

    auto *director = reinterpret_cast<rz::cGZCOMDirector *>(GetCOMDirector());
    for (const ClassEntry &entry : kClasses) director->AddCls(entry.classId, reinterpret_cast<void *>(entry.factory));
}

template <typename Fn, int Slot, typename... Args> auto Call(void *object, Args... args)
{
    return reinterpret_cast<Fn>((*static_cast<void ***>(object))[Slot])(object, args...);
}

// A service added to the framework and started (Init), as the framework's start-up does.
void StartService(cIGZSystemService *service, const char *name)
{
    if (!FrameworkAddSystemService(&gFramework, nullptr, service) || !service->Init()) {
        std::fprintf(stderr, "lot_geometry: %s did not start\n", name);
        std::exit(1);
    }
    service->SetServiceRunning(true);
}

// The same for a new object that gives its cIGZSystemService face when asked.
void AddService(void *object, const char *name)
{
    cIGZSystemService *service = nullptr;
    if (!object || !Call<bool(__thiscall *)(void *, uint32_t, void **), 0>(object, cIGZSystemService::kIID,
                                                                            reinterpret_cast<void **>(&service))) {
        std::fprintf(stderr, "lot_geometry: %s has no system service face\n", name);
        std::exit(1);
    }
    StartService(service, name);
}

// ---- the resource manager and its segments ----

// One package opened as the persist system's AddPackageFile (0x1e3180) opens one: the game's own segment, in the group of
// its file name, with the key rules that move its "own group" records there. Opened here for reading only, so that
// nothing can write to the game or to the save.
cGZPersistDBSegment *OpenPackage(cTSPersistSystem &persist, const std::string &path)
{
    auto *file = new cTSPersistDBSegmentPackedFile;
    file->AddRef();
    cGZPersistDBSegment *segment = file;
    const size_t nameStart = path.find_last_of("\\/") + 1;
    cRZString fullPath(path), name(path.substr(nameStart, path.rfind('.') - nameStart));
    rzstring::LowerCase(name);
    persist.SetUpSegment(&fullPath, &name, 0, kPackedFileKind, segment);
    InstallSegmentKeyTranslations(static_cast<cITSPersistDBSegment *>(file));
    if (!segment->Init() || !segment->Open(true, false)) {
        std::fprintf(stderr, "lot_geometry: cannot open %s\n", path.c_str());
        return nullptr;
    }
    return segment;
}

// ... and put first in the manager's list: it takes a record from the first segment that has it, so a newer product's
// replaces an older one's.
bool AddPackage(cTSPersistSystem &persist, const std::string &path)
{
    cGZPersistDBSegment *segment = OpenPackage(persist, path);
    if (!segment || !persist.AddSegmentToFront(segment)) return false;
    segment->AutoOpen(true, false); // adding it allowed a reopening for writing
    return true;
}

// Every package of a folder (which ends with a separator), by name.
bool AddPackagesIn(cTSPersistSystem &persist, const std::string &folder)
{
    std::vector<std::string> names;
    WIN32_FIND_DATAA found;
    const HANDLE search = FindFirstFileA((folder + "*.package").c_str(), &found);
    if (search == INVALID_HANDLE_VALUE) return true;
    do names.push_back(found.cFileName);
    while (FindNextFileA(search, &found));
    FindClose(search);
    std::sort(names.begin(), names.end());
    for (const std::string &name : names)
        if (!AddPackage(persist, folder + name)) return false;
    return true;
}

// The products that come as resources (property sets, Res\Catalog\Patterns) instead of script entries.
void ReadPackagedProducts(cTSPersistSystem &persist, lotcatalog::ScriptCatalog &catalogue)
{
    for (const uint32_t type : lotcatalog::ScriptCatalog::kPackagedTypes) {
        cIGZPersistResourceKeyList keys;
        persist.GetResourceKeyListOfType(&keys, type);
        for (const cGZPersistResourceKey &key : keys) {
            cIGZPersistDBSegment *segment = nullptr;
            if (!persist.FindSegmentWithKey(key, &segment) || !segment) continue;
            uint32_t size = segment->GetRecordSize(key);
            std::string record(size == 0xffffffffu ? 0 : size, '\0');
            if (!record.empty() && segment->ReadRecord(key, record.data(), &size)) catalogue.ReadPackagedProduct(record);
            segment->Release();
        }
    }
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
    uint32_t Release() override
    {
        const uint32_t left = --mCount;
        if (!left) delete this;
        return left;
    }
    bool AcceptsPath(const char *) override { return true; }
    bool Exists(const char *path) override { return Size(KeyOf(path)) != 0; }
    bool ReadFile(const char *path, nGZCommandParser::FileData *out) override
    {
        const cGZPersistResourceKey key = KeyOf(path);
        uint32_t size = Size(key);
        if (!size) {
            std::fprintf(stderr, "lot_geometry: no shader script %s (%08x %08x %08x %08x)\n", path, unsigned(key.type),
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
bool ReadShaderScripts(nGZSceneGraph::cISceneGraphSystemPrivate *system, cTSPersistSystem &persist,
                       const std::string &package)
{
    cGZPersistDBSegment *segment = OpenPackage(persist, package);
    if (!segment) return false;
    nGZCommandParser::cIFileParser *files = system->GetFileParser();
    files->GetParser()->SetSource(new PackedShaderSource(segment)); // counted: the parser's reference is the only one
    files->AddFile("packed:/config.matShad", 5);
    try {
        return files->RunFiles();
    } catch (const nGZCommandParser::cError &error) {
        std::fprintf(stderr, "lot_geometry: shader scripts: %s\n", error.mMessage.c_str());
        return false;
    }
}

// ---- the image ----

// The back buffer, top row first, as X8R8G8B8 with the unused byte cleared.
struct Picture {
    uint32_t width = 0, height = 0;
    std::vector<uint32_t> pixels;
};

bool ReadBackBuffer(IDirect3DDevice9 *device, Picture &picture)
{
    IDirect3DSurface9 *back = nullptr, *copy = nullptr;
    D3DSURFACE_DESC desc{};
    bool ok = SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &back)) &&
              SUCCEEDED(back->GetDesc(&desc)) &&
              SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM,
                                                            &copy, nullptr)) &&
              SUCCEEDED(device->GetRenderTargetData(back, copy));
    if (ok && desc.Format != D3DFMT_X8R8G8B8 && desc.Format != D3DFMT_A8R8G8B8) {
        std::fprintf(stderr, "lot_geometry: back buffer format %u is not 32-bit\n", unsigned(desc.Format));
        ok = false;
    }
    D3DLOCKED_RECT locked{}; // locked only for a format it can read, so every lock is unlocked below
    if (ok) ok = SUCCEEDED(copy->LockRect(&locked, nullptr, D3DLOCK_READONLY));
    if (ok) {
        picture = {desc.Width, desc.Height, {}};
        for (uint32_t y = 0; y < desc.Height; ++y) {
            const auto *row = reinterpret_cast<const uint32_t *>(static_cast<const uint8_t *>(locked.pBits) + size_t(y) * locked.Pitch);
            for (uint32_t x = 0; x < desc.Width; ++x) picture.pixels.push_back(row[x] & 0xffffff);
        }
        copy->UnlockRect();
    }
    if (copy) copy->Release();
    if (back) back->Release();
    return ok;
}

bool WriteBmp(const char *path, const Picture &picture)
{
    const uint32_t row = (picture.width * 3 + 3) & ~3u;
    std::vector<uint8_t> bytes(size_t(row) * picture.height);
    for (uint32_t y = 0; y < picture.height; ++y) {
        uint8_t *dst = bytes.data() + size_t(picture.height - 1 - y) * row; // bottom-up
        for (uint32_t x = 0; x < picture.width; ++x)
            std::memcpy(dst + x * 3, &picture.pixels[size_t(y) * picture.width + x], 3);
    }
    BITMAPFILEHEADER file{};
    BITMAPINFOHEADER info{};
    file.bfType = 0x4d42;
    file.bfOffBits = sizeof(file) + sizeof(info);
    file.bfSize = file.bfOffBits + uint32_t(bytes.size());
    info.biSize = sizeof(info);
    info.biWidth = LONG(picture.width);
    info.biHeight = LONG(picture.height);
    info.biPlanes = 1;
    info.biBitCount = 24;
    info.biSizeImage = uint32_t(bytes.size());
    FILE *out = nullptr;
    if (fopen_s(&out, path, "wb") != 0 || !out) return false;
    const bool ok = std::fwrite(&file, sizeof(file), 1, out) == 1 && std::fwrite(&info, sizeof(info), 1, out) == 1 &&
                    std::fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size();
    std::fclose(out);
    return ok;
}

// ---- the viewer (cViewerRefNode, through its interface) ----

struct Camera {
    float yaw = 0.0f, pitch = 45.0f; // degrees
};

// One view over the whole of the device's targets (the viewer has no textures or surfaces of its own), a 20-degree
// perspective, colour and depth cleared to a sky blue so the lot's outline shows.
void SetUpViewer(nGZSceneGraph::cIViewerRefNode *viewer)
{
    viewer->ResizeEntries(1);
    viewer->SetViewport(0, 0.0f, 0.0f, 1.0f, 1.0f);
    viewer->SetPerspective(0, 0.3491f);
    const nGZSceneGraph::cViewerClearInfo clear{3, {0.25f, 0.5f, 0.75f, 1.0f}, 1.0f, 0};
    viewer->SetClearInfo(&clear);
}

// The camera looks at the lot's middle from far enough out that the 20 degrees hold the lot's longer side. The scene is
// z-up and an unturned camera looks along +y: it is turned down about x by the pitch, then about z by the yaw.
void PlaceCamera(nGZSceneGraph::cIViewerRefNode *viewer, const Camera &camera, float lotWidth, float lotHeight)
{
    constexpr double kRadians = 3.14159265358979323846 / 180.0;
    const double yaw = camera.yaw * kRadians, pitch = camera.pitch * kRadians;
    // 2.2 lot sides back and 2.2 up at 45 degrees, and as far away at any other pitch. Seen from a corner the lot is
    // wider than from its edge, by the corner's share of each side.
    const double across = std::fabs(std::cos(yaw)) * lotWidth + std::fabs(std::sin(yaw)) * lotHeight;
    const double reach = (std::max)(across, double((std::max)(lotWidth, lotHeight))) * 2.2;
    const double distance = reach * std::sqrt(2.0);
    viewer->SetNearFar(0, 1.0f, float(reach * 3.0));

    const double back = distance * std::cos(pitch);
    const double sinHalfPitch = -std::sin(pitch * 0.5), cosHalfPitch = std::cos(pitch * 0.5);
    const double sinHalfYaw = std::sin(yaw * 0.5), cosHalfYaw = std::cos(yaw * 0.5);
    const nGZSceneGraph::cRigidTransform placement{
        {float(lotWidth * 0.5 + back * std::sin(yaw)), float(lotHeight * 0.5 - back * std::cos(yaw)),
         float(distance * std::sin(pitch)), float(sinHalfPitch * cosHalfYaw), float(sinHalfPitch * sinHalfYaw),
         float(cosHalfPitch * sinHalfYaw), float(cosHalfPitch * cosHalfYaw)}};
    viewer->SetEntryPlacement(0, &placement);
}

// ---- the world summary ----

// The loaded world's line: the walk and hash of standalone/lot_geometry_summary.h, which
// tests/lot_geometry_acceptance.cpp prints from both sides, so the two lines compare directly.
void PrintWorldSummary(int32_t lotNumber, nTSWorld::cIWorldDB *world)
{
    const lotgeom::WorldSummary s = lotgeom::WalkWorld(world, [](uint32_t) {});
    std::printf("lot geometry summary: lot %u world %ux%u levels %u floors %u hash %08x\n", unsigned(lotNumber),
                s.width, s.height, s.levels, s.floors, s.hash);
}

// A command parser with only its built-in commands, for the systems that define theirs in one.
nGZCommandParser::cIBaseParser *NewParser()
{
    auto *parser = new nGZCommandParser::cBaseParser;
    parser->AddRef();
    parser->Initialise(false);
    return parser;
}

// ---- the command line ----

struct Options {
    std::vector<const char *> positional;
    Camera camera;
    std::vector<float> angles; // one picture for each; none: one at the camera's yaw
    bool pressButtons = false; // --walls, --level or --cutaway-point
    lotstandins::WallView walls = lotstandins::WallView::kUp;
    std::optional<int32_t> level; // the top one when not given
    std::vector<std::pair<float, float>> cutawayPoints;
};

// "<a>,<b>,...": whole numbers or decimals, nothing else.
bool ParseNumbers(const char *text, std::vector<float> *out)
{
    for (;;) {
        char *end = nullptr;
        const float value = std::strtof(text, &end);
        if (end == text || !std::isfinite(value)) return false;
        out->push_back(value);
        if (*end == 0) return true;
        if (*end != ',') return false;
        text = end + 1;
    }
}

bool ParseWalls(const std::string &name, lotstandins::WallView *out)
{
    using lotstandins::WallView;
    if (name == "up") *out = WallView::kUp;
    else if (name == "cutaway") *out = WallView::kCutaway;
    else if (name == "down") *out = WallView::kDown;
    else if (name == "roof") *out = WallView::kRoofs;
    else return false;
    return true;
}

bool ParseOptions(int argc, char **argv, Options *out)
{
    for (int i = 1; i < argc; ++i) {
        const std::string name = argv[i];
        if (name.compare(0, 2, "--") != 0) {
            out->positional.push_back(argv[i]);
            continue;
        }
        if (name == "--diag") {
            out->angles = {45.0f, 135.0f, 225.0f, 315.0f};
            continue;
        }
        const char *const value = ++i < argc ? argv[i] : "";
        std::vector<float> numbers;
        if (name == "--walls") {
            if (!ParseWalls(value, &out->walls)) return false;
            out->pressButtons = true;
            continue;
        }
        if (!ParseNumbers(value, &numbers)) return false;
        if (name == "--angles") {
            out->angles = numbers;
        } else if (name == "--yaw" && numbers.size() == 1) {
            out->camera.yaw = numbers[0];
        } else if (name == "--pitch" && numbers.size() == 1 && numbers[0] > 0.0f && numbers[0] <= 90.0f) {
            out->camera.pitch = numbers[0];
        } else if (name == "--level" && numbers.size() == 1 && numbers[0] == std::floor(numbers[0])) {
            out->level = static_cast<int32_t>(numbers[0]);
            out->pressButtons = true;
        } else if (name == "--cutaway-point" && numbers.size() == 2) {
            out->cutawayPoints.emplace_back(numbers[0], numbers[1]);
            out->walls = lotstandins::WallView::kCutaway;
            out->pressButtons = true;
        } else {
            return false;
        }
    }
    return out->positional.size() >= 2 && out->positional.size() <= 4;
}

// "lot.bmp" and 45 give "lot-45.bmp".
std::string AnglePath(const std::string &path, float yaw)
{
    char suffix[32];
    std::snprintf(suffix, sizeof(suffix), "-%g", yaw);
    const size_t dot = path.rfind('.');
    const bool hasExtension = dot != std::string::npos && path.find_first_of("\\/", dot) == std::string::npos;
    return hasExtension ? path.substr(0, dot) + suffix + path.substr(dot) : path + suffix;
}

// One of the steps the game's message server delivers to the TS scene-graph system.
void Tell(nTSSG::cTSSGSystem &system, uint32_t step)
{
    auto *message = new cRZMessage2Standard; // counted: its receivers take and release references
    message->AddRef();
    message->SetType(step);
    system.DoMessage(static_cast<cIGZMessage2 *>(message));
    message->Release();
}

// What cTSMainToolbar's level and view buttons do to the scene (SetLevel 0x620c7e, SetView 0x621ba2), from a lot that
// has just opened: the levels above the viewed one hidden, the roofs shown only by the last view, and each level's
// walls, fences and awnings told how they stand. The levels below the viewed one keep their walls up.
bool PressViewButtons(lotstandins::MainToolbar &toolbar, nTSSG::cTSSGSystem &system, nTSWorld::cIWorldDB *world,
                      const Options &options)
{
    using lotstandins::WallView;
    constexpr uint32_t kLevelViewChanged = 0xcb46c21d; // the level, walls standing, the view, the viewed level
    auto *const scenes = static_cast<nTSSG::cISceneManager *>(system.GetSceneManager());
    const int32_t first = scenes->FirstFrame(), last = scenes->LastFrame();
    const int32_t viewed = options.level.value_or(last);
    if (viewed < first || viewed > last) {
        std::fprintf(stderr, "lot_geometry: no level %d: the lot has %d to %d\n", int(viewed), int(first), int(last));
        return false;
    }
    toolbar.Show(viewed, options.walls);
    for (int32_t level = first; level <= last; ++level) scenes->SetFrameFlag(level, level <= viewed);

    const bool roofs = options.walls == WallView::kRoofs;
    static_cast<nTSWorld::cIWorldRoof *>(world->GetRoofs())->SetVisible(roofs);

    auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
    for (int32_t level = first; level <= viewed; ++level) {
        auto *const message = new cRZMessage2Standard;
        message->AddRef();
        message->SetType(kLevelViewChanged);
        message->SetData1(uint32_t(level));
        message->SetData2(level < viewed || options.walls != WallView::kDown);
        message->SetData3(uint32_t(options.walls));
        message->SetData4(uint32_t(viewed));
        server->MessageSend(static_cast<cIGZMessage2 *>(message));
        message->Release();
    }
    static_cast<nTSSG::cIFloorManager *>(system.GetFloorManager())->ShowActiveLevel(viewed);

    // The game cuts around the selected Sim; here there is none, so only around the points asked for (when in cutaway view).
    if (options.walls == WallView::kCutaway && !options.cutawayPoints.empty()) {
        auto *const walls = static_cast<nTSSG::cIWallManager *>(system.GetWallManager());
        for (const auto &[x, y] : options.cutawayPoints) {
            const nTSWorld::WorldPoint point{x, y, viewed};
            walls->AddCutawayPoint(&point);
        }
        walls->SetUseCutawayPoints(true);
    }
    return true;
}

} // namespace

#ifndef LOT_GEOMETRY_AS_FIXTURE
int main(int argc, char **argv)
{
    Options options;
    if (!ParseOptions(argc, argv, &options)) {
        std::fprintf(stderr, "usage: lot_geometry <game dir> <neighbourhood dir> [lot number] [out.bmp]\n"
                             "         [--yaw <deg>] [--pitch <deg>] [--diag | --angles <deg>,<deg>,...]\n"
                             "         [--walls <up|cutaway|down|roof>] [--level <n>] [--cutaway-point <x>,<y>]...\n");
        return 2;
    }
    const std::vector<const char *> &arguments = options.positional;
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    const std::string game = arguments[0];
    std::string neighbourhoodDir = arguments[1];
    while (!neighbourhoodDir.empty() && (neighbourhoodDir.back() == '\\' || neighbourhoodDir.back() == '/'))
        neighbourhoodDir.pop_back();
    const int32_t lotNumber = arguments.size() > 2 ? int32_t(std::strtol(arguments[2], nullptr, 10)) : 6;
    const std::string outPath = arguments.size() > 3 ? arguments[3] : "lot_geometry.bmp";
    const std::string prefix = neighbourhoodDir.substr(neighbourhoodDir.find_last_of("\\/") + 1); // G001
    const std::string neighbourhoodPackage = neighbourhoodDir + "\\" + prefix + "_Neighborhood.package";
    const std::string lotPackage =
        neighbourhoodDir + "\\Lots\\" + prefix + "_Lot" + std::to_string(lotNumber) + ".package";
    static const lotstandins::Products products(game);
    const std::string materials = game + "\\TSData\\Res\\Materials\\Materials.package";

    // 1. Start-up.
    StandUpFramework();
    gAppCommon.SetProducts(&products);
    auto *com = reinterpret_cast<rz::cGZCOMDirector *>(GetCOMDirector());
    AddService(nGZEvent::cEventSystemService::Create(), "the event system");
    AddService(cGZMessageServer2::Create(), "the message server");
    auto *settingsManager = new cGZPropertyManagerString;
    AddService(settingsManager, "the settings");
    // The lot alone: no pictures of its neighbours and none of the neighbourhood's occupants (both on when not given).
    for (const char *name : {"enableLotImpostersInLot", "enableNeighborhoodOccupantsInLot"}) {
        const GZServiceString key(name);
        gz::AnyBoolean off(0);
        static_cast<cIGZPropertySetString *>(settingsManager)->SetProperty(&key, &off);
    }
    ts2_rva_d9a530 = reinterpret_cast<void *>(&CreateHidden);
    ts2_rva_d9a538 = reinterpret_cast<void *>(&KeepHidden);
    auto *canvas = nGZGraphic4::cCanvasW32::Create();
    AddService(canvas, "the window canvas");
    canvas->SetSize(int32_t(kWidth), int32_t(kHeight));
    if (IsWindowVisible(static_cast<HWND>(canvas->GetHwnd()))) {
        std::fprintf(stderr, "lot_geometry: the window is visible\n");
        return 1;
    }
    auto *graphics = nGZGraphic4::cGraphicSystemDX::Create();
    AddService(graphics, "the DX graphic system");
    AddService(nGZGraphic4::cGZCanvas::Create(), "the canvas");
    AddService(&gFontSys, "the font system");
    AddService(cGZDrawSystem::Create(), "the draw system");
    AddService(nGZGraphic4::cGZGraphicSystem::Create(), "the graphic system");

    // The game's persist system is its resource manager: the object packages (render_object's), then the lot's.
    auto *persist = new cTSPersistSystem;
    persist->AddRef();
    AddService(persist, "the persist system");
    // Every return from `main` ends the persist system's loader thread first, as the game does before its services shut
    // down (std::exit and abort skip this). The system's own Shutdown would also save the group map.
    struct EndPersist {
        cTSPersistSystem *persist;
        ~EndPersist() { persist->PreAppShutdown(); }
    } endPersist{persist};
    for (const char *folder : {"Res\\Sims3D\\", "Res\\3D\\", "Res\\Catalog\\Patterns\\", "Res\\Catalog\\Materials\\"})
        for (const std::string &path : products.Find(folder))
            if (!AddPackagesIn(*persist, path)) return 1;
    if (!AddPackage(*persist, neighbourhoodPackage) || !AddPackage(*persist, lotPackage)) return 1;

    auto *sceneGraph = nGZSceneGraph::cSceneGraphSystem::Create();
    AddService(sceneGraph, "the scene-graph system");
    AddService(nGZSceneDBAnim::cSceneDBAnimSystem::Create(), "the animation system");

    // The world database's Init fetches the catalogue from the globals.
    static lotcatalog::ScriptCatalog catalogue;
    static lotstandins::ConfigurationChangeManager configuration;
    static lotstandins::GameStateController gameState;
    static lotstandins::NeighborhoodInfo neighbourhoodInfo;
    static lotstandins::Neighborhood neighbourhood(&neighbourhoodInfo);
    static lotstandins::ObjectTable objects;
    static lotstandins::Simulator simulator;
    for (const std::string &scripts : products.Find("Res\\Catalog\\Scripts\\")) catalogue.ReadScripts(scripts);
    ReadPackagedProducts(*persist, catalogue);
    auto *globals = new lotstandins::LotGlobals(&catalogue, &configuration, &gameState, &neighbourhood, &objects,
                                                &simulator);
    AddService(static_cast<cITSGlobals *>(globals), "the globals");

    static lotstandins::CameraControllers cameras;
    auto *effects = new lotstandins::EffectsManager(NewParser());
    effects->AddRef();
    AddService(static_cast<cITSCommonSystem *>(new lotstandins::CommonSystem(&cameras, effects)), "the common system");
    auto *toolbar = new lotstandins::MainToolbar;
    AddService(static_cast<cITSMainToolbar *>(toolbar), "the toolbar");
    AddService(static_cast<cITSUIPaintingService *>(new lotstandins::PaintingService), "the painting service");
    AddService(static_cast<cITSCheatSystem *>(new lotstandins::CheatSystem(NewParser())), "the cheat system");

    auto *world = new nTSWorld::cWorldDB;
    AddService(world, "the world database");
    auto *tsSceneGraph = new nTSSG::cTSSGSystem;
    StartService(tsSceneGraph, "the TS scene-graph system"); // it answers no query for the face

    // 2. The device and the shader scripts (render_object's).
    FitWindow(static_cast<HWND>(canvas->GetHwnd()));
    nGZGraphic4::cDeviceDX *device = graphics->GetDevice(0);
    nGZGraphic4::cDeviceSettings settings = device->GetSettings();
    settings.mBackBufferCount = 1;
    if (!device->ApplySettings(&settings) || !device->GetD3DDevice()) {
        std::fprintf(stderr, "lot_geometry: no Direct3D device\n");
        return 1;
    }
    // The material scripts ask tsIsDay and tsIsLightMaterial, which the game's common system teaches the parser.
    common_system::RegisterExpressionFunctions();
    if (!ReadShaderScripts(sceneGraph, *persist, materials)) {
        std::fprintf(stderr, "lot_geometry: the shader scripts did not run\n");
        return 1;
    }

    // 3. The managers and the scene: the start-up steps the game's message server delivers to the TS scene-graph
    // system.
    Tell(*tsSceneGraph, kCreateManagersMessage);
    Tell(*tsSceneGraph, kSetUpLightsMessage);
    // The scene graph's keeper of object nodes, which the simulator's start-up makes and hands over. No object is
    // loaded.
    nTSSG::cIObjectModule *objectModule = nullptr;
    if (!com->GetClassObject(nTSSG::cObjectModule::kClsid, nTSSG::cIObjectModule::kIid,
                             reinterpret_cast<void **>(&objectModule))) {
        std::fprintf(stderr, "lot_geometry: no object module\n");
        return 1;
    }
    objectModule->Register();
    tsSceneGraph->SetUnidentifiedC0(objectModule);

    // 4. The lot.
    auto newFileRef = [com]() -> cITSObjectFileRef * {
        cITSObjectFileRef *ref = nullptr;
        if (!com->GetClassObject(kFileRefClass, kFileRefIid, reinterpret_cast<void **>(&ref))) return nullptr;
        return ref;
    };
    cITSObjectFileRef *neighbourhoodRef = newFileRef();
    cITSObjectFileRef *fileRef = newFileRef();
    if (!neighbourhoodRef || !fileRef) {
        std::fprintf(stderr, "lot_geometry: no object file reference\n");
        return 1;
    }
    cRZString neighbourhoodPath(neighbourhoodPackage);
    // As the neighbourhood reads its lots (cTSNeighborhood::LoadLots): the record by its key, then the file's name.
    cITSLotInfo *lotInfo = nullptr;
    if (neighbourhoodRef->BindFile(&neighbourhoodPath, kBindAsRecordFile) != 0 ||
        !persist->GetResource(cGZPersistResourceKey{cTSLotInfo::kClassId, neighbourhoodRef->GetGroup(),
                                                    uint32_t(lotNumber), 0},
                              kLotInfoIid, reinterpret_cast<void **>(&lotInfo), 0, 0) ||
        !lotInfo) {
        std::fprintf(stderr, "lot_geometry: no lot %d in %s\n", int(lotNumber), neighbourhoodPackage.c_str());
        return 1;
    }
    lotInfo->SetNameText(lotPackage.c_str()); // not in the record: cTSNeighborhood::LoadLots sets it
    gameState.SetLotInfo(lotInfo);
    neighbourhood.SetLot(int32_t(lotNumber), lotInfo);
    if (fileRef->BindFile(lotInfo->GetName(), kBindAsLot) != 0) {
        std::fprintf(stderr, "lot_geometry: %s is not a segment\n", lotPackage.c_str());
        return 1;
    }
    if (!world->Load(fileRef, lotInfo)) {
        std::fprintf(stderr, "lot_geometry: the world database did not load\n");
        return 1;
    }
    const int32_t lotWidth = world->GetWidth(), lotHeight = world->GetHeight();
    std::printf("lot %s: %d x %d tiles\n", lotPackage.c_str(), int(lotWidth), int(lotHeight));
    PrintWorldSummary(int32_t(lotNumber), world);

    // 5. The geometry.
    // The skirt (the neighbourhood's ground and roads around the lot) needs the neighbourhood's terrain, which is not
    // loaded.
    static_cast<ifaces::cILotSkirt *>(tsSceneGraph->GetLotSkirt())->SetShown(0);
    tsSceneGraph->PostLoadLot(uint32_t(lotNumber));
    Tell(*tsSceneGraph, kWorldLoadedMessage);

    // 6. The scene and one frame.
    auto *scenes = static_cast<nTSSG::cISceneManager *>(tsSceneGraph->GetSceneManager());
    nGZSceneGraph::cISceneNode *scene = scenes ? scenes->GetScene() : nullptr;
    nGZSceneGraph::cIViewerRefNode *viewer = scenes ? scenes->GetViewer() : nullptr;
    if (!scene || !viewer) {
        std::fprintf(stderr, "lot_geometry: the scene manager has no scene\n");
        return 1;
    }
    SetUpViewer(viewer);
    if (options.pressButtons && !PressViewButtons(*toolbar, *tsSceneGraph, world, options)) {
        sceneGraph->Shutdown();
        return 1;
    }

    IDirect3DDevice9 *d3d = device->GetD3DDevice();
    struct Shot {
        Camera camera;
        std::string path;
    };
    std::vector<Shot> shots;
    for (const float yaw : options.angles) shots.push_back({{yaw, options.camera.pitch}, AnglePath(outPath, yaw)});
    if (shots.empty()) shots.push_back({options.camera, outPath});
    for (const Shot &shot : shots) {
        PlaceCamera(viewer, shot.camera, float(lotWidth), float(lotHeight));
        // The game's once-a-frame update, where the managers build the geometry still to be made (and, in the cutaway
        // view, lower the walls in this camera's way).
        tsSceneGraph->Update();
        device->BeginScene(); // glue: the game's frame (cDeviceDX's render-scene event) brackets the viewer's render
        viewer->Render();
        device->EndScene();
        Picture picture;
        if (!ReadBackBuffer(d3d, picture) || !WriteBmp(shot.path.c_str(), picture)) {
            std::fprintf(stderr, "lot_geometry: cannot write %s\n", shot.path.c_str());
            return 1;
        }
        std::printf("wrote %s (%ux%u)\n", shot.path.c_str(), unsigned(kWidth), unsigned(kHeight));
    }

    // 7. The scene summary.
    lotgeom::PrintScene("", lotgeom::SceneWalk(*tsSceneGraph, *world).Summarise(scene));

    sceneGraph->Shutdown();
    return 0;
}
#endif
