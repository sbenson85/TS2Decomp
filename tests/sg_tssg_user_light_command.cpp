// Differential test for nTSSG::cUserLightCommand::Execute (0x3a5460; lane 261213z, src/sg/cTSSGSystemHelpers.cpp):
// `tsUserLight <kind> <index>` in a shader block adds a cApplyUserLightState part for the kind (the name table 0x10d9ff8)
// and index (the parser face's EvalUint) to the block's pass (the shader's slot 9, AddPartB).
//
// The world is the material command tests' (tests/gz_material_commands.h). The original makes its part with the image's
// operator new and constructor (0x3a4060), ours with our class, so the part's address and vtable differ: the shader's
// slot 9 logs the pass, whether the object is a cApplyUserLightState of either side (the image's table 0xdbd61c or
// ours), its reference count while it is held (1: counted once across the call) and its kind and index words. The part
// is released after the call on both sides (the fake keeps no reference), so its count of 1 at the call is also the
// release's. The name table is unset in the harness's image: it is filled with the game's six names for the run (and a
// lookup of another name throws, the throw compared). Put back after.
#include "gz_material_commands.h"

#include "sg/cApplyUserLightState.h"
#include "sg/cTSSGSystemHelpers.h"

using namespace mattest;

namespace {

using ExecuteFn = void(__thiscall *)(void *, void *);

constexpr uint32_t kKindTable = 0x10d9ff8;
constexpr uint32_t kImagePartVTable = 0xdbd61c;

struct UserLightKindTable {
    difftest::Context &ctx;
    uint8_t saved[sizeof(std::vector<cp::EnumEntry>)];
    explicit UserLightKindTable(difftest::Context &c) : ctx(c)
    {
        std::vector<cp::EnumEntry> entries = {{"shapeColorLight", 7},   {"additiveLight", 9},
                                              {"shadeLight", 8},        {"terrainShadeLight", 11},
                                              {"projectiveTextureLight", 10}, {"weatherLight", 12}};
        std::memcpy(saved, ctx.image.At(kKindTable), sizeof(saved));
        new (ctx.image.At(kKindTable)) std::vector<cp::EnumEntry>(std::move(entries));
    }
    ~UserLightKindTable()
    {
        using V = std::vector<cp::EnumEntry>;
        ctx.image.At<V>(kKindTable)->~V();
        std::memcpy(ctx.image.At(kKindTable), saved, sizeof(saved));
    }
    UserLightKindTable(const UserLightKindTable &) = delete;
    UserLightKindTable &operator=(const UserLightKindTable &) = delete;
};

uint32_t OurPartVTable()
{
    const nTSSG::cApplyUserLightState part(7, 0);
    return *reinterpret_cast<const uint32_t *>(&part);
}

// The shader's slot 9 (AddPartB(pass, object)).
uint32_t __fastcall ShaderAddPartB(void *self, void *, uint32_t pass, const uint32_t *part)
{
    static const uint32_t kOurs = OurPartVTable();
    const bool isPart = part && (part[0] == reinterpret_cast<uint32_t>(GameAddress(kImagePartVTable)) || part[0] == kOurs);
    Record(self, 9, pass, isPart, isPart ? part[1] : 0, 0);
    return Record(self, 9, isPart ? part[4] : 0, isPart ? part[5] : 0);
}

// The names given: the six kinds mostly, now and then another (the lookup throws).
const char *const kNames[] = {"shapeColorLight", "additiveLight", "shadeLight", "terrainShadeLight",
                              "projectiveTextureLight", "weatherLight"};
const char *const kMisses[] = {"", "shapecolorlight", "user0", "light"};

int32_t Block(std::mt19937 &gen)
{
    switch (gen() % 6) {
    case 0: return gen() % 2 ? 3 : 5;
    case 1: return gen() % 2 ? 0 : int32_t(gen());
    default: return 4;
    }
}

uint32_t gIndices[2];
uint32_t gIndexCalls = 0;
uint32_t __fastcall FaceEvalUint(void *self, void *, const char *text)
{
    Record(self, 33, reinterpret_cast<uint32_t>(text));
    return gIndices[gIndexCalls++ % 2];
}

} // namespace

DIFF_TEST(sg_tssg_user_light_command, 0x3a5460)
{
    auto orig = ctx.Original<ExecuteFn>(0x3a5460);
    Stands stands;
    UserLightKindTable table(ctx);
    std::mt19937 gen(0x3a5460);
    for (int i = 0; i < 600; ++i) {
        World w(gen);
        const void *const state = w.state;
        std::memcpy(w.cmd + 0xc, &state, sizeof state);
        w.SaneFields();
        w.PutObject(0x1fc, kShader, false); // narrowed: a shader block always has its shader
        w.Put(0x1d0, uint32_t(Block(gen)));
        w.Put(0x27c, gen() % 3 == 0 ? gen() : gen() % 4); // the pass index
        for (auto &s : w.argv)
            s = gen() % 8 == 0 ? kMisses[gen() % std::size(kMisses)] : kNames[gen() % std::size(kNames)];
        w.faceVt.slots[33] = reinterpret_cast<void *>(&FaceEvalUint);
        w.kindVt[kShader].slots[9] = reinterpret_cast<void *>(&ShaderAddPartB);
        static const uint32_t kIndices[] = {0, 1, 2, 7, 0x100, 0x7fffffff, 0x80000000u, 0xffffffffu};
        for (auto &n : gIndices) n = gen() % 4 == 0 ? gen() : kIndices[gen() % std::size(kIndices)];
        w.argsVt.ret[11] = reinterpret_cast<uint32_t>(w.argv);
        w.before = [] { gIndexCalls = 0; };
        char what[64];
        std::snprintf(what, sizeof(what), "3a5460 case %d", i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] {
                reinterpret_cast<nTSSG::cUserLightCommand *>(w.cmd)->nTSSG::cUserLightCommand::Execute(
                    reinterpret_cast<cp::cIArguments *>(w.args));
            });
    }
}
