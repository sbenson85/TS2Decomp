// nTSSG::cLightSnowGeometryNode's builders (lane 261127m, src/sg/cLightSnowGeometryBuild.cpp) against the original. The
// world, fakes and stand-ins: tests/sg_light_snow_fixture.h.
//
//   SG_LightSnow_Generate       interface slot 6 0x3267b0 (through the face and the hook entry) at level 0 (BuildGround
//                               0x3243e0, BuildGroundIndices 0x325910, BuildSnowTiles 0x324840 snow only, BuildFloorTiles
//                               0x324ea0) and at other levels (every quadrant's snow), over groups left from before.
//   SG_LightSnow_Builders       each builder's hook entry called directly: the ground (then its indices), the snow tiles
//                               with the flag word's junk, the floor tiles, BuildElements 0x323a30 over test-made groups.
//   SG_LightSnow_DeviceBuffers  slot 34 0x324270 with hardware processing: MakeDeviceBuffers 0x325490 and ValidateIndices
//                               0x326810 over every exit (no device, not ready, the reset failing, either array failing or
//                               throwing an int, an index out of range or past the last element, the full fill, no groups);
//                               both hook entries also called directly, ValidateIndices on edited locks.
//
// The world helpers 0x7e06e0, 0x7e0800, 0x7e0920, 0x7e1420 and 0x7e2400 and the ground height 0x7dddc0 are stood in on
// both sides with the fixture's answers.
//
// Narrowing (an output the original does not determine): the ground grid's cells BuildGround never writes keep the fill
// vertex, whose v has three junk bytes in the original (ORIGINAL-BUG); only v's low byte is compared there
// (lsfx::GroundJunk). SG_LightSnow_GenerateUnmasked compares them whole and is expected to fail; it is excluded from
// the suite (#if 0 below) and was run to show the difference.
//
// Narrowing (a demand beyond what the game ensures): Generate's levels stay small (1, 2, -1, 3; the game's run from
// the basement to the top floor). At a level near INT_MAX the level box iterator (0x7f0fc0) steps the level past INT_MAX
// and never ends, in the original as in ours (it ran out of memory in the original at seed 6).
#include "sg_light_snow_fixture.h"

namespace {

using namespace lsfx;
using Self = cLightSnowGeometryNode;
using FaceFn = void(__fastcall *)(void *, void *);
using SelfFn = void(__fastcall *)(Self *, void *);
using SnowFn = void(__fastcall *)(Self *, void *, uint32_t);

constexpr uint32_t kGenerate = 0x3267b0, kRebuild = 0x324270;
constexpr uint32_t kBuildElements = 0x323a30, kBuildGround = 0x3243e0, kBuildSnowTiles = 0x324840;
constexpr uint32_t kBuildFloorTiles = 0x324ea0, kBuildGroundIndices = 0x325910, kMakeDeviceBuffers = 0x325490;
constexpr uint32_t kValidateIndices = 0x326810;

SelfFn Helper(difftest::Context &ctx, bool original, uint32_t rva, SelfFn ours)
{
    return original ? ctx.Original<SelfFn>(rva) : ours;
}

// Groups left from an earlier build (the builders append to them, Generate empties them), and subset names.
void Leftovers(uint8_t *base, std::mt19937 &rng)
{
    MakeGroups(base, rng, rng() % 3);
    if (rng() % 2) SnowOf(base)->mSubsetNames.emplace("subsetSnowLight_7", 7);
}

void NoteAll(const char *label, uint8_t *base, bool ground)
{
    NoteWords(label, base);
    NoteContents(label, base, ground);
}

} // namespace

