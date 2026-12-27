// Differential test for nTSSG::UnregisterCheatIfTestingEnabled (0xb397b0, src/sg/cTSRenderTargetTextureManager.cpp): the
// render-target manager's cheat taken out of the cheat system, when the property testingCheatsEnabled is on.
//
// The framework (stood in for on both sides) hands out a fake property manager and a fake cheat system, each of which may
// be missing. Compared: every call on the fakes in order, with its arguments, and the references left on them. The value
// the property set stores is a byte, of any nonzero value when it is on.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz/cGZAny.h"
#include "gz/cIGZFrameWork.h"
#include "rz/Singleton_20ddfb.h"
#include "sg/cTSRenderTargetTextureManager.h"

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <string>

namespace {

constexpr uint32_t kUnregister = 0xb397b0;
constexpr uint32_t kPropertyService = 0x0ac1887e, kPropertyIid = 0x6bb22f38;
constexpr uint32_t kCheatService = 0x2a4915ea, kCheatIid = 0x4a490e00;

std::string gLog;

// A fake object: a table whose unset slots stop the test.
struct FakeObject {
    void **vptr = slots;
    void *slots[12];
    const char *name;
    int refs = 0;
    static void Unexpected()
    {
        std::fprintf(stderr, "sg_rtt_unregister_cheat: a slot the function never calls was called\n");
        std::abort();
    }
    static uint32_t __fastcall AddRef(FakeObject *self, void *)
    {
        gLog += std::string(self->name) + ".AddRef|";
        return uint32_t(++self->refs);
    }
    static uint32_t __fastcall Release(FakeObject *self, void *)
    {
        gLog += std::string(self->name) + ".Release|";
        return uint32_t(--self->refs);
    }
    explicit FakeObject(const char *n) : name(n)
    {
        for (void *&slot : slots) slot = reinterpret_cast<void *>(&Unexpected);
        slots[1] = reinterpret_cast<void *>(&AddRef);
        slots[2] = reinterpret_cast<void *>(&Release);
    }
};

struct World {
    bool framework = true, properties = true, cheats = true, hasKey = true;
    uint8_t enabled = 1;
} gWorld;

struct Fakes {
    FakeObject framework{"framework"}, properties{"properties"}, set{"set"}, cheats{"cheats"};
} *gFakes;

bool __fastcall GetSystemService(void *, void *, uint32_t service, uint32_t iid, void **out)
{
    gLog += "service " + std::to_string(service) + " " + std::to_string(iid) + "|";
    FakeObject *answer = nullptr;
    if (service == kPropertyService && iid == kPropertyIid && gWorld.properties) answer = &gFakes->properties;
    if (service == kCheatService && iid == kCheatIid && gWorld.cheats) answer = &gFakes->cheats;
    if (!answer) return false;
    ++answer->refs;
    *out = answer;
    return true;
}
void *__fastcall GetPropertySet(void *, void *) { return &gFakes->set; }
bool __fastcall HasProperty(void *, void *, const GZServiceString *key)
{
    gLog += std::string("has ") + key->c_str() + "|";
    return gWorld.hasKey;
}
bool __fastcall GetPropertyValue(void *, void *, const GZServiceString *key, void *out)
{
    auto *const any = static_cast<gz::AnyBoolean *>(out);
    gLog += std::string("get ") + key->c_str() + " into " + std::to_string(any->mValue) + "|";
    any->mValue = gWorld.enabled;
    return true;
}
bool __fastcall UnregisterCommand(void *, void *, const char *name)
{
    gLog += std::string("unregister ") + (name ? name : "<null>") + "|";
    return true;
}
void *__cdecl StandFramework() { return gWorld.framework ? &gFakes->framework : nullptr; }

} // namespace

DIFF_TEST(sg_rtt_unregister_cheat, kUnregister)
{
    svcfx::AllocatorScope allocator;
    const shape::StandIn framework(0x14323f, &RZFramework, &StandFramework);
    const auto original = ctx.Original<void(__cdecl *)(const char *)>(kUnregister);
    unsigned unregistered = 0;
    for (int bits = 0; bits < 16; ++bits) {
        for (const uint8_t enabled : {uint8_t(0), uint8_t(1), uint8_t(0x80)}) {
            gWorld = {(bits & 1) != 0, (bits & 2) != 0, (bits & 4) != 0, (bits & 8) != 0, enabled};
            const char *const name = bits & 1 ? "rttManager" : "another";
            std::string logs[2];
            for (int side = 0; side < 2; ++side) {
                Fakes fakes;
                gFakes = &fakes;
                fakes.framework.slots[5] = reinterpret_cast<void *>(&GetSystemService);
                fakes.properties.slots[3] = reinterpret_cast<void *>(&GetPropertySet);
                fakes.set.slots[9] = reinterpret_cast<void *>(&GetPropertyValue);
                fakes.set.slots[10] = reinterpret_cast<void *>(&HasProperty);
                fakes.cheats.slots[5] = reinterpret_cast<void *>(&UnregisterCommand);
                gLog.clear();
                if (side == 0) original(name);
                else nTSSG::UnregisterCheatIfTestingEnabled(name);
                logs[side] = gLog + "refs " + std::to_string(fakes.properties.refs) + " " + std::to_string(fakes.cheats.refs);
            }
            ++ctx.cases;
            if (logs[0] != logs[1])
                ctx.Fail("case %d/%u:\n  original: %s\n  ours:     %s", bits, enabled, logs[0].c_str(), logs[1].c_str());
            if (logs[1].find("unregister rttManager") != std::string::npos) ++unregistered;
        }
    }
    if (unregistered != 2) ctx.Fail("the command was unregistered in %u cases, not 2", unregistered);
}
