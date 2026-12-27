#pragma once
// The fake scene of tests/sg_print_composition_tree.cpp (lane 261226k): nodes of every kind with their extensions, attributes,
// shapes, geometry, lights and views, built from a seed, and a stream and a filter that log what they are given.
// fakes: cICompositionTreeNode, cIShapeRefNode, cILightRefNode, cIViewerRefNode, cIShape, cIGeometryNode, cIStandardLight,
//        cIVertexFormat, cIExtension, cIGZOStream
//
// Getters are not logged: how often a value that does not change is asked for shows nowhere in what the printer writes. A
// slot the printer has no business with stops the runner, naming the slot.
#include "difftest.h"
#include "fuzz_helpers.h"

#include "gz/cFloatEvents.h"
#include "gz/cIGZOStream.h"
#include "gz/cIGZString.h"
#include "gz/cVector4fEvent.h"
#include "gz/cVertexFormat.h"
#include "sg/SGLightInterfaces.h"
#include "sg/cGeometryNode.h"
#include "sg/cGeometryNodeIterators.h"
#include "sg/cIGeometryRender.h"
#include "sg/cIViewerRefNode.h"
#include "sg/cNullArrayAttributeEntryIterator.h"
#include "sg/cPrintCompositionTree.h"
#include "sg/cRenderGroupNameIterator.h"
#include "sg/cShape.h"
#include "sg/cShapeRefNode.h"
#include "sg/cSubsetBindingIterator.h"
#include "sg/cViewerRefNodeImpl.h"

#include <algorithm>
#include <array>
#include <bit>
#include <cfloat>
#include <cmath>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <initializer_list>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <utility>
#include <vector>

