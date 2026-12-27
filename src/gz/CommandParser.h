#pragma once
#include "gz/CommandBase.h"
#include "gz/CommandLayout.h" // the layout-only bases the effect, lighting, particle, LOD and camera commands still use
#include "gz/CommandParserTables.h"
#include "gz/cIGZExceptionBase.h"
#include "game/owned.h"
#include "rz/RZFrameworkHelpers.h"

#include <cstdarg>
#include <cstddef>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

// nGZCommandParser: the game's command/script parser. This header holds the command classes
// (cICommand -> cCommand -> cBlockCommand / cMetaCommand, and the commands derived from them); RVAs
// are 1.18.0.187.
//
// The built-in commands are created with `new` by the parser's Initialise (0xb02880; their constructors are inlined
// there) and handed to the parser, which drives them through their virtual functions: SetContext gives a command the
// parser and the parser's state (a cBaseParser, typed), Execute runs it with the parsed argument list. The commands
// derive from the gzcmd bases (gz/CommandBase.h); the effect, lighting, particle, LOD and camera commands of other
// families still use the layout-only bases of gz/CommandLayout.h.

// cError's vtable: the image's in the hooked game, our compiled one in standalone (standalone/owned_statics.cpp).
TS2_OWNED_STATIC(const OwnedVTable, da5060);

namespace nGZCommandParser {

// ---- cError: what the parser throws ---------------------------------------------------------------
//
// 0x1c bytes: the vtable (the game's 0xda5060, one slot), then the message at +4. The type information the compiler
// makes for `throw cError` has the game's names and sizes (".?AVcError@nGZCommandParser@@" of size 0x1c, with base
// ".?AVcIGZExceptionBase@@" of size 4), so the game's handlers catch what ours throw and ours catch the game's.
class cError : public cIGZExceptionBase {
public:
    static constexpr uint32_t kVTable = 0xda5060;
    static const void *OwnVTable(); // ours: the word our constructor stores (tests/vt_pairs.cpp)
    static const void *VTable() { return &ts2_rva_da5060; } // the game's in the hooked game, ours in standalone

    // 0x1d099e (__cdecl, varargs): formats the message with _vsnprintf_l into the game's 2 KB buffer (0x10cb840) and
    // copies it. ORIGINAL-BUG: a message of 2048 characters or more is not terminated, and its length runs on past
    // the buffer. The copy constructor (0x1d09fe, used by the throw) is the implicit one.
    cError(const char *format, ...);

    const char *GetText() const override; // slot 0 (0x1acd4f: folded, not hooked)

    std::string mMessage; // +4
};

static_assert(sizeof(cError) == 0x1c && offsetof(cError, mMessage) == 4, "cError layout");

} // namespace nGZCommandParser

// The compiler's cError(const char *, ...) under a C name, for the hook row at 0x1d099e (a varargs constructor has no
// adapter form: the original's own calling convention, cdecl with `this` first, is the compiler's).
extern "C" const uint8_t cError_Constructor;

