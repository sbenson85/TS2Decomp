// nTSSG::cLotImposterManager: life cycle, COM slots, message face and definitions (lane 261108j; sg/cLotImposterManager.h).
#include "sg/RoofFaces.h"
#include "rz/ServiceGetters.h"
#include "sg/RoofImposterMesh.h"
#include "sg/cAwningImposter.h"
#include "sg/cLotImposterManager.h"

#include "game/game.h"
#include "gz/PadSlots.h"
#include "gz/cArguments.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZEventReflector.h"
#include "gz/cGZGimexReader.h" // cIGZGimexWriter
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResource.h"
#include "gz/cIGZString.h"
#include "gz/cIGZUnknown.h"
#include "gz/cMemBlock.h"
#include "gz/cTextureDX.h"
#include "ifaces/cIGZFrameWork.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZPersistResourceManager.h"
#include "ifaces/cITSBaseLotInfo.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSLotInfo.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cIWallManager.h"
#include "misc/ClassesRound3.h"
#include "misc/Quaternion.h"
#include "misc/UtilitiesC.h" // MessageIdSet
#include "misc/X87.h"
#include "rz/MiscHelpersB.h" // MessageIdSet
#include "rz/RZWildcard.h"
#include "rz/ServiceGetters.h" // CachedServiceGetter (the persist system)
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h" // GetGameStateController
#include "rz/StringKeyParser.h" // cRZStringHelpers::EndsWith
#include "rz/cRZFile.h"
#include "rz/cRZFileName.h"
#include "sg/AnimPathsCommon.h"
#include "sg/SGNodeInterfaces.h"
#include "sg/SGUtilities.h" // Capture / ApplyViewerTextures
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cITSCameraControllerManager.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cImageData.h"
#include "sg/cImposterImageWriter.h"
#include "sg/cIndexedMeshBuilder.h" // QuaternionFromMatrix
#include "sg/cLightMapManager.h"
#include "sg/cILightingManager.h"
#include "sg/cLotImposter.h"
#include "sg/cLotImposterRaster.h" // FadeBorder, PaintFrame
#include "sg/cMaterialDefinition.h"
#include "sg/cObjectModule.h"
#include "sg/cObjectStream.h" // ConstructRZStringFromStd
#include "sg/cRenderTargetTexture.h"
#include "sg/cSceneManager.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cTSCameraGenericController.h"
#include "sg/cTSDelauneyMesh.h"
#include "sg/cTSSGSystem.h"
#include "sg/cTextureManager.h"
#include "sg/cViewerRefNodeBaseImpl.h" // cViewerTargetSize
#include "sg/cViewerRefNodeImpl.h"     // cViewerRefEntry
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSCatalog.h"             // GZStringList
#include "ts/cTSCommonSystem.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSPersistResKeyList.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIServiceManager.h"
#include "world/WorldCatalog.h"
#include "world/WorldHeights.h"
#include "world/WorldIterators.h"
#include "world/WorldService.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"
#include "world/cWorldDB.h"
#include "world/cWorldRoof.h"

#include "app/AppInit.h"
#include "game/original.h"
#include "game/owned.h"
#include "game/vtable.h"
#include "gz/CommandParser.h"
#include "gz/cFloatEvents.h"

#include <bit>
#include <cmath>
#include <cstring>
#include <memory>
#include <new>
#include <string>
#include <vector>
#include <xmmintrin.h>

namespace nTSSG {
namespace {

using ThisFn = void *(__thiscall *)(void *);

} // namespace

cVirtualBaseRef::~cVirtualBaseRef()
{
    if (mObject) {
        auto *const unknown = reinterpret_cast<cIGZUnknown *>(
            nGZSceneDBAnim::paths::ThroughVbTable(static_cast<uint8_t *>(mObject) + 4, 1));
        unknown->Release();
    }
}

void cVirtualBaseRef::Reset()
{
    void *const old = mObject;
    if (!old) return;
    mObject = nullptr;
    auto *const unknown = reinterpret_cast<cIGZUnknown *>(
        nGZSceneDBAnim::paths::ThroughVbTable(static_cast<uint8_t *>(old) + 4, 1));
    unknown->Release();
}

void cImposterDefinitions::Clear() { mDefinitions.clear(); }

// ---- lane 261111u: the definitions command's helpers (row LT2a2a) ----

cImposterDefinition::cImposterDefinition(const char *model) { name.s.mString.assign(model ? model : ""); }

cImposterDefinition *__fastcall cImposterDefinition::Construct(cImposterDefinition *self, void *, const char *model)
{
    return new (self) cImposterDefinition(model);
}

void __fastcall cImposterDefinition::Destruct(cImposterDefinition *self, void *) { self->~cImposterDefinition(); }

cImposterDefinition &cImposterDefinition::operator=(const cImposterDefinition &other)
{
    name = other.name;
    if (&entries != &other.entries) entries = other.entries;
    return *this;
}

void cImposterDefinition::AddEntry(const char *a, const char *b, const char *c, const char *d)
{
    if (!a || !b || !c || !d) return;
    const cImposterStringPair key(a, b);
    const cImposterStringPair value(c, d);
    cImposterStringPair &entry = entries[key];
    entry.first = value.first;
    entry.second = value.second;
}

bool cImposterDefinition::Find(const cImposterStringPair *key, cImposterStringPair *out)
{
    const auto it = entries.find(*key);
    if (it == entries.end()) return false;
    out->first = it->second.first;
    out->second = it->second.second;
    return true;
}

void cImposterDefinitions::Define(const char *name, const char *model)
{
    const cImposterString key(name);
    if (mDefinitions.find(key) != mDefinitions.end()) return;
    const cImposterDefinition definition(model);
    mDefinitions.try_emplace(key).first->second = definition;
}

void cImposterDefinitions::Define(const char *name, const char *a, const char *b, const char *model, const char *c,
                                  const char *d)
{
    const cImposterString key(name);
    const auto it = mDefinitions.find(key);
    if (it != mDefinitions.end()) {
        it->second.AddEntry(a, b, c, d);
        return;
    }
    cImposterDefinition definition(model);
    definition.AddEntry(a, b, c, d);
    mDefinitions.try_emplace(key).first->second = definition;
}

bool cImposterDefinitions::Map(cDesignModes *loaded, cDesignModes *out)
{
    out->Clear();
    for (auto &[pattern, definition] : mDefinitions) {
        const char *const wildcard = pattern.s.mString.c_str();
        if (!RZWildcard::MatchCase(loaded->mTag.ToChar(), wildcard, 0)) continue;
        out->SetName(definition.name.s.mString.c_str(), false);
        for (const auto &mode : loaded->mModes) {
            cImposterStringPair from;
            from.first.s.mString = mode.first.mString;
            from.second.s.mString = mode.second.mString;
            cImposterStringPair to;
            if (definition.Find(&from, &to)) out->AddDesignMode(to.first.s.mString.c_str(), to.second.s.mString.c_str());
        }
        return true;
    }
    return false;
}

cLotImposterManager::cLotImposterManager() { mMessageIds.insert(kMessageGenerate); }

cLotImposterManager::~cLotImposterManager() = default;

cLotImposterManager *__cdecl cLotImposterManager::Create()
{
    void *memory = ::operator new(kSize);
    if (!memory) return nullptr;
    return new (memory) cLotImposterManager();
}

bool cLotImposterManager::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == 1 || iid == kIid) {
        *out = static_cast<cILotImposterManager *>(this);
    } else if (iid == kIidMessageTarget2) {
        *out = static_cast<cIGZMessageTarget2 *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

uint32_t cLotImposterManager::Release()
{
    if (--mRefCount) return mRefCount;
    delete this;
    return 0;
}

bool cLotImposterManager::Init()
{
    if (mInitialised) return false;
    mInitialised = true;
    mMessageIds.AddNotifications(this, nullptr);
    mPlacement.Assign(static_cast<cIGZUnknown *>(GetWorldDB()));
    LoadDefinitions();
    return true;
}

bool cLotImposterManager::Shutdown()
{
    if (!mInitialised) return false;
    mInitialised = false;
    mMessageIds.RemoveNotifications(this, nullptr);
    mDefinitions.Clear();
    ReleaseGenerationState();
    ReleaseGenerationServices();
    mPlacement.Reset();
    return true;
}

void cLotImposterManager::ReleaseGenerationState()
{
    for (int i = 4; i < 8; ++i) mGeneratedRefs[i].Reset();
    mWallAtlases.clear();
    mMaterialDefs.clear();
    mMaterialHandles.clear();
    mSliceCreator.Release();
}

void cLotImposterManager::ReleaseGenerationServices()
{
    mMeshBuilder.Reset();
    for (int i = 0; i < 4; ++i) mGeneratedRefs[i].Reset();
}

int32_t cLotImposterManager::SliceCount() const
{
    return (static_cast<int32_t>(mAtlasSize) - 2 * static_cast<int32_t>(mSliceBorderPixels)) /
           static_cast<int32_t>(mSliceTilePixels);
}

float cLotImposterManager::SliceCountF() const { return static_cast<float>(SliceCount()); }

bool cLotImposterManager::HasSliceBorder() const
{
    return mUseSliceBorder != 0 && static_cast<int32_t>(mSliceBorderPixels) > 0;
}

cRZString *__cdecl cLotImposterManager::SnapshotName(cRZString *out, int32_t n, int32_t direction)
{
    out->Construct();
    const char *format;
    switch (direction) {
    case 0: format = "LotSnapshot_W_%d"; break;
    case 1: format = "LotSnapshot_S_%d"; break;
    case 2: format = "LotSnapshot_E_%d"; break;
    case 3: format = "LotSnapshot_N_%d"; break;
    default: format = "LotSnapshot_%d"; break;
    }
    out->Sprintf(format, n);
    return out;
}

// ---- row LT2b2a (lane 261111r) ----

namespace {

// The nearest integer by the 2^23 + 2^22 trick on f - 0.5, moved up when n + 1 converts to exactly f.
int32_t FloorIndex(float f)
{
    const float shifted = (f - 0.5f) + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &shifted, 4);
    int32_t n = static_cast<int32_t>(bits + 0xb4c00000u);
    if (static_cast<float>(n + 1) == f) n = n + 1;
    return n;
}

} // namespace

uint32_t __cdecl cLotImposterManager::ClassId() { return 0x0bc4a38d; }
uint32_t __cdecl LotImposterClassId() { return 0x4d892b0b; }
void cObjectImposterCommand::SetContext(nGZCommandParser::cIBaseParser *parser, void *state)
{
    gzcmd::cCommand::SetContext(parser, state);
    mState = state;
}

const char *cObjectImposterCommand::GetName() { return "objectImposter"; }

const char *__fastcall cObjectImposterCommandAdapters::GetName(cObjectImposterCommand *self, void *)
{
    return self->cObjectImposterCommand::GetName();
}

void __fastcall cObjectImposterCommandAdapters::Execute(cObjectImposterCommand *self, void *,
                                                        nGZCommandParser::cIArguments *args)
{
    self->cObjectImposterCommand::Execute(args);
}

nTSWorld::cIWorldDB *cLotImposterManager::World() const { return static_cast<nTSWorld::cIWorldDB *>(mPlacement.Get()); }

nGZSceneGraph::cIIndexedMeshBuilder *cLotImposterManager::Mesh() const
{
    return static_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(mMeshBuilder.mObject);
}

void cLotImposterManager::ClearAtlases() { mAtlases.clear(); }

float cLotImposterManager::GroundHeightAt(const float *xy)
{
    const float tile = World()->GetTileSize();
    const int32_t x = FloorIndex(static_cast<float>(static_cast<double>(xy[0] / tile) + 0.5));
    const int32_t y = FloorIndex(static_cast<float>(static_cast<double>(xy[1] / tile) + 0.5));
    return World()->GetGroundElevation(x, y);
}

bool cLotImposterManager::IsFlat()
{
    const int32_t width = mLotMaxX - mLotMinX + 1;
    const int32_t height = mLotMaxY - mLotMinY + 1;
    const float ref = World()->GetGroundElevation(0, 0);
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            // Subtracted on the x87 and stored, as the original's (lane 261121c).
            const float d = x87::SubStoredFromRegister(World()->GetGroundElevation(x, y), ref);
            if (static_cast<double>(std::fabs(d)) > 0.1) return false;
        }
    }
    return true;
}

