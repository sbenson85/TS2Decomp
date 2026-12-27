// nTSUI::cAlbum (src/ui/cAlbum.h). Built /O1 as the game's.
#include "ui/cAlbum.h"

#include "gz/cIGZCOM.h"
#include "rz/StaticGetters.h"

#pragma comment(linker, "/alternatename:_ts2_nTSUI_cAlbum_vftable=??_7cAlbum@nTSUI@@6B@")
#pragma comment(linker, "/alternatename:_nTSUI_cAlbum_Constructor=??0cAlbum@nTSUI@@QAE@XZ")
#pragma comment(linker, "/alternatename:_nTSUI_cAlbum_Destructor=??1cAlbum@nTSUI@@UAE@XZ")

namespace nTSUI {

cAlbum::cAlbum() {}

cAlbum::~cAlbum() {}

cAlbum *__cdecl cAlbum::Create() { return new cAlbum; }

bool cAlbum::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cAlbum::AddRef() { return ++mRefCount; }

uint32_t cAlbum::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

cIAlbumEntry *cAlbum::GetEntry(uint32_t index) { return index < mEntryCount ? mEntries[index].Get() : nullptr; }

bool cAlbum::AddEntry(cIAlbumEntry *entry, int32_t index)
{
    if (!entry) return false;
    const uint32_t position = index < 0 ? mEntryCount : uint32_t(index);
    mEntries.insert(mEntries.begin() + position, cRZAutoRefCount<cIAlbumEntry>(entry));
    ++mEntryCount;
    return true;
}

bool cAlbum::CreateEntry(int32_t index)
{
    cRZAutoRefCount<cIAlbumEntry> entry;
    GZCOM()->GetClassObject(cIAlbumEntry::kClassId, cIAlbumEntry::kIid, entry.AsPPVoid());
    return cAlbum::AddEntry(entry.Get(), index);
}

bool cAlbum::RemoveEntry(int32_t index)
{
    if (mEntryCount == 0) return false;
    mEntries.erase(mEntries.begin() + index);
    --mEntryCount;
    return true;
}

bool cAlbum::ClearEntries()
{
    mEntries.clear();
    mEntryCount = 0;
    return true;
}

bool cAlbum::CollectPictureNames(PictureNames *names)
{
    const auto add = [names](const cIGZString &fileName) {
        const cRZString name(fileName);
        if (!name.IsEmpty()) names->push_back(cRZAutoRefCount<cRZString>(new cRZString(name)));
    };
    for (uint32_t i = 0; i < mEntryCount; ++i) {
        cIAlbumEntry *const entry = mEntries[i].Get();
        if (!entry) continue;
        add(*entry->GetSnapshot());
        add(*entry->GetThumbnailFilename());
    }
    return true;
}

bool cAlbum::SetStyle(uint32_t style)
{
    mStyle = style;
    return true;
}

} // namespace nTSUI
