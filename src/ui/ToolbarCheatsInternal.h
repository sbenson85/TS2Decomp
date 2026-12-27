#pragma once
// What the source files of the user interface's cheats (ToolbarCheats.h) share.
#include "app/AppServices2.h"
#include "game/vtable.h"      // As
#include "gz/CommandParser.h" // cError
#include "gz/cArguments.h"
#include "gz/cGZAny.h"
#include "gz/cGZPropertyManager.h"
#include "gz/cIBaseParser.h"
#include "rz/cRZStd.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ui/ToolbarCheats.h"
#include "ui/cTSMainToolbarInternal.h"
#include "ui/cTSUINotificationService.h"
#include "ui/cTSUIServiceManager.h"

#include <cstdint>

namespace toolbarcheats {

constexpr uint32_t kNeighborhoodChooserMode = 0xebf16ba7;
constexpr uint32_t kNeighborhoodMode = 0xabea28c7;
constexpr uint32_t kLotMode = 0x0bea28c2;

inline cITSGameStateController *GameState()
{
    return As<cITSGameStateController>(TSGlobals()->GetGameStateController());
}

inline cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

// For the cheats of the neighbourhood view.
inline void RequireNeighborhoodMode()
{
    if (GameState()->GetModeId() == kNeighborhoodMode) return;
    // DEVIATION(prose): 0x770351, 0x770a9f, 0x770d11, 0x76f982 the game's own sentence is another one.
    throw nGZCommandParser::cError("this cheat works in the neighborhood view only\n");
}

inline bool EvalBool(cCheatCommand &cheat, const char *text)
{
    return static_cast<nGZCommandParser::cIBaseParser *>(cheat.GetParser())->EvalBool(text);
}

using Message = cRZAutoRefCount<cIGZMessage2Standard>;

inline void Post(const Message &message) { toolbar::MessageServer()->MessagePost(message.Get(), false); }

// The game's settings.
class Settings {
public:
    Settings() { AcquireSettingsService(&mService); }
    ~Settings() { mService.ReleaseObject(); }
    Settings(const Settings &) = delete;
    Settings &operator=(const Settings &) = delete;

    explicit operator bool() const { return mService.mObject != nullptr; }
    void Set(const char *name, bool on)
    {
        const GZServiceString key(name);
        gz::AnyBoolean value(on);
        static_cast<cIGZPropertySetString *>(mService.mObject)->SetProperty(&key, &value);
    }

private:
    ScopedRef mService;
};

// The user interface's services, held.
class UIServices {
public:
    UIServices() { mService.AcquireUIServiceManagerRef(); }
    ~UIServices() { mService.ReleaseObject(); }
    UIServices(const UIServices &) = delete;
    UIServices &operator=(const UIServices &) = delete;

    cITSUINotificationService *Notifications() const
    {
        return static_cast<cITSUINotificationService *>(static_cast<cITSUIServiceManager *>(mService.mObject)->GetService0());
    }

private:
    ScopedRef mService;
};

// A line for the log service.
template <class... Values>
void Log(uint32_t line, const char *channel, int32_t level, const char *format, Values... values)
{
    constexpr const char *kSourceFile = "C:\\dev\\sims2remaster\\DL\\TS\\TSUID\\source\\TSUICheats.cpp";
    constexpr uint32_t kReportOnly = 8;
    cRZStd log(kReportOnly, kSourceFile, line);
    log.Report(channel, level, format, values...);
}

} // namespace toolbarcheats
