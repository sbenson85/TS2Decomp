#pragma once
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "game/vtable.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/ServiceGetters.h"
#include "sg/cGeometryNode.h"
#include "sg/cGeometryNodeIterators.h"

#include <cstdint>
#include <cstring>
#include <vector>

namespace nGZSceneGraph {
class cICompositionTreeNode;
class cIObjectGraphNode;
class cIShape;
class cIShapeRefNode;
}

namespace ifaces {
class cITSSimOutfitData;
}

// What the files of nTSCASCore::cTSSimOutfitData share, and free functions it calls. RVAs are 1.18.0.187.
namespace nTSCASCore {

class cITSSimOutfitData;

inline ifaces::cITSPersistSystem *PersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10fc6bc, 0x056b906e, 0x9af5e924>();
}
inline cITSSkinCatalog *SkinCatalog()
{
    return CachedService<cITSSkinCatalog, ts2_rva_10fc6c0, 0x4bcf1bb0, 0x0bcf1b58>();
}

inline cITSCASBodyPartSystem *BodyPartSystem()
{
    return CachedService<cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
}

// 0x4f5de0: whether two 16-byte ids (resource keys, tones, families) are equal. The game's one is hooked with the genetics.
inline bool IsSameId(const cGZPersistResourceKey &a, const cGZPersistResourceKey &b)
{
    return std::memcmp(&a, &b, sizeof(a)) == 0;
}
// What the tones of the skins say: a hair tone all of one colour of hair has, and the skin tone taken where a Sim's own is
// not installed.
inline constexpr cGZPersistResourceKey kBlackHairTone{1, 0, 0, 0};
inline constexpr cGZPersistResourceKey kGreyHairTone{5, 0, 0, 0};
inline constexpr cGZPersistResourceKey kAnyHairTone{6, 0, 0, 0}; // of hair that goes with every tone
inline constexpr cGZPersistResourceKey kDefaultSkinTone{2, 0, 0, 0};

// Flags of skins (cITSSkinEntryBase::GetFlags): hair not for the categories the catalog's MappedId2 flags, and the skin to
// wear by default.
constexpr uint32_t kFlaggedHair = 2;
constexpr uint32_t kUseByDefault = 4;
constexpr uint32_t kWithoutFlaggedHair = 1;
// And of skins no Sim is given at random (cTSSimOutfitData::MakeForAge).
constexpr uint32_t kOneSimsOwn = 1; // made for one Sim (cTSOutfitMatchSkinFilter)
constexpr uint32_t kHidden = 8;     // the skin's data keeps it from being picked: never given at random or by default

inline bool IsZero(const cGZPersistResourceKey &key) { return IsSameId(key, *GetZeroResourceKey()); }

inline const Key16 *AsKey16(const cGZPersistResourceKey *key) { return reinterpret_cast<const Key16 *>(key); }
inline const SkinKey *AsSkinKey(const cGZPersistResourceKey *key) { return reinterpret_cast<const SkinKey *>(key); }

// The resource named by `key`, when there is one with the interface T.
template <class T>
bool GetResource(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey *key, uint32_t iid, cRZAutoRefCount<T> &out)
{
    return persist->GetResource(AsKey16(key), iid, out.AsPPVoid(), 0, 0);
}
inline bool GetSkin(ifaces::cITSPersistSystem *persist, const cGZPersistResourceKey *key, cRZAutoRefCount<cITSSkinEntry> &skin)
{
    return GetResource(persist, key, cITSSkinEntry::kInterfaceId, skin);
}

// An outfit as the skin filters' MatchOutfit takes it.
inline ifaces::cITSSimOutfitData *FilterView(cITSSimOutfitData *outfit) { return As<ifaces::cITSSimOutfitData>(outfit); }

// The names of a mesh's subsets, from the first.
class SubsetNames {
public:
    explicit SubsetNames(nGZSceneGraph::cIGeometryNode *geometry) { geometry->GetSubsetNames(&mRange); }
    ~SubsetNames()
    {
        if (mRange.mEnd) mRange.mEnd->Release();
        if (mRange.mBegin) mRange.mBegin->Release();
        if (mRange.mCursor) mRange.mCursor->Release();
    }
    SubsetNames(const SubsetNames &) = delete;
    SubsetNames &operator=(const SubsetNames &) = delete;

    bool AtEnd() const { return Cursor()->IsEqual(static_cast<nGZSceneGraph::cIGeometryNameIterator *>(mRange.mEnd)); }
    const char *Get() const { return Cursor()->Get(); }
    void Next() { Cursor()->Next(); }

private:
    nGZSceneGraph::cIGeometryNameIterator *Cursor() const
    {
        return static_cast<nGZSceneGraph::cIGeometryNameIterator *>(mRange.mCursor);
    }
    nGZSceneGraph::cGeometrySubsetRange mRange{};
};

// 0xb98120 (__cdecl): the first shape of the node whose mesh has the subset `name` (case-blind), and that mesh; both null
// when none has.
void __cdecl FindShapeWithSubset(nGZSceneGraph::cIShapeRefNode *shapes, const char *name, nGZSceneGraph::cIShape **outShape,
                                 nGZSceneGraph::cIGeometryNode **outMesh);

// 0xc76be0 (__cdecl): takes every extension of the kind `iid` off the node.
__declspec(noinline) void __cdecl RemoveExtensionsOfKind(uint32_t iid, nGZSceneGraph::cIObjectGraphNode *node);

// 0xc76c30 (__cdecl): the same for the node and everything under it.
void __cdecl RemoveExtensionsOfKindInTree(uint32_t iid, nGZSceneGraph::cICompositionTreeNode *node);

// 0xb9bec0 (__cdecl): asks for the textures the material names, to be loaded in the background. Whether there is such a
// material.
bool __cdecl PreloadMaterialTextures(const cGZPersistResourceKey *material);

// 0xbab1e0 (__cdecl): nTSSG::BuildCompositeMaterialTextures with every mask at its full amount.
__declspec(noinline) uint32_t __cdecl BuildLayeredMaterial(const std::vector<cIGZString *> *names,
                                                           const std::vector<cIGZString *> *masks, cIGZString *out,
                                                           uint8_t reloadExisting, uint8_t forceComposite, uint8_t hair,
                                                           uint8_t rgba, const char *templateMaterial);

} // namespace nTSCASCore