namespace printfx {

using namespace nGZSceneGraph;
using Rng = std::mt19937;
using Log = std::vector<std::string>;

inline Log gLog;

inline void Note(const char *format, ...)
{
    char text[400];
    va_list args;
    va_start(args, format);
    std::vsnprintf(text, sizeof text, format, args);
    va_end(args);
    gLog.emplace_back(text);
}

// ---- fakes with a table of their own (the interfaces with many slots) ----

template <unsigned Slot> void Unexpected()
{
    std::fprintf(stderr, "sg_print_composition_tree: the printer called slot %u of a fake that has none\n", Slot);
    std::abort();
}

struct SlotEntry {
    unsigned slot;
    void *function;
};
template <class Fn> void *At(Fn *function) { return reinterpret_cast<void *>(function); }

template <unsigned Count> struct Table {
    std::array<void *, Count> slots;
    Table(std::initializer_list<SlotEntry> entries)
    {
        Fill(std::make_index_sequence<Count>());
        for (const SlotEntry &entry : entries) slots[entry.slot] = entry.function;
    }

private:
    template <size_t... I> void Fill(std::index_sequence<I...>) { ((slots[I] = At(&Unexpected<unsigned(I)>)), ...); }
};

struct ExtensionFake {
    void *const *vt;
    const char *type;
    const char *description;
    ExtensionFake *next;
};

// What nodes, shapes, lights and geometry have in common (cIObjectGraphNode).
struct GraphFake {
    void *const *vt;
    uint32_t id;
    int32_t refs;
    const char *tag;
    ExtensionFake *extension;
};

struct FormatFake {
    void *const *vt;
    std::vector<uint32_t> streamSizes;
    const char *description;
};

struct RenderFake {
    void *const *vt;
    GeometryInfo info;
    std::vector<GeometrySubset> subsets;
};

struct GeometryFake : GraphFake {
    RenderFake *render;
    std::vector<const char *> names;
    std::map<std::string, std::vector<uint32_t>> parts;
};

struct ShapeFake : GraphFake {
    cShapeLodInfo info;
    std::vector<int32_t> lods;
    std::map<int32_t, GeometryFake *> geometry; // by lod
    std::map<std::string, const char *> materials;
    std::map<std::string, std::vector<cSubsetBinding>> bindings;
};

struct LightFake : GraphFake {
    uint32_t type;
    bool standard;
    float color[3], intensity, factor, falloff, range, coneAngle, penumbra;
};

struct Attribute {
    uint32_t type;
    std::vector<cArrayAttributeEntryName> entries;
    std::vector<std::array<float, 4>> values;
    std::vector<bool> filled; // a vector the node leaves as it was (zeros)
};

enum Kind : uint32_t {
    kComposition, kTransform, kSlot6, kSlot7, kShapeRef, kLightRef, kViewerBase, kViewer, kResource, kPartition, kScene,
    kExplicit, kKinds
};

struct NodeFake : GraphFake {
    Kind kind;
    uint32_t flags, boneId;
    bool everywhere, accepted;
    cBoundBox box;
    cRigidTransform world, local;
    void *holder;
    uint32_t holderData;
    uint32_t layerCount, layerId, detailLimit;
    std::vector<const char *> layers;
    uint8_t tagMatch;
    std::map<uint32_t, Attribute> attributes;
    NodeFake *firstChild, *next, *childrenEnd;
    std::vector<ShapeFake *> shapes;
    uint16_t shapeFlags;
    LightFake *light;
    cViewerClearInfo clear;
    bool clearColorSet; // the colour is written over the caller's
    std::deque<cViewerRefEntry> views;
};

// ---- iterators ----

inline std::deque<std::shared_ptr<void>> gIterators; // a side's, kept until the next side runs
inline int gIteratorsHeld;

template <class Interface> struct IteratorFake : Interface {
    IteratorFake(const char *name, char part, uint32_t at) : range(name), role(part), index(at) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override
    {
        Note("release %s %c", range, role);
        --gIteratorsHeld;
        return --refs;
    }
    Interface *Clone() override { return nullptr; }
    bool IsEqual(const Interface *other) override { return index == static_cast<const IteratorFake *>(other)->index; }
    void Next() override { ++index; }

    const char *range;
    char role;
    uint32_t index;
    uint32_t refs = 1;
};

struct EntryIterator : IteratorFake<cIArrayAttributeEntryIterator> {
    EntryIterator(const std::vector<cArrayAttributeEntryName> *list, char part, uint32_t at)
        : IteratorFake("entries", part, at), entries(list)
    {
    }
    cArrayAttributeEntryName Get() override { return entries->at(index); }
    void Previous() override { Unexpected<7>(); }
    void Advance(int32_t) override { Unexpected<8>(); }
    cArrayAttributeEntryName At(int32_t) override { return {}; }
    const std::vector<cArrayAttributeEntryName> *entries;
};
struct LayerIterator : IteratorFake<cIRenderGroupNameIterator> {
    LayerIterator(const std::vector<const char *> *list, char part, uint32_t at)
        : IteratorFake("layers", part, at), names(list)
    {
    }
    const char *Get() override { return names->at(index); }
    const std::vector<const char *> *names;
};
struct SubsetIterator : IteratorFake<cIGeometryNameIterator> {
    SubsetIterator(const std::vector<const char *> *list, char part, uint32_t at)
        : IteratorFake("subsets", part, at), names(list)
    {
    }
    const char *Get() override { return names->at(index); }
    const std::vector<const char *> *names;
};
struct PartIterator : IteratorFake<cIGeometrySubsetIterator> {
    PartIterator(const std::vector<uint32_t> *list, char part, uint32_t at) : IteratorFake("parts", part, at), parts(list) {}
    uint32_t Get() override { return parts->at(index); }
    const std::vector<uint32_t> *parts;
};
struct BindingIterator : IteratorFake<cISubsetBindingIterator> {
    BindingIterator(const std::vector<cSubsetBinding> *list, char part, uint32_t at)
        : IteratorFake("bindings", part, at), bindings(list)
    {
    }
    cSubsetBinding *Get(cSubsetBinding *out) override
    {
        *out = bindings->at(index);
        return out;
    }
    void Prev() override { Unexpected<7>(); }
    const std::vector<cSubsetBinding> *bindings;
};

// {cursor, begin, end} over the list, each counted once for the caller.
template <class Iterator, class List> void *FillRange(void *out, const List *list)
{
    const auto make = [&](char role, uint32_t at) -> void * {
        auto made = std::make_shared<Iterator>(list, role, at);
        gIterators.push_back(made);
        ++gIteratorsHeld;
        return static_cast<cIGZUnknown *>(made.get());
    };
    void **const range = static_cast<void **>(out);
    range[0] = make('c', 0);
    range[1] = make('b', 0);
    range[2] = make('e', uint32_t(list->size()));
    return out;
}

// ---- the slots ----

inline uint32_t __fastcall GraphAddRef(GraphFake *f, void *)
{
    Note("+%u", f->id);
    return uint32_t(++f->refs);
}
inline uint32_t __fastcall GraphRelease(GraphFake *f, void *)
{
    Note("-%u", f->id);
    return uint32_t(--f->refs);
}
inline ExtensionFake *__fastcall GraphExtension(GraphFake *f, void *) { return f->extension; }
inline const char *__fastcall GraphTag(GraphFake *f, void *) { return f->tag; }
#define PRINTFX_GRAPH_SLOTS {1, At(&GraphAddRef)}, {2, At(&GraphRelease)}, {20, At(&GraphExtension)}, {26, At(&GraphTag)}

inline ExtensionFake *__fastcall ExtensionNext(ExtensionFake *f, void *) { return f->next; }
inline const char *__fastcall ExtensionType(ExtensionFake *f, void *) { return f->type; }
inline void __fastcall ExtensionDescribe(ExtensionFake *f, void *, cIGZString *text) { text->FromChar(f->description); }
inline const Table<27> kExtensionTable{{19, At(&ExtensionNext)}, {25, At(&ExtensionType)}, {26, At(&ExtensionDescribe)}};

inline uint32_t __fastcall FormatStreams(FormatFake *f, void *) { return uint32_t(f->streamSizes.size()); }
inline uint32_t __fastcall FormatStreamSize(FormatFake *f, void *, uint32_t stream) { return f->streamSizes.at(stream); }
inline void __fastcall FormatDescribe(FormatFake *f, void *, cIGZString *text) { text->FromChar(f->description); }
inline const Table<18> kFormatTable{{4, At(&FormatStreams)}, {11, At(&FormatStreamSize)}, {16, At(&FormatDescribe)}};

inline GeometryInfo *__fastcall RenderInfo(RenderFake *f, void *) { return &f->info; }
inline GeometrySubset *__fastcall RenderSubset(RenderFake *f, void *, uint32_t index) { return &f->subsets.at(index); }
inline const Table<10> kRenderTable{{4, At(&RenderInfo)}, {5, At(&RenderSubset)}};

inline RenderFake *__fastcall GeometryRender(GeometryFake *f, void *) { return f->render; }
inline void *__fastcall GeometryNames(GeometryFake *f, void *, void *out) { return FillRange<SubsetIterator>(out, &f->names); }
inline void *__fastcall GeometryParts(GeometryFake *f, void *, void *out, const char *name)
{
    return FillRange<PartIterator>(out, &f->parts[name]);
}
inline const Table<50> kGeometryTable{
    PRINTFX_GRAPH_SLOTS, {29, At(&GeometryRender)}, {42, At(&GeometryNames)}, {44, At(&GeometryParts)}};

inline GeometryFake *__fastcall ShapeGeometry(ShapeFake *f, void *, int32_t lod) { return f->geometry[lod]; }
inline void *__fastcall ShapeInfo(ShapeFake *f, void *, cShapeLodInfo *out)
{
    *out = f->info;
    return out;
}
inline const char *__fastcall ShapeMaterial(ShapeFake *f, void *, const char *subset) { return f->materials[subset]; }
inline void *__fastcall ShapeBindings(ShapeFake *f, void *, void *out, const char *subset)
{
    return FillRange<BindingIterator>(out, &f->bindings[subset]);
}
inline uint32_t __fastcall ShapeLods(ShapeFake *f, void *, ShapeLodVector *out)
{
    out->assign(f->lods.begin(), f->lods.end());
    return 0;
}
inline const Table<62> kShapeTable{PRINTFX_GRAPH_SLOTS,       {47, At(&ShapeGeometry)}, {52, At(&ShapeInfo)},
                                   {53, At(&ShapeMaterial)}, {54, At(&ShapeBindings)}, {56, At(&ShapeLods)}};

inline LightFake *__fastcall LightStandard(LightFake *f, void *) { return f->standard ? f : nullptr; }
inline uint32_t __fastcall LightType(LightFake *f, void *) { return f->type; }
inline float *__fastcall LightColor(LightFake *f, void *, float *out)
{
    std::copy_n(f->color, 3, out);
    return out;
}
template <float LightFake::*Member> float __fastcall LightFloat(LightFake *f, void *) { return f->*Member; }
inline const Table<60> kLightTable{PRINTFX_GRAPH_SLOTS,
                                   {34, At(&LightStandard)},
                                   {36, At(&LightType)},
                                   {51, At(&LightColor)},
                                   {52, At(&LightFloat<&LightFake::intensity>)},
                                   {53, At(&LightFloat<&LightFake::factor>)},
                                   {54, At(&LightFloat<&LightFake::falloff>)},
                                   {55, At(&LightFloat<&LightFake::range>)},
                                   {56, At(&LightFloat<&LightFake::coneAngle>)},
                                   {57, At(&LightFloat<&LightFake::penumbra>)}};

// The event is asked its type and size through its own table, as the nodes do.
inline void __fastcall NodeGetAttribute(NodeFake *f, void *, nGZEvent::cIEventHeader *out, uint32_t id, uint32_t index)
{
    const Attribute &attribute = f->attributes.at(id);
    Note("fill %08x", out->GetEventType());
    if (!attribute.filled.at(index)) return;
    std::copy_n(attribute.values.at(index).data(), out->GetBodySize() / 4, reinterpret_cast<float *>(out) + 1);
}
inline nGZEvent::cEventAttribute *__fastcall NodeEventAttribute(NodeFake *f, void *, nGZEvent::cEventAttribute *out,
                                                                uint32_t id)
{
    const uint32_t type = f->attributes.at(id).type;
    *out = {id, "attribute", ~type, type, type + 1, type - 1};
    return out;
}
inline NodeFake *__fastcall NodeNext(NodeFake *f, void *) { return f->next; }
inline NodeFake **__fastcall NodeChildren(NodeFake *f, void *, NodeFake **out)
{
    out[0] = out[1] = f->firstChild;
    out[2] = f->childrenEnd;
    return out;
}
inline uint32_t __fastcall NodeTestFlag(NodeFake *f, void *, uint32_t flag)
{
    return fuzz::DirtyBool(f->flags >> flag & 1, flag);
}
inline uint32_t __fastcall NodeFlags(NodeFake *f, void *) { return f->flags; }

// The traversal's slot for the node's kind, as each node class's AcceptReadOnly picks it.
inline void Visit(cICompositionTreeTraversal *t, NodeFake *f)
{
    auto *const node = reinterpret_cast<cICompositionTreeNode *>(f);
    switch (f->kind) {
    case kComposition: t->Visit(node); break;
    case kTransform: t->VisitTransform(node); break;
    case kSlot6: t->VisitBounded(node); break;
    case kSlot7: t->VisitRenderable(node); break;
    case kShapeRef: t->VisitShapeRef(node); break;
    case kLightRef: t->VisitLightRef(node); break;
    case kViewerBase: t->VisitViewerRefBase(node); break;
    case kViewer: t->VisitViewerRef(node); break;
    case kResource: t->VisitResource(node); break;
    case kPartition: t->VisitPartition(node); break;
    case kScene: t->VisitScene(node); break;
    default: t->VisitExplicitBound(node);
    }
}
inline uint32_t __fastcall NodeAcceptReadOnly(NodeFake *f, void *, cICompositionTreeTraversal *t)
{
    Note("accept %u", f->id);
    Visit(t, f);
    return 0;
}
inline void *__fastcall NodeEntries(NodeFake *f, void *, void *out, uint32_t id)
{
    return FillRange<EntryIterator>(out, &f->attributes.at(id).entries);
}
inline cRigidTransform *__fastcall NodeLocal(NodeFake *f, void *, cRigidTransform *out) { return &(*out = f->local); }
inline cRigidTransform *__fastcall NodeWorld(NodeFake *f, void *, cRigidTransform *out) { return &(*out = f->world); }
inline uint32_t __fastcall NodeBone(NodeFake *f, void *) { return f->boneId; }
inline void *__fastcall NodeHolder(NodeFake *f, void *) { return f->holder; }
inline uint32_t __fastcall NodeEverywhere(NodeFake *f, void *) { return fuzz::DirtyBool(f->everywhere, 70); }
inline cBoundBox *__fastcall NodeBox(NodeFake *f, void *, cBoundBox *out) { return &(*out = f->box); }
inline uint32_t __fastcall NodeHolderData(NodeFake *f, void *) { return f->holderData; }
inline uint32_t __fastcall NodeLayerCount(NodeFake *f, void *) { return f->layerCount; }
inline void *__fastcall NodeLayers(NodeFake *f, void *, void *out) { return FillRange<LayerIterator>(out, &f->layers); }
inline uint32_t *__fastcall NodeLayerState(NodeFake *f, void *, uint32_t *out)
{
    out[0] = ~f->layerId;
    out[1] = f->layerId;
    return out;
}
inline uint32_t __fastcall NodeTagMatch(NodeFake *f, void *) { return fuzz::DirtyByte(f->tagMatch, 87); }
inline uint32_t __fastcall NodeDetailLimit(NodeFake *f, void *) { return f->detailLimit; }
inline cShapeRange *__fastcall NodeShapes(NodeFake *f, void *, cShapeRange *out)
{
    void *const fakes = f->shapes.data();
    cIShape **const first = static_cast<cIShape **>(fakes);
    *out = {first, first, first + f->shapes.size()};
    return out;
}
inline LightFake *__fastcall NodeLight(NodeFake *f, void *) { return f->light; }
inline uint32_t __fastcall NodeShapeFlags(NodeFake *f, void *) { return f->shapeFlags; }
inline void __fastcall NodeClearInfo(NodeFake *f, void *, cViewerClearInfo *out)
{
    const cViewerClearInfo preset = *out;
    *out = f->clear;
    if (!f->clearColorSet) std::copy_n(preset.mColor, 4, out->mColor);
}
inline uint32_t __fastcall NodeViewCount(NodeFake *f, void *) { return uint32_t(f->views.size()); }
inline cViewerRefEntry *__fastcall NodeView(NodeFake *f, void *, uint32_t index) { return &f->views.at(index); }

// One table for every kind: the slots the shape, light and viewer references have of their own do not overlap where the
// printer uses them.
inline const Table<147> kNodeTable{PRINTFX_GRAPH_SLOTS,
                                   {10, At(&NodeGetAttribute)},
                                   {14, At(&NodeEventAttribute)},
                                   {37, At(&NodeNext)},
                                   {41, At(&NodeChildren)},
                                   {48, At(&NodeTestFlag)},
                                   {49, At(&NodeFlags)},
                                   {50, At(&NodeAcceptReadOnly)},
                                   {51, At(&NodeEntries)},
                                   {53, At(&NodeLocal)},
                                   {54, At(&NodeWorld)},
                                   {55, At(&NodeBone)},
                                   {68, At(&NodeHolder)},
                                   {70, At(&NodeEverywhere)},
                                   {72, At(&NodeBox)},
                                   {76, At(&NodeHolderData)},
                                   {84, At(&NodeLayerCount)},
                                   {85, At(&NodeLayers)},
                                   {86, At(&NodeLayerState)},
                                   {87, At(&NodeTagMatch)},
                                   {88, At(&NodeDetailLimit)},
                                   {92, At(&NodeShapes)},
                                   {94, At(&NodeLight)},
                                   {96, At(&NodeShapeFlags)},
                                   {104, At(&NodeClearInfo)},
                                   {138, At(&NodeViewCount)},
                                   {139, At(&NodeView)}};
#undef PRINTFX_GRAPH_SLOTS

// ---- the stream and the filter ----

class StreamFake : public cIGZOStream {
public:
    explicit StreamFake(uint32_t id) : mId(id) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        Note("stream %u +", mId);
        return uint32_t(++mRefs);
    }
    uint32_t Release() override
    {
        Note("stream %u -", mId);
        return uint32_t(--mRefs);
    }
    uint32_t SetUint8(uint8_t value) override { return Number("u8 %x", value); }
    uint32_t SetSint32(int32_t value) override { return Number("i32 %d", uint32_t(value)); }
    uint32_t SetUint32(uint32_t value) override { return Number("u32 %x", value); }
    uint32_t SetFloat32(float value) override { return Number("f32 %08x", std::bit_cast<uint32_t>(value)); }
    uint8_t SetRZCharStr(const char *text) override
    {
        Note("text %s", text);
        return 1;
    }
    uint32_t SetGZStr(const cIGZString *text) override
    {
        Note("string %s", text->ToChar());
        return 1;
    }
    uint32_t Flush() override { return Other(); }
    uint32_t SetSint8(int8_t) override { return Other(); }
    uint32_t SetSint16(int16_t) override { return Other(); }
    uint32_t SetUint16(uint16_t) override { return Other(); }
    uint32_t SetSint64(int64_t) override { return Other(); }
    uint32_t SetUint64(uint64_t) override { return Other(); }
    uint32_t SetFloat64(double) override { return Other(); }
    uint32_t SetGZSerializable(cIGZSerializable *) override { return Other(); }
    uint32_t SetVoid(const void *, uint32_t) override { return Other(); }
    uint32_t GetError() override { return Other(); }
    void *SetOwner(cIGZVariant *) override { return nullptr; }
    cIGZVariant *GetOwner() override { return nullptr; }
    bool SetByteOrder(uint32_t) override { return false; }
    bool Reset() override { return false; }

private:
    static uint32_t Number(const char *format, uint32_t value)
    {
        Note(format, value);
        return 1;
    }
    static uint32_t Other()
    {
        Note("a stream slot the printer does not use");
        return 0;
    }
    uint32_t mId;
    int32_t mRefs = 5;
};

