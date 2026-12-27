#pragma once
#include "gz/PadSlots.h"
#include "gz/cIGZUnknown.h"
#include "gz/cRZAutoRefCount.h"
#include "misc/UtilitiesC.h"
#include "rz/GameAllocator.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cITSNewNeighborhoodSpecification.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSString.h"
#include "ui/cTSUIPropertyTable.h"

#include <cstdint>
#include <vector>

class cIGZBuffer;
class cIGZLegacyImage;
class cIGZPersistResourceManager;
class cIGZScriptableControlSet;
class cIGZWinGen;
class cITSGameStateController;
class cITSTutorialEpisodeInfo;
class cITSNeighborhoodManager;
class cITSUIServiceManager;
struct ServiceRefVector;
class cRZRandom;

namespace ifaces {
class cIGZWin;
class cIGZWinMgr;
} // namespace ifaces

// What the neighbourhood chooser (cTSWinProcNeighborhoodMainMenu), its cells (cTSWinProcNeighborhoodThumbnail) and the
// new-neighbourhood dialog (cTSWinProcNeighborhoodCreateNeighborhood) share.

// ---- Interfaces of classes that are not reimplemented yet ----

// The UI's thumbnail service (cTSUIThumbnailService), for its neighbourhood pictures.
class cITSNeighborhoodThumbnailSource : public padslots::PadAfter<cIGZUnknown, 48> {
public:
    // Slot 51: the picture, scaled. Slot 52: as it is stored.
    virtual bool GetScaledNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t width, uint32_t height, uint32_t iid,
                                                void **out) = 0;
    virtual bool GetNeighborhoodThumbnail(cITSNeighborhoodInfo *info, uint32_t iid, void **out) = 0;
};

namespace nhood_ui {

// The kinds of neighbourhood the dialogs tell apart (cITSNeighborhoodInfo::GetKind). All but the main ones belong to a main
// neighbourhood, whose file prefix they have.
enum Kind : uint32_t {
    kMainNeighborhood = 1,
    kUniversity = 2,
    kDowntown = 3,
    kTemplate = 4, // what new ones are made from: its category says for which kind
    kFirstVacation = 5,
    kLastVacation = 7,
};

constexpr uint32_t kStringGroup = 0x7f3a262a;
constexpr uint32_t kImageGroup = 0x499db772;
constexpr uint32_t kDefaultPicture = 0xccc30155; // for a neighbourhood without one
constexpr uint32_t kLayoutScript = 0xcc870a1b;   // holds which script lays out which kind's dialog

// A text of the game's string tables.
struct TableText : cTSString {
    TableText(uint16_t table, uint16_t entry, uint32_t group = kStringGroup)
    {
        Construct(table, entry, group, kStringTableType);
    }
};

// Loads the properties of the layout script's window `windowId`: which script lays out each kind's dialog, and more.
void LoadLayoutProperties(uint32_t windowId, cTSUIPropertyTable &properties);

// The property `format` names for this kind and category, as "Script_1_0".
cRZString PropertyName(const char *format, uint32_t kind, uint32_t category);

// The window manager, held.
class WindowManagerRef {
public:
    WindowManagerRef() { mHolder.QueryWithIdsA(); }
    ~WindowManagerRef() noexcept(false) { mHolder.ReleaseObject(); }
    WindowManagerRef(const WindowManagerRef &) = delete;
    WindowManagerRef &operator=(const WindowManagerRef &) = delete;
    ifaces::cIGZWinMgr *Get() const;
    ifaces::cIGZWinMgr *operator->() const { return Get(); }
    explicit operator bool() const { return mHolder.mObject != nullptr; }
    ifaces::cIGZWin *GetMainWindow() const;

private:
    ServiceQueryHolder mHolder{};
};

// The UI's services, held.
class UIServicesRef {
public:
    UIServicesRef() { mHolder.AcquireUIServiceManagerRef(); }
    ~UIServicesRef() noexcept(false) { mHolder.ReleaseObject(); }
    UIServicesRef(const UIServicesRef &) = delete;
    UIServicesRef &operator=(const UIServicesRef &) = delete;
    cITSUIServiceManager *Get() const { return static_cast<cITSUIServiceManager *>(mHolder.mObject); }
    cITSNeighborhoodThumbnailSource *Thumbnails() const; // null without the services or that one

private:
    ScopedRef mHolder{};
};

// Gives `window` the keyboard focus.
void FocusWindow(ifaces::cIGZWin *window);

cITSNeighborhoodManager *NeighborhoodManager();
cITSGameStateController *GameStateController();
cIGZPersistResourceManager *ResourceManager();

// A message of this type, and the message server's queue for it.
cRZAutoRefCount<cRZMessage2Standard> NewMessage(uint32_t type);
void PostMessage(const cRZAutoRefCount<cRZMessage2Standard> &message);

// Neighbourhoods, as the neighbourhood manager lists them (on the game's heap).
using NeighborhoodList = std::vector<cRZAutoRefCount<cITSNeighborhoodInfo>, GZServiceAllocator<cRZAutoRefCount<cITSNeighborhoodInfo>>>;
static_assert(sizeof(NeighborhoodList) == 12, "the game's vector");
inline ServiceRefVector *AsServiceList(NeighborhoodList &list) { return reinterpret_cast<ServiceRefVector *>(&list); }

using SpecificationList = std::vector<cRZAutoRefCount<cITSNewNeighborhoodSpecification>,
                                      GZServiceAllocator<cRZAutoRefCount<cITSNewNeighborhoodSpecification>>>;
static_assert(sizeof(SpecificationList) == 12, "the game's vector");

// The UI image `id` into `image`, which lets go of what it held.
void LoadPicture(uint32_t id, cRZAutoRefCount<cIGZBuffer> &image);
// `picture` scaled to `window`'s size, into `scaled` (null when that fails).
void ScaleToWindow(cIGZBuffer *picture, ifaces::cIGZWin *window, cRZAutoRefCount<cIGZBuffer> &scaled);

// The window a script built, taken from its parent: the face that takes a window procedure, or null.
cRZAutoRefCount<cIGZWinGen> TakeDialogWindow(cIGZScriptableControlSet *controls);

// 0x1b8ceb (0x1b8ce6 jumps to it; a method of cRZRandom, which only the chooser's pictures call): between `min` and `max`,
// the latter excluded, by the mean of four draws, so mostly near the middle.
int32_t RandomSint32RangeNearMiddle(cRZRandom &random, int32_t min, int32_t max);

} // namespace nhood_ui
