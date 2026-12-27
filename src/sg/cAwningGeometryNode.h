#pragma once
// nTSSG::cAwningGeometryNode (lane 261207c, world-lot WL-B1c): the geometry node of one lot level's awnings. A tile
// with an awning gives one or more pieces (a model's triangles carried to the tile); pieces of one name are merged into
// one part, and Rebuild merges every part into one vertex and index buffer pair.
//
//   class cAwningGeometryNode : public cIAwningGeometryNode, public cBaseGeometryNode
//
// +0x138 the piece names' block size, +0x13c the parts by name, +0x144 the part names by tile, +0x14c what stands on
// each tile, +0x154 an unidentified counted reference, vtordisp +0x158, virtual base +0x15c. The factory 0x331fd0
// is the constructor's only caller.
#include "compgeom/CompGeom.h"
#include "gz/cVertexFormat.h"
#include "misc/Quaternion.h"
#include "rz/cRZRefCount.h"
#include "rz/cRZString.h"
#include "sg/cAwningDataExtension.h" // AwningCell
#include "sg/cBaseGeometryNode.h"
#include "sg/cGeometryNode.h"

#include <cstdint>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#pragma warning(push)
#pragma warning(disable : 4250) // inherited via dominance: the intended final overriders

namespace nGZSceneGraph {
class cIShape;
class cIGeometryDataContainer;
} // namespace nGZSceneGraph

namespace nTSWorld {
class cIWorldDB;
} // namespace nTSWorld

namespace nTSSG {

// A list of tiles, as the awning manager keeps them.
using AwningCells = std::vector<AwningCell, GZServiceAllocator<AwningCell>>;

// Tiles in the order the node's maps keep them: level, then x, then y.
struct AwningTileLess {
    bool operator()(const AwningCell &a, const AwningCell &b) const
    {
        return std::tie(a.level, a.x, a.y) < std::tie(b.level, b.x, b.y);
    }
};

// What stands on a tile: the two words of the world's AwningTile (world/c3DArray.h); the names are ours.
struct AwningTileSource {
    int32_t mId;
    int32_t mValue;
};

// One entry of the node's subset name list (0x3c bytes; slot 4). As GeometrySubsetName, with the tile in place of its
// one word; the copy operations are declared for the same reason (the vector's growth copies).
struct AwningSubsetName {
    SubsetString mName;     // +0x00 the part's name
    SubsetString mMaterial; // +0x18 the name up to "_sub[" (the whole name without one)
    AwningCell mTile{-1, -1, 0}; // +0x30

    AwningSubsetName() = default;
    AwningSubsetName(const AwningSubsetName &) = default;
    AwningSubsetName &operator=(const AwningSubsetName &) = default;
};
static_assert(sizeof(AwningSubsetName) == 0x3c, "AwningSubsetName size");
using AwningSubsetNames = std::vector<AwningSubsetName, GZServiceAllocator<AwningSubsetName>>;

// The names one piece goes by while it is made (0x70 bytes, a local of AddPieces; the names are ours): the container
// group's name, the material the shape gives it, where the tile is, and the part name made of them.
struct cAwningPieceName {
    cRZString mGroup;          // +0x00
    cRZString mMaterial;       // +0x20
    uint16_t mRoom = 0xffff;   // +0x40
    uint32_t mLinkIndex = 0;   // +0x44
    int32_t mBlockX = -1;      // +0x48
    int32_t mBlockY = -1;      // +0x4c
    cRZString mName;           // +0x50

    // 0x331e00: mName made of the other members.
    __declspec(noinline) void Compose();
};
static_assert(sizeof(cAwningPieceName) == 0x70, "cAwningPieceName size");

// nTSSG::cIAwningGeometryNode (interface id 0x904d1b67; method names ours).
class cIAwningGeometryNode : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x904d1b67;
    // 3 (ret 4): the tiles in `tiles` brought up to date with the lot.
    virtual bool UpdateTiles(const AwningCells *tiles) = 0;
    // 4 (ret 8): an entry appended to `out` for every part name filed under each of `tiles`; true when `out` is not
    // empty.
    virtual bool ListSubsetNames(const AwningCells *tiles, AwningSubsetNames *out) = 0;
    // 5 (ret 0xc): the model of `source`'s object for that piece kind, counted, into `model`.
    virtual void FindModel(const AwningTileSource *source, const int32_t *kind, cIGZUnknown **model) = 0;
};

