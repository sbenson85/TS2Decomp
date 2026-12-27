// nTSSG::cLightSnowGeometryNode (lane 261127m): the constructor, destructor and slots. Layout and faces:
// src/sg/cLightSnowGeometryNode.h; the builders (the groups, the elements, the device buffers):
// src/sg/cLightSnowGeometryBuild.cpp.
#include "sg/cLightSnowGeometryNode.h"

#include "game/game.h"
#include "game/original.h"
#include "gz/GraphicServices.h" // GetCurrentDeviceCached, the formats and declarations managers
#include "gz/cDeviceDX.h"
#include "gz/cDeviceStateDX.h"
#include "gz/cEventFaces.h" // nGZEvent::NullEventVTable
#include "gz/cSurfaceDX.h"
#include "gz/cVertexArrayDX.h"
#include "ifaces/cIGZPersistReader.h"
#include "ifaces/cIGZPersistWriter.h"
#include "misc/SmallVirtuals.h" // cNullEvent
#include "rz/StaticGetters2.h"  // ServiceCell
#include "sg/cIGeometryRender.h"
#include "sg/cObjectGraphNodeImpl.h" // NewTypeName
#include "world/WorldService.h"      // CachedWorldDB
#include "world/cWorldDB.h"

#include <cstring>
#include <new>

namespace nTSSG {

using nGZSceneGraph::cGeometryNode;
using nGZSceneGraph::cGeometryRenderContext;

static_assert(sizeof(cLightSnowGeometryNode) == cLightSnowGeometryNode::kSize, "cLightSnowGeometryNode size");
static_assert(offsetof(cLightSnowGeometryNode, mFormat) == 0x12c, "format");
static_assert(offsetof(cLightSnowGeometryNode, mDeclaration) == 0x130, "declaration");
static_assert(offsetof(cLightSnowGeometryNode, mSoftware) == 0x134, "software");
static_assert(offsetof(cLightSnowGeometryNode, mLevel) == 0x138, "level");
static_assert(offsetof(cLightSnowGeometryNode, mStrideX) == 0x13c, "stride x");
static_assert(offsetof(cLightSnowGeometryNode, mGroups) == 0x144, "groups");
static_assert(offsetof(cLightSnowGeometryNode, mSubsetNames) == 0x14c, "subset names");
static_assert(offsetof(cLightSnowGeometryNode, mIndexBase) == 0x154, "index base");
static_assert(offsetof(LightSnowGroup, mIndices) == 0x0c, "group indices");

namespace {
constexpr uint32_t kPositionUsage = 0x5b830781; // the format's elements: the position (type 2, three floats)
constexpr uint32_t kTexCoordUsage = 0xbb8307ab; // and the light map's coordinates (type 1, two floats)
} // namespace

// ---- construction ----
// User-provided (not defaulted): MSVC gives the virtual bases their vtordisps only then.
cLightSnowGeometryNode::cLightSnowGeometryNode() {}
cLightSnowGeometryNode::~cLightSnowGeometryNode() {}

cILightSnowGeometryNode *__cdecl cLightSnowGeometryNode::Create()
{
    return static_cast<cILightSnowGeometryNode *>(new cLightSnowGeometryNode);
}

// ---- cIGZUnknown ----
bool cLightSnowGeometryNode::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid == cILightSnowGeometryNode::kIid) {
        cILightSnowGeometryNode *const face = this;
        *out = face;
        face->AddRef();
        return true;
    }
    return cGeometryNode::QueryInterface(iid, out);
}

// ---- cIGeometryNode ----
void cLightSnowGeometryNode::Rebuild()
{
    mSubsets.clear();
    mElements.clear();
    mRecords.clear();
    if (!mSoftware) {
        mIndexArray.Reset();
        mVertexArray.Reset();
        mSecondStreamArray.Reset();
        ReleaseElementResources();
    }
    BuildElements();
    if (!mSoftware && !mGroups.empty()) MakeDeviceBuffers();
    nGZEvent::cNullEvent event;
    NotifyListeners(kBuiltEvent, 0, &event);
    AskListeners(kBuiltQuery, 0, &event);
}

