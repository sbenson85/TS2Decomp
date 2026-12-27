#pragma once
// nGZCommandParser::cState: the base a parser state hands to its parser (cIBaseParser slot 3, SetContextState) and that the
// parser gives each command it registers (the command's slot 3, SetContext). It is one word, a type tag the constructor
// writes; the states that derive from it know how far into themselves it sits (cTSCameraParserState: +8, so its commands
// subtract 8 to reach the state).
#include <cstdint>

namespace nGZCommandParser {

struct cState {
    explicit cState(uint32_t typeId) : mTypeId(typeId) {}
    uint32_t mTypeId; // +0
};
static_assert(sizeof(cState) == 4, "cState: one word");

} // namespace nGZCommandParser
