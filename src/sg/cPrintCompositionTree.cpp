// The composition tree printer (lane 261226k): see cPrintCompositionTree.h.
#include "sg/cPrintCompositionTree.h"

#include "compgeom/CompGeom.h" // NearlyEqual
#include "compgeom/Matrix4.h"  // QuaternionToEulerAngles
#include "gz/cFloatEvents.h"
#include "gz/cVector4fEvent.h"
#include "gz/cVertexFormat.h"
#include "rz/RZFileStreams.h"
#include "rz/cRZString.h"
#include "sg/SGLightInterfaces.h"
#include "sg/SGUtilities.h" // NodeKindName
#include "sg/cGeometryNode.h"
#include "sg/cGeometryNodeIterators.h"
#include "sg/cIGeometryRender.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cLightRefNode.h"
#include "sg/cNullArrayAttributeEntryIterator.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSubsetBindingIterator.h"
#include "sg/cValidateRenderShaderContext.h" // LightTypeName
#include "sg/cViewerRefNodeImpl.h"

#include <cfloat>

namespace nGZSceneGraph {

namespace {
constexpr float kDegreesPerRadian = 57.295776f; // 0xdd821c

// Node flags the printer asks for by name (the others are listed by NodeFlagName).
constexpr uint32_t kBoundedNodeFlag = 1, kIncludeInPartitionFlag = 11;
constexpr uint32_t kNodeFlagCount = 32, kNamedNodeFlags = 15;
constexpr uint32_t kNoBoneId = 0x7fffffff;

// The array attributes printed for the nodes that have them.
struct NamedAttribute {
    uint32_t mId;
    const char *mName;
};
constexpr NamedAttribute kShapeAttributes[] = {
    {0x69c7eb40, "kMorphWeight"},    {0x09f5fdb0, "kMaterialFloat1"}, {0x09f5fdb6, "kMaterialFloat2"},
    {0x09f5fdbc, "kMaterialFloat3"}, {0x09f5fdc0, "kMaterialFloat4"},
};
constexpr NamedAttribute kLightAttributes[] = {
    {0xe9d24d51, "kLightDiffuseScale"}, {0x69de427a, "kLightRelSpecularScale"}, {0x29de3049, "kLightColor"},
    {0x49e37821, "kLightFalloffRate"},  {0x0a5622e9, "kLightRange"},            {0x29de5328, "kLightConeAngle"},
    {0x49de5331, "kLightConePenumbra"},
};
constexpr NamedAttribute kViewerAttributes[] = {{0x4d40c00f, "kViewerFOV"}, {0x4d40c014, "kViewerNearFarClip"}};

// Numbers in the text, each through the stream's slot for its type (the texts' operators are gz/cIGZOStream.h's).
cIGZOStream &operator<<(cIGZOStream &stream, uint32_t value)
{
    stream.SetUint32(value);
    return stream;
}
cIGZOStream &operator<<(cIGZOStream &stream, int32_t value)
{
    stream.SetSint32(value);
    return stream;
}
cIGZOStream &operator<<(cIGZOStream &stream, float value)
{
    stream.SetFloat32(value);
    return stream;
}
cIGZOStream &operator<<(cIGZOStream &stream, bool value)
{
    stream.SetUint8(value);
    return stream;
}

// A range of counted iterators, as the scene graph's queries fill one in (each has a struct of its own, all the same
// three pointers); released end, begin, cursor.
template <class Iterator> struct HeldRange {
    HeldRange() = default;
    HeldRange(const HeldRange &) = delete;
    HeldRange &operator=(const HeldRange &) = delete;
    ~HeldRange()
    {
        if (mEnd) mEnd->Release();
        if (mBegin) mBegin->Release();
        if (mCurrent) mCurrent->Release();
    }
    template <class Range> Range *As()
    {
        static_assert(sizeof(Range) == sizeof(HeldRange));
        return reinterpret_cast<Range *>(this);
    }
    bool AtEnd() const { return mCurrent->IsEqual(mEnd); }

    Iterator *mCurrent = nullptr;
    Iterator *mBegin = nullptr;
    Iterator *mEnd = nullptr;
};

// 0xa74a00: the node's reference count.
uint32_t ReferenceCountOf(cIObjectGraphNode *node)
{
    node->AddRef();
    return node->Release();
}

// 0xa74900: the name of a flag of the node's flag word.
const char *NodeFlagName(uint32_t flag)
{
    static const char *const kNames[kNamedNodeFlags] = {
        "kTransformNodeMaskBit",
        "kBoundedNodeMaskBit",
        "kLightRefNodeMaskBit",
        "kResourceNodeMaskBit",
        "kShapeRefNodeMaskBit",
        "kRenderableNodeMaskBit",
        "kPartitionNodeMaskBit",
        "kSceneNodeMaskBit",
        "kViewerRefNodeBaseMaskBit",
        "kExplicitBoundNodeMaskBit",
        "kAddToDisplayListMaskBit",
        "kIncludeInPartitionMaskBit",
        "kCachedSpatialDataUpdateReqMaskBit",
        "kPartitioningUpdateReqMaskBit",
        "kInvisibleButPickableMaskBit",
    };
    return kNames[flag];
}

const GeometryInfo *InfoOf(cIGeometryNode *geometry)
{
    return reinterpret_cast<const GeometryInfo *>(geometry->GetRenderConst()->GetFlags());
}

bool IsEmpty(const cBoundBox &box)
{
    return box.mMin[0] > box.mMax[0] || box.mMin[1] > box.mMax[1] || box.mMin[2] > box.mMax[2];
}

bool IsInfinite(const cBoundBox &box)
{
    for (float low : box.mMin)
        if (!nGZCompGeom::NearlyEqual(low, -FLT_MAX)) return false;
    for (float high : box.mMax)
        if (!nGZCompGeom::NearlyEqual(high, FLT_MAX)) return false;
    return true;
}
} // namespace

cPrintCompositionTree::cPrintCompositionTree() = default;
cPrintCompositionTree::~cPrintCompositionTree() = default;

cIGZUnknown *__cdecl cPrintCompositionTree::Create() { return new cPrintCompositionTree; }

bool cPrintCompositionTree::QueryInterface(uint32_t iid, void **out)
{
    if (!out) return false;
    if (iid != kIid) return cCompositionTreeReadOnlyTraversalT::QueryInterface(iid, out);
    *out = static_cast<cIPrintCompositionTree *>(this);
    AddRef();
    return true;
}

uint32_t cPrintCompositionTree::Traverse(cICompositionTreeNode *root)
{
    static constexpr char kRule[] = "================================================================================\n";
    if (!mStream.Get()) mStream = new cRZTextODSStream;
    Out() << kRule;
    Out() << (mFilter.Get()
                     ? "=                               Composition tree (filtered)                    =\n"
                     : "=                               Composition tree                               =\n");
    Out() << kRule;

    mTotalNodes = 0;
    for (uint32_t &count : mNodesByKind) count = 0;
    PrintTree(root, 0);

    Out() << "\n\n[Total num nodes: " << mTotalNodes << "]\n";
    Out() << "[Node counts by type]";
    for (uint32_t kind = 0; kind < kNodeKinds; ++kind) {
        NewLine(1);
        Out() << NodeKindName(kind) << " count: " << mNodesByKind[kind];
    }
    Out() << "\n";
    return 0;
}

void cPrintCompositionTree::PrintTree(cICompositionTreeNode *node, int32_t depth)
{
    mDepth = depth;
    if (!mFilter.Get() || mFilter->Accept(node)) node->AcceptReadOnly(this);
    const cChildRange children = node->GetChildrenConst();
    for (cICompositionTreeNode *child = children.mCurrent; child != children.mEnd; child = child->GetNextSiblingConst())
        PrintTree(child, depth + 1);
}

void cPrintCompositionTree::NewLine(int32_t extraDepth, bool lineBreak)
{
    if (lineBreak) Out() << "\n";
    for (int32_t i = 0; i < mDepth + extraDepth; ++i) Out() << "  ";
}

void cPrintCompositionTree::CountNode(cICompositionTreeNode *node)
{
    ++mTotalNodes;
    for (uint32_t kind = 0; kind < kNodeKinds; ++kind)
        if (node->TestFlag(kind)) ++mNodesByKind[kind];
}

// ---- the visits ----

uint32_t cPrintCompositionTree::Visit(cICompositionTreeNode *node)
{
    NewLine(0);
    Out() << "Composition";
    CountNode(node);
    PrintNode(node);
    return 0;
}

uint32_t cPrintCompositionTree::VisitTransform(cICompositionTreeNode *node)
{
    NewLine(0);
    Out() << "Transform";
    CountNode(node);
    PrintNode(node);
    return 0;
}

uint32_t cPrintCompositionTree::VisitShapeRef(cICompositionTreeNode *node)
{
    auto *const shapeRef = static_cast<cIShapeRefNode *>(node);
    CountNode(shapeRef);
    NewLine(0);
    Out() << "ShapeRef";
    PrintShapeFlags(shapeRef);
    PrintNode(shapeRef);
    PrintPartitioning(shapeRef);
    for (const NamedAttribute &attribute : kShapeAttributes) PrintAttributes(shapeRef, attribute.mId, attribute.mName);
    PrintRenderGroups(shapeRef, shapeRef->GetDetailLimit());
    PrintShapes(shapeRef);
    return 0;
}

uint32_t cPrintCompositionTree::VisitLightRef(cICompositionTreeNode *node)
{
    auto *const lightRef = static_cast<cILightRefNode *>(node);
    CountNode(lightRef);
    NewLine(0);
    Out() << "LightRef";
    PrintNode(lightRef);
    PrintPartitioning(lightRef);
    for (const NamedAttribute &attribute : kLightAttributes) PrintAttributes(lightRef, attribute.mId, attribute.mName);
    PrintRenderGroups(lightRef, lightRef->GetDetailLimit(), lightRef->GetLightFlag());
    PrintLight(lightRef);
    return 0;
}

uint32_t cPrintCompositionTree::VisitViewerRefBase(cICompositionTreeNode *node)
{
    auto *const viewer = static_cast<cIViewerRefNodeBase *>(node);
    NewLine(0);
    Out() << "ViewerRefBase";
    CountNode(viewer);
    PrintNode(viewer);
    PrintPartitioning(viewer);
    PrintRenderGroups(viewer, viewer->GetDetailLimit(), viewer->GetLayerTagMatch());
    PrintClearInfo(viewer);
    return 0;
}

uint32_t cPrintCompositionTree::VisitViewerRef(cICompositionTreeNode *node)
{
    auto *const viewer = static_cast<cIViewerRefNode *>(node);
    NewLine(0);
    Out() << "ViewerRef [View count: " << viewer->GetEntryCount() << "]";
    CountNode(viewer);
    PrintNode(viewer);
    PrintPartitioning(viewer);
    for (const NamedAttribute &attribute : kViewerAttributes) PrintAttributes(viewer, attribute.mId, attribute.mName);
    PrintRenderGroups(viewer, viewer->GetDetailLimit(), viewer->GetLayerTagMatch());
    PrintClearInfo(viewer);
    if (!Shows(kViews)) return 0;

    for (uint32_t i = 0; i < viewer->GetEntryCount(); ++i) {
        NewLine(1);
        Out() << "->View #" << i;
        const cViewerRefEntry &view = *viewer->GetEntry(i);
        NewLine(2);
        Out() << " Viewport X:" << view.mViewport[0] << ", Y:" << view.mViewport[1] << ", W:" << view.mViewport[2]
                 << ", H:" << view.mViewport[3] << ", Zmin:" << view.mDepthMin << ", Zmax:" << view.mDepthMax;
        NewLine(2);
        Out() << " Near clip:" << view.mNear << ", far clip:" << view.mFar;
        NewLine(2);
        Out() << " FOV:" << view.mFov * kDegreesPerRadian;
        NewLine(2);
        Out() << " COP:(" << view.mOffset[0] << "," << view.mOffset[1] << ")";
        NewLine(2);
        const float *const position = view.mPlacement.Translation();
        float angles[3];
        nGZCompGeom::QuaternionToEulerAngles(angles, view.mPlacement.Rotation());
        Out() << " RelTf trans:(" << position[0] << "," << position[1] << "," << position[2] << ") rot:"
                 << angles[0] * kDegreesPerRadian << "," << angles[1] * kDegreesPerRadian << ","
                 << angles[2] * kDegreesPerRadian << ")";
    }
    return 0;
}

uint32_t cPrintCompositionTree::VisitResource(cICompositionTreeNode *node)
{
    NewLine(0);
    Out() << "Resource";
    CountNode(node);
    PrintNode(node);
    return 0;
}

uint32_t cPrintCompositionTree::VisitPartition(cICompositionTreeNode *node)
{
    NewLine(0);
    Out() << "Partition";
    CountNode(node);
    PrintNode(node);
    PrintPartitioning(static_cast<cIBoundedNode *>(node));
    return 0;
}

uint32_t cPrintCompositionTree::VisitScene(cICompositionTreeNode *node)
{
    NewLine(0);
    Out() << "Scene";
    CountNode(node);
    PrintNode(node);
    return 0;
}

uint32_t cPrintCompositionTree::VisitExplicitBound(cICompositionTreeNode *node)
{
    NewLine(0);
    Out() << "ExplicitBound";
    CountNode(node);
    PrintNode(node);
    PrintPartitioning(static_cast<cIBoundedNode *>(node));
    return 0;
}

// ---- what every node has ----

void cPrintCompositionTree::PrintNode(cICompositionTreeNode *node)
{
    PrintAddress(node);
    PrintReferenceCount(node);
    PrintTag(node);
    PrintExtensions(node);
    PrintBoneId(node);
    PrintBoundingBox(node);
    PrintTransforms(node);
    PrintNodeFlags(node);
}

void cPrintCompositionTree::PrintAddress(cIObjectGraphNode *node)
{
    if (!Shows(kAddresses)) return;
    cRZString text;
    Out() << *text.Sprintf(" [Addr 0x%08x]", node);
}

void cPrintCompositionTree::PrintReferenceCount(cIObjectGraphNode *node)
{
    if (!Shows(kReferenceCounts)) return;
    cRZString text;
    Out() << *text.Sprintf(" [Ref %d]", ReferenceCountOf(node));
}

void cPrintCompositionTree::PrintTag(cIObjectGraphNode *node)
{
    if (!Shows(kTags)) return;
    const char *const tag = node->GetTag();
    Out() << " [Tag " << (tag ? tag : "NULL") << "]";
}

void cPrintCompositionTree::PrintExtensions(cIObjectGraphNode *node)
{
    if (!Shows(kExtensions | kExtensionDescriptions)) return;
    cIExtension *extension = node->GetFirstExtensionConst();
    if (!extension) return;
    Out() << " [Exts";
    for (; extension; extension = extension->GetNextConst()) {
        Out() << " " << extension->GetTypeName();
        if (Shows(kExtensionDescriptions)) {
            cRZString description;
            extension->GetDescription(&description);
            Out() << description;
        }
    }
    Out() << "]";
}

void cPrintCompositionTree::PrintBoneId(cICompositionTreeNode *node)
{
    if (!Shows(kBoneIds) || node->GetLimit55() == kNoBoneId) return;
    Out() << " [boneID " << node->GetLimit55() << "]";
}

void cPrintCompositionTree::PrintBoundingBox(cICompositionTreeNode *node)
{
    if (!Shows(kBoundingBoxes)) return;
    Out() << " [Bounding box: ";
    if (!node->TestFlag(kBoundedNodeFlag)) {
        Out() << "None";
    } else if (auto *const bounded = static_cast<cIBoundedNode *>(node); bounded->IsEverywhere()) {
        Out() << "Infinite";
    } else {
        const cBoundBox box = bounded->GetBoundBox();
        if (IsEmpty(box))
            Out() << "Empty";
        else if (IsInfinite(box))
            Out() << "Infinite";
        else
            Out() << "Min (" << box.mMin[0] << ", " << box.mMin[1] << ", " << box.mMin[2] << ") "
                     << "Max (" << box.mMax[0] << ", " << box.mMax[1] << ", " << box.mMax[2] << ")";
    }
    Out() << "]";
}

void cPrintCompositionTree::PrintTransforms(cICompositionTreeNode *node)
{
    if (!Shows(kTransforms)) return;
    PrintTransform(" [Global Translation ", node->GetWorldTransform());
    PrintTransform(" [Translation ", node->GetLocalTransform());
}

void cPrintCompositionTree::PrintTransform(const char *title, const cRigidTransform &transform)
{
    const float *const position = transform.Translation();
    float angles[3];
    nGZCompGeom::QuaternionToEulerAngles(angles, transform.Rotation());
    Out() << title << position[0] << ", " << position[1] << ", " << position[2];
    Out() << " Rot XYZ " << angles[0] * kDegreesPerRadian << " " << angles[1] * kDegreesPerRadian << " "
             << angles[2] * kDegreesPerRadian << "]";
}

void cPrintCompositionTree::PrintNodeFlags(cICompositionTreeNode *node)
{
    if (!Shows(kNodeFlags)) return;
    NewLine(1);
    cRZString text;
    Out() << *text.Sprintf("[Mask bits: 0x%08x]", node->GetFlags());
    for (uint32_t flag = 0; flag < kNodeFlagCount; ++flag) {
        if (!node->TestFlag(flag)) continue;
        NewLine(3);
        if (flag < kNamedNodeFlags)
            Out() << NodeFlagName(flag);
        else
            Out() << "App bit " << flag;
    }
}

// ---- bounded and renderable nodes ----

void cPrintCompositionTree::PrintPartitioning(cIBoundedNode *node)
{
    if (!Shows(kPartitioning)) return;
    NewLine(1);
    cRZString text;
    Out() << *text.Sprintf("[Partition Addr %08x", node->GetHolderConst()) << ", Handle " << node->GetHolderData()
             << "]";
    Out() << " [Partitioning " << node->TestFlag(kIncludeInPartitionFlag) << ", Infinite " << node->IsEverywhere()
             << "]";
}

void cPrintCompositionTree::PrintRenderGroups(cIRenderableNode *node, uint32_t lastModifiedFrame,
                                              std::optional<uint8_t> tagMatch)
{
    if (!Shows(kRenderGroups)) return;
    uint32_t layerState[2]; // the groups' mask, the id
    node->GetLayerState(layerState);
    NewLine(1);
    Out() << "[RenderGroupID #" << layerState[1];
    if (tagMatch) PrintTagMatch(*tagMatch);
    Out() << "]";

    if (node->CountLayers() != 0) {
        HeldRange<cIRenderGroupNameIterator> names;
        node->MakeLayerNames(names.As<cRenderGroupNameRange>());
        for (; !names.AtEnd(); names.mCurrent->Next()) {
            NewLine(1);
            Out() << " " << names.mCurrent->Get();
        }
    }
    NewLine(1);
    Out() << "[LastModifiedFrame #" << lastModifiedFrame << "]";
}

void cPrintCompositionTree::PrintTagMatch(uint8_t tagMatch)
{
    if (tagMatch == 0)
        Out() << " ==";
    else if (tagMatch == 1)
        Out() << " !=";
    else if (tagMatch == 2)
        Out() << " NA";
}

void cPrintCompositionTree::PrintAttributes(cICompositionTreeNode *node, uint32_t attribute, const char *title)
{
    if (!Shows(kAttributes)) return;
    HeldRange<cIArrayAttributeEntryIterator> entries;
    node->MakeIterator51(entries.As<cArrayAttributeEntryRange>(), attribute);
    if (entries.AtEnd()) return;
    NewLine(1);
    Out() << "[" << title << " attributes]";
    for (uint32_t index = 0; !entries.AtEnd(); entries.mCurrent->Next(), ++index) {
        const cArrayAttributeEntryName entry = entries.mCurrent->Get();
        NewLine(1);
        Out() << " " << "#" << index << " " << entry.mGroup << "::" << entry.mName << " ";
        PrintAttributeValue(node, attribute, index);
    }
}

void cPrintCompositionTree::PrintAttributeValue(cICompositionTreeNode *node, uint32_t attribute, uint32_t index)
{
    switch (node->GetEventAttribute(attribute).mTypeId) {
    case nGZEvent::cFloatEvent::kType: {
        nGZEvent::cFloatEvent value;
        node->GetAttribute(nGZEvent::AsAttributeValue(&value), attribute, index);
        Out() << value.mValue;
        break;
    }
    case nGZEvent::cVector2fEvent::kType: {
        nGZEvent::cVector2fEvent value(0.0f, 0.0f);
        node->GetAttribute(nGZEvent::AsAttributeValue(&value), attribute, index);
        Out() << value.mValue[0] << " " << value.mValue[1];
        break;
    }
    case nGZEvent::cVector3fEvent::kType: {
        nGZEvent::cVector3fEvent value(0.0f, 0.0f, 0.0f);
        node->GetAttribute(nGZEvent::AsAttributeValue(&value), attribute, index);
        Out() << value.mValue[0] << " " << value.mValue[1] << " " << value.mValue[2];
        break;
    }
    case nGZEvent::cVector4fEvent::kType: {
        nGZEvent::cVector4fEvent value(0.0f, 0.0f, 0.0f, 0.0f);
        node->GetAttribute(nGZEvent::AsAttributeValue(&value), attribute, index);
        Out() << value.mValue[0] << " " << value.mValue[1] << " " << value.mValue[2] << " " << value.mValue[3];
        break;
    }
    default:
        Out() << "????";
    }
}

// ---- lights and viewers ----

void cPrintCompositionTree::PrintLight(cILightRefNode *node)
{
    if (!Shows(kLights) || !node) return;
    cILight *const light = node->GetLightConst();
    if (!light) return;
    NewLine(1);
    Out() << "->Light ";
    PrintAddress(light);
    PrintReferenceCount(light);
    PrintTag(light);
    NewLine(2);
    Out() << "[" << LightTypeName(light->GetLightType()) << "]";

    cIStandardLight *const standard = light->GetStandardLightConst();
    if (!standard) return;
    float color[3];
    standard->GetColor(color);
    const float intensity = standard->GetIntensity();
    for (float &channel : color) channel *= intensity;
    NewLine(2);
    Out() << " Diffuse color  " << color[0] << " " << color[1] << " " << color[2];
    const float specular = standard->GetFactor(); // relative to the diffuse colour
    for (float &channel : color) channel *= specular;
    NewLine(2);
    Out() << " Specular color " << color[0] << " " << color[1] << " " << color[2];

    const uint32_t type = standard->GetLightType();
    if (type != cILight::kPoint && type != cILight::kSpot) return;
    if (type == cILight::kSpot) {
        NewLine(2);
        Out() << " ConeAngle " << standard->GetConeAngle();
        NewLine(2);
        Out() << " Penumbra " << standard->GetConeFalloffAngle();
    }
    NewLine(2);
    Out() << " FalloffRate " << standard->GetFalloff();
    NewLine(2);
    Out() << " Range " << standard->GetRange();
}

void cPrintCompositionTree::PrintClearInfo(cIViewerRefNodeBase *node)
{
    if (!Shows(kViews)) return;
    cViewerClearInfo info{0, {1.0f, 0.0f, 0.0f, 0.0f}, 0.0f, 0};
    node->GetClearInfo(&info);
    NewLine(1);
    cRZString color;
    color.Sprintf(" ARGB:(%.1f,%.1f,%.1f,%.1f)", info.mColor[0], info.mColor[1], info.mColor[2], info.mColor[3]);
    Out() << " Clear flags:" << info.mFlags << color << " Z:" << info.mDepth << " Stencil:" << info.mStencil;
}

// ---- shapes ----

void cPrintCompositionTree::PrintShapeFlags(cIShapeRefNode *node)
{
    if (!Shows(kShapeFlags)) return;
    cRZString text;
    Out() << *text.Sprintf(" [GeomDisplayListFlags %d]", node->GetShapeFlags());
}

void cPrintCompositionTree::PrintShapes(cIShapeRefNode *node)
{
    constexpr uint32_t kGeometryDetails = kGeometryStorage | kMaterialBindings | kGeometryParts;
    if (!node || !Shows(kShapes | kGeometryDetails)) return;
    const cShapeRange shapes = node->GetShapesConst();
    uint32_t shapeIndex = 0;
    for (cIShape **it = shapes.mFirst; it != shapes.mEnd; ++it, ++shapeIndex) {
        cIShape *const shape = *it;
        NewLine(1);
        Out() << "->Shape #" << shapeIndex;
        PrintAddress(shape);
        PrintReferenceCount(shape);
        PrintTag(shape);
        PrintExtensions(shape);
        if (Shows(kShapes)) {
            cShapeLodInfo info;
            shape->GetRenderInfo(&info);
            cRZString text;
            Out() << *text.Sprintf(" [bones %d]", info.mTransformCount);
            Out() << *text.Sprintf(" [morphs %d]", info.mMorphCount);
            if (info.mPartBounds)
                Out() << (info.mTransformCount != 0 ? " [boneIntersectionBounds]" : " [intersectionBounds]");
        }
        if (!Shows(kGeometryDetails)) continue;
        ShapeLodVector lods;
        shape->GetPartLods(&lods);
        for (size_t i = 0; i < lods.size(); ++i) {
            auto *const geometry = static_cast<cIGeometryNode *>(shape->PartObjectAtLod(lods[i]));
            if (geometry) PrintGeometry(shape, geometry, lods[i], static_cast<int32_t>(i));
        }
    }
}

void cPrintCompositionTree::PrintGeometry(cIShape *shape, cIGeometryNode *geometry, int32_t lod, int32_t lodIndex)
{
    NewLine(2);
    cRZString text;
    Out() << *text.Sprintf("->Geometry #%d", lodIndex);
    PrintAddress(geometry);
    PrintReferenceCount(geometry);
    PrintTag(geometry);
    PrintExtensions(geometry);
    if (const uint32_t bones = InfoOf(geometry)->mBones) Out() << *text.Sprintf(" [bones %d]", bones);
    Out() << *text.Sprintf(" [LOD %d]", lod);

    const int32_t storage = PrintSubsets(shape, geometry);
    if (Shows(kMaterialBindings)) PrintMaterialBindings(shape, geometry);
    if (Shows(kGeometryStorage)) {
        NewLine(3);
        Out() << "Total geom storage: ";
        PrintSize(storage, "B", "K");
    }
}

int32_t cPrintCompositionTree::PrintSubsets(cIShape *shape, cIGeometryNode *geometry)
{
    int32_t storage = 0;
    HeldRange<cIGeometryNameIterator> subsets;
    geometry->GetSubsetNames(subsets.As<cGeometrySubsetRange>());
    for (; !subsets.AtEnd(); subsets.mCurrent->Next()) {
        const char *const subset = subsets.mCurrent->Get();
        NewLine(3);
        Out() << "subset '" << subset << "'";
        PrintSubsetRenderGroups(shape, subset);
        HeldRange<cIGeometrySubsetIterator> parts;
        geometry->GetSubsetParts(parts.As<cGeometrySubsetRange>(), subset);
        for (; !parts.AtEnd(); parts.mCurrent->Next()) storage += PrintGeometryPart(geometry, parts.mCurrent->Get());
    }
    return storage;
}

int32_t cPrintCompositionTree::PrintGeometryPart(cIGeometryNode *geometry, uint32_t part)
{
    NewLine(4);
    Out() << "part #" << part;
    const GeometrySubset &subset = *geometry->GetRenderConst()->GetSubset(part);
    const uint32_t vertices = subset.mWords[0];
    const int32_t indices = static_cast<int32_t>(subset.mWords[1] * 3); // three a triangle
    Out() << (subset.mFlag ? " [hwvp]" : " [swvp]");
    if (subset.mBoneIndices) {
        Out() << " [bonesUsed";
        for (int32_t i = 0; i < static_cast<int32_t>(subset.mBoneCount); ++i) Out() << " " << subset.mBoneIndices[i];
        Out() << "]";
    }

    int32_t storage = 0;
    if (Shows(kGeometryStorage | kGeometryParts)) {
        uint32_t vertexSize = 0;
        for (uint32_t stream = 0; stream < subset.mFormat->GetStreamCount(); ++stream)
            vertexSize += subset.mFormat->GetStreamSize(stream);
        storage = static_cast<int32_t>(vertices * vertexSize + indices * sizeof(uint16_t));
    }
    if (Shows(kGeometryParts)) {
        cRZString format;
        subset.mFormat->Describe(&format);
        Out() << " [" << format.ToChar() << "]";
        Out() << " [storage ";
        PrintSize(storage, "B]", "K]");
    }
    Out() << " [#verts " << vertices << "]";
    Out() << " [#indices " << indices << "]";
    return storage;
}

void cPrintCompositionTree::PrintMaterialBindings(cIShape *shape, cIGeometryNode *geometry)
{
    HeldRange<cIGeometryNameIterator> subsets;
    geometry->GetSubsetNames(subsets.As<cGeometrySubsetRange>());
    for (; !subsets.AtEnd(); subsets.mCurrent->Next()) {
        const char *const subset = subsets.mCurrent->Get();
        NewLine(3);
        Out() << "subset '" << subset;
        if (const char *const material = shape->MaterialNameOf(subset))
            Out() << "' bound to '" << material << "'";
        else
            Out() << "' not bound";
    }
}

void cPrintCompositionTree::PrintSubsetRenderGroups(cIShape *shape, const char *subset, uint8_t tagMatch,
                                                    bool showTagMatch)
{
    if (!Shows(kRenderGroups)) return;
    HeldRange<cISubsetBindingIterator> bindings;
    shape->GetSubsetBindings(bindings.As<SubsetBindingRange>(), subset);
    if (bindings.AtEnd()) return;
    cSubsetBinding binding;
    bindings.mCurrent->Get(&binding);
    NewLine(4);
    Out() << "[RenderGroupID #" << binding.mWord;
    if (showTagMatch) PrintTagMatch(tagMatch);
    Out() << "]";
    cRZString text;
    Out() << *text.Sprintf(" [RenderGroups %08x]", binding.mMask);
}

void cPrintCompositionTree::PrintSize(int32_t bytes, const char *bytesUnit, const char *kilobytesUnit)
{
    if (bytes < 2 * 1024)
        Out() << bytes << bytesUnit;
    else
        Out() << bytes / 1024 << kilobytesUnit;
}

} // namespace nGZSceneGraph
