// Differential test for folded shared_vf_* bodies shared with cTSAudioAmbienceSceneCache / Partition:
//   - 0x237da7 (shared_vf_237da7: QueryInterface accepting cIGZUnknown = 1 only)
//   - 0x244060 (shared_vf_244060: Release decrementing +0x04 and calling slot 12 deleting dtor on zero)
#include "audio/cTSAudioAmbienceSceneCache.h"
#include "audio/cTSAudioAmbienceScenePartition.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/original.h"
#include "ts_services_fixture.h"

#include <cstdint>
#include <cstring>

DIFF_TEST(AudioAmbienceScene_FoldedSlots, 0x237da7)
{
    svcfx::AllocatorScope allocator;

    // 0x237da7: QueryInterface for IID 1 (succeeds, writes this, calls AddRef) vs non-1 (fails, leaves out untouched).
    {
        void *memO = ::operator new(cTSAudioAmbienceSceneCache::kSize);
        std::memset(memO, 0x5A, cTSAudioAmbienceSceneCache::kSize);
        auto *orig = OriginalFunction<cITSAudioAmbienceSceneCache *(__thiscall *)(void *), 0x23e694>()(memO);
        auto *ours = new cTSAudioAmbienceSceneCache;

        for (uint32_t iid : {0u, 1u, 0xdeadbeefu}) {
            void *pO = reinterpret_cast<void *>(0x44444444u);
            void *pU = reinterpret_cast<void *>(0x44444444u);
            const bool rO = OriginalFunction<bool(__thiscall *)(void *, uint32_t, void **), 0x237da7>()(orig, iid, &pO);
            const bool rU = ours->QueryInterface(iid, &pU);
            if (rO != rU || (rO && (pO != orig || pU != ours)) || (!rO && pO != pU)) {
                ctx.Fail("0x237da7 QI(0x%x) mismatch (%d vs %d)", iid, rO, rU);
                return;
            }
        }
        orig->Release();
        ours->Release();
    }

    // 0x244060: Release on cTSAudioAmbienceScenePartition (decrements +0x04; calls slot 12 deleting dtor at 0).
    {
        const nGZCompGeom::Vec3 center{1.0f, 2.0f, 3.0f};
        void *memO = ::operator new(cTSAudioAmbienceScenePartition::kSize);
        std::memset(memO, 0xA5, cTSAudioAmbienceScenePartition::kSize);
        auto *orig = OriginalFunction<cITSAudioAmbienceScenePartition *(__thiscall *)(void *, const nGZCompGeom::Vec3 *,
                                                                                      float),
                                      0x243d65>()(memO, &center, 4.0f);
        auto *ours = new cTSAudioAmbienceScenePartition(&center, 4.0f);

        orig->AddRef();
        orig->AddRef();
        ours->AddRef();
        ours->AddRef();

        const uint32_t r1O = OriginalFunction<uint32_t(__thiscall *)(void *), 0x244060>()(orig);
        const uint32_t r1U = ours->Release();
        if (r1O != r1U || r1O != 1u) {
            ctx.Fail("0x244060 first Release mismatch (%u vs %u)", r1O, r1U);
            return;
        }

        bool freedO = false, freedU = false;
        uint32_t r2O = 99, r2U = 99;
        {
            difftest::FreeRecorder rec;
            r2O = OriginalFunction<uint32_t(__thiscall *)(void *), 0x244060>()(orig);
            rec.Stop();
            freedO = rec.Freed(orig);
        }
        {
            difftest::FreeRecorder rec;
            r2U = ours->Release();
            rec.Stop();
            freedU = rec.Freed(ours);
        }
        if (r2O != r2U || r2O != 0u || freedO != freedU || !freedU) {
            ctx.Fail("0x244060 final Release mismatch (%u/%d vs %u/%d)", r2O, freedO, r2U, freedU);
            return;
        }
    }
}
