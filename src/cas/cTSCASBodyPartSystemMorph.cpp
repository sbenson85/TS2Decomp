// nTSCASCore::cTSCASBodyPartSystem (lane JY): adding morphs to the modifier stack (slots 48, 49), importing per-part
// data from another object (slot 5) and the face-0 resource cache (face-0 slot 14).
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/cTSCASBodyPartSystemMesh.h" // PartIdentity

#include "cas/cTSBodyPartData.h"
#include "rz/ServiceGetters.h"
#include "rz/StringKeyParser.h"
#include "sg/SGNodeInterfaces.h"
#include "ts/cTSPersistSystem.h"

#include <cstring>
#include <string>
#include <vector>

namespace nTSCASCore {

namespace {

int32_t RecordCount(const BodyPartEntryVector *stack) { return static_cast<int32_t>(stack->size()); }

} // namespace

// ---- Slot 48: a morph by name -----------------------------------------------------------------------------------------

void BodyPartSystemIface::AddMorph(const char *name, float weight, uint8_t merge)
{
    if (!mStack->empty() && merge != 0) {
        BodyPartEntry *const top = &mStack->back();
        if (top->mKind == 1 && _stricmp(top->Name(), name) == 0) {
            float w = weight + top->mWeight;
            top->mWeight = w;
            if (w > 1.0f) {
                top->mWeight = 1.0f;
                w = 1.0f;
            }
            if (0.0f > w) top->mWeight = 0.0f;
            PartMeshPointers entries;
            cTSCASBodyPartSystem *const system = System();
            system->CollectMeshes(&entries);
            for (PartMeshEntry *e : entries) {
                if (e->mStackIndex != RecordCount(mStack) || e->mEnabled == 0) continue;
                if (e->mKind == mLastKind && e->mKey == mLastKey) {
                    for (PartMeshGroup &group : e->mGroups) {
                        for (PartMeshVertex &v : group) std::memcpy(v.mPosition, v.mBase, sizeof(v.mPosition));
                    }
                    system->ApplyArchetype(top, e);
                } else {
                    e->mStackIndex = -1;
                }
            }
            return;
        }
    }
    mStack->push_back(BodyPartEntry(name, 1, weight));
}

// ---- Slot 49: a named weight, relative -------------------------------------------------------------------------------

void BodyPartSystemIface::AddNamedWeight(const char *name, float weight)
{
    if (name == nullptr) return;
    if (!mStack->empty()) {
        BodyPartEntry *const top = &mStack->back();
        if (top->mKind == 7 && _stricmp(top->Name(), name) == 0) {
            const float weightBefore = top->mWeight;
            const float from = weightBefore + top->mExtra;
            const float to = from + weight;
            top->mWeight = weightBefore + weight;
            PartMeshPointers entries;
            cTSCASBodyPartSystem *const system = System();
            system->CollectMeshes(&entries);
            for (PartMeshEntry *e : entries) {
                if (e->mStackIndex != RecordCount(mStack)) continue;
                if (e->mKind == mLastKind && e->mKey == mLastKey) {
                    system->ChangeNamedModifierWeight(top, e, from, to);
                } else {
                    e->mStackIndex = -1;
                }
            }
            return;
        }
    }
    const float extra = Face()->SumNamedWeights(name, 0);
    mStack->push_back(BodyPartEntry(name, 7, weight, extra));
}

void cTSCASBodyPartSystem::PushNamedWeight(const char *name, float weight, bool merged)
{
    const float extra = Iface()->SumNamedWeights(name, 0);
    mStack->push_back(BodyPartEntry(name, merged ? 2 : 7, weight, extra));
}

// ---- Slot 5: per-part data from another object ------------------------------------------------------------------------

void BodyPartSystemIface::ImportPartData(void *source, const char *name)
{
    if (source == nullptr || name == nullptr) return;
    const std::string unused(name); // the original builds (and destroys) a copy of the name it never reads
    auto *const parts = static_cast<cITSBodyPartData *>(source);
    for (const uint32_t partDataId : *parts->GetIds()) {
        uint32_t kind, key, level, id;
        parts->SplitId(partDataId, &kind, &key, &level, &id);
        const PartPointVector *const points = parts->GetPoints(partDataId);
        if (points == nullptr) continue;
        if (kind == 7) kind = 3;
        Archetype *const archetype = System()->GetOrLoadArchetype(name, kind, id == 0 ? key : 0, id, level, false, true);
        archetype->mPoints = *points;
    }
}

// ---- Face-0 slot 14: the resource cache -------------------------------------------------------------------------------

namespace {

// A human's age in the names of its resources (one sex for both 'u', until the teens).
const char *HumanFaceName(uint32_t kind, bool female)
{
    switch (kind) {
    case 0: return "puFace";
    case 1: return "cuFace";
    case 2: return female ? "tfFace" : "tmFace";
    case 4: return female ? "efFace" : "emFace";
    default: return female ? "afFace" : "amFace";
    }
}

// A pet's species, and whether it is young.
const char *PetPrefix(uint32_t age, bool young)
{
    switch (age) {
    case 1: return young ? "wu" : "du";
    case 2: return young ? "wu" : "lu";
    case 3: return young ? "ku" : "fu";
    default: return nullptr;
    }
}

struct PetPartName {
    uint32_t mCategory; // OutfitCategory bit
    const char *mName;
};
constexpr PetPartName kEars[] = {{0x80, "EarsUp"}, {0x200, "EarsFlop"}};
constexpr PetPartName kTails[] = {{0x40, "TailLong"},     {0x100, "TailBob"},    {0x400, "TailLongBrush"},
                                  {0x800, "TailBobBrush"}, {0x1000, "TailSpitz"}, {0x2000, "TailSpitzBrush"}};

template <size_t N> const char *NameInCategories(const PetPartName (&names)[N], uint32_t categories)
{
    for (const PetPartName &part : names) {
        if ((categories & part.mCategory) != 0) return part.mName;
    }
    return nullptr;
}

const char *PetPartNameOf(uint32_t id, uint32_t categories)
{
    switch (id) {
    case 1: return "Body";
    case 2: return "Face";
    case 3: return NameInCategories(kEars, categories);
    case 4: return NameInCategories(kTails, categories);
    default: return nullptr;
    }
}

} // namespace

bool cTSCASBodyPartSystem::GetPartResourceName(uint32_t kind, uint32_t key, uint32_t id, cRZString *name) const
{
    if (mAge == 0) {
        if (id != 0) return false;
        name->mString = HumanFaceName(kind, key == 1);
        return true;
    }
    const char *const prefix = PetPrefix(mAge, kind == 5);
    if (prefix == nullptr) return false;
    name->mString = prefix;
    const char *const part = PetPartNameOf(id, mCategoryMask);
    if (part == nullptr) return false;
    name->mString += part;
    return true;
}

void *cTSCASBodyPartSystem::GetPartResource(uint32_t kind, uint32_t key, uint32_t flag)
{
    const PartIdentity part(kind, key, flag);
    cRZAutoRefCount<cIGZUnknown> &resource = mResources[static_cast<uint32_t>(part.TableKey())];
    if (resource.Get() == nullptr) {
        cRZString name;
        if (GetPartResourceName(part.mKind, part.mKey, flag, &name)) {
            name.mString += "_cres";
            StringKeyParser::Result resourceKey = {};
            StringKeyParser::ParseKey(&resourceKey, name.ToChar(), 0xe519c933, nullptr);
            CachedService<cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>()->GetResource(
                &resourceKey.value, nGZSceneGraph::cICompositionTreeNode::kIid, resource.AsPPVoid(), 0, 0);
        }
    }
    return resource.Get();
}

} // namespace nTSCASCore
