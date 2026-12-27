// Differential tests of nGZSceneGraph::cPrintCompositionTree (lane 261226k; src/sg/cPrintCompositionTree.h).
//
// Each side's printer comes from its own factory (the game's 0xa74890, ours Create) and is driven through its own vtable
// over the same fake scene (tests/sg_print_composition_tree_fx.h). The log is what the printer gives a stream (each call,
// with its text or value and the slot it came through), each count it takes or drops on a fake, the order it releases a
// range in, and the event types it asks a node to fill.
//
// The private helpers (0xa749b0 .. 0xa76bc0) have no entry of their own on our side, so each has a test here that turns on
// its details for the node kinds that reach it, and requires the texts only it writes to have been written.
//
// Bodies with no test named after them:
//  - PrintCompositionTree_Traverse requires a line of every node kind, so every visit ran: Visit 0xa76d70, transform
//    0xa771c0, shape 0xa77100, light 0xa76df0, viewer base 0xa775e0, viewer 0xa77200, resource 0xa77080, partition 0xa77040,
//    scene 0xa770c0, explicit bound 0xa76db0. With them the walk 0xa74d70, the counts by kind 0xa77640 and the line start
//    0xa749b0.
//  - PrintNode 0xa758b0 runs in each test of a detail; the reference count 0xa74a00 in _ReferenceCount; the flag names
//    0xa74900 in _NodeFlags.
//  - Every printer runs the constructors 0xa74770 and 0xa74760 and, at its last Release, the destructors 0xa74870, 0xa747e0
//    and 0xa747d0.
//
// Not covered: 0xa749b0 without its line break and
// 0xa75f90 with a tag match, which no caller asks for; the null the factory answers when the allocation fails; a
// float attribute the node does not fill (the original prints what was on its stack: 0xa75808 stores only the event's
// table); the node counts of a printer that never started a traversal (the constructor 0xa74770 leaves them unset,
// and only Traverse 0xa76ed0 prints them, after clearing them).
#include "sg_print_composition_tree_fx.h"

#include "counted_vector_world.h" // AllocatorServiceScope
#include "game_allocator.h"
#include "impfx.h"
#include "sg_deleting_destructor.h"
#include "vt_pairs.h"

#include <algorithm>
#include <string_view>

