#pragma once
// The parsers of the catalogue's roof pattern and user tool proxy scripts. A script names a product with its id, and the
// commands after that line fill the product in (those of ts/cTSProductParser.h too):
//
// cTSProductRoofPatternParser
//   roofPattern <id>                              a new roof pattern
//   rooftop | rooftopbump | roofunder | roofedges | rooftrim <texture>
//   mayUseBump <bool>
// cTSProductUserToolProxyParser
//   userToolProxy <class id>                      a new proxy, for the user tool of that class; hexadecimal
//
// RVAs are 1.18.0.187. The layout and the tables are the compiler's and the original's.
#include "gz/CommandParser.h"
#include "ts/cITSProductCatalogObjects.h"
#include "ts/cTSProductParser.h"

#include <cstddef>
#include <cstdint>

// 0x1e0 bytes, as the other parser here: neither has members of its own.
class cTSProductRoofPatternParser : public cTSProduct32BitGUIDParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe95b34; // 17 slots
    static constexpr uint32_t kRootVTable = 0xe95b7c;    // at +0x1d0, cIGZUnknown
    static constexpr uint32_t kParserVTable = 0xe95b8c;  // at +0x1d8, cIBaseParser

    cTSProductRoofPatternParser();                    // 0xc1da3d
    ~cTSProductRoofPatternParser() noexcept override; // 0xc1db2e (the body 0xc1dad6)

    bool Initialise(uint8_t caseSensitive) override; // 0xc1df44: cTSProductParser's, then the seven commands. Always true.
};

// Its products are the same when their user tools are.
class cTSProductUserToolProxyParser : public cTSProductParser {
public:
    static constexpr uint32_t kPrimaryVTable = 0xe95e04; // 17 slots
    static constexpr uint32_t kRootVTable = 0xe95e4c;    // at +0x1d0
    static constexpr uint32_t kParserVTable = 0xe95e5c;  // at +0x1d8

    cTSProductUserToolProxyParser();                    // 0xc1e16d
    ~cTSProductUserToolProxyParser() noexcept override; // 0xc1e25e (the body 0xc1e206)

    bool HasProduct(cITSProduct *product) override; // 0xc1e47d
    bool HasDuplicateProducts() override;           // 0xc1e388

    bool Initialise(uint8_t caseSensitive) override; // 0xc1e563: cTSProductParser's, then the command. Always true.
};

struct cTSProductCatalogObjectsParserLayout {
    static_assert(sizeof(cTSProductRoofPatternParser) == cTSProductParser::kSize &&
                  sizeof(cTSProductUserToolProxyParser) == cTSProductParser::kSize);
};

// The compiler's constructors under C names, for the hook table and the tests; the destructors for the tests.
extern "C" const uint8_t AN_cTSProductRoofPatternParser_Constructor, AN_cTSProductRoofPatternParser_Destructor;
extern "C" const uint8_t AN_cTSProductUserToolProxyParser_Constructor, AN_cTSProductUserToolProxyParser_Destructor;