void cLotImposterManager::KeepHighest(const cHeightKey *key, float height)
{
    auto [it, inserted] = mHeights.try_emplace(*key, height);
    if (!inserted && height > it->second) it->second = height;
}

void cLotImposterManager::AddHeight(const float *p, bool given)
{
    const cHeightKey key{p[0], p[1]};
    const float height = given ? p[2] : GroundHeightAt(&key.x);
    KeepHighest(&key, height);
}

void cLotImposterManager::ComputeLotBounds()
{
    mLotMinX = World()->GetMinX();
    mLotMaxX = World()->GetMaxX() + 1;
    mLotMinY = World()->GetMinY();
    int32_t maxY = World()->GetMaxY() + 1;
    mLotMinX += mLotInsets[0];
    mLotMaxX -= mLotInsets[2];
    maxY -= mLotInsets[1];
    mLotMinY += mLotInsets[3];
    mLotMaxY = maxY;

    auto *const service = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    if (service->GetModeId() == 0x0bea28c2 || service->GetModeId() == 0x2c1805b0 ||
        service->GetModeId() == 0xcc181346) {
        if (auto *const lot = static_cast<ifaces::cITSLotInfo *>(service->GetNeighborhoodSubInfo())) {
            ifaces::cITSBaseLotInfo *const view = lot->GetBaseLotInfo();
            if (view->HasRoadOnSide(0)) mLotMinX += 10;
            if (view->HasRoadOnSide(2)) mLotMaxX -= 10;
            if (view->HasRoadOnSide(3)) mLotMinY += 10;
            if (view->HasRoadOnSide(1)) mLotMaxY -= 10;
        }
    }

    World()->GetMinLevel();
    const int32_t level = World()->GetMaxLevel();
    const float wallHeight = World()->GetWallHeight();
    for (int32_t y = mLotMinY; y <= mLotMaxY; ++y) {
        for (int32_t x = mLotMinX; x <= mLotMaxX; ++x) {
            const nTSWorld::WorldTile tile{x, y, level};
            World()->GetElevation(&tile);
        }
    }
    mMinHeight = 0.0f;
    mMaxHeight = 0.0f;
    for (int32_t y = mLotMinY; y <= mLotMaxY; ++y) {
        for (int32_t x = mLotMinX; x <= mLotMaxX; ++x) {
            const float e = World()->GetGroundElevation(x, y);
            mMinHeight = mMinHeight < e ? mMinHeight : e;
            mMaxHeight = mMaxHeight > e ? mMaxHeight : e;
        }
    }
    mMaxHeight = static_cast<float>(level) * wallHeight + mMaxHeight;
}

bool __stdcall cLotImposterManager::CurrentLotName(void *out)
{
    auto *const service = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    void *const lot = service->GetNeighborhoodSubInfo();
    if (!lot) return false;
    static_cast<cIGZString *>(out)->Copy(
        *static_cast<const cIGZString *>(reinterpret_cast<cITSLotInfo *>(lot)->GetBaseName()));
    return true;
}

namespace {
using nGZSceneGraph::cIImageData;
// The nearest integer to f by the 2^23 + 2^22 trick (exact for |f| below 2^22), less `minus`.
int32_t RoundTrick(float f, uint32_t minus)
{
    const float shifted = f + 12582912.0f;
    uint32_t bits;
    std::memcpy(&bits, &shifted, 4);
    return static_cast<int32_t>(bits + 0xb4c00000u - minus);
}
// a + b with a as the first operand: with two NaNs the sum keeps a's payload (the compiler may swap a plain `+`).
float AddInOrder(float a, float b) { return _mm_cvtss_f32(_mm_add_ss(_mm_set_ss(a), _mm_set_ss(b))); }
} // namespace

void __cdecl cLotImposterManager::ScaleImage(void *imageFace, int32_t which)
{
    auto *const image = static_cast<cIImageData *>(imageFace);
    auto *const system = static_cast<cITSSGSystem *>(nTSSG::GetCachedSgSystem());
    auto *const source = static_cast<cILightMapManager *>(system->GetLightMapManager());
    const float value = source->GetScale(which);
    const float scale = static_cast<float>(1.0 / static_cast<double>(value));
    const int32_t width = image->LevelWidth(0);
    const int32_t height = image->LevelHeight(0);
    for (int32_t y = 0; y < height; ++y) {
        for (int32_t x = 0; x < width; ++x) {
            float pixel[4];
            const float *const p = image->GetPixelRGB(pixel, x, y, 0);
            const float r = p[0], g = p[1], b = p[2];
            // The channel first (a NaN channel's payload wins over a NaN scale's), so not left to the compiler.
            const __m128 s = _mm_set_ss(scale);
            float scaled[3];
            scaled[0] = _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(r), s));
            scaled[1] = _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(g), s));
            scaled[2] = _mm_cvtss_f32(_mm_mul_ss(_mm_set_ss(b), s));
            image->SetPixelOpaque(x, y, static_cast<const float *>(scaled), 0);
        }
    }
}

void cLotImposterManager::CopySliceBorders(int32_t index)
{
    if (mCopySliceBorders == 0 || static_cast<int32_t>(mSliceBorderPixels) <= 0) return;
    auto *const image = static_cast<cIImageData *>(mWallAtlases[index].Get());
    const int32_t width = image->LevelWidth(0);
    const int32_t height = image->LevelHeight(0);
    for (size_t i = 0; i < mSlices.size(); ++i) {
        const cImposterSliceRecord &slice = mSlices[i];
        if (slice.mTexture != index) continue;
        const int32_t x0 = RoundTrick(static_cast<float>(width) * slice.mU0, 0);
        const int32_t x1 = RoundTrick(static_cast<float>(width) * slice.mU1, 1);
        const int32_t y0 = RoundTrick(static_cast<float>(height) * slice.mV0, 0);
        const int32_t y1 = RoundTrick(static_cast<float>(height) * slice.mV1, 1);
        if (x0 >= x1 || y0 >= y1) continue;
        for (int32_t ring = 1; ring <= static_cast<int32_t>(mSliceBorderPixels); ++ring) {
            const int32_t left = x0 - ring < 0 ? 0 : x0 - ring;
            const int32_t right = x1 + ring > width - 1 ? width - 1 : x1 + ring;
            const int32_t top = y0 - ring < 0 ? 0 : y0 - ring;
            const int32_t bottom = y1 + ring > height - 1 ? height - 1 : y1 + ring;
            for (int32_t x = left + 1; x < right; ++x) {
                float pixel[4];
                image->SetPixel(x, bottom, static_cast<const float *>(image->GetPixel(pixel, x, y1, 0)), 0);
                float pixel2[4];
                image->SetPixel(x, top, static_cast<const float *>(image->GetPixel(pixel2, x, y0, 0)), 0);
            }
            for (int32_t y = top; y <= bottom; ++y) {
                float pixel[4];
                image->SetPixel(left, y, static_cast<const float *>(image->GetPixel(pixel, x0, y, 0)), 0);
                float pixel2[4];
                image->SetPixel(right, y, static_cast<const float *>(image->GetPixel(pixel2, x1, y, 0)), 0);
            }
        }
    }
}

void cLotImposterManager::PlaceSlice(cImposterSliceRecord *slice)
{
    const int32_t border = static_cast<int32_t>(mSliceBorderPixels) * 2;
    const int32_t width = slice->mColumns * static_cast<int32_t>(mSliceTilePixels) + border;
    const int32_t rows = slice->RowCount();
    const int32_t height = rows * static_cast<int32_t>(mSliceTilePixels) + static_cast<int32_t>(mSliceBorderPixels) * 2;
    slice->mTexture = -1;
    size_t atlas = 0;
    int32_t node = -1;
    for (; atlas < mAtlases.size(); ++atlas) {
        node = mAtlases[atlas].Allocate(width, height);
        if (node != -1) break;
    }
    if (node == -1) {
        atlas = mAtlases.size();
        mAtlases.resize(atlas + 1);
        mAtlases.back().Init(static_cast<int32_t>(mAtlasSize), static_cast<int32_t>(mAtlasSize));
        node = mAtlases.back().Allocate(width, height);
        if (node == -1) {
            mAtlases.pop_back();
            return;
        }
    }
    int32_t rect[4];
    std::memcpy(rect, &mAtlases[atlas].mNodes[node].rect, sizeof(rect));
    const int32_t inset = static_cast<int32_t>(mSliceBorderPixels);
    slice->mTexture = static_cast<int32_t>(atlas);
    const float size = static_cast<float>(static_cast<int32_t>(mAtlasSize));
    slice->mU0 = static_cast<float>(rect[0] + inset) / size;
    slice->mV0 = static_cast<float>(rect[1] + inset) / size;
    slice->mU1 = static_cast<float>(rect[2] - inset) / size;
    slice->mV1 = static_cast<float>(rect[3] - inset) / size;
}

