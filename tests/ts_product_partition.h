#pragma once
// Shared by tests/ts_product_partition.cpp and tests/ts_product_partition_parser.cpp: the five partition products
// (ts/cTSProductPartition.h) as either side builds them, and readable dumps of their tables and members.
//
// The original's object has the image's constructor, tables and bodies; ours has our constructor and the compiler's tables. A
// test makes the same calls on both through the object's own tables and compares the logs (tests/ts_product_bases.h).
#include "ts_product_bases.h"

#include "ts/cTSProductPartition.h"

#include <vector>

namespace partfx {

using namespace prodfx;

// An interface as a virtual base of a product.
struct Face {
    uint32_t iid;
    size_t offset; // in an object that is not a base part
    uint32_t table;
    int entries; // of its own virtual base table; 0 when the interface has no virtual base
};

struct ProductClass {
    const char *name;
    uint32_t constructor, destructor;
    const uint8_t *ourConstructor, *ourDestructor;
    size_t size;
    uint32_t primary;
    std::vector<Face> faces; // in the order of the class's virtual base table
};

constexpr uint32_t kUnknownIid = 1;

inline const ProductClass kPartition{
    "cTSProductPartition", 0xc1fc65, 0xc1fdcb, &AN_cTSProductPartition_Constructor, &AN_cTSProductPartition_Destructor,
    cTSProductPartition::kSize, cTSProductPartition::kPrimaryVTable,
    {{kUnknownIid, 0x13c, cTSProductPartition::kRootVTable, 0},
     {cITSProduct::kIid, 0x144, cTSProductPartition::kProductVTable, 2},
     {cITSProduct32BitGUID::kIid, 0x150, cTSProductPartition::kGuidVTable, 3},
     {cITSProductPartition::kIid, 0x15c, cTSProductPartition::kPartitionVTable, 4}}};
inline const ProductClass kWall{
    "cTSProductWall", 0xc204ff, 0xc2067f, &AN_cTSProductWall_Constructor, &AN_cTSProductWall_Destructor,
    cTSProductWall::kSize, cTSProductWall::kPrimaryVTable,
    {{kUnknownIid, 0x160, cTSProductWall::kRootVTable, 0},
     {cITSProduct::kIid, 0x168, cTSProductWall::kProductVTable, 2},
     {cITSProduct32BitGUID::kIid, 0x174, cTSProductWall::kGuidVTable, 3},
     {cITSProductPartition::kIid, 0x180, cTSProductWall::kPartitionVTable, 4},
     {cITSProductWall::kIid, 0x18c, cTSProductWall::kWallVTable, 5}}};
inline const ProductClass kHalfWall{
    "cTSProductHalfWall", 0xc170be, 0xc172eb, &AN_cTSProductHalfWall_Constructor, &AN_cTSProductHalfWall_Destructor,
    cTSProductHalfWall::kSize, cTSProductHalfWall::kPrimaryVTable,
    {{kUnknownIid, 0x164, cTSProductHalfWall::kRootVTable, 0},
     {cITSProduct::kIid, 0x16c, cTSProductHalfWall::kProductVTable, 2},
     {cITSProduct32BitGUID::kIid, 0x178, cTSProductHalfWall::kGuidVTable, 3},
     {cITSProductPartition::kIid, 0x184, cTSProductHalfWall::kPartitionVTable, 4},
     {cITSProductWall::kIid, 0x190, cTSProductHalfWall::kWallVTable, 5},
     {cITSProductFence::kIid, 0x19c, cTSProductHalfWall::kFenceVTable, 5},
     {cITSProductHalfWall::kIid, 0x1a8, cTSProductHalfWall::kHalfWallVTable, 7}}};
inline const ProductClass kFence{
    "cTSProductFence", 0xc157f4, 0xc159fd, &AN_cTSProductFence_Constructor, &AN_cTSProductFence_Destructor,
    cTSProductFence::kSize, cTSProductFence::kPrimaryVTable,
    {{kUnknownIid, 0x1a4, cTSProductFence::kRootVTable, 0},
     {cITSProduct::kIid, 0x1ac, cTSProductFence::kProductVTable, 2},
     {cITSProduct32BitGUID::kIid, 0x1b8, cTSProductFence::kGuidVTable, 3},
     {cITSProductPartition::kIid, 0x1c4, cTSProductFence::kPartitionVTable, 4},
     {cITSProductFence::kIid, 0x1d0, cTSProductFence::kFenceVTable, 5}}};
inline const ProductClass kFenceArch{
    "cTSProductFenceArch", 0xc22549, 0xc22767, &AN_cTSProductFenceArch_Constructor, &AN_cTSProductFenceArch_Destructor,
    cTSProductFenceArch::kSize, cTSProductFenceArch::kPrimaryVTable,
    {{kUnknownIid, 0x1bc, cTSProductFenceArch::kRootVTable, 0},
     {cITSProduct::kIid, 0x1c4, cTSProductFenceArch::kProductVTable, 2},
     {cITSProduct32BitGUID::kIid, 0x1d0, cTSProductFenceArch::kGuidVTable, 3},
     {cITSProductPartition::kIid, 0x1dc, cTSProductFenceArch::kPartitionVTable, 4},
     {cITSProductFenceArch::kIid, 0x1e8, cTSProductFenceArch::kArchVTable, 5}}};

template <class Fn> Fn Code(const uint8_t *symbol) { return reinterpret_cast<Fn>(const_cast<uint8_t *>(symbol)); }

// A new object of the class on junk memory, as the most derived, with no reference yet.
inline cTSProductPartition *Build(difftest::Context &ctx, const ProductClass &c, vtpair::Side side)
{
    void *const memory = ::operator new(c.size);
    std::memset(memory, 0xc9, c.size);
    const Constructor construct =
        side == vtpair::Side::Original ? ctx.Original<Constructor>(c.constructor) : Code<Constructor>(c.ourConstructor);
    if (construct(memory, 1) != memory) ctx.Fail("%s constructor: did not return the object", c.name);
    return static_cast<cTSProductPartition *>(memory);
}

// The object an interface QueryInterface answered belongs to.
inline cTSProductPartition *ObjectOf(const ProductClass &c, uint32_t iid, void *interfacePointer)
{
    for (const Face &face : c.faces) {
        if (face.iid == iid) return reinterpret_cast<cTSProductPartition *>(static_cast<uint8_t *>(interfacePointer) - face.offset);
    }
    return nullptr;
}

// ---- dumps ----

// The primary table, then per virtual base: where the class's virtual base table puts it, its table, its vtordisp word and all
// of its own virtual base table.
inline void DumpFaces(Log &log, const ProductClass &c, const void *object, vtpair::Side side)
{
    const auto *const bytes = static_cast<const uint8_t *>(object);
    const int32_t *const offsets = OffsetsAt(bytes, 4);
    log.push_back(Format("table %d, own offset %d", vtpair::IsTableOf(vtpair::WordAt(bytes), side, c.primary), offsets[0]));
    int i = 0;
    for (const Face &face : c.faces) {
        const size_t at = 4 + offsets[++i];
        std::string line = Format("face %d at %zx (%d): table %d, vtordisp %x, offsets", i, at, at == face.offset,
                                  vtpair::IsTableOf(vtpair::WordAt(bytes, at), side, face.table), vtpair::WordAt(bytes, at - 4));
        for (int entry = 0; entry < face.entries; ++entry) line += Format(" %d", OffsetsAt(bytes, at + 4)[entry]);
        log.push_back(line);
    }
}

// The members after cTSProduct32BitGUID's as they lie in memory, whichever side built them.
struct PartitionMembers {
    uint32_t partitionId, kind;
    uint8_t flags110[7], pad117;
    uint32_t verticalSpan, unidentifiedBits, unidentifiedNumber;
    uint8_t flags124[6], pad12a[2];
    uint32_t variant, deleteTools;
    uint8_t requiresSupportUnderneath, pad135[3];
};
struct WallMembers {
    cRZString defaultPatternName;
    uint32_t thickness;
};
struct FenceMembers {
    cRZString names[3];
    uint32_t postSpacing;
    uint8_t ignoredBySunHeight, dividesRooms;
};
struct ArchMembers {
    cRZString names[4];
};
constexpr size_t kPartitionMembers = 0x108, kOwnMembers = 0x138, kHalfWallFence = 0x15c;
static_assert(sizeof(PartitionMembers) == kOwnMembers - kPartitionMembers && offsetof(PartitionMembers, flags124) == 0x1c);
static_assert(offsetof(WallMembers, thickness) == 0x20 && offsetof(FenceMembers, postSpacing) == 0x60);

template <class T> const T &MembersAt(const void *object, size_t offset)
{
    return *reinterpret_cast<const T *>(static_cast<const uint8_t *>(object) + offset);
}

inline std::string Bytes(const uint8_t *bytes, size_t count)
{
    std::string text;
    for (size_t i = 0; i < count; ++i) text += Format(" %x", bytes[i]);
    return text;
}

inline void DumpMembers(Log &log, const ProductClass &c, const void *object)
{
    DumpProductMembers(log, object);
    DumpGuidMembers(log, object);
    const auto &p = MembersAt<PartitionMembers>(object, kPartitionMembers);
    log.push_back(Format("partition %x kind %x span %x bits %x number %x variant %x tools %x flags", p.partitionId, p.kind, p.verticalSpan,
                         p.unidentifiedBits, p.unidentifiedNumber, p.variant, p.deleteTools) +
                  Bytes(p.flags110, 7) + " /" + Bytes(p.flags124, 6) + Format(" / %x", p.requiresSupportUnderneath));
    if (&c == &kWall || &c == &kHalfWall) {
        const auto &wall = MembersAt<WallMembers>(object, kOwnMembers);
        log.push_back("pattern " + TextOf(wall.defaultPatternName) + Format(" thickness %x", wall.thickness));
    }
    if (&c == &kHalfWall) log.push_back(Format("has a fence %d", vtpair::WordAt(object, kHalfWallFence) != 0));
    if (&c == &kFence) {
        const auto &fence = MembersAt<FenceMembers>(object, kOwnMembers);
        for (const cRZString &name : fence.names) log.push_back(TextOf(name));
        log.push_back(Format("spacing %x flags %x %x", fence.postSpacing, fence.ignoredBySunHeight, fence.dividesRooms));
    }
    if (&c == &kFenceArch) {
        for (const cRZString &name : MembersAt<ArchMembers>(object, kOwnMembers).names) log.push_back(TextOf(name));
    }
}

} // namespace partfx
