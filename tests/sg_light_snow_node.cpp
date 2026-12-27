// nTSSG::cLightSnowGeometryNode (lane 261127m, src/sg/cLightSnowGeometryNode.cpp) against the original. The world,
// fakes and stand-ins: tests/sg_light_snow_fixture.h.
//
//   SG_LightSnow_Construct  the factory 0x325890 (constructor 0x323620 inside), the deleting destructor 0x3239f0 with
//                           every flag shape, the constructor and destructor 0x3238e0 on a raw buffer: the allocations
//                           with the vtable words by role at each, the words, the deletes, over filled members.
//   SG_LightSnow_Faces      QueryInterface 0x325f70 through every face, GetTypeInfo 0x3266d0 and Write 0x326930 through
//                           the +8 face and the virtual base, AddRef / Release; the three hook entries called direct.
//   SG_LightSnow_Ops        after a software build: Render 0x3260b0 and Begin 0x325830 (software processing; through the
//                           render face and the hook entries), ListSubsetNames 0x326360, ClearGroups 0x3257d5, SetLevel
//                           0x326070, PrepareFormat 0x325d40, Generate, Rebuild (software), in random order, through the
//                           face's vtable and the hook entries.
//
// Not covered: Render and Begin with hardware processing (they hand over to cGeometryNode's, verified there; nothing
// clears mSoftware in the game, so the node never draws that way), and IsSupported and Read (shared bodies, not hooked).
#include "sg_light_snow_fixture.h"

namespace {

using namespace lsfx;
using namespace nGZSceneGraph;
using Self = cLightSnowGeometryNode;
using nTSSG::GeometrySubsetName;
using nTSSG::GeometrySubsetNames;

cIGZPersistSerializableReferent *PersistFace(uint8_t *base)
{
    return reinterpret_cast<cIGZPersistSerializableReferent *>(base + 8);
}
cISGResource *Vbase(uint8_t *base) { return static_cast<cISGResource *>(NodeOf(base)); }
cIGeometryRender *RenderFace(uint8_t *base) { return reinterpret_cast<cIGeometryRender *>(base + 0x40); }

// Members filled for the destructor: groups, subset names, a held format and declaration, built elements (a Generate and
// BuildElements of our own: the same on both sides).
void Fill(uint8_t *base, std::mt19937 &rng)
{
    Self *const self = SnowOf(base);
    MakeGroups(base, rng, rng() % 4);
    for (unsigned k = rng() % 3; k > 0; --k) self->mSubsetNames.emplace(std::string("name") + char('a' + rng() % 4), int32_t(rng()));
    if (rng() % 2) {
        Fake &f = mgfx::w.formats[rng() % mgfx::kFormats];
        ++f.refs;
        self->mFormat.mPtr = reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&f);
    }
    if (rng() % 2) {
        ++s.declaration.refs;
        self->mDeclaration.mPtr = reinterpret_cast<nGZGraphic4::cIVertexDeclarationDX *>(&s.declaration);
    }
    if (rng() % 2) self->cLightSnowGeometryNode::BuildElements();
}

} // namespace

