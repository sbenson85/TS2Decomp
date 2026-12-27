#pragma once
// Opening a file in the editor or the shell: what the effect cheat's `-edit` option does (0xbc9c00, 0x1b14c5 and the two
// helpers of 0xbc9c00). RVAs are 1.18.0.187.
#include <cstdint>

class cRZString;

namespace editor {

// 0x1b184b: the full path of `name` on the PATH into *out; false (out untouched) when it is not there.
bool __cdecl FindOnPath(const char *name, cRZString *out);

// 0x1b18c4 (varargs): starts the program `exe` detached with the words `arg0` and those that follow it (a null one ends
// them), each in quotes. The program's own name (`exe`, quoted) leads the words unless `arg0` is that same text. Returns
// what _spawnv does, or -1 for a null `exe`. At most 32 words are passed.
intptr_t __cdecl SpawnProgram(const char *exe, const char *arg0, ...);

// 0xbc9c00: opens `file` at `line` in SciTE (or Sc1) when one is on the PATH; false when there is none or it did not start.
bool __cdecl OpenInEditor(const char *file, const char *line);

// 0x1b14c5: shows `path` through the shell (ShellExecuteA, loaded by rz::ShellExecuteLoader); a web address is given
// the `url:` prefix. True when the shell took it (its answer is above 32).
bool __cdecl ShowFile(const char *path);

} // namespace editor
