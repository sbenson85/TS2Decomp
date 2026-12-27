#pragma once
// What the tests of the object tools' relatives share (tests/ts_user_tool_object_derived_*.cpp), over the object tool's
// world (tests/user_tool_object_fx.h).
#include "user_tool_made_fx.h"

#include "fuzz_helpers.h"
#include "ts/UserToolBuyBuildHelpers.h"
#include "ts/UserTools.h"

#include <cstdint>
#include <cstring>

namespace derivedfx {

using namespace madefx;

// A cell of the game's for a scope.
class Cell {
public:
    Cell(uint32_t rva, const void *value) : mCell(GameAddress<const void *>(rva)), mOld(*mCell) { *mCell = value; }
    ~Cell() { *mCell = mOld; }
    Cell(const Cell &) = delete;
    Cell &operator=(const Cell &) = delete;

private:
    const void **mCell;
    const void *mOld;
};

// A stand-in for a member in the game that is a static function here: it takes the object first, or not at all.
template <auto Code> struct AsFree;
template <class R, class S, class... A, R(__fastcall *Code)(S, void *, A...)> struct AsFree<Code> {
    static R __cdecl WithSelf(S self, A... arguments) { return Code(self, nullptr, arguments...); }
    static R __cdecl WithoutSelf(A... arguments) { return Code(nullptr, nullptr, arguments...); }
};
struct HelperStandIn {
    shape::CodePatch image, ours;
    template <class Ours, class Member, class Free>
    HelperStandIn(uint32_t rva, Ours replacement, Member member, Free free)
        : image(rva, shape::CodeOf(member)), ours(shape::CodeOf(replacement), shape::CodeOf(free))
    {
    }
};
// The original's function that has no counterpart of ours yet: both sides call the image's.
struct ImageStandIn {
    shape::CodePatch image;
    template <class Stand> ImageStandIn(uint32_t rva, Stand stand) : image(rva, shape::CodeOf(stand)) {}
};

using DeletingDestructor = void *(__thiscall *)(void *, uint32_t);
inline DeletingDestructor DestructorOf(void *tool)
{
    return reinterpret_cast<DeletingDestructor>((*static_cast<void ***>(tool))[16]);
}

// Bits of the fakes' answers.
inline uint32_t Mask(Rng &rng) { return rng.Next() ^ (rng.Next() << 12); }

// ---- the object tool's derived classes ----
// The tool is the world's (toolfx::Tool()); its block has room for the four bytes more of an elevator tool (CompareTool
// checks). Its virtual slots answer from a table of the test's; the one under test is called by its address.

inline FakeObject *AnyObject(Rng &rng) { return &W().object[rng.Below(kObjects)]; }
inline std::string At(const void *position) { return Words(position, 3); }

// The two records in hand, each about an object or not.
inline void GiveRecords(Rng &rng, uint32_t withObject)
{
    if (!Tool()->mUndoable) HoldRecord(Tool()->mUndoable, 0);
    if (!Tool()->mLinkedUndoable) HoldRecord(Tool()->mLinkedUndoable, 1);
    for (int i = 0; i < 2; ++i) SetRecordObject(i, rng.Chance(withObject) ? AnyObject(rng) : nullptr);
}

// A slot of `Derived`'s table, or a member that is not in it, on the world's tool.
template <class Derived, class R, class... A> struct ToolCode {
    void *original, *ours;
    R operator()(A... arguments) const
    {
        return reinterpret_cast<R(__thiscall *)(void *, A...)>(gSide ? ours : original)(W().tool, arguments...);
    }
};
template <class Derived, class R, class... A>
ToolCode<Derived, R, A...> SlotCode(difftest::Context &ctx, int slot, uint32_t rva, void *const *ownTable)
{
    void *const original = shape::GameVTable(Derived::kVTable)[slot];
    if (original != GameAddress<void>(rva)) ctx.Fail("slot %d is another function", slot);
    return {original, ownTable[slot]};
}
template <class Derived, class R, class... A> ToolCode<Derived, R, A...> MemberCode(uint32_t rva, R (Derived::*ours)(A...))
{
    return {GameAddress<void>(rva), shape::CodeOf(ours)};
}
// `body(rng, code)` after `reset(rng)`, on each side.
template <class Derived, class Code, class Reset, class Body>
void CompareTool(difftest::Context &ctx, const Code &code, size_t outcomes, uint32_t trials, Reset reset, Body body)
{
    if (gWorld.state - gWorld.tool < int(sizeof(Derived))) ctx.Fail("the world's tool is too small");
    CompareSeeded(ctx, outcomes, trials, [&](Rng &rng) {
        reset(rng);
        body(rng, code);
    });
}

} // namespace derivedfx
