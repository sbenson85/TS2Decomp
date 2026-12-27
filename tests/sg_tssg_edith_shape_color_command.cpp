// Differential test for nTSSG::cEdithShapeColorCommand::Execute (0x24a140; lane 261213z, src/sg/cTSSGSystemHelpers.cpp):
// `tsEdithShapeColor` in a shader block adds a cAttributeEdithShapeColor part to the block's pass (the shader's slot 9,
// AddPartB). No arguments are read.
//
// The world is the material command tests' (tests/gz_material_commands.h). The original makes its part with the image's
// operator new and constructor (0x2460f0), ours with our class, so the part's address and vtable differ: the shader's
// slot 9 logs the pass, whether the object is a cAttributeEdithShapeColor of either side (the image's table 0xdaed20 or
// ours), its reference count while it is held (1: counted once across the call), its registered byte and its hash. The
// part is released after the call on both sides (the fake keeps no reference).
#include "gz_material_commands.h"

#include "sg/cAttributeEdithShapeColor.h"
#include "sg/cTSSGSystemHelpers.h"

using namespace mattest;

namespace {

using ExecuteFn = void(__thiscall *)(void *, void *);

constexpr uint32_t kImagePartVTable = 0xdaed20;

uint32_t OurPartVTable()
{
    const nTSSG::cAttributeEdithShapeColor part;
    return *reinterpret_cast<const uint32_t *>(&part);
}

// The shader's slot 9 (AddPartB(pass, object)).
uint32_t __fastcall ShaderAddPartB(void *self, void *, uint32_t pass, const uint32_t *part)
{
    static const uint32_t kOurs = OurPartVTable();
    const bool isPart = part && (part[0] == reinterpret_cast<uint32_t>(GameAddress(kImagePartVTable)) || part[0] == kOurs);
    Record(self, 9, pass, isPart, isPart ? part[1] : 0, 0);
    return Record(self, 9, isPart ? part[2] & 0xff : 0, isPart ? part[3] : 0);
}

int32_t Block(std::mt19937 &gen)
{
    switch (gen() % 6) {
    case 0: return gen() % 2 ? 3 : 5;
    case 1: return gen() % 2 ? 0 : int32_t(gen());
    default: return 4;
    }
}

} // namespace

DIFF_TEST(sg_tssg_edith_shape_color_command, 0x24a140)
{
    auto orig = ctx.Original<ExecuteFn>(0x24a140);
    Stands stands;
    std::mt19937 gen(0x24a140);
    for (int i = 0; i < 400; ++i) {
        World w(gen);
        const void *const state = w.state;
        std::memcpy(w.cmd + 0xc, &state, sizeof state);
        w.SaneFields();
        w.PutObject(0x1fc, kShader, false); // narrowed: a shader block always has its shader
        w.Put(0x1d0, uint32_t(Block(gen)));
        w.Put(0x27c, gen() % 3 == 0 ? gen() : gen() % 4); // the pass index
        w.kindVt[kShader].slots[9] = reinterpret_cast<void *>(&ShaderAddPartB);
        w.argsVt.ret[11] = reinterpret_cast<uint32_t>(w.argv);
        char what[64];
        std::snprintf(what, sizeof(what), "24a140 case %d", i);
        Compare(
            ctx, w, what, [&] { orig(w.cmd, w.args); },
            [&] {
                reinterpret_cast<nTSSG::cEdithShapeColorCommand *>(w.cmd)->nTSSG::cEdithShapeColorCommand::Execute(
                    reinterpret_cast<cp::cIArguments *>(w.args));
            });
    }
}
