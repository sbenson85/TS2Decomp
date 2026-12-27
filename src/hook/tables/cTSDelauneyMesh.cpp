#include "hook/hooks.h"
#include "sg/cTSDelauneyMesh.h"

namespace {

using Mesh = cTSDelauneyMesh;
using A = cTSDelauneyMeshAdapters;

const HookSpec kHooks[] = {
    {"cTSDelauneyMesh_Vertex_Less", 0xb54650, 32, 0x8bc3a792, MemberAddress(&Mesh::Vertex::operator<)},
    {"cTSDelauneyMesh_Vertex_Quadrant", 0xb55430, 32, 0x3c81023f, MemberAddress(&Mesh::Vertex::Quadrant)},
    {"cTSDelauneyMesh_Vertex_CompareAngle", 0xb54f80, 32, 0xe71d8e11, MemberAddress(&Mesh::Vertex::CompareAngle)},
    {"cTSDelauneyMesh_Vertex_CompareAngleAbout", 0xb54ec0, 32, 0xef1e60b4, MemberAddress(&Mesh::Vertex::CompareAngleAbout)},
    {"cTSDelauneyMesh_Triangle_Construct", 0xb545d0, 32, 0xd59f47da, MemberAddress(&Mesh::Triangle::Construct)},
    {"cTSDelauneyMesh_Triangle_Encloses", 0xb54e80, 32, 0x8d28dee9, MemberAddress(&Mesh::Triangle::Encloses)},
    {"cTSDelauneyMesh_Triangle_LargestVertex", 0xb55410, 32, 0xfdd791b2, MemberAddress(&Mesh::Triangle::LargestVertex)},
    {"cTSDelauneyMesh_VertexSet_FindLowerBound", 0xb53840, 32, 0xe189969e, MemberAddress(&Mesh::VertexSet::FindLowerBound)},
    {"cTSDelauneyMesh_VertexSet_FindHint", 0xb53620, 32, 0xcb23aaf1, MemberAddress(&Mesh::VertexSet::FindHint)},
    {"cTSDelauneyMesh_VertexArray_AssignCounted", 0xb53430, 32, 0x5226ebeb, MemberAddress(&Mesh::VertexArray::AssignCounted)},
    {"cTSDelauneyMesh_IndexArray_AssignCounted", 0xb53290, 32, 0x45d23589, MemberAddress(&Mesh::IndexArray::AssignCounted)},
    {"cTSDelauneyMesh_TriangleList_PushBack", 0xb55800, 32, 0xe22f4043, MemberAddress(&Mesh::TriangleList::PushBack)},
    {"cTSDelauneyMesh_AngleLessRef_Call", 0xb53220, 32, 0x8cc0663c, MemberAddress(&Mesh::AngleLessRef::operator())},
    {"cTSDelauneyMesh_SortUnchecked", 0xb54250, 32, 0x84176549, reinterpret_cast<void *>(&Mesh::SortUnchecked)},
    {"cTSDelauneyMesh_PartitionByMedianGuess", 0xb53c60, 32, 0xe18e51dc, reinterpret_cast<void *>(&Mesh::PartitionByMedianGuess)},
    {"cTSDelauneyMesh_GuessMedian", 0xb538a0, 32, 0xe6f7dbdf, reinterpret_cast<void *>(&Mesh::GuessMedian)},
    {"cTSDelauneyMesh_PopHeapHoleByIndex", 0xb540a0, 32, 0x7ec0d3b5, reinterpret_cast<void *>(&Mesh::PopHeapHoleByIndex)},
    {"cTSDelauneyMesh_MakeHeap", 0xb53ac0, 32, 0x4eefa03d, reinterpret_cast<void *>(&Mesh::MakeHeap)},
    {"cTSDelauneyMesh_CopyVertices", 0xb54480, 32, 0xfd2aae17, reinterpret_cast<void *>(&Mesh::CopyVertices)},
    {"cTSDelauneyMesh_CopyIndices", 0xb51000, 32, 0x7167e1bf, reinterpret_cast<void *>(&Mesh::CopyIndices)},
    {"cTSDelauneyMesh_VertexCount", 0xb55480, 32, 0x2b628662, MemberAddress(&Mesh::VertexCount)},
    {"cTSDelauneyMesh_vf0", 0xb54680, 32, 0x57f7d43d, reinterpret_cast<void *>(&A::DeletingDestructor)},
    {"cTSDelauneyMesh_Construct", 0xb544f0, 32, 0x010d7829, reinterpret_cast<void *>(&A::Construct)},
    {"cTSDelauneyMesh_Destruct", 0xb545f0, 32, 0x648060f0, reinterpret_cast<void *>(&A::Destruct)},
    {"cTSDelauneyMesh_AddPoint", 0xb546a0, 32, 0x87fcc91d, MemberAddress(&Mesh::AddPoint)},
    {"cTSDelauneyMesh_Circumcircle", 0xb55000, 32, 0x238485f0, MemberAddress(&Mesh::Circumcircle)},
    {"cTSDelauneyMesh_SuperTriangle", 0xb55250, 32, 0x53cfd82e, MemberAddress(&Mesh::SuperTriangle)},
    {"cTSDelauneyMesh_Insert", 0xb54870, 32, 0x76556c95, MemberAddress(&Mesh::Insert)},
    {"cTSDelauneyMesh_Triangulate", 0xb54d10, 32, 0xfd944fb4, MemberAddress(&Mesh::Triangulate)},
    {"cTSDelauneyMesh_ResetUvSets", 0xb554b0, 32, 0xdd956d7a, MemberAddress(&Mesh::ResetUvSets)},
    {"cTSDelauneyMesh_SetUv", 0xb55530, 32, 0x624e5d9f, MemberAddress(&Mesh::SetUv)},
    {"cTSDelauneyMesh_Emit", 0xb55570, 32, 0x8644dc31, MemberAddress(&Mesh::Emit)},
};
REGISTER_HOOKS(kHooks);

} // namespace
