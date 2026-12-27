#pragma once
// fakes: synthetic MadCow streams (random picture bits, ADPCM blocks) for tests/gz_madcow_codec.cpp and
// tests/gz_madcow_player.cpp. Nothing here comes from a movie: the codes are picked at random from the look-up tables the
// original builds (0xc60bb0), so every picture is a valid one.
#include "difftest.h"

#include <cstdint>
#include <cstring>
#include <random>
#include <vector>

namespace madstream {

// The original's statics.
inline constexpr uint32_t kNext = 0x11014e8, kWindow = 0x11014ec, kCount = 0x11014f0;
inline constexpr uint32_t kClamp = 0x11014f8, kFirst = 0x11015f8, kLong = 0x1101df8, kMiddle = 0x11021f8, kVector = 0x11025f8;
inline constexpr uint32_t kQuantiser = 0x11026f8, kBuilt = 0x11027f8, kInter = 0x11027fc;
inline constexpr uint32_t kLuma = 0x1102800, kChroma = 0x1102c00, kCoefficients = 0x1102e00;
inline constexpr uint32_t kBuildTables = 0xc60bb0;

using Rng = std::mt19937;
inline uint32_t Below(Rng &rng, uint32_t n) { return static_cast<uint32_t>(rng() % n); }

// Bits from the top of little-endian 16-bit words.
class BitWriter {
public:
    void Put(uint32_t value, uint32_t bits)
    {
        for (uint32_t i = bits; i-- != 0;) {
            if (mUsed % 16 == 0) mWords.push_back(0);
            mWords.back() |= static_cast<uint16_t>((value >> i & 1) << (15 - mUsed % 16));
            ++mUsed;
        }
    }
    // The words, with room for the decoder to look ahead.
    std::vector<uint16_t> Words() const
    {
        std::vector<uint16_t> words = mWords;
        words.insert(words.end(), 4, 0);
        return words;
    }

private:
    std::vector<uint16_t> mWords;
    uint32_t mUsed = 0;
};

class PictureWriter {
public:
    // Levels coded as they are go up to `mostLevel` of the 512 there are room for.
    PictureWriter(const difftest::Context &ctx, Rng &rng, uint32_t mostLevel) : mCtx(ctx), mRng(rng), mMostLevel(mostLevel)
    {
        ctx.Original<void(__cdecl *)()>(kBuildTables)();
    }

    // A block: a first coefficient, then up to `most` codes of all four kinds.
    void Block(BitWriter &bits, uint32_t most)
    {
        bits.Put(Below(mRng, 256), 8);
        const uint32_t *const first = Table(kFirst);
        uint32_t place = 1;
        for (uint32_t codes = Below(mRng, most + 1); codes != 0; --codes) {
            switch (Below(mRng, 5)) {
            case 0: { // a level and a run as they are
                const uint32_t run = Below(mRng, 8), level = Below(mRng, 2 * mMostLevel) - mMostLevel;
                if (place + run > 63) continue;
                bits.Put(1, 6);
                bits.Put(level & 0x3ff, 10);
                bits.Put(run, 6);
                place += run + 1;
                break;
            }
            case 1:
                Code(bits, Table(kMiddle), 6, place);
                break;
            case 2:
                Code(bits, Table(kLong), 9, place);
                break;
            default: {
                const uint32_t index = Below(mRng, 512);
                const uint32_t entry = first[index], length = entry & 0xff, run = entry >> 16 & 0x3f;
                if (length > 9 || place + run > 63) continue;
                bits.Put(index >> (9 - length), length);
                place += run + 1;
            }
            }
        }
        bits.Put(2, 2);
    }

    void Vector(BitWriter &bits, int32_t value) // -16 .. 16
    {
        if (value == 0)
            bits.Put(0, 1);
        else
            bits.Put(value > 0 ? 32 + value - 1 : 48 + value + 16, 6);
    }

    // A macroblock. A predicted one takes its vector from x0 .. x1 and y0 .. y1.
    void Macroblock(BitWriter &bits, bool inter, int32_t x0, int32_t x1, int32_t y0, int32_t y1, uint32_t most)
    {
        uint32_t predicted = 0;
        if (inter) {
            const uint32_t kind = Below(mRng, 4);
            if (kind == 0) {
                bits.Put(0, 2);
            } else {
                if (kind == 1) {
                    bits.Put(1, 1);
                    predicted = 0x3f;
                } else {
                    predicted = 0x40 | Below(mRng, 64); // the bit above the blocks' keeps the first two from being 0
                    bits.Put(predicted, 8);
                }
                Vector(bits, x0 + static_cast<int32_t>(Below(mRng, x1 - x0 + 1)));
                Vector(bits, y0 + static_cast<int32_t>(Below(mRng, y1 - y0 + 1)));
            }
        }
        for (uint32_t i = 0; i < 6; ++i) {
            if (predicted & 1u << i)
                Vector(bits, static_cast<int32_t>(Below(mRng, 33)) - 16);
            else
                Block(bits, Below(mRng, 4) == 0 ? 0 : most);
        }
    }

    // A picture whose vectors stay inside it.
    std::vector<uint16_t> Picture(uint32_t width, uint32_t height, bool inter, uint32_t most)
    {
        BitWriter bits;
        for (uint32_t y = 0; y < height; y += 16)
            for (uint32_t x = 0; x < width; x += 16)
                // One pixel short of the right edge: an odd vector reads the luma pixel after the block's last.
                Macroblock(bits, inter, x == 0 ? 0 : -16, x + 32 <= width ? 14 : 0, y == 0 ? 0 : -16, y + 32 <= height ? 16 : 0,
                           most);
        return bits.Words();
    }

private:
    const uint32_t *Table(uint32_t rva) const { return mCtx.image.At<const uint32_t>(rva); }

    // A code found behind `zeros` zeros by the 8 bits after them, if the ones picked begin one.
    void Code(BitWriter &bits, const uint32_t *table, uint32_t zeros, uint32_t &place)
    {
        const uint32_t index = Below(mRng, 256);
        const uint32_t entry = table[index], length = entry & 0xff, run = entry >> 16 & 0x3f;
        if (length == 0 || place + run > 63) return;
        bits.Put(0, zeros);
        bits.Put(index >> (8 - length), length);
        place += run + 1;
    }

    const difftest::Context &mCtx;
    Rng &mRng;
    uint32_t mMostLevel;
};

// `blocks` ADPCM blocks of one channel: any of the four predictors, any shift, `loud` ones with small shifts.
inline std::vector<uint8_t> AdpcmBlocks(Rng &rng, uint32_t blocks, bool loud)
{
    std::vector<uint8_t> data;
    for (uint32_t i = 0; i < blocks; ++i) {
        data.push_back(static_cast<uint8_t>(Below(rng, 4) << 4 | (loud ? Below(rng, 4) : Below(rng, 16))));
        for (uint32_t k = 0; k < 14; ++k) data.push_back(static_cast<uint8_t>(rng()));
    }
    return data;
}

} // namespace madstream