namespace nGZCommandParser {

// 0xace7d0 (__cdecl, varargs): does nothing when `ok` is true; otherwise formats the message into the game's buffer
// 0x10f6bc8 and throws a cError holding it. ORIGINAL-BUG: the original then formats the text again as the cError's
// format string, with no arguments (a '%' in it reads the original's stack); ours keeps the text (CommandParser.cpp,
// ThrowFormatted).
void __cdecl ThrowUnless(bool ok, const char *fmt, ...);

// 0xafc340 (__cdecl, varargs): ThrowUnless for a pointer: does nothing when `p` is not null (the whole word is
// tested); otherwise the same as ThrowUnless with its own buffer, 0x10fa248 (the same ORIGINAL-BUG).
void __cdecl ThrowIfNull(const void *p, const char *fmt, ...);

// ---- number formatting used by the set-float and set-vector commands ------------------------------
//
// All three write into a caller's buffer and report in al whether the text fitted.

// 0x1b111e (__cdecl): the digits of `value` as plain decimal text (no exponent), with at most
// `precision` digits after the decimal point and trailing zeros dropped, into buf[0..size). Fails
// (false) when size <= 0 or the text does not fit: then a NUL is written at the last position
// that was used (or at 0). Uses _fcvt for 64 digits after the point.
bool __cdecl FormatDecimal(double value, char *buf, int size, int precision);

// 0x1b128f (__cdecl): like printf's %g: plain decimal text when the decimal exponent is from -4 up
// to precision - 1, otherwise a mantissa from FormatDecimal and "e", a sign and the exponent.
// Quirk (not reachable with the buffers the commands use, so not an ORIGINAL-BUG): the room left for the exponent
// counts the digits of a negative exponent as one, so with a tiny `size` the exponent text can run
// past the buffer.
bool __cdecl FormatGeneral(double value, char *buf, int size, int precision);

// 0xb02740 (__cdecl, varargs of doubles): copies `fmt` into out[0..size), replacing each '%' and
// the character after it by the next double formatted with FormatGeneral(.., 6). False when the
// output does not fit (then no terminator is written); true with the terminator otherwise.
// Quirk (a valid caller does not do this): a '%' as the last character of fmt makes the format run on past its terminator.
bool __cdecl PrintDoubles(char *out, int size, const char *fmt, ...);

// ---- name tables ---------------------------------------------------------------------------------
//
// The parser keeps its enumerations (the log levels, the render states of the shader commands, ...)
// as a sorted vector of (name, value) entries, 0x1c bytes each: a std::string and an int. Names are
// ordered by length first, then by their bytes compared from the last one backwards (as signed
// chars). Looking a name up is an equal_range over that order. 86 callers.

struct EnumEntry {
    std::string name; // +0
    int32_t value;    // +0x18
};
static_assert(sizeof(EnumEntry) == 0x1c, "EnumEntry layout");

// A name as the end and the start of its characters (end first, as the game's comparison objects
// keep it).
struct KeyRange {
    const char *end;
    const char *begin;

    // 0xaf6880 (__thiscall, ret 8; the second argument is not used): true when the entry sorts
    // before the key.
    bool EntryBeforeKey(const EnumEntry *entry, uint32_t unused) const;
    // 0xaf68f0 (__thiscall, ret 8; the FIRST argument is not used, the entry is the second): true when the key sorts before
    // the entry.
    bool KeyBeforeEntry(uint32_t unused, const EnumEntry *entry) const;
};

struct EntryRange {
    const EnumEntry *first;
    const EnumEntry *last;
};

// 0xaf6300 (__cdecl, 6 stack words): std::equal_range of the key over [first, last); the range
// goes to *out. `keyWord` points at a word that the original passes along to the comparisons (the
// start of the name); it is not used. The key arrives by value (its two words are arguments 5 and 6).
void __cdecl FindEnumRange(EntryRange *out, const EnumEntry *first, const EnumEntry *last, const void *keyWord, KeyRange key);

struct EnumTable {
    std::vector<EnumEntry> entries;

