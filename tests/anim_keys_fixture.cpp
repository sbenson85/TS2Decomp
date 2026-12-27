// animfx self-check (lane 261116l): the synthetic key images agree with src/sg/AnimKeyImage.h, and real ANIM
// resources from local/game parse with the header layout. Runs no original code; the rva names the reader whose layout
// both describe (cAnimResourceConst::ReadImage). SKIPs the real-resource half without a game copy.
#include "animfx.h"
#include "difftest.h"
#include "sg/AnimKeyImage.h"

#include <cstdio>
#include <cstring>

namespace img = nGZSceneDBAnim::image;

DIFF_TEST(anim_keys_fixture, 0xa16630)
{
    // ---- synthetic: every builder against the header's structs ----
    for (uint32_t seed = 1; seed <= 64; ++seed) {
        animfx::Image image;
        animfx::Rng rng(seed * 0x2545f491u);

        animfx::V3Spec s3 = animfx::RandomV3(rng);
        if (seed == 1) s3.keyCounts = {0, 1, 5};
        const auto *e3 = reinterpret_cast<const img::ElementV3 *>(animfx::BuildV3(image, s3, rng));
        ++ctx.cases;
        if (e3->recordIndex != s3.recordIndex || e3->nameLength != s3.name.size() || e3->name2Length != s3.name2.size() ||
            e3->name3Length != s3.name3.size() || e3->duration != s3.duration || e3->flags != s3.flags ||
            e3->componentCount != s3.keyCounts.size() || std::strcmp(e3->name, s3.name.c_str()) != 0 ||
            std::strcmp(e3->name3, s3.name3.c_str()) != 0)
            ctx.Fail("seed %u: v3 element fields disagree with ElementV3", seed);
        for (size_t c = 0; c < s3.keyCounts.size(); ++c) {
            if (e3->components[c].desc != s3.keyCounts[c]) ctx.Fail("seed %u: v3 component %zu count", seed, c);
            const auto *keys = static_cast<const img::KeyV3 *>(e3->components[c].keys);
            const std::vector<float> times = animfx::QueryTimes(reinterpret_cast<const uint8_t *>(e3), uint32_t(c));
            if (times.size() != 5 + (s3.keyCounts[c] ? 2 * s3.keyCounts[c] - 1 : 0))
                ctx.Fail("seed %u: QueryTimes size %zu for %u keys", seed, times.size(), s3.keyCounts[c]);
            for (uint32_t k = 0; k + 1 < s3.keyCounts[c] && !s3.edgeTimes; ++k)
                if (!(keys[k].time <= keys[k + 1].time)) ctx.Fail("seed %u: v3 key times not ascending", seed);
        }

        animfx::V4Spec s4;
        s4.base = animfx::RandomV3(rng);
        s4.comps = {{0, 0}, {1, 1}, {uint16_t(2 + rng.Below(20)), 2}};
        const auto *e4 = reinterpret_cast<const img::ElementV3 *>(animfx::BuildV4(image, s4, rng));
        ++ctx.cases;
        for (size_t c = 0; c < s4.comps.size(); ++c) {
            const uint32_t d = e4->components[c].desc;
            if ((d & 0xffff) != s4.comps[c].count || img::KeyBytesV4(d >> 16 & 3) != 4u + 2u * s4.comps[c].sizeIndex)
                ctx.Fail("seed %u: v4 component %zu desc %08x", seed, c, d);
        }

        animfx::V6Spec s6 = animfx::RandomV6(rng);
        const auto *e6 = reinterpret_cast<const img::ElementV6 *>(animfx::BuildV6(image, s6, rng));
        ++ctx.cases;
        const uint32_t f = e6->flags;
        if ((f & 0x7fff) != s6.duration || (f >> 15 & 1) != s6.bit15 || (f >> 16 & 1) != s6.bit16 ||
            (f >> 17 & 0x1f) != s6.vf16Index || (f >> 22 & 7) != s6.vf15Index || (f >> 25 & 0xf) != s6.vf24Value ||
            (f >> 29) != s6.comps.size() || std::strcmp(e6->name, s6.name.c_str()) != 0)
            ctx.Fail("seed %u: v6 flags %08x disagree with the spec", seed, f);
        for (size_t c = 0; c < s6.comps.size(); ++c) {
            const uint32_t d = e6->components[c].desc;
            if ((d & 0xffff) != s6.comps[c].count || (d >> 16 & 0x1f) != s6.comps[c].type ||
                (d >> 21 & 1) != s6.comps[c].bit21)
                ctx.Fail("seed %u: v6 component %zu desc %08x", seed, c, d);
        }
        for (uint32_t t = 0; t < 0x20; ++t)
            if (animfx::V6KeyBytes(t) != img::KeyBytesV6(t)) ctx.Fail("key type %u: fixture and header sizes differ", t);
    }

    // ---- real resources: the header of each image ----
    const std::vector<animfx::AnimBlob> anims = animfx::GameAnims(400);
    if (anims.empty()) {
        std::printf("  SKIP anim_keys_fixture real resources: no game copy (local/game) or no ANIM found\n");
        return;
    }
    size_t perVersion[8] = {};
    for (const animfx::AnimBlob &a : anims) {
        ++ctx.cases;
        if (a.image.size() < sizeof(img::Header)) {
            ctx.Fail("ANIM image of %zu bytes is shorter than the header", a.image.size());
            continue;
        }
        img::Header h;
        std::memcpy(&h, a.image.data(), sizeof(h));
        const uint32_t version = h.version ? h.version : a.version;
        if (version < 3 || version > 7) ctx.Fail("ANIM version %u (block %u) out of range", h.version, a.version);
        else ++perVersion[version];
        const size_t strings = sizeof(img::Header) + (h.flags >> 24) + 1 + h.nameLength + 1;
        const size_t records = ((strings + 3) & ~size_t(3)) + size_t(h.channelCount) * sizeof(img::ChannelRecord);
        if (records > a.image.size())
            ctx.Fail("ANIM v%u: %u channel records past the image end (%zu > %zu)", version, h.channelCount, records,
                     a.image.size());
    }
    std::printf("  anim_keys_fixture: %zu ANIM images, v6 %zu, v7 %zu, other %zu\n", anims.size(), perVersion[6],
                perVersion[7], perVersion[3] + perVersion[4] + perVersion[5]);
}
