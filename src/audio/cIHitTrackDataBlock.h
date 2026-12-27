#pragma once
// cIHitTrackDataBlock (iid 0x9b82eae7): a loaded HIT script file and the tracks in it. Implemented by cHitTrackDataBlock;
// cHitMan keeps the blocks and asks each in turn for a track (0xb2daa2). Slot names are tentative.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;

class cIHitTrackDataBlock : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x9b82eae7;

    virtual const uint8_t *GetBase() = 0;                         // slot 3: the file's bytes; what the script's jumps count from
    virtual uint32_t GetSize() = 0;                               // slot 4
    virtual bool FindTrack(uint32_t id, uint32_t *offset) = 0;    // slot 5: where the track's script starts, from the base
    virtual void GetFileName(cIGZString &out) = 0;                // slot 6
    virtual bool SetData(const uint8_t *data, uint32_t size) = 0; // slot 7: not copied
    virtual bool AddTrack(uint32_t id, uint32_t offset) = 0;      // slot 8
};
