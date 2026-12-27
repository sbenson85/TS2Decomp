// Differential tests of the decal block (`decal`), its commands, the group command (`decalEffect`) and its registration
// (src/gz/EffectCommands.cpp) against the originals. The world is tests/gz_effect_commands_fx.h's. The block's own
// registration (0xbecba0) is tested in tests/gz_effect_block_registrations.cpp.
#include "gz_effect_commands_fx.h"

#include <type_traits>

using namespace effx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSDecalComponentDescription", 0xe8f8f4, &ComponentTable<cTSDecalComponentDescription, 0>},
    {"cTSDecalComponentDescription (count)", 0xe8f91c, &ComponentTable<cTSDecalComponentDescription, 1>},
    BlockPair<cDecalEffectCommand>("cDecalEffectCommand"),
    CommandPair<cDecalColorCommand>("cDecalColorCommand"),
    CommandPair<cDecalAlphaCommand>("cDecalAlphaCommand"),
    CommandPair<cDecalSizeCommand>("cDecalSizeCommand"),
    CommandPair<cDecalAspectCommand>("cDecalAspectCommand"),
    CommandPair<cDecalRotateCommand>("cDecalRotateCommand"),
    CommandPair<cDecalLifeCommand>("cDecalLifeCommand"),
    CommandPair<cDecalTextureCommand>("cDecalTextureCommand"),
    CommandPair<cGroupDecalCommand>("cGroupDecalCommand"),
};
REGISTER_VT_PAIRS(kVtPairs);

const char *const kCommandNames[] = {"color", "color255", "colour255", "alpha255", "alpha", "size", "x255", "255", "2555", "255 "};

// The face's slot 31, with the flags the command has set by then (WatchedSlot).
float __fastcall WatchedEvalFloat(void *self, void *, const char *text)
{
    LogFlags();
    return FaceEvalFloat(self, nullptr, text);
}

template <uint32_t... kCounts> void Arguments(World &w, std::mt19937 &gen)
{
    DrawArguments(w, gen, {kCounts...}, {"terrainScale", "static", "loop", "single", "sustain", "light", "water", "ring"},
                  {"vary", "draw", "repeat", "offset"});
    w.argsVt.ret[4] = reinterpret_cast<uint32_t>(kCommandNames[gen() % std::size(kCommandNames)]); // the command's name
    w.faceVt.slots[31] = reinterpret_cast<void *>(&WatchedEvalFloat);
}

template <class C> void DecalChildCases(difftest::Context &ctx, uint32_t rva, int cases)
{
    // The colours read one word per count: at most the eight the world has.
    ChildCases<C, cTSDecalDescription>(ctx, rva, cases,
                                       std::is_same_v<C, cDecalColorCommand> ? &Arguments<0, 1, 2, 3, 5, 8>
                                                                             : &Arguments<0, 1, 2, 3, 5, 8, 0x80000002u>);
}

} // namespace

DIFF_TEST(DecalCommand_Color, 0xbebb60) { DecalChildCases<cDecalColorCommand>(ctx, 0xbebb60, 200); }
DIFF_TEST(DecalCommand_Alpha, 0xbeb990) { DecalChildCases<cDecalAlphaCommand>(ctx, 0xbeb990, 120); }
DIFF_TEST(DecalCommand_Curves, 0xbec050)
{
    DecalChildCases<cDecalSizeCommand>(ctx, 0xbec050, 80);
    DecalChildCases<cDecalAspectCommand>(ctx, 0xbebb40, 20);
    DecalChildCases<cDecalRotateCommand>(ctx, 0xbebff0, 60);
}
DIFF_TEST(DecalCommand_Life, 0xbebf30) { DecalChildCases<cDecalLifeCommand>(ctx, 0xbebf30, 150); }
DIFF_TEST(DecalCommand_Texture, 0xbec0d0)
{
    EnumTableFill draw(ctx, 0x10fd1e8, 0x20);
    DecalChildCases<cDecalTextureCommand>(ctx, 0xbec0d0, 250);
}
DIFF_TEST(DecalCommand_Destructor, 0xbcd710) { CommandDestructorCases<cDecalColorCommand>(ctx); }
DIFF_TEST(DecalGroup_Decal, 0xbec210) { GroupCases<cGroupDecalCommand>(ctx, 0xbec210, 30, &Arguments<1>); }
DIFF_TEST(DecalGroup_Register, 0xbecc40) { GroupRegisterCases(ctx, 0xbecc40, &RegisterDecalGroupCommand); }
DIFF_TEST(DecalEffect_SetContext, 0xbec320) { SetContextCases<cDecalEffectCommand>(ctx, 0xbec320); }
DIFF_TEST(DecalEffect_Execute, 0xbebdb0) { ExecuteCases<cDecalEffectCommand, cTSDecalComponentDescription>(ctx, 0xbebdb0); }
DIFF_TEST(DecalEffect_EndBlock, 0xbec260) { EndBlockCases<cDecalEffectCommand, cTSDecalComponentDescription>(ctx, 0xbec260); }
DIFF_TEST(DecalEffect_Destructor, 0xbeb8d0) { effx::DestructorCases<cDecalEffectCommand>(ctx, 0xbeb8d0); }
