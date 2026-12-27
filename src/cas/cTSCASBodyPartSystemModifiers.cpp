// nTSCASCore::cTSCASBodyPartSystem (lane JZ): slot 41, which rebuilds the morph part of the modifier stack from a list
// of modifier texts. The face's `this` is the subobject at +0x1c; see cTSCASBodyPartSystem.h.
#include "cas/ModifierText.h"
#include "cas/cTSCASBodyPartSystem.h"

#include <string>

namespace nTSCASCore {

namespace {

constexpr const char *kNoGroup = "";
constexpr const char *kAllRegions = "body;brow;eyes;cranium;snout;"; // the group naming every region is no group

// Kinds a modifier text has.
enum ModifierKind : int32_t {
    kModifierMorph = 1,
    kModifierWeightMerged = 2,
    kModifierGroup = 3,
    kModifierWeight = 4,
};

} // namespace

void BodyPartSystemIface::ApplyModifierTexts(const NameVector *texts)
{
    cTSCASBodyPartSystem *const system = System();
    std::string group; // the last group pushed
    system->RemoveMorphRecords();
    Face()->PushKind0(kNoGroup);
    for (const cRZString &text : *texts) {
        cRZString name;
        int32_t kind = 0;
        float weight = 0.0f;
        if (!ParseModifierText(&text, &name, &kind, &weight)) continue;
        std::string &n = name.mString;
        switch (kind) {
        case kModifierMorph:
            if (group.empty() && weight >= 1.0f) {
                system->RemoveMorphRecords();
                Face()->PushKind0(kNoGroup);
            }
            Face()->AddMorph(n.c_str(), weight, 0);
            break;
        case kModifierWeight:
        case kModifierWeightMerged:
            system->PushNamedWeight(n.c_str(), weight, kind == kModifierWeightMerged);
            break;
        case kModifierGroup:
            if (n == kAllRegions) n.clear();
            if (group != n) {
                Face()->PushKind0(n.c_str());
                group = n;
            }
            break;
        default:
            break;
        }
    }
}

} // namespace nTSCASCore