DIFF_TEST(SG_LightSnow_Construct, kFactory)
{
    Scope scope;
    using Construct = Self *(__fastcall *)(Self *, void *, uint32_t);
    using Destruct = void(__fastcall *)(Self *, void *);
    using Deleting = Self *(__fastcall *)(Self *, void *, uint32_t);
    static constexpr uint32_t kFlags[] = {0, 1, 2, 3, 0x80000000, 0x80000001, 0xfffffffe, 0xffffffff};
    unsigned modes[3] = {}, freedBlocks = 0, keptBlocks = 0;
    sgfx::CheckSides(ctx, "construct", 192, Build, [&](bool original, std::mt19937 &rng) {
        const unsigned mode = rng() % 3;
        drawfx::Note("mode", mode);
        if (!original) ++modes[mode];
        const Deleting deleting = original ? ctx.Original<Deleting>(0x3239f0) : &A::DeletingDestruct;
        uint8_t *base = nullptr;
        if (mode == 0) {
            {
                RoleRecorder recorder;
                base = BaseOf(Maker(ctx, original)());
            }
            drawfx::Note("count", CountOf(base));
        } else {
            base = static_cast<uint8_t *>(std::malloc(kSize));
            std::memset(base, 0, kSize);
            const Construct construct = original ? ctx.Original<Construct>(0x323620) : &A::Construct;
            Self *r;
            {
                RoleRecorder recorder(base);
                r = construct(reinterpret_cast<Self *>(base), nullptr, 1);
            }
            drawfx::Note("constructed", P(r) - P(base));
        }
        RoleRecorder::Note("allocations");
        drawfx::AddRange(base, kSize, sgfx::kNodeTag);
        SnowOf(base)->mIndexBase = 0x1b1b1b1b;
        NoteWords("built", base);
        NoteContents("built", base, false);
        if (rng() % 2) NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&mgfx::w.listeners[0]));
        Fill(base, rng);
        NoteContents("filled", base, false);

        drawfx::gLog.reserve(drawfx::gLog.size() + 256); // no log growth inside the delete window
        shape::DeleteRecorder deletes;
        RoleRecorder::sNode = base; // the destructor's stages, seen at Disconnect
        bool keep = true;
        if (mode == 1) {
            const Destruct destruct = original ? ctx.Original<Destruct>(0x3238e0) : &A::Destruct;
            deletes.Begin();
            destruct(reinterpret_cast<Self *>(base), nullptr);
            deletes.End();
        } else {
            uint32_t flags = kFlags[rng() % 8];
            if (mode == 2) flags &= ~1u;
            else if (rng() % 4) flags |= 1u;
            drawfx::Note("flags", flags);
            deletes.Begin();
            Self *r = deleting(reinterpret_cast<Self *>(base), nullptr, flags);
            deletes.End();
            drawfx::Note("deleted", P(r) - P(base));
            keep = !(flags & 1);
        }
        RoleRecorder::sNode = nullptr;
        NoteDeletes(deletes, base);
        if (deletes.Overflowed()) ctx.Fail("mode %u: more than %d deletes", mode, shape::DeleteRecorder::kMax);
        if (deletes.Deleted(base) == keep) ctx.Fail("mode %u: the node %s", mode, keep ? "deleted" : "kept");
        if (keep) {
            NoteRoles("roles after", base);
            std::free(base);
            if (!original) ++keptBlocks;
        } else if (!original) {
            ++freedBlocks;
        }
        deletes.Release();
        NoteRefs("fake refs");
        sgfx::gPool.NoteCounts();
        sgfx::gResources.NoteRefs();
    });
    mgfx::w.manager.Drop();
    if (modes[0] < 40 || modes[1] < 40 || modes[2] < 40 || freedBlocks < 40 || keptBlocks < 40)
        ctx.Fail("paths: modes %u %u %u, freed %u, kept %u", modes[0], modes[1], modes[2], freedBlocks, keptBlocks);
}

