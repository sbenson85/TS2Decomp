#pragma once
// The pagoda builders' settings world (lane 261116b; tests/world_roof_builders.cpp, tests/world_gable_roof_types.cpp):
// the service object's getter 0x14323f stood in on both sides (null, or a fake framework), the framework's slot 5
// handing out a fake settings property set (or nothing), and its slot 9 (read a float by name) logging the key (its
// text's hash, size, whether it is on the heap) and the Any it is given (the float type's vtable or not, the value's
// bits), then writing an answer (bits: NaNs of any payload, infinities, zeros, the defaults, negatives) or nothing.
// Releases (slot 2) are counted and logged. Every fake logs through the roof fixture's fixed log (no heap).
#include "world_roof_fixture.h"

#include "code_patch.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "gz/cGZAny.h"
#include "gz/cGZPropertySet.h"   // gzany::kFloat32VTable
#include "gz/cIGZPropertySet.h"  // GZServiceString
#include "rz/Singleton_20ddfb.h" // RZFramework

namespace {

struct PagodaCom {
    void **vt;
};
void *gPagodaFrameworkVT[8], *gPagodaSettingsVT[12];
PagodaCom gPagodaFramework{gPagodaFrameworkVT}, gPagodaSettings{gPagodaSettingsVT};

struct PagodaWorld {
    bool serviceNull = true; // the getter answers null
    bool handOut = false;    // slot 5 writes the settings object
    uint32_t slot5Result = 0;
    bool write[4] = {};      // per read (in order): the answer is stored
    uint32_t answer[4] = {}; // its bits
    uint32_t result[4] = {}; // slot 9's result
    int reads = 0;
    int releases = 0;
} gPagoda;

uint32_t PagodaHash(const char *s)
{
    uint32_t h = 2166136261u;
    for (; *s; ++s) h = (h ^ static_cast<uint8_t>(*s)) * 16777619u;
    return h;
}

void *StandPagodaService()
{
    Log(500, nullptr);
    return gPagoda.serviceNull ? nullptr : &gPagodaFramework;
}

uint32_t __fastcall PagodaFrameworkSlot5(PagodaCom *self, void *, uint32_t cls, uint32_t iid, void **out)
{
    Log(505, self == &gPagodaFramework ? nullptr : self, cls, iid);
    if (gPagoda.handOut) *out = &gPagodaSettings;
    return gPagoda.slot5Result;
}

uint32_t __fastcall PagodaSettingsRelease(PagodaCom *self, void *)
{
    Log(502, self == &gPagodaSettings ? nullptr : self, static_cast<uint32_t>(++gPagoda.releases));
    return static_cast<uint32_t>(gPagoda.releases);
}

uint32_t __fastcall PagodaSettingsGet(PagodaCom *self, void *, const GZServiceString *key, void *value)
{
    const bool heap = key->capacity() > 15;
    if (heap) svcfx::gAllocated.push_back(const_cast<char *>(key->c_str()));
    uint32_t vtable, bits;
    std::memcpy(&vtable, value, 4);
    std::memcpy(&bits, static_cast<uint8_t *>(value) + 4, 4);
    const bool floatType = vtpair::IsTable(vtable, gzany::kFloat32VTable);
    const int i = gPagoda.reads++ & 3;
    Log(509, self == &gPagodaSettings ? nullptr : self, PagodaHash(key->c_str()),
        static_cast<uint32_t>(key->size()) | (heap ? 0x10000u : 0u) | (floatType ? 0x20000u : 0u), bits,
        static_cast<uint32_t>(i));
    if (gPagoda.write[i]) std::memcpy(static_cast<uint8_t *>(value) + 4, &gPagoda.answer[i], 4);
    return gPagoda.result[i];
}

// A setting's answer as bits: the defaults, small and negative values, zeros, NaNs of any payload (quiet or
// signalling, either sign), infinities, huge and tiny values.
uint32_t PagodaAnswer(std::mt19937 &rng)
{
    static const float kNice[] = {1.0f, 3.0f, 0.5f, 2.0f, 0.25f, 1.5f, 4.0f, -1.0f, 0.75f, 6.0f};
    float f;
    switch (rng() % 12) {
    case 0: return 0x7fc00000u | (rng() & 0x803fffffu);                    // quiet NaN
    case 1: return 0x7f800001u | (rng() & 0x803ffffeu);                    // signalling NaN
    case 2: return (rng() & 0x80000000u) | 0x7f800000u;                    // infinity
    case 3: return rng() & 0x80000000u;                                    // zero
    case 4: return (rng() & 0x80000000u) | (rng() & 0x007fffffu);          // denormal
    case 5: return (rng() & 0x80000000u) | ((100 + rng() % 56) << 23) | (rng() & 0x7fffffu); // anything, wide exponent
    case 6: f = static_cast<float>(static_cast<int32_t>(rng() % 4000) - 2000) / 371.0f; break;
    default: f = kNice[rng() % 10]; break;
    }
    uint32_t bits;
    std::memcpy(&bits, &f, 4);
    return bits;
}

void DrawPagodaWorld(std::mt19937 &rng)
{
    gPagoda = PagodaWorld{};
    gPagoda.serviceNull = rng() % 8 == 0;
    gPagoda.handOut = rng() % 8 != 0;
    gPagoda.slot5Result = rng();
    for (int i = 0; i < 4; ++i) {
        gPagoda.write[i] = rng() % 5 != 0;
        gPagoda.answer[i] = PagodaAnswer(rng);
        gPagoda.result[i] = rng();
    }
}

// Opened once per test: the allocator service the keys' buffers come from, the getter stood in, the fakes' slots.
struct PagodaScope {
    svcfx::AllocatorScope allocator;
    shape::StandIn service{0x14323fu, &RZFramework, &StandPagodaService};
    PagodaScope()
    {
        gPagodaFrameworkVT[5] = reinterpret_cast<void *>(&PagodaFrameworkSlot5);
        gPagodaSettingsVT[2] = reinterpret_cast<void *>(&PagodaSettingsRelease);
        gPagodaSettingsVT[9] = reinterpret_cast<void *>(&PagodaSettingsGet);
        svcfx::gAllocated.reserve(16); // the fake's push_back must not grow on one side only
    }
};

} // namespace