namespace {

using namespace printfx;
using Printer = cIPrintCompositionTree;

const vtpair::Entry kPairs[] = {
    {"cPrintCompositionTree", 0xe7361c,
     []() -> const void * {
         static cPrintCompositionTree printer;
         const void *const object = &printer;
         return *static_cast<const void *const *>(object);
     }},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kFactory = 0xa74890;
using FactoryFn = cIGZUnknown *(__cdecl *)();

// The allocator both sides' lod vectors come from and go back to.
struct Fixture {
    difftest_alloc::GameAllocatorFixture allocator;
    cvw::AllocatorServiceScope service;
    difftest::Context &ctx;
    explicit Fixture(difftest::Context &context) : service(context), ctx(context) {}

    // One side's log of `run` on a printer of its own, which is released at the end.
    template <class Run> Log Side(bool original, Run run)
    {
        gLog.clear();
        gIterators.clear();
        gIteratorsHeld = 0;
        cIGZUnknown *const made = original ? ctx.Original<FactoryFn>(kFactory)() : cPrintCompositionTree::Create();
        Note("first count %u", made->AddRef());
        auto *const printer = static_cast<Printer *>(made);
        run(printer);
        const uint32_t left = printer->Release();
        Note("last release %u, iterators held %d", left, gIteratorsHeld);
        return std::move(gLog);
    }

    // Both sides' logs compared; the original's, or an empty one when they differ.
    template <class Run> Log Compare(uint32_t seed, Run run)
    {
        ++ctx.cases;
        const Log original = Side(true, run), ours = Side(false, run);
        for (size_t i = 0; i < (std::max)(original.size(), ours.size()); ++i) {
            const char *const a = i < original.size() ? original[i].c_str() : "(ended)";
            const char *const b = i < ours.size() ? ours[i].c_str() : "(ended)";
            if (std::string_view(a) == b) continue;
            ctx.Fail("seed %u, entry %u: original '%.150s', ours '%.150s' (after '%.60s')", seed, unsigned(i), a, b,
                     i ? original[i - 1].c_str() : "");
            return {};
        }
        return original;
    }
};

uint32_t DrawDetails(Rng &rng, const Options &options)
{
    if (!options.details.empty()) return options.details[rng() % options.details.size()];
    switch (rng() % 5) {
    case 0: return 1u << rng() % 19;
    case 1: return 0x7ffff;
    case 2: return Printer::kDefaultDetails;
    default: return rng();
    }
}

// Random scenes printed by both; the original must have written every text of `witnesses` (or one that starts so), and every
// one of `wholeTexts` exactly.
void PrintScenes(difftest::Context &ctx, uint32_t seeds, const Options &options, const std::vector<std::string> &witnesses,
                 const std::vector<std::string> &wholeTexts = {})
{
    Fixture fixture(ctx);
    std::map<std::string, uint64_t> seen;
    for (const uint32_t seed : fuzz::Seeds(seeds)) {
        Scene scene(seed, options);
        StreamFake stream(1);
        FilterFake filter(1);
        const uint32_t details = DrawDetails(scene.rng, options);
        const bool filtered = scene.rng() % 3 == 0, visitsToo = scene.rng() % 4 == 0;
        const Log original = fixture.Compare(seed, [&](Printer *printer) {
            printer->SetStream(&stream);
            printer->SetDetails(details);
            if (filtered) printer->SetFilter(&filter);
            // A visit without a traversal prints its node all the same; the traversal after it counts from nothing.
            if (visitsToo)
                for (NodeFake &node : scene.nodes) Visit(printer, &node);
            printer->Traverse(scene.Root());
            if (visitsToo) Visit(printer, &scene.nodes.back());
            scene.NoteRefs();
        });
        if (original.empty()) return;
        for (const std::string &witness : witnesses)
            for (const std::string &line : original)
                seen[witness] += line.starts_with("text " + witness) || line.starts_with("string " + witness);
        for (const std::string &text : wholeTexts) seen[text] += std::ranges::count(original, "text " + text);
    }
    for (const std::string &text : wholeTexts) fuzz::RequireOccurred(ctx, text.c_str(), seen[text]);
    for (const std::string &witness : witnesses) fuzz::RequireOccurred(ctx, witness.c_str(), seen[witness]);
}

const std::vector<Kind> kBoundedKinds{kShapeRef, kLightRef, kViewerBase, kViewer, kPartition, kExplicit};
const std::vector<Kind> kRenderableKinds{kShapeRef, kLightRef, kViewerBase, kViewer};

} // namespace

// ---- the whole printer ----

DIFF_TEST(PrintCompositionTree_Traverse, 0xa76ed0)
{
    PrintScenes(ctx, 1500, {},
                {"=====", "=                               Composition tree (filtered)",
                 "=                               Composition tree   ", "\n\n[Total num nodes: ", " count: "},
                // The line of each node kind; the totals' names ("SceneNode") only start like them.
                {"Composition", "Transform", "ShapeRef", "LightRef", "ViewerRefBase", "ViewerRef [View count: ", "Resource",
                 "Partition", "Scene", "ExplicitBound"});
}

// The factory, the constructor's state, the interfaces, and the counted stream and filter (0xa76d00, 0xa76d40, 0xa74870).
DIFF_TEST(PrintCompositionTree_Object, 0xa74890)
{
    Fixture fixture(ctx);
    const uint32_t iids[] = {1, 0xdbf9676a, 0x0518693b, 0xbbf93bbe, 0xc51851eb, 0, 2, 0xffffffff};
    uint64_t handedOut = 0, filters = 0;
    for (const uint32_t seed : fuzz::Seeds(400)) {
        StreamFake stream[2] = {StreamFake(1), StreamFake(2)};
        FilterFake filter[2] = {FilterFake(1), FilterFake(2)};
        const Log original = fixture.Compare(seed, [&](Printer *printer) {
            Rng rng(seed * 40503u + 5u);
            Note("details %x", printer->GetDetails());
            unsigned held = 2;
            for (unsigned i = 0; i < held; ++i) printer->AddRef();
            for (unsigned step = 0; step < 20; ++step) {
                const uint32_t iid = iids[rng() % std::size(iids)];
                switch (rng() % 6) {
                case 0: {
                    void *out = &stream;
                    const bool answered = printer->QueryInterface(iid, &out);
                    Note("query %x: %d %s", iid, answered, out == printer ? "itself" : out == &stream ? "untouched" : "other");
                    held += answered;
                    handedOut += answered;
                    break;
                }
                case 1: Note("query without an out: %d", printer->QueryInterface(iid, nullptr)); break;
                case 2: printer->SetStream(rng() % 3 ? &stream[rng() % 2] : nullptr); break;
                case 3:
                    printer->SetFilter(rng() % 3 ? &filter[rng() % 2] : nullptr);
                    ++filters;
                    break;
                case 4:
                    printer->SetDetails(rng());
                    Note("details %x", printer->GetDetails());
                    break;
                default:
                    Note("count %u", printer->AddRef());
                    Note("count %u", printer->Release());
                }
            }
            for (; held; --held) Note("count %u", printer->Release());
        });
        if (original.empty()) return;
    }
    fuzz::RequireOccurred(ctx, "an interface handed out", handedOut);
    fuzz::RequireOccurred(ctx, "a filter set", filters);
}

// Without a stream the printer makes one that writes to the debugger, and keeps it for the next traversal.
DIFF_TEST(PrintCompositionTree_DefaultStream, 0xa76ed0)
{
    Fixture fixture(ctx);
    impfx::Imports imports(ctx);
    IMPFX_ADD(imports, OutputDebugStringA, "s").On([](drawfx::Fake &, const uint32_t *a) -> uint32_t {
        Note("debugger %s", reinterpret_cast<const char *>(uintptr_t(a[0])));
        return 0;
    });
    uint64_t lines = 0;
    for (const uint32_t seed : fuzz::Seeds(60)) {
        const Options options;
        Scene scene(seed, options);
        const uint32_t details = DrawDetails(scene.rng, options);
        const Log original = fixture.Compare(seed, [&](Printer *printer) {
            drawfx::gLog.clear();
            printer->SetDetails(details);
            for (int i = 0; i < 2; ++i) printer->Traverse(scene.Root());
        });
        if (original.empty()) return;
        for (const std::string &line : original) lines += line.starts_with("debugger ");
    }
    fuzz::RequireOccurred(ctx, "a text to the debugger", lines);
}

// ---- each helper, by the details that reach it ----

DIFF_TEST(PrintCompositionTree_Address, 0xa75450)
{
    PrintScenes(ctx, 200, {{}, {Printer::kAddresses, 0x20002, 0x10002, 0x40002}}, {" [Addr 0x"});
}
DIFF_TEST(PrintCompositionTree_ReferenceCount, 0xa75900)
{
    PrintScenes(ctx, 200, {{}, {Printer::kReferenceCounts, 0x20004, 0x10004, 0x40004}}, {" [Ref "});
}
DIFF_TEST(PrintCompositionTree_Tag, 0xa75990)
{
    PrintScenes(ctx, 200, {{}, {Printer::kTags, 0x20800, 0x10800, 0x40800}}, {" [Tag ", "NULL"});
}
DIFF_TEST(PrintCompositionTree_Extensions, 0xa74e90)
{
    PrintScenes(ctx, 200, {{}, {Printer::kExtensions, Printer::kExtensionDescriptions, 0x18, 0x20018, 0x40008}}, {" [Exts"});
}
DIFF_TEST(PrintCompositionTree_BoneId, 0xa74a20) { PrintScenes(ctx, 200, {{}, {Printer::kBoneIds}}, {" [boneID "}); }
DIFF_TEST(PrintCompositionTree_BoundingBox, 0xa74a80)
{
    PrintScenes(ctx, 2500, {{}, {Printer::kBoundingBoxes}},
                {" [Bounding box: ", "None", "Infinite", "Empty", "Min (", "Max ("});
}
DIFF_TEST(PrintCompositionTree_Transforms, 0xa75a00)
{
    PrintScenes(ctx, 400, {{}, {Printer::kTransforms}}, {" [Global Translation ", " [Translation ", " Rot XYZ "});
}
DIFF_TEST(PrintCompositionTree_NodeFlags, 0xa75340)
{
    PrintScenes(ctx, 200, {{}, {Printer::kNodeFlags}},
                {"[Mask bits: 0x", "kTransformNodeMaskBit", "kInvisibleButPickableMaskBit", "App bit "});
}
DIFF_TEST(PrintCompositionTree_Partitioning, 0xa75ca0)
{
    PrintScenes(ctx, 200, {kBoundedKinds, {Printer::kPartitioning}},
                {"[Partition Addr ", ", Handle ", " [Partitioning ", ", Infinite "});
}
DIFF_TEST(PrintCompositionTree_RenderGroups, 0xa75de0)
{
    PrintScenes(ctx, 400, {kRenderableKinds, {Printer::kRenderGroups}},
                {"[RenderGroupID #", " ==", " !=", " NA", "[LastModifiedFrame #"});
}
DIFF_TEST(PrintCompositionTree_Attributes, 0xa754e0)
{
    PrintScenes(ctx, 400, {kRenderableKinds, {Printer::kAttributes}},
                {" attributes]", "????", "kMorphWeight", "kMaterialFloat4", "kLightDiffuseScale", "kLightConePenumbra",
                 "kViewerFOV", "kViewerNearFarClip"});
}
DIFF_TEST(PrintCompositionTree_Light, 0xa74fe0)
{
    PrintScenes(ctx, 400, {{kLightRef}, {Printer::kLights}},
                {"->Light ", " Diffuse color  ", " Specular color ", " ConeAngle ", " Penumbra ", " FalloffRate ", " Range "});
}
DIFF_TEST(PrintCompositionTree_ClearInfo, 0xa76bc0)
{
    PrintScenes(ctx, 200, {{kViewerBase, kViewer}, {Printer::kViews}}, {" Clear flags:", " ARGB:(", " Z:", " Stencil:"});
}
DIFF_TEST(PrintCompositionTree_Views, 0xa77200)
{
    PrintScenes(ctx, 400, {{kViewer}, {Printer::kViews, 0}},
                {"ViewerRef [View count: ", "->View #", " Viewport X:", " FOV:", " COP:(", " RelTf trans:("});
}
DIFF_TEST(PrintCompositionTree_ShapeFlags, 0xa74df0)
{
    PrintScenes(ctx, 100, {{kShapeRef}, {Printer::kShapeFlags}}, {" [GeomDisplayListFlags "});
}
DIFF_TEST(PrintCompositionTree_Shapes, 0xa76100)
{
    PrintScenes(ctx, 1200,
                {{kShapeRef},
                 {Printer::kShapes, Printer::kGeometryParts, Printer::kMaterialBindings, Printer::kGeometryStorage, 0x60600,
                  0x40200, 0x606fe}},
                {"->Shape #", " [bones ", " [morphs ", " [boneIntersectionBounds]", " [intersectionBounds]", "->Geometry #",
                 " [LOD ", "part #", " [hwvp]", " [swvp]", " [bonesUsed", " [storage ", "B]", "K]", " [#verts ", " [#indices ",
                 "' bound to '", "' not bound", "Total geom storage: "});
}
DIFF_TEST(PrintCompositionTree_SubsetRenderGroups, 0xa75f90)
{
    PrintScenes(ctx, 300, {{kShapeRef}, {Printer::kRenderGroups | Printer::kGeometryParts, 0x40080}}, {" [RenderGroups "});
}

// The traversal template with the printer's interface and nothing of its own: its deleting destructor is the compiler's for
// the template's destructor alone. (The game's table with it is a printer's only while its constructor or destructor runs.)
namespace {
struct BareTraversal : cCompositionTreeReadOnlyTraversalT<cIPrintCompositionTree> {
    void SetStream(cIGZOStream *) override {}
    void SetDetails(uint32_t) override {}
    void SetFilter(cICompositionTreeNodeFilter *) override {}
    uint32_t GetDetails() override { return 0; }
};
static_assert(sizeof(BareTraversal) == 8);
} // namespace

DIFF_TEST(PrintCompositionTree_TemplateDeleting, 0xa74850)
{
    sgdelete::Compare(
        ctx, {0xa74850, 8, 20, {4}},
        [&](void *block) { ctx.Original<void *(__thiscall *)(void *)>(0xa74760)(block); },
        [] { return static_cast<void *>(new BareTraversal); });
}
