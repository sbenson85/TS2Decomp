#pragma once
// The light attribute commands of the scene graph's lighting script (lane 261108h, scenegraph LG3): three commands of
// nTSSG::cLightingParserState in an anonymous namespace of the lighting manager's translation unit
// (`.?AUcLightAttribOverrideCommand@?A0xa5581f72@@` and so on); here in nTSSG. RVAs are 1.18.0.187.
//
// Real classes on gzcmd's command bases, built with `new` by nTSSG::cLightingParserState's Initialise and by the block.
// What they reach of the parser state (nTSSG::cLightingParserState, sg/cLightingParserState.h): its light settings
// (cILightSettings, +0x404) whose slot 7 takes one attribute (the parser face, settings name, attribute, value) and slot 8
// a block's `: base`; and its text (+0x408), whose string names the open lightAttributes block's settings (the namespace
// path and the block's name).
#include "gz/CommandBase.h"

#include <cstdint>

namespace nGZCommandParser {
class cIArguments;
class cIBaseParser;
}

namespace nTSSG {

class cLightingParserState;

// `lightAttribOverride name attribute value` (vtable 0xdb6768, cCommandT, 16 bytes): sets an attribute of the light
// settings named by the namespace path (the parser face's slot 28) followed by `name`.
class cLightAttribOverrideCommand : public gzcmd::cCommandT {
public:
    static constexpr uint32_t kVTable = 0xdb6768;
    cLightingParserState *State() const;
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x2d4e80
    const char *GetName() override;                             // slot 5, 0x2df260: "lightAttribOverride"
    // Slot 3 (0x24c810) and the deleting destructor, slot 9 (0x247a60), are gzcmd::cCommandT's.
};

// `attribute name value` inside a lightAttributes block (vtable 0xdb67a8, cCommandT, 16 bytes): sets an attribute of
// the block's settings (the state's +0x40c). Its slot 5 (shared_vf_2df270, "attribute") is folded with the material
// script's attribute command and is not hooked.
class cLightAttributeCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    static constexpr uint32_t kVTable = 0xdb67a8;
    cLightingParserState *State() const;
    void Execute(nGZCommandParser::cIArguments *args) override; // slot 4, 0x2d4f90
    const char *GetName() override;                             // slot 5: "attribute"
};

// `lightAttributes name [: base]` (vtable 0xdb67d4, cBlockCommandT, 0x44 bytes): opens a block of attribute commands
// for the settings named by the namespace path followed by `name` (stored at the state's +0x40c); with `: base` the
// attributes object's slot 8 gets (base, that name). A second word other than ":" (case-insensitive) throws "Expecting
// ':'", a colon without a base "Expecting light settings name"; the block is pushed last.
class cLightAttributesCommand : public gzcmd::cBlockCommandT {
public:
    static constexpr uint32_t kVTable = 0xdb67d4;
    cLightingParserState *State() const;
    void SetContext(nGZCommandParser::cIBaseParser *parser, void *state) override; // slot 3, 0x2df3b0: one attribute command
    void Execute(nGZCommandParser::cIArguments *args) override;                    // slot 4, 0x2d4fd0
    const char *GetName() override;                                                // slot 5, 0x2df280: "lightAttributes"
    // The deleting destructor, slot 12 (0x2c2160), is gzcmd::cBlockCommandT's.
};

} // namespace nTSSG
