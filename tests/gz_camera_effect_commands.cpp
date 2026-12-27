// Differential tests of the camera and shake blocks (`camera`, `shake`), their commands, the group commands
// (`cameraEffect`, `shakeEffect`) and the two registration functions (src/gz/EffectCommands.cpp) against the originals.
// The world is tests/gz_effect_commands_fx.h's.
#include "gz_effect_commands_fx.h"

using namespace effx;

namespace {

const vtpair::Entry kVtPairs[] = {
    {"cTSCameraComponentDescription", 0xe904fc, &ComponentTable<cTSCameraComponentDescription, 0>},
    {"cTSCameraComponentDescription (count)", 0xe90524, &ComponentTable<cTSCameraComponentDescription, 1>},
    BlockPair<cCameraEffectCommand>("cCameraEffectCommand"),
    BlockPair<cShakeEffectCommand>("cShakeEffectCommand"),
    CommandPair<cCameraControlCommand>("cCameraControlCommand"),
    CommandPair<cCameraLifeCommand>("cCameraLifeCommand"),
    CommandPair<cCameraHeadingCommand>("cCameraHeadingCommand"),
    CommandPair<cCameraPitchCommand>("cCameraPitchCommand"),
    CommandPair<cCameraRollCommand>("cCameraRollCommand"),
    CommandPair<cCameraFOVCommand>("cCameraFOVCommand"),
    CommandPair<cCameraNearClipCommand>("cCameraNearClipCommand"),
    CommandPair<cCameraFarClipCommand>("cCameraFarClipCommand"),
    CommandPair<cCameraOrbitCommand>("cCameraOrbitCommand"),
    CommandPair<cShakeLengthCommand>("cShakeLengthCommand"),
    CommandPair<cShakeAmplitudeCommand>("cShakeAmplitudeCommand"),
    CommandPair<cShakeFrequencyCommand>("cShakeFrequencyCommand"),
    CommandPair<cShakeAspectCommand>("cShakeAspectCommand"),
    CommandPair<cShakeBaseTableCommand>("cShakeBaseTableCommand"),
    CommandPair<cGroupShakeCommand>("cGroupShakeCommand"),
    CommandPair<cGroupCameraCommand>("cGroupCameraCommand"),
};
REGISTER_VT_PAIRS(kVtPairs);

const char *const kSwitchNames[] = {"slave", "suspendController", "noRestoreController", "moveCamera", "orientCamera",
                                    "orientCameraZPole", "moveController", "orientController", "snapshot", "postSnapshot",
                                    "noStop", "other"};
const char *const kSwitchArgNames[] = {"attachRadius", "zoom", "rotate", "select", "fade", "other"};

// ---- the commands ------------------------------------------------------------------------------------------------------

constexpr size_t kCam = kDescriptionAt;   // the description in the world's state block
constexpr size_t kSelect = 0xac; // its select string

// The description's select string: built (random text) before each side's run, logged and freed after.
struct SelectString {
    World &w;
    const char *text;
    uint8_t *At() { return w.state + kCam + kSelect; }
    explicit SelectString(World &world) : w(world)
    {
        text = kTexts[w.gen() % std::size(kTexts)];
        std::memset(At(), 0, 0x18);
    }
    void Before() { new (At()) std::string(text); }
    void After()
    {
        auto *s = reinterpret_cast<std::string *>(At());
        ExtraText(s->c_str());
        s->~basic_string();
        std::memset(At(), 0, 0x18);
    }
};

// One case's arguments: the positional count, switches and their arguments by name, the face's answers.
void RandomArguments(World &w, std::mt19937 &gen)
{
    const int32_t counts[] = {0, 1, 2, 3, 5, static_cast<int32_t>(0x80000002u)};
    for (auto &s : w.argv) s = kChildWords[gen() % std::size(kChildWords)];
    static const char *switchValues[4];
    for (auto &s : switchValues) s = kChildWords[gen() % std::size(kChildWords)];
    gPositionalCount = counts[gen() % std::size(counts)];
    const uint32_t density = gen() % 4;
    gSwitches.clear();
    for (const char *s : kSwitchNames)
        if (gen() % 4 < density) gSwitches.push_back({s, gen() % 3 == 0 ? 0x100u : 1u});
    gSwitchArgs.clear();
    for (const char *s : kSwitchArgNames)
        if (gen() % 4 < density) gSwitchArgs.push_back({s, switchValues});
    for (float &f : gFloats) f = kFloats[gen() % std::size(kFloats)];
    w.faceVt.ret[32] = w.RandomResult();
    w.faceVt.slots[31] = reinterpret_cast<void *>(&FaceEvalFloat);
    w.argsVt.slots[1] = reinterpret_cast<void *>(&ArgsTakeSwitch);
    w.argsVt.slots[3] = reinterpret_cast<void *>(&ArgsTakeSwitchArgs);
    w.argsVt.slots[11] = reinterpret_cast<void *>(&WatchedSlot<11>); // PositionalExactly
}

template <class C> void CameraChildCases(difftest::Context &ctx, uint32_t rva, int cases)
{
    auto orig = ctx.Original<ExecuteFn>(rva);
    EffectStands stands;
    EnumTableFill table(ctx, 0x10fd268, 0x20);
    std::mt19937 gen(rva);
    for (int i = 0; i < cases; ++i) {
        World w(gen);
        SelectString select(w);
        gObjectBase = w.cmd;
        gStateBase = w.state;
        *reinterpret_cast<void **>(w.cmd + 4) = w.face;
        *reinterpret_cast<void **>(w.cmd + 0xc) = w.state + kCam;
        RandomArguments(w, gen);
        // The description's plain values: often from the float table (negative zeros included), the flags random.
        for (size_t off = 8; off < kSelect; off += 4)
            if (gen() % 4 != 0) w.Put(kCam + off, Bits(kFloats[gen() % std::size(kFloats)]));
        w.Put(kCam + 4, gen());
        w.Put(kCam + 0xc4, Bits(kFloats[gen() % std::size(kFloats)]));
        w.before = [&] {
            gFloatNext = 0;
            select.Before();
        };
        w.after = [&] { select.After(); };
        char what[64];
        std::snprintf(what, sizeof(what), "%08x case %d", rva, i);
        Run(
            ctx, what, w.Regions(), [&] { orig(w.cmd, w.args); },
            [&] { reinterpret_cast<C *>(w.cmd)->C::Execute(reinterpret_cast<cp::cIArguments *>(w.args)); }, [&] { w.After(); },
            [&] { w.Before(); });
    }
}

} // namespace

