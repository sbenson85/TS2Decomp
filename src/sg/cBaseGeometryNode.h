#pragma once
// nTSSG::cBaseGeometryNode (lane 261113e, scenegraph LT3a-base): the world's geometry node base. Nine classes derive from
// it (cAwningGeometryNode, cCurvedPoolGeometryNode, cFenceGeometryNode, cMergedGeometryNode, cNHoodFloraGeometryNode,
// cPoolGeometryNode, cRugGeometryNode, cTerrainCutoutObjectGeometryNode and itself): their vtables share its slots 51-55,
// the bodies below (its own vtable 0xdb7d80, 56 slots; slot 50 the deleting destructor 0x315a10).
//
//   class cBaseGeometryNode : public nGZSceneGraph::cGeometryNode
//   +0x000 .. +0x12b the cGeometryNode part (sg/cGeometryNode.h)
//   +0x12c a group's bounds by name (slot 55's cache)
//
// The slots fill cGeometryNode's draw elements (+0x78), their vertex records (+0x84) and its subset map (+0x44) from
// the derived class's groups, and copy a lot geometry buffers' vertex streams into a locked vertex buffer.
#include "compgeom/CompGeom.h"
#include "gz/cVertexFormat.h"
#include "sg/cGeometryIterators.h"
#include "sg/cGeometryNode.h"
#include "sg/cLotSkirt.h" // LotGeometryBuffers
#include "rz/GameAllocator.h" // GZServiceAllocator

#include <bitset>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <vector>

namespace nTSSG {

using nGZCompGeom::BoundBox;

// The +0x12c map's order: case-insensitive (_stricmp over the texts). Its lower bound 0x2eb8c0 is the image's one body
// for every map ordered so; it and the map's operator[] 0x3f43a0 are STL instantiations (library).
struct cGeometryNameLess {
    bool operator()(const std::string &a, const std::string &b) const { return _stricmp(a.c_str(), b.c_str()) < 0; }
};

// 0x3bba30 (__cdecl): the vertex format for a lot geometry buffers' flag word (LotGeometryBuffers::mCount, read as a
// bitset), made through the vertex formats manager into *out when *out is null (nothing otherwise): stream 0 holds the
// position (three floats), then for bit 0 the normal (three floats), for bits 1..4 texture coordinates 0..3 (two
// floats), for bits 5..6 colours 0..1. Its callers are the world lot's (0x331d10) and cMergedGeometryNode's.
void __cdecl LotGeometryVertexFormat(const uint32_t *flags, nGZGraphic4::cIVertexFormat **out);

// 0x314290 (__cdecl, 154 B; lane 261113f, row LT3a2): a counted 16-bit index range appended to a vector, as the vector
// copies of GeometryRangeCopy.h do (the cursor brought back to begin first, then each value up to the end pushed and the
// cursor stepped; std::vector's own growth, the reallocate helper 0x298af0 library). Callers: cMergedGeometryNode's
// 0x34e880 (a group's indices) and cRugGeometryNode's.
void __cdecl AppendIndexRange(nGZSceneGraph::cGeometryRange<uint16_t> *range, std::vector<uint16_t> *out);

// 0x3bb550 (__cdecl, 150 B; lane 261113g, row LT3a3): the same copy for a counted 32-bit word range (the colours of
// FillLotGeometryBuffers; the reallocate helper 0x1a96a0 library).
void __cdecl AppendWordRange(nGZSceneGraph::cGeometryRange<uint32_t> *range, std::vector<uint32_t> *out);

// The strings and vectors of the subset name lists (allocator service storage, MSVC's std::string layout).
using SubsetString = std::basic_string<char, std::char_traits<char>, GZServiceAllocator<char>>;

// One entry of a geometry node's subset name list (0x34 bytes; lane 261113h): what cMergedGeometryNode's slot 5
// (0x3500b0) appends per filed piece, and the rug, curved pool and terrain cutout nodes' slot 5 per group. Their vector's
// growth (0x314850, the emplace-reallocate of std::vector<this, GZServiceAllocator>) copies the old entries with the
// strings' copy constructor (0x315060, through 0x314d10) rather than moving them: the type has no noexcept move, so the
// copy operations are user-declared here (defaulted), which leaves the move ones undeclared, as the image's.
struct GeometrySubsetName {
    SubsetString mName;     // +0x00 the full name ("<material>_sub[<group>]" for the merged node)
    SubsetString mMaterial; // +0x18 the name up to the separator (the whole name without one)
    uint32_t mValue = 0;    // +0x30 (0 from every writer seen)

