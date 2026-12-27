#pragma once
// What the cTSMainToolbar source files share: the services they ask, the messages they send and the buttons' sounds.
#include "app/AppServices2.h" // AcquireTestingService
#include "game/owned.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cGZSndSys.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/GscObjectTable.h"
#include "rz/RZMessageServer.h" // GetCachedMessageServer
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h" // TSGlobals
#include "rz/StaticGetters2.h" // GetCachedSimulator
#include "rz/cRZMessage2Standard.h"
#include "sg/SgSystemService.h" // GetCachedStateService
#include "sg/cITSCameraControllerManager.h"
#include "sg/cITSSGSystem.h"
#include "sg/cTSCameraSmoothSims1Controller.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"

#include <cstdint>

// The keys of the user interface's sounds, by the name each is made from.
TS2_OWNED_STATIC(uint32_t, 10de54c); // ui_button_ffw
TS2_OWNED_STATIC(uint32_t, 10de550); // ui_button_fw
TS2_OWNED_STATIC(uint32_t, 10de554); // ui_button_pause
TS2_OWNED_STATIC(uint32_t, 10de558); // ui_button_play
TS2_OWNED_STATIC(uint32_t, 10de58c); // ui_softwindow_open
TS2_OWNED_STATIC(uint32_t, 10de590); // ui_softwindow_close
TS2_OWNED_STATIC(uint32_t, 10de594); // ui_hardwindow_open
TS2_OWNED_STATIC(uint32_t, 10de598); // ui_hardwindow_close

// The cameras' first uses: each has to reach its place at once the first time.
TS2_OWNED_STATIC(bool, 10dc598); // the build camera's (SetBuildMode)
TS2_OWNED_STATIC(bool, 10dc599); // the ceiling camera's (SetCeilingMode)

namespace toolbar {

inline nTSSG::cITSSGSystem *SceneSystem() { return static_cast<nTSSG::cITSSGSystem *>(nTSSG::GetCachedStateService()); }
inline cITSCameraControllerManager *Cameras()
{
    return static_cast<cITSCameraControllerManager *>(SceneSystem()->GetViewService());
}
inline cITSSimulator *Simulator() { return static_cast<cITSSimulator *>(GetCachedSimulator()); }
// The lot's objects; null without a game.
inline ifaces::GscObjectTable *ObjectTable()
{
    cITSGlobals *const globals = TSGlobals();
    return globals ? globals->GetObjectTable() : nullptr;
}
inline cITSGameStateController *GameState() { return static_cast<cITSGameStateController *>(GetGameStateController()); }
inline cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

// The lot's camera, when the active one is of that kind; counted.
inline cITSCameraSmoothSims1Controller *AcquireLotCamera()
{
    void *camera = nullptr;
    cTSMainToolbar::QueryCameraInterface(&camera, Cameras()->GetActiveController(), cITSCameraSmoothSims1Controller::kIid);
    return static_cast<cITSCameraSmoothSims1Controller *>(camera);
}

inline void PlayButtonSound(uint32_t key)
{
    if (auto *const sound = static_cast<cIGZSndSys *>(GetCachedSoundProbe())) sound->PostEvent(1, key, 0, 0, 0);
}

// A new message of type `id`.
inline cRZAutoRefCount<cIGZMessage2Standard> NewMessage(uint32_t id)
{
    cRZAutoRefCount<cIGZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(id);
    return message;
}

// The service that keeps the settings and tells who asked of their changes.
class SettingsManager {
public:
    SettingsManager() { as2::AcquireTestingService(mService); }
    ~SettingsManager() { mService.ReleaseObject(); }
    SettingsManager(const SettingsManager &) = delete;
    SettingsManager &operator=(const SettingsManager &) = delete;

    explicit operator bool() const { return mService.mObject != nullptr; }
    cIGZPropertyManagerString *operator->() const { return static_cast<cIGZPropertyManagerString *>(mService.mObject); }

private:
    ScopedRef mService;
};

// A text of the game's string tables.
class TableText : public cTSString {
public:
    static constexpr uint32_t kGroup = 0x7fa7dc7c; // the game's own texts
    TableText(uint32_t table, uint32_t entry, uint32_t group = kGroup)
    {
        Construct(static_cast<uint16_t>(table), static_cast<uint16_t>(entry), group, kStringTableType);
    }
    const char *ToChar() const { return mString.ToChar(); }
};

} // namespace toolbar
