// Differential test of the legacy script writer's property visitor 0x86e7aa (lane 261218zs):
// src/gz/cGZLegacyScriptWriterCommon.size.cpp (WriteWindowPropertyVisitor).
//
// LegacyScriptWriter_PropertyVisitor: 6000 seeds calling original 0x86e7aa then ours with a recording fake of
// cIGZVariant (slots 3 GetType, 56 GetValString, 68..88 As*Ref) and an unused window pointer. Covers property ids
// below, at, inside, and above 0x03000000..0x0300ffff; every handled variant tag (1..11, 0x800c, 0x800e) plus
// unhandled tags (0, 12, 0x800b, 0x800d, 0x800f, 0xffffffff); signed/unsigned edges, 64-bit values, finite float32 and
// float64 values, and XML-special strings (with GetValString returning both true and false). Compared: return value,
// script text (empty or prefilled), and exact fake call log (including GetValString flags/separator and As*Ref slot).
#include "code_patch.h"
#include "difftest.h"
#include "drawfx.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz/cGZLegacyControl.h"
#include "gz/cGZLegacyScriptWriter.h"
#include "gz/cIGZString.h"
#include "rz/cIGZVariant.h"

#include <array>
#include <cstdint>
#include <cstring>
#include <random>
#include <string>

namespace legacy_script_visitor_test {

using drawfx::Ret;
using drawfx::Slot;
using svcfx::Blob;

// cIGZVariant slots exercised by 0x86e7aa: 3 GetType, 56 GetValString(text, flags, sep), 68..88 As*Ref.
constexpr std::array<Slot, 90> MakeVariantSlots()
{
    std::array<Slot, 90> slots{};
    for (Slot &s : slots) s = {0, Ret::Int, true, "", ""};
    slots[3] = {0, Ret::Int, true, "GetType", ""};
    slots[56] = {3, Ret::Int, true, "GetValString", "aub"};
    slots[68] = {0, Ret::Int, true, "AsBoolRef", ""};
    slots[70] = {0, Ret::Int, true, "AsUint8Ref", ""};
    slots[72] = {0, Ret::Int, true, "AsSint8Ref", ""};
    slots[74] = {0, Ret::Int, true, "AsUint16Ref", ""};
    slots[76] = {0, Ret::Int, true, "AsSint16Ref", ""};
    slots[78] = {0, Ret::Int, true, "AsUint32Ref", ""};
    slots[80] = {0, Ret::Int, true, "AsSint32Ref", ""};
    slots[82] = {0, Ret::Int, true, "AsUint64Ref", ""};
    slots[84] = {0, Ret::Int, true, "AsSint64Ref", ""};
    slots[86] = {0, Ret::Int, true, "AsFloat32Ref", ""};
    slots[88] = {0, Ret::Int, true, "AsFloat64Ref", ""};
    return slots;
}
constexpr std::array<Slot, 90> kVariantSlots = MakeVariantSlots();
constexpr drawfx::Iface kVariantFace{"cIGZVariant", 90, kVariantSlots.data(), false, drawfx::kTestTable};

std::mt19937 gRng;
uint32_t Draw(uint32_t n) { return uint32_t(gRng() % n); }

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void PushText(Blob &b, const std::string &s)
{
    b.push_back(uint32_t(s.size()));
    for (char c : s) b.push_back(uint8_t(c));
}

drawfx::Fake gVariant;
alignas(8) uint8_t gPayload[8];
const char *gStringValue = "";
bool gStringResult = true;

uint32_t ReturnPayload(drawfx::Fake &, const uint32_t *) { return drawfx::P(gPayload); }

uint32_t HandleGetValString(drawfx::Fake &, const uint32_t *a)
{
    auto *const dest = reinterpret_cast<cIGZString *>(uintptr_t(a[0]));
    if (gStringValue) dest->FromChar(gStringValue);
    return gStringResult ? 1u : 0u;
}

uint32_t DrawPropertyId()
{
    switch (Draw(12)) {
    case 0: return 0x02ffffffu;
    case 1: return 0x03010000u;
    case 2: return Draw(2) ? 0u : 0xffffffffu;
    case 3: return 0x03000000u;
    case 4: return 0x0300ffffu;
    default: return 0x03000000u | (uint32_t(gRng()) & 0xffffu);
    }
}

uint32_t DrawVariantTag()
{
    static constexpr uint32_t kTags[] = {
        1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 0x800cu, 0x800eu,
        0, 12, 0x800bu, 0x800du, 0x800fu, 0x8000u, 0xffffffffu,
    };
    return kTags[Draw(uint32_t(std::size(kTags)))];
}

void FillPayload(uint32_t tag)
{
    for (uint8_t &b : gPayload) b = uint8_t(gRng());
    if (tag == 10) {
        // Finite float32 values: avoids VC7.1 vs UCRT NaN/Inf text differences while exercising signs and magnitudes.
        static constexpr float kEdges[] = {0.0f, -0.0f, 1.0f, -1.0f, 0.25f, -123.5f, 65535.75f, -999999.125f};
        float v = Draw(3) ? static_cast<float>(int32_t(Draw(200001)) - 100000) / 16.0f
                          : kEdges[Draw(uint32_t(std::size(kEdges)))];
        std::memcpy(gPayload, &v, sizeof v);
    } else if (tag == 11) {
        static constexpr double kEdges[] = {0.0, -0.0, 1.0, -1.0, 0.125, -987654.321, 1e9, -1e9};
        double v = Draw(3) ? static_cast<double>(int32_t(Draw(2000001)) - 1000000) / 64.0
                           : kEdges[Draw(uint32_t(std::size(kEdges)))];
        std::memcpy(gPayload, &v, sizeof v);
    } else if (tag == 1 || tag == 6 || tag == 7) {
        // Include negative 32-bit values and non-boolean high bytes so bool's 32-bit %d vs uint32's %u are exercised.
        if (!Draw(4)) {
            static constexpr uint32_t kEdges[] = {0u, 1u, 0x80000000u, 0xffffffffu, 0x12345600u};
            uint32_t v = kEdges[Draw(uint32_t(std::size(kEdges)))];
            std::memcpy(gPayload, &v, sizeof v);
        }
    } else if (tag == 8 || tag == 9) {
        if (!Draw(4)) {
            static constexpr uint64_t kEdges[] = {0ull, 1ull, 0x8000000000000000ull, 0xffffffffffffffffull,
                                                  0x0123456789abcdefull};
            uint64_t v = kEdges[Draw(uint32_t(std::size(kEdges)))];
            std::memcpy(gPayload, &v, sizeof v);
        }
    }
}

const char *DrawStringValue()
{
    static constexpr const char *const kTexts[] = {
        nullptr, "", "ok", "A string longer than the small string buffer holds", "a&b <c> 'd' \"e\"", "1 2 3",
    };
    return kTexts[Draw(uint32_t(std::size(kTexts)))];
}

using VisitorFn = bool(__cdecl *)(ifaces::cIGZWin *, uint32_t, cIGZVariant *, cRZString *);

DIFF_TEST(LegacyScriptWriter_PropertyVisitor, 0x86e7aa)
{
    svcfx::Globals globals;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, shape::CodeOf(&GameNew));
    shape::CodePatch gameDelete(0x824624, shape::CodeOf(&GameDelete));