namespace {
ifaces::cITSPersistSystem *PersistSystem()
{
    return static_cast<ifaces::cITSPersistSystem *>(
        CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}
} // namespace

bool __stdcall cLotImposterManager::OpenLotResource(void *name, void *, uint32_t *group, void **out)
{
    ifaces::cITSPersistSystem *const persist = PersistSystem();
    auto *const app = reinterpret_cast<ifaces::cITSNeighborhood *>(TSGlobals()->GetNeighborhood());
    ifaces::cITSLotInfo *const lot =
        app ? app->FindLotByName(name)
            : reinterpret_cast<ifaces::cITSLotInfo *>(
                  static_cast<ifaces::cITSGameStateController *>(GetGameStateController())->GetNeighborhoodSubInfo());
    if (!lot) return false;
    const auto *const lotName = static_cast<const cIGZString *>(lot->GetFileName()); // the lot's name
    const uint32_t length = lotName->Strlen();
    const char *const text = lotName->Data();
    cRZString nameString(text, length);
    const uint32_t id = persist->GetGroupIdForPath(&nameString);
    *group = id;
    const cGZPersistResourceKey key{0xe519c933u, id, 1, 0};
    return persist->FindSegment(&key, 0x656b8f0cu, out) != 0;
}

void cLotImposterManager::LoadLotResources(cRZString *name)
{
    void *opened = nullptr;
    auto *const controller = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    const auto *const currentPath =
        static_cast<const cIGZString *>(
            reinterpret_cast<ifaces::cITSLotInfo *>(controller->GetNeighborhoodInfo())->GetFileName());
    const uint32_t length = currentPath->Strlen();
    const char *const text = currentPath->Data();
    uint32_t group;
    bool ok;
    {
        cRZString lotName(text, length);
        ok = OpenLotResource(name, &lotName, &group, &opened);
    }
    if (ok) {
        auto *const resources = static_cast<ifaces::cIGZPersistResourceManager *>(GetCachedPersistResourceManager());
        const cGZPersistResourceKey key{0xac506764u, group, 0x486d, 0};
        void *rawList = nullptr;
        if (resources->GetPrivateResource(&key, 0x6cd04176u, &rawList, 0, 0) & 0xff) {
            auto *const list = static_cast<cITSPersistResKeyList *>(rawList);
            auto *const seg = static_cast<cIGZPersistDBSegment *>(opened);
            const PersistResKeyVector *range = list->GetKeyVector();
            if (!range->empty()) {
                for (uint32_t i = 0;;) {
                    resources->ForgetResource(
                        reinterpret_cast<const cGZPersistResourceKey *>(&(*list->GetKeyVector())[i]));
                    seg->DeleteRecord(*reinterpret_cast<const cGZPersistResourceKey *>(&(*list->GetKeyVector())[i]));
                    ++i;
                    range = list->GetKeyVector();
                    if (i >= static_cast<uint32_t>(range->size())) break;
                }
            }
            seg->DeleteRecord(key);
            list->Release();
        } else {
            static_cast<cIGZPersistDBSegment *>(opened)->DeleteRecord(key);
            if (rawList) static_cast<cIGZUnknown *>(rawList)->Release();
        }
    }
    if (opened) static_cast<cIGZUnknown *>(opened)->Release();
}

void cLotImposterManager::SetImposterName(const char *text)
{
    auto *const app = reinterpret_cast<ifaces::cITSNeighborhood *>(TSGlobals()->GetNeighborhood());
    ifaces::cITSLotInfo *lot;
    if (app) {
        cRZString name(text);
        lot = app->FindLotByName(&name);
    } else {
        lot = reinterpret_cast<ifaces::cITSLotInfo *>(
            static_cast<ifaces::cITSGameStateController *>(GetGameStateController())->GetNeighborhoodSubInfo());
    }
    if (!lot) return;
    mImposterName.s = *static_cast<const cIGZString *>(lot->GetFileName());
    mImposterName.s.mString.append(mSaveByName ? "!" : "_", 1);
}

// ---- lane 261111s (LT2b2a's left rows, row LT2b2) ----

namespace cDesignModesAdapters {
cDesignModes *__fastcall ConstructDesignModes(cDesignModes *modes, void *) { return new (modes) cDesignModes(); }
} // namespace cDesignModesAdapters

bool cLotImposterManager::ApplyDefinition(void *object, cDesignModeNode *target)
{
    auto *const unknown = static_cast<cIGZUnknown *>(object);
    if (target->SetFromObject(unknown)) return true;
    cDesignModes loaded;
    cDesignModes mapped;
    loaded.LoadFromObject(unknown);
    if (!mDefinitions.Map(&loaded, &mapped)) return false;
    return target->Take(&mapped);
}

void cLotImposterManager::CreateGenerationServices()
{
    auto builderOrNull = [](void *object) -> nGZSceneGraph::cIGeometryBuilder * {
        return object ? reinterpret_cast<nGZSceneGraph::cIGeometryBuilder *>(
                            nGZSceneDBAnim::paths::ThroughVbTable(static_cast<uint8_t *>(object) + 4, 1))
                      : nullptr;
    };
    struct Made {
        fx::CountedRef<cIGZUnknown> *slot;
        uint32_t cls, iid;
    };
    cIGZCOM *framework = GZCOM();
    mMeshBuilder.Reset();
    framework->GetClassObject(0x9bffc10du, nGZSceneGraph::cIIndexedMeshBuilder::kIid, &mMeshBuilder.mObject);
    const Made made[] = {{&mGeneratedRefs[0], 0x7ba3838cu, 0x5ba38381u},  // the geometry node
                         {&mGeneratedRefs[2], 0x65245517u, 0xa516cd10u},  // the shape-ref node
                         {&mGeneratedRefs[1], 0xfc6eb1f7u, 0x3c6eb1f0u},  // the shape
                         {&mGeneratedRefs[3], 0xe519c933u, nGZSceneGraph::cIResourceNode::kIid}};
    for (const Made &m : made) {
        framework = GZCOM();
        m.slot->Reset();
        framework->GetClassObject(m.cls, m.iid, static_cast<void **>(static_cast<void *>(m.slot->Address())));
    }
    // The members' faces, read afresh at each use as the original does (a wiring call may replace a member).
    const auto geometry = [this] { return reinterpret_cast<nGZSceneGraph::cIGeometryNode *>(mGeneratedRefs[0].Get()); };
    const auto shape = [this] { return reinterpret_cast<nGZSceneGraph::cIShape *>(mGeneratedRefs[1].Get()); };
    const auto shapeRef = [this] { return reinterpret_cast<nGZSceneGraph::cIShapeRefNode *>(mGeneratedRefs[2].Get()); };
    const auto resource = [this] { return reinterpret_cast<nGZSceneGraph::cIResourceNode *>(mGeneratedRefs[3].Get()); };
    geometry()->AddPart(builderOrNull(mMeshBuilder.mObject));
    cVirtualBaseRef bounds;
    framework = GZCOM();
    bounds.Reset();
    framework->GetClassObject(0x1cfeceb8u, nGZSceneGraph::cIBoundingVolumeBuilder::kIid, &bounds.mObject);
    geometry()->AddPart(builderOrNull(bounds.mObject));
    shape()->AddPart(mGeneratedRefs[0].Get(), 0);
    shapeRef()->AddShape(shape());
    // ORIGINAL-BUG: the shape-ref node's face (iid 0xa516cd10) goes in as the tree child unadjusted, as the original passes it.
    resource()->AddChild(reinterpret_cast<nGZSceneGraph::cICompositionTreeNode *>(mGeneratedRefs[2].Get()));
}

void cLotImposterManager::LoadNamedLot(const char *text)
{
    cRZString name(text);
    LoadLotResources(&name);
}

void cLotImposterManager::LoadCurrentLot()
{
    cRZString name("", 0);
    if (CurrentLotName(&name)) LoadLotResources(&name);
}

// ---- row LT2b2b (lane 261111v) ----

// 0x2919e0 (shared_vf_2919e0, folded: called, never hooked; lane 261128d verified the body, src/gz/cFloatEvents.cpp):
// the uv sets the terrain gets (bits 4, 8, 0x10, 0x20): uv sets 4 and 8 (0xc), the folded body's constant.
uint32_t __fastcall TerrainUvFlags(cLotImposterManager *)
{
    return 0xc;
}

namespace {

// The cells of the lot's grid of ten-tile steps along one side: the steps, plus one when they fall short.
int32_t GridCells(int32_t extent)
{
    const int32_t steps = extent / 10;
    return steps * 10 >= extent ? steps : steps + 1;
}

} // namespace

// One partition kind's wall piece ring from `first` (0x365990 / 0x365d40's shared loop): every piece not skipped built
// into a fresh record; the record (or, when taller than maxHeight, each piece Split makes of it) placed, and kept in
// mSlices when it got a texture.
void cLotImposterManager::CollectRing(nTSWorld::cIWallEdge *first, nTSWorld::cIWorldRoof *walls, float maxHeight)
{
    nTSWorld::cIWallEdge *piece = first;
    do {
        if (!piece->Flag()) {
            cImposterSliceRecord record;
            if (record.Build(piece, walls, SliceCount())) {
                const float height = static_cast<float>(record.Height());
                if (height > maxHeight) {
                    std::vector<cImposterSliceRecord> pieces;
                    record.Split(maxHeight, &pieces);
                    for (size_t k = 0; k < pieces.size(); ++k) {
                        PlaceSlice(&pieces[k]);
                        if (pieces[k].mTexture >= 0) mSlices.push_back(pieces[k]);
                    }
                } else { // also NaN
                    PlaceSlice(&record);
                    if (record.mTexture >= 0) mSlices.push_back(record);
                }
            }
        }
        piece = piece->OnextC();
    } while (piece && piece != first);
}

void cLotImposterManager::CollectRoofSlices()
{
    ClearAtlases();
    mSlices.clear();
    auto *const walls = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs());
    if (walls) walls->AddRef();
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(World()->GetPartitions());
    auto *const levels = static_cast<nTSWorld::cIWallGraph *>(partitions->GraphForKind(7));
    if (levels) levels->AddRef();
    if (walls && levels) {
        const float maxHeight = SliceCountF();
        levels->ClearFlags();
        const int32_t count = static_cast<int32_t>(levels->SectionCount());
        for (int32_t i = 0; i < count; ++i) {
            nTSWorld::cIWallSection *const cell = levels->SectionAt(static_cast<uint32_t>(i));
            if (!cell) continue;
            for (int32_t ring = 0; ring < 4; ring += 2) {
                nTSWorld::cIWallEdge *const first = cell->EdgeAtC(static_cast<uint32_t>(ring));
                if (first) CollectRing(first, walls, maxHeight);
            }
        }
    }
    if (levels) levels->Release();
    if (walls) walls->Release();
}

void cLotImposterManager::CollectWallSlices()
{
    auto *const partitions = static_cast<nTSWorld::cIPartitionManager *>(World()->GetPartitions());
    auto *const walls = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs());
    if (walls) walls->AddRef();
    auto *const levels = static_cast<nTSWorld::cIWallGraph *>(partitions->GraphForKind(10));
    if (levels) levels->AddRef();
    if (walls && levels) {
        const float maxHeight = SliceCountF();
        levels->ClearFlags();
        const int32_t count = static_cast<int32_t>(levels->SectionCount());
        for (int32_t i = 0; i < count; ++i) {
            nTSWorld::cIWallSection *const cell = levels->SectionAt(static_cast<uint32_t>(i));
            if (!cell) continue;
            for (int32_t ring = 0; ring < 4; ring += 2) {
                nTSWorld::cIWallEdge *const first = cell->EdgeAtC(static_cast<uint32_t>(ring));
                if (!first) continue;
                nTSWorld::cIWallVertex *const start = first->Vertex();
                nTSWorld::cIWallVertex *const end = first->DestVertex();
                const float *const endPos = end->Position();
                const float *const startPos = start->Position();
                nTSWorld::WorldPoint startAt{};
                nTSWorld::WorldPoint endAt{};
                std::memcpy(&startAt, startPos, sizeof(startAt));
                std::memcpy(&endAt, endPos, sizeof(endAt));
                const nTSWorld::WallSegment ends{{startAt.x, startAt.y, startAt.level},
                                                 {endAt.x, endAt.y, endAt.level}};
                uint32_t id = partitions->GetWallId(&ends);
                if (worldcatalog::DividesRoomKind1(&id) || worldcatalog::IsKind3(&id)) break; // the whole cell skipped
                CollectRing(first, walls, maxHeight);
            }
        }
    }
    if (levels) levels->Release();
    if (walls) walls->Release();
}

void cLotImposterManager::BuildWallMesh()
{
    CollectRoofSlices();
    CollectWallSlices();
    if (mSlices.empty()) return;
    const uint32_t indices[4] = {0, 1, 3, 2};
    int32_t base = 0;
    int32_t texture = 0;
    Mesh()->Reset(0);
    Mesh()->SetGroupName("walls_0");
    for (size_t k = 0; k < mSlices.size(); ++k) {
        cImposterSliceRecord *const slice = &mSlices[k];
        if (slice->mTexture != texture) {
            texture = slice->mTexture;
            cRZString name("", 0);
            name.Sprintf("walls_%d", texture);
            Mesh()->SetGroupName(name.mString.c_str());
        }
        if (slice->mLevel < 0) {
            AddHeight(&slice->mTopStart.x, false);
            AddHeight(&slice->mTopEnd.x, false);
        }
        Mesh()->AddPosition(&slice->mBottomStart.x);
        Mesh()->AddPosition(&slice->mBottomEnd.x);
        Mesh()->AddPosition(&slice->mTopStart.x);
        Mesh()->AddPosition(&slice->mTopEnd.x);
        const float u0 = slice->mU0, v0 = slice->mV0, u1 = slice->mU1, v1 = slice->mV1;
        float uv0[2] = {u0, v1};
        Mesh()->AddTexCoord(uv0, 0);
        float uv1[2] = {u1, v1};
        Mesh()->AddTexCoord(uv1, 0);
        float uv2[2] = {u0, v0};
        Mesh()->AddTexCoord(uv2, 0);
        float uv3[2] = {u1, v0};
        Mesh()->AddTexCoord(uv3, 0);
        Mesh()->MarkUnknown();
        Mesh()->AddIndices(5, 4, indices, base);
        Mesh()->CommitGroup();
        base += 4;
    }
    Mesh()->Finish();
}

void cLotImposterManager::BuildTerrain()
{
    if (IsFlat()) {
        BuildFlatTerrain();
    } else {
        BuildTerrainMesh();
    }
}

