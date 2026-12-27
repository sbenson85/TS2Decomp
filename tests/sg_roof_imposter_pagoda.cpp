// The lot imposter's pagoda roof shells (scenegraph row LT2a2d, src/sg/RoofImposterMeshPagoda.cpp): the free __cdecl
// writers 0x400880 hipped, 0x3ffe20 gable, 0x400350 half gable and the diagonal 0x3fbeb0 hipped, 0x3fb1b0 gable and
// 0x3fb7f0 half gable, the pagoda settings read through a fake cIGZFrameWork and property set (see RunPagoda), the
// original against ours (tests/sg_roof_imposter_fx.h).
#include "roof_type_code.h"
#include "sg_roof_imposter_fx.h"
#include "vt_pairs.h"

namespace sgroof {
namespace {

// ======== the pagodas ========

// The settings: the service object's getter 0x14323f stood in on both sides (null, or a fake framework), the
// framework's slot 5 handing out a fake settings property set (or not), whose slot 9 (read a float by name) logs the key
// (its text's hash, size, whether its buffer is on the heap) and the Any it is given (the float type's vtable or not,
// the value's bits) and then stores a drawn answer (or nothing); slot 2 Release is logged. The getter, slot 5 and slot
// 9 may throw (after their effect), Release never. operator new (the image's 0x824632 and its operator new[] 0x8252b1,
// ours) hands out the pool: the diagonals' type, then the heights buffer, then the curve buffer, each prefilled with
// 0xcd and compared after the run; their deletes are recorded.
constexpr uint32_t evService = 0x1e00, evFramework = 0x1e05, evSettingsGet = 0x1e09, evSettingsRelease = 0x1e02;

struct PagodaCom {
    void **vt;
};
void *gFrameworkVT[8], *gSettingsVT[12];
PagodaCom gFramework{gFrameworkVT}, gSettings{gSettingsVT};

struct SettingsDraw {
    unsigned service = 0; // 0 the getter answers null, 1 slot 5 hands out nothing, 2 slot 5 hands out the settings
    uint32_t slot5Result = 0;
    bool write[2] = {};
    uint32_t answer[2] = {}, result[2] = {};
    uint32_t reads = 0, releases = 0;
} gSettingsDraw;

uint32_t Who(const void *self) { return self == &gFramework ? 1u : self == &gSettings ? 2u : P(self); }

uint32_t KeyHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ static_cast<uint8_t>(*s)) * 16777619u;
    return h;
}

void *StandPagodaService()
{
    Ev(evService);
    Tick(300);
    return gSettingsDraw.service == 0 ? nullptr : &gFramework;
}
uint32_t __fastcall FrameworkSlot5(PagodaCom *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    Ev(evFramework), Ev(Who(self)), Ev(cls), Ev(iid), Ev(Who(*out));
    if (gSettingsDraw.service == 2) *out = &gSettings;
    Tick(305);
    return gSettingsDraw.slot5Result;
}
uint32_t __fastcall SettingsRelease(PagodaCom *self, void *)
{
    Ev(evSettingsRelease), Ev(Who(self));
    return ++gSettingsDraw.releases;
}
uint32_t __fastcall SettingsGet(PagodaCom *self, void *, const GZServiceString *key, void *value)
{
    const bool heap = key->capacity() > 15;
    if (heap) svcfx::gAllocated.push_back(const_cast<char *>(key->c_str()));
    uint32_t vtable, bits;
    std::memcpy(&vtable, value, 4);
    std::memcpy(&bits, static_cast<uint8_t *>(value) + 4, 4);
    const bool floatType = vtpair::IsTable(vtable, gzany::kFloat32VTable);
    const uint32_t i = gSettingsDraw.reads++ & 1;
    Ev(evSettingsGet), Ev(Who(self)), Ev(KeyHash(key->c_str()));
    Ev(uint32_t(key->size()) | (heap ? 0x10000u : 0u) | (floatType ? 0x20000u : 0u)), Ev(bits), Ev(i);
    if (gSettingsDraw.write[i]) std::memcpy(static_cast<uint8_t *>(value) + 4, &gSettingsDraw.answer[i], 4);
    Tick(309);
    return gSettingsDraw.result[i];
}