DIFF_TEST(SG_LightSnow_Faces, 0x325f70)
{
    Scope scope;
    unsigned ops[5] = {}, hooks[3] = {};
    sgfx::CheckSides(ctx, "faces", 96, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        NodeOf(base)->mKey.type = 0x1000 + rng() % 0x100;
        ++mgfx::w.container.refs;
        NodeOf(base)->mContainer.mPtr = reinterpret_cast<decltype(NodeOf(base)->mContainer.mPtr)>(&mgfx::w.container);
        for (int step = 0; step < 16; ++step) {
            const unsigned op = rng() % 5;
            if (!original) ++ops[op];
            const unsigned via = rng() % 6;
            drawfx::Note("op", {op, via});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            switch (op) {
            case 0: { // QueryInterface
                static constexpr uint32_t kIids[] = {nTSSG::cILightSnowGeometryNode::kIid,
                                                     cIGeometryNode::kIid,
                                                     cGeometryNode::kIidRender,
                                                     cGeometryNode::kIidUncounted,
                                                     cIObjectGraphNode::kIid,
                                                     cISGResource::kIid,
                                                     cGZPersistResource::kIid,
                                                     0xb230f328,
                                                     0xb230f32a,
                                                     0xb230f32e,
                                                     sgfx::kIidTree,
                                                     1,
                                                     0x12345678,
                                                     0x3230f329};
                const uint32_t iid = kIids[rng() % 14];
                const bool noOut = rng() % 8 == 0;
                void *out = nullptr;
                const uint32_t before = CountOf(base);
                const bool r = FaceAt(base, via)->QueryInterface(iid, noOut ? nullptr : &out);
                drawfx::Note("qi", {iid, uint8_t(r), Ptr(out), CountOf(base) - before});
                if (out && CountOf(base) != before) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                break;
            }
            case 1:
                drawfx::Note("addref", FaceAt(base, via)->AddRef());
                drawfx::Note("release", FaceAt(base, via + 1)->Release());
                break;
            case 2: {
                cPersistTypeInfo info;
                if (via % 2) {
                    using TypeInfoFn = cPersistTypeInfo *(__thiscall *)(void *, cPersistTypeInfo *);
                    void *face = PersistFace(base);
                    const TypeInfoFn fn = (*reinterpret_cast<TypeInfoFn *const *>(face))[4];
                    drawfx::Note("type out", uint8_t(fn(face, &info) == &info));
                } else {
                    info = Vbase(base)->GetTypeInfo();
                }
                sgfx::NoteTypeInfo("type", &info);
                if (info.mName) info.mName->Release();
                break;
            }
            case 3: {
                drawfx::gLog.reserve(drawfx::gLog.size() + 64);
                shape::DeleteRecorder deletes;
                mgfx::gWriteDeletes = &deletes;
                deletes.Begin();
                if (via % 2) PersistFace(base)->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                else Vbase(base)->Write(reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                deletes.End();
                mgfx::gWriteDeletes = nullptr;
                NoteDeletes(deletes, base);
                break;
            }
            case 4: { // the hooked entry points direct
                using QiFn = bool(__fastcall *)(Self *, void *, uint32_t, void **);
                using InfoFn = cPersistTypeInfo *(__fastcall *)(void *, void *, cPersistTypeInfo *);
                using WriteFn = void(__fastcall *)(void *, void *, ifaces::cIGZPersistWriter *);
                void *const persist = PersistFace(base);
                if (!original) ++hooks[via % 3];
                if (via % 3 == 0) {
                    const QiFn fn = original ? ctx.Original<QiFn>(0x325f70) : &A::QueryInterface;
                    static constexpr uint32_t kIids[] = {nTSSG::cILightSnowGeometryNode::kIid, cISGResource::kIid,
                                                         0x12345678};
                    const uint32_t iid = kIids[rng() % 3];
                    const bool noOut = rng() % 6 == 0;
                    void *out = nullptr;
                    const uint32_t before = CountOf(base);
                    const bool r = fn(reinterpret_cast<Self *>(base), nullptr, iid, noOut ? nullptr : &out);
                    drawfx::Note("hook qi", {iid, uint8_t(r), Ptr(out), CountOf(base) - before});
                    if (out && CountOf(base) != before) drawfx::Note("released", static_cast<cIGZUnknown *>(out)->Release());
                } else if (via % 3 == 1) {
                    const InfoFn fn = original ? ctx.Original<InfoFn>(0x3266d0) : &A::GetTypeInfo;
                    cPersistTypeInfo info;
                    drawfx::Note("hook type out", uint8_t(fn(persist, nullptr, &info) == &info));
                    sgfx::NoteTypeInfo("hook type", &info);
                    if (info.mName) info.mName->Release();
                } else {
                    const WriteFn fn = original ? ctx.Original<WriteFn>(0x326930) : &A::Write;
                    drawfx::gLog.reserve(drawfx::gLog.size() + 64);
                    shape::DeleteRecorder deletes;
                    mgfx::gWriteDeletes = &deletes;
                    deletes.Begin();
                    fn(persist, nullptr, reinterpret_cast<ifaces::cIGZPersistWriter *>(&sgfx::gWriter.fake));
                    deletes.End();
                    mgfx::gWriteDeletes = nullptr;
                    NoteDeletes(deletes, base);
                }
                break;
            }
            }
        }
        NoteWords("after", base);
        Drop(base);
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 5; ++k)
        if (ops[k] < 40) ctx.Fail("op %u hit %u times", k, ops[k]);
    for (unsigned k = 0; k < 3; ++k)
        if (hooks[k] < 40) ctx.Fail("hook entry %u hit %u times", k, hooks[k]);
}

// The interface's slots and the software draw, in random order on a built node. Ops: 0 Render (then Begin from its first
// vertex), 1 ListSubsetNames, 2 ClearGroups, 3 SetLevel, 4 PrepareFormat, 5 Generate, 6 Rebuild (software).
DIFF_TEST(SG_LightSnow_Ops, 0x3260b0)
{
    Scope scope;
    using FaceFn = void(__fastcall *)(void *, void *);
    using LevelFn = void(__fastcall *)(void *, void *, int32_t);
    using NamesFn = bool(__fastcall *)(void *, void *, GeometrySubsetNames *);
    using RenderFn = uint32_t(__fastcall *)(void *, void *, uint32_t, cGeometryRenderContext *, uint32_t, uint32_t);
    using BeginFn = void(__fastcall *)(void *, void *, uint32_t, cGeometryRenderContext *, uint32_t);
    using RebuildFn = void(__fastcall *)(Self *, void *);
    unsigned ops[7][2] = {}, drawn = 0, missed = 0;
    sgfx::CheckSides(ctx, "ops", 400, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        Self *const self = SnowOf(base);
        void *const face = Face(base);
        if (rng() % 2) NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&mgfx::w.listeners[0]));
        ++s.declaration.refs;
        self->mDeclaration.mPtr = reinterpret_cast<nGZGraphic4::cIVertexDeclarationDX *>(&s.declaration);
        self->mLevel = rng() % 4 ? 0 : 1;
        Face(base)->PrepareFormat();
        Face(base)->Generate();
        NodeOf(base)->Rebuild();
        bool ground = self->mLevel == 0; // group 0 holds the ground grid
        for (int step = 0; step < 12; ++step) {
            const unsigned op = rng() % 7;
            const bool hook = rng() % 2 != 0;
            if (!original) ++ops[op][hook];
            drawfx::Note("op", {op, hook});
            char mark[32];
            std::snprintf(mark, sizeof mark, "step %d, op %u", step, op);
            sgfx::MarkStep(ctx, mark);
            switch (op) {
            case 0: {
                if (self->mElements.empty()) break;
                const uint32_t index = rng() % uint32_t(self->mElements.size());
                // The element's group (the elements follow the groups' order until the groups change; a name with no
                // subset entry draws nothing, one whose group is gone would draw the map's head: not done).
                auto group = self->mGroups.end();
                if (!self->mSubsetNames.empty() && index < self->mGroups.size()) {
                    group = self->mGroups.begin();
                    std::advance(group, index);
                } else if (!self->mSubsetNames.empty()) {
                    break;
                }
                static constexpr uint32_t kHardware[] = {0, 1, 0x80, 0xff, 0x100, 0xffffff00, 0x12345601};
                const uint32_t hardware = kHardware[rng() % 7];
                const uint32_t flag = rng() % 2 ? rng() : 0;
                drawfx::Note("render", {index, hardware & 0xff, flag});
                for (Fake &d : s.dynamics) d.value[1] = rng() % 64;
                uint32_t first;
                if (hook)
                    first = (original ? ctx.Original<RenderFn>(0x3260b0) : &A::Render)(base + 0x40, nullptr, index,
                                                                                        Context(), hardware, flag);
                else first = RenderFace(base)->Render(index, Context(), uint8_t(hardware), flag);
                drawfx::Note("first", first);
                if (!original) ++(first == 0xffffffff ? missed : drawn);
                if (group != self->mGroups.end()) {
                    const unsigned k = (hardware & 0xff) ? 0 : 1;
                    std::vector<uint32_t> words;
                    VertexBits(words, s.dynamicLock[k], uint32_t(group->second.mVertices.size()), ground && group->first == 0,
                               self->mStrideX);
                    words.push_back(0xeeee);
                    const uint16_t *indices = reinterpret_cast<const uint16_t *>(s.dynamicLock[k + 2]);
                    for (size_t i = 0; i < group->second.mIndices.size(); ++i) words.push_back(indices[i]);
                    mgfx::EmitChunks("drawn", words);
                }
                const uint32_t from = rng() % 2 ? first : rng() % 100;
                if (hook && rng() % 2)
                    (original ? ctx.Original<BeginFn>(0x325830) : &A::Begin)(base + 0x40, nullptr, index, Context(), from);
                else RenderFace(base)->Begin(index, Context(), from);
                break;
            }
            case 1: {
                GeometrySubsetNames out;
                for (unsigned k = rng() % 3; k > 0; --k) {
                    out.emplace_back();
                    out.back().mName = "old";
                    out.back().mValue = rng();
                }
                const bool r = hook ? (original ? ctx.Original<NamesFn>(0x326360) : &A::ListSubsetNames)(face, nullptr, &out)
                                    : Face(base)->ListSubsetNames(&out);
                drawfx::Note("names", {uint8_t(r), uint32_t(out.size())});
                for (const GeometrySubsetName &n : out) {
                    sgfx::NoteText("name", n.mName.c_str());
                    sgfx::NoteText("material", n.mMaterial.c_str());
                    drawfx::Note("value", n.mValue);
                }
                break;
            }
            case 2:
                if (hook) (original ? ctx.Original<FaceFn>(0x3257d5) : &A::ClearGroups)(face, nullptr);
                else Face(base)->ClearGroups();
                break;
            case 3: {
                static constexpr int32_t kLevels[] = {0, 1, 2, -1, int32_t(0x80000000)};
                const int32_t level = kLevels[rng() % 5];
                if (hook) (original ? ctx.Original<LevelFn>(0x326070) : &A::SetLevel)(face, nullptr, level);
                else Face(base)->SetLevel(level);
                break;
            }
            case 4:
                if (hook) (original ? ctx.Original<FaceFn>(0x325d40) : &A::PrepareFormat)(face, nullptr);
                else Face(base)->PrepareFormat();
                break;
            case 5:
                if (self->mLevel != 0 && self->mLevel != 1) self->mLevel = 1; // the levels the world answers for
                if (hook) (original ? ctx.Original<FaceFn>(0x3267b0) : &A::Generate)(face, nullptr);
                else Face(base)->Generate();
                ground = self->mLevel == 0;
                break;
            default:
                if (hook) (original ? ctx.Original<RebuildFn>(0x324270) : &A::Rebuild)(self, nullptr);
                else NodeOf(base)->Rebuild();
                break;
            }
            NoteWords("step", base);
            NoteContents("step", base, ground);
        }
        NoteRefs("refs");
        Drop(base);
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 7; ++k)
        if (ops[k][0] < 40 || ops[k][1] < 40) ctx.Fail("op %u hit %u / %u times", k, ops[k][0], ops[k][1]);
    if (drawn < 40 || missed < 40) ctx.Fail("drawn %u, missed %u", drawn, missed);
}
