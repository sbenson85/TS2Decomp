// The images of what the pet dialogs show (src/ui/ItemImages.h). Built /O1 as the game's.
#include "ui/ItemImages.h"

#include "cas/AgeBits.h"
#include "cas/cTSMeshOverlayEntry.h"
#include "cas/cTSTextureOverlayEntry.h"
#include "gz/cIGZBuffer.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cIGZWin.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h" // GetThumbnailService
#include "ui/OverlayThumbnail.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cITSUIThumbnailFactoryCASContext.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIThumbnailService.h"

using namespace nTSCASCore;

namespace {

constexpr uint32_t kBufferIid = cIGZBuffer::kIid;

bool HasSize(const ThumbnailSize &size) { return size.width > 0 && size.height > 0; }

// What `item` answers for an interface, null without it (0x7d6066, 0x5b4484).
template <class T> cRZAutoRefCount<T> As(cIGZUnknown *item, uint32_t iid)
{
    cRZAutoRefCount<T> answer;
    item->QueryInterface(iid, answer.AsPPVoid());
    return answer;
}

} // namespace

bool __cdecl GetItemImage(cIGZUnknown *item, void **image, const ThumbnailSize *size)
{
    if (const auto behavior = As<cITSLearnedBehavior>(item, cITSLearnedBehavior::kIid)) {
        return GetBehaviorImage(behavior.Get(), image, size);
    }
    if (const auto texture = As<cITSTextureOverlayEntry>(item, cITSTextureOverlayEntry::kInterfaceId)) {
        return GetOverlayEntryImage(texture->GetSkinEntryBase(), image, size);
    }
    if (const auto mesh = As<cITSMeshOverlayEntry>(item, cITSMeshOverlayEntry::kInterfaceId)) {
        return GetOverlayImage(mesh.Get(), image, size);
    }
    if (const auto selector = As<cITSObjectSelector>(item, cTSObjectSelector::kInterfaceId)) {
        return GetSelectorImage(selector.Get(), image, size);
    }
    if (const auto object = As<cITSObject>(item, cTSObject::kIidITSObject)) {
        return GetObjectImage(object.Get(), image, size, false);
    }
    return false;
}

bool __cdecl GetBehaviorImage(cITSLearnedBehavior *behavior, void **image, const ThumbnailSize *size)
{
    if (!behavior || !image) return false;
    auto *const selector = reinterpret_cast<cITSObjectSelector *>(behavior->GetObjectData());
    if (!selector) return false;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return false;
    if (!HasSize(*size)) return thumbnails->GetPrebuiltThumbnail(selector, kBufferIid, image, 0);
    return thumbnails->GetScaledPrebuiltThumbnail(selector, static_cast<uint32_t>(size->width),
                                                  static_cast<uint32_t>(size->height), kBufferIid, image, 0, true);
}

bool __cdecl GetOverlayImage(cITSMeshOverlayEntry *overlay, void **image, const ThumbnailSize *size)
{
    return overlay && GetOverlayEntryImage(overlay->GetSkinEntryBase(), image, size);
}

bool __cdecl GetOverlayEntryImage(cITSSkinEntryBase *entry, void **image, const ThumbnailSize *size)
{
    if (!entry || !image) return false;
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return false;

    const cGZPersistResourceKey key = entry->GetKey();
    const uint32_t age = AgeFlagsToCode(entry->GetAge());
    const uint32_t gender = GenderFlagsToCode(entry->GetGender());
    const uint32_t species = SpeciesFlagsToCode(entry->GetSpecies());
    cRZAutoRefCount<cITSUIThumbnailFactoryCASContext> context;
    if (!CreateOverlayThumbnailContext(&key, age, gender, species, cITSUIThumbnailFactoryCASContext::kIid,
                                       context.AsPPVoid())) {
        return false;
    }
    context->SetKeepBody(false);
    if (!HasSize(*size)) {
        return thumbnails->GetThumbnailWithProperties(context.Get(), context->GetCacheKey(), kBufferIid, image, false);
    }
    cRZAutoRefCount<cIGZBuffer> drawn;
    return thumbnails->GetThumbnailWithProperties(context.Get(), context->GetCacheKey(), kBufferIid, drawn.AsPPVoid(),
                                                  false) &&
           ui_image::ScaleBuffer(drawn.Get(), size->width, size->height, kBufferIid, image, true);
}

ThumbnailSize SizeOfPicture(cIGZWinBitmap *picture)
{
    if (!picture) return {0, 0};
    auto *const window = static_cast<ifaces::cIGZWin *>(picture->GetWindow());
    return {static_cast<int32_t>(window->GetWidth()), static_cast<int32_t>(window->GetHeight())};
}
