// nTSCASCore::cTSCASBodyPartSystem (lane JY): the text-driven slots: the record texts (slot 66) and the outfit
// properties applied from a property set (slot 28).
#include "cas/cTSCASBodyPartSystem.h"

#include "misc/HexParse.h"
#include "misc/UtilitiesE.h"
#include "rz/cRZIniFile.h"
#include "sg/cMaterialDefinition.h"
#include "sg/cMaterialManager.h"

#include <cstdlib>

namespace nTSCASCore {

namespace {

// Internal delimiter, property names, and format tokens (.rdata verified against the original binary).
constexpr const char *kListDelimiter = ",";         // 0xdaa6c0
constexpr const char *kHairTone = "cafHairTone";    // 0xeb9f50
constexpr const char *kSkinTone = "cafSkinTone";    // 0xeb9f5c
constexpr const char *kOverlayCount = "cafNumOverlays"; // 0xdbc964
constexpr const char *kOverlayFormat = "%s%d";      // 0xda6db8
constexpr const char *kOverlayPrefix = "cafOverlay"; // 0xdbc974

// SplitOff's out: raw memory until the callee constructs it.
struct SplitText {
    union {
        cRZString mText;
    };
    SplitText() {}
    SplitText(const SplitText &) = delete;
    ~SplitText() { mText.Destruct(); }
};

} // namespace

// ---- Slot 66: the record texts ----------------------------------------------------------------------------------------

void BodyPartSystemIface::CollectRecordTexts(ServiceStringVector *out)
{
    out->clear();
    for (size_t i = 0; i < mRecords->size(); ++i) {
        const SurfaceRecord &record = (*mRecords)[i];
        cRZString text;
        std::string &s = text.mString;
        for (int k = 0; k < 4; ++k) {
            if (k != 0) s.append(kListDelimiter, 1);
            s.append(record.mText[k].c_str(), record.mText[k].size());
        }
        out->push_back(ServiceString(text.ToChar()));
    }
}

// ---- Slot 28: outfit properties ---------------------------------------------------------------------------------------

void BodyPartSystemIface::ApplyOutfitProperties(const char *baseMaterial, uint8_t reset)
{
    auto *const self = reinterpret_cast<cITSCASBodyPartSystem *>(this);
    if (reset != 0) self->ClearStacks();
    nGZSceneGraph::cIMaterialManager *const manager = GetCachedQueriedObject();
    const uint32_t index = manager->FindOrLoad(baseMaterial);
    const nGZSceneGraph::MaterialInfo info = manager->GetInfo(static_cast<int32_t>(index));
    auto *const props = static_cast<nGZSceneGraph::cIMaterialDefinition *>(info.material);
    uint8_t guid[16];
    if (const char *hair = props->FindPropertyNoCase(kHairTone)) {
        hexparse::ParseGuidText(guid, hair);
        self->StoreBlockC8(guid);
    }
    if (const char *skin = props->FindPropertyNoCase(kSkinTone)) {
        hexparse::ParseGuidText(guid, skin);
        self->StoreBlockB8(guid);
    }
    const char *const countText = props->FindPropertyNoCase(kOverlayCount);
    if (countText == nullptr) return;
    const int32_t count = std::atoi(countText);
    for (int32_t i = 0; i < count; ++i) {
        cRZString name;
        name.Sprintf(kOverlayFormat, kOverlayPrefix, i);
        const char *const value = props->FindPropertyNoCase(name.mString.c_str());
        if (value == nullptr) continue;
        cRZString list(value);
        SplitText first;
        reinterpret_cast<cRZIniStringHelpers *>(&list)->SplitOff(&first.mText, kListDelimiter);
        self->ApplyGuidText(first.mText.ToChar(), 1, 0);
    }
}

} // namespace nTSCASCore
