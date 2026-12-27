#pragma once
// The thumbnail factories of the build catalogue: one per kind of product, each putting a small sample of the product in
// the picture's scene. `instance` is the product's catalogue id; the three patterns that have a name instead of one (floor,
// terrain and wall) are read from the context's product. RVAs are 1.18.0.187.
//
// Every class is the scene based factory with its own AddSubject. AddSubject is false when the picture cannot be made: no
// such product, no model, or a scene object that could not be created.
#include "ui/cTSUIThumbnailFactorySceneBased.h"

#include <cstdint>

// An awning's half end with its poles, twice, back to back.
class cTSUIThumbnailFactoryAwning : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0x303d458d;
    static constexpr uint32_t kVTable = 0xdf49c4;        // the game's
    static constexpr uint32_t kFactoryVTable = 0xdf4a54; // and its cITSUIThumbnailFactory face's
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();     // 0x73688d: the COM class's factory

    cTSUIThumbnailFactoryAwning();                       // 0x73683d
    ~cTSUIThumbnailFactoryAwning() noexcept override;    // 0x73685c; slot 7 the deleting destructor 0x73686e

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x7368d0)
};

class cTSUIThumbnailFactoryDormer : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0x6c488af9;
    static constexpr uint32_t kVTable = 0xdf4bac;
    static constexpr uint32_t kFactoryVTable = 0xdf4c3c;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();     // 0x7374a5

    cTSUIThumbnailFactoryDormer();                       // 0x737455
    ~cTSUIThumbnailFactoryDormer() noexcept override;    // 0x737474; slot 7 0x737486

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x7374e8)
};

// One tile of a fence between two posts, or of a half wall with its fence on top.
class cTSUIThumbnailFactoryFence : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0x6c30cc93;
    static constexpr uint32_t kVTable = 0xdf43f4;
    static constexpr uint32_t kFactoryVTable = 0xdf4484;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();     // 0x733311

    cTSUIThumbnailFactoryFence();                        // 0x732f2b
    ~cTSUIThumbnailFactoryFence() noexcept override;     // 0x732f4a; slot 7 0x732f5c

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x733354)
};

class cTSUIThumbnailFactoryFenceArch : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0x2c30e04a;
    static constexpr uint32_t kVTable = 0xdf44f4;
    static constexpr uint32_t kFactoryVTable = 0xdf4584;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();     // 0x733867

    cTSUIThumbnailFactoryFenceArch();                    // 0x733817
    ~cTSUIThumbnailFactoryFenceArch() noexcept override; // 0x733836; slot 7 0x733848

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x7338aa)
};

// A fireplace with its hearth and its chimney.
class cTSUIThumbnailFactoryFireplace : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0xac488b45;
    static constexpr uint32_t kVTable = 0xdf4d94;
    static constexpr uint32_t kFactoryVTable = 0xdf4e24;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();     // 0x738170

    cTSUIThumbnailFactoryFireplace();                    // 0x738120
    ~cTSUIThumbnailFactoryFireplace() noexcept override; // 0x73813f; slot 7 0x738151

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x73834e)
};

// One tile of a floor pattern.
class cTSUIThumbnailFactoryFloorPattern : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0x6c31123f;
    static constexpr uint32_t kVTable = 0xdf46a4;
    static constexpr uint32_t kFactoryVTable = 0xdf4734;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();        // 0x734766

    cTSUIThumbnailFactoryFloorPattern();                    // 0x734716
    ~cTSUIThumbnailFactoryFloorPattern() noexcept override; // 0x734735; slot 7 0x734747

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x7347a9)
};

// Three steps of a flight, one of each part: the top one, a middle one and the bottom one.
class cTSUIThumbnailFactoryModularStairs : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0x2c44b536;
    static constexpr uint32_t kVTable = 0xdf4ab4;
    static constexpr uint32_t kFactoryVTable = 0xdf4b44;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();         // 0x736f13

    cTSUIThumbnailFactoryModularStairs();                    // 0x736ec3
    ~cTSUIThumbnailFactoryModularStairs() noexcept override; // 0x736ee2; slot 7 0x736ef4

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x73705a)
};

// A piece of a roof pattern's top, with its normal map.
class cTSUIThumbnailFactoryRoofPattern : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0x8c489e11;
    static constexpr uint32_t kVTable = 0xdf4ca8;
    static constexpr uint32_t kFactoryVTable = 0xdf4d38;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();       // 0x7379bb

    cTSUIThumbnailFactoryRoofPattern();                    // 0x73796b
    ~cTSUIThumbnailFactoryRoofPattern() noexcept override; // 0x73798a; slot 7 0x73799c

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x737a8d)
};

// One tile of a terrain paint.
class cTSUIThumbnailFactoryTerrainPattern : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0xcc31269a;
    static constexpr uint32_t kVTable = 0xdf4784;
    static constexpr uint32_t kFactoryVTable = 0xdf4814;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();          // 0x734dfc

    cTSUIThumbnailFactoryTerrainPattern();                    // 0x734dac
    ~cTSUIThumbnailFactoryTerrainPattern() noexcept override; // 0x734dcb; slot 7 0x734ddd

    // Slot 12 (0x734e3f). Unlike the other patterns' it needs a context.
    bool AddSubject(uint32_t instance, uint32_t resource) override;
};

// Three tiles of a wall pattern, as high as they are long.
class cTSUIThumbnailFactoryWallPattern : public cTSUIThumbnailFactorySceneBased {
public:
    static constexpr uint32_t kClassId = 0x4c31123b;
    static constexpr uint32_t kVTable = 0xdf45c4;
    static constexpr uint32_t kFactoryVTable = 0xdf4654;
    static const void *OwnVTable();
    static const void *OwnFactoryVTable();
    static cITSUIThumbnailFactory *__cdecl Create();       // 0x733f10

    cTSUIThumbnailFactoryWallPattern();                    // 0x733ec0
    ~cTSUIThumbnailFactoryWallPattern() noexcept override; // 0x733edf; slot 7 0x733ef1

    bool AddSubject(uint32_t instance, uint32_t resource) override; // slot 12 (0x733f53)
};
