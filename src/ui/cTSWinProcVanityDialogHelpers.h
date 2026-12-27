#pragma once
// What the two halves of cTSWinProcVanityDialog share (cTSWinProcVanityDialog.size.cpp, cTSWinProcVanityDialogLook.size.cpp):
// the services they ask, the script's jewelry panel and the outfit category buttons.
#include "cas/cITSCASBodyPartSystem.h"
#include "cas/cTSCASSystem.h"
#include "cas/cTSSimOutfitData.h"
#include "cas/cTSSkinCatalog.h"
#include "gz/PadSlots.h"
#include "gz/cIGZWin.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "rz/ServiceGetters.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cTSWinProcVanityDialog.h"

#include <cstdint>

namespace vanity {

constexpr uint32_t kJewelryPanel = 0x2cedf329;

// The body part system's ClearData: everything.
constexpr uint32_t kAllFaceData = 0x1f;

// The parts the dialog keeps a try-on category for (0xdedda0), the face without keys of its own.
constexpr uint32_t kOutfitParts[] = {nTSCASCore::kPartHair, nTSCASCore::kPartFace,   nTSCASCore::kPartTop,
                                     nTSCASCore::kPartBody, nTSCASCore::kPartBottom, nTSCASCore::kPartAccessory};

constexpr uint32_t kCategoryButtons[] = {
    cTSWinProcVanityDialog::kButtonEveryday,  cTSWinProcVanityDialog::kButtonFormal,
    cTSWinProcVanityDialog::kButtonUnderwear, cTSWinProcVanityDialog::kButtonSleepwear,
    cTSWinProcVanityDialog::kButtonSwimwear,  cTSWinProcVanityDialog::kButtonAthletic,
    cTSWinProcVanityDialog::kButtonOuterwear,
};

inline nTSCASCore::cITSCASBodyPartSystem *BodyPartSystem()
{
    return CachedService<nTSCASCore::cITSCASBodyPartSystem, ts2_rva_10faf70, 0xeb7d6513, 0xcb7d64f8>();
}

inline nTSCASCore::cITSCASSystem *CASSystem()
{
    return CachedService<nTSCASCore::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
}

inline cITSPersistSystem *PersistSystem()
{
    return CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

// The original asks for the skin catalog in Bind and RefreshHead and uses it for nothing; all that remains is that the
// service's cell is filled.
inline void FetchSkinCatalog()
{
    CachedService<nTSCASCore::cITSSkinCatalog, ts2_rva_10faf74, 0x4bcf1bb0, 0x0bcf1b58>();
}

// A resource key under the Create-a-Sim code's name for it (the same four words).
inline const nTSCASCore::SkinKey *AsSkinKey(const cGZPersistResourceKey *key)
{
    return reinterpret_cast<const nTSCASCore::SkinKey *>(key);
}

inline bool SameKey(const nTSCASCore::SkinKey &a, const nTSCASCore::SkinKey &b)
{
    return a.type == b.type && a.group == b.group && a.instance == b.instance && a.resource == b.resource;
}

// The outfit's slot 72 with its key list typed (cITSSimOutfitData declares its arguments as three words): adds every key
// of a list, which may be null.
class cISimOutfitKeyLists : public padslots::PurePadAfter<cIGZUnknown, 69> {
public:
    virtual void AddPartKeys(uint32_t parts, uint32_t category, const nTSCASCore::ResourceKeyVector *keys) = 0; // 72
};

inline void AddPartKeys(nTSCASCore::cITSSimOutfitData *outfit, uint32_t parts, uint32_t category,
                        const nTSCASCore::ResourceKeyVector *keys)
{
    static_cast<cISimOutfitKeyLists *>(static_cast<cIGZUnknown *>(outfit))->AddPartKeys(parts, category, keys);
}

inline ifaces::cIGZWin *FindChild(ifaces::cIGZWin *window, uint32_t id)
{
    return static_cast<ifaces::cIGZWin *>(window->GetChildWindowFromIDRecursive(id));
}

// The child window with this id, counted into `out`.
inline bool FindPanel(ifaces::cIGZWin *window, uint32_t id, cRZAutoRefCount<ifaces::cIGZWin> &out)
{
    return window->GetChildInterfaceRecursive(id, ::cIGZWin::kIid, out.AsPPVoid());
}

} // namespace vanity