void cLotImposterManager::BuildFlatTerrain()
{
    Mesh()->Reset(1);
    Mesh()->SetGroupName("terrain");
    const float tile = World()->GetTileSize();
    const int32_t width = mLotMaxX - mLotMinX;
    const int32_t height = mLotMaxY - mLotMinY;
    const bool normals = HasTerrainNormals();
    const uint32_t flags = TerrainUvFlags(this);
    const int32_t columns = GridCells(width);
    const int32_t rows = GridCells(height);
    for (int32_t j = 0; j <= rows; ++j) {
        const int32_t y = j == rows ? mLotMaxY : mLotMinY + 10 * j;
        if (columns < 0) continue;
        const float yAt = static_cast<float>(y) * tile;
        const float v = 1.0f - yAt * 0.015625f;
        for (int32_t i = 0; i <= columns; ++i) {
            const int32_t x = i == columns ? mLotMaxX : mLotMinX + 10 * i;
            const float ground = World()->GetGroundElevation(x, y);
            const float xAt = static_cast<float>(x) * tile;
            float position[3] = {xAt, yAt, ground};
            Mesh()->AddPosition(position);
            float uv[2] = {xAt * 0.015625f, v}; // one buffer for every set
            if (flags & 4) Mesh()->AddTexCoord(uv, 0);
            if (flags & 8) Mesh()->AddTexCoord(uv, 1);
            if (flags & 0x10) Mesh()->AddTexCoord(uv, 2);
            if (flags & 0x20) Mesh()->AddTexCoord(uv, 3);
            if (normals) {
                float up[3] = {0.0f, 0.0f, 1.0f};
                Mesh()->AddNormal(up);
            }
        }
    }
    const uint32_t indices[4] = {0, 1, static_cast<uint32_t>(columns + 2), static_cast<uint32_t>(columns + 1)};
    const uint32_t primitive = (static_cast<uint32_t>(normals) * 2 + 1) | flags;
    int32_t rowBase = 0;
    for (int32_t j = rows; j > 0; --j) {
        for (int32_t i = 0; i < columns; ++i) {
            Mesh()->MarkUnknown();
            Mesh()->AddIndices(primitive, 4, indices, i + rowBase);
            Mesh()->CommitGroup();
        }
        rowBase += columns + 1;
    }
    Mesh()->Finish();
}

void cLotImposterManager::BuildTerrainMesh()
{
    cTSDelauneyMesh mesh;
    const float tile = World()->GetTileSize();
    const int32_t columns = GridCells(mLotMaxX - mLotMinX);
    const int32_t rows = GridCells(mLotMaxY - mLotMinY);
    for (const auto &[key, value] : mHeights) {
        mesh.AddPoint({key.x, key.y, value});
    }
    mHeights.clear();
    for (int32_t j = 0; j <= rows; ++j) {
        const int32_t y = j == rows ? mLotMaxY : mLotMinY + 10 * j;
        for (int32_t i = 0; i <= columns; ++i) {
            const int32_t x = i == columns ? mLotMaxX : mLotMinX + 10 * i;
            const float ground = World()->GetGroundElevation(x, y);
            mesh.AddPoint({static_cast<float>(x) * tile, static_cast<float>(y) * tile, ground});
            mHeights.try_emplace(cHeightKey{static_cast<float>(x), static_cast<float>(y)}, 0.0f);
        }
    }
    for (int32_t y = mLotMinY; y < mLotMaxY; ++y) {
        for (int32_t x = mLotMinX; x < mLotMaxX; ++x) {
            if (mHeights.find(cHeightKey{static_cast<float>(x), static_cast<float>(y)}) != mHeights.end()) continue;
            const worlditer::TileCoord corner{x, y, 0};
            worlditer::RingPointIterator ring;
            ring.Construct(&corner);
            const nTSWorld::WorldTile cornerTile{corner.x, corner.y, corner.level};
            const float centre = World()->GetElevation(&cornerTile);
            float total = 0.0f;
            ring.index = 0; // 0x14c5b0, inlined
            if (ring.Done()) continue;
            do {
                worlditer::PointCoord point;
                ring.Get(&point);
                float ground = 0.0f;
                if (World()->IsInteriorPoint(point.x, point.y)) {
                    const nTSWorld::WorldPoint wp{point.x, point.y, point.level};
                    ground = static_cast<float>(worldheights::GroundHeightAt(&wp));
                }
                total = std::fabs(centre - ground) + total;
                ++ring.index; // 0x7ddea0, inlined
            } while (!ring.Done());
            if (total > 4.1f) { // NaN adds nothing
                mesh.AddPoint({static_cast<float>(x) * tile, static_cast<float>(y) * tile, centre});
            }
        }
    }
    mesh.Triangulate();
    const uint32_t flags = TerrainUvFlags(this);
    const bool normals = HasTerrainNormals();
    const float scale[2] = {0.015625f, 0.015625f};
    const uint32_t primitive = (static_cast<uint32_t>(normals) * 2 + 1) | flags;
    if (flags & 4) {
        const float offset[2] = {0.0f, 0.0f};
        mesh.SetUv(0, scale, offset);
    }
    if (flags & 8) {
        const float offset[2] = {0.0f, 0.0f};
        mesh.SetUv(1, scale, offset);
    }
    // Options 1: v flipped. (mMeshBuilder holds the builder's 0x9bffc101 face, as for the roofs below.)
    mesh.Emit(static_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(mMeshBuilder.mObject), "terrain", primitive, 1);
}

void cLotImposterManager::DrawRoofs()
{
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs());
    nTSWorld::RoofIds ids;
    roofs->GetAllRoofIds(&ids);
    for (uint32_t i = 0; i < ids.size(); ++i) {
        const nTSWorld::tRoofObject *const roof = roofs->GetRoof(static_cast<int32_t>(ids[i]));
        cRZString name("", 0);
        name.Sprintf("rooves_%d", i);
        // mMeshBuilder holds the builder's 0x9bffc101 face (CreateGenerationServices).
        ImposterRoof::DrawRoof(roof, static_cast<nGZSceneGraph::cIIndexedMeshBuilder *>(mMeshBuilder.mObject),
                               name.mString.c_str());
    }
}

void cLotImposterManager::PlaceObjectImposters()
{
    auto *const levelService = static_cast<cISceneManager *>(nTSSG::GetCachedLevelService());
    if (!levelService->GetScene()) return;
    nTSWorld::cIWorldDB *const world = worldsvc::CachedWorldDB();
    const int32_t low = world->GetMinLevel();
    const int32_t high = world->GetMaxLevel();
    // The tile as 0x401210 and slot 60 see it: the iterator's (x, y, level), the rest zero.
    struct {
        nTSWorld::WorldTile tile;
        uint32_t rest[2];
    } at{};
    for (int32_t level = low; level <= high; ++level) {
        worlditer::TileBoxIterator tiles;
        tiles.ConstructLevel(level, nullptr);
        while (!tiles.Done()) {
            worlditer::TileCoord tc{};
            tiles.Get(&tc);
            at.tile = {tc.x, tc.y, tc.level};
            const nTSWorld::WorldPair pair = world->GetAwningPair(&at.tile);
            if (pair.first != 0xffffffffu) {
                cAwningImposter awning{nullptr};
                awning.Place(&at.tile, &pair, static_cast<cIGZUnknown *>(mGeneratedRefs[2].Get()));
                if (awning.mNode) As<cIGZUnknown>(awning.mNode)->Release();
            }
            tiles.Next();
        }
    }
}

void cObjectImposterCommand::Execute(nGZCommandParser::cIArguments *args)
{
    auto *const definitions = static_cast<cImposterDefinitions *>(mState);
    try {
        uint32_t count = 0;
        const auto *const a = args->Positional(&count, 2u, 6u); // the arguments' range
        if (count == 2) {
            definitions->Define(a[0], a[1]);
        } else if (count == 6) {
            definitions->Define(a[0], a[1], a[2], a[3], a[4], a[5]);
        }
    } catch (const nGZCommandParser::cError &) {
    }
}

uint8_t __cdecl AddImposterDesc(void *, void *value, std::vector<PersistKey, GZServiceAllocator<PersistKey>> *keys)
{
    void *rawDesc = nullptr;
    GZCOM()->GetClassObject(0xcd8b6498u, 0xed8b648bu, &rawDesc);
    auto *const desc = static_cast<cILotImposterDesc *>(rawDesc);
    void *rawFace = nullptr;
    uint8_t result = 0;
    if (desc && desc->QueryInterface(0x456b8f1du, &rawFace)) {
        auto *const face = static_cast<cIGZPersistResource *>(rawFace);
        desc->SetValue(1u);
        face->SetGroup(std::bit_cast<uint32_t>(value));
        const cGZPersistResourceKey key = face->GetKey();
        keys->push_back(PersistKey{key.type, key.group, key.instance, key.resource});
        ifaces::cITSPersistSystem *const persist = PersistSystem();
        persist->DeleteResource(const_cast<cGZPersistResourceKey *>(&key));
        result = persist->SaveResource(reinterpret_cast<ifaces::cIGZPersistResource *>(face), nullptr); // low byte kept
    }
    if (rawFace) static_cast<cIGZPersistResource *>(rawFace)->Release();
    if (desc) desc->Release();
    return result;
}

bool cLotImposterManager::DoMessage(void *message)
{
    if (!message) return false;
    void *holder = nullptr;
    As<cIGZUnknown>(message)->QueryInterface(0x65297976u, &holder);
    bool handled = false;
    if (static_cast<ifaces::cIGZMessage2Standard *>(message)->GetType() == kMessageGenerate) {
        if (mGenerateOnMessage) Generate();
        handled = true;
    }
    if (holder) As<cIGZUnknown>(holder)->Release();
    return handled;
}

void cLotImposterManager::LoadDefinitions()
{
    mDefinitions.Clear();
    GZStringList files;
    appinit::GetAppOptionList(kDefinitionsOption, &files, 1, 0, 0xffffffff);
    for (auto it = files.rbegin(); it != files.rend(); ++it) {
        cImposterString path(it->c_str());
        if (!cRZFile::PathExists(*path.s.AsInterface())) continue;
        void *rawParser = nullptr;
        GZCOM()->GetClassObject(kParserClass, kParserIid, &rawParser);
        auto *const parser = static_cast<nGZCommandParser::cIBaseParser *>(rawParser);
        parser->Initialise(0u);
        parser->SetContextState(&mDefinitions);
        auto *const command = new cObjectImposterCommand();
        parser->RegisterCommand(static_cast<nGZCommandParser::cICommand *>(command));
        parser->RunFile(path.s.ToChar(), 0u);
        parser->Shutdown();
        if (parser) parser->Release();
    }
}

// ---- row LT2b2d (lane 261112a) ----

namespace {

using KeyList = std::vector<PersistKey, GZServiceAllocator<PersistKey>>;

constexpr uint32_t kListClass = 0xac506764u, kListIid = 0x6cd04176u;
constexpr uint32_t kFirstInstance = 0x486d;
constexpr uint32_t kGeometryFace = 0x9b4bbca3u; // mGeneratedRefs[0]'s geometry data resource

cITSPersistResKeyList *MakeKeyList()
{
    void *rawList = nullptr;
    cIGZCOM *const framework = GZCOM();
    framework->GetClassObject(kListClass, kListIid, &rawList);
    return static_cast<cITSPersistResKeyList *>(rawList);
}

PersistResKeyVector *Keys(cITSPersistResKeyList *list) { return list->GetKeyVector(); }

void AddKey(PersistResKeyVector *keys, nGZSceneGraph::cISGResource *resource)
{
    cGZPersistResourceKey buffer;
    const cGZPersistResourceKey *const key = resource->CopyKeyTo(&buffer);
    keys->push_back(PersistResKey{key->type, key->group, key->instance, key->resource});
    resource->SubmitKeyToService();
}

// By instance: the resource given (group, instance), the package, dirty; its key kept; saved.
void SaveInstance(PersistResKeyVector *keys, nGZSceneGraph::cISGResource *resource, void *opened, uint32_t group,
                  uint32_t instance)
{
    resource->ResetAndSubmit(group, instance);
    resource->SetSegment(static_cast<cIGZUnknown *>(opened));
    resource->SetFlag(1u);
    AddKey(keys, resource);
}

// By name: the resource named in the package, dirty; its key kept; saved.
void SaveNamed(PersistResKeyVector *keys, nGZSceneGraph::cISGResource *resource, const char *name, void *opened)
{
    resource->AssignAndSubmit(name, static_cast<cIGZUnknown *>(opened));
    resource->SetFlag(1u);
    AddKey(keys, resource);
}

// The list's own key written through its writer, then the list flushed.
void FinishKeyList(cITSPersistResKeyList *list, uint32_t group)
{
    const cGZPersistResourceKey key{kListClass, group, kFirstInstance, 0};
    list->GetPersistResource()->SetKey(key);
    list->Commit(nullptr);
}

// mGeneratedRefs[0]'s geometry face, or null (the original's QI helper 0x1d4ab0: the slot cleared, then slot 0 asked).
nGZSceneGraph::cISGResource *GeometryFace(void *node)
{
    void *face = nullptr;
    As<cIGZUnknown>(node)->QueryInterface(kGeometryFace, &face);
    return static_cast<nGZSceneGraph::cISGResource *>(face);
}

} // namespace

