#pragma once
// The filters nTSCASCore::cTSBinCatalog builds on its stack: the bins of a type, the fragments of an object, and the
// packages below a downloads folder that hold skins or bins.
#include "cas/CASFragmentFilters.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "rz/cRZString.h"

#include <cstdint>

namespace nTSCASCore {

// nTSCASCore::cTSBinTypeFilter (vtable 0xe884d0, 12 bytes): the bins whose type mask (the BinType bits) shares a bit with
// the filter's. Built by cTSBinCatalog::GetFragmentsOfType and by the game's 0x603904, which gets ours through the
// constructor's hook; the original's cTSCASBinFilter (cas/CASFragmentFilters.h) derives from it.
class cTSBinTypeFilter : public cTSBinFilterBase {
public:
    static constexpr uint32_t kVTable = 0xe884d0;

    explicit cTSBinTypeFilter(uint32_t type) : mType(type) {} // 0xb644a0
    bool Accept(cIGZUnknown *bin) override;                   // slot 3, 0xb64930

    uint32_t mType; // +0x08
};
static_assert(sizeof(cTSBinTypeFilter) == 0xc, "cTSBinTypeFilter");

// MatchObjKeyFilter (an unnamed namespace's class in the original; vtable 0xe8af5c, 0x24 bytes): the fragments of one object.
class MatchObjKeyFilter : public cTSSimFragmentFilterBase {
public:
    static constexpr uint32_t kVTable = 0xe8af5c;

    explicit MatchObjKeyFilter(const SkinKey &object) : cTSSimFragmentFilterBase(false), mObject(object) {}
    bool Accept(cIGZUnknown *fragment) override; // slot 3, 0xb8c1b0

    SkinKey mObject; // +0x14
};
static_assert(sizeof(MatchObjKeyFilter) == 0x24, "MatchObjKeyFilter");

// nTSCASCore::cISegmentFilter: whether an open package is one to add, by its file's path.
class cISegmentFilter {
public:
    virtual bool Accept(const cRZString &path) = 0; // slot 0
};

// nTSCASCore::cDownloadSegmentFilter (vtable 0xe8af74, 0x44 bytes): the packages in a folder named "skins" or "bins". Only
// EnsureLoaded builds one.
class cDownloadSegmentFilter : public cISegmentFilter {
public:
    static constexpr uint32_t kVTable = 0xe8af74;

    cDownloadSegmentFilter();
    bool Accept(const cRZString &path) override; // slot 0, 0xb886c0

    cRZString mSkinsFolder; // +0x04 "skins\"
    cRZString mBinsFolder;  // +0x24 "bins\"
};
static_assert(sizeof(cDownloadSegmentFilter) == 0x44, "cDownloadSegmentFilter");

// The constructor's hook: placement new of ours.
struct cTSBinTypeFilterAdapters {
    static cTSBinTypeFilter *__fastcall Construct(void *memory, void *edx, uint32_t type); // 0xb644a0
};

} // namespace nTSCASCore
