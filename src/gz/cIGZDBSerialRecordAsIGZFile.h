#pragma once
#include "gz/cIGZUnknown.h"

class cIGZFile;
class cIGZPersistDBSerialRecord;

// cIGZDBSerialRecordAsIGZFile: the primary interface of cGZDBSerialRecordAsIGZFile (vtable 0xe5fbb0), a database record
// presented as a file. Slot order is ABI (from the game's table); the implementing class adds the deleting destructor
// at slot 6.
class cIGZDBSerialRecordAsIGZFile : public cIGZUnknown {
public:
    virtual bool SetRecord(cIGZPersistDBSerialRecord *record) = 0; // slot 3: takes a reference, releases the old one
    virtual cIGZPersistDBSerialRecord *GetRecord() = 0;            // slot 4: the wrapped record, not counted
    virtual cIGZFile *AsFile() = 0;                                // slot 5: the cIGZFile face (null for null), not counted
};
