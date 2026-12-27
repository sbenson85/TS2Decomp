#include "hook/hooks.h"
#include "sg/cTerrainGeometryNode.h"

#include <new>

namespace {

using TerrainNode = nTSSG::cTerrainGeometryNode;

struct Adapters {
    static TerrainNode *__fastcall ConstructTerrainNode(TerrainNode *self, void *, int32_t kind, nTSSG::cTerrainGeometryData *data, uint32_t)
    {
        return ::new (self) TerrainNode(kind, data);
    }
    static void __fastcall Destruct(TerrainNode *self, void *) { self->TerrainNode::~TerrainNode(); }
    static TerrainNode *__fastcall DeletingDestruct(TerrainNode *self, void *, uint32_t flags)
    {
        self->TerrainNode::~TerrainNode();
        if (flags & 1) ::operator delete(self, TerrainNode::kSize);
        return self;
    }
    static void __fastcall Rebuild(TerrainNode *self, void *) { self->TerrainNode::Rebuild(); }
    static void __fastcall EnsureVertexFormat(TerrainNode *self, void *) { self->EnsureVertexFormat(); }
    static void __fastcall BuildElements(TerrainNode *self, void *) { self->BuildElements(); }
    static void __fastcall BuildVertices(TerrainNode *self, void *, nTSSG::cTerrainGeometryData::cSubset *subset)
    {
        self->BuildVertices(subset);
    }
    static void __fastcall BuildShape(TerrainNode *self, void *) { self->BuildShape(); }
    static void __fastcall MakeDeviceBuffers(TerrainNode *self, void *) { self->MakeDeviceBuffers(); }
};

const HookSpec kHooks[] = {
    {"nTSSG_cTerrainGeometryNode_Construct", 0x3b97f0, 32, 0xf8fd4102, reinterpret_cast<void *>(&Adapters::ConstructTerrainNode)},
    {"nTSSG_cTerrainGeometryNode_Destruct", 0x3b99c0, 32, 0x4e5763ba, reinterpret_cast<void *>(&Adapters::Destruct)},
    {"nTSSG_cTerrainGeometryNode_DeletingDestruct", 0x3b9a90, 32, 0x980f2e9e, reinterpret_cast<void *>(&Adapters::DeletingDestruct)},
    {"nTSSG_cTerrainGeometryNode_Rebuild", 0x3ba340, 32, 0x2e004309, reinterpret_cast<void *>(&Adapters::Rebuild)},
    {"nTSSG_cTerrainGeometryNode_EnsureVertexFormat", 0x3babf0, 32, 0x90592a2f, reinterpret_cast<void *>(&Adapters::EnsureVertexFormat)},
    {"nTSSG_cTerrainGeometryNode_BuildElements", 0x3b9dd0, 32, 0xb35bea13, reinterpret_cast<void *>(&Adapters::BuildElements)},
    {"nTSSG_cTerrainGeometryNode_BuildVertices", 0x3baa40, 32, 0x140fa94e, reinterpret_cast<void *>(&Adapters::BuildVertices)},
    {"nTSSG_cTerrainGeometryNode_BuildShape", 0x3b9ad0, 32, 0x2f390915, reinterpret_cast<void *>(&Adapters::BuildShape)},
    {"nTSSG_cTerrainGeometryNode_MakeDeviceBuffers", 0x3ba520, 32, 0x2ea9dce6, reinterpret_cast<void *>(&Adapters::MakeDeviceBuffers)},
};
REGISTER_HOOKS(kHooks);

} // namespace
