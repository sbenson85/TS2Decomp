#pragma once
// What the shader, its pass apply functions and its parts read of the item being drawn (cDisplayList's DrawItem).
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace nGZSceneGraph {

class cIGeometryRender;
class cIRenderableNode;
class cITextureLight;
class cILinearFogLight;
struct LightRecord;

struct ShaderFrame {
    const char *mMaterialName; // +0: the item's material name (cAttributeEdithShapeColor looks it up; null for none)
    uint8_t mBeforeGeometry[0xc - 4];
    cIGeometryRender *mGeometry; // +0xc; the shader's slot 11 compares it as a value
    uint8_t mBeforeSubset[4];
    uint16_t mSubset;   // +0x14: the index the geometry's slots 6..8 get
    uint8_t mDrawFlags; // +0x16: bit 1 clipping on, bit 3 never reuse the previous pass setup
    uint8_t mBeforeValues[0x20 - 0x17];
    const uint8_t *mValues; // +0x20: the item's parameter values, read at the parts' byte offsets (null for none)
    const float *mScalars;  // +0x24: the item's scalars (shader constant source 0x11)
    const void *mTransform; // +0x28: the item's world transform (cIDeviceState::SetWorld's 13 words)
    cIRenderableNode *const *mNodeRecord; // +0x2c: the pass's node record (its first word the node)
    uint32_t mModulatorRange;                // +0x30: nibble 3 the first modulator, nibble 4 one past the last
    uint8_t mBeforeStateBits[4];
    uint32_t mStateBits; // +0x38: the third state word; bit 1 never reuse
    cITextureLight *const *const *mModulators; // +0x3c: the modulator holders, indexed by position

    // The value at `index` when index >= 0 and the item has values, else `fallback`.
    template <class T> T Value(int32_t index, const T &fallback) const
    {
        if (index < 0 || !mValues) return fallback;
        T value;
        std::memcpy(&value, mValues + index, sizeof value);
        return value;
    }
    template <class T, size_t N> std::array<T, N> Values(int32_t index, const T (&fallback)[N]) const
    {
        std::array<T, N> values;
        std::memcpy(values.data(), index >= 0 && mValues ? static_cast<const void *>(mValues + index) : fallback,
                    sizeof values);
        return values;
    }

    // The holder table at mModulators is one array of pointers; which kind a position holds follows from the run of
    // mModulatorRange's nibbles it is in. A holder's first word is the object. These are the only typed views of it.
    // Runs 0..3 (the scene's lights): the display list's light records.
    const LightRecord *LightAt(uint32_t at) const
    {
        return reinterpret_cast<const LightRecord *>(mModulators[at]);
    }
    // Run 3..4: the texture lights (slot 36's answer 4), whose four colours modulate the item's.
    cITextureLight *ColorModulatorAt(uint32_t at) const { return *mModulators[at]; }
    // Run 4..5: the linear fog light.
    cILinearFogLight *FogLightAt(uint32_t at) const
    {
        return *reinterpret_cast<cILinearFogLight *const *>(mModulators[at]);
    }
    // The three floats before the table (the ambient colour, tentative); null without a table.
    const float *AmbientColor() const
    {
        return mModulators ? reinterpret_cast<const float *>(mModulators) - 3 : nullptr;
    }
};
static_assert(offsetof(ShaderFrame, mGeometry) == 0xc && offsetof(ShaderFrame, mSubset) == 0x14);
static_assert(offsetof(ShaderFrame, mDrawFlags) == 0x16 && offsetof(ShaderFrame, mValues) == 0x20);
static_assert(offsetof(ShaderFrame, mTransform) == 0x28 && offsetof(ShaderFrame, mScalars) == 0x24 && offsetof(ShaderFrame, mNodeRecord) == 0x2c);
static_assert(offsetof(ShaderFrame, mStateBits) == 0x38 && offsetof(ShaderFrame, mModulators) == 0x3c);

} // namespace nGZSceneGraph
