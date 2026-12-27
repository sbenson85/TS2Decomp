// The picture of an object (src/ui/ObjectPicture.h).
#include "ui/ObjectPicture.h"

#include "game/vtable.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZPersistResourceManager.h" // cGZPersistResourceKey
#include "gz/cIGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h" // GetUIServiceManager
#include "ts/cTSObject.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSObjectSelector.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

namespace {

constexpr uint32_t kImageType = 0x856ddbac;
constexpr int32_t kColorFormat = 3; // of the empty image: colour with alpha

} // namespace

cITSUIThumbnailService *GetThumbnailService()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr;
}

cRZAutoRefCount<cIGZBuffer> MakeObjectPicture(cITSUIThumbnailService *thumbnails, cIGZWinBitmap *control,
                                              cITSObject *object, uint32_t instance)
{
    auto *const window = static_cast<ifaces::cIGZWin *>(control->GetWindow());
    const auto width = static_cast<uint32_t>(window->GetWidth());
    const auto height = static_cast<uint32_t>(window->GetHeight());

    cRZAutoRefCount<cIGZBuffer> shown;
    control->GetImage(cIGZBuffer::kIid, shown.AsPPVoid());
    if (!shown) {
        cRZAutoRefCount<cIGZBuffer> blank;
        GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, blank.AsPPVoid());
        const cGZColorType colors(kColorFormat);
        blank->Init(width, height, colors.format, colors.bits);
        control->SetImage(As<cIGZLegacyImage>(blank.Get()));
    }

    cRZAutoRefCount<cIGZBuffer> picture;
    if (cITSObjectFileRef *const package = object->GetObjectInfo()->GetSourceFileRef()) {
        const cGZPersistResourceKey key{kImageType, package->GetGroup(), instance, 0};
        if (thumbnails->GetResourceThumbnail(&key, width, height, cIGZBuffer::kIid, picture.AsPPVoid(), true)) return picture;
    }
    thumbnails->GetScaledSceneThumbnail(object, width, height, cIGZBuffer::kIid, picture.AsPPVoid());
    return picture;
}
