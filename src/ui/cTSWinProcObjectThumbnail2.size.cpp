// cTSWinProcObjectThumbnail2 (src/ui/cTSWinProcObjectThumbnail2.h).
#include "ui/cTSWinProcObjectThumbnail2.h"

#include "game/vtable.h"
#include "gz/cIGZBuffer.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZString.h"
#include "ts/NeighborQueries.h" // PersonDataOf
#include "ts/ObjectQueries.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cIGZLegacyImage.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcObjectThumbnail2_vftable=??_7cTSWinProcObjectThumbnail2@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcObjectThumbnail2_Constructor=??0cTSWinProcObjectThumbnail2@@QAE@XZ")

cTSWinProcObjectThumbnail2::cTSWinProcObjectThumbnail2() {}

cTSWinProcObjectThumbnail2::~cTSWinProcObjectThumbnail2() noexcept {}

bool cTSWinProcObjectThumbnail2::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

void cTSWinProcObjectThumbnail2::SetObject(int32_t objectId, uint32_t index, bool refresh)
{
    mId = objectId;
    mItemIndex = index;
    mIsObject = true;
    if (refresh) Refresh();
}

void cTSWinProcObjectThumbnail2::SetPerson(int32_t personId, uint32_t index, bool refresh)
{
    mId = personId;
    mItemIndex = index;
    mIsObject = false;
    if (refresh) Refresh();
}

// The width (0x78129f) and the height (0x781264).
ThumbnailSize cTSWinProcObjectThumbnail2::GetPictureSize() const
{
    if (!mPicture) return {0, 0};
    auto *const window = static_cast<ifaces::cIGZWin *>(mPicture->GetWindow());
    return {window->GetWidth(), window->GetHeight()};
}

void cTSWinProcObjectThumbnail2::Refresh()
{
    if (!mPicture) return;
    cRZAutoRefCount<cIGZBuffer> image;
    cRZString name;
    if (mIsObject) {
        if (cITSObject *const object = ObjectOf(mId)) {
            const ThumbnailSize size = GetPictureSize();
            GetObjectImage(object, image.AsPPVoid(), &size, mDrawnAnew);
            if (object->GetObjectInfo()) object->GetNameInto(&name, false);
        }
    } else if (auto *const person = As<cITSObjectSelector>(PersonDataOf(static_cast<uint32_t>(mId)))) {
        const ThumbnailSize size = GetPictureSize();
        GetSelectorImage(person, image.AsPPVoid(), &size);
        person->CopyCatalogName(&name);
    }
    mPicture->SetImage(As<cIGZLegacyImage>(image.Get()));
    SetTooltip(&name);
}