    GeometrySubsetName() = default;
    GeometrySubsetName(const GeometrySubsetName &) = default;
    GeometrySubsetName &operator=(const GeometrySubsetName &) = default;
};
static_assert(sizeof(GeometrySubsetName) == 0x34, "GeometrySubsetName size");
using GeometrySubsetNames = std::vector<GeometrySubsetName, GZServiceAllocator<GeometrySubsetName>>;

// The world lot's geometry buffers as the C++ class they are (100 bytes; LotGeometryBuffers in sg/cLotSkirt.h is the
// same bytes as raw spans): the default constructor (the vector-of-these value construct 0x3bb930 and 0x34e880's piece
// run it inline) leaves every vector empty, then runs LotGeometryBuffers::Clear 0x3bc7e0 over it; the destructor
// releases the members in reverse; the copy assignment (0x34e880's, inline) is member-wise (each vector's own
// assignment, skipped for itself, then the flag word). The flags: bit 0 normals, bits 1..4 texture coordinates 0..3,
// bits 5..6 colours 0..1 (LotGeometryVertexFormat reads them).
struct LotGeometryVectors {
    using Vector3 = nGZSceneGraph::cGeometryVector<3>;
    using Vector2 = nGZSceneGraph::cGeometryVector<2>;

    std::vector<Vector3> mPositions;    // +0x00
    std::vector<Vector3> mNormals;      // +0x0c
    std::vector<Vector2> mTexCoords[4]; // +0x18
    std::vector<uint32_t> mColours[2];  // +0x48
    std::bitset<7> mFlags;              // +0x60

    LotGeometryVectors();
    LotGeometryVectors(const LotGeometryVectors &) = default;
    LotGeometryVectors &operator=(const LotGeometryVectors &) = default;

    LotGeometryBuffers *Raw() { return reinterpret_cast<LotGeometryBuffers *>(this); }
};
static_assert(sizeof(LotGeometryVectors) == 0x64, "LotGeometryVectors size");

// 0x3bbf30 (__cdecl, 1425 B, plain ret; lane 261113g, row LT3a3; callers: cMergedGeometryNode's 0x34e880 and eight
// other geometry nodes' builders): `out` emptied, then one record per linkage of the container (slot 39, asked again
// for every pass), each filled from the linkage's elements found by FindLinkedElementPosition: the positions (format
// 2) through `matrix` (row-major 4x4, projective) and the normals (format 2) through the inverse transpose of its 3x3
// part (AppendTransformedRange), texture coordinates 0..3 (format 1) and colours 0..1 (format 4) as they are; each
// stream but the positions sets its flag bit to whether it came out non-empty. A missing element leaves its vector
// (and its bit) alone.
void __cdecl FillLotGeometryBuffers(nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix,
                                    std::vector<LotGeometryVectors> *out);

// The strided copies slot 54 makes (__cdecl): each item of the 12-byte vector span at `span` stored at `dest`, `stride`
// bytes apart, as raw words.
void __cdecl CopyWords4(uint32_t stride, const SkirtVectorSpan *span, uint8_t *dest);  // 0x3f4300: 4-byte items
void __cdecl CopyWords8(uint32_t stride, const SkirtVectorSpan *span, uint8_t *dest);  // 0x3f4330: 8-byte items
void __cdecl CopyWords12(uint32_t stride, const SkirtVectorSpan *span, uint8_t *dest); // 0x3f4360: 12-byte items

// nTSSG::cIGeometryNode (RTTI; names ours): the base of the source-taking geometry node interfaces,
// cIMergedGeometryNode (sg/cMergedGeometryNode.h) and cITerrainCutoutObjectGeometryNode
// (sg/cTerrainCutoutObjectGeometryNode.h). Slot 3 is the only slot both share: slot 4 is an empty body on the merged
// node and RemoveSource on the cutout node, so each interface declares its own. Not to be confused with
// nGZSceneGraph::cIGeometryNode (sg/cGeometryNode.h), the scene graph's node interface.
class cIGeometryNode : public cIGZUnknown {
public:
    // 3 (ret 4): a source node's geometry added; true when added.
    virtual bool AddSource(void *source) = 0;
};

class cBaseGeometryNode : public nGZSceneGraph::cGeometryNode {
public:
    // 0x13c: +0x12c the map, +0x134 the vtordisp of the virtual base cISGResource, +0x138 that base (cGeometryNode's
    // kSize 0x134 has them at +0x12c and +0x130). As a derived class's base part it is 0x134 bytes (+0..+0x133).
    static constexpr size_t kSize = 0x13c;

