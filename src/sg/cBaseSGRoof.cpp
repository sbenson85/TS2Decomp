// nTSSG::cBaseSGRoof's own small slots: the parts (src/sg/cBaseSGRoof.h; the grid helpers are in
// cBaseSGRoof.grid.cpp, apart because misc/ClassesRound3.h and the scene-graph node headers both declare
// nGZEvent::cConnectionChangedEvent). Built for speed (/O2), as the original.
#include "sg/cBaseSGRoof.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"
#include "sg/cBoundingVolumeBuilder.h"
#include "sg/cCompactorBuilder.h"
#include "sg/cGeometryNode.h"
#include "sg/cIndexedMeshBuilder.h"
#include "sg/cShape.h"


namespace nTSSG {

static_assert(offsetof(cBaseSGRoof, mMeshBuilder) == 0x8);
static_assert(offsetof(cBaseSGRoof, mShape) == 0xc);
static_assert(offsetof(cBaseSGRoof, mGeometryNode) == 0x10);
static_assert(sizeof(cBaseSGRoof) == 0x14);

namespace {

using nGZSceneGraph::cIBoundingVolumeBuilder;
using nGZSceneGraph::cICompactorBuilder;
using nGZSceneGraph::cIGeometryBuilder;
using nGZSceneGraph::cIGeometryNode;
using nGZSceneGraph::cIIndexedMeshBuilder;
using nGZSceneGraph::cIShape;

// A builder as the node takes it: its virtual base (null stays null).
cIGeometryBuilder *AsPart(cIGeometryBuilder *builder) { return builder; }

} // namespace

cBaseSGRoof::cBaseSGRoof() : mMeshBuilder(nullptr), mShape(nullptr), mGeometryNode(nullptr) {}

// MSVC installs the base table here. Image destructors that inline these releases retain the preceding
// primary table, so callbacks re-entering the scene face during teardown can observe a different receiver.
cBaseSGRoof::~cBaseSGRoof()
{
    if (mGeometryNode) mGeometryNode->Release();
    if (mShape) mShape->Release();
    if (mMeshBuilder) static_cast<cIGeometryBuilder *>(mMeshBuilder)->Release();
}

uint32_t cBaseSGRoof::CreateParts()
{
    cIGZCOM *director = GZCOM();
    if (cIShape *old = mShape) {
        mShape = nullptr;
        old->Release();
    }
    director->GetClassObject(nGZSceneGraph::cShape::kClassId, cIShape::kIid, reinterpret_cast<void **>(&mShape));

    director = GZCOM();
    if (cIGeometryNode *old = mGeometryNode) {
        mGeometryNode = nullptr;
        old->Release();
    }
    return director->GetClassObject(nGZSceneGraph::cGeometryNode::kTypeId, cIGeometryNode::kIid,
                                    reinterpret_cast<void **>(&mGeometryNode));
}

void cBaseSGRoof::AddBuilders()
{
    cIGZCOM *director = GZCOM();
    if (cIIndexedMeshBuilder *old = mMeshBuilder) {
        mMeshBuilder = nullptr;
        static_cast<cIGeometryBuilder *>(old)->Release();
    }
    director->GetClassObject(nGZSceneGraph::cIndexedMeshBuilder::kClassId, cIIndexedMeshBuilder::kIid,
                             reinterpret_cast<void **>(&mMeshBuilder));
    mGeometryNode->AddPart(AsPart(mMeshBuilder));

    cICompactorBuilder *compactor = nullptr;
    GZCOM()->GetClassObject(nGZSceneGraph::cCompactorBuilder::kClassId, cICompactorBuilder::kIid,
                               reinterpret_cast<void **>(&compactor));
    cIBoundingVolumeBuilder *bounds = nullptr;
    GZCOM()->GetClassObject(nGZSceneGraph::cBoundingVolumeBuilder::kClassId, cIBoundingVolumeBuilder::kIid,
                               reinterpret_cast<void **>(&bounds));
    mGeometryNode->AddPart(AsPart(compactor));
    mGeometryNode->AddPart(AsPart(bounds));

    // The two locals go in reverse order of their making.
    if (bounds) static_cast<cIGeometryBuilder *>(bounds)->Release();
    if (compactor) static_cast<cIGeometryBuilder *>(compactor)->Release();
}

void cBaseSGRoof::ClearParts() { mGeometryNode->ClearParts(); }

} // namespace nTSSG
