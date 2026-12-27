#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZPersistDBSegment;
class cIGZPersistResourceKeyFilter;
class cIGZString;
struct cGZPersistResourceKey;

// cIGZDBSegmentMultiPackedFiles (interface id 0xe90f85f3): the own face of the segment made of every package in a
// directory. Slot order from the game's table 0xe605d0 (11 slots).
class cIGZDBSegmentMultiPackedFiles : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0xe90f85f3;

    virtual cIGZString &SetPattern(const cIGZString &pattern) = 0;                              // slot 3
    virtual uint32_t AddPackedFile(const cIGZString &path, cIGZPersistResourceKeyFilter *filter) = 0; // slot 4
    virtual uint32_t SumPackedFiles(cIGZPersistDBSegment *other, cIGZPersistResourceKeyFilter *filter) = 0; // slot 5
    virtual bool GetItem(const cGZPersistResourceKey &key, cIGZPersistDBSegment **out) = 0;     // slot 6
    virtual uint32_t ItemCount() const = 0;                                                     // slot 7
    virtual cIGZPersistDBSegment *ItemAt(uint32_t index) const = 0;                             // slot 8
    virtual void AddItem(const cGZPersistResourceKey &key, cIGZPersistDBSegment *item) = 0;     // slot 9
    virtual void RemoveItem(const cGZPersistResourceKey &key, uint32_t unused) = 0;             // slot 10
};
