// nTSCASCore::cTSCASBodyPartSystem: the age, the archetypes by name, the snapshots and what is kept of a part.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSSimOutfitData.h" // PartsOfSpecies
#include "cas/cTSSkinBase.h"
#include "cas/AgeBits.h"

#include <cstring>

namespace nTSCASCore {

namespace {

const uint8_t *ZeroGuid()
{
    return reinterpret_cast<const uint8_t *>(nTSCASCore::GetZeroResourceKey());
}

// 16 bytes copied like the original's movups load-then-store.
void CopyBlock16(void *dest, const void *src)
{
    uint8_t block[16];
    std::memcpy(block, src, sizeof(block));
    std::memcpy(dest, block, sizeof(block));
}

} // namespace

// ---- The archetypes of the current age (slots 6, 7) -------------------------------------------------------------------

void BodyPartSystemIface::EraseAgeName(const char *name) { AgeArchetypes().erase(SurfaceName(name, std::strlen(name))); }

bool BodyPartSystemIface::HasAgeName(const char *name)
{
    const ArchetypeTable &archetypes = AgeArchetypes();
    return archetypes.find(SurfaceName(name, std::strlen(name))) != archetypes.end();
}

// ---- Snapshots (slots 12, 13) ----------------------------------------------------------------------------------------

void BodyPartSystemIface::SaveSnapshot(int32_t id)
{
    BodyPartSnapshot &snapshot = (*mSnapshots)[id];
    snapshot.mAgeMask = AgeIndexBit(mAge);
    CopyBlock16(snapshot.mBlocks[0], mBlockB8);
    CopyBlock16(snapshot.mBlocks[1], mBlockC8);
    CopyBlock16(snapshot.mBlocks[2], mBlockD8);
    snapshot.mStack = *mStack;
    CopyBlock16(snapshot.mKeys[0], mKeys[0]);
    CopyBlock16(snapshot.mKeys[1], mKeys[1]);
    snapshot.mCoatFlags = mCoatFlags;
}

bool BodyPartSystemIface::RestoreSnapshot(int32_t id)
{
    const auto it = mSnapshots->find(id);
    if (it == mSnapshots->end()) return false;
    BodyPartSnapshot &snapshot = it->second;
    cTSCASBodyPartSystem *const system = System();
    system->ForgetRegionGroup();
    system->ClearPartMeshes();
    Face()->SetAge(snapshot.mAgeMask);
    Face()->StoreBlockB8(snapshot.mBlocks[0]);
    Face()->StoreBlockC8(snapshot.mBlocks[1]);
    Face()->StoreBlockD8(snapshot.mBlocks[2]);
    *mStack = snapshot.mStack;
    CopyBlock16(mKeys[0], snapshot.mKeys[0]);
    CopyBlock16(mKeys[1], snapshot.mKeys[1]);
    mCoatFlags = snapshot.mCoatFlags;
    system->UpdateCategoryMask();
    return true;
}

// ---- The age (slot 71) -----------------------------------------------------------------------------------------------

void BodyPartSystemIface::SetAge(uint32_t code)
{
    const uint32_t age = SpeciesFlagsToCode(code);
    if (age == mAge) return;
    mAge = age;
    CopyBlock16(mBlockD8, ZeroGuid());
    cTSCASBodyPartSystem *const system = System();
    system->ResetKeys();
    system->UpdateCategoryMask();
    Face()->ClearRegionMasks();
    Face()->ResetState();
    mUsesPlainCoat = 0;
    mResources.clear();
    system->InitCategoryLists();
    system->InitTargetSurfaceNames();
}

// ---- Face-0 slot 13 --------------------------------------------------------------------------------------------------

void cTSCASBodyPartSystem::RemoveMorphRecords()
{
    const auto isMorph = [](const BodyPartEntry &record) {
        return record.mKind == 7 || record.mKind == 2 || record.mKind == 1 || record.mKind == 0;
    };
    for (auto record = mStack->begin(); record != mStack->end();) record = isMorph(*record) ? mStack->erase(record) : record + 1;
    ClearPartMeshes();
}

// ---- What is kept of a part ------------------------------------------------------------------------------------------

void cTSCASBodyPartSystem::ForgetRegionGroup()
{
    mActiveRegions->clear();
    mRegion.mString.clear();
}

void cTSCASBodyPartSystem::ClearPartMeshes()
{
    mMeshes->clear();
    mMaterials->clear();
}

void cTSCASBodyPartSystem::ForgetParts(uint32_t id)
{
    for (const uint32_t kind : mListA) {
        for (const uint32_t key : mListB) {
            const uint32_t part = (((id & 0xff) << 7) | (kind & 0x7f)) << 1 | (key & 1);
            if (mRegionMasks != nullptr) mRegionMasks->erase(static_cast<int32_t>(part));
            if (mShapes != nullptr) mShapes->erase(static_cast<int32_t>(part));
            if (mActiveRegions != nullptr) mActiveRegions->erase(part);
            if (mMeshes != nullptr) mMeshes->erase(static_cast<int32_t>(part));
            for (auto &[name, archetype] : mArchetypes[mAge]) archetype.erase(part);
            for (auto &[name, modifier] : mModifiers) modifier.erase(part);
        }
    }
    mRegion.mString.clear();
}

void cTSCASBodyPartSystem::UpdateCategoryMask()
{
    const uint32_t mask = PartsOfSpecies(AgeIndexBit(mAge), reinterpret_cast<const cGZPersistResourceKey *>(mGuids[3]));
    if (mask == mCategoryMask) return;
    if (mAge != 0) {
        const uint32_t lost = mCategoryMask & ~mask;
        for (const uint32_t id : {1u, 2u, 3u, 4u}) {
            if ((lost & PartIdCategoryMask(id)) != 0) ForgetParts(id);
        }
    }
    mCategoryMask = mask;
}

} // namespace nTSCASCore
