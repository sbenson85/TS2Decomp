#pragma once
#include "cas/cTSCASSystem.h"
#include "cas/cTSMeshOverlayEntry.h" // ResourceKeyVector
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "cas/cTSSkinEntry.h"
#include "gz/PadSlots.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZWinProc.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSPersistSystem.h"

#include <cstddef>
#include <cstdint>

class cITSFamily;
class cITSPerson;
class cITSWinSimView;
class cTSUIPropertyTable;
namespace ifaces {
class cIGZWinMgr;
}
namespace nGZSceneGraph {
class cICompositionTreeNode;
}

// What the dresser's dialog (cTSWinProcClothingDialog), the clothing shop's (cTSWinProcClothingPurchaseDialog) and their
// grids of thumbnails have in common: the services they ask, outfits and skins, the view of the sim.

// 0x23f55f (__cdecl): the outfit category (a bit of nTSCASCore's kCategory*) of an outfit category index; everyday (1)
// for an index that is none.
uint32_t __cdecl OutfitCategoryOfIndex(uint32_t index);

// 0x744802 (__cdecl): the user data (cIGZWin slot 99) of a window and of every window below it.
void __cdecl SetUserDataOfTree(ifaces::cIGZWin *window, ifaces::cIGZWin *userWindow);
// 0x7447d3 (__cdecl): the visitor SetUserDataOfTree runs on each window (cIGZWin::VisitChildren).
bool __cdecl SetUserDataOfTreeVisitor(ifaces::cIGZWin *parent, uint32_t id, ifaces::cIGZWin *window, void *userWindow);

namespace clothing {

using Key = cGZPersistResourceKey;
using KeyVector = nTSCASCore::ResourceKeyVector;
using Outfit = nTSCASCore::cITSSimOutfitData;
using SkinEntryRef = cRZAutoRefCount<nTSCASCore::cITSSkinEntry>;
using WindowRef = cRZAutoRefCount<ifaces::cIGZWin>;

constexpr uint32_t kOutfitTypeId = 0xac598eac; // cTSSimOutfitData
constexpr uint32_t kOutfitIid = 0xac598ea8;

constexpr uint32_t kPersonDataFamily = 0x3d;

// The group of the texts a dialog's script and the object dialogs share, and of the images of the UI.
constexpr uint32_t kUIImageGroup = 0x499db772;
constexpr uint32_t kTextGroup = 0x7fa7dc7c;

// The parts a dialog keeps a try-on category for (0xded368).
constexpr uint32_t kOutfitParts[] = {nTSCASCore::kPartHair, nTSCASCore::kPartFace,   nTSCASCore::kPartTop,
                                     nTSCASCore::kPartBody, nTSCASCore::kPartBottom, nTSCASCore::kPartAccessory};

// The resource counts before the instance, as in Create-a-Sim's own order of skins (nTSCASCore::SkinKeyLess).
struct KeyLess {
    bool operator()(const Key &a, const Key &b) const
    {
        if (a.type != b.type) return a.type < b.type;
        if (a.group != b.group) return a.group < b.group;
        if (a.resource != b.resource) return a.resource < b.resource;
        return a.instance < b.instance;
    }
};

inline bool SameKey(const Key &a, const Key &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

inline bool IsZeroKey(const Key &key) { return SameKey(key, *nTSCASCore::GetZeroResourceKey()); }

bool Contains(const KeyVector &keys, const Key &key);

// A resource key under the Create-a-Sim code's name for it (the same four words).
inline const nTSCASCore::SkinKey *AsSkinKey(const Key *key) { return reinterpret_cast<const nTSCASCore::SkinKey *>(key); }

inline cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

inline nTSCASCore::cITSCASSystem *CASSystem()
{
    return CachedService<nTSCASCore::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
}

inline nTSCASCore::cITSSkinCatalog *SkinCatalog()
{
    return CachedService<nTSCASCore::cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
}

// A skin read by the persist system, and one the skin catalog knows (or reads).
bool LoadSkin(const Key &key, SkinEntryRef &skin);
bool FindSkin(const Key &key, SkinEntryRef &skin);

// The skin tone a skin is shown on when it is shown on no sim.
Key DefaultSkinTone();

inline ifaces::cIGZWin *FindChild(ifaces::cIGZWin *window, uint32_t id)
{
    return static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromIDRecursive(id));
}

// The slots of the outfit whose arguments cITSSimOutfitData declares as words, typed.
namespace outfit {
struct SkinToneSetter : padslots::PurePadAfter<cIGZUnknown, 52> {
    virtual void SetSkinTone(const Key &skinTone) = 0; // slot 55
};
struct PartsAttacher : padslots::PurePadAfter<SkinToneSetter, 34> {
    // Slot 90: the skins of a category's parts put on a model. cTSSimOutfitData's ApplyParts: whether what is worn
    // comes off first, and whether nothing worn is used again; 1 and 0 from 0x6cd797 and 0x6d004c.
    virtual void AttachParts(nGZSceneGraph::cICompositionTreeNode *model, uint32_t category, uint32_t parts,
                             uint32_t undoFirst, uint32_t neverReuse) = 0;
};
} // namespace outfit

void SetSkinTone(Outfit *outfit, const Key &skinTone);

// Adds each of `keys` to the outfit, and what an outfit has of a part in a category to another list.
void AddPartKeys(Outfit *outfit, uint32_t part, uint32_t category, const KeyVector &keys);
void AppendPartKeys(KeyVector &keys, Outfit *outfit, uint32_t part, uint32_t category);

// Puts the outfit's try-on clothes for `part` on the sim in the view, in place of what it wears there: a top and a bottom
// together, or a whole-body outfit. Then the view's body shape is set again. TurnView turns the sim (kZAxisRotation).
void ShowTryOnParts(cITSWinSimView *view, Outfit *outfit, uint32_t part);
void TurnView(cITSWinSimView *view, const cTSUIPropertyTable &properties);

// The clothes a family owns (the sim fragments of its collection).
class cIOwnedClothes : public padslots::PurePadAfter<cIGZUnknown, 18> {
public:
    static constexpr uint32_t kIid = 0x0c560f33;

    virtual const Key *GetSkinKey() = 0; // slot 21
};

// The user interface's cIUIBridge as far as the dialogs use it.
class cIUIBridgeSelection : public padslots::PurePadAfter<cIGZUnknown, 6> {
public:
    virtual cITSPerson *GetSelectedPerson() = 0; // slot 9
};

cITSFamily *FamilyOf(cITSPerson *person);
KeyVector OwnedClothes(cITSFamily *family);

// The script's window with `procedure` as its window procedure. The window comes to the procedure through its
// OnGenMessage5. False when there is none or it does not take the procedure.
bool LoadDialogWindow(uint32_t script, cIGZWinProc *procedure);

// What the two dialogs' primitive hands Bind as its second word: the primitive's operand.
struct DialogOperand {
    uint8_t mUnidentified0[9];
    uint8_t mDialog; // +0x09: which dialog, '1' the closet of a business, '.' its clothing rack
    uint8_t mUnidentifiedA[5];
    uint8_t mFirstLocal; // +0x0f: the tree local the dialog's parameters start at
};
static_assert(offsetof(DialogOperand, mDialog) == 0x09 && offsetof(DialogOperand, mFirstLocal) == 0x0f, "layout");

// Prices do not fit a tree local; they come as two, units and ten thousands.
constexpr int32_t kLocalPriceUnit = 10000;

} // namespace clothing