// A setting's answer as bits: the default, nice and negative values, zeros, NaNs of any payload, infinities, denormals,
// wide values. `nan`: it is a NaN.
uint32_t SettingAnswer(std::mt19937 &g, bool &nan)
{
    static const float kNice[] = {1.0f, 3.0f, 0.5f, 2.0f, 0.25f, 1.5f, 4.0f, -1.0f, 0.75f, 0.0f};
    nan = false;
    switch (g() % 12) {
    case 0: nan = true; return 0x7fc00000u | (g() & 0x803fffffu);
    case 1: nan = true; return 0x7f800001u | (g() & 0x803ffffeu);
    case 2: return (g() & 0x80000000u) | 0x7f800000u;
    case 3: return g() & 0x80000000u;
    case 4: return (g() & 0x80000000u) | (g() & 0x007fffffu);
    case 5: return (g() & 0x80000000u) | ((100 + g() % 56) << 23) | (g() & 0x7fffffu);
    case 6: return Bits(float(int32_t(g() % 4000) - 2000) / 371.0f);
    default: return Bits(kNice[g() % 10]);
    }
}

alignas(16) uint8_t gHeights[0x30]; // the heights buffer (6 or 11 floats)
alignas(16) uint8_t gCurve[0x18];   // the curve buffer (6 floats)

// The writers' shapes: the half gables' (the slope's axis, the high end's flag), the others' (the ridge's axis).
enum PagodaShapes : unsigned { kPagodaRidge, kPagodaHalf };

struct PagodaCase {
    const char *name;
    uint32_t rva;
    OursFn ours;
    bool diagonal;      // builds a diagonal roof type (its constructor stood in by the caller)
    PagodaShapes shapes;
    bool clamp;         // caps the pitch at 0.5 (the diagonal hipped)
    uint32_t throwSpan; // a drawn throw lands on one of the first throwSpan calls (a little past the longest run)
};

void PutWords(Blob &out, const uint8_t *block, uint32_t size)
{
    for (uint32_t off = 0; off < size; off += 4) {
        uint32_t w;
        std::memcpy(&w, block + off, 4);
        out.push_back(w);
    }
}

