// The neighbourhood chooser's dialogs: preview, learn and import (lane 261223zk). Only what the game calls directly is
// hooked: the constructors, which give the objects our vtables, and the two free helpers with callers elsewhere.
#include "hook/hooks.h"
#include "ui/NeighborhoodPreviewParts.h"
#include "ui/cTSWinProcNeighborhoodImport.h"
#include "ui/cTSWinProcNeighborhoodLearn.h"
#include "ui/cTSWinProcNeighborhoodPreview.h"

// The constructors' names are aliases, which do not pull their objects into the link.
#pragma comment(linker, "/include:??0cTSWinProcNeighborhoodPreview@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcNeighborhoodLearn@@QAE@XZ")
#pragma comment(linker, "/include:??0cTSWinProcNeighborhoodImport@@QAE@XZ")

namespace {

const HookSpec kDialogHooks[] = {
    {"cTSWinProcNeighborhoodPreview_Constructor", 0x7cf1ac, 32, 0x8f685a8b,
     const_cast<uint8_t *>(&cTSWinProcNeighborhoodPreview_Constructor)},
    {"cTSWinProcNeighborhoodLearn_Constructor", 0x7d0560, 32, 0xc2f2c95d,
     const_cast<uint8_t *>(&cTSWinProcNeighborhoodLearn_Constructor)},
    {"cTSWinProcNeighborhoodImport_Constructor", 0x7d14be, 32, 0xb8625c06,
     const_cast<uint8_t *>(&cTSWinProcNeighborhoodImport_Constructor)},
};
REGISTER_HOOKS(kDialogHooks);

const HookSpec kPartsHooks[] = {
    {"NeighborhoodPreviewParts_GetChildCaption", 0x935140, 32, 0x7e54a040,
     reinterpret_cast<void *>(&nhood_preview::GetChildCaption)},
    {"NeighborhoodPreviewParts_IsChildEnabled", 0x935174, 32, 0x9f89c593,
     reinterpret_cast<void *>(&nhood_preview::IsChildEnabled)},
};
REGISTER_HOOKS(kPartsHooks);

} // namespace