// ---- the persist face ----
void cLightSnowGeometryNode::Read(ifaces::cIGZPersistReader *reader)
{
    cPersistTypeInfo info;
    reader->ReadTypeInfo(&info);
    cGeometryNode::Read(reader);
    if (info.mName) info.mName->Release();
}

cPersistTypeInfo cLightSnowGeometryNode::GetTypeInfo()
{
    cPersistTypeInfo info;
    info.mName = nGZSceneGraph::NewTypeName("cLightSnowGeometryNode");
    info.mTypeId = kTypeId;
    info.mVersion = kVersion;
    return info;
}

void cLightSnowGeometryNode::Write(ifaces::cIGZPersistWriter *writer)
{
    {
        cPersistTypeInfo info = cLightSnowGeometryNode::GetTypeInfo();
        writer->WriteTypeInfo(&info);
        if (info.mName) info.mName->Release();
    }
    cGeometryNode::Write(writer);
}

// ---- cIGeometryRender ----
bool cLightSnowGeometryNode::IsSupported(uint32_t what)
{
    if (!mSoftware) return cGeometryNode::IsSupported(what);
    if (!mDeclaration.mPtr || !mDeclaration.mPtr->IsCreated()) {
        auto *const manager =
            static_cast<nGZGraphic4::cIVertexDeclarationsManagerDX *>(nGZGraphic4::GetVertexDeclarationsManagerCached());
        mDeclaration.Reset();
        manager->GetDeclaration(nGZGraphic4::GetCurrentDeviceCached(), mFormat.mPtr, &mDeclaration.mPtr);
    }
    return mDeclaration.mPtr && mDeclaration.mPtr->IsCreated();
}

void cLightSnowGeometryNode::Begin(uint32_t index, cGeometryRenderContext *context, uint32_t first)
{
    if (!mSoftware) {
        cGeometryNode::Begin(index, context, first);
        return;
    }
    const nGZSceneGraph::cGeometryNodeElement &element = mElements[index];
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, int32_t(first), 0, element.mVertexCount,
                                           mIndexBase);
}

uint32_t cLightSnowGeometryNode::Render(uint32_t index, cGeometryRenderContext *context, uint8_t hardware, uint32_t flag)
{
    if (!mSoftware) return cGeometryNode::Render(index, context, hardware, flag);
    nGZGraphic4::cIDynamicVertexArray *const vertices = hardware ? context->mVertices : context->mVerticesB;
    nGZGraphic4::cIDynamicVertexArray *const indices = hardware ? context->mIndices : context->mIndicesB;
    vertices->GetCapacity(); // both asked and the answers dropped
    indices->GetCapacity();
    const nGZSceneGraph::cGeometryNodeElement &element = mElements[index];
    std::map<std::string, int32_t, cGeometryNameLess>::const_iterator name;
    {
        const std::string key(element.mName.mCell.GetText());
        name = mSubsetNames.find(key);
    }
    if (name == mSubsetNames.end()) return 0xffffffff;
    // ORIGINAL-BUG: a key with no group is not checked: the map's head (its unset value) is drawn.
    const LightSnowGroup &group = mGroups.find(name->second)->second;
    const uint32_t vertexCount = uint32_t(int32_t(group.mVertices.size()));
    const uint32_t indexCount = uint32_t(int32_t(group.mIndices.size()));
    const uint32_t firstVertex = vertices->Reserve(kVertexStride, vertexCount);
    const uint32_t firstIndex = indices->Reserve(2, indexCount);
    std::memcpy(vertices->Lock(1, 0, 0), group.mVertices.data(), vertexCount * sizeof(LightSnowVertex));
    vertices->Unlock();
    std::memcpy(indices->Lock(1, 0, 0), group.mIndices.data(), indexCount * sizeof(uint16_t));
    indices->Unlock();
    context->mState->SetVertexDeclaration(mDeclaration.mPtr);
    context->mState->SetStreamSource(0, vertices, kVertexStride, 0);
    context->mState->SetIndices(indices);
    context->mDevice->DrawIndexedPrimitive(element.mPrimitiveType, element.mPrimitiveCount, int32_t(firstVertex), 0,
                                           element.mVertexCount, firstIndex);
    mIndexBase = firstIndex;
    return firstVertex;
}

