#pragma once
#include <cstdint>

// Which of the game's products this executable is. The products are numbered in release order from the base game's 0;
// a product mask has bit n for product n (app/ProductInfo.h has the installed ones).
class cTSProductInfo {
public:
    static constexpr uint32_t kRunningProduct = 17;

    // 0xb39350: this executable's product number, which the files it writes store as their code version.
    static uint32_t __cdecl RunningProduct();
    // 0xb39360: the same as a product mask.
    static uint32_t __cdecl RunningProductMask();
};
