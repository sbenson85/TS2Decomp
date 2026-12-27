// The entry points of cBaseParser's folded slots (primary slots 2 and 3, face slots 11 and 45: the image's bodies
// are shared with other classes) for the derived parsers' own tables that still name them, and the virtual bases'
// pure tables those parsers store (standalone/owned_statics.cpp aliases the owned statics to them). cBaseParser's own
// vtables are the compiler's. RVAs are 1.18.0.187.
#include "gz/cBaseParser.h"
#include "gz/cParserThunks.h"

#include <cstdlib>

extern "C" int __cdecl _purecall();

namespace nGZCommandParser {

// ---- the slots with no adapter elsewhere ----

void __fastcall cBaseParserAdapters::SetDefinitionLevel(cBaseParser *self, void *, uint32_t value)
{
    self->cBaseParser::SetDefinitionLevel(value);
}
uint32_t __fastcall cBaseParserAdapters::GetDefinitionLevel(cBaseParser *self, void *) { return self->cBaseParser::GetDefinitionLevel(); }
void __fastcall cBaseParserAdapters::NoOp(void *face, void *) { cBaseParser::FromParserFace(face)->cBaseParser::NoOp(); }
int32_t __fastcall cBaseParserAdapters::GetVersion(void *face, void *) { return cBaseParser::FromParserFace(face)->cBaseParser::GetVersion(); }

// ---- the tables ----

#define SLOT(fn) reinterpret_cast<const void *>(fn)
#define PURE SLOT(&_purecall)

const void *const cBaseParser::kOwnPureUnknownVTable[3] = {PURE, PURE, PURE};
const void *const cBaseParser::kOwnPureParserVTable[51] = {
    PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE,
    PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE,
    PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE, PURE,
};

#undef SLOT
#undef PURE

} // namespace nGZCommandParser
