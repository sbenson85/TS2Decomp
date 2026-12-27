#pragma once
#include "gz/cIGZUnknown.h"

#include <cstdint>

class cIGZCommandParameterSet;
class cIGZString;

// cIGZCommandGenerator (iid 0x0b90251f, 7 slots): a source of commands a command server asks for them (the original calls
// such an object through this face only). RVAs are cGZLua5CommandGenerator's bodies.
class cIGZCommandGenerator : public cIGZUnknown {
public:
    static constexpr uint32_t kIid = 0x0b90251f;

    virtual bool Init() = 0;     // slot 3 (folded 0x147480)
    virtual bool Shutdown() = 0; // slot 4 (0xc7b430)
    // Makes a command available under its name. False when the id already stands for a command of another name.
    virtual bool RegisterCommand(uint32_t id, const cIGZString &name, const cIGZString &description) = 0; // slot 5 (0xc7ad20)
    // The only implementation (0xc7b010) reads just the first argument.
    virtual bool UnregisterCommand(uint32_t id, uint32_t unidentified2, uint32_t unidentified3) = 0; // slot 6
};

// The object that runs the commands its generators announce. Nothing in the image implements it (it is handed to
// cIGZLua5CommandGenerator::Init), so only the three slots that class calls are identified.
class cIGZCommandServer : public cIGZUnknown {
public:
    // Nothing in the image calls or implements slots 3..14 and 17..19: no command server is made.
    virtual void UnidentifiedSlot3() = 0;
    virtual void UnidentifiedSlot4() = 0;
    virtual void UnidentifiedSlot5() = 0;
    virtual void UnidentifiedSlot6() = 0;
    virtual void UnidentifiedSlot7() = 0;
    virtual void UnidentifiedSlot8() = 0;
    virtual void UnidentifiedSlot9() = 0;
    virtual void UnidentifiedSlot10() = 0;
    virtual void UnidentifiedSlot11() = 0;
    virtual void UnidentifiedSlot12() = 0;
    virtual void UnidentifiedSlot13() = 0;
    virtual void UnidentifiedSlot14() = 0;
    virtual bool AddCommandGenerator(cIGZCommandGenerator *generator) = 0;    // slot 15 (called at 0xc7b265)
    virtual bool RemoveCommandGenerator(cIGZCommandGenerator *generator) = 0; // slot 16 (0xc7b35b)
    virtual void UnidentifiedSlot17() = 0;
    virtual void UnidentifiedSlot18() = 0;
    virtual void UnidentifiedSlot19() = 0;
    // Runs a command; `results` receives its named results besides the returned number.
    virtual int32_t ExecuteCommand(uint32_t id, cIGZCommandParameterSet *arguments, cIGZCommandParameterSet *results) = 0; // 20
};
