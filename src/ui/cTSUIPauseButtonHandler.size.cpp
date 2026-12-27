// cTSUIPauseButtonHandler (src/ui/cTSUIPauseButtonHandler.h). Built /O1 like the 0x77* UI code.
#include "ui/cTSUIPauseButtonHandler.h"

#include "rz/StaticGetters2.h"
#include "ui/cTSMainToolbar.h"

bool cTSUIPauseButtonHandler::OnCommand(uint32_t command, uint32_t)
{
    if (command != kUnpauseCommand) return false;
    // The toolbar is a cached service: before it exists the command is still taken, and nothing happens.
    if (void *const toolbar = GetCachedSingletonB()) static_cast<cITSMainToolbar *>(toolbar)->SetPaused(false, false);
    return true;
}
