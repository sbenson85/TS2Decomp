#pragma once
// Making the build and buy tools' undo records. The original inlines this wherever a tool starts one.
#include "gz/cRZAutoRefCount.h"
#include "ts/cTSUserToolUndoManager.h"
#include "ts/cTSUserToolUndoable.h"

namespace undorecords {

// Lets go of the record and has the manager make a new one of its class in its place (counted by the manager).
template <class Record> void Renew(cRZAutoRefCount<Record> &record, cITSUserToolUndoManager *manager)
{
    void **const place = record.AsPPVoid();
    cITSUserToolUndoable *made = nullptr;
    manager->CreateUndoable(Record::kClassId, &made);
    *place = static_cast<Record *>(made);
}

} // namespace undorecords
