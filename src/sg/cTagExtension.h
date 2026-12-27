#pragma once
// nGZSceneGraph::cTagExtension (lane 261226h): the legacy way a node's tag was kept, an extension with the tag's text
// (class id 0x9a809646, interface cITagExtension 0x9a80964e, type name "tag"). Nodes now keep the tag themselves and take
// it over from such an extension when an old file has one (cObjectGraphNodeImpl). Made only by the COM director's
// factory, which is hooked to Create, and by Clone: the other bodies are reached only through our objects.
//
// The object (0x34 bytes) is cExtension's part (src/sg/cExtension.h), the two members, then the virtual bases as
// cBoneDataExtension's: cIExtension at +0x24 (vtable 0xe74c18), cITagExtension at +0x2c (0xe74c88).
#include "rz/StaticGetters2.h" // ServiceCell
#include "sg/cExtension.h"

#include <cstdint>

namespace nGZSceneGraph {

// C4250 ("inherits ... via dominance"): intended, as cDataListExtension's.
#pragma warning(push)
#pragma warning(disable : 4250)
class cTagExtension : public cExtension, public virtual cITagExtension {
public:
    static constexpr uint32_t kClassId = 0x9a809646;
    static constexpr uint32_t kVersion = 2; // the type-info record's version (0xa967f0)

    static cIGZUnknown *__cdecl Create(); // 0xa964b0: a new extension (count 0), as its cIExtension

    cTagExtension() = default;                     // 0xa962d0
    cTagExtension(const cTagExtension &other);     // 0xa961c0
    cTagExtension &operator=(const cTagExtension &) = delete;
    ~cTagExtension() override;                     // 0xa96390 (deleting 0xa963f0)

    // ---- the referent face (+0xc) ----
    bool QueryInterface(uint32_t iid, void **out) override; // 0xa96550
    void Read(ifaces::cIGZPersistReader *reader) override;  // 0xa965a0
    cPersistTypeInfo GetTypeInfo() override;                // 0xa967f0: {"cTagExtension", kClassId, 2}
    void Write(ifaces::cIGZPersistWriter *writer) override; // 0xa968a0

    // ---- cIExtension ----
    cIExtension *Clone() override;      // 15: 0xa96420
    bool IsKindOf(uint32_t iid) override; // 23: 0xa967b0
    const char *GetTypeName() override; // 25: 0xa964a0

    // ---- cITagExtension ----
    void SetTagText(const char *text) override; // 0: 0xa96700
    const char *GetTagText() override;          // 1: ServiceCell::GetText (0xaeb800)
    uint32_t GetTagHash() override;             // 2 (folded 0x7d8120)

private:
    ServiceCell mTag{0xffffffff}; // +0x18: the text's string-pool handle, none at first
    uint32_t mTagHash = 0;        // +0x1c
};
#pragma warning(pop)

} // namespace nGZSceneGraph