// ---- cILightSnowGeometryNode ----
void cLightSnowGeometryNode::PrepareFormat()
{
    if (!mFormat.mPtr) {
        using nGZGraphic4::cIVertexFormatsManager;
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())->BeginFormat();
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())
            ->AddElement(0, 2, kPositionUsage, 0);
        static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached())
            ->AddElement(0, 1, kTexCoordUsage, 0);
        auto *const manager = static_cast<cIVertexFormatsManager *>(nGZGraphic4::GetVertexFormatsManagerCached());
        mFormat.Reset();
        manager->EndFormat(&mFormat.mPtr);
    }
    cGeometryNode::Reset();
    StoreWorldBounds(worldsvc::CachedWorldDB());
}

// The world's bounds as the render info's box (+0x60 .. +0x77), the min x, min y, bottom, then max x, max y, top, each
// asked of the world in that order; the box record made once and given them.
void cLightSnowGeometryNode::StoreWorldBounds(nTSWorld::cIWorldDB *world)
{
    float *const box = &mRenderInfo.mBox.min.x;
    box[0] = world->GetMinXF();
    box[1] = world->GetMinYF();
    box[2] = world->GetLevelBottom();
    box[3] = world->GetMaxXF();
    box[4] = world->GetMaxYF();
    box[5] = world->GetLevelTop();
    if (mBoundingBoxes.empty()) {
        mBoundingBoxes.resize(1);
        mBoundsRecords = mBoundingBoxes.data();
        mBoundsInfo = 1;
    }
    std::memcpy(mBoundingBoxes.data(), &mRenderInfo.mBox, sizeof(nGZSceneGraph::cGeometryNodeRecord24));
}

void cLightSnowGeometryNode::ClearGroups()
{
    mGroups.clear();
    mSubsetNames.clear();
}

void cLightSnowGeometryNode::Generate()
{
    cGeometryNode::Reset();
    ClearGroups(); // the original calls slot 5 through this face; nothing overrides it
    if (mLevel == 0) {
        BuildGround();
        BuildGroundIndices();
        BuildSnowTiles(true);
        BuildFloorTiles();
    } else {
        BuildSnowTiles(false);
    }
}

bool cLightSnowGeometryNode::ListSubsetNames(GeometrySubsetNames *out)
{
    for (auto it = mSubsetNames.begin(); it != mSubsetNames.end(); ++it) {
        {
            const GeometrySubsetName blank;
            out->push_back(blank);
        }
        {
            const SubsetString full(it->first.c_str());
            out->back().mName = full;
        }
        out->back().mValue = uint32_t(it->second);
    }
    return !out->empty();
}

