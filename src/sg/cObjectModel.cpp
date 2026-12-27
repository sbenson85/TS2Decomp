#include "sg/cObjectModel.h"

#include "game/original.h"
#include "game/vtable.h"
#include "gz/cVector4fEvent.h"
#include "compgeom/CompGeom.h"         // NearlyEqual
#include "rz/StringKeyParser.h"        // cRZStringHelpers::EndsWith
#include "rz/cRZString.h"
#include "rz/cRZStringSub.h"           // Left
#include "sg/SGUtilities.h"            // UndoAllSkins, AddSkinExtension, ResetShapesInTree
#include "sg/SgSystemService.h"        // GetCachedStateService, GetCachedSceneManager
#include "sg/cObjectShadowSetup.h"     // SubtreeHasShapes
#include "sg/cObjectPlacement.h"       // ModelName
#include "sg/cRenderGroupNameIterator.h" // RenderGroupRegistry
#include "sg/cSceneManager.h"            // cISceneManager
#include "sg/cITSSGSystem.h"              // cITSSGSystem
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cITSObjectSelector.h"
#include "ifaces/cTSObject.h"
#include "ts/cITSEffectsExtension.h"

#include <cstdint>
#include <cstring>
#include <memory>
#include "ifaces/cIShadow.h"

namespace nTSSG {

namespace {

using nGZSceneGraph::cICompositionTreeNode;
using nGZSceneGraph::cIExtension;
using nGZSceneGraph::cIRenderableNode;
using nGZSceneGraph::cITSEffectsExtension;

// The node flags the tree walks test (cICompositionTreeNode::TestFlag).
constexpr uint32_t kRenderableFlag = 4;   // the node draws: its layers and colour are set
constexpr uint32_t kSkipSubtreeFlag = 0xf; // a child whose subtree the walks leave alone

constexpr uint32_t kColourAttribute = 0x8c798726; // the behaviour attribute a node's tint is set through

// The object's option bits (cIObject::SetOption).
constexpr uint32_t kOptionTinted = 3;      // the object draws in a mode other than 5
constexpr uint32_t kOptionTranslucent = 4; // the object's colour has alpha

// The resource kind LoadModel asks the state service for, and the model name's suffix it drops.
constexpr uint32_t kModelResourceKind = 0xe519c92c;
constexpr char kResourceSuffix[] = "_cres";
constexpr uint32_t kResourceSuffixLength = 5;
constexpr char kNullModel[] = "nullModel"; // a model that casts no shadow
constexpr int32_t kSkinFilter = 0xf;       // AddSkinExtension's skip flags

constexpr int32_t kNoShadowKind = 0x13; // an owner kind drawn without the shape colour in modes 10-12

constexpr float kByteScale = 255.0f;                // 0xd9c79c
constexpr float kInverseByteScale = 0.003921569f;   // 0xdb0994: 1 / 255 rounded, the effects' alpha
constexpr float kSelectedColour[4] = {0.6f, 0.5f, 1.0f, 0.7f}; // 0xdb09c0: mode 2's
constexpr float kWhite[4] = {1.0f, 1.0f, 1.0f, 1.0f};          // 0xdb09d0: mode 12's for kind 0x13

// The draw modes SetDrawMode knows (the jump table 0x2665e4); higher ones only store.
enum DrawMode : int32_t {
    kModeNormal = 0,
    kModeWireframe = 1,
    kModeSelected = 2,
    kModeTintedAdditive = 3,
    kModeTinted = 4,
    kModeUntinted = 5,
    kModeStateColour1 = 6,
    kModeStateColour0 = 7,
    kModeStoreOnly = 8,
    kModeHover = 9,
    kModeStateColour4 = 10,
    kModeStateColourByKind = 11,
    kModeWhiteOrStateColour6 = 12,
};

cObjectMembers *FromFace(void *face) { return cObjectMembers::FromFace(face); }
// The cIObject face as the cIObject bodies reach it: null for a null object (`this` = 0x144), as a cast compiles.
cIObject *FaceOrNull(void *face)
{
    return face == reinterpret_cast<void *>(cObjectMembers::kObjectFace) ? nullptr : FromFace(face)->Face();
}

// An ARGB word (+0xe4) unpacked into four floats, alpha first.
void UnpackArgb(uint32_t argb, float out[4])
{
    out[0] = float(argb >> 24) / kByteScale;
    out[1] = float((argb >> 16) & 0xff) / kByteScale;
    out[2] = float((argb >> 8) & 0xff) / kByteScale;
    out[3] = float(argb & 0xff) / kByteScale;
}

cITSSGSystem *StateService() { return static_cast<cITSSGSystem *>(GetCachedStateService()); }

uint32_t GroupBit(nGZSceneGraph::cIRenderGroupRegistry *registry, const char *name)
{
    return 1u << (registry->BitOfName(name) & 31);
}

// A cRZString built in place by one of the substring helpers and destroyed by cRZString's destructor (0x141193).
struct BuiltString {
    union {
        cRZString s;
    };
    BuiltString() {}
    BuiltString(const BuiltString &) = delete;
    BuiltString &operator=(const BuiltString &) = delete;
    ~BuiltString() { s.Destruct(); }
};

} // namespace

cITSEffectsExtension *__cdecl FindEffectsExtension(nGZSceneGraph::cIObjectGraphNode *node)
{
    cITSEffectsExtension *extension = nullptr;
    node->FindExtension(cITSEffectsExtension::kIid, reinterpret_cast<void **>(&extension), nullptr);
    if (extension) static_cast<cIExtension *>(extension)->Release();
    return extension;
}

void __cdecl ReplaceLayerBitsInTree(cICompositionTreeNode *node, uint32_t add, uint32_t remove)
{
    if (node->TestFlag(kRenderableFlag)) {
        cIRenderableNode *const renderable = reinterpret_cast<cIRenderableNode *>(node);
        renderable->RemoveLayerBits(remove);
        renderable->AddLayerBits(add);
    }
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        if (!child->TestFlag(kSkipSubtreeFlag)) ReplaceLayerBitsInTree(child, add, remove);
    }
}

