#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZCommandGenerator;
class cIGZCommandServer;
class cIGZLua5;
class cIGZString;

// cIGZLua5CommandGenerator (iid 0x2bd144df, 5 slots): a command generator whose commands Lua scripts call, as functions of one
// global table. RVAs are cGZLua5CommandGenerator's bodies.
class cIGZLua5CommandGenerator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x2bd144df;

    virtual cIGZCommandGenerator *GetCommandGenerator() = 0; // slot 3 (folded 0x1490a0): not counted
    // The table is made when the interpreter has no global of that name; false when it has one that is not a table.
    virtual bool Init(cIGZCommandServer *server, cIGZLua5 *lua5, const cIGZString &tableName) = 0; // slot 4 (0xc7b210)
};
