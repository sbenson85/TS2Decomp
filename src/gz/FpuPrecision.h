#pragma once
#include <cstdint>

// The x87 precision control of the calling thread. Direct3D 9 leaves the FPU at single precision, which Lua's numbers
// (doubles, returned and converted through the x87 stack) must not run at: the Lua classes raise it for each call.
// RVAs are 1.18.0.187.
enum class FpuPrecision : int32_t { Single = 0, Double = 1, Extended = 2 };

FpuPrecision __cdecl GetFpuPrecision();               // 0x9cfec4
void __cdecl SetFpuPrecision(FpuPrecision precision); // 0x9cfeee: anything but Double or Extended is Single

// Double precision while a thread that runs at single precision is inside Lua; nothing for a thread already above it
// (also nested scopes). The game's functions make the four calls themselves (their first lines and each way out).
class ScopedLuaPrecision {
public:
    ScopedLuaPrecision() : mWasSingle(GetFpuPrecision() == FpuPrecision::Single)
    {
        if (mWasSingle) SetFpuPrecision(FpuPrecision::Double);
    }
    ~ScopedLuaPrecision()
    {
        if (mWasSingle) SetFpuPrecision(FpuPrecision::Single);
    }
    ScopedLuaPrecision(const ScopedLuaPrecision &) = delete;
    ScopedLuaPrecision &operator=(const ScopedLuaPrecision &) = delete;

private:
    const bool mWasSingle;
};
