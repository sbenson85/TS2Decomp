#pragma once

class cIGZString;

namespace nTSCASCore {

class cITSBinInfo;

// 0xb60b80 (cdecl): the name the player gave a collection, in the current language, from its own string set. False, with
// the text as it was, without a collection or a name.
bool __cdecl GetCollectionName(cITSBinInfo *collection, cIGZString *name);

} // namespace nTSCASCore
