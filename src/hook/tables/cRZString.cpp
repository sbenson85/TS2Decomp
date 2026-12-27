#include "hook/hooks.h"
#include "rz/cRZString.h"

namespace {

// The non-virtual prefix tests take their address by type (overloads).
using StartsWithLen = bool (cRZString::*)(const char *, uint32_t, bool) const;
using StartsWithObj = bool (cRZString::*)(const cIGZString &, bool) const;
// The constructors are hooked to the Construct forms (placement new of each constructor; see cRZString.h).
using ConstructDefault = cRZString *(cRZString::*)();
using ConstructChar = cRZString *(cRZString::*)(const char *);
using ConstructString = cRZString *(cRZString::*)(const cIGZString &);
using AssignText = cRZString &(cRZString::*)(const char *);
using AppendText = cRZString &(cRZString::*)(const char *);
using ConstructSubstring = cRZString *(cRZString::*)(const cRZString &, uint32_t, uint32_t);

const HookSpec kHooks[] = {
    {"cRZString_Construct", 0x144f5b, 32, 0x8d480d9f, MemberAddress(static_cast<ConstructDefault>(&cRZString::Construct))},
    {"cRZString_Construct_Char", 0x14116d, 32, 0xf188dde4, MemberAddress(static_cast<ConstructChar>(&cRZString::Construct))},
    {"cRZString_Construct_String", 0x144f2a, 32, 0x0da28be5,
     MemberAddress(static_cast<ConstructString>(&cRZString::Construct))},
    {"cRZString_Construct_Substring", 0x141eb3, 32, 0x45e25815,
     MemberAddress(static_cast<ConstructSubstring>(&cRZString::Construct))},
    {"cRZString_Destruct", 0x141193, 14, 0xbf8d4416, reinterpret_cast<void *>(&cRZStringAdapters::Destruct)},
    {"cRZString_IsEmpty", 0x1ad026, 8, 0x32cfcc1b, reinterpret_cast<void *>(&cRZStringAdapters::IsEmpty)},
    {"cRZString_IsEqual_CharLen", 0x1ad035, 32, 0xfc133706, reinterpret_cast<void *>(&cRZStringAdapters::IsEqualCharLen)},
    {"cRZString_IsEqual_Char", 0x1ad096, 32, 0x9cfd78fc, reinterpret_cast<void *>(&cRZStringAdapters::IsEqualChar)},
    {"cRZString_IsEqual_String", 0x1ad0b9, 32, 0xd730bd67, reinterpret_cast<void *>(&cRZStringAdapters::IsEqualString)},
    {"cRZString_CompareTo_CharLen", 0x1acc74, 32, 0xe52ef09e,
     reinterpret_cast<void *>(&cRZStringAdapters::CompareToCharLen)},
    {"cRZString_CompareTo_Char", 0x1accdb, 32, 0xd63f6aad, reinterpret_cast<void *>(&cRZStringAdapters::CompareToChar)},
    {"cRZString_CompareTo_String", 0x1acc0c, 32, 0xfc85593f,
     reinterpret_cast<void *>(&cRZStringAdapters::CompareToString)},
    {"cRZString_QueryInterface", 0x1ad1c0, 32, 0x59d4fcbc, reinterpret_cast<void *>(&cRZStringAdapters::QueryInterface)},
    {"cRZString_Release", 0x1ad37a, 26, 0x3786d89a, reinterpret_cast<void *>(&cRZStringAdapters::Release)},
    {"cRZString_FromChar_CharLen", 0x1acfbe, 32, 0x21b81e71, reinterpret_cast<void *>(&cRZStringAdapters::FromCharLen)},
    // TS2-Extender hooks this one too (CRZStringFromChar); with both installed, whichever patches first wins.
    {"cRZString_FromChar_Char", 0x1acf84, 32, 0x6f2ca41d, reinterpret_cast<void *>(&cRZStringAdapters::FromChar)},
    {"cRZString_Assign", 0x1ac9d0, 18, 0x7d8b81c4, reinterpret_cast<void *>(&cRZStringAdapters::Assign)},
    {"cRZString_operator_char_const", 0x1ad827, 21, 0xdc1402ed,
     MemberAddress(static_cast<AssignText>(&cRZString::operator=))},
    {"cRZString_Copy", 0x1accfe, 32, 0xe2cd4c3b, reinterpret_cast<void *>(&cRZStringAdapters::Copy)},
    {"cRZString_Resize", 0x1ad3dc, 17, 0xd57385f5, reinterpret_cast<void *>(&cRZStringAdapters::Resize)},
    {"cRZString_Append_String", 0x1acabf, 32, 0x04f2bfdc, reinterpret_cast<void *>(&cRZStringAdapters::AppendString)},
    {"cRZString_Append_CharLen", 0x1acb13, 25, 0xa5016a99, reinterpret_cast<void *>(&cRZStringAdapters::AppendCharLen)},
    {"cRZString_Append_Char", 0x1acae6, 32, 0x8424959f, reinterpret_cast<void *>(&cRZStringAdapters::AppendChar)},
    {"cRZString_Insert_String", 0x1acfde, 32, 0x7b41a6cc, reinterpret_cast<void *>(&cRZStringAdapters::InsertString)},
    {"cRZString_Insert_CharLen", 0x1ad009, 29, 0xa6366845, reinterpret_cast<void *>(&cRZStringAdapters::InsertCharLen)},
    {"cRZString_Replace_String", 0x1ad394, 32, 0x7fc74834, reinterpret_cast<void *>(&cRZStringAdapters::ReplaceString)},
    {"cRZString_Replace_CharCount", 0x1ad3bf, 29, 0x6a9b91eb,
     reinterpret_cast<void *>(&cRZStringAdapters::ReplaceCharCount)},
    {"cRZString_Erase", 0x1ace48, 25, 0x8dda73b4, reinterpret_cast<void *>(&cRZStringAdapters::Erase)},
    {"cRZString_Find_String", 0x1ace61, 32, 0x1e98625b, reinterpret_cast<void *>(&cRZStringAdapters::FindString)},
    {"cRZString_Find_Char", 0x1aceeb, 32, 0x0653c7fb, reinterpret_cast<void *>(&cRZStringAdapters::FindChar)},
    {"cRZString_RFind_String", 0x1ad1e4, 32, 0x07f4542a, reinterpret_cast<void *>(&cRZStringAdapters::RFindString)},
    {"cRZString_RFind_Char", 0x1ad26e, 32, 0xc30d9f2f, reinterpret_cast<void *>(&cRZStringAdapters::RFindChar)},
    {"cRZString_Sprintf", 0x1ad6f7, 28, 0xd10b8fb9, reinterpret_cast<void *>(&cRZStringAdapters::Sprintf)},
    {"cRZString_SprintfVaList", 0x1ad713, 32, 0x89345cca, reinterpret_cast<void *>(&cRZStringAdapters::SprintfVaList)},
    // 0x1acb2c is byte-identical to the EndsWith object helper at 0x1acd5b (same CRC, different site).
    {"cRZString_StartsWith_Char", 0x1acb54, 32, 0xe0d91475, MemberAddress(static_cast<StartsWithLen>(&cRZString::StartsWith))},
    {"cRZString_StartsWith_String", 0x1acb2c, 32, 0xab1426e6, MemberAddress(static_cast<StartsWithObj>(&cRZString::StartsWith))},
    {"cRZString_DeletingDestruct", 0x1cbea8, 32, 0x7d98c149,
     reinterpret_cast<void *>(&cRZStringAdapters::DeletingDestructor)},
    {"cRZString_operator_plus_equals_char_const", 0x1ad812, 21, 0x87361242, MemberAddress(static_cast<AppendText>(&cRZString::operator+=))},
    {"cRZString_SplitAt", 0x1ad622, 32, 0x3c694f43, reinterpret_cast<void *>(&cRZStringAdapters::SplitAt)},
    {"cRZString_SkipPast", 0x1ad5f0, 32, 0x928ba91c, reinterpret_cast<void *>(&cRZStringAdapters::SkipPast)},
};
REGISTER_HOOKS(kHooks);

} // namespace
