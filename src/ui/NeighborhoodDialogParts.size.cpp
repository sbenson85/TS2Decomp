#include "ui/NeighborhoodDialogParts.h"

#include "game/vtable.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZRandom.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSPersistSystem.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

namespace nhood_ui {

void LoadLayoutProperties(uint32_t windowId, cTSUIPropertyTable &properties)
{
    cRZAutoRefCount<cIGZScriptableControlSet> layout;
    if (LoadUIScript(kLayoutScript, nullptr, nullptr, layout.AsOut(), true))
        properties.LoadFromWindow(As<cIGZWin>(layout->FindWindowById(windowId)));
}

cRZString PropertyName(const char *format, uint32_t kind, uint32_t category)
{
    cRZString name;
    name.Sprintf(format, kind, category);
    return name;
}

ifaces::cIGZWinMgr *WindowManagerRef::Get() const { return As<ifaces::cIGZWinMgr>(mHolder.mObject); }

ifaces::cIGZWin *WindowManagerRef::GetMainWindow() const { return As<ifaces::cIGZWin>(Get()->GetMainWindow()); }

void FocusWindow(ifaces::cIGZWin *window)
{
    As<ifaces::cIGZWinMgr>(GetCachedServiceObjectD())->SetFocus(window);
}

cITSNeighborhoodManager *NeighborhoodManager()
{
    return As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
}

cITSGameStateController *GameStateController() { return static_cast<cITSGameStateController *>(GetGameStateController()); }

cIGZPersistResourceManager *ResourceManager()
{
    auto *const persist = static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
    return static_cast<cIGZPersistResourceManager *>(persist->GetResourceManager());
}

cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    return message;
}

void PostMessage(const cRZAutoRefCount<cRZMessage2Standard> &message)
{
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(message.Get(), false);
}

cITSNeighborhoodThumbnailSource *UIServicesRef::Thumbnails() const
{
    return Get() ? As<cITSNeighborhoodThumbnailSource>(Get()->GetService3()) : nullptr;
}

void LoadPicture(uint32_t id, cRZAutoRefCount<cIGZBuffer> &image)
{
    ui_image::LoadUIImageResource(id, cIGZBuffer::kIid, image.AsPPVoid(), kImageGroup);
}

void ScaleToWindow(cIGZBuffer *picture, ifaces::cIGZWin *window, cRZAutoRefCount<cIGZBuffer> &scaled)
{
    ui_image::ScaleBuffer(picture, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid, scaled.AsPPVoid(), 0);
}

cRZAutoRefCount<cIGZWinGen> TakeDialogWindow(cIGZScriptableControlSet *controls)
{
    cRZAutoRefCount<cIGZWinGen> host;
    auto *const window = controls ? As<ifaces::cIGZWin>(controls->GetWindowAt(0)) : nullptr;
    if (!window) return host;
    if (auto *const parent = As<ifaces::cIGZWin>(window->GetParent())) parent->RemoveChild(window);
    window->QueryInterface(cIGZWinGen::kIID, host.AsPPVoid());
    return host;
}

int32_t RandomSint32RangeNearMiddle(cRZRandom &random, int32_t min, int32_t max)
{
    uint64_t sum = 2; // rounds the mean
    for (int i = 0; i < 4; ++i) sum += random.RandomUint32Uniform();
    const uint32_t mean = static_cast<uint32_t>(sum / 4);
    // The width and the sum wrap at 32 bits, as in RandomSint32RangeUniform.
    const uint32_t width = static_cast<uint32_t>(max) - static_cast<uint32_t>(min);
    return static_cast<int32_t>(static_cast<uint32_t>((uint64_t{mean} * width) >> 32) + static_cast<uint32_t>(min));
}

} // namespace nhood_ui
