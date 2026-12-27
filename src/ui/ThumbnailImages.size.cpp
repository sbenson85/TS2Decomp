// The images of the pick lists' cells (src/ui/ThumbnailImages.h).
#include "ui/ThumbnailImages.h"

#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZBuffer.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h"
#include "ui/cTSUIThumbnailService.h"

namespace {

constexpr uint32_t kImageType = 0x856ddbac;
constexpr uint32_t kObjectPicture = 1; // the instance of an object's own picture in its package

bool HasSize(const ThumbnailSize &size) { return size.width > 0 && size.height > 0; }

} // namespace

bool __cdecl GetObjectImage(cITSObject *item, void **image, const ThumbnailSize *size, bool drawnAnew)
{
    if (!item || !image) return false;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return false;

    cITSObjectFileRef *const package = item->GetObjectInfo()->GetSourceFileRef();
    const cGZPersistResourceKey key{kImageType, package ? package->GetGroup() : 0, kObjectPicture, 0};
    constexpr uint32_t kIid = cIGZBuffer::kIid;
    if (!HasSize(*size)) {
        if (package && thumbnails->GetKeyThumbnail(&key, kIid, image)) return true;
        return thumbnails->RenderObjectThumbnail(item, kIid, image);
    }
    const auto width = static_cast<uint32_t>(size->width);
    const auto height = static_cast<uint32_t>(size->height);
    if (package && thumbnails->GetResourceThumbnail(&key, width, height, kIid, image, true)) return true;
    if (drawnAnew) return thumbnails->GetScaledSceneThumbnail(item, width, height, kIid, image);
    return thumbnails->RenderScaledObjectThumbnail(item, width, height, kIid, image, true, 0);
}

bool __cdecl GetSelectorImage(cITSObjectSelector *selector, void **image, const ThumbnailSize *size)
{
    if (!selector || !image) return false;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return false;
    bool isPrebuilt = true;
    if (!HasSize(*size)) return thumbnails->GetCatalogThumbnail(&isPrebuilt, selector, cIGZBuffer::kIid, image, 0);
    return thumbnails->GetScaledCatalogThumbnail(&isPrebuilt, selector, static_cast<uint32_t>(size->width),
                                                 static_cast<uint32_t>(size->height), cIGZBuffer::kIid, image, true, 0);
}
