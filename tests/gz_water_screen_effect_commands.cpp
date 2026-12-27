// Differential tests of the water and screen blocks (`water`, `screen`), their commands, the group commands
// (`waterEffect`, `screenEffect`) and the registration functions (src/gz/EffectCommands.cpp) against the originals. The
// world is tests/gz_effect_commands_fx.h's.
#include "gz_effect_commands_fx.h"

#include <type_traits>

using namespace effx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSWaterComponentDescription", 0xe90950, &ComponentTable<cTSWaterComponentDescription, 0>},
    {"cTSWaterComponentDescription (count)", 0xe90978, &ComponentTable<cTSWaterComponentDescription, 1>},
    {"cTSScreenComponentDescription", 0xe90b14, &ComponentTable<cTSScreenComponentDescription, 0>},
    {"cTSScreenComponentDescription (count)", 0xe90b3c, &ComponentTable<cTSScreenComponentDescription, 1>},
    BlockPair<cWaterEffectCommand>("cWaterEffectCommand"),
    CommandPair<cWaterDropCommand>("cWaterDropCommand"),
    CommandPair<cWaterSurfaceCommand>("cWaterSurfaceCommand"),
    CommandPair<cGroupWaterCommand>("cGroupWaterCommand"),
    BlockPair<cScreenEffectCommand>("cScreenEffectCommand"),
    CommandPair<cScreenModeCommand>("cScreenModeCommand"),
    CommandPair<cScreenStrengthCommand>("cScreenStrengthCommand"),
    CommandPair<cScreenLengthCommand>("cScreenLengthCommand"),
    CommandPair<cScreenColorCommand>("cScreenColorCommand"),
    CommandPair<cScreenTextureCommand>("cScreenTextureCommand"),
    CommandPair<cGroupScreenCommand>("cGroupScreenCommand"),
};
REGISTER_VT_PAIRS(kVtPairs);

const char *const kSwitchNames[] = {"loop", "sustain", "other"};
const char *const kSwitchArgNames[] = {"size",  "depth",        "style",     "speed", "damp",
                                       "largeWave", "stopResidual", "dropScale", "delay", "other"};

// One case's arguments: the positional count, switches and their arguments by name, the face's answers.
void RandomArguments(World &w, std::mt19937 &gen)
{
    const int32_t counts[] = {0, 1, 2, 3, 5, 8, static_cast<int32_t>(0x80000002u)};
    for (auto &s : w.argv) s = kChildWords[gen() % std::size(kChildWords)];
    static const char *switchValues[4];
    for (auto &s : switchValues) s = kChildWords[gen() % std::size(kChildWords)];
    gPositionalCount = counts[gen() % std::size(counts)];
    const uint32_t density = gen() % 4;
    gSwitches.clear();
    for (const char *s : kSwitchNames)
        if (gen() % 4 < density) gSwitches.push_back({s, gen() % 3 == 0 ? 0x100u : 1u});
    gSwitchArgs.clear();
    for (const char *s : kSwitchArgNames) {
        // `drop` reads -size and -depth without testing them (the original reads through null without them).
        const bool always = std::strcmp(s, "size") == 0 || std::strcmp(s, "depth") == 0;
        if (always || gen() % 4 < density) gSwitchArgs.push_back({s, switchValues});
    }
    for (float &f : gFloats) f = kFloats[gen() % std::size(kFloats)];
    for (auto &v : gVectors)
        for (float &f : v) f = kFloats[gen() % std::size(kFloats)];
    for (float &f : gElsewhere) f = kFloats[gen() % std::size(kFloats)];
    gReturnElsewhere = gen() % 3 == 0;
    w.faceVt.ret[33] = w.RandomResult();
    w.faceVt.slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
    w.faceVt.slots[39] = reinterpret_cast<void *>(&FaceEvalColorRGB);
    w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsTakeSwitch);
    w.argsVt.slots[3] = reinterpret_cast<void *>(&ArgsTakeSwitchArgs);
    w.argsVt.slots[11] = reinterpret_cast<void *>(&WatchedSlot<11>); // PositionalExactly
    w.faceVt.slots[33] = reinterpret_cast<void *>(&WatchedSlot<33>); // EvalUint
}

