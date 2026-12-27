# Dropping adapters

Part of the standalone shape (`docs/standalone-shape.md`: the rules, the recipe and the checklist; read that first).

Read at the hook step of every shape class (since lane GJ, 2026-10-18): which slot adapters go, and the traps that
replace them.

## Dropping adapters (lane GJ, 2026-10-18; every class from now on)

Once the constructor / factory hooks give every object our vtables, a slot adapter that only the game's vtable reaches
does nothing: it is replaced by "in effect through callers" (docs/verification.md), no hook, the original trapped.

1. **Decide** (with a current `ts2host` build: callers.py scans it for every game vtable our code holds, whatever the
   source form; docs/lane/hook-and-record.md):
   `tools/py -I tools/callers.py --vtable-only --group <status stem> [--class <name>]`. A line `vtable
   slots only (...): its hook can go, "trap": "Hooks.<hook>=1"` is droppable; `<hook>` is the hook its verdict rests
   on (the nearest hooked code that keeps the game's vtable off objects: usually the constructor's, else the factory's;
   destructors, Release and thunks reached only through the vtable don't count, unless their own references are live
   without them: another class's live vtable, our code calling the original; rule: docs/lane/hook-and-record.md,
   "Traps"). When it rests on several hooks the
   line suggests a conjunction, `"trap": "Hooks.A=1&Hooks.B=1"` (lane GT), armed only while every hook holds (e.g. a
   class's constructor and destructor hooks, the COM directors' constructor and Get, a base twin's two hooks). Keep the
   adapter when the entry is a byte match (`"verify": "match"`: matchcheck ties the RVA to our member through the
   adapter; without it the entry is skipped), and for every `keep` line (direct calls, constructors, factories,
   non-virtual members, slots reached from original code). Dropping a hooked slot can change the other entries' deps
   (a deleting destructor's hook stops counting once only the vtable reaches it): rerun `--vtable-only` after removing
   rows and set each trap to what it says now (`status.py --check` reports any that differ).
2. **Remove**: the hook row (`src/hook/tables/<group>.cpp`), the adapter's declaration and definition when no row uses
   it any more, and its calls in the adapters test (the route that calls the adapter on a game-built object; trim the
   trap slots that only it needed). Keep every test that calls our member through our vtable, the Create / constructor
   path and the adapters still hooked; each dropped entry's test must still call its member and name its RVA.
3. **Status entry**: the `"in_effect": "callers"` fields (docs/verification.md, "Status entry fields") with the trap the
   line suggested, and a note saying the adapter is gone and why. Then `tools/py -I tools/callers.py --write-traps`
   (src/hook/trap_table.cpp; a conjunction's further terms go in a shared `kAlso_` array), `tools/status.py --check`
   and `tools/callers.py --check-traps`.
   Where the member itself is what our vtable holds (no adapter: PixelFormat, SimAnticsParams), only the row goes.
   The adapters test's route for a dropped adapter runs the original on both sides, calls our vtable slot, or is skipped;
   a test that checks the object left behind must then expect the original's state on both sides.
4. **In game**: the host reports every hook as the switch `Hooks.<name>` (1 installed, 0 disabled or not matching), so
   the traps arm with the class's constructor hook. Turning that hook off (bisecting) disarms them and the game's own
   slot code serves the game-built objects. A trap that fires logs `trap: original 0x... reached from ...` and stops
   the process with exit code 0x54524150: a caller the check missed (report it, restore the adapter). The armed log
   names every switch of a conjunction (`trap <name> armed at rva 0x... (Hooks.A & Hooks.B)`).
5. **Not only hooks**: the same form carries other switches. The XC static initialisers our build owns
   (db/status/StaticInit.jsonl) have `"trap": "Startup.OwnStart=1,2&Startup.OwnStatics=1"`, the switches under which
   the host's XC runner runs ours in their slots; callers.py covers an XC slot (0xd9a724..0xd9b3a8) together with the
   entry's row in an owned list (src/app/StaticInit*.cpp) and requires the trap to imply those switches. The objects
   those initialisers build stay the image's in game; how our code names them so an image-free build can own them is
   the next section.