class cAwningGeometryNode : public cIAwningGeometryNode, public cBaseGeometryNode {
public:
    // cAwningGeometryNode::cAwningPiece (RTTI; 0x9c bytes): one group of one model's triangles, standing on one tile.
    class cAwningPiece : public cRZUnknown {
    public:
        static constexpr size_t kSize = 0x9c;

        cAwningPiece();
        ~cAwningPiece() override;
        cAwningPiece(const cAwningPiece &) = delete;
        cAwningPiece &operator=(const cAwningPiece &) = delete;

        LotGeometryVectors mBuffers;    // +0x08
        std::vector<uint16_t> mIndices; // +0x6c
        nGZCompGeom::BoundBox mBox;     // +0x78 (made empty)
        AwningCell mTile{-1, -1, 0};    // +0x90
    };

    // cAwningGeometryNode::cAwningGeomPart (RTTI; 0x38 bytes): the pieces of one name, held by value in the part map.
    class cAwningGeomPart : public cRZUnknown {
    public:
        static constexpr size_t kSize = 0x38;
        using Pieces = std::multimap<AwningCell, nGZSceneGraph::cGeometryNodeRef<cAwningPiece>, AwningTileLess>;

        cAwningGeomPart();
        cAwningGeomPart(const cAwningGeomPart &) = delete;
        ~cAwningGeomPart() override;
        cAwningGeomPart &operator=(const cAwningGeomPart &) = delete;

        // 0x331d10: when dirty, the totals, the bounds and the vertex format (the first piece's) made again.
        void Update();

        nGZCompGeom::BoundBox mBox; // +0x08
        nGZSceneGraph::cGeometryNodeRef<nGZGraphic4::cIVertexFormat> mFormat; // +0x20
        Pieces mPieces;            // +0x24, by tile
        // The game leaves a new part's totals unset; Update writes them before anything reads them.
        uint32_t mVertexCount = 0; // +0x2c
        uint32_t mIndexCount = 0;  // +0x30
        bool mDirty = true;        // +0x34
    };

    static constexpr size_t kSize = 0x160;
    static constexpr uint32_t kTypeId = 0x904d1b6a; // also the class id it is created by
    static constexpr uint32_t kVersion = 1;

    // 0x32fc60 (thiscall, ret 4: the most-derived flag). User-provided: MSVC gives the virtual base its vtordisp only
    // then.
    cAwningGeometryNode();
    // 0x330040: the reference released, the three maps, then the cBaseGeometryNode part.
    ~cAwningGeometryNode() override;

    // 0x331fd0 (cdecl): a new node, uncounted, as its +0 face.
    static cIAwningGeometryNode *__cdecl Create();

    // ---- cIGZUnknown (every face) ----
    // 0x332270 (ret 8): no out, false; kIid the +0 face counted through it; else cGeometryNode's.
    bool QueryInterface(uint32_t iid, void **out) override;
    uint32_t AddRef() override { return cGeometryNode::AddRef(); }
    uint32_t Release() override { return cGeometryNode::Release(); }

    // ---- cIAwningGeometryNode (+0) ----
    // 3 (0x332f90): each tile whose awning in the world differs from the one filed (or is of a kind with poles, which
    // depend on the neighbours) is taken out, and filed again when it still has one. Answers true here; the original
    // sets no result of its own and no caller reads it.
    bool UpdateTiles(const AwningCells *tiles) override;
    bool ListSubsetNames(const AwningCells *tiles, AwningSubsetNames *out) override; // 4: 0x332770
    // 5 (0x331770): the catalog awning's model name for the kind, looked up by FindShapeByName.
    void FindModel(const AwningTileSource *source, const int32_t *kind, cIGZUnknown **model) override;

    // ---- cGeometryNode (+4) ----
    // 34 (0x331920): every dirty part updated, then the shared rebuild.
    void Rebuild() override;

    // ---- the persist face (+0xc) ----
    // 3 (Read): our override of what the original folds into shared_vf_2ef8a0 (0x2ef8a0, one body for five geometry
    // node classes, so not hooked): this class's type info read, then cGeometryNode's Read.
    void Read(ifaces::cIGZPersistReader *reader) override;
    cPersistTypeInfo GetTypeInfo() override;                // 4 (0x332eb0): {"cAwningGeometryNode", kTypeId, 1}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 5 (0x3330c0)

