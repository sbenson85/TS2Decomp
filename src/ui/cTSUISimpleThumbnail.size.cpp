// The one-item picture of the pet dialogs (src/ui/cTSUISimpleThumbnail.h). Built /O1 as the game's.
#include "ui/cTSUISimpleThumbnail.h"

#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "ui/ItemImages.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h"

#pragma comment(linker, "/alternatename:_cTSUISimpleThumbnail_Constructor=??0cTSUISimpleThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSUISimpleThumbnail_Destructor=??1cTSUISimpleThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSUISimpleThumbnail_vftable=??_7cTSUISimpleThumbnail@@6B@")

cTSUISimpleThumbnail::cTSUISimpleThumbnail() {}

cTSUISimpleThumbnail::~cTSUISimpleThumbnail() {}

void cTSUISimpleThumbnail::Attach(ifaces::cIGZWin *window, uint32_t pictureId, uint32_t maskId)
{
    window->GetChildInterfaceRecursive(pictureId, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    if (maskId == 0) return;
    cRZAutoRefCount<cIGZWinBitmap> shape;
    if (window->GetChildInterfaceRecursive(maskId, cIGZWinBitmap::kIID, shape.AsPPVoid())) {
        shape->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    }
}

int32_t cTSUISimpleThumbnail::GetWidth() const { return SizeOfPicture(mPicture.Get()).width; }

int32_t cTSUISimpleThumbnail::GetHeight() const { return SizeOfPicture(mPicture.Get()).height; }

ThumbnailSize cTSUISimpleThumbnail::GetSize() const { return SizeOfPicture(mPicture.Get()); }

void cTSUISimpleThumbnail::SetImage(cIGZBuffer *image)
{
    if (!mPicture) return;
    if (mMask && image != nullptr) ui_image::ApplyAlphaMask(mMask.Get(), image);
    mPicture->SetImage(reinterpret_cast<cIGZLegacyImage *>(image));
    static_cast<ifaces::cIGZWin *>(mPicture->GetWindow())->SetVisible(image != nullptr);
}

void cTSUISimpleThumbnail::SetItem(cIGZUnknown *item)
{
    cRZAutoRefCount<cIGZBuffer> image;
    if (item != nullptr) {
        const ThumbnailSize size = GetSize();
        GetItemImage(item, image.AsPPVoid(), &size);
    }
    SetImage(image.Get());
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSUISimpleThumbnailAdapters;

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) ::operator delete(self, sizeof(Self));
    return self;
}
void __fastcall Adapters::Attach(Self *self, void *, ifaces::cIGZWin *window, uint32_t pictureId, uint32_t maskId)
{
    self->Attach(window, pictureId, maskId);
}
void __fastcall Adapters::SetItem(Self *self, void *, cIGZUnknown *item) { self->SetItem(item); }
void __fastcall Adapters::SetImage(Self *self, void *, cIGZBuffer *image) { self->SetImage(image); }
int32_t __fastcall Adapters::GetWidth(Self *self) { return self->GetWidth(); }
int32_t __fastcall Adapters::GetHeight(Self *self) { return self->GetHeight(); }
ThumbnailSize *__fastcall Adapters::GetSize(Self *self, void *, ThumbnailSize *size)
{
    *size = self->GetSize();
    return size;
}
