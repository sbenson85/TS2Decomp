#pragma once
// The parsers of the catalogue's build structure scripts. A script names a product with its id, and the commands after that
// line fill the product in (those of ts/cTSProductParser.h too):
//
// cTSProductAwningParser
//   awning <id>                                   a new awning
//   QCrossModel | QExtModel | QTModel | QCapModel | HCrossModel | HExtModel | HTModel | HCapModel | HCapPoleModel |
//   HCornerModel | TileModel | PoleModel <name>
// cTSProductDeckFoundationParser (script versions 1 and 2)
//   deck | foundation | pool | stage <id>         a new one of that kind
//   wallStyle <id>
//   floorPattern <name>
//   supportObject | supportObjectUpperLevel <x>   the object's name in version 1, its id in version 2
//   supportLayout [-spacing <tiles>] [-floodfill] [-edgefill] [-corners]
// cTSProductFireplaceParser
//   fireplace <id>                                a new fireplace
//   mantle | chimneyhearth | chimneytop | chimneytopfp | chimneyfoundation <name>
// cTSProductModularStairsParser (script version 1)
//   modularStairs <id>                            new modular stairs
//   objectID <landing | placeholder | step | topstep | bottomstep> <id>
// cTSProductRoofParser
//   roof <id>                                     a new roof
//   defaultRoofPattern | roofFloorPattern <name>
//   roofSlope <slope>
//
// RVAs are 1.18.0.187. The layout and the tables are the compiler's and the original's.
#include "gz/CommandParser.h"
#include "ts/cITSProductBuildStructures.h"
#include "ts/cTSProductParser.h"

#include <cstddef>
#include <cstdint>

// 0x1e0 bytes, as every parser here without members of its own.
class cTSProductAwningParser : public cTSProduct32BitGUIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe9545c; // 17 slots
    static constexpr uint32_t kRootVTable = 0xe954a4;    // at +0x1d0, cIGZUnknown
    static constexpr uint32_t kParserVTable = 0xe954b4;  // at +0x1d8, cIBaseParser

    cTSProductAwningParser();                    // 0xc1c9a7
    ~cTSProductAwningParser() noexcept override; // 0xc1ca98 (the body 0xc1ca40)

    bool Initialise(uint8_t caseSensitive) override; // 0xc1d161: cTSProductParser's, then the 13 commands. Always true.
};

class cTSProductDeckFoundationParser : public cTSProduct32BitGUIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe94ac4;
    static constexpr uint32_t kRootVTable = 0xe94b0c;
    static constexpr uint32_t kParserVTable = 0xe94b1c;

    cTSProductDeckFoundationParser();                    // 0xc1b0ff
    ~cTSProductDeckFoundationParser() noexcept override; // 0xc1b1f0 (the body 0xc1b198)

    // 0xc1ba43: cTSProductParser's, then the nine commands and the versions. Always true.
    bool Initialise(uint8_t caseSensitive) override;
};

class cTSProductFireplaceParser : public cTSProduct32BitGUIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe95164;
    static constexpr uint32_t kRootVTable = 0xe951ac;
    static constexpr uint32_t kParserVTable = 0xe951bc;

    cTSProductFireplaceParser();                    // 0xc1c34f
    ~cTSProductFireplaceParser() noexcept override; // 0xc1c440 (the body 0xc1c3e8)

    bool Initialise(uint8_t caseSensitive) override; // 0xc1c7c7: cTSProductParser's, then the six commands. Always true.
};

// 0x1ec bytes; vbtable 0xe9506c at +8.
class cTSProductModularStairsParser : public cTSProduct32BitGUIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe94f44; // 18 slots
    static constexpr uint32_t kRootVTable = 0xe94f90;    // at +0x1dc
    static constexpr uint32_t kParserVTable = 0xe94fa0;  // at +0x1e4
    static constexpr size_t kSize = 0x1ec;

    cTSProductModularStairsParser();                    // 0xc1bd0c
    ~cTSProductModularStairsParser() noexcept override; // 0xc1be2d (the body 0xc1bdca)

    // Primary slot 17 (0xc1c205): the piece a word names. Throws a cError for a word it does not know.
    virtual StairPiece GetPiece(const char *word);

    // 0xc1c096: cTSProductParser's, then the two commands and the version. Always true.
    bool Initialise(uint8_t caseSensitive) override;

private:
    friend struct cTSProductBuildStructuresParserLayout;

    nGZCommandParser::EnumTable mPieces; // +0x1cc
};

class cTSProductRoofParser : public cTSProduct32BitGUIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe958bc;
    static constexpr uint32_t kRootVTable = 0xe95904;
    static constexpr uint32_t kParserVTable = 0xe95914;

    cTSProductRoofParser();                    // 0xc1d540
    ~cTSProductRoofParser() noexcept override; // 0xc1d631 (the body 0xc1d5d9)

    bool Initialise(uint8_t caseSensitive) override; // 0xc1d8f0: cTSProductParser's, then the four commands. Always true.
};

struct cTSProductBuildStructuresParserLayout {
    static_assert(offsetof(cTSProductModularStairsParser, mPieces) == 0x1cc);
    static_assert(sizeof(cTSProductModularStairsParser) == cTSProductModularStairsParser::kSize);
    static_assert(sizeof(cTSProductAwningParser) == cTSProductParser::kSize &&
                  sizeof(cTSProductDeckFoundationParser) == cTSProductParser::kSize &&
                  sizeof(cTSProductFireplaceParser) == cTSProductParser::kSize &&
                  sizeof(cTSProductRoofParser) == cTSProductParser::kSize);
};

// The compiler's constructors under C names, for the hook table and the tests; the destructors for the tests.
extern "C" const uint8_t AN_cTSProductAwningParser_Constructor, AN_cTSProductAwningParser_Destructor;
extern "C" const uint8_t AN_cTSProductDeckFoundationParser_Constructor, AN_cTSProductDeckFoundationParser_Destructor;
extern "C" const uint8_t AN_cTSProductFireplaceParser_Constructor, AN_cTSProductFireplaceParser_Destructor;
extern "C" const uint8_t AN_cTSProductModularStairsParser_Constructor, AN_cTSProductModularStairsParser_Destructor;
extern "C" const uint8_t AN_cTSProductRoofParser_Constructor, AN_cTSProductRoofParser_Destructor;
