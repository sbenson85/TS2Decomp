#pragma once
// The variable length codes and orders of FSH's "GM" images, for the encoder (GimexFshGmEncode.size.cpp) and the decoder
// (GimexFshGm.size.cpp). They are MPEG's: the video standard's (ISO/IEC 13818-2, annex B; most are in MPEG-1's 11172-2 too) tables
// B-1 (address increments), B-2 to B-4 (macroblock types), B-12 and B-13 (DC sizes), B-14 and B-15 (runs and levels), with its zigzag
// scan and default intra quantiser matrix.
//
// A code is written most significant bit first. The encoder looks codes up by symbol; the decoder peeks a window of the next
// bits and looks the symbol up by its value, in tables made here from the same codes. The original holds both sets of tables
// (0x105d74c..0x105de90 and 0x105e1f8..0x105e630); a window's table there leaves out the windows other tables cover.
#include <array>
#include <cstddef>
#include <cstdint>

namespace gimex {
namespace fsh {
namespace gm {

// ---- codes by symbol ----
struct PrefixCode {
    uint16_t code;
    int8_t bits; // 0: the symbol has no code
};
static_assert(sizeof(PrefixCode) == 4);

// The size in bits of a DC difference (B-12, luma; B-13, chroma).
inline constexpr PrefixCode kLumaDcCodes[12] = {{0b100, 3},      {0b00, 2},        {0b01, 2},         {0b101, 3},
                                                {0b110, 3},      {0b1110, 4},      {0b11110, 5},      {0b111110, 6},
                                                {0b1111110, 7},  {0b11111110, 8},  {0b111111110, 9},  {0b111111111, 9}};
inline constexpr PrefixCode kChromaDcCodes[12] = {{0b00, 2},       {0b01, 2},        {0b10, 2},         {0b110, 3},
                                                  {0b1110, 4},     {0b11110, 5},     {0b111110, 6},     {0b1111110, 7},
                                                  {0b11111110, 8}, {0b111111110, 9}, {0b1111111110, 10}, {0b1111111111, 10}};

// The macroblock address increment (B-1).
inline constexpr PrefixCode kAddressIncrementCodes[34] = {
    {},       {1, 1},   {3, 3},   {2, 3},   {3, 4},   {2, 4},   {3, 5},   {2, 5},   {7, 7},   {6, 7},   {11, 8},  {10, 8},
    {9, 8},   {8, 8},   {7, 8},   {6, 8},   {23, 10}, {22, 10}, {21, 10}, {20, 10}, {19, 10}, {18, 10}, {35, 11}, {34, 11},
    {33, 11}, {32, 11}, {31, 11}, {30, 11}, {29, 11}, {28, 11}, {27, 11}, {26, 11}, {25, 11}, {24, 11}};

// The macroblock type, by picture type (B-2 to B-4: intra, predicted, bidirectional). GM writes intra pictures only.
enum MacroblockFlag : int32_t {
    kMacroblockIntra = 1,
    kMacroblockPattern = 2,
    kMacroblockBackward = 4,
    kMacroblockForward = 8,
    kMacroblockQuantiser = 0x10,
};
enum PictureType : int32_t { kPictureIntra = 1, kPicturePredicted = 2, kPictureBidirectional = 3 };
struct MacroblockTypeCode {
    PictureType picture;
    int32_t flags;
    PrefixCode code;
};
inline constexpr MacroblockTypeCode kMacroblockTypeCodes[] = {
    {kPictureIntra, kMacroblockIntra, {1, 1}},
    {kPictureIntra, kMacroblockQuantiser | kMacroblockIntra, {1, 2}},
    {kPicturePredicted, kMacroblockForward | kMacroblockPattern, {1, 1}},
    {kPicturePredicted, kMacroblockPattern, {1, 2}},
    {kPicturePredicted, kMacroblockForward, {1, 3}},
    {kPicturePredicted, kMacroblockIntra, {3, 5}},
    {kPicturePredicted, kMacroblockQuantiser | kMacroblockForward | kMacroblockPattern, {2, 5}},
    {kPicturePredicted, kMacroblockQuantiser | kMacroblockPattern, {1, 5}},
    {kPicturePredicted, kMacroblockQuantiser | kMacroblockIntra, {1, 6}},
    {kPictureBidirectional, kMacroblockForward | kMacroblockBackward, {2, 2}},
    {kPictureBidirectional, kMacroblockForward | kMacroblockBackward | kMacroblockPattern, {3, 2}},
    {kPictureBidirectional, kMacroblockBackward, {2, 3}},
    {kPictureBidirectional, kMacroblockBackward | kMacroblockPattern, {3, 3}},
    {kPictureBidirectional, kMacroblockForward, {2, 4}},
    {kPictureBidirectional, kMacroblockForward | kMacroblockPattern, {3, 4}},
    {kPictureBidirectional, kMacroblockIntra, {3, 5}},
    {kPictureBidirectional, kMacroblockQuantiser | kMacroblockForward | kMacroblockBackward | kMacroblockPattern, {2, 5}},
    {kPictureBidirectional, kMacroblockQuantiser | kMacroblockForward | kMacroblockPattern, {3, 6}},
    {kPictureBidirectional, kMacroblockQuantiser | kMacroblockBackward | kMacroblockPattern, {2, 6}},
    {kPictureBidirectional, kMacroblockQuantiser | kMacroblockIntra, {1, 6}},
};

// ---- runs of zeros and the level after them ----
struct RunLevelCode {
    int8_t run;
    int8_t level; // the magnitude; a sign bit follows the code
    uint8_t code;
    int8_t bits;
};
// Runs that stand for something else: the end of the block, and a pair written out because it has no code.
inline constexpr int8_t kEndOfBlock = 0x40;
inline constexpr int8_t kEscape = 0x41;

// The usual codes (B-14).
inline constexpr RunLevelCode kRunLevelCodes[] = {
    {kEndOfBlock, 0, 2, 2}, {kEscape, 0, 1, 6},
    {0, 1, 3, 2}, {0, 2, 4, 4}, {0, 3, 5, 5}, {0, 4, 6, 7}, {0, 5, 38, 8}, {0, 6, 33, 8}, {0, 7, 10, 10}, {0, 8, 29, 12},
    {0, 9, 24, 12}, {0, 10, 19, 12}, {0, 11, 16, 12}, {0, 12, 26, 13}, {0, 13, 25, 13}, {0, 14, 24, 13}, {0, 15, 23, 13},
    {0, 16, 31, 14}, {0, 17, 30, 14}, {0, 18, 29, 14}, {0, 19, 28, 14}, {0, 20, 27, 14}, {0, 21, 26, 14}, {0, 22, 25, 14},
    {0, 23, 24, 14}, {0, 24, 23, 14}, {0, 25, 22, 14}, {0, 26, 21, 14}, {0, 27, 20, 14}, {0, 28, 19, 14}, {0, 29, 18, 14},
    {0, 30, 17, 14}, {0, 31, 16, 14}, {0, 32, 24, 15}, {0, 33, 23, 15}, {0, 34, 22, 15}, {0, 35, 21, 15}, {0, 36, 20, 15},
    {0, 37, 19, 15}, {0, 38, 18, 15}, {0, 39, 17, 15}, {0, 40, 16, 15}, {1, 1, 3, 3}, {1, 2, 6, 6}, {1, 3, 37, 8},
    {1, 4, 12, 10}, {1, 5, 27, 12}, {1, 6, 22, 13}, {1, 7, 21, 13}, {1, 8, 31, 15}, {1, 9, 30, 15}, {1, 10, 29, 15},
    {1, 11, 28, 15}, {1, 12, 27, 15}, {1, 13, 26, 15}, {1, 14, 25, 15}, {1, 15, 19, 16}, {1, 16, 18, 16}, {1, 17, 17, 16},
    {1, 18, 16, 16}, {2, 1, 5, 4}, {2, 2, 4, 7}, {2, 3, 11, 10}, {2, 4, 20, 12}, {2, 5, 20, 13}, {3, 1, 7, 5}, {3, 2, 36, 8},
    {3, 3, 28, 12}, {3, 4, 19, 13}, {4, 1, 6, 5}, {4, 2, 15, 10}, {4, 3, 18, 12}, {5, 1, 7, 6}, {5, 2, 9, 10}, {5, 3, 18, 13},
    {6, 1, 5, 6}, {6, 2, 30, 12}, {6, 3, 20, 16}, {7, 1, 4, 6}, {7, 2, 21, 12}, {8, 1, 7, 7}, {8, 2, 17, 12}, {9, 1, 5, 7},
    {9, 2, 17, 13}, {10, 1, 39, 8}, {10, 2, 16, 13}, {11, 1, 35, 8}, {11, 2, 26, 16}, {12, 1, 34, 8}, {12, 2, 25, 16},
    {13, 1, 32, 8}, {13, 2, 24, 16}, {14, 1, 14, 10}, {14, 2, 23, 16}, {15, 1, 13, 10}, {15, 2, 22, 16}, {16, 1, 8, 10},
    {16, 2, 21, 16}, {17, 1, 31, 12}, {18, 1, 26, 12}, {19, 1, 25, 12}, {20, 1, 23, 12}, {21, 1, 22, 12}, {22, 1, 31, 13},
    {23, 1, 30, 13}, {24, 1, 29, 13}, {25, 1, 28, 13}, {26, 1, 27, 13}, {27, 1, 31, 16}, {28, 1, 30, 16}, {29, 1, 29, 16},
    {30, 1, 28, 16}, {31, 1, 27, 16},
};

// The alternative (B-15), chosen by a flag of the image. Its codes of more than ten bits are B-14's.
inline constexpr RunLevelCode kAlternateRunLevelCodes[] = {
    {kEndOfBlock, 0, 6, 4}, {kEscape, 0, 1, 6},
    {0, 1, 2, 2}, {0, 2, 6, 3}, {0, 3, 7, 4}, {0, 4, 28, 5}, {0, 5, 29, 5}, {0, 6, 5, 6}, {0, 7, 4, 6}, {0, 8, 123, 7},
    {0, 9, 124, 7}, {0, 10, 35, 8}, {0, 11, 34, 8}, {0, 12, 250, 8}, {0, 13, 251, 8}, {0, 14, 254, 8}, {0, 15, 255, 8},
    {1, 1, 2, 3}, {1, 2, 6, 5}, {1, 3, 121, 7}, {1, 4, 39, 8}, {1, 5, 32, 8}, {2, 1, 5, 5}, {2, 2, 7, 7}, {2, 3, 252, 8},
    {2, 4, 12, 10}, {3, 1, 7, 5}, {3, 2, 38, 8}, {4, 1, 6, 6}, {4, 2, 253, 8}, {5, 1, 7, 6}, {5, 2, 4, 9}, {6, 1, 6, 7},
    {7, 1, 4, 7}, {8, 1, 5, 7}, {9, 1, 120, 7}, {10, 1, 122, 7}, {11, 1, 33, 8}, {12, 1, 37, 8}, {13, 1, 36, 8},
    {14, 1, 5, 9}, {15, 1, 7, 9}, {16, 1, 13, 10},
};

// ---- the block's order and quantiser ----
// The place in the block (row * 8 + column) of each coefficient of the stream.
inline constexpr uint8_t kZigzag[64] = {
    0,  1,  8,  16, 9,  2,  3,  10, 17, 24, 32, 25, 18, 11, 4,  5,  12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6,  7,  14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51, 58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63};
inline constexpr uint8_t kQuantiserMatrix[64] = {
    8,  16, 19, 22, 26, 27, 29, 34, //
    16, 16, 22, 24, 27, 29, 34, 37, //
    19, 22, 26, 27, 29, 34, 34, 38, //
    22, 22, 26, 27, 29, 34, 37, 40, //
    22, 26, 27, 29, 32, 35, 40, 48, //
    26, 27, 29, 32, 35, 40, 48, 58, //
    26, 27, 29, 34, 38, 46, 56, 69, //
    27, 29, 35, 38, 46, 56, 69, 83};

// ---- symbols by the next bits ----
struct DecodedSymbol {
    int8_t symbol;
    int8_t bits; // the length of its code
};

// The symbols of the windows `first`, `first` + 1, ... of `windowBits` bits. Each must begin with a code.
template <size_t Windows, size_t Symbols>
consteval std::array<DecodedSymbol, Windows> DecodeSymbols(const PrefixCode (&codes)[Symbols], int32_t windowBits, uint32_t first)
{
    std::array<DecodedSymbol, Windows> table{};
    for (size_t i = 0; i < Windows; ++i) {
        const uint32_t window = first + static_cast<uint32_t>(i);
        for (size_t symbol = 0; symbol < Symbols; ++symbol) {
            const PrefixCode &code = codes[symbol];
            if (code.bits == 0 || code.bits > windowBits || window >> (windowBits - code.bits) != code.code) continue;
            table[i] = {static_cast<int8_t>(symbol), code.bits};
        }
        if (table[i].bits == 0) throw "a window with no code";
    }
    return table;
}

struct DecodedRunLevel {
    int8_t run;
    int8_t level;
    int8_t bits;
};

// The same for the pairs: the windows are the top (16 - `shift`) of the next 16 bits.
template <size_t Windows, size_t Pairs>
consteval std::array<DecodedRunLevel, Windows> DecodeRunLevels(const RunLevelCode (&codes)[Pairs], int32_t shift, uint32_t first)
{
    std::array<DecodedRunLevel, Windows> table{};
    for (size_t i = 0; i < Windows; ++i) {
        const uint32_t window = first + static_cast<uint32_t>(i);
        for (const RunLevelCode &code : codes) {
            const int32_t unused = 16 - shift - code.bits;
            if (unused >= 0 && window >> unused == code.code) table[i] = {code.run, code.level, code.bits};
        }
        if (table[i].bits == 0) throw "a window with no code";
    }
    return table;
}

} // namespace gm
} // namespace fsh
} // namespace gimex