// ==== water =================================================================================================================

constexpr size_t kDesc = kDescriptionAt; // a child's description in the world's state block

template <class C> void WaterChildCases(difftest::Context &ctx, uint32_t rva, int cases)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    EffectStands stands;
    EnumTableFill table(ctx, 0x10fd284, 0x20);
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        gObjectBase = w.cmd;
        gStateBase = w.state;
        *reinterpret_cast<void **>(w.cmd + 4) = w.face;
        *reinterpret_cast<void **>(w.cmd + 0xc) = w.state + kDesc;
        RandomArguments(w, gen);
        for (size_t off = 8; off < 0x28; off += 4)
            if (gen() % 4 != 0) w.Put(kDesc + off, Bits(kFloats[gen() % std::size(kFloats)]));
        w.before = [&] { gFloatNext = 0; };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Run(
            ctx, what, w.Regions(), [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); }, [&] { w.After(); },
            [&] { w.Before(); });
    }
}

} // namespace

DIFF_TEST(WaterCommand_Drop, 0xbf6890) { WaterChildCases<cWaterDropCommand>(ctx, 0xbf6890, 60); }
DIFF_TEST(WaterCommand_Surface, 0xbf6ab0) { WaterChildCases<cWaterSurfaceCommand>(ctx, 0xbf6ab0, 300); }
DIFF_TEST(WaterGroup_Water, 0xbf6860) { GroupCases<cGroupWaterCommand>(ctx, 0xbf6860, 30, &RandomArguments); }
DIFF_TEST(WaterGroup_Register, 0xbf70d0) { GroupRegisterCases(ctx, 0xbf70d0, &RegisterWaterGroupCommand); }
DIFF_TEST(WaterEffect_Register, 0xbf6ff0) { RegisterCases<cTSWaterDescription>(ctx, 0xbf6ff0, &RegisterWaterEffectBlock); }
DIFF_TEST(WaterEffect_SetContext, 0xbf6cf0) { SetContextCases<cWaterEffectCommand>(ctx, 0xbf6cf0); }
DIFF_TEST(WaterEffect_Execute, 0xbf6900) { ExecuteCases<cWaterEffectCommand, cTSWaterComponentDescription>(ctx, 0xbf6900); }
DIFF_TEST(WaterEffect_EndBlock, 0xbf6c50) { EndBlockCases<cWaterEffectCommand, cTSWaterComponentDescription>(ctx, 0xbf6c50); }
DIFF_TEST(WaterEffect_Destructor, 0xbf67a0) { DestructorCases<cWaterEffectCommand>(ctx, 0xbf67a0); }

// ==== screen ================================================================================================================

