#include "hook/hooks.h"
#include "sg/cTSCameraParserState.h"

// The camera configuration's parser state and its commands (lane 261125j; src/sg/cTSCameraParserState.h). Both factories
// make ours, so the constructor, the destructor and every slot of the state are in effect through them. The commands are
// made with the game's vtables, so their own slots are hooked here. 0xb45010 (shared_vf_b45010) is the plain commands'
// slot 3: its eleven references in the image are the slot 3 entries of these commands' vtables and nothing else (one
// family, all made by our RegisterCommands and SetContext), so it is hooked.
namespace {

using namespace nTSCameraParser;

#define CMD(cls, fn) MemberAddress(&cls::fn)

const HookSpec kHooks[] = {
    {"cTSCameraParserState_Create", 0xb44df0, 32, 0xeaeec143, reinterpret_cast<void *>(&cTSCameraParserState::Create)},
    {"nTSSG_cCameraParserState_Create", 0x357fd0, 32, 0xf0a7b85d, reinterpret_cast<void *>(&nTSSG::cCameraParserState::Create)},
    // A definition's (implicit) destructor (lane 261126n).
    {"cTSCameraParserState_Def_Destroy", 0xb438f0, 32, 0xc7ce807d, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::DestroyDef)},

    {"cDefCameraCommand_vf3", 0xb45040, 32, 0x3ed61978, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::DefSetContext)},
    {"cDefCameraCommand_vf4", 0xb442f0, 32, 0xf85e41ad, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::DefExecute)},
    {"cDefCameraCommand_vf5", 0xb44f30, 6, 0x99a78d6a, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::DefGetName)},
    {"cDefCameraCommand_vf9", 0xb44fd0, 32, 0x58ed6f5e, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::DefEndBlock)},
    {"cCameraCommand_vf3", 0xb45010, 32, 0xadb343ff, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdSetContext)},
    {"cTypeCommand_vf4", 0xb44be0, 32, 0xd7560886, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cTypeCommand>)},
    {"cTypeCommand_vf5", 0xb44fa0, 6, 0x62127745, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cTypeCommand>)},
    {"cZoomCommand_vf4", 0xb44ce0, 32, 0xec9aa743, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cZoomCommand>)},
    {"cZoomCommand_vf5", 0xb44fc0, 6, 0x482c5f13, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cZoomCommand>)},
    {"cFOVCommand_vf4", 0xb44560, 32, 0x24da8ae6, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cFOVCommand>)},
    {"cFOVCommand_vf5", 0xb44f40, 6, 0x28b17106, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cFOVCommand>)},
    {"cClipCommand_vf4", 0xb43fd0, 32, 0xcbd01692, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cClipCommand>)},
    {"cClipCommand_vf5", 0xb44f10, 6, 0xede8a861, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cClipCommand>)},
    {"cPitchCommand_vf4", 0xb447f0, 32, 0xcbd01692, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cPitchCommand>)},
    {"cPitchCommand_vf5", 0xb44f60, 6, 0x7d8008db, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cPitchCommand>)},
    {"cOrientationCommand_vf4", 0xb44680, 32, 0xf0409f94, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cOrientationCommand>)},
    {"cOrientationCommand_vf5", 0xb44f50, 6, 0x7e6f8812, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cOrientationCommand>)},
    {"cSmoothingCommand_vf4", 0xb44b50, 32, 0x81265853, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cSmoothingCommand>)},
    {"cSmoothingCommand_vf5", 0xb44f90, 6, 0x5f45ecf4, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cSmoothingCommand>)},
    {"cSlopeCommand_vf4", 0xb44ae0, 32, 0xc28fb036, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cSlopeCommand>)},
    {"cSlopeCommand_vf5", 0xb44f80, 6, 0x86204fee, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cSlopeCommand>)},
    {"cWheelCommand_vf4", 0xb44c70, 32, 0xc28fb036, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cWheelCommand>)},
    {"cWheelCommand_vf5", 0xb44fb0, 6, 0x7bc36d24, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cWheelCommand>)},
    {"cConstrainCommand_vf4", 0xb441b0, 32, 0xc54fa82a, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cConstrainCommand>)},
    {"cConstrainCommand_vf5", 0xb44f20, 6, 0x2f627362, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cConstrainCommand>)},
    {"cSetParamCommand_vf4", 0xb449d0, 32, 0x19478051, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdExecute<cSetParamCommand>)},
    {"cSetParamCommand_vf5", 0xb44f70, 6, 0x4ebbb71d, reinterpret_cast<void *>(&cTSCameraParserStateAdapters::CmdGetName<cSetParamCommand>)},
};
REGISTER_HOOKS(kHooks);

#undef CMD

} // namespace
