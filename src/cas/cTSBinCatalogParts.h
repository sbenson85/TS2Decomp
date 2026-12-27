#pragma once
// What the bin catalog's own files share (cTSBinCatalog*.cpp only): the services it works through, the objects behind its
// counted references as the interfaces they are, and the orders its bins and fragments are kept in.
#include "cas/cTSBinCatalog.h"
#include "cas/cTSBinInfo.h"
#include "cas/cTSSimFragment.h"
#include "game/owned.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceManager.h"
#include "ts/cTSPersistSystem.h"

#include <cstdint>

// How many tries a pending outfit's step waits for textures (cTSBinCatalog::WorkPending): 9, or 0 while TakePending finishes
// one at once.
TS2_OWNED_STATIC(int32_t, 107c3e0);

namespace nTSCASCore::bincat {

constexpr int32_t kUsualPatience = 9;

constexpr uint32_t kBinType = 0x6c4f359d;      // cTSBinInfo's resource type
constexpr uint32_t kFragmentType = 0x0c560f39; // cTSSimFragment's resource type
constexpr uint32_t kGameBinGroup = 0x0ffefefe; // the group of the bins the game defines itself
constexpr uint32_t kDone = 0xffffffffu;        // a pending entry's state once its work is finished

cITSPersistSystem *PersistSystem();         // 0xb8bcb0
cITSPersistSystem *PersistSystemUncached(); // 0xb390c0: the same service, cached in another cell
inline cIGZPersistResourceManager *ResourceManager(cITSPersistSystem *persist)
{
    return static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
}

inline cITSBinInfo *Bin(void *bin) { return static_cast<cITSBinInfo *>(bin); }
inline cITSBinInfo *Bin(const BinRef &ref) { return static_cast<cITSBinInfo *>(ref.Get()); }
inline cITSSimFragment *Fragment(void *fragment) { return static_cast<cITSSimFragment *>(fragment); }
inline cITSSimFragment *Fragment(const BinRef &ref) { return static_cast<cITSSimFragment *>(ref.Get()); }
inline cIGZPersistDBSegment *Source(void *source) { return static_cast<cIGZPersistDBSegment *>(source); }
inline cIGZPersistDBSegment *Source(const BinRef &ref) { return static_cast<cIGZPersistDBSegment *>(ref.Get()); }

// The same four words, as the catalog's maps and as the persist code name them.
inline BinKey MapKey(const cGZPersistResourceKey &key) { return {key.type, key.group, key.instance, key.resource}; }
inline cGZPersistResourceKey ResourceKey(const BinKey &key) { return {key.type, key.group, key.instance, key.resource}; }
inline BinKey KeyOf(cIGZPersistResource *resource) { return MapKey(resource->GetKey()); }
inline bool SameKey(const BinKey &a, const BinKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

// The bin of that key from the persist system, into `out`; whether there is one.
bool LoadBin(const cGZPersistResourceKey &key, BinRef &out);

// The fragments' order by layer (their product): 0 (custom content) first, 0xffff (none) last, the others from the highest
// down.
int32_t CompareLayers(uint16_t a, uint16_t b);
struct FragmentLess {
    bool operator()(const BinRef &a, const BinRef &b) const { return Before(Fragment(a), Fragment(b)); }
    bool operator()(const BinRef &a, cITSSimFragment *b) const { return Before(Fragment(a), b); }
    bool operator()(cITSSimFragment *a, const BinRef &b) const { return Before(a, Fragment(b)); }
    static bool Before(cITSSimFragment *a, cITSSimFragment *b);
};
// The order within a layer, by sort index: descending in layer 0, ascending in the others.
bool IsBeforeInLayer(cITSSimFragment *a, cITSSimFragment *b, uint16_t layer);
// The fragments' full order (0x72079e, the comparator of every sort 0x72041d here): by layer, then
// within it.
struct FragmentSortLess {
    bool operator()(const BinRef &a, const BinRef &b) const;
};

} // namespace nTSCASCore::bincat
