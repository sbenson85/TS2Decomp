// Differential tests of the model, sequence and light blocks (`model`, `sequence`, `light`), their commands, the group
// commands (`modelEffect`, `sequenceEffect`, `lightEffect`) and their registrations (src/gz/EffectCommands.cpp) against the
// originals. The world is tests/gz_effect_commands_fx.h's. The blocks' own registrations (0xbf30b0, 0xbf43f0, 0xbf93d0) are
// tested in tests/gz_effect_block_registrations.cpp.
#include "gz_effect_commands_fx.h"

using namespace effx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSModelComponentDescription", 0xe90228, &ComponentTable<cTSModelComponentDescription, 0>},
    {"cTSModelComponentDescription (count)", 0xe90250, &ComponentTable<cTSModelComponentDescription, 1>},
    {"cTSSequenceComponentDescription", 0xe90360, &ComponentTable<cTSSequenceComponentDescription, 0>},
    {"cTSSequenceComponentDescription (count)", 0xe90388, &ComponentTable<cTSSequenceComponentDescription, 1>},
    {"cTSLightComponentDescription", 0xe90d78, &ComponentTable<cTSLightComponentDescription, 0>},
    {"cTSLightComponentDescription (count)", 0xe90da0, &ComponentTable<cTSLightComponentDescription, 1>},
    BlockPair<cModelEffectCommand>("cModelEffectCommand"),
    CommandPair<cModelNameCommand>("cModelNameCommand"),
    CommandPair<cGroupModelCommand>("cGroupModelCommand"),
    BlockPair<cSequenceEffectCommand>("cSequenceEffectCommand"),
    CommandPair<cSequencePlayCommand>("cSequencePlayCommand"),
    CommandPair<cSequenceWaitCommand>("cSequenceWaitCommand"),
    CommandPair<cGroupSequenceCommand>("cGroupSequenceCommand"),
    BlockPair<cLightEffectCommand>("cLightEffectCommand"),
    CommandPair<cGroupLightCommand>("cGroupLightCommand"),
};
REGISTER_VT_PAIRS(kVtPairs);

template <uint32_t... kCounts> void Arguments(World &w, std::mt19937 &gen)
{
    DrawArguments(w, gen, {kCounts...}, {}, {"name", "size", "color", "alpha"});
}

} // namespace

// ==== model =================================================================================================================

DIFF_TEST(ModelCommand_Name, 0xbf2d00) { ChildCases<cModelNameCommand, cTSModelDescription>(ctx, 0xbf2d00, 30, &Arguments<1>); }
DIFF_TEST(ModelGroup_Model, 0xbf2a00)
{
    GroupCases<cGroupModelCommand, cTSModelComponentDescription>(ctx, 0xbf2a00, 200, &Arguments<0, 0, 0, 1, 0x80000001u>);
}
DIFF_TEST(ModelGroup_Leaks, 0xbf2a00) { GroupLeakCases<cGroupModelCommand, cTSModelComponentDescription>(ctx, 0xbf2a00, &Arguments<0>); }
DIFF_TEST(ModelGroup_Register, 0xbf3190) { GroupRegisterCases(ctx, 0xbf3190, &RegisterModelGroupCommand); }
DIFF_TEST(ModelEffect_SetContext, 0xbf2e40) { SetContextCases<cModelEffectCommand>(ctx, 0xbf2e40); }
DIFF_TEST(ModelEffect_Execute, 0xbf2ba0) { ExecuteCases<cModelEffectCommand, cTSModelComponentDescription>(ctx, 0xbf2ba0); }
DIFF_TEST(ModelEffect_EndBlock, 0xbf2d60) { EndBlockCases<cModelEffectCommand, cTSModelComponentDescription>(ctx, 0xbf2d60); }
DIFF_TEST(ModelEffect_Destructor, 0xbf28d0) { effx::DestructorCases<cModelEffectCommand>(ctx, 0xbf28d0); }

// ==== sequence ==============================================================================================================

DIFF_TEST(SequenceCommand_Play, 0xbf3d70)
{
    ChildCases<cSequencePlayCommand, cTSSequenceDescription>(ctx, 0xbf3d70, 120, &Arguments<1, 2, 3, 0x80000001u>);
}
DIFF_TEST(SequenceCommand_Wait, 0xbf3ec0)
{
    ChildCases<cSequenceWaitCommand, cTSSequenceDescription>(ctx, 0xbf3ec0, 80, &Arguments<1, 2, 0x80000001u>);
}
DIFF_TEST(SequenceGroup_Sequence, 0xbf3b50) { GroupCases<cGroupSequenceCommand>(ctx, 0xbf3b50, 30, &Arguments<1>); }
DIFF_TEST(SequenceGroup_Register, 0xbf4480) { GroupRegisterCases(ctx, 0xbf4480, &RegisterSequenceGroupCommand); }
DIFF_TEST(SequenceEffect_SetContext, 0xbf4130) { SetContextCases<cSequenceEffectCommand>(ctx, 0xbf4130); }
DIFF_TEST(SequenceEffect_Execute, 0xbf3b80)
{
    ExecuteCases<cSequenceEffectCommand, cTSSequenceComponentDescription>(
        ctx, 0xbf3b80, {"loop", "noOverlap", "hardStop", "hardStart", "noStop", "overlap"});
}
DIFF_TEST(SequenceEffect_EndBlock, 0xbf3ff0)
{
    EndBlockCases<cSequenceEffectCommand, cTSSequenceComponentDescription>(ctx, 0xbf3ff0);
}
DIFF_TEST(SequenceEffect_Destructor, 0xbf3a80) { effx::DestructorCases<cSequenceEffectCommand>(ctx, 0xbf3a80); }

// ==== light =================================================================================================================

DIFF_TEST(LightGroup_Light, 0xbf8f10)
{
    GroupCases<cGroupLightCommand, cTSLightComponentDescription>(ctx, 0xbf8f10, 30, &Arguments<0, 1, 0x80000001u>);
}
DIFF_TEST(LightGroup_Leaks, 0xbf8f10) { GroupLeakCases<cGroupLightCommand, cTSLightComponentDescription>(ctx, 0xbf8f10, &Arguments<0>); }
DIFF_TEST(LightGroup_Register, 0xbf94c0) { GroupRegisterCases(ctx, 0xbf94c0, &RegisterLightGroupCommand); }
DIFF_TEST(LightEffect_SetContext, 0xbf9210) { SetContextCases<cLightEffectCommand>(ctx, 0xbf9210); }
DIFF_TEST(LightEffect_Execute, 0xbf8fe0) { ExecuteCases<cLightEffectCommand, cTSLightComponentDescription>(ctx, 0xbf8fe0); }
DIFF_TEST(LightEffect_EndBlock, 0xbf9160) { EndBlockCases<cLightEffectCommand, cTSLightComponentDescription>(ctx, 0xbf9160); }
DIFF_TEST(LightEffect_Destructor, 0xbf8e50) { effx::DestructorCases<cLightEffectCommand>(ctx, 0xbf8e50); }
