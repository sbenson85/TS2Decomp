// The bodies of cBaseParser's virtuals that the derived parsers call qualified (`cBaseParser::Initialise(...)`: a direct
// call, as the original's are), under C names, for the tests that stand in for them on our side. A virtual's member
// pointer is the compiler's vcall thunk, and the face tables hold vtordisp thunks, so neither names the body.
#pragma once

#include <cstdint>

#pragma comment(linker, "/alternatename:_ts2_cBaseParser_QueryInterface_body=?QueryInterface@cBaseParser@nGZCommandParser@@UAE_NIPAPAX@Z")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_Initialise_body=?Initialise@cBaseParser@nGZCommandParser@@UAE_NE@Z")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_Shutdown_body=?Shutdown@cBaseParser@nGZCommandParser@@UAE_NXZ")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_RestartViaReset_body=?RestartViaReset@cBaseParser@nGZCommandParser@@UAEXXZ")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_Reset_body=?Reset@cBaseParser@nGZCommandParser@@UAEXXZ")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_ResetBlocks_body=?ResetBlocks@cBaseParser@nGZCommandParser@@UAEXXZ")
#pragma comment(linker, "/alternatename:_ts2_cBaseParser_FindVariable_body=?FindVariable@cBaseParser@nGZCommandParser@@UAEPBDPBD@Z")

extern "C" const uint8_t ts2_cBaseParser_QueryInterface_body, ts2_cBaseParser_Initialise_body, ts2_cBaseParser_Shutdown_body,
    ts2_cBaseParser_RestartViaReset_body, ts2_cBaseParser_Reset_body, ts2_cBaseParser_ResetBlocks_body,
    ts2_cBaseParser_FindVariable_body;

namespace parserbodies {

inline void *Code(const uint8_t &symbol) { return const_cast<uint8_t *>(&symbol); }

inline void *QueryInterface() { return Code(ts2_cBaseParser_QueryInterface_body); }
inline void *Initialise() { return Code(ts2_cBaseParser_Initialise_body); }
inline void *Shutdown() { return Code(ts2_cBaseParser_Shutdown_body); }
inline void *RestartViaReset() { return Code(ts2_cBaseParser_RestartViaReset_body); }
inline void *Reset() { return Code(ts2_cBaseParser_Reset_body); }
inline void *ResetBlocks() { return Code(ts2_cBaseParser_ResetBlocks_body); }
inline void *FindVariable() { return Code(ts2_cBaseParser_FindVariable_body); }

} // namespace parserbodies
