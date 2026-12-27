// cHitTrackDataBlock (lane 261223o): see cHitTrackDataBlock.h. The game built this module for size (/O1).
#include "audio/cHitTrackDataBlock.h"

#include "app/FileSystemService.h"
#include "app/IniFile.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZFileName.h"

// 0x9c5979
void __cdecl GetAppDirectory(cRZString &out)
{
    out.mString = CachedFileSystem()->AppDirectory();
}

// slot 0, 0xb2e29e
bool cHitTrackDataBlock::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != cIHitTrackDataBlock::kIid) return false;
    *out = this;
    AddRef();
    return true;
}

// slot 2, 0xb2e3e7
uint32_t cHitTrackDataBlock::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

// slot 5, 0xb2d875
bool cHitTrackDataBlock::FindTrack(uint32_t id, uint32_t *offset)
{
    const auto track = mTracks.find(id);
    if (track == mTracks.end()) return false;
    *offset = track->second;
    return true;
}

// slot 7, 0xb2e4a8
bool cHitTrackDataBlock::SetData(const uint8_t *data, uint32_t size)
{
    mData = data;
    mSize = size;
    return true;
}

// slot 8, 0xb2d321
bool cHitTrackDataBlock::AddTrack(uint32_t id, uint32_t offset)
{
    mTracks[id] = offset;
    return true;
}

// slot 10, 0xb2e4bb
void cHitTrackDataBlock::SetFileName(const cIGZString &name)
{
    mFileName.Copy(name);
    if (cRZFileName(mFileName).GetDrive()->IsEmpty()) {
        cRZString directory;
        GetAppDirectory(directory);
        char path[260];
        // DEVIATION(ub-fix): 0xb2e53c takes the buffer as it is when the name goes above the root or does not fit
        if (inifile::CombinePath(path, mFileName.ToChar(), sizeof(path), directory.ToChar())) mFileName = path;
    }
    rzstring::UpperCase(mFileName);
}