DIFF_TEST(SG_LightSnow_Generate, kGenerate)
{
    Scope scope;
    unsigned paths[4] = {};
    sgfx::CheckSides(ctx, "generate", 384, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        static constexpr int32_t kLevels[] = {1, 2, -1, 3}; // not near INT_MAX: the level box iterator overflows there, in both
        const bool ground = rng() % 3 != 0;
        SnowOf(base)->mLevel = ground ? 0 : kLevels[rng() % 4];
        Leftovers(base, rng);
        const bool viaHook = rng() % 2 != 0;
        if (!original) ++paths[ground * 2 + viaHook];
        drawfx::Note("generate", {uint32_t(SnowOf(base)->mLevel), viaHook});
        NoteAll("before", base, false);
        sgfx::MarkStep(ctx, "call");
        if (viaHook) (original ? ctx.Original<FaceFn>(kGenerate) : &A::Generate)(Face(base), nullptr);
        else Face(base)->Generate();
        sgfx::MarkStep(ctx, "after");
        NoteAll("after", base, ground);
        Drop(base);
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 4; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
}

#if 0 // the narrowing's evidence: fails on the unwritten ground cells' v (see the head)
DIFF_TEST(SG_LightSnow_GenerateUnmasked, kGenerate)
{
    Scope scope;
    sgfx::CheckSides(ctx, "generate unmasked", 64, Build, [&](bool original, std::mt19937 &) {
        uint8_t *const base = Make(ctx, original);
        Face(base)->Generate();
        std::vector<uint32_t> words;
        for (const auto &entry : SnowOf(base)->mGroups)
            VertexBits(words, entry.second.mVertices.data(), uint32_t(entry.second.mVertices.size()), false, 0);
        mgfx::EmitChunks("vertices", words);
        Drop(base);
    });
    mgfx::w.manager.Drop();
}
#endif

// The builders direct: 0 BuildGround, 1 BuildGround then BuildGroundIndices, 2 BuildSnowTiles, 3 BuildFloorTiles,
// 4 BuildElements (test-made groups; hardware or software, a format or none).
DIFF_TEST(SG_LightSnow_Builders, kBuildGround)
{
    Scope scope;
    unsigned ops[5] = {}, snowFlags[2] = {};
    sgfx::CheckSides(ctx, "builders", 640, Build, [&](bool original, std::mt19937 &rng) {
        uint8_t *const base = Make(ctx, original);
        Self *const self = SnowOf(base);
        const unsigned op = rng() % 5;
        static constexpr int32_t kLevels[] = {0, 0, 1, 2, -2};
        self->mLevel = kLevels[rng() % 5];
        if (!original) ++ops[op];
        drawfx::Note("op", {op, uint32_t(self->mLevel)});
        bool ground = false;
        if (op == 4) {
            MakeGroups(base, rng, rng() % 5);
            self->mSoftware = rng() % 2 != 0;
            if (rng() % 3) {
                Fake &f = mgfx::w.formats[rng() % mgfx::kFormats];
                ++f.refs;
                self->mFormat.mPtr = reinterpret_cast<nGZGraphic4::cIVertexFormat *>(&f);
            }
            if (rng() % 3 == 0) self->mSubsetNames.emplace("subsetSnowLight_1", 99); // a name already there
            if (rng() % 3 == 0) self->mBoundingBoxes.resize(1);
        } else if (op >= 2) {
            Leftovers(base, rng);
        }
        NoteAll("before", base, false);
        sgfx::MarkStep(ctx, "call");
        switch (op) {
        case 0:
        case 1:
            Helper(ctx, original, kBuildGround, &A::BuildGround)(self, nullptr);
            ground = true;
            if (op == 1) Helper(ctx, original, kBuildGroundIndices, &A::BuildGroundIndices)(self, nullptr);
            break;
        case 2: {
            static constexpr uint32_t kFlags[] = {0, 1, 0x80, 0xff, 0x100, 0xffffff00, 0x12345601, 0xabcdef00};
            const uint32_t flag = kFlags[rng() % 8];
            if (!original) ++snowFlags[(flag & 0xff) != 0];
            drawfx::Note("snow only", flag & 0xff);
            (original ? ctx.Original<SnowFn>(kBuildSnowTiles) : &A::BuildSnowTiles)(self, nullptr, flag);
            break;
        }
        case 3: Helper(ctx, original, kBuildFloorTiles, &A::BuildFloorTiles)(self, nullptr); break;
        default: Helper(ctx, original, kBuildElements, &A::BuildElements)(self, nullptr); break;
        }
        sgfx::MarkStep(ctx, "after");
        NoteAll("after", base, ground);
        Drop(base);
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 5; ++k)
        if (ops[k] < 40) ctx.Fail("op %u hit %u times", k, ops[k]);
    if (snowFlags[0] < 40 || snowFlags[1] < 40) ctx.Fail("snow flags %u %u", snowFlags[0], snowFlags[1]);
}

// Slot 34 with hardware processing. Paths: 0 no device, 1 not ready, 2 the reset failing, 3 the vertex array's Create
// failing, 4 the index array's, 5 an array's Create throwing an int (not the char * MakeDeviceBuffers catches: the test
// catches it), 6 the fill and the check (groups from Generate or test-made ones, whose indices run one or two past their
// vertices and may end in a partial triangle), 7 no groups, 8 software processing. How the check ended (passed, an index
// out of range, an index past the last element) is counted from the node: a failed check resets it.
DIFF_TEST(SG_LightSnow_DeviceBuffers, kMakeDeviceBuffers)
{
    Scope scope;
    unsigned paths[9] = {}, via[3] = {}, checks[2] = {}, direct = 0;
    sgfx::CheckSides(ctx, "device buffers", 900, Build, [&](bool original, std::mt19937 &rng) {
        const unsigned path = rng() % 9;
        // The vtable, the Rebuild hook entry, MakeDeviceBuffers' hook entry (never without groups: ValidateIndices then
        // reads the first element of none, in both).
        unsigned how = rng() % 3;
        if (path == 7 && how == 2) how = 0;
        const bool generated = rng() % 2 != 0;
        if (!original) {
            ++paths[path];
            ++via[how];
        }
        drawfx::Note("path", {path, how, generated});
        uint8_t *const base = Make(ctx, original);
        Self *const self = SnowOf(base);
        if (rng() % 2) NodeOf(base)->AddListener(reinterpret_cast<nGZEvent::cIAbstractBehavior *>(&mgfx::w.listeners[0]));
        if (path != 7) {
            if (generated) {
                self->mLevel = rng() % 3 ? 0 : 1;
                Face(base)->Generate();
            } else {
                MakeGroups(base, rng, 1 + rng() % 4);
            }
        }
        const bool ground = generated && self->mLevel == 0 && path != 7;
        self->mSoftware = path == 8;
        Hold(self->mIndexArray, rng);
        Hold(self->mVertexArray, rng);
        Hold(self->mSecondStreamArray, rng);
        // The device object and ready byte ReleaseElementResources clears (seen with no groups, where nothing remakes them).
        Hold(self->mDeviceSecondStreamArray, rng);
        self->mResourcesReady = uint8_t(rng() % 3 ? 1 : rng());
        static constexpr uint32_t kFails[] = {0, 0x100, 0xffffff00};
        static constexpr uint32_t kPasses[] = {1, 0xffffffff, 0x101};
        mgfx::w.graphics.value[1] = path == 0 ? 0xffffffffu : rng() % 3;
        mgfx::w.device.value[0] = path == 1 ? kFails[rng() % 3] : kPasses[rng() % 3];
        mgfx::w.resetAnswer = path == 2 ? kFails[rng() % 3] : kPasses[rng() % 3];
        s.statics[0].value[0] = path == 3 ? kFails[rng() % 3] : kPasses[rng() % 3];
        s.statics[1].value[0] = path == 4 ? kFails[rng() % 3] : kPasses[rng() % 3];
        if (path == 5) s.statics[rng() % 2].value[1] = 1 + rng() % 0x7fffffff;
        NoteAll("before", base, ground);
        sgfx::MarkStep(ctx, "call");
        try {
            if (how == 0) NodeOf(base)->Rebuild();
            else if (how == 1) Helper(ctx, original, kRebuild, &A::Rebuild)(self, nullptr);
            else {
                // MakeDeviceBuffers alone over the elements BuildElements made (it reads them through ValidateIndices).
                Helper(ctx, original, kBuildElements, &A::BuildElements)(self, nullptr);
                Helper(ctx, original, kMakeDeviceBuffers, &A::MakeDeviceBuffers)(self, nullptr);
            }
        } catch (int thrown) {
            drawfx::Note("thrown", uint32_t(thrown));
        }
        sgfx::MarkStep(ctx, "after");
        NoteAll("after", base, ground);
        NoteLocks("locks", base, ground);
        NoteRefs("refs after");
        const bool filled = path == 6 && !self->mGroups.empty();
        if (filled && !original) ++checks[!self->mElements.empty()];
        // ValidateIndices again, direct, over the filled buffers (an index edited to the boundary some of the time).
        if (filled && !self->mElements.empty() && self->mIndexArray.mPtr && self->mVertexArray.mPtr) {
            if (!original) ++direct;
            const uint32_t entries = s.statics[1].value[2] / 2;
            const uint32_t vertices = s.statics[0].value[2] / Self::kVertexStride;
            if (entries && rng() % 2) {
                const uint32_t at = rng() % entries;
                const uint32_t edge = vertices - self->mElements[0].mBaseVertex - (rng() % 2);
                s.indexLock[at] = uint16_t(rng() % 3 ? edge : rng());
                drawfx::Note("edited", {at, uint32_t(s.indexLock[at])});
            }
            if (rng() % 4 == 0 && self->mElements.size() > 1) self->mElements.pop_back(); // indices past the last element
            const char *thrown = nullptr;
            try {
                Helper(ctx, original, kValidateIndices, &A::ValidateIndices)(self, nullptr);
            } catch (const char *text) {
                thrown = text;
            }
            sgfx::NoteText("validate", thrown ? thrown : "(passed)");
            NoteRefs("refs validated");
        }
        Drop(base);
    });
    mgfx::w.manager.Drop();
    for (unsigned k = 0; k < 9; ++k)
        if (paths[k] < 40) ctx.Fail("path %u hit %u times", k, paths[k]);
    for (unsigned k = 0; k < 3; ++k)
        if (via[k] < 40) ctx.Fail("way %u hit %u times", k, via[k]);
    if (checks[0] < 20 || checks[1] < 20 || direct < 20)
        ctx.Fail("checks failed %u, passed %u, direct %u", checks[0], checks[1], direct);
}