    for (uint32_t seed = 1; seed <= 6000; ++seed) {
        drawfx::Log logs[2];
        Blob results[2];
        for (int side = 0; side < 2; ++side) {
            drawfx::ResetAll();
            gRng.seed(seed);
            const uint32_t id = DrawPropertyId();
            const uint32_t tag = DrawVariantTag();
            FillPayload(tag);
            gStringValue = DrawStringValue();
            gStringResult = Draw(3) != 0;

            gVariant.Reset<kVariantFace>(700);
            gVariant.Returns(3, tag);
            gVariant.On(56, &HandleGetValString);
            for (unsigned slot = 68; slot <= 88; slot += 2) gVariant.On(slot, &ReturnPayload);

            LegacyText out;
            out.mText.FromChar(Draw(2) ? "" : "<LEGACY clsid=GZWin ");

            auto *const variant = reinterpret_cast<cIGZVariant *>(&gVariant);
            bool answer;
            if (side)
                answer = WriteWindowPropertyVisitor(nullptr, id, variant, &out.mText);
            else
                answer = ctx.Original<VisitorFn>(0x86e7aa)(nullptr, id, variant, &out.mText);

            results[side].push_back(answer ? 1u : 0u);
            PushText(results[side], out.mText.mString);
            logs[side] = drawfx::gLog;
        }
        if (!svcfx::Same(ctx, results[0], results[1], "LegacyScriptWriter_PropertyVisitor", seed)) break;
        if (!drawfx::Same(ctx, logs[0], logs[1], "LegacyScriptWriter_PropertyVisitor log", seed)) break;
    }
}

} // namespace legacy_script_visitor_test