void __cdecl SetColourInTree(cICompositionTreeNode *node, uint32_t index, const float *colour)
{
    if (node->TestFlag(kRenderableFlag)) {
        nGZEvent::cVector4fEvent event(colour[0], colour[1], colour[2], colour[3]);
        node->SetAttribute(kColourAttribute, index, nGZEvent::AsAttributeValue(&event));
    }
    const nGZSceneGraph::cChildRange children = node->GetChildren();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSibling()) {
        if (!child->TestFlag(kSkipSubtreeFlag)) SetColourInTree(child, index, colour);
    }
}

uint8_t __fastcall cObjectModelBodies::LoadModel(void *face, void *, const char *name, uint8_t reload)
{
    cObjectMembers *const self = FromFace(face);
    const uint8_t wasUnloaded = !self->mHasName;
    cITSEffectsExtension *const effects = FindEffectsExtension(FaceOrNull(face));

    if (!reload) {
        if (self->mHasName) return 1;
    } else {
        // The old model taken apart.
        self->mHasName = false;
        self->mName.mString.clear();
        if (effects) effects->Unbind();
        if (self->mShadow) As<ifaces::cIShadow>(self->mShadow)->Suspend(); // receiver: cIShadow (slot 8, no arguments)
        nGZSceneGraph::UndoAllSkins(FaceOrNull(face));
        cIObject *const object = self->Face();
        while (object->HasChildren()) {
            object->RemoveChild(object->GetChildren().mCurrent);
        }
        self->mDrawMode = 0;
        self->mAttribute47 = 0;
    }

    bool missing = false;
    self->mWeatherLit = 0;
    if (!self->mHasName) {
        self->mHasName = true;
        uint32_t key = As<ifaces::cITSObjectSelector>(self->Face()->GetOwner()->GetObjectInfo())->GetModelGroup();
        cIGZUnknown *resource = nullptr;
        bool ask = true;
        if (!name) {
            ask = ModelName(&self->mName, self->Face()->GetOwner()) && !self->mName.mString.empty();
        } else {
            self->mName.mString.assign(name, std::strlen(name));
        }
        if (ask) {
            ifaces::cTSObject *const owner = self->Face()->GetOwner();
            void *rawResource = nullptr;
            StateService()->FindModel(self->mName.mString.c_str(), &key, nullptr, kModelResourceKind, &rawResource,
                                      owner->GetName());
            resource = static_cast<cIGZUnknown *>(rawResource);
            if (!resource) missing = true;
        }

        if (reinterpret_cast<cRZStringHelpers *>(&self->mName)
                ->EndsWith(kResourceSuffix, kResourceSuffixLength, 1)) {
            const uint32_t length = self->mName.AsInterface()->Strlen();
            BuiltString shorter;
            static_cast<cRZStringSub *>(&self->mName)->Left(&shorter.s, length - kResourceSuffixLength);
            self->mName.mString = shorter.s.mString;
        }

        if (resource) {
            cIObject *const node = FaceOrNull(face);
            auto *const resourceNode = reinterpret_cast<nGZSceneGraph::cIResourceNode *>(resource);
            static_cast<cISceneManager *>(GetCachedSceneManager())->AddChildNode(node, resourceNode);
            const uint32_t word = resourceNode->UnidentifiedSlot64();
            nGZSceneGraph::AddSkinExtension(node, self->mName.mString.c_str(), word, kSkinFilter);
            nGZSceneGraph::ResetShapesInTree(resourceNode);
            const bool casts = SubtreeHasShapes(FaceOrNull(face)) &&
                               _stricmp(self->mName.mString.c_str(), kNullModel) != 0;
            self->mCastsShadow = casts;
            // receiver: cTSObject (slot 39, 1 argument: whether the model casts a shadow; only its low byte is meant)
            if (self->mOwner) As<ifaces::cTSObject>(self->mOwner)->SetCastsShadow(uint8_t(casts));
            if (self->mShadow) As<ifaces::cIShadow>(self->mShadow)->Resume(); // receiver: cIShadow (slot 9, no arguments)
            if (effects) effects->Bind();
        }
        self->Primary()->SetupShadowAndLayers(wasUnloaded);
        if (resource) resource->Release();
        if (!self->mHasName) return 0;
    }
    return missing ? 0 : 1;
}

