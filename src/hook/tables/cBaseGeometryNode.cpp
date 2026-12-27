#include "hook/hooks.h"
#include "sg/cBaseGeometryNode.h"

namespace {

using A = nTSSG::cBaseGeometryNodeAdapters;

const HookSpec kHooks[] = {
    {"nTSSG_cBaseGeometryNode_AddElement", 0x3f48a0, 32, 0xfbc47027, reinterpret_cast<void *>(&A::AddElement)},
    {"nTSSG_cBaseGeometryNode_ComputeBounds", 0x3f4550, 32, 0xcf4ff2d1, reinterpret_cast<void *>(&A::ComputeBounds)},
    {"nTSSG_cBaseGeometryNode_AddGroup", 0x3f4620, 32, 0x06fbf18c, reinterpret_cast<void *>(&A::AddGroup)},
    {"nTSSG_cBaseGeometryNode_CopyElement", 0x3f47d0, 32, 0x9daf250f, reinterpret_cast<void *>(&A::CopyElement)},
    {"nTSSG_cBaseGeometryNode_GroupBounds", 0x3f4ba0, 32, 0x8dad25c2, reinterpret_cast<void *>(&A::GroupBounds)},
    {"nTSSG_cBaseGeometryNode_DeletingDestruct", 0x315a10, 32, 0x358a763d, reinterpret_cast<void *>(&A::DeletingDestruct)},
    {"nTSSG_LotGeometryVertexFormat", 0x3bba30, 32, 0x67569aa3, reinterpret_cast<void *>(&nTSSG::LotGeometryVertexFormat)},
    {"nTSSG_CopyWords4", 0x3f4300, 32, 0xb96d9e41, reinterpret_cast<void *>(&nTSSG::CopyWords4)},
    {"nTSSG_CopyWords8", 0x3f4330, 32, 0xb7650a9a, reinterpret_cast<void *>(&nTSSG::CopyWords8)},
    {"nTSSG_CopyWords12", 0x3f4360, 32, 0x3660565e, reinterpret_cast<void *>(&nTSSG::CopyWords12)},
    {"nTSSG_AppendIndexRange", 0x314290, 32, 0x60539b04, reinterpret_cast<void *>(&nTSSG::AppendIndexRange)},
    {"nTSSG_AppendWordRange", 0x3bb550, 32, 0x60539b04, reinterpret_cast<void *>(&nTSSG::AppendWordRange)},
    {"nTSSG_FillLotGeometryBuffers", 0x3bbf30, 32, 0x605c59ba, reinterpret_cast<void *>(&nTSSG::FillLotGeometryBuffers)},
};
REGISTER_HOOKS(kHooks);

} // namespace
