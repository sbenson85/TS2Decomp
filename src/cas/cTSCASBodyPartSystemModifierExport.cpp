// nTSCASCore::cTSCASBodyPartSystem (lane KA): slot 42, which writes the modifier stack out as modifier texts, the
// inverse of slot 41 (cTSCASBodyPartSystemModifiers.cpp). The face's `this` is the subobject at +0x1c; see
// cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"

#include "cas/ModifierText.h"

#include <string>
#include <utility>
#include <vector>

namespace nTSCASCore {

namespace {

// The codes a modifier text carries (what slot 41's parser 0xb5ebe0 reads back).
constexpr int32_t kCodeMorph = 1;       // record kind 1
constexpr int32_t kCodeWeight = 2;      // record kind 2
constexpr int32_t kCodeGroup = 3;       // record kind 0
constexpr int32_t kCodeMergedWeight = 4; // record kind 7

struct ModifierText {
    std::string mName;
    int32_t mCode;
    float mWeight;
};

} // namespace

void BodyPartSystemIface::ExportModifierTexts(NameVector *out)
{
    out->clear();
    std::vector<ModifierText> texts;
    std::string group; // the last group's name: a group equal to it is not repeated
    for (const BodyPartEntry &e : *mStack) {
        if (e.mWeight == 0.0f && e.mKind != 0) continue;
        std::string name(e.Name());
        int32_t code;
        switch (e.mKind) {
        case 1:
            code = kCodeMorph;
            // A full-weight morph before any group starts the list again.
            if (e.mWeight >= 1.0f && group.empty()) texts.clear();
            break;
        case 7: code = kCodeMergedWeight; break;
        case 2: code = kCodeWeight; break;
        case 0:
            if (name == group) continue;
            code = kCodeGroup;
            group = name;
            break;
        default: continue;
        }
        texts.push_back({std::move(name), code, e.mWeight});
    }
    for (const ModifierText &t : texts) {
        cRZString name(t.mName.c_str());
        cRZString text;
        if (FormatModifierText(&name, &t.mCode, &t.mWeight, &text)) out->push_back(text);
    }
}

} // namespace nTSCASCore
