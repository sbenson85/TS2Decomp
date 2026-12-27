// nTSCASCore::cTSCASBodyPartSystem (lane KA): slot 25, which rebuilds a part's materials and hands their new names to
// the parts whose subsets use them. The face's `this` is the subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSSkinBase.h"

#include "gz/cIGZString.h"
#include "sg/cShape.h"

#include <cstring>

namespace nTSCASCore {

namespace {

const char *TextOf(const cRZString &s)
{
    return reinterpret_cast<const cIGZString *>(&s)->ToChar();
}

// The shape shows the part material on the user's subset.
void SetSubsetMaterial(nGZSceneGraph::cIShape *part, const PartMaterial &material, const PartMaterialUser &user)
{
    const char *const subset = TextOf(user.mSubset);
    part->BindMaterial(TextOf(material.mName), subset);
}

} // namespace

bool BodyPartSystemIface::RebuildPartMaterials(uint32_t kind, uint32_t key, uint32_t materialArg, uint8_t applyToParts)
{
    bool renamed = false;
    cTSCASBodyPartSystem *const system = System();
    for (const uint32_t id : mListC) system->GetOrLoadPartMesh(kind, key, id, 0);
    PartMaterialMap &materials = (*mMaterials)[PartTableKey(kind, key)];
    for (auto &[unused, material] : materials) {
        if (material.mUsers.empty() || material.mRebuildable == 0) continue;
        const char *const name = system->BuildPartMaterial(&material, kind, key, mAge, static_cast<uint8_t>(materialArg));
        if (name == nullptr) continue;
        material.mName.mString.assign(name, std::strlen(name));
        renamed = true;
        if (!applyToParts) continue;
        for (const PartMaterialUser &user : material.mUsers) {
            nGZSceneGraph::cIShape *const part = ShapeOf(user.mKind, user.mKey, user.mId);
            if (part == nullptr) continue;
            CasGuid zero{};
            std::memcpy(&zero, nTSCASCore::GetZeroResourceKey(), sizeof(zero));
            if (std::memcmp(&user.mGuid, &zero, sizeof(CasGuid)) == 0) {
                SetSubsetMaterial(part, material, user);
                continue;
            }
            nGZSceneGraph::ShapeLodVector ids;
            part->GetPartLods(&ids);
            for (const uint32_t partId : ids) {
                for (const auto &held : system->GetOrLoadPartMesh(user.mKind, user.mKey, user.mId, partId)->mLinks) {
                    const cTSCASLockedObject *const link = held.Get();
                    if (link == nullptr || !link->mEnabled || !link->mShape) continue;
                    if (std::memcmp(&link->Family(), &user.mGuid, sizeof(CasGuid)) == 0) SetSubsetMaterial(link->mShape.Get(), material, user);
                }
            }
        }
    }
    return renamed;
}

} // namespace nTSCASCore