// ---- the hook adapters ----
cLightSnowGeometryNode *__fastcall cLightSnowGeometryNodeAdapters::Construct(Self *self, void *, uint32_t)
{
    return ::new (self) cLightSnowGeometryNode;
}
void __fastcall cLightSnowGeometryNodeAdapters::Destruct(Self *self, void *)
{
    self->cLightSnowGeometryNode::~cLightSnowGeometryNode();
}
cLightSnowGeometryNode *__fastcall cLightSnowGeometryNodeAdapters::DeletingDestruct(Self *self, void *, uint32_t flags)
{
    self->cLightSnowGeometryNode::~cLightSnowGeometryNode();
    if (flags & 1) ::operator delete(self, cLightSnowGeometryNode::kSize);
    return self;
}
bool __fastcall cLightSnowGeometryNodeAdapters::QueryInterface(Self *self, void *, uint32_t iid, void **out)
{
    return self->cLightSnowGeometryNode::QueryInterface(iid, out);
}
void __fastcall cLightSnowGeometryNodeAdapters::Rebuild(Self *self, void *) { self->cLightSnowGeometryNode::Rebuild(); }
cPersistTypeInfo *__fastcall cLightSnowGeometryNodeAdapters::GetTypeInfo(void *face, void *, cPersistTypeInfo *out)
{
    *out = FromFace(face, kPersistOffset)->cLightSnowGeometryNode::GetTypeInfo();
    return out;
}
void __fastcall cLightSnowGeometryNodeAdapters::Write(void *face, void *, ifaces::cIGZPersistWriter *writer)
{
    FromFace(face, kPersistOffset)->cLightSnowGeometryNode::Write(writer);
}
void __fastcall cLightSnowGeometryNodeAdapters::Begin(void *face, void *, uint32_t index, cGeometryRenderContext *context,
                                                      uint32_t first)
{
    FromFace(face, kRenderOffset)->cLightSnowGeometryNode::Begin(index, context, first);
}
uint32_t __fastcall cLightSnowGeometryNodeAdapters::Render(void *face, void *, uint32_t index,
                                                           cGeometryRenderContext *context, uint32_t hardware,
                                                           uint32_t flag)
{
    return FromFace(face, kRenderOffset)->cLightSnowGeometryNode::Render(index, context, uint8_t(hardware), flag);
}
void __fastcall cLightSnowGeometryNodeAdapters::PrepareFormat(void *face, void *)
{
    FromFace(face, kFaceOffset)->cLightSnowGeometryNode::PrepareFormat();
}
void __fastcall cLightSnowGeometryNodeAdapters::ClearGroups(void *face, void *)
{
    const int32_t vtordisp = *reinterpret_cast<const int32_t *>(static_cast<uint8_t *>(face) - 4);
    FromFace(static_cast<uint8_t *>(face) - vtordisp, kFaceOffset)->cLightSnowGeometryNode::ClearGroups();
}
void __fastcall cLightSnowGeometryNodeAdapters::Generate(void *face, void *)
{
    FromFace(face, kFaceOffset)->cLightSnowGeometryNode::Generate();
}
void __fastcall cLightSnowGeometryNodeAdapters::SetLevel(void *face, void *, int32_t level)
{
    FromFace(face, kFaceOffset)->cLightSnowGeometryNode::SetLevel(level);
}
bool __fastcall cLightSnowGeometryNodeAdapters::ListSubsetNames(void *face, void *, GeometrySubsetNames *out)
{
    return FromFace(face, kFaceOffset)->cLightSnowGeometryNode::ListSubsetNames(out);
}
void __fastcall cLightSnowGeometryNodeAdapters::BuildElements(Self *self, void *) { self->BuildElements(); }
void __fastcall cLightSnowGeometryNodeAdapters::BuildGround(Self *self, void *) { self->BuildGround(); }
void __fastcall cLightSnowGeometryNodeAdapters::BuildSnowTiles(Self *self, void *, uint32_t snowOnly)
{
    self->BuildSnowTiles(uint8_t(snowOnly) != 0);
}
void __fastcall cLightSnowGeometryNodeAdapters::BuildFloorTiles(Self *self, void *) { self->BuildFloorTiles(); }
void __fastcall cLightSnowGeometryNodeAdapters::BuildGroundIndices(Self *self, void *) { self->BuildGroundIndices(); }
void __fastcall cLightSnowGeometryNodeAdapters::MakeDeviceBuffers(Self *self, void *) { self->MakeDeviceBuffers(); }
void __fastcall cLightSnowGeometryNodeAdapters::ValidateIndices(Self *self, void *) { self->ValidateIndices(); }

} // namespace nTSSG
