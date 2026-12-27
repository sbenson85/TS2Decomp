#pragma once

// The base of the game's exceptions (RTTI ".?AVcIGZExceptionBase@@", 4 bytes: the vtable pointer). Its own table
// (0xd9cd68) has one slot, _purecall: every exception class gives slot 0, its message as a C string. There is no
// virtual destructor; a handler destroys the object through the thrown type's own destructor.
//
// Named as in the game: a C++ catch matches by decorated type name, so a handler of ours catching cIGZExceptionBase (or
// a class derived from it) catches what game code throws, and the game's handlers catch what ours throw.
// The classes: nGZCommandParser::cError (gz/CommandParser.h), nGZGraphic4::cError (gz/GraphicsError.h) and
// cTSCurveError (ts/cTSEffectCurve.h).
class cIGZExceptionBase {
public:
    virtual const char *GetText() const = 0; // slot 0
};
static_assert(sizeof(cIGZExceptionBase) == 4, "cIGZExceptionBase layout");
