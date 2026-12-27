#include "sg/ChannelTypeTable.h"

#include "sg/cChannelType.h"

namespace nGZSceneDBAnim {

// 0xa32560: each singleton's part converted to its cIChannelType face (null stays null).
void __cdecl FillChannelTypeTable()
{
    ChannelTypeTable &table = ts2_rva_10f5ea4;
    if (table.types[0]) return;
    table.types[0] = cChannelTypeF1::Instance();
    table.types[1] = cChannelTypeF3::Instance();
    table.types[2] = cChannelTypeF4::Instance();
    table.types[3] = cChannelTypeQ::Instance();
    table.types[4] = cChannelTypeXYZ::Instance();
    table.types[5] = cChannelTypeF2::Instance();
}

// 0xa2db80
cIChannelType *__cdecl ChannelTypeAt(uint8_t index)
{
    FillChannelTypeTable();
    const ChannelTypeTable &table = ts2_rva_10f5ea4;
    return table.types[index];
}

// 0xa2db40
uint32_t __cdecl ChannelWordIndex(uint32_t word)
{
    for (uint32_t i = 0; i < 0x1f; ++i) {
        if (kChannelWords[i] == word) return i;
    }
    return 0x1f;
}

// 0xa2e050
uint32_t __cdecl ChannelWordAt(uint8_t index)
{
    return kChannelWords[index];
}

// 0xa2dba0
uint32_t __cdecl ChannelTypeIndex(const cIChannelType *type)
{
    FillChannelTypeTable();
    const ChannelTypeTable &table = ts2_rva_10f5ea4;
    for (uint32_t i = 0; i < 7; ++i) {
        if (table.types[i] == type) return i;
    }
    return 7;
}

} // namespace nGZSceneDBAnim