void RunPagoda(difftest::Context &ctx, const PagodaCase &c)
{
    Cells cells;
    svcfx::AllocatorScope allocator; // the keys' buffers
    shape::StandIn service{0x14323fu, &RZFramework, &StandPagodaService};
    shape::CodePatch newImage{0x824632u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch newArrayImage{0x8252b1u, reinterpret_cast<const void *>(&NewStub)};
    shape::CodePatch newOurs{reinterpret_cast<void *>(static_cast<void *(*)(size_t)>(&::operator new)),
                             reinterpret_cast<const void *>(&NewStub)};
    shape::DeleteRecorder deletes;
    deletes.Keep(&KeepType);
    deletes.Hook(&LogDelete);
    gThread = GetCurrentThreadId();
    svcfx::gAllocated.reserve(16); // the fake's push_back must not grow on one side only
    uint32_t shapes[4] = {}, throwsAt[11] = {}, unthrown = 0, completed = 0, flagClasses[3][3] = {}, wideCells = 0,
             cornerKinds[kKinds] = {}, pitchKinds[kKinds] = {}, limitPitches[3] = {}, services[3] = {}, nanAnswers = 0,
             unwritten = 0, clamps[3] = {}, nanPairs = 0;
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        Blob outcome[2];
        for (int side = 0; side < 2; ++side) {
            BeginSide();
            SetFaceSlots();
            gFrameworkVT[5] = reinterpret_cast<void *>(&FrameworkSlot5);
            gSettingsVT[2] = reinterpret_cast<void *>(&SettingsRelease);
            gSettingsVT[9] = reinterpret_cast<void *>(&SettingsGet);
            std::mt19937 g(seed * 2654435761u + c.rva);
            for (uint32_t off = 4; off < sizeof gRoofObject; off += 4) {
                const uint32_t w = uint32_t(g());
                std::memcpy(gRoofObject + off, &w, 4);
            }
            const uint32_t vt = P(gRoofObjectVT);
            std::memcpy(gRoofObject, &vt, 4);
            unsigned flags[4];
            for (unsigned i = 0; i < 4; ++i) gRoofObject[0x24 + i] = DrawFlag(g, flags[i]);
            const Kind pitchKind = Kind(g() % kKinds);
            const unsigned pitchClass = g() % 4;
            const float pitch = pitchClass == 0   ? Draw(g, pitchKind, 2.0f)
                                : pitchClass == 1 ? FloatOf(Bits(0.5f) + uint32_t(g() % 5) - 2u)
                                                  : Draw(g, kNice, 2.0f);
            PutFloat(gRoofObject, 0x28, pitch);
            const Kind cornerKind = Kind(g() % kKinds);
            bool pair = false;
            uint32_t countU = 0, countV = 0;
            if (c.diagonal) {
                for (uint32_t off = 0; off < kTypeSize; off += 4) {
                    const uint32_t w = uint32_t(g());
                    std::memcpy(gTypeDraw + off, &w, 4);
                }
                for (uint32_t i = 0; i < 8; ++i)
                    PutFloat(gTypeDraw, 0x50 + 4 * i, g() % 4 ? Draw(g, kNice, 40.0f) : Draw(g, cornerKind, 40.0f));
                countU = DrawCount(g), countV = DrawCount(g);
                std::memcpy(gTypeDraw + 0xd0, &countU, 4), std::memcpy(gTypeDraw + 0xd4, &countV, 4);
            } else {
                // The corners (as RunWriter's): on a nice grid, sometimes one of any kind or a NaN pair; the getters' type.
                float x0 = Draw(g, kNice, 40.0f), y0 = Draw(g, kNice, 40.0f);
                float x1 = Draw(g, kNice, 40.0f), y1 = Draw(g, kNice, 40.0f);
                if (g() % 3 == 0) {
                    float *const corners[4] = {&x0, &y0, &x1, &y1};
                    *corners[g() % 4] = Draw(g, cornerKind, 40.0f);
                }
                pair = g() % 10 == 0;
                if (pair) {
                    if (g() % 2) x0 = QuietOrSignallingNaN(g), x1 = QuietOrSignallingNaN(g);
                    else y0 = QuietOrSignallingNaN(g), y1 = QuietOrSignallingNaN(g);
                }
                PutFloat(gRoofObject, 0x08, x0), PutFloat(gRoofObject, 0x0c, y0);
                PutFloat(gRoofObject, 0x14, x1), PutFloat(gRoofObject, 0x18, y1);
                static const int32_t kTypes[8] = {1, 2, 3, 4, 5, 6, 0x12, 0};
                const unsigned typeClass = g() % 8;
                const int32_t type = typeClass < 7 ? kTypes[typeClass] : int32_t(g());
                std::memcpy(gRoofObject + 0x20, &type, 4);
                PutFloat(gRoofObject, 0x30, g() % 3 ? Draw(g, kNice, 2.0f) : Draw(g, cornerKind, 2.0f));
                PutFloat(gRoofObject, 0x34, g() % 3 ? Draw(g, kNice, 2.0f) : Draw(g, cornerKind, 2.0f));
            }
            // The settings.
            gSettingsDraw = SettingsDraw{};
            const unsigned serviceDraw = g() % 8;
            gSettingsDraw.service = serviceDraw == 0 ? 0 : serviceDraw == 1 ? 1 : 2;
            gSettingsDraw.slot5Result = uint32_t(g());
            bool nan[2];
            for (int i = 0; i < 2; ++i) {
                gSettingsDraw.write[i] = g() % 5 != 0;
                gSettingsDraw.answer[i] = SettingAnswer(g, nan[i]);
                gSettingsDraw.result[i] = uint32_t(g());
            }
            // The pool.
            std::memset(gType, 0xcd, sizeof gType), std::memset(gHeights, 0xcd, sizeof gHeights),
                std::memset(gCurve, 0xcd, sizeof gCurve);
            gPoolCount = 0, gPoolNext = 0;
            if (c.diagonal) gPool[gPoolCount++] = gType;
            gPool[gPoolCount++] = gHeights, gPool[gPoolCount++] = gCurve;
            gTypeVT[0] = nullptr;
            gTypeVT[1] = reinterpret_cast<void *>(&TypeAddRef);
            gTypeVT[2] = reinterpret_cast<void *>(&TypeRelease);
            gTypeRoofVT[0] = reinterpret_cast<void *>(&TypeCount<0>);
            gTypeRoofVT[1] = reinterpret_cast<void *>(&TypeCount<1>);
            svcfx::AddRange(gType, sizeof gType, 0x750000);
            svcfx::AddRange(gTypeVT, sizeof gTypeVT, 0x760000);
            svcfx::AddRange(gTypeRoofVT, sizeof gTypeRoofVT, 0x770000);
            svcfx::AddRange(gHeights, sizeof gHeights, 0x780000);
            svcfx::AddRange(gCurve, sizeof gCurve, 0x790000);
            Face *mesh = &gFaces[g() % 4];
            // A quarter of the drawn throws on the first ten calls (the type's, the settings' and the buffers' among
            // them), a quarter anywhere.
            const uint32_t throwDraw = g() % 4;
            gThrowAt = throwDraw == 0 ? 1 + g() % 10 : throwDraw == 1 ? 1 + g() % c.throwSpan : 0;
            gCalls = 0;
            ctx.Mark(side ? "ours" : "original");
            uint32_t thrown = 0;
            gArmed = true;
            deletes.Begin();
            try {
                if (side == 0) ctx.Original<WriterFn>(c.rva)(gRoofObject, reinterpret_cast<Mesh *>(mesh));
                else c.ours(reinterpret_cast<const Roof *>(gRoofObject), reinterpret_cast<Mesh *>(mesh));
            } catch (int e) {
                thrown = uint32_t(e);
            }
            deletes.End();
            gArmed = false;
            Blob out = svcfx::gEv;
            out.push_back(0xeeee), out.push_back(thrown), out.push_back(gCalls), out.push_back(gPoolNext);
            out.push_back(gSettingsDraw.reads), out.push_back(gSettingsDraw.releases);
            for (int i = 0; i < deletes.Count(); ++i) // the pool's deletes (which block, the size passed)
                for (uint32_t b = 0; b < gPoolCount; ++b)
                    if (deletes.At(i).block == gPool[b]) out.push_back(b), out.push_back(deletes.At(i).size);
            out.push_back(0xeeef);
            PutWords(out, gRoofObject + 4, sizeof gRoofObject - 4);
            if (c.diagonal) {
                for (uint32_t off = 0; off < kTypeSize; off += 4) { // the block as left (the two vtable words by name)
                    uint32_t w;
                    std::memcpy(&w, gType + off, 4);
                    out.push_back(off == 0 || off == 8 ? (w == P(gTypeVT) ? 1u : w == P(gTypeRoofVT) ? 2u : w) : w);
                }
            }
            PutWords(out, gHeights, sizeof gHeights);
            PutWords(out, gCurve, sizeof gCurve);
            svcfx::CaptureFakes(out);
            deletes.Release();
            outcome[side] = out;
            if (side == 0) {
                const bool axis = flags[1] != 0;
                if (c.shapes == kPagodaHalf) ++shapes[2 * axis + ((axis ? flags[3] : flags[2]) != 0)];
                else ++shapes[axis];
                for (unsigned i = 0; i < 3; ++i) ++flagClasses[i][flags[i + 1]];
                ++services[gSettingsDraw.service];
                if (gSettingsDraw.service == 2 && gSettingsDraw.reads == 2) {
                    for (int i = 0; i < 2; ++i) {
                        nanAnswers += gSettingsDraw.write[i] && nan[i];
                        unwritten += !gSettingsDraw.write[i];
                    }
                }
                if (gThrowAt) {
                    if (!thrown) ++unthrown;
                    else ++throwsAt[gThrowAt < 10 ? gThrowAt : 10];
                }
                completed += !thrown;
                if (c.diagonal) wideCells += (axis ? (c.shapes == kPagodaHalf ? countU : countV)
                                                   : (c.shapes == kPagodaHalf ? countV : countU)) >= 0x80000000u;
                ++cornerKinds[cornerKind];
                nanPairs += pair;
                if (pitchClass == 0) ++pitchKinds[pitchKind];
                if (pitchClass == 1) ++limitPitches[Bits(pitch) < Bits(0.5f) ? 0 : Bits(pitch) == Bits(0.5f) ? 1 : 2];
                ++clamps[std::isnan(pitch) ? 2 : pitch + pitch > 1.0f ? 1 : 0];
            }
        }
        ++ctx.cases;
        if (!svcfx::Same(ctx, outcome[0], outcome[1], c.name, seed)) return;
    }
    const unsigned shapeCount = c.shapes == kPagodaHalf ? 4 : 2;
    for (unsigned s = 0; s < shapeCount; ++s)
        if (shapes[s] < 40) ctx.Fail("path: shape %u hit %u times (under 40)", s, shapes[s]);
    for (unsigned i = 0; i < 3; ++i)
        for (unsigned v = 0; v < 3; ++v)
            if (flagClasses[i][v] < 40)
                ctx.Fail("path: flag byte +0x%x class %u hit %u times (under 40)", 0x25 + i, v, flagClasses[i][v]);
    static const char *const kServiceNames[3] = {"no service", "no settings handed out", "the settings"};
    for (unsigned i = 0; i < 3; ++i)
        if (services[i] < 40) ctx.Fail("path: %s %u times (under 40)", kServiceNames[i], services[i]);
    if (nanAnswers < 40) ctx.Fail("path: a NaN setting read %u times (under 40)", nanAnswers);
    if (unwritten < 40) ctx.Fail("path: a setting left unwritten %u times (under 40)", unwritten);
    // Each of the first nine calls (the type's, the settings', the buffers', the first positions).
    for (unsigned i = 1; i < 10; ++i)
        if (throwsAt[i] < 20) ctx.Fail("path: a throw at call %u %u times (under 20)", i, throwsAt[i]);
    if (throwsAt[10] < 40) ctx.Fail("path: a throw at call 10 or later %u times (under 40)", throwsAt[10]);
    if (unthrown < 40) ctx.Fail("path: a drawn throw not reached %u times (under 40)", unthrown);
    if (completed < 40) ctx.Fail("path: runs to the end %u (under 40)", completed);
    if (c.diagonal && wideCells < 40) ctx.Fail("path: cells at or over 2^31 %u times (under 40)", wideCells);
    if (!c.diagonal && nanPairs < 40) ctx.Fail("path: two different NaN corners hit %u times (under 40)", nanPairs);
    for (unsigned k = 0; k < kKinds; ++k) {
        if (cornerKinds[k] < 40) ctx.Fail("path: a corner %s hit %u times (under 40)", kKindNames[k], cornerKinds[k]);
        if (pitchKinds[k] < 40) ctx.Fail("path: the pitch %s hit %u times (under 40)", kKindNames[k], pitchKinds[k]);
    }
    static const char *const kLimitNames[3] = {"under", "at", "over"};
    for (unsigned i = 0; i < 3; ++i)
        if (limitPitches[i] < 40) ctx.Fail("path: the pitch just %s 0.5 hit %u times (under 40)", kLimitNames[i], limitPitches[i]);
    static const char *const kClampNames[3] = {"twice the pitch at most 1", "twice the pitch over 1", "a NaN pitch"};
    if (c.clamp)
        for (unsigned i = 0; i < 3; ++i)
            if (clamps[i] < 40) ctx.Fail("path: %s %u times (under 40)", kClampNames[i], clamps[i]);
}

} // namespace
} // namespace sgroof

