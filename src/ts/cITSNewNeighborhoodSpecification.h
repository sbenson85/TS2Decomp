#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;
class cITSNeighborhoodInfo;

// What a new neighbourhood is made from (iid 0x8d9e27b3, 21 slots; class 0xcd9e27e2, cTSNewNeighborhoodSpecification, whose
// RVAs these are): the neighbourhood chooser and its dialog fill it in, the game state controller reads it
// (ts/cTSGameStateControllerParts.h has its view).
class cITSNewNeighborhoodSpecification : public cIGZUnknown {
public:
    static constexpr uint32_t kIID = 0x8d9e27b3;
    static constexpr uint32_t kClassId = 0xcd9e27e2;

    virtual void SetName(const cIGZString *name) = 0;               // slot 3, 0x479a70
    virtual void SetTerrainFile(const cIGZString *path) = 0;        // slot 4, 0x479c20
    virtual void SetDescription(const cIGZString *description) = 0; // slot 5, 0x4799b0
    virtual void SetThumbnail(cIGZUnknown *thumbnail) = 0;          // slot 6, 0x479c60
    virtual void SetTerrainType(const cIGZString *type) = 0;        // slot 7, 0x479c50
    virtual void SetKind(uint32_t kind) = 0;                        // slot 8, folded 0x230b00
    virtual void SetCategory(int32_t category) = 0;                 // slot 9, folded 0x479930
    virtual void SetTemplate(cITSNeighborhoodInfo *info) = 0;       // slot 10, folded 0x436cf0
    virtual void CopyFromTemplate(cITSNeighborhoodInfo *info) = 0;  // slot 11, 0x476210: texts, kind, category, template
    virtual const cIGZString *GetName() = 0;                        // slot 12, folded 0x18ea60
    virtual const cIGZString *GetTerrainFile() = 0;                 // slot 13, folded 0x2441e0
    virtual const cIGZString *GetDescription() = 0;                 // slot 14, folded 0x474200
    virtual cIGZUnknown *GetThumbnail() = 0;                        // slot 15, folded 0x238f10
    virtual const cIGZString *GetTerrainType() = 0;                 // slot 16, folded 0x475c90
    virtual uint32_t GetKind() = 0;                                 // slot 17, folded 0x22fa70
    virtual int32_t GetCategory() = 0;                              // slot 18, folded 0x24bda0
    virtual cITSNeighborhoodInfo *GetTemplate() = 0;                // slot 19, folded 0x231570
    virtual void DescribeNeighborhood(cITSNeighborhoodInfo *info) = 0; // slot 20, 0x473b00: its texts, kind and category
};