    // 0xaf6df0 (__thiscall, ret 4): the value of `name`; throws a cError "Unknown enum '%s'" when
    // the table has no such entry.
    int32_t Lookup(const char *name) const;
    // 0xaf6e60 (__thiscall, ret 8): the same for the `length` characters at `text` (a token inside a longer text, not
    // terminated); the material parser's expression functions use it (sg/MaterialParserFunctions.h).
    int32_t LookupToken(const char *text, uint32_t length) const;
    // 0xaf6ec0 (__thiscall, ret 8): like Lookup, but a name the table does not have gives false and leaves *out as it
    // was (the material script's renderTarget command and 0xafb660 use it).
    bool TryLookup(const char *name, int32_t *out) const;
};

// ---- the parser's command lookup -----------------------------------------------------------------

// 0xaf6b80 (__cdecl): the first token of `text`: skips the leading separators and measures the token,
// both against the separator string the game keeps at RVA 0x107479c (a std::string). The length goes
// to *length; the result is the start of the token, or null when there is none.
const char *__cdecl NextToken(uint32_t *length, const char *text);

// 0xaf6f80 (__cdecl): evaluates `text` via the parser's EvalFloat (slot 31, +0x7c) and throws cError
// if `value < minVal || value > maxVal` (matching x86 comiss+ja, NaN is returned without throwing).
float __cdecl EvalFloatInRange(cIBaseParser *parser, const char *text, float minVal, float maxVal);

// 0xaf7000 (__cdecl): the same for a whole number (EvalInt).
int32_t __cdecl EvalIntInRange(cIBaseParser *parser, const char *text, int32_t least, int32_t most);

// 0xaf7050: the vector `text` gives (at least one number) into `out`; throws cError when a component is outside
// [minVal, maxVal].
void EvalVector3InRange(float *out, cIBaseParser *parser, const char *text, float minVal, float maxVal);

// 0xaf6f20 (__cdecl): the numbers of the first two of `count` words, or the first one's twice when there is only one; returns
// `out`.
float *__cdecl EvalFloatPair(float *out, cIBaseParser *parser, const char *const *const &words, int32_t count);

// 0xaf6a80 (__cdecl): how many values `text` has: its words, where a quoted text and a parenthesised group are one each.
// Throws cError for a quote or a ')' without its partner.
int32_t __cdecl CountValues(const char *text);

// ---- the built-in commands ------------------------------------------------------------------------
//
// The parser's own commands: real classes on the gzcmd bases (gz/CommandBase.h). cBaseParser::Initialise (0xb02880,
// gz/cParserRun.cpp) makes each with new and registers it; the alias command makes a cAliasStubCommand for every
// alias. Each has Execute (slot 4), GetName (slot 5: its name in the game's string data) and GetHelp (slot 6: its help
// text, whatever the index). Every Execute that reads its arguments first checks the switches were used (slot 15 of the
// arguments), then asks for exactly the arguments it needs (slot 11).

class cArrayCreateCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xaffc70
    const char *GetName() override;               // 5: 0xb03b90
    const char *GetHelp(uint32_t index) override; // 6: 0xaff5f0
};

class cAssertCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xaffda0
    const char *GetName() override;               // 5: 0xb03ba0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff600
};

class cCreateCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xaffe10
    const char *GetName() override;               // 5: 0xb03bc0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff620
};

class cDebugParserCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb00480
    const char *GetName() override;               // 5: 0xb03bd0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff630
};

class cDebuggerBreakCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb005b0
    const char *GetName() override;               // 5: 0xb03be0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff640
};

class cDumpParserStateCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb008a0
    const char *GetName() override;               // 5: 0xb03c10
    const char *GetHelp(uint32_t index) override; // 6: 0xaff670
};

class cEndCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01260
    const char *GetName() override;               // 5: 0xb03c40
    const char *GetHelp(uint32_t index) override; // 6: 0xaff6a0
};

class cEndDefCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb012c0
    const char *GetName() override;               // 5: 0xb03c50
    const char *GetHelp(uint32_t index) override; // 6: 0xaff6b0
};

class cEvalCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01670
    const char *GetName() override;               // 5: 0xb03c70
    const char *GetHelp(uint32_t index) override; // 6: 0xaff6d0
};

class cIgnoreErrorsCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb017d0
    const char *GetName() override;               // 5: 0xb03c90
    const char *GetHelp(uint32_t index) override; // 6: 0xaff6f0
};

class cIncludeCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01810
    const char *GetName() override;               // 5: 0xb03ca0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff700
};

class cListCommandsCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01840
    const char *GetName() override;               // 5: 0xb03cb0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff710
};

class cLogCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb018d0
    const char *GetName() override;               // 5: 0xb03cc0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff720
};

class cPurgeCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01960
    const char *GetName() override;               // 5: 0xb03d10
    const char *GetHelp(uint32_t index) override; // 6: 0xaff770
};

class cSetBCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb019e0
    const char *GetName() override;               // 5: 0xb03d20
    const char *GetHelp(uint32_t index) override; // 6: 0xaff780
};

class cSetCCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01a30
    const char *GetName() override;               // 5: 0xb03d30
    const char *GetHelp(uint32_t index) override; // 6: 0xaff790
};

class cSetCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01b00
    const char *GetName() override;               // 5: 0xb03d40
    const char *GetHelp(uint32_t index) override; // 6: 0xaff7a0
};

class cSetECommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01b30
    const char *GetName() override;               // 5: 0xb03d50
    const char *GetHelp(uint32_t index) override; // 6: 0xaff7b0
};

class cSetFCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01c40
    const char *GetName() override;               // 5: 0xb03d60
    const char *GetHelp(uint32_t index) override; // 6: 0xaff7c0
};

class cSetV2Command : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01d40
    const char *GetName() override;               // 5: 0xb03d80
    const char *GetHelp(uint32_t index) override; // 6: 0xaff7e0
};

class cSetV3Command : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01df0
    const char *GetName() override;               // 5: 0xb03d90
    const char *GetHelp(uint32_t index) override; // 6: 0xaff7f0
};

class cSetV4Command : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01eb0
    const char *GetName() override;               // 5: 0xb03da0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff800
};

class cSetICommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01cc0
    const char *GetName() override;               // 5: 0xb03d70
    const char *GetHelp(uint32_t index) override; // 6: 0xaff7d0
};

class cShowArgumentsCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01f80
    const char *GetName() override;               // 5: 0xb03db0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff810
};

class cSincludeCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01ff0
    const char *GetName() override;               // 5: 0xb03dc0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff820
};

class cTraceCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb02020
    const char *GetName() override;               // 5: 0xb03dd0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff830
};

class cUndefineCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb02060
    const char *GetName() override;               // 5: 0xb03de0
    const char *GetHelp(uint32_t index) override; // 6: 0xaff840
};

class cVersionCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb021c0
    const char *GetName() override;               // 5: 0xb03e00
    const char *GetHelp(uint32_t index) override; // 6: 0xaff860
};

class cWildIncludeCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb02260
    const char *GetName() override;               // 5: 0xb03e10
    const char *GetHelp(uint32_t index) override; // 6: 0xaff870
};

// An alias: a command that runs another command line with its own arguments appended (0x70 bytes, the game's vtable
// 0xe7ed4c). Made by the alias command (cAliasCommand::Execute); the parser it is registered with owns it.
class cAliasStubCommand : public gzcmd::cCommand {
public:
    cAliasStubCommand(const char *name, const char *target, const char *shortHelp, const char *help);
    ~cAliasStubCommand() override = default; // 0xafe080 (the strings, last first, then the base); deleting 0xaff050

    void SetContext(cIBaseParser *parser, void *state) override; // 3: 0x369510, the parser kept, the state as given
    void Execute(cIArguments *args) override;                     // 4: 0xaffb80
    const char *GetName() override;                               // 5: 0xb03b80 (shared): the alias name
    const char *GetHelp(uint32_t index) override;                 // 6: 0xaff5c0: 0 the short help, 1 the long help, else null

    void *mState = nullptr; // +0x0c whatever SetContext was given (not used)
    std::string mName;      // +0x10
    std::string mTarget;    // +0x28 the command line to run
    std::string mShortHelp; // +0x40
    std::string mHelp;      // +0x58
};

class cAliasCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xaff8b0
    const char *GetName() override;               // 5: 0xb03b70
    const char *GetHelp(uint32_t index) override; // 6: 0xaff590: 0 and 1 give two help texts, else null
};