class FilterFake : public cICompositionTreeNodeFilter {
public:
    explicit FilterFake(uint32_t id) : mId(id) {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override
    {
        Note("filter %u +", mId);
        return uint32_t(++mRefs);
    }
    uint32_t Release() override
    {
        Note("filter %u -", mId);
        return uint32_t(--mRefs);
    }
    bool Accept(cICompositionTreeNode *node) override
    {
        const auto *const fake = reinterpret_cast<const NodeFake *>(node);
        Note("filter %u asked %u", mId, fake->id);
        return fake->accepted;
    }

private:
    uint32_t mId;
    int32_t mRefs = 5;
};

// ---- the scene of a seed ----

inline const char *const kTexts[] = {"body", "hair", "", "a longer name, past the string's own room", "%d%s", "x"};
inline constexpr uint32_t kAttributeIds[] = {
    0x69c7eb40, 0x09f5fdb0, 0x09f5fdb6, 0x09f5fdbc, 0x09f5fdc0,                         // the shape references'
    0xe9d24d51, 0x69de427a, 0x29de3049, 0x49e37821, 0x0a5622e9, 0x29de5328, 0x49de5331, // the light references'
    0x4d40c00f, 0x4d40c014};                                                            // the viewer references'

struct Options {
    std::vector<Kind> kinds;       // drawn from; empty: every kind
    std::vector<uint32_t> details; // drawn from; empty: any
};

struct Scene {
    std::deque<ExtensionFake> extensions;
    std::deque<FormatFake> formats;
    std::deque<RenderFake> renders;
    std::deque<GeometryFake> geometries;
    std::deque<ShapeFake> shapes;
    std::deque<LightFake> lights;
    std::deque<NodeFake> nodes;
    std::deque<std::vector<int32_t>> bones;
    Rng rng;
    uint32_t nextId = 1;

