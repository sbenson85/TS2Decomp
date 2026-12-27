#pragma once
// cIGZFileNameToResKeyConverter (iid 0x489b753d, lane 261123i): what a loose-file directory segment
// (cGZDBSegmentDirectoryFiles, its key converter set through SetKeyConverter) asks to turn file names into resource keys
// and back, instead of its own hex-digit naming. The image's one implementer is nTSSG::cVideoBroadcastManager (its +0x10
// face, vtable 0xdb364c). The segment passes itself (its cIGZPersistDBSegmentDirectoryFiles face) as the last argument.
// Callers: cGZDBSegmentDirectoryFiles::IsResourceFileName (slot 3), KeyFromFileName (slot 4, with the joined name and
// extension) and GetFileNameFromKey (slot 5).
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZString;
struct cGZPersistResourceKey;

class cIGZFileNameToResKeyConverter : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x489b753d;

    // 3: whether the file name is one of the segment's resources.
    virtual bool IsResourceFileName(const cIGZString *name, cIGZUnknown *segment) = 0;
    // 4: the key a file name (with its extension) stands for, into *key; false for none.
    virtual bool KeyFromFileName(const cIGZString *name, cGZPersistResourceKey *key, cIGZUnknown *segment) = 0;
    // 5: the file name of a key, into *out, and its type's extension into *extension; false for none.
    virtual bool FileNameFromKey(const cGZPersistResourceKey *key, cIGZString *out, cIGZString *extension,
                                 cIGZUnknown *segment) = 0;
};
