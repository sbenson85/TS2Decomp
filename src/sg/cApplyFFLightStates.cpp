// nGZSceneGraph::cApplyFFLightStates (lane TM, scenegraph M3a): see cApplyFFLightStates.h.
#include "game/vtable.h"
#include "sg/cApplyFFLightStates.h"

#include "game/game.h"
#include "gz/RenderStates.h"
#include "gz/cDeviceEnum.h"
#include "gz/cDeviceStateDX.h"
#include "compgeom/ConvexMath.h" // MulS, AddS: the original operand order for NaN pairs
#include "rz/cRZStd.h"
#include "sg/SGLightInterfaces.h" // cIStandardLight

#include <bit>
#include <cstddef>
#include <cstring>

namespace nGZSceneGraph {

namespace {
using nGZGraphic4::cFFEnabledLights;
using nGZGraphic4::cFFLight;
using nGZCompGeom::convex::AddS;
using nGZCompGeom::convex::MulS;

constexpr uint8_t kEnabledLightsId = 0xb;
constexpr uint8_t kLightId = 10;

constexpr uint32_t kHardwareVertexProcessing = 0; // HasProcessingCap's question
constexpr uint32_t kMaxEnabledLights = 0x19;      // GetLimit's

constexpr const char kControllersFile[] =
    "C:\\dev\\sims2remaster\\DL\\GZFrame\\SceneDB\\GZSceneGraph\\source\\GZSceneGraphShaderControllers.cpp";

void Say(uint32_t line, const char *text)
{
    cRZStd log(8, kControllersFile, line);
    cRZStd *const report = &log; // Report through the table, as the original
    report->Report("Shader validation", 4, text);
}

// The run of light type `type` (1 directional, 2 point, 3 spot) in the key: nibble type - 1 its start, nibble type its
// end.
uint32_t RunStart(uint32_t key, uint32_t type) { return key >> ((type - 1) << 2) & 0xf; }
uint32_t RunCount(uint32_t key, uint32_t type) { return (key >> (type << 2) & 0xf) - RunStart(key, type); }

uint32_t LightCount(uint32_t key) { return RunCount(key, 3) + RunCount(key, 2) + RunCount(key, 1); }

cFFEnabledLights EnabledLightsCommand(uint32_t count)
{
    auto command = nGZGraphic4::cStateHeader::Make<cFFEnabledLights>(kEnabledLightsId);
    command.mCount = count;
    return command;
}

// The light command before the first light: no position, pointing down -z, the parameters 1, 0, 0, 0, 0, 1. Apply's
// starting colours come from the image's 0x10f67c4 (bss nothing writes), and every light overwrites them before the
// command goes out, so they are zero here.
cFFLight LightCommand()
{
    auto command = nGZGraphic4::cStateHeader::Make<cFFLight>(kLightId);
    command.mDirection.z = -1.0f;
    command.mAttenuation0 = 1.0f;
    command.mRange = 1.0f;
    return command;
}

void Send(nGZGraphic4::cIDeviceState *state, const void *command)
{
    state->ApplyStateCommand(command);
}

// What the item's light table holds (the item's +0x3c, as ShaderFrame's mModulators: one table of holders, indexed
// by the runs of +0x30's nibbles), and the 12 bytes before the table (the ambient colour, tentative). A holder's first
// word is the light; the commands copy its words 9, 12 and 15 (the direction: the third column of its rotation,
// tentative) and 16 to 18 (the position).
struct LightHolder {
    cIStandardLight *light;
    float words[18]; // words 1..18
};
const LightHolder *const *LightTable(const ShaderFrame *item)
{
    return reinterpret_cast<const LightHolder *const *>(reinterpret_cast<uintptr_t>(item->mModulators));
}

float Word(const LightHolder *holder, uint32_t index) { return holder->words[index - 1]; }
} // namespace

cIGZUnknown *__cdecl cApplyFFLightStates::Create() { return new cApplyFFLightStates; }

bool cApplyFFLightStates::Init(nGZGraphic4::cIDeviceEnum *capsArg, const nGZSceneGraph::ShaderKey *key, bool hardware, bool report)
{
    if (hardware) {
        if (!capsArg->HasProcessingCap(kHardwareVertexProcessing)) {
            if (report) Say(0x943, "...failed -- no fixed function hw vp support\n");
            return false;
        }
        // Every light from the first directional one to the last spot one (unsigned).
        const uint32_t word = key->w[0];
        if ((word >> 12 & 0xf) - (word & 0xf) > capsArg->GetLimit(kMaxEnabledLights)) {
            if (report) Say(0x94b, "...failed -- hw ff max lights enabled CAP insufficient\n");
            return false;
        }
    }
    return cShaderControllerT<cIApplyFFLightStates>::Init(capsArg, key, hardware, report);
}

void cApplyFFLightStates::Apply(cGeometryRenderContext *ctx, ShaderFrame *item)
{
    const uint32_t key = item->mModulatorRange;

    auto enabled = EnabledLightsCommand(LightCount(key));
    if (const auto *const table = LightTable(item))
        std::memcpy(&enabled.mAmbient, reinterpret_cast<const uint8_t *>(table) - 0xc, sizeof enabled.mAmbient);
    Send(ctx->mState, &enabled);

    // One command for every light: what a light does not set stays as the light before left it (a point light's
    // direction is the last directional light's).
    auto command = LightCommand();
    float params[8];
    const auto colours = [&] {
        command.mDiffuse = {params[0], params[1], params[2]};
        // mulss colour, intensity: the colour is the first operand (its NaN wins a NaN pair).
        command.mSpecular = {MulS(params[0], params[3]), MulS(params[1], params[3]), MulS(params[2], params[3])};
    };
    const auto position = [&](const LightHolder *light) {
        command.mPosition = {Word(light, 16), Word(light, 17), Word(light, 18)};
    };
    const auto direction = [&](const LightHolder *light) {
        command.mDirection = {-Word(light, 9), -Word(light, 12), -Word(light, 15)};
    };

    command.mKind = kDirectional;
    for (uint32_t i = 0, n = RunCount(key, 1); i < n; ++i) {
        const LightHolder *const light = LightTable(item)[RunStart(item->mModulatorRange, 1) + i];
        light->light->GetParams(params, item);
        direction(light);
        colours();
        Send(ctx->mState, &command);
        ++command.mIndex;
    }
    command.mKind = kPoint;
    for (uint32_t i = 0, n = RunCount(key, 2); i < n; ++i) {
        const LightHolder *const light = LightTable(item)[RunStart(item->mModulatorRange, 2) + i];
        light->light->GetParams(params, item);
        position(light);
        colours();
        command.mAttenuation2 = params[4];
        command.mRange = params[5];
        Send(ctx->mState, &command);
        ++command.mIndex;
    }
    command.mKind = kSpot;
    for (uint32_t i = 0, n = RunCount(key, 3); i < n; ++i) {
        const LightHolder *const light = LightTable(item)[RunStart(item->mModulatorRange, 3) + i];
        light->light->GetParams(params, item);
        position(light);
        direction(light);
        colours();
        command.mAttenuation2 = params[4];
        command.mTheta = params[6];
        command.mPhi = AddS(params[7], params[6]);
        command.mRange = params[5];
        Send(ctx->mState, &command);
        ++command.mIndex;
    }
}

void cApplyFFLightStates::PrepareDevice(nGZGraphic4::cIDeviceState *state, const ShaderKey *shaderKey)
{
    const uint32_t key = shaderKey->w[0];

    auto enabled = EnabledLightsCommand(LightCount(key));
    enabled.mAmbient = {1.0f, 1.0f, 1.0f}; // a white ambient colour
    Send(state, &enabled);

    auto command = LightCommand();
    command.mDiffuse = {1.0f, 1.0f, 1.0f};
    command.mSpecular = {1.0f, 1.0f, 1.0f};
    command.mAttenuation2 = std::bit_cast<float>(0x3e4ccccdu); // 0.2
    command.mTheta = std::bit_cast<float>(0x3ea0d97cu);        // pi / 10
    command.mPhi = std::bit_cast<float>(0x3f860a92u);          // pi / 3
    command.mRange = std::bit_cast<float>(0x41200000u);        // 10
    for (uint32_t kind = kDirectional; kind <= kSpot; ++kind) {
        command.mKind = kind;
        for (uint32_t n = RunCount(key, kind + 1); n != 0; --n) {
            Send(state, &command);
            ++command.mIndex;
        }
    }
}

} // namespace nGZSceneGraph
