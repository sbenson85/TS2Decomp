#pragma once
// The parsers of the catalogue's partition scripts: cTSProductPartitionParser with the commands every partition has, and the
// wall, fence and fence arch parsers that derive from it. A script names a product with its id, and the commands after that
// line fill the product in (those of ts/cTSProductParser.h too):
//
// cTSProductPartitionParser
//   mayChangeSurface | mayAttachObjects | mayCutAway | requiresFlatBottom | requiresFlatTop | submersible |
//   mayPlaceDiagonally | blocksLocomotion | blocksPlacement | bearsLoad | blocksLight | hasLightMap |
//   requiresSupportUnderneath <true or false>
//   notRendered
//   verticalSpan <floorToFloor | floorToRoof | fixedHeight | floorToStairs | floorToFloorBasedCeiling>
//   deleteTool <tool>, deleteTools <tool> ...    adds partition, roof, levelRoom or modularStairs
// cTSProductWallParser
//   wall <id>                                     a new wall
//   defaultPattern <name>
//   wallThickness <standard | none>
//   invisibleLightBlocking | stageWall            the wall is of that kind
// cTSProductFenceParser
//   fence <id>                                    a new fence
//   railModel | diagRailModel | postModel <name>
// cTSProductFenceArchParser
//   fenceArch <id>                                a new fence arch
//   archCenterModel | archEastModel | archWestModel | archPostModel <name>
//
// Words of a set are taken in any case; one that is not in it is an error. RVAs are 1.18.0.187. The layout and the tables are
// the compiler's and the original's.
#include "gz/CommandParser.h"
#include "ts/cITSProductPartition.h"
#include "ts/cTSProductParser.h"

#include <cstddef>
#include <cstdint>

// 0x1f8 bytes; vbtable 0xe96c04 at +8.
class cTSProductPartitionParser : public cTSProduct32BitGUIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe96ad8; // 19 slots
    static constexpr uint32_t kRootVTable = 0xe96b28;    // at +0x1e8, cIGZUnknown
    static constexpr uint32_t kParserVTable = 0xe96b38;  // at +0x1f0, cIBaseParser
    static constexpr size_t kSize = 0x1f8;

    cTSProductPartitionParser();                    // 0xc2149a
    ~cTSProductPartitionParser() noexcept override; // 0xc215da (the body 0xc2156c)

    // ---- The primary table, after cTSProductParser's 17 slots. Both throw a cError for a word they do not know. ----
    virtual VerticalSpan GetVerticalSpan(const char *word); // 17 (0xc1c205)
    virtual uint32_t GetDeleteTool(const char *word);       // 18 (0xc224fb): its bit

    bool Initialise(uint8_t caseSensitive) override; // 0xc21ff9: cTSProductParser's, then the 17 commands. Always true.

private:
    friend struct cTSProductPartitionParserLayout;

    nGZCommandParser::EnumTable mVerticalSpans; // +0x1cc
    nGZCommandParser::EnumTable mDeleteTools;   // +0x1d8
};

// 0x204 bytes; vbtable 0xe94404 at +8.
class cTSProductWallParser : public cTSProductPartitionParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe942d4; // 20 slots
    static constexpr uint32_t kRootVTable = 0xe94328;    // at +0x1f4
    static constexpr uint32_t kParserVTable = 0xe94338;  // at +0x1fc
    static constexpr size_t kSize = 0x204;

    cTSProductWallParser();                    // 0xc19b92
    ~cTSProductWallParser() noexcept override; // 0xc19cb3 (the body 0xc19c50)

    virtual WallThickness GetThickness(const char *word); // 19 (0xc1a309): as the two above

    bool Initialise(uint8_t caseSensitive) override; // 0xc1a0b4: its base's, then the five commands. Always true.

private:
    friend struct cTSProductPartitionParserLayout;

    nGZCommandParser::EnumTable mThicknesses; // +0x1e4
};

// 0x1f8 bytes; vbtable 0xe946b8 at +8.
class cTSProductFenceParser : public cTSProductPartitionParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe9458c;
    static constexpr uint32_t kRootVTable = 0xe945dc;
    static constexpr uint32_t kParserVTable = 0xe945ec;

    cTSProductFenceParser();                    // 0xc1a432
    ~cTSProductFenceParser() noexcept override; // 0xc1a523 (the body 0xc1a4cb)

    bool Initialise(uint8_t caseSensitive) override; // 0xc1a831: its base's, then the four commands. Always true.
};

// 0x1f8 bytes; vbtable 0xe94928 at +8.
class cTSProductFenceArchParser : public cTSProductPartitionParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe947fc;
    static constexpr uint32_t kRootVTable = 0xe9484c;
    static constexpr uint32_t kParserVTable = 0xe9485c;

    cTSProductFenceArchParser();                    // 0xc1ab57
    ~cTSProductFenceArchParser() noexcept override; // 0xc1ac48 (the body 0xc1abf0)

    bool Initialise(uint8_t caseSensitive) override; // 0xc1af68: its base's, then the five commands. Always true.
};

struct cTSProductPartitionParserLayout {
    static_assert(offsetof(cTSProductPartitionParser, mVerticalSpans) == 0x1cc &&
                  offsetof(cTSProductPartitionParser, mDeleteTools) == 0x1d8);
    static_assert(offsetof(cTSProductWallParser, mThicknesses) == 0x1e4);
    static_assert(sizeof(cTSProductPartitionParser) == cTSProductPartitionParser::kSize &&
                  sizeof(cTSProductWallParser) == cTSProductWallParser::kSize &&
                  sizeof(cTSProductFenceParser) == cTSProductPartitionParser::kSize &&
                  sizeof(cTSProductFenceArchParser) == cTSProductPartitionParser::kSize);
};

// The compiler's constructors under C names, for the hook table and the tests; the destructors for the tests.
extern "C" const uint8_t AN_cTSProductPartitionParser_Constructor, AN_cTSProductPartitionParser_Destructor;
extern "C" const uint8_t AN_cTSProductWallParser_Constructor, AN_cTSProductWallParser_Destructor;
extern "C" const uint8_t AN_cTSProductFenceParser_Constructor, AN_cTSProductFenceParser_Destructor;
extern "C" const uint8_t AN_cTSProductFenceArchParser_Constructor, AN_cTSProductFenceArchParser_Destructor;
