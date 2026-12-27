// The XML parser: Expat 1.2, linked into the image as library code, replaced by our build of it (the target ts2expat12;
// db/third-party.jsonl). cGZExpatXmlParser, its only user in the game, calls ours directly; these hooks catch any other caller,
// so that a parser of ours never meets the image's copy. They are every function of the library that code outside it calls. All or
// none: a parser must stay with the library that made it.
#include "hook/hooks.h"

#include <xmlparse.h>

namespace {

const HookSpec kHooks[] = {
    {"Expat12_XML_SetUserData", 0x1030, 28, 0xe9bedf92, reinterpret_cast<void *>(&XML_SetUserData)},
    {"Expat12_XML_GetBase", 0x1050, 11, 0x58961e51, reinterpret_cast<void *>(&XML_GetBase)},
    {"Expat12_XML_GetSpecifiedAttributeCount", 0x1060, 11, 0x0806c212, reinterpret_cast<void *>(&XML_GetSpecifiedAttributeCount)},
    {"Expat12_XML_SetElementHandler", 0x1070, 19, 0xf8ad2d8a, reinterpret_cast<void *>(&XML_SetElementHandler)},
    {"Expat12_XML_SetCharacterDataHandler", 0x1090, 12, 0x291aba80, reinterpret_cast<void *>(&XML_SetCharacterDataHandler)},
    {"Expat12_XML_SetProcessingInstructionHandler", 0x10a0, 12, 0x4d767f84, reinterpret_cast<void *>(&XML_SetProcessingInstructionHandler)},
    {"Expat12_XML_SetCommentHandler", 0x10b0, 12, 0xe1c33088, reinterpret_cast<void *>(&XML_SetCommentHandler)},
    {"Expat12_XML_SetCdataSectionHandler", 0x10c0, 19, 0xa4853863, reinterpret_cast<void *>(&XML_SetCdataSectionHandler)},
    {"Expat12_XML_SetDefaultHandlerExpand", 0x10e0, 22, 0x63c5f1ee, reinterpret_cast<void *>(&XML_SetDefaultHandlerExpand)},
    {"Expat12_XML_SetUnparsedEntityDeclHandler", 0x1100, 12, 0x4ce7d127, reinterpret_cast<void *>(&XML_SetUnparsedEntityDeclHandler)},
    {"Expat12_XML_SetInternalParsedEntityDeclHandler", 0x1110, 12, 0xe0529e2b, reinterpret_cast<void *>(&XML_SetInternalParsedEntityDeclHandler)},
    {"Expat12_XML_SetNotationDeclHandler", 0x1120, 12, 0x288b1423, reinterpret_cast<void *>(&XML_SetNotationDeclHandler)},
    {"Expat12_XML_SetExternalEntityRefHandler", 0x1130, 12, 0x3f14a8d8, reinterpret_cast<void *>(&XML_SetExternalEntityRefHandler)},
    {"Expat12_XML_SetParamEntityParsing", 0x1140, 20, 0x6025f4c0, reinterpret_cast<void *>(&XML_SetParamEntityParsing)},
    {"Expat12_XML_GetBuffer", 0x1160, 32, 0xce07f775, reinterpret_cast<void *>(&XML_GetBuffer)},
    {"Expat12_XML_GetErrorCode", 0x1240, 11, 0xe849fd3e, reinterpret_cast<void *>(&XML_GetErrorCode)},
    {"Expat12_XML_GetCurrentByteIndex", 0x1250, 27, 0x6511cc1d, reinterpret_cast<void *>(&XML_GetCurrentByteIndex)},
    {"Expat12_XML_GetCurrentByteCount", 0x1270, 30, 0x07aab52b, reinterpret_cast<void *>(&XML_GetCurrentByteCount)},
    {"Expat12_XML_GetCurrentLineNumber", 0x1290, 32, 0x516cff31, reinterpret_cast<void *>(&XML_GetCurrentLineNumber)},
    {"Expat12_XML_GetCurrentColumnNumber", 0x12d0, 32, 0x516cff31, reinterpret_cast<void *>(&XML_GetCurrentColumnNumber)},
    {"Expat12_XML_ErrorString", 0x1310, 24, 0xecf75001, reinterpret_cast<void *>(&XML_ErrorString)},
    {"Expat12_XML_ParseBuffer", 0x1c60, 32, 0x51638334, reinterpret_cast<void *>(&XML_ParseBuffer)},
    {"Expat12_XML_SetEncoding", 0x2790, 32, 0x76e62131, reinterpret_cast<void *>(&XML_SetEncoding)},
    {"Expat12_XML_ParserFree", 0x27d0, 32, 0x9d37a34b, reinterpret_cast<void *>(&XML_ParserFree)},
    {"Expat12_XML_SetBase", 0x28f0, 32, 0xaea30692, reinterpret_cast<void *>(&XML_SetBase)},
    {"Expat12_XML_Parse", 0x2930, 32, 0x3cb12081, reinterpret_cast<void *>(&XML_Parse)},
    {"Expat12_XML_ParserCreate", 0x3a50, 32, 0x0a796a98, reinterpret_cast<void *>(&XML_ParserCreate)},
    {"Expat12_XML_ParserCreateNS", 0x3c50, 32, 0xcc1b4b82, reinterpret_cast<void *>(&XML_ParserCreateNS)},
    {"Expat12_XML_ExternalEntityParserCreate", 0x62f0, 32, 0xa4a69ee5, reinterpret_cast<void *>(&XML_ExternalEntityParserCreate)},
};

} // namespace

REGISTER_HOOKS(kHooks);