namespace {

// A screen description's containers at `at` (a block's or the world's): built before each side's run from drawn
// contents, logged (sizes, capacities, contents) and freed after.
struct ScreenContainers {
    uint8_t *at = nullptr;
    size_t colors = 0, colorCapacity = 0, values = 0;
    const char *texture = "";
    void Draw(std::mt19937 &gen, uint8_t *where)
    {
        at = where;
        colors = gen() % 4;
        colorCapacity = colors + gen() % 3;
        values = gen() % 3;
        texture = kTexts[gen() % std::size(kTexts)];
        Clear();
    }
    void Clear()
    {
        std::memset(at + 0xc, 0, 0xc);
        std::memset(at + 0x1c, 0, 0xc);
        std::memset(at + 0x30, 0, 0x18);
    }
    void Before()
    {
        auto &d = *reinterpret_cast<cTSScreenDescription *>(at);
        new (&d.mColors) std::vector<fxdesc::Color>();
        d.mColors.reserve(colorCapacity);
        for (size_t k = 0; k < colors; ++k) d.mColors.emplace_back(k * 2.0f, 0.25f, -0.0f);
        new (&d.mStrength.mValues) std::vector<float>();
        for (size_t k = 0; k < values; ++k) d.mStrength.mValues.push_back(k + 0.125f);
        new (&d.mTexture) std::string(texture);
    }
    void After()
    {
        auto &d = *reinterpret_cast<cTSScreenDescription *>(at);
        ExtraWord(static_cast<uint32_t>(d.mColors.size()));
        ExtraWord(static_cast<uint32_t>(d.mColors.capacity()));
        if (!d.mColors.empty()) ExtraBytes(d.mColors.data(), d.mColors.size() * sizeof(fxdesc::Color));
        ExtraWord(static_cast<uint32_t>(d.mStrength.mValues.size()));
        if (!d.mStrength.mValues.empty()) ExtraBytes(d.mStrength.mValues.data(), d.mStrength.mValues.size() * 4);
        ExtraText(d.mTexture.c_str());
        ExtraWord(static_cast<uint32_t>(d.mTexture.capacity()));
        d.mColors.~vector();
        d.mStrength.mValues.~vector();
        d.mTexture.~basic_string();
        Clear();
    }
};

const char *const kCommandNames[] = {"color", "color255", "colour255", "colour", "x255", "255", "2555", "255 "};

template <class C> void ScreenChildCases(difftest::Context &ctx, uint32_t rva, int cases)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    EffectStands stands;
    EnumTableFill table(ctx, 0x10fd2a0, 0x20);
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        ScreenContainers containers;
        containers.Draw(gen, w.state + kDesc);
        gObjectBase = w.cmd;
        gStateBase = w.state;
        *reinterpret_cast<void **>(w.cmd + 4) = w.face;
        *reinterpret_cast<void **>(w.cmd + 0xc) = w.state + kDesc;
        RandomArguments(w, gen);
        w.argsVt.ret[4] = reinterpret_cast<uint32_t>(kCommandNames[gen() % std::size(kCommandNames)]);
        // The colours read one argument per count: at most the eight the world has.
        if (std::is_same_v<C, cScreenColorCommand> && (gPositionalCount < 0 || gPositionalCount > 8)) gPositionalCount = 8;
        for (size_t off : {0x4u, 0x8u, 0x18u, 0x28u, 0x2cu})
            if (gen() % 4 != 0) w.Put(kDesc + off, Bits(kFloats[gen() % std::size(kFloats)]));
        w.before = [&] {
            gFloatNext = 0;
            gVectorNext = 0;
            containers.Before();
        };
        w.after = [&] { containers.After(); };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Run(
            ctx, what, w.Regions(), [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); }, [&] { w.After(); },
            [&] { w.Before(); });
    }
}

} // namespace

DIFF_TEST(ScreenCommand_Color, 0xbf7580) { ScreenChildCases<cScreenColorCommand>(ctx, 0xbf7580, 200); }
DIFF_TEST(ScreenCommand_Length, 0xbf7ac0) { ScreenChildCases<cScreenLengthCommand>(ctx, 0xbf7ac0, 150); }
DIFF_TEST(ScreenCommand_Values, 0xbf7b60)
{
    ScreenChildCases<cScreenModeCommand>(ctx, 0xbf7b60, 60);
    ScreenChildCases<cScreenStrengthCommand>(ctx, 0xbf7b90, 20);
    ScreenChildCases<cScreenTextureCommand>(ctx, 0xbf7bb0, 40);
}
DIFF_TEST(ScreenGroup_Screen, 0xbf7550) { GroupCases<cGroupScreenCommand>(ctx, 0xbf7550, 30, &RandomArguments); }
DIFF_TEST(ScreenGroup_Register, 0xbf8480) { GroupRegisterCases(ctx, 0xbf8480, &RegisterScreenGroupCommand); }
DIFF_TEST(ScreenEffect_Register, 0xbf83e0) { RegisterCases<cTSScreenDescription>(ctx, 0xbf83e0, &RegisterScreenEffectBlock); }
DIFF_TEST(ScreenEffect_SetContext, 0xbf7d40) { SetContextCases<cScreenEffectCommand>(ctx, 0xbf7d40); }
DIFF_TEST(ScreenEffect_Execute, 0xbf7830) { ExecuteCases<cScreenEffectCommand, cTSScreenComponentDescription>(ctx, 0xbf7830); }
DIFF_TEST(ScreenEffect_EndBlock, 0xbf7c10) { EndBlockCases<cScreenEffectCommand, cTSScreenComponentDescription>(ctx, 0xbf7c10); }
DIFF_TEST(ScreenEffect_Destructor, 0xbf7490) { DestructorCases<cScreenEffectCommand>(ctx, 0xbf7490); }
