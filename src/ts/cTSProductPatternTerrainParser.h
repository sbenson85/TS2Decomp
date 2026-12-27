#pragma once
// The parsers of the catalogue's pattern and terrain scripts, and their base for products known by a name. A script names a
// product, and the commands after that line fill the product in (those of ts/cTSProductParser.h too):
//
// cTSProductPatternParser
//   floorPattern | wallPattern <name>             a new pattern
//   material <name>
//   surfaceType <type>
//   routingCost <cost>
//   crapScore <score>
// cTSProductTerrainPaintParser
//   terrainPaint <name>                           a new terrain paint
//   brushWidth <width>
//   isWildSurfaceType
//   terrainTypeSoundSuffix <suffix>
// cTSProductTerrainSculptBrushParser
//   sculptBrush <name>                            a new brush
//   profileTextureID <id>
//   operationName | cursorName <name>
//   sculptBrushWidth <width>
//   sculptBrushStrength <strength>
//
// RVAs are 1.18.0.187. The layout and the tables are the compiler's and the original's.
#include "ts/cITSProductPatternTerrain.h"
#include "ts/cTSProductParser.h"

#include <cstddef>
#include <cstdint>

// 0x1e0 bytes, as every parser here: none has members of its own. The counterpart of cTSProduct32BitGUIDParser.
class cTSProductStringIDParser : public cTSProductParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe93b4c; // 17 slots
    static constexpr uint32_t kRootVTable = 0xe93b94;    // at +0x1d0, cIGZUnknown
    static constexpr uint32_t kParserVTable = 0xe93ba4;  // at +0x1d8, cIBaseParser

    cTSProductStringIDParser();                    // 0xc187ad
    ~cTSProductStringIDParser() noexcept override; // 0xc1889e (the body 0xc18846)

    bool HasProduct(cITSProduct *product) override; // 0xc189ae: whether there is a product of that name, in any case
    bool HasDuplicateProducts() override;           // 0xc188c0
};

class cTSProductPatternParser : public cTSProductStringIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe93c9c;
    static constexpr uint32_t kRootVTable = 0xe93ce4;
    static constexpr uint32_t kParserVTable = 0xe93cf4;

    cTSProductPatternParser();                    // 0xc18a8b
    ~cTSProductPatternParser() noexcept override; // 0xc18b7c (the body 0xc18b24)

    bool Initialise(uint8_t caseSensitive) override; // 0xc18fdb: cTSProductParser's, then the six commands. Always true.
};

class cTSProductTerrainPaintParser : public cTSProductStringIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe91e84;
    static constexpr uint32_t kRootVTable = 0xe91ecc;
    static constexpr uint32_t kParserVTable = 0xe91edc;

    cTSProductTerrainPaintParser();                    // 0xc0e8f2
    ~cTSProductTerrainPaintParser() noexcept override; // 0xc0edcc (the body 0xc19779)

    bool Initialise(uint8_t caseSensitive) override; // 0xc19a45: cTSProductParser's, then the four commands. Always true.
};

class cTSProductTerrainSculptBrushParser : public cTSProductStringIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe91d48;
    static constexpr uint32_t kRootVTable = 0xe91d90;
    static constexpr uint32_t kParserVTable = 0xe91da0;

    cTSProductTerrainSculptBrushParser();                    // 0xc0e98b
    ~cTSProductTerrainSculptBrushParser() noexcept override; // 0xc0edee (the body 0xc191b5)

    bool Initialise(uint8_t caseSensitive) override; // 0xc19599: cTSProductParser's, then the six commands. Always true.
};

static_assert(sizeof(cTSProductStringIDParser) == cTSProductParser::kSize &&
              sizeof(cTSProductPatternParser) == cTSProductParser::kSize &&
              sizeof(cTSProductTerrainPaintParser) == cTSProductParser::kSize &&
              sizeof(cTSProductTerrainSculptBrushParser) == cTSProductParser::kSize);

// The compiler's constructors under C names, for the hook table and the tests; the destructors for the tests.
extern "C" const uint8_t AN_cTSProductStringIDParser_Constructor, AN_cTSProductStringIDParser_Destructor;
extern "C" const uint8_t AN_cTSProductPatternParser_Constructor, AN_cTSProductPatternParser_Destructor;
extern "C" const uint8_t AN_cTSProductTerrainPaintParser_Constructor, AN_cTSProductTerrainPaintParser_Destructor;
extern "C" const uint8_t AN_cTSProductTerrainSculptBrushParser_Constructor, AN_cTSProductTerrainSculptBrushParser_Destructor;
