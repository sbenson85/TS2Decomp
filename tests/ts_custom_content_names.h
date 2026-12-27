#pragma once
// The content support's category and type names (static cRZStrings at 0x100a6e8 and 0x100a888) in the image, as the game's own
// initialisers (0x1397d0, 0x139c20) build them: the harness doesn't run those. Ours are literals, so a test that reaches the
// original's needs these. The tables' bytes are put back when the scope ends.
#include "difftest.h"
#include "shape.h"

#include "rz/cRZString.h"
#include "ts/cTSCustomContentSupport.h"

#include <cstdint>
#include <cstring>
#include <new>
#include <vector>

class CustomContentNames {
public:
    static constexpr uint32_t kCategories = 0x100a6e8, kTypes = 0x100a888;

    explicit CustomContentNames(difftest::Context &ctx) : mSaved(ctx.image.At<uint8_t>(kCategories), ctx.image.At<uint8_t>(kCategories) + kBytes)
    {
        const shape::CodePatch gameNew(0x824632u, shape::CodeOf(&Allocate)), atExit(0x824cbeu, shape::CodeOf(&AtExit));
        ctx.Original<void(__cdecl *)()>(0x1397d0)();
        ctx.Original<void(__cdecl *)()>(0x139c20)();
    }
    ~CustomContentNames()
    {
        for (uint32_t i = 0; i < kCount; ++i) GameAddress<cRZString>(kCategories)[i].Destruct();
        std::memcpy(GameAddress<uint8_t>(kCategories), mSaved.data(), kBytes);
    }
    CustomContentNames(const CustomContentNames &) = delete;
    CustomContentNames &operator=(const CustomContentNames &) = delete;

private:
    static constexpr uint32_t kCount = cTSCustomContentSupport::kCategoryCount + cTSCustomContentSupport::kTypeCount;
    static constexpr size_t kBytes = kCount * sizeof(cRZString);
    static_assert(kTypes == kCategories + cTSCustomContentSupport::kCategoryCount * sizeof(cRZString), "one table follows the other");

    static void *__cdecl Allocate(size_t size) { return ::operator new(size); }
    static int __cdecl AtExit(void(__cdecl *)()) { return 0; }

    std::vector<uint8_t> mSaved;
};