void cLotImposterManager::SaveByInstance(void *opened, uint32_t group)
{
    cITSPersistResKeyList *const list = MakeKeyList();
    {
        uint32_t instance = kFirstInstance;
        // ORIGINAL-BUG: the terrain image (mGeneratedRefs[4]) is asked HasPixels without a null check.
        if (static_cast<nGZSceneGraph::cIImageData *>(mGeneratedRefs[4].Get())->HasPixels()) {
            auto *const image = static_cast<nGZSceneGraph::cIImageData *>(mGeneratedRefs[4].Get());
            {
                const std::string name = mImposterName.s.mString + "terrain";
                image->SetName(name.c_str());
            }
            auto *const again = static_cast<nGZSceneGraph::cIImageData *>(mGeneratedRefs[4].Get());
            PersistResKeyVector *const keys = Keys(list);
            SaveInstance(keys, again->GetResource(), opened, group, kFirstInstance);
            instance = kFirstInstance + 1;
        }
        auto image = [&](int member, const char *suffix) {
            auto *const first = static_cast<nGZSceneGraph::cIImageData *>(mGeneratedRefs[member].Get());
            if (!first || !first->HasPixels()) return;
            auto *const named = static_cast<nGZSceneGraph::cIImageData *>(mGeneratedRefs[member].Get());
            {
                const std::string name = mImposterName.s.mString + suffix;
                named->SetName(name.c_str());
            }
            auto *const again = static_cast<nGZSceneGraph::cIImageData *>(mGeneratedRefs[member].Get());
            PersistResKeyVector *const keys = Keys(list);
            SaveInstance(keys, again->GetResource(), opened, group, instance++);
        };
        image(5, "canvas");
        image(6, "terrainLmap");
        auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs());
        if (roofs->GetRoofCount()) image(7, "roofs");
        cImposterString fmt;
        for (int32_t i = 0; i < mSliceCreator.ImageCount(); ++i) {
            auto *const slice = static_cast<nGZSceneGraph::cIImageData *>(mSliceCreator.Image(i));
            if (!slice || !slice->HasPixels()) continue;
            fmt.s.Sprintf("%sslices_%d", mImposterName.s.mString.c_str(), i);
            slice->SetName(fmt.s.mString.c_str());
            PersistResKeyVector *const keys = Keys(list);
            SaveInstance(keys, slice->GetResource(), opened, group, instance++);
        }
        for (uint32_t i = 0; i < mWallAtlases.size(); ++i) {
            auto *const wall = static_cast<nGZSceneGraph::cIImageData *>(mWallAtlases[i].Get());
            if (!wall || !wall->HasPixels()) continue;
            fmt.s.Sprintf("%swalls_%d", mImposterName.s.mString.c_str(), i);
            wall->SetName(fmt.s.mString.c_str());
            PersistResKeyVector *const keys = Keys(list);
            SaveInstance(keys, wall->GetResource(), opened, group, instance++);
        }
        for (uint32_t i = 0; i < mMaterialDefs.size(); ++i) {
            auto *const material = static_cast<nGZSceneGraph::cIMaterialDefinition *>(mMaterialDefs[i].Get());
            PersistResKeyVector *const keys = Keys(list);
            SaveInstance(keys, material->GetResource(), opened, group, kFirstInstance + i);
        }
        nGZSceneGraph::cISGResource *const face = GeometryFace(mGeneratedRefs[0].Get());
        if (face) SaveInstance(Keys(list), face, opened, group, kFirstInstance);
        {
            auto *const shape = static_cast<nGZSceneGraph::cIShape *>(mGeneratedRefs[1].Get());
            PersistResKeyVector *const keys = Keys(list);
            SaveInstance(keys, shape->GetResource(), opened, group, kFirstInstance);
        }
        {
            auto *const node = static_cast<nGZSceneGraph::cIResourceNode *>(mGeneratedRefs[3].Get());
            PersistResKeyVector *const keys = Keys(list);
            SaveInstance(keys, node->GetResource(), opened, group, kFirstInstance);
        }
        FinishKeyList(list, group);
        if (face) face->Release();
    }
    if (list) list->Release();
}

void cLotImposterManager::SaveByName(void *opened, uint32_t group)
{
    cITSPersistResKeyList *const list = MakeKeyList();
    {
        AddImposterDesc(opened, std::bit_cast<void *>(group), reinterpret_cast<KeyList *>(Keys(list)));
        auto image = [&](int member, const char *suffix) {
            auto *const first = static_cast<nGZSceneGraph::cIImageData *>(mGeneratedRefs[member].Get());
            if (!first || !first->HasPixels()) return;
            auto *const again = static_cast<nGZSceneGraph::cIImageData *>(mGeneratedRefs[member].Get());
            const std::string name = mImposterName.s.mString + suffix;
            PersistResKeyVector *const keys = Keys(list);
            SaveNamed(keys, again->GetResource(), name.c_str(), opened);
        };
        image(4, "terrain_txtr");
        image(5, "canvas_txtr");
        image(6, "terrainLmap_txtr");
        auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs());
        if (roofs->GetRoofCount()) image(7, "roofs_txtr");
        cImposterString fmt;
        for (int32_t i = 0; i < mSliceCreator.ImageCount(); ++i) {
            auto *const slice = static_cast<nGZSceneGraph::cIImageData *>(mSliceCreator.Image(i));
            if (!slice || !slice->HasPixels()) continue;
            nGZSceneGraph::cISGResource *const resource = slice->GetResource();
            const char *const prefix = mImposterName.s.mString.c_str();
            const auto *const suffix = static_cast<const char *>(resource->GetRecord18());
            fmt.s.Sprintf("%sslices_%d%s", prefix, i, suffix);
            PersistResKeyVector *const keys = Keys(list);
            SaveNamed(keys, resource, fmt.s.mString.c_str(), opened);
        }
        for (uint32_t i = 0; i < mWallAtlases.size(); ++i) {
            auto *const wall = static_cast<nGZSceneGraph::cIImageData *>(mWallAtlases[i].Get());
            if (!wall || !wall->HasPixels()) continue;
            nGZSceneGraph::cISGResource *const resource =
                static_cast<nGZSceneGraph::cIImageData *>(mWallAtlases[i].Get())->GetResource();
            const char *const prefix = mImposterName.s.mString.c_str();
            const auto *const suffix = static_cast<const char *>(resource->GetRecord18());
            fmt.s.Sprintf("%swalls_%d%s", prefix, i, suffix);
            PersistResKeyVector *const keys = Keys(list);
            SaveNamed(keys, resource, fmt.s.mString.c_str(), opened);
        }
        std::string text;
        for (uint32_t i = 0; i < mMaterialDefs.size(); ++i) {
            nGZSceneGraph::cISGResource *const resource =
                static_cast<nGZSceneGraph::cIMaterialDefinition *>(mMaterialDefs[i].Get())->GetResource();
            const char *const material =
                static_cast<nGZSceneGraph::cIMaterialDefinition *>(mMaterialDefs[i].Get())->GetMaterialName();
            text.assign(material, std::strlen(material));
            const auto *const suffix = static_cast<const char *>(resource->GetRecord18());
            text.append(suffix, std::strlen(suffix));
            PersistResKeyVector *const keys = Keys(list);
            SaveNamed(keys, resource, text.c_str(), opened);
        }
        {
            auto *const shape = static_cast<nGZSceneGraph::cIShape *>(mGeneratedRefs[1].Get());
            const std::string name = mImposterName.s.mString + "imposter_shpe";
            nGZSceneGraph::cISGResource *const resource = shape->GetResource();
            resource->AssignAndSubmit(name.c_str(), static_cast<cIGZUnknown *>(opened));
            resource->SetFlag(1u);
        }
        nGZSceneGraph::cISGResource *const face = GeometryFace(mGeneratedRefs[0].Get());
        if (face) {
            const std::string name = mImposterName.s.mString + "imposter_gmnd";
            face->AssignAndSubmit(name.c_str(), static_cast<cIGZUnknown *>(opened));
            face->SetFlag(1u);
        }
        {
            auto *const node = static_cast<nGZSceneGraph::cIResourceNode *>(mGeneratedRefs[3].Get());
            const std::string name = mImposterName.s.mString + "imposter_cres";
            PersistResKeyVector *const keys = Keys(list);
            SaveNamed(keys, node->GetResource(), name.c_str(), opened);
        }
        FinishKeyList(list, group);
        if (face) face->Release();
    }
    if (list) list->Release();
}

void cLotImposterManager::SaveImposter(const char *text)
{
    void *opened = nullptr;
    const auto *const current = // the current lot's name
        static_cast<const cIGZString *>(
            reinterpret_cast<ifaces::cITSLotInfo *>(
                static_cast<ifaces::cITSGameStateController *>(GetGameStateController())->GetNeighborhoodInfo())
                ->GetFileName());
    const uint32_t length = current->Strlen();
    const char *const lotText = current->Data();
    uint32_t group;
    bool ok;
    {
        cRZString lotName(lotText, length);
        cRZString name(text);
        ok = OpenLotResource(&name, &lotName, &group, &opened);
    }
    if (ok) {
        if (mSaveByName) {
            SaveByName(opened, group);
        } else {
            SaveByInstance(opened, group);
        }
    }
    if (opened) As<cIGZUnknown>(opened)->Release();
}

void cLotImposterManager::WriteImages()
{
    constexpr uint32_t kPngFormat = 0x33;
    constexpr uint32_t kImposterFolderOption = 0x0be3ca74u;
    cImposterImageWriter writer;
    writer.Construct();
    {
        cImposterString name, path, folder;
        appinit::GetAppOptionText(kImposterFolderOption, folder.s.AsInterface(), 1, 0, 0xffffffff);
        {
            const std::string joined = folder.s.mString + mImposterName.s.mString;
            path.s.mString.assign(joined.data(), joined.size());
        }
        auto write = [&](void *image) {
            writer.WriteTop(static_cast<nGZSceneGraph::cIImageData *>(image), name.s.mString.c_str(), kPngFormat);
        };
        for (uint32_t i = 0; i < mWallAtlases.size(); ++i) {
            void *const wall = mWallAtlases[i].Get();
            name.s.Sprintf("%swalls_%d.png", path.s.mString.c_str(), i);
            write(wall);
        }
        for (int32_t i = 0; i < mSliceCreator.ImageCount(); ++i) {
            void *const slice = mSliceCreator.Image(i);
            name.s.Sprintf("%sslices_%d.png", path.s.mString.c_str(), i);
            write(slice);
        }
        if (mGeneratedRefs[4].Get()) {
            // The format has one %s; the name (mImposterName) passed after the folder is unused.
            name.s.Sprintf("%sterrain.png", path.s.mString.c_str(), mImposterName.s.mString.c_str());
            write(mGeneratedRefs[4].Get());
        }
        if (mGeneratedRefs[5].Get()) {
            {
                const std::string joined = path.s.mString + "canvas.png"; // gone before the write
                name.s.mString.assign(joined.data(), joined.size());
            }
            write(mGeneratedRefs[5].Get());
        }
        if (mGeneratedRefs[6].Get()) {
            name.s.Sprintf("%sterrainLmap.png", path.s.mString.c_str(), mImposterName.s.mString.c_str());
            write(mGeneratedRefs[6].Get());
        }
        if (mGeneratedRefs[7].Get()) {
            {
                const std::string joined = path.s.mString + "roofs.png"; // gone before the write
                name.s.mString.assign(joined.data(), joined.size());
            }
            write(mGeneratedRefs[7].Get());
        }
    }
    if (writer.mCodec) writer.mCodec->Release();
    if (writer.mFile) writer.mFile->Release();
}

// ---- row LT2b2e (lane 261112b) ----

namespace {

// 0x7e1d90 (ours, sg/RoofFaces.h): whether a roof kind (the roof's +0x20) is 15, the greenhouse.
bool RoofIsGreenhouse(int32_t kind) { return RoofKindIsGreenhouse(kind); }

// 0x400fb0 (ours, sg/RoofFaces.h): a greenhouse's preview material name from its kind (the roof's +0x2c).
const char *GreenhouseMaterial(int32_t kind) { return GreenhousePreviewMaterialName(kind); }

} // namespace

