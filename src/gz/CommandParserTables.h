#pragma once
// The command parser's remaining vtables as owned statics (game/owned.h; lane RS): the three command bases' and
// cError's (cError keeps kVTable/OwnVTable while the material throwers build it by hand; the expression functions,
// gz/ExpressionFunctionBase.h and gz/ParserFunctions.h, and the built-in commands are real classes on the compiler's
// tables). The hooked game stores the image's tables: the base ones only by the base
// constructors and destructors, all ours, and nothing in the image compares them. An image-free program stores ours:
// standalone/owned_statics.cpp aliases each ts2_rva_<hex> below to ts2_own_vt_<hex> (CommandParserTables.cpp: the
// image's slot order and count, tools/classinfo.py). RVAs are 1.18.0.187.
#include "game/owned.h"

#include <cstddef>
#include <cstdint>

TS2_OWNED_STATIC(const OwnedVTable, e7d72c); // cCommand
TS2_OWNED_STATIC(const OwnedVTable, e7d758); // cBlockCommand
TS2_OWNED_STATIC(const OwnedVTable, e7d790); // cMetaCommand

namespace nGZCommandParser {

class cError;

// Our tables, for the test (tests/gz_command_parser_tables.cpp): the image's RVA, our slots and their count.
struct OwnTable {
    uint32_t rva;
    const void *const *slots;
    uint32_t count;
};
extern const OwnTable kOwnTables[];
extern const size_t kOwnTableCount;

} // namespace nGZCommandParser
