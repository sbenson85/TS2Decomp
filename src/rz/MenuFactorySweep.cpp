#include "rz/MenuFactorySweep.h"

#include "gz/cBaseParser.h"
#include "gz/cGZDBSegmentDirectoryFiles.h"
#include "gz/cGZDBSegmentPackedFile.h"
#include "gz/cGZDBSerialRecordAsIGZFile.h"
#include "misc/ClassesRound4.h" // cTSUIService
#include "rz/cRZFile.h"
#include "simantics/cTSTreeTableEntry.h"
#include "ts/cTSPersistContext.h"
#include "ui/cGZWinBtn.h"
#include "ui/cGZWinGen.h"
#include "ui/cGZWinScrollbar2.h"
#include "ui/cGZWinText.h"

#include <new>

cTSTreeTableEntry *__cdecl CreateTreeTableEntry() { return new cTSTreeTableEntry; }
cIGZWinGen *__cdecl CreateWinGen() { return new cGZWinGen; }
cGZWinText *__cdecl CreateWinText() { return new cGZWinText; }
cGZWin *__cdecl CreateWinBtn() { return new cGZWinBtn; }
cGZWinScrollbar2 *__cdecl CreateWinScrollbar2() { return new cGZWinScrollbar2; }
cGZDBSerialRecordAsIGZFile *__cdecl CreateSerialRecordAsFile() { return new cGZDBSerialRecordAsIGZFile(nullptr); }
cGZPersistDBSegment *__cdecl CreateSegmentPackedFile() { return new cGZDBSegmentPackedFile; }
cGZDBSegmentDirectoryFiles *__cdecl CreateSegmentDirectoryFiles() { return new cGZDBSegmentDirectoryFiles; }
cRZFile *__cdecl CreateRZFile() { return new cRZFile; }
cTSPersistContext *__cdecl CreatePersistContext() { return new cTSPersistContext; }

cIGZUnknown *__cdecl nGZCommandParser::CreateBaseParser() { return new cBaseParser; }

// 0x75f30d
cTSUIService *__fastcall ConstructUIService(void *memory)
{
    return ::new (memory) cTSUIService;
}
