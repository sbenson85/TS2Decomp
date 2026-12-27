#include "hook/hooks.h"
#include "sg/cLightRigAndCameraParserState.h"
// The light rig file's parser state and its commands (lane 261109d, scenegraph LG7g; src/sg/cLightRigAndCameraParserState.h).
// A real class since lane 261202a: the constructor and destructor are the compiler's (C names), so every state carries our
// tables; the deleting destructor 0x2c2130, the bodies 0x2c2b60 / 0x2c3ba0 and the faces' thunks are reached only through
// the image's vtables, which no live object carries, so they are trapped (db/status/cLightRigAndCameraParserState.jsonl),
// not hooked. AddRig (0x2c21a0, reached only from the lightrig command's slot 9) is hooked to ours. The commands are real
// classes since lane 261213z (Initialise builds ours), so the originals of their slots are trapped too.
namespace {

using nTSSG::cLightRigAndCameraParserState;

const HookSpec kHooks[] = {
    {"nTSSG_cLightRigAndCameraParserState_Construct", 0x2c1800, 32, 0xa41b3e01, 
     const_cast<uint8_t *>(&AN_cLightRigAndCameraParserState_Constructor)},
    {"nTSSG_cLightRigAndCameraParserState_Destruct", 0x2c1cb0, 32, 0x1cd12a05, 
     const_cast<uint8_t *>(&AN_cLightRigAndCameraParserState_Destructor)},
    {"nTSSG_cLightRigAndCameraParserState_AddRig", 0x2c21a0, 32, 0xd252db8b,
     const_cast<uint8_t *>(&AN_cLightRigAndCameraParserState_AddRig)},
};
REGISTER_HOOKS(kHooks);

} // namespace