DIFF_TEST(ImposterRoof_DrawPagodaHipped, 0x400880)
{
    static const sgroof::PagodaCase kCase = {"imposter pagoda hipped", 0x400880, &nTSSG::ImposterRoof::DrawPagodaHipped,
                                             false, sgroof::kPagodaRidge, false, 250};
    sgroof::RunPagoda(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawPagodaGable, 0x3ffe20)
{
    static const sgroof::PagodaCase kCase = {"imposter pagoda gable", 0x3ffe20, &nTSSG::ImposterRoof::DrawPagodaGable,
                                             false, sgroof::kPagodaRidge, false, 150};
    sgroof::RunPagoda(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawPagodaHalfGable, 0x400350)
{
    static const sgroof::PagodaCase kCase = {"imposter pagoda half gable", 0x400350,
                                             &nTSSG::ImposterRoof::DrawPagodaHalfGable, false, sgroof::kPagodaHalf, false, 145};
    sgroof::RunPagoda(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawDiagPagodaHipped, 0x3fbeb0)
{
    shape::StandIn ctor(0x7f4b40, roofcode::Of(ts2code_DiagonalHippedCtor), &sgroof::StandTypeCtor);
    static const sgroof::PagodaCase kCase = {"imposter diagonal pagoda hipped", 0x3fbeb0,
                                             &nTSSG::ImposterRoof::DrawDiagPagodaHipped, true, sgroof::kPagodaRidge, true, 250};
    sgroof::RunPagoda(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawDiagPagodaGable, 0x3fb1b0)
{
    shape::StandIn ctor(0x7f47b0, roofcode::Of(ts2code_DiagonalGableCtor), &sgroof::StandTypeCtor);
    static const sgroof::PagodaCase kCase = {"imposter diagonal pagoda gable", 0x3fb1b0,
                                             &nTSSG::ImposterRoof::DrawDiagPagodaGable, true, sgroof::kPagodaRidge, false, 150};
    sgroof::RunPagoda(ctx, kCase);
}

DIFF_TEST(ImposterRoof_DrawDiagPagodaHalfGable, 0x3fb7f0)
{
    shape::StandIn ctor(0x7f4950, roofcode::Of(ts2code_DiagonalHalfGableCtor), &sgroof::StandTypeCtor);
    static const sgroof::PagodaCase kCase = {"imposter diagonal pagoda half gable", 0x3fb7f0,
                                             &nTSSG::ImposterRoof::DrawDiagPagodaHalfGable, true, sgroof::kPagodaHalf, false, 130};
    sgroof::RunPagoda(ctx, kCase);
}
