// The command parser's own vtables (lane RS): what an image-free program's command bases and errors store
// (CommandParserTables.h; standalone/owned_statics.cpp aliases the owned statics to these). Each table has the image's
// slot count and order (db/classes.jsonl). A slot is the function the image's entry is hooked to; the image's unhooked
// entries (bodies folded with other classes', under 5 bytes, or the toolchain's _purecall) are the members of ours that
// do the same, each tested against the image's body in tests/command_parser.cpp, or the adapters below. RVAs are
// 1.18.0.187.
#include "gz/CommandParserTables.h"
#include "gz/CommandParser.h"

#include <cstring>
#include <iterator>

extern "C" int __cdecl _purecall();

// The tables are filled by dynamic initialisers (a member function's address is no constant expression): before any
// code of the program runs, as the image's tables are there before its code.
#pragma warning(disable : 4073) // initializers put in library initialization area: intended
#pragma init_seg(lib)

using namespace nGZCommandParser;

namespace {

template <typename T> const void *Member(T pmf)
{
    static_assert(sizeof(T) == sizeof(void *), "single-inheritance members only");
    const void *p;
    std::memcpy(&p, &pmf, sizeof(p));
    return p;
}
template <typename T> const void *Fn(T fn) { return reinterpret_cast<const void *>(fn); }
const void *Pure() { return reinterpret_cast<const void *>(&_purecall); }

} // namespace

// cCommand 0xe7d72c
extern "C" const void *ts2_own_vt_e7d72c[10] = {
    Fn(&gzcmd::cCommandAdapters::QueryInterface), // 0 0xaf7c30
    Member(&cCommand::AddRef), // 1 0x145260
    Fn(&gzcmd::cCommandAdapters::Release), // 2 0x1d0be0
    Member(&cCommand::SetContext), // 3 0x1d0b40
    Pure(), // 4 0x8261ba
    Pure(), // 5 0x8261ba
    Member(&cCommand::GetHelpDefault), // 6 0x12e40
    Member(&cCommand::ReturnsFalse), // 7 0x147480
    Member(&cCommand::ReturnsZero), // 8 0x6c6b0
    Fn(&gzcmd::cCommandAdapters::DeletingDestructor), // 9 0xaf7a00
};
// cBlockCommand 0xe7d758
extern "C" const void *ts2_own_vt_e7d758[13] = {
    Fn(&gzcmd::cBlockCommandAdapters::QueryInterface), // 0 0xaf7c00
    Member(&cCommand::AddRef), // 1 0x145260
    Member(&cBlockCommandBase::Release), // 2 0x313300
    Fn(&gzcmd::cBlockCommandAdapters::SetContext), // 3 0xaf7bd0
    Pure(), // 4 0x8261ba
    Pure(), // 5 0x8261ba
    Member(&cCommand::GetHelpDefault), // 6 0x12e40
    Member(&cCommand::ReturnsFalse), // 7 0x147480
    Member(&cCommand::ReturnsZero), // 8 0x6c6b0
    Member(&cBlockCommandBase::EndBlock), // 9 0x140fe0
    Fn(&gzcmd::cBlockCommandAdapters::AddCommand), // 10 0xaf7cd0
    Fn(&gzcmd::cBlockCommandAdapters::FindCommand), // 11 0xaf7a90
    Fn(&gzcmd::cBlockCommandAdapters::DeletingDestructor), // 12 0xaf79c0
};
// cMetaCommand 0xe7d790
extern "C" const void *ts2_own_vt_e7d790[12] = {
    Fn(&gzcmd::cMetaCommandAdapters::QueryInterface), // 0 0xaf7ca0
    Member(&cMetaCommand::AddRef), // 1 0x148fb0
    Member(&cMetaCommand::Release), // 2 0x153f70
    Member(&cMetaCommand::SetContext), // 3 0x1b9a50
    Pure(), // 4 0x8261ba
    Pure(), // 5 0x8261ba
    Member(&cCommand::GetHelpDefault), // 6 0x12e40
    Member(&cCommand::ReturnsFalse), // 7 0x147480
    Member(&cCommand::ReturnsZero), // 8 0x6c6b0
    Pure(), // 9 0x8261ba
    Pure(), // 10 0x8261ba
    Fn(&gzcmd::cMetaCommandAdapters::DeletingDestructor), // 11 0xaf7a60
};
namespace nGZCommandParser {

const OwnTable kOwnTables[] = {
    {0xe7d72c, ts2_own_vt_e7d72c, 10},
    {0xe7d758, ts2_own_vt_e7d758, 13},
    {0xe7d790, ts2_own_vt_e7d790, 12},
};
const size_t kOwnTableCount = std::size(kOwnTables);

} // namespace nGZCommandParser