// The conditional commands. else and elseif run one level out (slot 8: -1, 0x1b86e0, a body folded with other
// classes'); endif runs at the level of the if it closes (slot 8, 0xb02860: minus the innermost condition's level).
class cElseCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb00f20
    const char *GetName() override;               // 5: 0xb03c20
    const char *GetHelp(uint32_t index) override; // 6: 0xaff680
    uint32_t GetLevelOffset() override { return uint32_t(-1); }
};

class cElseIfCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01050
    const char *GetName() override;               // 5: 0xb03c30
    const char *GetHelp(uint32_t index) override; // 6: 0xaff690
    uint32_t GetLevelOffset() override { return uint32_t(-1); }
};

class cEndIfCommand : public gzcmd::cCommandT { // 3 and 9: the base's 0x24c810 and 0x247a60
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01590
    const char *GetName() override;               // 5: 0xb03c60
    const char *GetHelp(uint32_t index) override; // 6: 0xaff6c0
    uint32_t GetLevelOffset() override;
};

// if: a meta command (it sees the lines of a branch that does not run).
class cIfCommand : public gzcmd::cMetaCommandT { // 3 and 11: the base's 0x24c860 and 0xacfdc0
public:
    void Execute(cIArguments *args) override;     // 4: 0xb016a0
    const char *GetName() override;               // 5: 0xb03c80
    const char *GetHelp(uint32_t index) override; // 6: 0xaff6e0
    void Open(const char *rest) override;         // 9: 0xb02350 (define's too): the command becomes the open meta block
    // 10: 0xb03a20 (`active` is not read): called with each line collected while the branch is not being run. True when
    // the branch is active (the line is run), or the line starts with if, elseif, else or endif (the conditional
    // commands run); otherwise a meta command named by the line's first word is opened with the rest of the line, and
    // the result is false.
    bool HandleLine(cIGZString *line, uint32_t active) override;
};

// define: records the lines up to enddef as a macro definition (gz/MacroDefinition.cpp).
class cDefineCommand : public gzcmd::cMetaCommandT { // 3 and 11: the base's 0x24c860 and 0xacfdc0
public:
    void Execute(cIArguments *args) override;                    // 4: 0xb005e0
    const char *GetName() override;                              // 5: 0xb03bf0
    const char *GetHelp(uint32_t index) override;                // 6: 0xaff650
    void Open(const char *rest) override;                        // 9: 0xb02350 (if's)
    bool HandleLine(cIGZString *line, uint32_t active) override; // 10: 0xb038f0
};

// namespace: a block command; the block's end leaves the namespace it entered.
class cNamespaceCommand : public gzcmd::cBlockCommandT { // 3 and 12: the base's 0x2c3c40 and 0x2c2160
public:
    void Execute(cIArguments *args) override;     // 4: 0xb01910
    const char *GetName() override;               // 5: 0xb03d00
    const char *GetHelp(uint32_t index) override; // 6: 0xaff760
    void EndBlock() override;                     // 9: 0xb03e30: the parser's slot 21
};

static_assert(sizeof(cEvalCommand) == 16 && sizeof(cIfCommand) == 0xc && sizeof(cNamespaceCommand) == 0x44,
              "command layouts");
static_assert(sizeof(cAliasStubCommand) == 0x70 && offsetof(cAliasStubCommand, mHelp) == 0x58, "alias stub layout");

} // namespace nGZCommandParser

// The commands' data (lane RS; defined in standalone/owned_statics.cpp for image-free programs): the throw buffers, the
// token separators and the log levels.
TS2_OWNED_STATIC(char, 10f6bc8)[0x800];   // the throw helpers' message buffers (2 KB each)
TS2_OWNED_STATIC(char, 10fa248)[0x800];
TS2_OWNED_STATIC(char, 10f9a48)[0x800];   // ThrowUnlessRecording's
TS2_OWNED_STATIC(std::string, 107479c);   // space, tab, newline, return: the token separators
TS2_OWNED_STATIC(nGZCommandParser::EnumTable, 10f9a30); // the log levels: always 4, error 2, warning 3, info 5, debug 6