    Scene(uint32_t seed, const Options &options) : rng(seed * 2654435761u + 17u)
    {
        const unsigned count = 1 + rng() % 6;
        for (unsigned i = 0; i < count; ++i) {
            AddNode(options.kinds.empty() ? Kind(rng() % kKinds) : options.kinds[rng() % options.kinds.size()]);
            if (i) LinkUnder(nodes[rng() % i], nodes[i]);
        }
    }
    cICompositionTreeNode *Root() { return reinterpret_cast<cICompositionTreeNode *>(&nodes.front()); }

    const char *Text() { return kTexts[rng() % std::size(kTexts)]; }
    float Float()
    {
        static const float kFew[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.5f, 3.14159274f, 1e10f, 1e-10f};
        return rng() % 3 ? std::uniform_real_distribution<float>(-200.0f, 200.0f)(rng) : kFew[rng() % std::size(kFew)];
    }
    template <class T, unsigned Count> T *Common(T &fake, const Table<Count> &table)
    {
        fake.vt = table.slots.data();
        fake.id = nextId++;
        fake.refs = int32_t(1 + rng() % 5);
        fake.tag = rng() % 3 ? Text() : nullptr;
        fake.extension = nullptr;
        for (unsigned i = rng() % 4; i > 1; --i)
            fake.extension = &extensions.emplace_back(
                ExtensionFake{kExtensionTable.slots.data(), Text(), Text(), fake.extension});
        return &fake;
    }