void __fastcall cObjectModelBodies::SetColor(void *face, void *, uint32_t argb)
{
    cObjectMembers *const self = FromFace(face);
    const float alpha = float(argb >> 24) / kByteScale;
    const float red = float((argb >> 16) & 0xff) / kByteScale;
    const float green = float((argb >> 8) & 0xff) / kByteScale;
    const float blue = float(argb & 0xff) / kByteScale;
    float old[4];
    UnpackArgb(self->mColor, old);
    if (nGZCompGeom::NearlyEqual(alpha, old[0]) && nGZCompGeom::NearlyEqual(red, old[1]) &&
        nGZCompGeom::NearlyEqual(green, old[2]) && nGZCompGeom::NearlyEqual(blue, old[3]))
        return;

    self->Face()->SetOption(kOptionTranslucent, (argb >> 24) != 0);
    if (self->mDrawMode == kModeTinted || self->mDrawMode == kModeTintedAdditive) {
        const float colour[4] = {alpha, red, green, blue};
        SetColourInTree(FaceOrNull(face), 0, colour);
        if (self->mFullyShown) {
            if (cITSEffectsExtension *const effects = FindEffectsExtension(FaceOrNull(face))) {
                float effectsAlpha = float(argb >> 24) * kInverseByteScale;
                effects->SendEvent(3, &effectsAlpha, 1);
            }
        }
    }
    self->mColor = argb;
}

void __fastcall cObjectModelBodies::SetDrawMode(void *face, void *, int32_t mode)
{
    cObjectMembers *const self = FromFace(face);
    if (mode == self->mDrawMode) return;

    nGZSceneGraph::cIRenderGroupRegistry *const registry = nGZSceneGraph::RenderGroupRegistry();
    const uint32_t wireframe = GroupBit(registry, "WireframeStyle");
    const uint32_t additive = GroupBit(registry, "Additive");
    const uint32_t shapeColour = GroupBit(registry, "ShapeColor");
    const uint32_t whiteAmbient = GroupBit(registry, "WhiteAmbient");
    const uint32_t hover = GroupBit(registry, "Hover");
    const uint32_t maskFade = GroupBit(registry, "MaskFade");
    const uint32_t weatherLight = GroupBit(registry, "WeatherLight");

    // Every mode starts from no plain group; the weather-lit object keeps its weather light.
    const uint32_t plain = wireframe | additive | shapeColour | whiteAmbient | hover | maskFade;
    const uint32_t remove = self->mWeatherLit ? plain : plain | weatherLight;
    uint32_t add = self->mWeatherLit ? weatherLight : 0;

    self->Face()->SetOption(kOptionTinted, true);
    cIObject *const node = FaceOrNull(face);
    float colour[4];
    switch (mode) {
    case kModeNormal:
        break;
    case kModeWireframe:
        add |= wireframe;
        break;
    case kModeSelected:
        SetColourInTree(node, 0, kSelectedColour);
        add |= shapeColour | additive;
        break;
    case kModeTintedAdditive:
        UnpackArgb(self->mColor, colour);
        SetColourInTree(node, 0, colour);
        add |= shapeColour | additive;
        break;
    case kModeTinted:
        UnpackArgb(self->mColor, colour);
        SetColourInTree(node, 0, colour);
        add |= shapeColour;
        break;
    case kModeUntinted:
        self->Face()->SetOption(kOptionTinted, false);
        self->mDrawMode = mode;
        return;
    case kModeStateColour1:
        SetColourInTree(node, 0, StateService()->GetColor(1).v);
        add |= whiteAmbient | shapeColour | additive;
        break;
    case kModeStateColour0:
        SetColourInTree(node, 0, StateService()->GetColor(0).v);
        add |= whiteAmbient | shapeColour | additive;
        break;
    case kModeStoreOnly:
        self->mDrawMode = mode;
        return;
    case kModeHover:
        add |= hover;
        break;
    case kModeStateColour4:
        SetColourInTree(node, 0, StateService()->GetColor(4).v);
        add |= self->mOwner->ObjectKind() == kNoShadowKind ? whiteAmbient | shapeColour | additive
                                                           : whiteAmbient | shapeColour;
        break;
    case kModeStateColourByKind: {
        const uint32_t index = self->mOwner->ObjectKind() == kNoShadowKind ? 7 : 5;
        SetColourInTree(node, 0, StateService()->GetColor(index).v);
        add |= whiteAmbient | shapeColour;
        break;
    }
    case kModeWhiteOrStateColour6:
        if (self->mOwner->ObjectKind() == kNoShadowKind) {
            SetColourInTree(node, 0, kWhite);
            add |= whiteAmbient | shapeColour;
        } else {
            SetColourInTree(node, 0, StateService()->GetColor(6).v);
            add |= shapeColour;
        }
        break;
    default:
        self->mDrawMode = mode;
        return;
    }
    ReplaceLayerBitsInTree(node, add, remove);
    self->mDrawMode = mode;
}

} // namespace nTSSG
