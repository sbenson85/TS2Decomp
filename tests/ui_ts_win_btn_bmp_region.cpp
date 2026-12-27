// Differential tests for the regions the mouse hits (src/gz/cGZRegion.h) and for single pixels as another format's
// (src/gz/BufferPixelFormat.h).
//
// Images are fakes with real pixels. Compared: the runs, the answers, the locks, and the blocks left.
#include "ui_ts_win_btn_bmp_fx.h"

#include "gz/BufferPixelFormat.h"

#include <cstdint>
#include <cstring>

using namespace hitfx;

DIFF_TEST(GZRegion_SetRect, 0x9cf240)
{
    CompareSeeded(ctx, 200, 3000, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            cGZRegion region = MakeRegion(rng);
            // Columns are 16-bit words; the rectangle's are not.
            const int32_t left = rng.Chance(10) ? int32_t(rng.Next()) : int32_t(rng.Below(20)) - 8;
            const int32_t top = int32_t(rng.Below(20)) - 8;
            const cGZRect rect{left, top, left + int32_t(rng.Below(12)) - 2, top + int32_t(rng.Below(12)) - 2};
            if (gSide) region.SetRect(rect);
            else ctx.Original<void(__thiscall *)(cGZRegion *, const cGZRect *)>(0x9cf240)(&region, &rect);
            LogRegion(region);
        }
        undofx::LogLeft(allocations);
    });
}

DIFF_TEST(GZRegion_SetSolidPixels, 0x9ced00)
{
    static FakeImage image;
    uint64_t some[4] = {}, none = 0;
    CompareSeeded(ctx, 1000, 6000, [&](Rng &rng) {
        static constexpr uint32_t kBits[] = {8, 16, 24, 32};
        const uint32_t depth = rng.Below(4);
        PlaceImage(rng, image, "image", 0, 4, kBits[depth], rng.Below(12), rng.Below(5));
        if (rng.Chance(3)) image.bits = 4; // none of those that have pixels here
        const difftest::AllocationCounter allocations;
        {
            cGZRegion region = MakeRegion(rng);
            if (gSide) region.SetSolidPixels(image.Buffer());
            else ctx.Original<void(__thiscall *)(cGZRegion *, cIGZBuffer *)>(0x9ced00)(&region, image.Buffer());
            Log("%u bits, colour %d, %d locks", image.bits, image.hasTransparent, image.locks);
            LogRegion(region);
            (region.IsEmpty() ? none : some[depth]) += image.hasTransparent;
        }
        undofx::LogLeft(allocations);
    });
    for (const uint64_t count : some) fuzz::RequireOccurred(ctx, "runs beside a transparent colour", count, 500);
    fuzz::RequireOccurred(ctx, "nothing solid", none, 300);
}

DIFF_TEST(GZRegion_SetUnion, 0x9ce3a0)
{
    uint64_t joined = 0;
    CompareSeeded(ctx, 1000, 6000, [&](Rng &rng) {
        const difftest::AllocationCounter allocations;
        {
            const cGZRegion first = MakeRegion(rng), second = MakeRegion(rng);
            cGZRegion region = MakeRegion(rng);
            if (gSide) {
                region.SetUnion(first, second);
            } else {
                ctx.Original<void(__thiscall *)(cGZRegion *, const cGZRegion *, const cGZRegion *)>(0x9ce3a0)(&region, &first,
                                                                                                             &second);
            }
            LogRegion(region);
            joined += region.mSpans.size() + 1 < first.mSpans.size() + second.mSpans.size();
        }
        undofx::LogLeft(allocations);
    });
    fuzz::RequireOccurred(ctx, "runs joined", joined, 1000);
}

DIFF_TEST(GZRegion_Contains, 0x9ce2f0)
{
    uint64_t inside = 0, missed = 0;
    CompareSeeded(ctx, 500, 4000, [&](Rng &rng) {
        const cGZRegion region = MakeRegion(rng);
        for (int n = 0; n < 12; ++n) {
            const int32_t y = int32_t(rng.Below(9)) - 2;
            const int32_t x = int32_t(rng.Below(24)) - 4 + (rng.Chance(5) ? 0x10000 : 0);
            const bool answer =
                gSide ? region.Contains(x, y)
                      : ctx.Original<bool(__thiscall *)(const cGZRegion *, int32_t, int32_t)>(0x9ce2f0)(&region, x, y);
            Log("%d %d: %d", x, y, answer);
            inside += answer;
            const PolygonSpan *const last = region.IsEmpty() ? nullptr : &region.mSpans.back();
            missed += last && last->y == y && last->x0 <= x && x < last->x1 && !answer;
        }
    });
    fuzz::RequireOccurred(ctx, "a point inside", inside, 2000);
    fuzz::RequireOccurred(ctx, "a point of the last run, not found", missed, 200);
}

DIFF_TEST(GZPixel_NativeFormatOf, 0x9cd7f0)
{
    static FakeImage image;
    CompareSeeded(ctx, 5, 200, [&](Rng &rng) {
        const uint32_t format = rng.Below(12);
        PlaceImage(rng, image, "image", 0, format, BitsOf(format), 1, 1);
        gzpixel::PixelFormatDesc made;
        std::memset(&made, 0xcd, sizeof(made));
        if (gSide) {
            made = gzpixel::NativeFormatOf(image.Buffer());
        } else if (ctx.Original<void *(__thiscall *)(void *, cIGZBuffer *)>(0x9cd7f0)(&made, image.Buffer()) != &made) {
            Log("answers something else"); // a constructor's answer, which the compiler hides on our side
        }
        Log("%s", Words(&made, 5).c_str());
    });
}

DIFF_TEST(GZPixel_ConvertPixel, 0x9cd850)
{
    CompareSeeded(ctx, 400, 1000, [&](Rng &rng) {
        // Any tables: a pixel is the sum of an entry of each.
        static gzpixel::PixelFormatConverter converter;
        for (auto &lane : converter.mTables) {
            for (uint32_t &entry : lane) entry = rng.Next() << 8 ^ rng.Next();
        }
        for (int n = 0; n < 4; ++n) {
            const uint32_t pixel = rng.Next() << 8 ^ rng.Next();
            Log("%08x: %08x", pixel,
                gSide ? gzpixel::ConvertPixel(converter, pixel)
                      : ctx.Original<uint32_t(__thiscall *)(const void *, uint32_t)>(0x9cd850)(&converter, pixel));
        }
    });
}