    void AddNode(Kind kind)
    {
        NodeFake &n = *Common(nodes.emplace_back(), kNodeTable);
        n.kind = kind;
        static const uint32_t kFlagWords[] = {0, 0xffffffff, 0x7fff, 0xffff8000, 0x4000, 0x8000, 2, 0x3ff};
        n.flags = rng() % 2 ? rng() & rng() : kFlagWords[rng() % std::size(kFlagWords)];
        n.boneId = rng() % 3 ? rng() % 40 : rng() % 2 ? 0x7fffffff : 0xffffffff;
        n.everywhere = rng() % 6 == 0;
        n.accepted = rng() % 3 != 0;
        n.box = Box();
        n.world = Transform();
        n.local = Transform();
        n.holder = reinterpret_cast<void *>(uintptr_t(rng() % 3 ? rng() : 0));
        n.holderData = rng();
        n.layerCount = rng() % 3;
        for (unsigned i = n.layerCount ? rng() % 4 : 0; i; --i) n.layers.push_back(Text());
        n.layerId = rng();
        n.detailLimit = rng();
        n.tagMatch = uint8_t(rng() % 8 ? rng() % 4 : rng());
        for (const uint32_t id : kAttributeIds) AddAttribute(n, id);
        n.firstChild = n.next = n.childrenEnd = nullptr;
        if (kind == kShapeRef)
            for (unsigned i = rng() % 4; i; --i) n.shapes.push_back(AddShape());
        n.shapeFlags = uint16_t(rng());
        n.light = kind == kLightRef && rng() % 6 ? AddLight() : nullptr;
        n.clear = {uint32_t(rng() % 8), {Float(), Float(), Float(), Float()}, Float(), uint32_t(rng() % 256)};
        n.clearColorSet = rng() % 2;
        if (kind == kViewer)
            for (unsigned i = rng() % 4; i; --i) AddView(n);
    }
    // The parent's new last child. Now and then the parent's range ends before it.
    void LinkUnder(NodeFake &parent, NodeFake &child)
    {
        NodeFake **link = &parent.firstChild;
        while (*link) link = &(*link)->next;
        *link = &child;
        if (parent.firstChild != &child && !parent.childrenEnd && rng() % 8 == 0) parent.childrenEnd = &child;
    }
    void AddAttribute(NodeFake &n, uint32_t id)
    {
        using namespace nGZEvent;
        static const uint32_t kTypes[] = {cFloatEvent::kType,    cVector2fEvent::kType, cVector3fEvent::kType,
                                          cVector4fEvent::kType, 0x12345678,            0xffffffff,
                                          0x5b5b331b,            0};
        Attribute &a = n.attributes[id];
        a.type = kTypes[rng() % std::size(kTypes)];
        for (unsigned i = rng() % 5; i > 2; --i) {
            const char *const group = Text(), *const name = Text();
            a.entries.push_back({group, name});
            a.values.push_back({Float(), Float(), Float(), Float()});
            a.filled.push_back(a.type == cFloatEvent::kType || rng() % 5 != 0);
        }
    }
    // Within a few steps of the largest float (32 is where "nearly equal" ends), or the infinity one step past it.
    float NearMax()
    {
        if (rng() % 8 == 0) return INFINITY;
        return std::bit_cast<float>(std::bit_cast<uint32_t>(FLT_MAX) - (rng() % 3 ? 28 + rng() % 8 : rng() % 3));
    }
    cBoundBox Box()
    {
        enum { kInfinite, kNearlyInfinite, kInverted, kOrdinary, kForms };
        const unsigned form = rng() % kForms, axis = rng() % 3;
        cBoundBox box;
        for (int i = 0; i < 3; ++i) {
            const float a = Float(), b = Float();
            const bool ordinary = form == kInverted || form == kOrdinary;
            box.mMin[i] = ordinary ? (std::min)(a, b) : -FLT_MAX;
            box.mMax[i] = ordinary ? (std::max)(a, b) : FLT_MAX;
        }
        if (form == kInverted) std::swap(box.mMin[axis], box.mMax[axis]);
        if (form == kNearlyInfinite) {
            if (rng() % 2)
                box.mMin[axis] = -NearMax();
            else
                box.mMax[axis] = NearMax();
        }
        return box;
    }
    cRigidTransform Transform()
    {
        cRigidTransform t{{Float(), Float(), Float(), 0, 0, 0, 1}};
        if (rng() % 5 == 0) return t;
        std::normal_distribution<float> normal;
        float square = 0;
        for (int i = 3; i < 7; ++i) {
            t.mValues[i] = normal(rng);
            square += t.mValues[i] * t.mValues[i];
        }
        for (int i = 3; i < 7; ++i) t.mValues[i] /= std::sqrt(square);
        return t;
    }
    void AddView(NodeFake &n)
    {
        cViewerRefEntry &view = n.views.emplace_back();
        for (float &f : view.mViewport) f = Float();
        view.mNear = Float();
        view.mFar = Float();
        view.mDepthMin = Float();
        view.mDepthMax = Float();
        view.mFov = Float();
        for (float &f : view.mOffset) f = Float();
        view.mPlacement = Transform();
    }
    LightFake *AddLight()
    {
        LightFake &light = *Common(lights.emplace_back(), kLightTable);
        light.type = rng() % 3 ? 2 + rng() % 2 : rng() % 8;
        light.standard = rng() % 6 != 0;
        for (float *f : {&light.color[0], &light.color[1], &light.color[2], &light.intensity, &light.factor, &light.falloff,
                         &light.range, &light.coneAngle, &light.penumbra})
            *f = Float();
        return &light;
    }
    ShapeFake *AddShape()
    {
        ShapeFake &shape = *Common(shapes.emplace_back(), kShapeTable);
        shape.info = {};
        shape.info.mDetailKey = rng();
        shape.info.mMorphCount = rng() % 9;
        shape.info.mTransformCount = rng() % 2 ? rng() % 60 : 0;
        shape.info.mPartCount = rng();
        // Never followed: only whether there are any is asked.
        const void *const someBounds = &kTexts;
        if (rng() % 3) shape.info.mPartBounds = static_cast<nGZCompGeom::cIBound *const *>(someBounds);
        for (const char *subset : kTexts) {
            shape.materials[subset] = rng() % 3 ? Text() : nullptr;
            for (unsigned i = rng() % 3; i; --i)
                shape.bindings[subset].push_back({subset, uint32_t(rng()), uint32_t(rng()), uint32_t(rng())});
        }
        for (unsigned i = rng() % 4; i; --i) {
            const int32_t lod = int32_t(rng() % 100);
            shape.lods.push_back(lod);
            shape.geometry[lod] = rng() % 5 ? AddGeometry() : nullptr;
        }
        return &shape;
    }
    GeometryFake *AddGeometry()
    {
        GeometryFake &g = *Common(geometries.emplace_back(), kGeometryTable);
        RenderFake &render = renders.emplace_back();
        g.render = &render;
        render.vt = kRenderTable.slots.data();
        render.info = {uint32_t(rng()), uint32_t(rng()), uint32_t(rng() % 2 ? rng() % 60 : 0), nullptr};
        for (unsigned i = 1 + rng() % 4; i; --i) render.subsets.push_back(Subset());
        for (unsigned i = rng() % 4; i; --i) {
            const char *const name = Text();
            if (g.parts.contains(name)) continue;
            g.names.push_back(name);
            std::vector<uint32_t> &parts = g.parts[name];
            for (unsigned p = rng() % 4; p; --p) parts.push_back(uint32_t(rng() % render.subsets.size()));
        }
        return &g;
    }
    GeometrySubset Subset()
    {
        GeometrySubset subset{};
        FormatFake &format = formats.emplace_back(FormatFake{kFormatTable.slots.data(), {}, Text()});
        subset.mFormat = reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&format);
        const uint32_t triangles = rng() % 50;
        if (rng() % 2) { // one vertex, its size such that the whole is about 2048 bytes, where the kilobytes start
            format.streamSizes = {uint32_t(2040 + rng() % 16 - triangles * 6)};
            subset.mWords[0] = 1;
        } else {
            for (unsigned i = rng() % 4; i; --i) format.streamSizes.push_back(rng() % 64);
            subset.mWords[0] = rng() % 3000;
        }
        subset.mWords[1] = triangles;
        subset.mFlag = uint8_t(rng() % 2 ? 1 + rng() % 255 : 0);
        subset.mSubKeyFlag = uint8_t(rng());
        if (rng() % 3) {
            std::vector<int32_t> &indices = bones.emplace_back();
            for (unsigned i = 0; i < 4; ++i) indices.push_back(int32_t(rng() % 90) - 2);
            subset.mBoneIndices = indices.data();
        }
        subset.mBoneCount = rng() % 5;
        return subset;
    }

    void NoteRefs() const
    {
        const auto note = [](const auto &fakes) {
            for (const GraphFake &f : fakes) Note("%u refs %d", f.id, f.refs);
        };
        note(nodes);
        note(shapes);
        note(geometries);
        note(lights);
    }
};

} // namespace printfx
