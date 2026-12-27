#pragma once
// cITSCameraParserState: the camera configuration's parser state (class 0xcb12bac8 queried as 0x8b131547; factory
// 0xb44df0). The face is the object's +0x2c subobject (vtable 0xe852e4); the camera controller manager keeps it at +0x2c
// and drives it: Init and RegisterCommands when the manager starts, ClearDefinitions / ApplyDefinitions around each run
// of the configuration files, Shutdown when it stops.
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cITSCameraControllerManager;
namespace nGZCommandParser {
class cIBaseParser;
} // namespace nGZCommandParser

class cITSCameraParserState : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x8b131547;
    static constexpr uint32_t kClassId = 0xcb12bac8;

    virtual bool Init() = 0;                                                     // 3 0xb44e60
    virtual bool Shutdown() = 0;                                                 // 4 0xb453d0
    virtual void ClearDefinitions() = 0;                                         // 5 0xb43f80
    virtual void ApplyDefinitions(cITSCameraControllerManager *manager) = 0;     // 6 0xb43dd0
    // A camera type a `camera <name> <type>` line or a `type` command may name: the controller class made for it.
    virtual void RegisterCameraType(const char *name, uint32_t classId) = 0;     // 7 0xb43bb0
    virtual void RegisterCommands(nGZCommandParser::cIBaseParser *parser) = 0;   // 8 0xb45110
};