void cLotImposterManager::AssignMaterials()
{
    static_cast<nGZSceneGraph::cIGeometryNode *>(mGeneratedRefs[0].Get())->Rebuild();
    static_cast<nGZSceneGraph::cIShape *>(mGeneratedRefs[1].Get())->AddPart(mGeneratedRefs[0].Get(), 0);
    {
        auto *const shape = static_cast<nGZSceneGraph::cIShape *>(mGeneratedRefs[1].Get()); // read before the name is built
        const std::string name = mImposterName.s.mString + "TerrainMaterial";
        shape->BindMaterial(name.c_str(), "terrain");
    }
    cImposterString group;
    cImposterString material;
    for (uint32_t i = 0; i < mAtlases.size(); ++i) {
        group.s.Sprintf("walls_%d", i);
        material.s.Sprintf("%sWall%dMaterial", mImposterName.s.mString.c_str(), i);
        static_cast<nGZSceneGraph::cIShape *>(mGeneratedRefs[1].Get())
            ->BindMaterial(material.s.mString.c_str(), group.s.mString.c_str());
    }
    mSliceCreator.AssignMaterials(reinterpret_cast<nGZSceneGraph::cIShape *>(mGeneratedRefs[1].Get()));
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs());
    nTSWorld::RoofIds ids;
    roofs->GetAllRoofIds(&ids);
    // The count asked of a fresh roofs object every time round.
    for (uint32_t i = 0; i < static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs())->GetRoofCount(); ++i) {
        group.s.Sprintf("rooves_%d", i);
        const nTSWorld::tRoofObject *const roof = roofs->GetRoof(static_cast<int32_t>(ids[i]));
        const bool greenhouse = RoofIsGreenhouse(roof->mType);
        auto *const shape = static_cast<nGZSceneGraph::cIShape *>(mGeneratedRefs[1].Get()); // read after the kind is asked
        if (greenhouse) {
            const char *const kind = GreenhouseMaterial(static_cast<int32_t>(roof->mUnidentified2c));
            const std::string name = mImposterName.s.mString + kind;
            shape->BindMaterial(name.c_str(), group.s.mString.c_str());
        } else {
            const std::string name = mImposterName.s.mString + "RoofMaterial";
            shape->BindMaterial(name.c_str(), group.s.mString.c_str());
        }
    }
}

namespace {

constexpr uint32_t kImageClass = 0x1c4a276cu, kImageIid = 0xfc49f6eeu;
constexpr uint32_t kViewerClass = 0xdca76dbbu, kViewerIid = 0x5ca76db6u;
constexpr uint32_t kTextureIid = 0x0b96cc22u; // the render target face of the texture
inline const float *FloorColour() { return ts2_rva_10d9ca4; } // four floats: the clear colour and the light map's frame
inline const float *ViewFrom() { return ts2_rva_100830c; }    // a direction (three floats)
inline const float *UpVector() { return ts2_rva_1008318; }    // a direction (three floats): the viewer looks down it

// A missing image made (the framework fetched, then the slot emptied) as a size x size, one level image of
// format mImageFormat. The size and format members are read after the create.
void CreateImage(fx::CountedRef<cIGZUnknown> &slot, const uint32_t &size, const uint32_t &format)
{
    cIGZCOM *const framework = GZCOM();
    slot.Reset();
    framework->GetClassObject(kImageClass, kImageIid, static_cast<void **>(static_cast<void *>(slot.Address())));
    static_cast<cIImageData *>(slot.Get())->Init(size, size, 1u, format, 1.0f, 1u);
}

// The render target's `source` square copied (CapturePostEffects) into `image`'s top level, size x size, through a
// surface over its memory (counted once, as the original does). The size member is read before the image is asked and
// again (with the source member) after the surface is made.
void CopyRenderTarget(cITSSGSystem *system, cIGZUnknown *imageFace, const uint32_t &size, const uint32_t &source)
{
    auto *const image = static_cast<cIImageData *>(imageFace);
    nRZGraphic4::cMemBlockAsSurface surface;
    surface.AddRef();
    const uint32_t square = size;
    const uint32_t pitch = image->LevelPitch(0);
    void *const format = image->PixelFormat();
    void *const bits = image->LevelData(0);
    surface.Init(bits, format, square, square, pitch);
    const tagRECT from{0, 0, static_cast<LONG>(source), static_cast<LONG>(source)};
    const tagRECT to{0, 0, static_cast<LONG>(size), static_cast<LONG>(size)};
    system->CapturePostEffects(&from, &surface, &to);
}

float UnsignedToFloat(uint32_t value) { return static_cast<float>(static_cast<double>(value)); }

} // namespace

void cLotImposterManager::RenderTextures()
{
    static const char kTargetName[] = "@@PostEffectsTexture@@";
    if (!nGZSceneGraph::TextureManager()->Has(kTargetName)) return;
    nGZSceneGraph::cTextureHandle handle(kTargetName);
    fx::CountedRef<cIGZUnknown> targetRef;
    if (cIGZUnknown *const texture = handle.Get())
        texture->QueryInterface(kTextureIid, static_cast<void **>(static_cast<void *>(targetRef.Address())));
    auto *const target = static_cast<nGZSceneGraph::cIRenderTargetTexture *>(targetRef.Get());
    if (!target) return;
    if (!target->IsCreated()) return;
    const uint32_t width = target->GetDeviceTexture(0)->GetWidth(0);
    const uint32_t height = target->GetDeviceTexture(0)->GetHeight(0);
    if (width < mRenderTargetSize || height < mRenderTargetSize) return;

    // The viewer: one entry rendering into the target, looking down on the lot's 64 x 64 square from 100 up.
    auto *const system = static_cast<cITSSGSystem *>(nTSSG::GetCachedSgSystem());
    auto *const scene = static_cast<cISceneManager *>(system->GetSceneManager())->GetScene();
    fx::CountedRef<cIGZUnknown> viewer;
    GZCOM()->GetClassObject(kViewerClass, kViewerIid, static_cast<void **>(static_cast<void *>(viewer.Address())));
    auto *const camera = reinterpret_cast<nGZSceneGraph::cIViewerRefNode *>(viewer.Get());
    camera->ResizeEntries(1u);
    camera->SetRenderType(4u);
    camera->SetTexture(handle.mId);
    const float targetHeight = UnsignedToFloat(height);
    const float targetWidth = UnsignedToFloat(width);
    const float source = static_cast<float>(static_cast<int32_t>(mRenderTargetSize));
    camera->SetViewport(0u, 0.0f, 0.0f, source / targetWidth, source / targetHeight);
    camera->SetFixedAspect(0u, 1u);
    camera->SetPixelAspect(0u, targetHeight / targetWidth);
    nGZSceneGraph::cViewerClearInfo clear;
    clear.mColor[0] = 1.0f; // the colour preset as the original's frame is (the viewer fills every field)
    clear.mColor[1] = clear.mColor[2] = clear.mColor[3] = 0.0f;
    camera->GetClearInfo(&clear);
    std::memcpy(clear.mColor, FloorColour(), sizeof(clear.mColor));
    clear.mDepth = 1.0f;
    clear.mStencil = 0;
    camera->SetClearInfo(&clear);
    target->Clear(nullptr, clear.mColor, clear.mDepth, clear.mStencil);
    camera->SetOrtho(0u, -32.0f, 32.0f, -32.0f, 32.0f, 50.0f, 150.0f);
    const float position[3] = {32.0f, 32.0f, 100.0f};
    camera->SetTranslation(static_cast<const float *>(position));
    {
        const float *const up = UpVector();
        const float down[3] = {-up[0], -up[1], -up[2]};
        math::Quaternion rotation;
        camera->SetRotation(static_cast<const float *>(
                                       &rotation.SetRotationBetween(ViewFrom(), down)->x));
    }
    scene->AddChild(camera);

    // The ground (with the canvas when mIncludeCanvas) and the floor light map.
    camera->RemoveLayerBits(0xffffffffu);
    camera->AddLayer(mIncludeCanvas ? "Ground" : "GroundNoCanvas");
    camera->Render();
    if (!mGeneratedRefs[4].Get()) CreateImage(mGeneratedRefs[4], mTerrainTextureSize, mImageFormat);
    CopyRenderTarget(system, mGeneratedRefs[4].Get(), mTerrainTextureSize, mRenderTargetSize);
    if (!mGeneratedRefs[6].Get()) CreateImage(mGeneratedRefs[6], mTerrainTextureSize, mImageFormat);
    if (::cTSSliceImposterCreator::LoadTextureImage("floorLightMap_0",
                                                    static_cast<cIImageData *>(mGeneratedRefs[6].Get()),
                                                    true)) // flipped
        ScaleImage(mGeneratedRefs[6].Get(), 1);
    else
        mGeneratedRefs[6].Reset();

    // The roofs, when there are any.
    if (static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs())->GetRoofCount() != 0) {
        camera->RemoveLayerBits(0xffffffffu);
        camera->AddLayer("Roof");
        camera->Render();
        if (!mGeneratedRefs[7].Get()) CreateImage(mGeneratedRefs[7], mAtlasSize, mImageFormat);
        CopyRenderTarget(system, mGeneratedRefs[7].Get(), mAtlasSize, mRenderTargetSize);
    }

    // The slice creator's floor levels, each into its own image.
    camera->RemoveLayerBits(0xffffffffu);
    camera->AddLayer("Floors");
    mSliceCreator.SetLevelSize(mAtlasSize);
    mSliceCreator.PrepareLevels();
    for (uint32_t i = 0; i < mSliceCreator.LevelCount(); ++i) {
        auto *const image = static_cast<cIGZUnknown *>(mSliceCreator.RenderLevel(i, camera, 100.0f));
        CopyRenderTarget(system, image, mAtlasSize, mRenderTargetSize); // not null-checked
    }

    // The walls: every placed slice record on an atlas rendered into its rectangle of the target, the atlas copied out.
    // No layer bits are cleared before this "Walls" (each atlas clears them again).
    camera->AddLayer("Walls");
    nGZSceneGraph::cViewerTargetSize size;
    const int32_t viewWidth = camera->GetTargetSize(&size)->mWidth;
    const int32_t viewHeight = camera->GetTargetSize(&size)->mHeight;
    const int32_t texelsPerAtlas = static_cast<int32_t>(mRenderTargetSize) / static_cast<int32_t>(mAtlasSize);
    const int32_t border = static_cast<int32_t>(mSliceBorderPixels) * texelsPerAtlas;
    mWallAtlases.resize(mAtlases.size());
    for (uint32_t atlas = 0; atlas < mAtlases.size(); ++atlas) {
        target->Clear(nullptr, clear.mColor, clear.mDepth, clear.mStencil);
        camera->RemoveLayerBits(0xffffffffu);
        camera->AddLayer("WallImposter");
        camera->AddLayer("Portals");
        camera->AddLayer("Walls");
        for (uint32_t r = 0; r < mSlices.size(); ++r) {
            const cImposterSliceRecord &slice = mSlices[r];
            if (slice.mTexture != static_cast<int32_t>(atlas) || slice.mLevel < 0) continue;
            // Facing the slice: the viewer's axes (m x up, m, up) with m against the slice's normal, 5 units out.
            float normal[3];
            slice.Normal(normal);
            const float m0 = -normal[0], m1 = -normal[1], m2 = -normal[2];
            const float *const up = UpVector();
            const float matrix[9] = {
                m1 * up[2] - m2 * up[1], m0, up[0],
                m2 * up[0] - m0 * up[2], m1, up[1],
                m0 * up[1] - m1 * up[0], m2, up[2],
            };
            float rotation[4];
            camera->SetRotation(static_cast<const float *>(
                                           nGZSceneGraph::indexedmesh::QuaternionFromMatrix(rotation, matrix)));
            const float out[3] = {AddInOrder(normal[0] * 5.0f, slice.mBottomStart.x),
                                  AddInOrder(slice.mBottomStart.y, normal[1] * 5.0f),
                                  AddInOrder(slice.mBottomStart.height, normal[2] * 5.0f)};
            camera->SetTranslation(static_cast<const float *>(out));
            // The slice's rectangle of the target: its atlas rectangle in mRenderTargetSize texels, shifted by
            // mSliceTexelShift.
            const float scale = static_cast<float>(static_cast<int32_t>(mRenderTargetSize));
            const int32_t x0 = RoundTrick(AddInOrder(scale * slice.mU0, mSliceTexelShift[0]), 0);
            const int32_t x1 = RoundTrick(AddInOrder(scale * slice.mU1, mSliceTexelShift[2]), 0);
            const int32_t y0 = RoundTrick(AddInOrder(scale * slice.mV0, mSliceTexelShift[1]), 0);
            const int32_t y1 = RoundTrick(AddInOrder(scale * slice.mV1, mSliceTexelShift[3]), 0);
            const int32_t w = x1 - x0;
            const int32_t h = y1 - y0;
            const float fw = static_cast<float>(viewWidth);
            const float fh = static_cast<float>(viewHeight);
            float vx = static_cast<float>(x0) / fw, vy = static_cast<float>(y0) / fh;
            float vw = static_cast<float>(w) / fw, vh = static_cast<float>(h) / fh;
            const float length = slice.Length();
            const float tall = static_cast<float>(slice.Height());
            float left = 0.0f, right = length, bottom = 0.0f, top = tall;
            const float aspect = static_cast<float>(slice.mColumns) / length;
            if (HasSliceBorder()) {
                // The border rings drawn too: the viewport and the view widened by them.
                vx = static_cast<float>(x0 - border) / fw;
                vy = static_cast<float>(y0 - border) / fh;
                vw = static_cast<float>(w + 2 * border) / fw;
                vh = static_cast<float>(h + 2 * border) / fh;
                const float texels = static_cast<float>(texelsPerAtlas);
                const float rings = static_cast<float>(static_cast<int32_t>(mSliceBorderPixels));
                const float dx = length * texels / static_cast<float>(w) * rings;
                const float dy = tall * texels / static_cast<float>(h) * rings;
                left = 0.0f - dx;
                right = length + dx;
                bottom = 0.0f - dy;
                top = tall + dy;
            }
            camera->SetViewport(0u, vx, vy, vw, vh);
            camera->SetOrtho(0u, left, right, bottom, top, 4.5f, 5.5f);
            camera->SetPixelAspect(0u, targetHeight * aspect / targetWidth);
            camera->Render();
        }
        if (!mWallAtlases[atlas].Get()) CreateImage(mWallAtlases[atlas], mAtlasSize, mImageFormat);
        CopyRenderTarget(system, mWallAtlases[atlas].Get(), mAtlasSize, mRenderTargetSize);
        CopySliceBorders(static_cast<int32_t>(atlas));
    }
    scene->RemoveChild(camera);

    // The edges faded and the light map framed, in mTerrainTextureSize / 64 texels per tile of the world's extent.
    if (static_cast<int32_t>(mEdgeFadeWidth) > 0) {
        const int32_t tilesX = World()->GetMaxX() + 1;
        const int32_t sx = static_cast<int32_t>(mTerrainTextureSize) / 64 * tilesX;
        const int32_t tilesY = World()->GetMaxY() + 1;
        const int32_t sy = static_cast<int32_t>(mTerrainTextureSize) / 64 * tilesY;
        auto *const ground = static_cast<cIImageData *>(mGeneratedRefs[4].Get());
        if (ground) FadeBorder(static_cast<int32_t>(mEdgeFadeWidth), ground, sx, sy); // mEdgeFadeWidth read again at each fade
        auto *const canvas = static_cast<cIImageData *>(mGeneratedRefs[5].Get());
        if (canvas) FadeBorder(static_cast<int32_t>(mEdgeFadeWidth), canvas, sx, sy);
        if (mGeneratedRefs[6].Get()) {
            FadeBorder(static_cast<int32_t>(mEdgeFadeWidth), static_cast<cIImageData *>(mGeneratedRefs[6].Get()), sx, sy);
            const int32_t imageHeight = static_cast<cIImageData *>(mGeneratedRefs[6].Get())->LevelHeight(0);
            PaintFrame(static_cast<cIImageData *>(mGeneratedRefs[6].Get()), 0,
                       imageHeight - sy, sx - 1, imageHeight - 1, 2, FloorColour(), true);
        }
    }
}