    // ---- the helpers (thiscall, no slots) ----
    // 0x3303e0: the tile's awning model carried to the tile's centre and turned, and its poles, filed as pieces; the
    // source remembered (an earlier one for the tile is kept).
    __declspec(noinline) void AddTile(const AwningCell *tile, const AwningTileSource *source);
    // 0x330d90: a pole model carried to each of the tile's pole points, filed as pieces numbered from 0.
    __declspec(noinline) void AddPoles(const AwningCell *tile, nTSWorld::cIWorldDB *world,
                                       const AwningTileSource *source, const math::Quaternion *rotation);
    // 0x330ee0: one piece per group of `container`, carried through `matrix` and filed under the tile; `pole` is the
    // pole's number, -1 for the awning itself.
    __declspec(noinline) void AddPieces(const AwningCell *tile, const AwningTileSource *source,
                                        nGZSceneGraph::cIShape *shape,
                                        nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix,
                                        int32_t pole);
    // 0x331fa0: slot 5's model and, when there is one, its geometry container, both counted.
    __declspec(noinline) void FindGeometry(const AwningTileSource *source, const int32_t *kind, cIGZUnknown **model,
                      nGZSceneGraph::cIGeometryDataContainer **container);
    // 0x3315f0 (`this` unused): the shape resource "<name>_<name>" from the SG system, or else "<name>_awning".
    __declspec(noinline) void FindShapeByName(const char *name, cIGZUnknown **out);
    // 0x331e40: `name` filled for a piece of the tile and composed.
    __declspec(noinline) void NamePiece(const AwningCell *tile, uint32_t linkIndex, const char *material,
                                        const char *group, cAwningPieceName *name);
    // 0x330850: the piece filed under the part of that name (made when there is none), which is marked dirty, and the
    // name filed under the tile.
    void FileTile(const AwningCell *tile, cAwningPiece *piece, const char *name);
    // 0x3322f0: for every name filed under the tile, one of its pieces dropped from that part (the part too when it was
    // the last); then the tile's names and source forgotten.
    void RemoveTile(const AwningCell *tile);
    void UpdateParts();                                                // 0x331cd0
    void PassParts(uint32_t *vertexTotal, uint32_t *indexTotal);       // 0x3317c0
    void MakeDeviceBuffers(uint32_t vertexTotal, uint32_t indexTotal); // 0x331ab0
    // 0x332120: every piece's vertices, one after another, from the part's element's start.
    void FillVertices(cAwningGeomPart *part, uint8_t *lock, nGZGraphic4::cIVertexFormat *format, uint32_t i);
    // 0x332050: every piece's indices, each offset by the vertices of the pieces before it.
    void FillIndices(const cAwningGeomPart *part, uint16_t *indices, uint32_t i);

private:
    struct HeldModel;
    // The carried model's matrix and AddPieces (inlined in 0x3303e0 and 0x330d90).
    void AddCarried(const AwningCell *tile, const AwningTileSource *source, const HeldModel &found,
                    const math::Quaternion &rotation, const float *position, int32_t pole);

public:
    uint32_t mNameBlockSize = 1; // +0x138: NamePiece divides tile positions by it
    std::map<std::string, cAwningGeomPart, cGeometryNameLess> mParts;    // +0x13c, ordered without case
    std::multimap<AwningCell, std::string, AwningTileLess> mNames;       // +0x144: tile -> part name
    std::map<AwningCell, AwningTileSource, AwningTileLess> mTileSources; // +0x14c
    // +0x154 UNKNOWN: a counted reference the constructor 0x32fc60 leaves null and the destructor 0x330040 releases;
    // no other body of the awning cluster reads or writes it.
    nGZSceneGraph::cGeometryNodeRef<cIGZUnknown> mUnidentified154;
};

using cAwningPiece = cAwningGeometryNode::cAwningPiece;
using cAwningGeomPart = cAwningGeometryNode::cAwningGeomPart;

// The RVA hooks' entry points (src/hook/tables/cAwningGeometryNode.cpp): `this` as the game's bodies take it.
struct cAwningGeometryNodeAdapters {
    using Self = cAwningGeometryNode;
    static Self *FromPersist(void *face)
    {
        uint8_t *const node = static_cast<uint8_t *>(face) - nGZSceneGraph::cGeometryNodeAdapters::kPersistOffset;
        return static_cast<Self *>(reinterpret_cast<nGZSceneGraph::cGeometryNode *>(node));
    }