    // User-provided, as the derived classes': MSVC gives the virtual base its vtordisp only then. The destructor
    // (inlined into 0x315a10 and every derived destructor) destroys the +0x12c map, then the cGeometryNode part.
    cBaseGeometryNode() {}
    ~cBaseGeometryNode() override {}

    // 51 (0x3f48a0, ret 0x20): one draw element for a group (its name, subset `index`, format and bounds; its vertices
    // from `firstVertex`, its indices from `firstIndex`, three per triangle), and its vertex record (the format counted,
    // the vertex count, firstVertex twice).
    virtual void AddElement(const char *name, uint32_t index, nGZGraphic4::cIVertexFormat *format, uint32_t firstVertex,
                            uint32_t firstIndex, uint32_t vertexCount, uint32_t indexCount, const BoundBox *bounds);
    // 52 (0x3f4550, ret 4; returns out): the elements' bounds together; an inverted box (min > max on an axis) is zeroed.
    virtual BoundBox *ComputeBounds(BoundBox *out);
    // 53 (0x3f4620, ret 0x20): a group's subset (name -> *count) and element (slot 51) added. The counts are running
    // totals the caller keeps: the vertex total is first rounded up to a whole vertex of the format's stream 0, the
    // element starts there, then the totals move past the group and *count goes up by one.
    virtual void AddGroup(const char *name, uint32_t *count, uint32_t *vertexTotal, uint32_t *indexTotal,
                          uint32_t vertexCount, uint32_t indexCount, nGZGraphic4::cIVertexFormat *format,
                          const BoundBox *bounds);
    // 54 (0x3f47d0, ret 0x14): the buffers' stream for the format's element (usage, index) copied into the vertices at
    // `dest`, one item per vertex: two floats (type 1, texture coordinates `index`), three (type 2, the positions or the
    // normals), four bytes (type 4, colours `index`); other types nothing.
    virtual void CopyElement(uint8_t *dest, nGZGraphic4::cIVertexFormat *format, uint32_t usage, uint32_t index,
                             LotGeometryBuffers *buffers);
    // 55 (0x3f4ba0, ret 0x18; returns out): group `group`'s bounds (its vertex indices' positions in linkage `link` of
    // the container; cached by name in mBoundsByName, so later calls take the cache), carried through the 4x4 `matrix`
    // (row-major, projective: each corner divided by its w row) as a box.
    virtual BoundBox *GroupBounds(BoundBox *out, const char *name, nGZSceneGraph::cIGeometryDataContainer *container,
                                  const float *matrix, uint32_t link, uint32_t group);

    // +0x12c (nodes 0x40, the key at +0x10, the box at +0x28; the image's eraser 0x314bd0 frees the key only).
    std::map<std::string, BoundBox, cGeometryNameLess> mBoundsByName;
};

// The RVA hooks' entry points (src/hook/tables/cBaseGeometryNode.cpp).
struct cBaseGeometryNodeAdapters {
    using Self = cBaseGeometryNode;
    // 0x315a10 (slot 50 of the base's own vtable 0xdb7d80, ret 4; returns self): the destructor, then the 0x13c-byte
    // block freed for flag bit 0. Its vtordisp thunk 0x3159ed steps to it and needs no row of its own.
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);
    static void __fastcall AddElement(Self *self, void *, const char *name, uint32_t index,
                                      nGZGraphic4::cIVertexFormat *format, uint32_t firstVertex, uint32_t firstIndex,
                                      uint32_t vertexCount, uint32_t indexCount, const BoundBox *bounds); // 0x3f48a0
    static BoundBox *__fastcall ComputeBounds(Self *self, void *, BoundBox *out);                 // 0x3f4550
    static void __fastcall AddGroup(Self *self, void *, const char *name, uint32_t *count, uint32_t *vertexTotal,
                                    uint32_t *indexTotal, uint32_t vertexCount, uint32_t indexCount,
                                    nGZGraphic4::cIVertexFormat *format, const BoundBox *bounds); // 0x3f4620
    static void __fastcall CopyElement(Self *self, void *, uint8_t *dest, nGZGraphic4::cIVertexFormat *format,
                                       uint32_t usage, uint32_t index, LotGeometryBuffers *buffers); // 0x3f47d0
    static BoundBox *__fastcall GroupBounds(Self *self, void *, BoundBox *out, const char *name,
                                            nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix,
                                            uint32_t link, uint32_t group); // 0x3f4ba0
};

} // namespace nTSSG
