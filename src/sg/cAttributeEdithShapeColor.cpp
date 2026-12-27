#include "sg/cAttributeEdithShapeColor.h"

#include "gz/RenderStates.h"
#include "gz/cDeviceStateDX.h"
#include "ifaces/cTSObject.h"
#include "rz/ServiceGetters.h"
#include "sg/ShaderFrame.h"
#include "sg/cIGeometryRender.h"
#include "sg/cRugManager.h"
#include "sg/cTSSGSystem.h"

namespace nTSSG {

namespace {

// The object attributes that make its colour (the same as cObjectBones reads).
constexpr uint32_t kAttrAlphaA = 0x39, kAttrAlphaB = 0x48;
constexpr uint32_t kAttrColourR = 0x49, kAttrColourG = 0x4a, kAttrColourB = 0x4b;
constexpr uint8_t kColorScalarId = 0x1a;

} // namespace

void __stdcall cAttributeEdithShapeColor::ObjectColour(uint32_t *out, ifaces::cTSObject *object)
{
    const uint16_t alphaA = object->GetAttribute(kAttrAlphaA);
    const uint16_t alphaB = object->GetAttribute(kAttrAlphaB);
    const uint8_t blue = static_cast<uint8_t>(object->GetAttribute(kAttrColourB));
    const uint8_t green = static_cast<uint8_t>(object->GetAttribute(kAttrColourG));
    const uint8_t red = static_cast<uint8_t>(object->GetAttribute(kAttrColourR));
    const uint8_t alpha = static_cast<uint8_t>(static_cast<int16_t>(alphaA) < static_cast<int16_t>(alphaB) ? alphaA : alphaB);
    *out = uint32_t(alpha) << 24 | uint32_t(red) << 16 | uint32_t(green) << 8 | blue;
}

void cAttributeEdithShapeColor::Apply(nGZSceneGraph::cGeometryRenderContext *ctx, nGZSceneGraph::ShaderFrame *item)
{
    if (!item->mMaterialName) return;
    auto *system = CachedService<cITSSGSystem, ts2_rva_10cc458, 0x9a353ce8, 0xfa353cdb>();
    auto *rugs = static_cast<cIRugManager *>(system->GetRugManager());
    ifaces::cTSObject *const object = rugs->FindObjectByName(item->mMaterialName);
    if (!object) return;
    auto command = nGZGraphic4::cStateHeader::Make<nGZGraphic4::cColorScalarState>(kColorScalarId);
    ObjectColour(&command.mColor, object);
    ctx->mState->ApplyStateCommand(&command);
}

} // namespace nTSSG
