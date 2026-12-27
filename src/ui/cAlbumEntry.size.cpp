// nTSUI::cAlbumEntry (src/ui/cAlbumEntry.h). Built /O1 as the game's.
#include "ui/cAlbumEntry.h"

#pragma comment(linker, "/alternatename:_ts2_nTSUI_cAlbumEntry_vftable=??_7cAlbumEntry@nTSUI@@6B@")
#pragma comment(linker, "/alternatename:_nTSUI_cAlbumEntry_Constructor=??0cAlbumEntry@nTSUI@@QAE@XZ")
#pragma comment(linker, "/alternatename:_nTSUI_cAlbumEntry_Destructor=??1cAlbumEntry@nTSUI@@UAE@XZ")

namespace nTSUI {

cAlbumEntry::cAlbumEntry() {}

cAlbumEntry::~cAlbumEntry() {}

// 0x60a5ed
cIGZUnknown *__cdecl cAlbumEntry::Create() { return new cAlbumEntry; }

bool cAlbumEntry::QueryInterface(uint32_t riid, void **out)
{
    if (riid != 1 && riid != kIid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cAlbumEntry::AddRef() { return ++mRefCount; }

uint32_t cAlbumEntry::Release()
{
    if (mRefCount > 1) return --mRefCount;
    delete this;
    return 0;
}

} // namespace nTSUI

using Adapters = cAlbumEntryAdapters;
bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **out)
{
    return self->Self::QueryInterface(riid, out);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~cAlbumEntry();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
void __fastcall Adapters::SetTitle(Self *self, void *, const char *title) { self->Self::SetTitle(title); }
void __fastcall Adapters::SetFamilyName(Self *self, void *, const char *name) { self->Self::SetFamilyName(name); }
void __fastcall Adapters::SetTime(Self *self, void *, const uint32_t *seconds) { self->Self::SetTime(seconds); }
void __fastcall Adapters::SetDate(Self *self, void *, const appbase::cRZDate *date) { self->Self::SetDate(date); }
void __fastcall Adapters::SetThumbnailFilename(Self *self, void *, const char *name)
{
    self->Self::SetThumbnailFilename(name);
}
void __fastcall Adapters::SetSnapshot(Self *self, void *, const char *name) { self->Self::SetSnapshot(name); }
void __fastcall Adapters::SetText(Self *self, void *, const char *text) { self->Self::SetText(text); }
void __fastcall Adapters::SetTextResourceId(Self *self, void *, uint32_t id) { self->Self::SetTextResourceId(id); }
