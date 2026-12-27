#pragma once
// Class factories the COM directors register for classes whose own headers do not declare one (RVAs 1.18.0.187). Each makes a
// new object with no reference taken and answers the face the original does; the director then asks that face for the
// interface wanted.

class cGZDBSegmentDirectoryFiles;
class cGZDBSerialRecordAsIGZFile;
class cGZPersistDBSegment;
class cGZWin;
class cGZWinScrollbar2;
class cGZWinText;
class cIGZUnknown;
class cIGZWinGen;
class cRZFile;
class cTSPersistContext;
class cTSTreeTableEntry;
class cTSUIService;

cTSTreeTableEntry *__cdecl CreateTreeTableEntry();             // 0x432880 (class 0x1b5a2044)
cIGZWinGen *__cdecl CreateWinGen();                            // 0x937f90 (class 0x4386d516): the +0xf8 face
cGZWinText *__cdecl CreateWinText();                           // 0x92f81e (class 0x00000592)
cGZWin *__cdecl CreateWinBtn();                                // 0x935599 (class 0x22ecfc47): the window face, +4
cGZWinScrollbar2 *__cdecl CreateWinScrollbar2();               // 0x959b50 (class 0x4b42da5d)
cGZDBSerialRecordAsIGZFile *__cdecl CreateSerialRecordAsFile(); // 0x9b3100 (class 0x0a32c0da): no record yet
cGZPersistDBSegment *__cdecl CreateSegmentPackedFile();        // 0x9b30d0 (class 0x086d4a89): the segment face, +4
cGZDBSegmentDirectoryFiles *__cdecl CreateSegmentDirectoryFiles(); // 0x9b3090 (class 0xa079ce1b)
cRZFile *__cdecl CreateRZFile();                               // 0x1c1834 (class 0xeb0abb55): no path, not open
cTSPersistContext *__cdecl CreatePersistContext();             // 0x1fa840 (class 0x105231d4)

namespace nGZCommandParser {
cIGZUnknown *__cdecl CreateBaseParser(); // 0xb027e0 (class 0xeaaad987): the cIGZUnknown virtual base, +0x1b0
}

// The hook of the UI service base's constructor (0x75f30d), for the derived services the game still builds: our base part,
// then they store their own tables.
cTSUIService *__fastcall ConstructUIService(void *memory);