// ---- lane 261112e (row LT2b2f): the snapshots ----

namespace {

cITSCameraControllerManager *ViewService() { return static_cast<cITSCameraControllerManager *>(GetCachedCameraControllerManager()); }
ifaces::cIGZFrameWork *ServiceObject() { return reinterpret_cast<ifaces::cIGZFrameWork *>(RZFramework()); }
cITSSGSystem *SceneGraphSystem() { return static_cast<cITSSGSystem *>(nTSSG::GetCachedSgSystem()); }
cISceneManager *LevelService() { return static_cast<cISceneManager *>(nTSSG::GetCachedLevelService()); }

// Thumbnail exporter slots 48..49 on cTSUIThumbnailService (padded directly from cIGZUnknown so generated
// ifaces::cITSUIThumbnailService growth past slot 44 cannot shift slots 48..49).
class cITSUIThumbnailExporter : public padslots::PadAfter<cIGZUnknown, 45> {
public:
    virtual void AddThumbnail(const uint32_t *record, cIGZBuffer *image, uint32_t unused, uint32_t quality) = 0; // 48
    virtual uint32_t ThumbnailKey(uint32_t counter, int32_t row, bool wallsUp, bool roofsUp) = 0;                // 49
};

// A cRZString in raw memory: constructed by the caller, destroyed by cRZString's destructor.
struct RawString {
    union {
        cRZString s;
    };
    RawString() {}
    RawString(const RawString &) = delete;
    ~RawString() { s.Destruct(); }
};

// A ScopedRef released (not cleared) at the end of the scope.
struct ScopedService {
    ScopedRef ref{nullptr};
    ~ScopedService() { ref.ReleaseObject(); }
};

// The viewer state Capture / ApplyViewerTextures use, its counted cells released last first.
struct ViewerState {
    nGZSceneGraph::ViewerTextureState v;
    ViewerState()
    {
        for (cIGZUnknown *&texture : v.mTextures) texture = nullptr;
        v.mTextureDepthSurface = nullptr;
        v.mHandle = nGZSceneGraph::cTextureHandle::kNone;
    }
    ~ViewerState()
    {
        nGZSceneGraph::cTextureHandle::At(&v.mHandle)->Destroy();
        if (v.mTextureDepthSurface) v.mTextureDepthSurface->Release();
        for (int i = 3; i >= 0; --i)
            if (v.mTextures[i]) v.mTextures[i]->Release();
    }
};

const char *DirectionFormat(int32_t direction)
{
    switch (direction) {
    case 0: return "LotSnapshot_W_%d";
    case 1: return "LotSnapshot_S_%d";
    case 2: return "LotSnapshot_E_%d";
    case 3: return "LotSnapshot_N_%d";
    default: return "LotSnapshot_%d";
    }
}

} // namespace