DIFF_TEST(CameraCommand_Control, 0xbf4fe0) { CameraChildCases<cCameraControlCommand>(ctx, 0xbf4fe0, 400); } // and 0xbf5f20
DIFF_TEST(CameraCommand_Life, 0xbf5230) { CameraChildCases<cCameraLifeCommand>(ctx, 0xbf5230, 40); }
DIFF_TEST(CameraCommand_Curves, 0xbf5200)
{
    CameraChildCases<cCameraHeadingCommand>(ctx, 0xbf5200, 20);
    CameraChildCases<cCameraPitchCommand>(ctx, 0xbf52c0, 20);
    CameraChildCases<cCameraRollCommand>(ctx, 0xbf52f0, 20);
    CameraChildCases<cCameraFOVCommand>(ctx, 0xbf51a0, 20);
    CameraChildCases<cCameraNearClipCommand>(ctx, 0xbf5260, 20);
    CameraChildCases<cCameraFarClipCommand>(ctx, 0xbf51d0, 20);
    CameraChildCases<cCameraOrbitCommand>(ctx, 0xbf5290, 20);
}
DIFF_TEST(ShakeCommand_Length, 0xbf5680) { CameraChildCases<cShakeLengthCommand>(ctx, 0xbf5680, 200); }
DIFF_TEST(ShakeCommand_Values, 0xbf5460)
{
    CameraChildCases<cShakeAmplitudeCommand>(ctx, 0xbf5460, 20);
    CameraChildCases<cShakeFrequencyCommand>(ctx, 0xbf5660, 20);
    CameraChildCases<cShakeAspectCommand>(ctx, 0xbf5480, 40);
    CameraChildCases<cShakeBaseTableCommand>(ctx, 0xbf54b0, 80);
}

// ---- the group commands ------------------------------------------------------------------------------------------------

DIFF_TEST(CameraGroup_Shake, 0xbf5430) { GroupCases<cGroupShakeCommand>(ctx, 0xbf5430, 30, &RandomArguments); }
DIFF_TEST(CameraGroup_Camera, 0xbf5320) { GroupCases<cGroupCameraCommand>(ctx, 0xbf5320, 300, &RandomArguments); } // and 0xbf5f20
DIFF_TEST(CameraGroup_Register, 0xbf6420) { GroupRegisterCases(ctx, 0xbf6420, &RegisterCameraGroupCommands); }

// ---- the blocks --------------------------------------------------------------------------------------------------------

DIFF_TEST(CameraEffect_Register, 0xbf6300) { RegisterCases<cTSCameraDescription>(ctx, 0xbf6300, &RegisterCameraEffectBlocks); }
DIFF_TEST(CameraEffect_SetContext, 0xbf57e0) { SetContextCases<cCameraEffectCommand>(ctx, 0xbf57e0); }
DIFF_TEST(ShakeEffect_SetContext, 0xbf5c70) { SetContextCases<cShakeEffectCommand>(ctx, 0xbf5c70); }
DIFF_TEST(CameraEffect_Execute, 0xbf5020) { ExecuteCases<cCameraEffectCommand, cTSCameraComponentDescription>(ctx, 0xbf5020); }
DIFF_TEST(ShakeEffect_Execute, 0xbf54e0) { ExecuteCases<cShakeEffectCommand, cTSCameraComponentDescription>(ctx, 0xbf54e0); }
DIFF_TEST(CameraEffect_EndBlock, 0xbf5720) { EndBlockCases<cCameraEffectBlock, cTSCameraComponentDescription>(ctx, 0xbf5720); }
DIFF_TEST(CameraEffect_Destructor, 0xbf4f20)
{
    DestructorCases<cCameraEffectCommand>(ctx, 0xbf4f20);
    DestructorCases<cShakeEffectCommand>(ctx, 0xbf4f20);
}
