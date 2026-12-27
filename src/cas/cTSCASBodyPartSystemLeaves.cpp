// nTSCASCore::cTSCASBodyPartSystem: the part materials' look-up and what a subset's name says about its material (lane
// 261221at). See cTSCASBodyPartSystem.h.
#include "cas/cTSCASBodyPartSystem.h"
#include "cas/SkinTextureLayers.h" // SubsetGroup

#include <cstring>
#include <string>

namespace nTSCASCore {

namespace {

// The pet subsets known by the start of their name (compared without case); the first match counts.
struct SubsetPrefix {
    const char *mPrefix;
    SubsetGroup mGroup;
    int32_t mLayer;
};
constexpr SubsetPrefix kPetSubsets[] = {
    {"facefurcards5", kFaceGroup, 5},
    {"facefurcards7", kFaceGroup, 6},
    {"facefurcards", kFaceGroup, 4},
    {"bodyfurcards5", kBodyGroup, 8},
    {"bodyfurcards7", kBodyGroup, 9},
    {"bodyfurcards9", kBodyGroup, 10},
    {"bodyfurcards11", kBodyGroup, 11},
    {"bodyfurcards", kBodyGroup, 7},
    {"tailfurcards5", kTailGroup, 17},
    {"tailfurcards7", kTailGroup, 16},
    {"tailfurcards", kTailGroup, 15},
    {"ear", kFaceGroup, 1},
    {"teeth", kBodyGroup, 2},
    {"tongue", kBodyGroup, 2},
    {"dutailbrushalpha3", kTailGroup, 12},
    {"dutailbrushalpha5", kTailGroup, 13},
    {"dutailbrushalpha7", kTailGroup, 14},
    {"lutailbrushalpha3", kTailGroup, 12},
    {"lutailbrushalpha5", kTailGroup, 13},
    {"lutailbrushalpha7", kTailGroup, 14},
    // ORIGINAL-BUG: 0xb5fdc0 means "futaillongbrushalpha3", "...5" and "...7" (layers 12, 13 and 14) but compares only
    // the 20 characters before the digit, so every one of them gets the first's layer.
    {"futaillongbrushalpha", kTailGroup, 12},
};

} // namespace

bool __cdecl ClassifySubset(uint32_t speciesMask, const char *subset, uint8_t separateLeftEye, uint8_t *isFaceOrEye,
                            uint32_t *group, int32_t *layer)
{
    constexpr uint32_t kHuman = 1;

    *isFaceOrEye = 0;
    *group = kNoGroup;
    *layer = 0;
    if (subset == nullptr) return true;

    const cRZString name(subset);
    const std::string &text = name.mString;
    if (text == "face") {
        *isFaceOrEye = speciesMask == kHuman;
        *group = kFaceGroup;
        *layer = 1;
        return true;
    }
    if (speciesMask == kHuman) return true;

    if (text == "body" || text == "tail") {
        *group = kBodyGroup;
        *layer = 2;
        return true;
    }
    if (text == "eyel" || text == "leyes") {
        *isFaceOrEye = 1;
        *group = kBodyGroup + separateLeftEye * 2u;
        *layer = 2 + separateLeftEye;
        return true;
    }
    if (text == "eyer" || text == "reyes") {
        *isFaceOrEye = 1;
        *group = kBodyGroup;
        *layer = 2;
        return true;
    }
    for (const SubsetPrefix &known : kPetSubsets) {
        if (name.StartsWith(known.mPrefix, static_cast<uint32_t>(std::strlen(known.mPrefix)), false)) {
            *group = known.mGroup;
            *layer = known.mLayer;
            return true;
        }
    }
    return true;
}

PartMaterial *cTSCASBodyPartSystem::GetOrCreatePartMaterial(uint32_t kind, uint32_t key, uint32_t group, int32_t layer,
                                                            const char *text)
{
    PartMaterialMap &materials = (*mMaterials)[Iface()->PartTableKey(kind, key)];
    if (const auto found = materials.find(layer); found != materials.end()) return &found->second;

    PartMaterial &material = materials[layer];
    material.mRebuildable = group;
    material.mLayer = layer;
    material.mTableSize = static_cast<uint32_t>(mMaterials->size());
    if (text != nullptr) material.mShapeMaterial.mString.assign(text);
    return &material;
}

} // namespace nTSCASCore