void cLotImposterManager::Snapshot(bool writeFiles, cRZString *dir)
{
    if (!mGenerateSnapshots && !writeFiles) return;
    cITSCameraControllerManager *const view = ViewService();
    if (!view) return;

    // ORIGINAL-BUG: the 0x8af76dc8 service's answer is used without a null check.
    bool hasTargetManager;
    {
        ScopedRef ref{nullptr};
        if (ifaces::cIGZFrameWork *const services = ServiceObject())
            services->GetSystemService(0x8af76dc8u, 0x4af76d8cu, &ref.mObject);
        hasTargetManager = static_cast<cITSCommonSystem *>(ref.mObject)->GetRenderTargetTextureManager() != nullptr;
        ref.ReleaseObject();
    }
    auto *const camera = static_cast<nGZSceneGraph::cIViewerRefNode *>(view->GetViewer());
    auto *const settings = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs());
    auto *const partA = static_cast<ifaces::cIWallManager *>(SceneGraphSystem()->GetWallManager());
    auto *const objects = static_cast<cIObjectModule *>(SceneGraphSystem()->GetUnidentifiedC0());
    if (!hasTargetManager || !camera || !settings || !roofs || !partA || !objects) return;

    // The two images: the target's copy and the exporter's.
    fx::CountedRef<cIGZUnknown> image;
    {
        cIGZCOM *const framework = GZCOM();
        image.Reset();
        framework->GetClassObject(kImageClass, kImageIid, static_cast<void **>(static_cast<void *>(image.Address())));
    }
    if (!image.Get()) return;
    static_cast<cIImageData *>(image.Get())->Init(mSnapshotWidth, mSnapshotHeight, 1u, 1u, 1.0f, 1u);
    fx::CountedRef<cIGZUnknown> exported;
    {
        cIGZCOM *const framework = GZCOM();
        exported.Reset();
        framework->GetClassObject(0xc470d325u, cIGZBuffer::kIid,
                                  static_cast<void **>(static_cast<void *>(exported.Address())));
    }
    if (!exported.Get()) return;
    if (!static_cast<cIGZBuffer *>(exported.Get())->Init(mSnapshotWidth, mSnapshotHeight, 9u, 0x20u)) return;

    // The lot: its name, its centre and the ground there, its resource.
    cImposterString name;
    if (!CurrentLotName(&name.s)) return;
    const int32_t minX = World()->GetMinX();
    const int32_t maxX = World()->GetMaxX();
    const int32_t minY = World()->GetMinY();
    const float centreX = static_cast<float>(static_cast<double>(minX + 1 + maxX) * 0.5);
    const int32_t maxY = World()->GetMaxY();
    const float centreY = static_cast<float>(static_cast<double>(maxY + (minY + 1)) * 0.5);
    float ground;
    {
        const nTSWorld::WorldPoint point{centreX, centreY, 0};
        ground = static_cast<float>(worldheights::GroundHeightAt(&point));
    }
    fx::CountedRef<cIGZUnknown> resource;
    uint32_t group = 0;
    {
        RawString lotName;
        auto *const gameState = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
        auto *const nhood = reinterpret_cast<ifaces::cITSLotInfo *>(gameState->GetNeighborhoodInfo());
        lotName.s.Construct(*static_cast<const cIGZString *>(nhood->GetFileName()));
        cImposterString nameCopy(name.s.ToChar());
        resource.Reset();
        OpenLotResource(&nameCopy.s, &lotName.s, &group,
                        static_cast<void **>(static_cast<void *>(resource.Address())));
    }

    // The render target, ready and at least mSnapshotWidth x mSnapshotHeight.
    static const char kTargetName[] = "@@PostEffectsTexture@@";
    if (!nGZSceneGraph::TextureManager()->Has(kTargetName)) return;
    nGZSceneGraph::cTextureHandle handle(kTargetName);
    fx::CountedRef<cIGZUnknown> targetRef;
    if (cIGZUnknown *const texture = handle.Get()) {
        targetRef.Reset();
        texture->QueryInterface(kTextureIid, static_cast<void **>(static_cast<void *>(targetRef.Address())));
    }
    auto *const target = static_cast<nGZSceneGraph::cIRenderTargetTexture *>(targetRef.Get());
    if (!target) return;
    if (!target->IsCreated()) return;
    const uint32_t width = target->GetDeviceTexture(0)->GetWidth(0);
    const uint32_t height = target->GetDeviceTexture(0)->GetHeight(0);
    if (width < mSnapshotWidth || height < mSnapshotHeight) return;

    // The exporter (the 0x0bd09b0b service's slot 4, counted).
    cITSSGSystem *const system = SceneGraphSystem();
    fx::CountedRef<cIGZUnknown> exporterRef;
    ScopedService scoped;
    if (ifaces::cIGZFrameWork *const services = ServiceObject())
        services->GetSystemService(0x0bd09b0bu, 0xebd09b07u, &scoped.ref.mObject);
    if (scoped.ref.mObject) {
        if (cIGZUnknown *const found = static_cast<cITSUIServiceManager *>(scoped.ref.mObject)->GetService3()) {
            found->AddRef();
            *exporterRef.Address() = found;
        }
    }
    auto *const exporter = reinterpret_cast<cITSUIThumbnailExporter *>(exporterRef.Get());

    // The files' name: `dir` (or the app's directory option) with a separator, the lot's name, "." + the extension.
    cRZFileName fileName;
    if (writeFiles) {
        RawString directory;
        directory.s.Construct(*dir, 0, 0xffffffffu);
        if (dir->mString.size() == 0)
            appinit::GetAppOptionText(0x0be3ca74u, &directory.s, 1, 0, 0xffffffffu);
        else if (!rzstring::EndsWith(*dir, "\\", 1, true) && !rzstring::EndsWith(*dir, "/", 1, true))
            directory.s.mString.append("\\", 1);
        fileName.SetDrivePath(&directory.s, false);
        fileName.SetName(&name.s, false);
        cRZString dot(".", 1);
        dot.mString.append(mImageExtension.data(), mImageExtension.size());
        {
            const std::string text = std::move(dot.mString);
            RawString extension;
            nTSSG::cObjectStreamAdapters::ConstructRZStringFromStd(&extension.s, nullptr, &text);
            fileName.SetExtension(&extension.s, false);
        }
    }

    // The camera's state kept to be given back.
    ViewerState state;
    nGZSceneGraph::CaptureViewerTextures(&state.v, camera);
    const float viewX = camera->GetEntry(0)->mViewport[0];
    const float viewY = camera->GetEntry(0)->mViewport[1];
    const float viewW = camera->GetEntry(0)->mViewport[2];
    const float viewH = camera->GetEntry(0)->mViewport[3];
    const uint8_t fixedAspect = camera->GetEntry(0)->mFixedAspect;
    const float pixelAspect = camera->GetEntry(0)->mPixelAspect;
    cImposterString lotText(static_cast<cITSCameraGenericController *>(view->GetActiveController())->GetName());
    const uint32_t savedWalls = settings->View();
    const uint32_t savedLevel = settings->Level();
    // Slot 20/19 (IsVisible/SetVisible) are typed as bool in cWorldRoof.h, but the original binary preserves the raw
    // uint8_t byte returned in al across save/restore (tested by LotImposter_Snapshot).
    void *const *roofsVtable = nullptr;
    std::memcpy(&roofsVtable, roofs, sizeof(roofsVtable));
    using IsVisibleByteFn = uint8_t(__thiscall *)(nTSWorld::cIWorldRoof *);
    using SetVisibleByteFn = void(__thiscall *)(nTSWorld::cIWorldRoof *, uint8_t);
    const uint8_t savedRoofs = reinterpret_cast<IsVisibleByteFn>(roofsVtable[20])(roofs);

    // The views: the first the slot-23 service's direction names, then the next ones the view service accepts.
    uint32_t counter = 0;
    uint32_t record[4] = {0, group, 0, 0};
    int32_t direction = -1;
    if (auto *const lot = static_cast<ifaces::cITSLotInfo *>(
            static_cast<ifaces::cITSGameStateController *>(GetGameStateController())->GetNeighborhoodSubInfo()))
        if (void *const neighbour = lot->GetBaseLotInfo())
            direction = static_cast<int32_t>(static_cast<cITSBaseLotInfo *>(neighbour)->GetRotation());
    RawString snapName;
    SnapshotName(&snapName.s, 0, direction);
    const int32_t levels = static_cast<int32_t>(LevelService()->LastFrame());
    bool accepted = view->ActivateController(snapName.s.mString.c_str()) != 0;
    if (!accepted && direction != -1) {
        direction = -1;
        {
            cRZString first("", 0);
            first.Sprintf("LotSnapshot_%d", 0);
            snapName.s.mString = first.mString;
        }
        accepted = view->ActivateController(snapName.s.mString.c_str()) != 0;
    }
    if (accepted) {
        do {
            int32_t count = static_cast<int32_t>(static_cast<uint32_t>(levels) * 2 + 3);
            {
                void *const lot = view->GetActiveController();
                nGZEvent::cVector3fEvent event(centreX, centreY, ground);
                auto *const eventTarget = reinterpret_cast<nGZEvent::cIAbstractBehavior *>(
                    nGZSceneDBAnim::paths::ThroughVbTable(static_cast<uint8_t *>(lot) + 4, 1));
                eventTarget->OnQuery(0xbb661106u, 0u, &event);
            }
            view->Update(0u);
            int32_t row = 0;
            bool roofsUp = false, wallsUp = false;
            reinterpret_cast<SetVisibleByteFn>(roofsVtable[19])(roofs, 0u);
            if (count >= 0) {
                const float targetHeight = UnsignedToFloat(height);
                const float targetWidth = UnsignedToFloat(width);
                const float ratio = targetHeight / targetWidth;
                for (;;) {
                    settings->SetView(wallsUp ? 2u : 0u);
                    settings->SetLevel(row);
                    if (roofsUp) reinterpret_cast<SetVisibleByteFn>(roofsVtable[19])(roofs, 1u);
                    partA->Update();
                    objects->Hide();
                    camera->SetTexture(handle.mId);
                    camera->SetViewport(0u, 0.0f, 0.0f, static_cast<float>(static_cast<int32_t>(mSnapshotWidth)) / targetWidth,
                                       static_cast<float>(static_cast<int32_t>(mSnapshotHeight)) / targetHeight);
                    camera->SetFixedAspect(0u, 1u);
                    camera->SetPixelAspect(0u, ratio);
                    nGZSceneGraph::cViewerClearInfo clear;
                    clear.mColor[0] = 1.0f;
                    clear.mColor[1] = clear.mColor[2] = clear.mColor[3] = 0.0f;
                    camera->GetClearInfo(&clear);
                    clear.mColor[0] = 0.0f;
                    clear.mColor[1] = 1.0f;
                    clear.mColor[2] = clear.mColor[3] = 0.0f;
                    clear.mDepth = 1.0f;
                    clear.mStencil = 0;
                    camera->SetClearInfo(&clear);
                    camera->Render();
                    {
                        nRZGraphic4::cMemBlockAsSurface surface;
                        surface.AddRef();
                        const uint32_t pitch = static_cast<cIImageData *>(image.Get())->LevelPitch(0);
                        const uint32_t w = mSnapshotWidth, h = mSnapshotHeight;
                        void *const format = static_cast<cIImageData *>(image.Get())->PixelFormat();
                        void *const bits = static_cast<cIImageData *>(image.Get())->LevelData(0);
                        surface.Init(bits, format, w, h, pitch);
                        const tagRECT from{0, 0, static_cast<LONG>(mSnapshotWidth), static_cast<LONG>(mSnapshotHeight)};
                        const tagRECT to{0, 0, static_cast<LONG>(mSnapshotWidth), static_cast<LONG>(mSnapshotHeight)};
                        system->CapturePostEffects(&from, &surface, &to);
                    }
                    if (mGenerateSnapshots && resource.Get() && exporter) {
                        record[2] = exporter->ThumbnailKey(counter, row, wallsUp, roofsUp);
                        ::cTSSliceImposterCreator::ConvertImage(static_cast<cIImageData *>(image.Get()), 0,
                                                                static_cast<cIGZBuffer *>(exported.Get()));
                        exporter->AddThumbnail(static_cast<const uint32_t *>(record),
                                               static_cast<cIGZBuffer *>(exported.Get()), 2u, 100u);
                    }
                    if (writeFiles) {
                        cRZString file("", 0);
                        file.Sprintf("%s_Thumbnail_%s_Lev%d_Walls%s_Roof%s", name.s.ToChar(),
                                       snapName.s.mString.c_str(), row, wallsUp ? "Up" : "Down",
                                       roofsUp ? "Up" : "Down");
                        fileName.SetName(&file, false);
                        cImposterImageWriter writer;
                        writer.Construct();
                        {
                            RawString path;
                            fileName.GetFullPath(&path.s);
                            writer.WriteTop(static_cast<cIImageData *>(image.Get()),
                                            path.s.ToChar(), 0x33);
                        }
                        if (writer.mCodec) writer.mCodec->Release();
                        if (writer.mFile) writer.mFile->Release();
                    }
                    --count;
                    if (wallsUp) {
                        if (row == levels) {
                            if (roofsUp) break;
                            roofsUp = true;
                        } else {
                            ++row;
                            wallsUp = false;
                        }
                    } else {
                        wallsUp = true;
                    }
                    if (count < 0) break;
                }
            }
            ++counter;
            {
                cRZString next("", 0);
                next.Sprintf(DirectionFormat(direction), counter);
                snapName.s.mString.assign(next.mString.data(), next.mString.size());
            }
        } while (view->ActivateController(snapName.s.mString.c_str()) != 0);
    }

    // The camera, the view, the roofs and the settings given back.
    nGZSceneGraph::ApplyViewerTextures(camera, &state.v);
    camera->SetViewport(0u, viewX, viewY, viewW, viewH);
    camera->SetFixedAspect(0u, fixedAspect);
    camera->SetPixelAspect(0u, pixelAspect);
    view->ActivateController(lotText.s.mString.c_str());
    reinterpret_cast<SetVisibleByteFn>(roofsVtable[19])(roofs, savedRoofs);
    settings->SetView(savedWalls);
    settings->SetLevel(savedLevel);
    partA->Update();
    objects->Hide();
}

namespace {

constexpr char kNeighbourhoodView[] = "neighbourhoodImposter";

} // namespace

void cLotImposterManager::Generate()
{
    LoadCurrentLot();
    LoadLotImages();
    LoadDefinitions();

    // The scene graph system's view set to "neighbourhoodImposter" (given back after), its parts, the settings, the
    // level and the roofs: walls cut away (2), every level, the roofs shown.
    cITSSGSystem *const system = SceneGraphSystem();
    auto *const view = static_cast<nTSSG::cILightingManager *>(system->GetLightingManager());
    auto *const partA = static_cast<ifaces::cIWallManager *>(system->GetWallManager());
    auto *const objects = static_cast<cIObjectModule *>(system->GetUnidentifiedC0());
    const std::string viewName(view->Name());
    const bool otherView = std::strcmp(viewName.c_str(), kNeighbourhoodView) != 0;
    if (otherView) {
        view->SelectLightSet(kNeighbourhoodView);
        view->Refresh();
    }
    partA->SetWallParamA(0.01f);
    auto *const settings = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    const uint32_t savedWalls = settings->View();
    settings->SetView(2u);
    partA->Update();
    objects->Hide();
    const uint32_t levels = LevelService()->LastFrame();
    const uint32_t savedLevel = settings->Level();
    settings->SetLevel(levels);
    // Slot 20/19 (IsVisible/SetVisible) are typed as bool in cWorldRoof.h, but the original binary preserves the raw
    // uint8_t byte returned in al across save/restore (tested by LotImposter_Generate).
    auto *const roofs = static_cast<nTSWorld::cIWorldRoof *>(World()->GetRoofs());
    void *const *roofsVtable = nullptr;
    std::memcpy(&roofsVtable, roofs, sizeof(roofsVtable));
    using IsVisibleByteFn = uint8_t(__thiscall *)(nTSWorld::cIWorldRoof *);
    using SetVisibleByteFn = void(__thiscall *)(nTSWorld::cIWorldRoof *, uint8_t);
    const uint8_t savedRoofs = reinterpret_cast<IsVisibleByteFn>(roofsVtable[20])(roofs);
    reinterpret_cast<SetVisibleByteFn>(roofsVtable[19])(roofs, 1u);

    // The imposter for the current lot, when there is one.
    cImposterString name;
    if (CurrentLotName(&name.s)) {
        mHeights.clear();
        SetImposterName(name.s.ToChar());
        ComputeLotBounds();
        CreateGenerationServices();
        BuildWallMesh();
        PrepareSliceHeights();
        BuildTerrain();
        DrawRoofs();
        RenderTextures();
        mSliceCreator.SetSize(mSliceSize);
        mSliceCreator.SetTarget(Mesh());
        BuildMaterials();
        AssignMaterials();
        ApplyDefinitionsToObjects();
        PlaceObjectImposters();
        if (mSaveImposter) SaveImposter(name.s.ToChar());
        if (mWriteDebugImages) WriteImages();
        if (mGenerateSnapshots) {
            cImposterString noDirectory;
            Snapshot(false, &noDirectory.s);
        }
    }

    // Everything given back, then the generation's services and state released.
    partA->SetWallParamA(0.15f);
    reinterpret_cast<SetVisibleByteFn>(roofsVtable[19])(roofs, savedRoofs);
    settings->SetView(savedWalls);
    settings->SetLevel(savedLevel);
    partA->Update();
    objects->Hide();
    if (otherView) {
        view->SelectLightSet(viewName.c_str());
        view->Refresh();
    }
    ReleaseGenerationServices();
    ReleaseGenerationState();
}

} // namespace nTSSG
