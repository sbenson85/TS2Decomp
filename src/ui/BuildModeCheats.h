#pragma once
// The cheat commands of the build mode. cTSMainToolbar::Start has the cheat console take them on. All keep cCheatCommand's
// fields and slots; only slots 4 (Execute), 5 (GetName) and 10 (GetDescription) are theirs, and the four that delete a
// kind of wall or the awnings share what Execute does. Outside the mode a cheat is for, it throws
// nGZCommandParser::cError. RVAs are 1.18.0.187; docs/subsystems/ui-game/main-toolbar-and-tools.md.
#include "ts/cCheatCommand.h"

#include <cstdint>

// `moveObjects <on|off>` (0xc bytes, vtable 0xdfb4b8): on a lot, any object may be moved or deleted, and tiles are not
// locked.
class cMoveObjectsCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x774441
    const char *GetName() override;                             // slot 5: 0x7744d4
    const char *GetDescription() override;                      // slot 10: 0x774216
};
static_assert(sizeof(cMoveObjectsCheat) == 0xc);

// `deleteAllWalls` (0xc bytes, vtable 0xdfb540): the walls proper.
class cDeleteAllWallsCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x774380
    const char *GetName() override;                             // slot 5: 0x7744c8
    const char *GetDescription() override;                      // slot 10: 0x774205
};
static_assert(sizeof(cDeleteAllWallsCheat) == 0xc);

// `deleteAllFences` (0xc bytes, vtable 0xdfb5ac).
class cDeleteAllFencesCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x77425b
    const char *GetName() override;                             // slot 5: 0x7744b6
    const char *GetDescription() override;                      // slot 10: 0x7741f3
};
static_assert(sizeof(cDeleteAllFencesCheat) == 0xc);

// `deleteAllHalfwalls` (0xc bytes, vtable 0xdfb604).
class cDeleteAllHalfwallsCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x77429a
    const char *GetName() override;                             // slot 5: 0x7744bc
    const char *GetDescription() override;                      // slot 10: 0x7741f9
};
static_assert(sizeof(cDeleteAllHalfwallsCheat) == 0xc);

// `deleteAllAwnings` (0xc bytes, vtable 0xdfb678).
class cDeleteAllAwningsCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x77421c
    const char *GetName() override;                             // slot 5: 0x7744b0
    const char *GetDescription() override;                      // slot 10: 0x7741ed
};
static_assert(sizeof(cDeleteAllAwningsCheat) == 0xc);

// `deleteAllObjects <doors|windows|stairs>` (0xc bytes, vtable 0xdfb6d4): in the buy mode as well.
class cDeleteAllObjectsCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x7742d9
    const char *GetName() override;                             // slot 5: 0x7744c2
    const char *GetDescription() override;                      // slot 10: 0x7741ff
};
static_assert(sizeof(cDeleteAllObjectsCheat) == 0xc);

// `individualRoofSlopeAngle <degrees>` (0xc bytes, vtable 0xdfb750): the slope for single roofs, in any mode. The cheat
// roofSlopeAngle (cRoofSlopeFactorCheat, world/cWorldDB.h) is the one for all the lot's roofs.
class cIndividualRoofSlopeFactorCheat : public cCheatCommand {
public:
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4: 0x7743bf
    const char *GetName() override;                             // slot 5: 0x7744ce
    const char *GetDescription() override;                      // slot 10: 0x774210 (folded with cRoofSlopeFactorCheat's)
};
static_assert(sizeof(cIndividualRoofSlopeFactorCheat) == 0xc);

namespace buildmodecheats {

// The kinds of object (cITSObject::ObjectKind) that deleteAllObjects can delete.
enum class DeletedKind : int32_t {
    Doors = 8,
    Windows = 9,
    Stairs = 10,
};

// 0x7744da (__cdecl): the seven commands to the cheat console.
void __cdecl RegisterCheats();

// What the cheats do, each as one step of the build mode's undo but for the awnings, which are gone for good. All __cdecl.
void __cdecl DeleteAllWalls();                    // 0x774018: the awnings that hang on them go along
void __cdecl DeleteAllFences();                   // 0x773aa7
void __cdecl DeleteAllHalfwalls();                // 0x773c89
void __cdecl DeleteAllAwnings();                  // 0x7738ac
void __cdecl DeleteAllObjects(DeletedKind kind);  // 0x773e56: those that may be moved

} // namespace buildmodecheats