    static Self *__fastcall Construct(Self *self, void *, uint32_t mostDerived);                // 0x32fc60
    static void __fastcall Destruct(Self *self, void *);                                        // 0x330040
    static Self *__fastcall DeletingDestruct(Self *self, void *, uint32_t flags);               // 0x3302d0
    static cAwningGeomPart *__fastcall DeletingDestructPart(cAwningGeomPart *self, void *,
                                                            uint32_t flags); // 0x330250
    static cAwningPiece *__fastcall DeletingDestructPiece(cAwningPiece *self, void *, uint32_t flags);      // 0x330300
    static cIAwningGeometryNode *__cdecl Create();                                              // 0x331fd0
    static bool __fastcall QueryInterface(Self *self, void *, uint32_t iid, void **out);        // 0x332270
    static void __fastcall FileTile(Self *self, void *, const AwningCell *tile, cAwningPiece *piece,
                                    const char *name);                       // 0x330850
    static void __fastcall RemoveTile(Self *self, void *, const AwningCell *tile); // 0x3322f0
    static cPersistTypeInfo *__fastcall GetTypeInfo(void *face, void *, cPersistTypeInfo *out); // 0x332eb0
    static void __fastcall Write(void *face, void *, ifaces::cIGZPersistWriter *writer);        // 0x3330c0
    static void __fastcall Rebuild(nGZSceneGraph::cGeometryNode *face, void *);                // 0x331920 (+4)
    static void __fastcall UpdateParts(Self *self, void *);                                     // 0x331cd0
    static bool __fastcall UpdateTiles(Self *self, void *, const AwningCells *tiles); // 0x332f90
    static bool __fastcall ListSubsetNames(Self *self, void *, const AwningCells *tiles,
                                           AwningSubsetNames *out); // 0x332770
    static void __fastcall FindModel(Self *self, void *, const AwningTileSource *source, const int32_t *kind,
                                     cIGZUnknown **model); // 0x331770
    static void __fastcall AddTile(Self *self, void *, const AwningCell *tile,
                                   const AwningTileSource *source); // 0x3303e0
    static void __fastcall AddPoles(Self *self, void *, const AwningCell *tile, nTSWorld::cIWorldDB *world,
                                    const AwningTileSource *source, const math::Quaternion *rotation); // 0x330d90
    static void __fastcall AddPieces(Self *self, void *, const AwningCell *tile, const AwningTileSource *source,
                                     nGZSceneGraph::cIShape *shape,
                                     nGZSceneGraph::cIGeometryDataContainer *container, const float *matrix,
                                     int32_t pole); // 0x330ee0
    static void __fastcall FindGeometry(Self *self, void *, const AwningTileSource *source, const int32_t *kind,
                                        cIGZUnknown **model,
                                        nGZSceneGraph::cIGeometryDataContainer **container); // 0x331fa0
    static void __fastcall FindShapeByName(Self *self, void *, const char *name, cIGZUnknown **out); // 0x3315f0
    static void __fastcall NamePiece(Self *self, void *, const AwningCell *tile, uint32_t linkIndex,
                                     const char *material, const char *group, cAwningPieceName *name); // 0x331e40
    static void __fastcall Compose(cAwningPieceName *name, void *); // 0x331e00
    static void __fastcall UpdatePart(Self *self, void *, cAwningGeomPart *part);               // 0x331d10
    static void __fastcall PassParts(Self *self, void *, uint32_t *vertexTotal, uint32_t *indexTotal); // 0x3317c0
    static void __fastcall MakeDeviceBuffers(Self *self, void *, uint32_t vertexTotal, uint32_t indexTotal); // 0x331ab0
    static void __fastcall FillVertices(Self *self, void *, cAwningGeomPart *part, uint8_t *lock,
                                        nGZGraphic4::cIVertexFormat *format, uint32_t i); // 0x332120
    static void __fastcall FillIndices(Self *self, void *, const cAwningGeomPart *part, uint16_t *indices,
                                       uint32_t i); // 0x332050
};

} // namespace nTSSG

#pragma warning(pop)
