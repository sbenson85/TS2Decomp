#pragma once
// Checks shared by the difftests of the deferred widgets (lane 261223zp): the grids and thumbnails that run in the world of
// tests/ui_clothing_dialogs_fx.h.
#include "ui_clothing_dialogs_fx.h"

#include <algorithm>
#include <initializer_list>
#include <string>
#include <utility>

namespace clothing_test {

template <class S> void LogTables(S &s, std::initializer_list<std::pair<uint32_t, uint32_t>> faces)
{
    const auto side = s.side == 0 ? vtpair::Side::Original : vtpair::Side::Ours;
    for (const auto &[offset, table] : faces)
        Log("table " + Hex(table) + " " + N(vtpair::IsTableOf(vtpair::WordAt(s.object, offset), side, table)));
}

// What a case is about has to have happened, on the original's side too.
inline void Expect(World &world, bool condition, const char *what)
{
    if (!condition) world.ctx.Fail("%s: not so: %s", world.side == 0 ? "original" : "ours", what);
}
inline bool Logged(const std::string &text)
{
    return std::any_of(gLog.begin(), gLog.end(),
                       [&text](const std::string &line) { return line.find(text) != std::string::npos; });
}

// QueryInterface on the object and through its other faces; without an `out` too where the class checks for it.
template <class S>
void AskInterface(S &s, const Entry &entry, uint32_t iid, std::initializer_list<int> faces, bool checksOut = true)
{
    const auto where = [&s](const void *out) {
        return out == &s ? std::string("untouched") : Hex(U(out) - U(s.object));
    };
    void *out = &s;
    s.CallBool("QueryInterface", entry, iid, &out);
    Log(where(out));
    if (checksOut) s.CallBool("no out", entry, iid, static_cast<void **>(nullptr));
    for (const int face : faces) {
        out = &s;
        const bool found = cc_test::CallSlot<bool>(s.Face(face), 0, iid, &out);
        std::string counts;
        for (const int slot : {1, 1, 2}) counts += Hex(cc_test::CallSlot<uint32_t>(s.Face(face), slot)) + " ";
        Log("face " + N(found) + where(out) + " counts " + counts);
    }
}

} // namespace clothing_test
