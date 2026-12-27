# First-call coverage of the original code

How the in-game coverage measurement works and how to run it. Usage of the tool: the docstring of `tools/coverage.py`
(`headline`, `queue`, `deps`, `report`); what the numbers drive: `docs/roadmap.md` (Metrics 1, Campaign order). First
written in lane HY's milestone proposal (`docs/archive/proposals/next-milestones.md`, section 2).

## Mechanism

`src/hook/coverage.h` (mechanism, header-only, tested in `tests/hook_coverage.cpp`), `src/hook/coverage.cpp` (host side),
`tools/coverage.py` (site list and reports), `tools/scenarios/coverage-phases.txt` (the run).

- **One-shot breakpoints on function starts.** The host writes `int3` over the first byte of every listed original
  function, just before the image's entry point runs (after every hook, trap and control patch is in). The first call
  of a function raises one breakpoint exception; a vectored handler (first in line) records the function, the return
  address on the stack, the time and the thread, writes the original byte back and resumes at the same address. Every
  later call runs at full speed. Cost: one exception per function that runs (a few microseconds each; some tens of
  thousands in a run, well under a second in all), nothing per call after that.
- **Rounds.** The host control command `coverage <label>` (`ctl:atframe N coverage <label>` in a scenario) puts the
  breakpoint back on every function hit so far and starts a new round, so each phase of a run (start to menu, a steady
  menu frame, the neighbourhood load, a steady neighbourhood frame, the lot load, live mode) gets its own first-call set.
- **What is listed.** `tools/coverage.py sites` writes every function start of `tsdb.functions()` (Ghidra's functions,
  the static initialisers, the missed functions) that something references: a direct call or tail jump, or a relocated
  dword equal to the start (vtables, callback tables, pushed callbacks), plus the entry point and 12 starts db/status
  knows that Ghidra's list lacks (GZFrameWork_Shutdown 0x14472b and others status.py --check notes). 66,167 sites; 953
  unreferenced starts are left out (dead or misidentified: an `int3` written mid-instruction would corrupt code), and so
  are switch tables Ghidra made into functions (an indexed-table operand, `jmp [eax*4+table]` or `movzx r, byte
  [ecx+table]`, names them; four, 2026-11-03: armed, their int3 byte changed a switch target and crashed lot 10's load).
  Each
  site carries the byte the unpacked exe has there; the host arms only where the mapped image still holds it.
- **What is left alone.** A site starting with our own `jmp` out of the image (a hook, a trap, the frame counter's
  detour) is "ours": our code runs there, nothing to measure. Any other byte difference is "mismatched" and logged.
  So on a replacement run the log shows the original code that still runs; on a reference run (`-Reference`), all of
  it.
- **Output.** `ts2coverage.txt` next to the host, flushed every 250 ms and at each round (format in
  `src/hook/coverage.cpp`): `F <rva> <from> <ms> <thread>` per first call, `R` per round, `O`/`M` for sites left
  alone. `<from>` is `i<rva>` for a return address in the image, `x<address>` outside it (our code calling an original
  through `OriginalFunction`, or a system DLL calling back).
- **Switch.** `TS2HOST_COVERAGE=<site list>` (or `=1` for `ts2coverage-sites.txt` next to the host); `game.ps1` and
  `scenario.ps1` take `-Coverage <site list>`. Unset, `StartCoverage` returns at its first line: no handler, no
  writes, no thread.
- **Why not the alternatives.** Page guards (no-execute code pages, re-protected after each step) see only pages, or
  cost a fault per instruction to see functions; sampling misses short and rare functions and gives no first-call order
  or caller; a tracer (record/replay's) is far too slow for a whole run. Single-byte breakpoints give exact functions,
  order, caller and phase, at a negligible cost.
- **Limits.** Inlined code is invisible (it belongs to its caller); a jump stub counts as its own function; a tail
  jump's target records the caller's caller as `<from>` (the report calls it "tail"); a thread that runs image code
  before arming (none do: arming is before the entry point) would be missed; a site Ghidra placed mid-instruction would
  corrupt code, which the referenced-starts filter is there to prevent, and which the run's own checks (both marks
  reached, no new fault-log lines) would show.

## The run (coordinator)

1. `tools/py -I tools/coverage.py sites` (writes `local/coverage/sites.txt`; again after db/ changes that add functions).
2. Reference: `scenario.ps1 @coverage-phases -ResetUserData -Quiet -Reference -Coverage <main>\local\coverage\sites.txt`,
   then keep `local\game\TSBin\ts2coverage.txt` as `local/coverage/ref-1.txt`. A second reference run (`ref-2.txt`)
   shows how much the sets vary between runs (`coverage.py diff ref-1.txt ref-2.txt --round N`).
3. Replacements on: the same without `-Reference` (`ours-1.txt`). `-Instance N` works too (the file is then in
   `local\game-N\TSBin`).
4. `tools/py -I tools/coverage.py report ref-1.txt` (per round: functions and bytes that ran, by status, library and
   third-party, how much is outside H's direct-call set, not-done bytes by subsystem and by class, originals reached
   from our code); `--todo` for the not-done list of a round; `--json` for everything per function;
   `diff ours-1.txt ref-1.txt` for what our replacements stopped (or started) running.
5. Check the instrument changed nothing: both scenario marks are reached, the host log has no fault lines the
   load-check run doesn't have, and the replacement run's hook call counts look like a load-check run's.

## The reference set (lanes)

`coverage.py queue`, `deps` and `headline` given no runs read the reference set from the main checkout's
`local/coverage/` (from a worktree too) as one session, the union of what ran: `run-1023.txt` (the phases run,
2026-10-23) and `lot6-ref.txt`, `lot10-ref.txt`, `lot50-ref.txt`, `lot50s-ref.txt`, `lot106-ref.txt`, `lot127-ref.txt`
(2026-11-03: the same six rounds, start to lot-live, each on a different occupied lot's live play). All seven have the
whole round sequence (0 start, 1 menu-idle, 2 hood-load, 3 hood-idle, 4 lot-load, 5 lot-live); the lot runs are
`-Reference` runs (every site armed but one), run-1023 left our 8,452 sites unarmed, which the lot runs measure. A
site counts as "not measured" only when every run in the session left it alone. The list is `DEFAULT_RUNS` in the
tool; it prints the set it read on stderr. Runs named on the command line are read instead, and a name that does not
exist where you are is looked up in the main checkout and its `local/coverage/` (`coverage.py queue run-1023.txt`
works from a worktree). The set on 2026-11-04: 5,206 KB of EA code ran, 3,419 KB of it not done (run-1023 alone:
3,227 KB and 2,548 KB).

**Measured 2026-10-19** (commit fa969fe, `local/coverage/run1-3.txt`; two reference runs, one replacement run, quiet,
instances 1-3). The two reference runs recorded the same first-call set (`coverage.py diff`: 0 functions either way);
the replacement run reached no original function the reference runs didn't, and 3,590 functions (411 KB) fewer. Host
logs: every site armed (reference 66,166, replacement 60,670 plus 5,497 ours), 0 mismatched, both marks reached, no
fault lines beyond a smoke run's. Per round, original code that ran in the reference run (EA code not done / all bytes):

| Round | Functions | Bytes ran | EA not done | Third-party | Largest not-done subsystems |
|---|---|---|---|---|---|
| 0 start (entry to frame 900, the menu up) | 13,804 | 2,240 KB | 1,606 KB | 146 KB | framework-gz 345 KB, rendering-gfx 281, scenegraph 143, command-parser 132, ui-game 107, ui-windowing 63 |
| 1 menu-idle (frames 900-950) | 913 | 151 KB | 122 KB | 3 KB | rendering-gfx 54, audio-video 20, ui-windowing 14, ui-game 9, framework-gz 6 |
| 2 hood-load | 10,283 | 2,114 KB | 1,618 KB | 68 KB | scenegraph 307, rendering-gfx 278, framework-gz 277, ui-game 106, audio-video 99 |
| 3 hood-idle | 2,536 | 494 KB | 422 KB | 15 KB | rendering-gfx 123, scenegraph 100, audio-video 77, framework-gz 35, other-ts 26 |
| 4 lot-load | 15,509 | 3,472 KB | 2,711 KB | 250 KB | |
| 5 lot-live | 2,074 | 448 KB | 385 KB | 5 KB | |

Already ours (verified) in round 0: 2,481 functions, 315 KB; library code 171 KB. In the replacement run round 0 the
EA not-done part is 1,568 KB (the rest is ours). Sizes for section 3: **J** (menu-idle + hood-idle minus K's drawing
families and the scene graph): about 120-150 KB (framework-gz 41, audio-video 97 of which the per-frame mixer is most,
other-ts 26, shared-utility 15, ui-game logic); **K** (rounds 0-1 in ui-windowing, ui-game and the 2D/draw part of
rendering-gfx): ui-windowing 77 KB + ui-game 116 KB + rendering-gfx up to 335 KB (device set-up included);
**M** (rounds 0-1, everything): about 1.73 MB EA code + 149 KB third-party + 181 KB library (toolchain's) — inside the
1-2.5 MB estimate. Note command-parser (132 KB in round 0: the start-up's script/cheat parser runs) belongs to M.

## Runtime classes of receivers and arguments

`src/hook/argclass.{h,cpp}` and `tools/argclass.py` (2026-11-15) use the same breakpoints to say which class `this`,
each stack argument and each word of `*this` had when listed functions ran: for receivers the image cannot type (an
object arriving as a parameter, a member no constructor shows). The breakpoint is re-armed by a single step, up to 24
calls a site. An object of the image is named by its vtable (db/classes.jsonl), one of our own build by its RTTI name
("(ours)"). The coordinator runs it before a lane and gives the lane the report (usage: the tool's docstring):
`argclass.py sites 0x... --callers`, a quiet scenario run with `TS2HOST_ARGCLASS` set, `argclass.py report run.txt
--fields`. Reading it: `ecx` means something only for a thiscall; stack words past the function's arity are the
caller's locals; words of `*ecx` past the object's size are its neighbours; a class seen in one scenario is a lead
(tentative), other callers may pass other classes. Not combined with `-Coverage`.

The report also says where `ecx` pointed (the stack, the image, elsewhere): an object on the stack or in the image
whose first word is a member's vtable is likely a structure holding that member, not that class (lane 261115a's
stack object of four strings read as cRZString). Block sizes of heap objects are not recorded (asking the heap about
an arbitrary pointer from inside an exception handler is not safe).

**Global cells.** Every 15 s the recorder also reads the image's writable data for cells that hold or point at an
object: `argclass.py globals run.txt [0xRVA...]` names the class behind a cell (cached singletons and service
pointers, which lanes otherwise work out from the code that fills them), and `argclass.py globals run.txt... --write`
writes the pointer cells with one class to `db/derived-globals.jsonl`, which `tools/annotate.py` types in the Ghidra
program where nothing else types the cell (tentative: the class seen in those runs).

**A longer session by hand** (to reach functions the scenarios don't): from the main checkout, in Git Bash,
`TS2HOST_ARGCLASS="$(cygpath -w "$PWD/local/coverage/sites.txt")" powershell -NoProfile -ExecutionPolicy Bypass -File
tools/game.ps1 start` (the whole image's sites), play, quit, then copy `local/game/EP9/TSBin/ts2argclass.txt` to
`local/argclass/<name>.txt` before the next start overwrites it. Cost is by the functions and cases reached, not by
the session's length: a hood load and a lot give 12,000 functions, 15 MB of file and about 30 MB of memory; at most
16 cases a function are kept. Then `tools/typeflow.py runtime local/argclass/*.txt` and `argclass.py globals ...
--write`, and reload the Ghidra program.

## Runtime receivers of slot calls (slottrace)

argclass sees the classes that reach a function; slottrace sees, for each slot call in `src/`, the classes of the
objects it calls through, so a call written by slot number (`RawSlot<5>(p)`, `VirtualCall<..., 5>(p)`, `Call<5>`)
can become a named interface call (`As<ifaces::cIFoo>(p)->Bar()`) on evidence. It is a diagnostic build, CMake option
`TS2_SLOTTRACE` (OFF by default; its own build directory, `build-slottrace\`): `SlotObject`, the object parameter of
vtable.h's helpers, becomes a class that carries the caller's `std::source_location`, and each call records file,
line, column (of the object argument) and slot with the receiver's vtable RVA; named views (`As<>`) record slot -1.
A receiver whose vtable is in our host (`ts2host.exe`: one of our own C++ classes) is recorded too, as its vtable's
offset from the host's base (an `H` line; the same table, a tag bit); with several bases, the vtable recorded is the
one the call used (the base subobject's). Receivers whose vtable is in neither module are only counted (`foreign`).
The normal build is unchanged (`SlotObject` is `const void *` there).

**The table** (`src/hook/slottrace.cpp`) is static and decided at build time: 524,288 entries of 20 bytes plus the
order list, about 12 MB in all, nothing allocated per call or per flush and no growth with the session's length. It
keeps at most 262,144 distinct (place, slot, class) tuples (half full, so the probes stay short); `src` has about 11,100
call sites and a few classes reach each, so a session that reaches every site fits. When it is full, new tuples are
counted in `dropped` and left out, and the game carries on. Every 500 ms the recorder appends the tuples new since the
last flush and rewrites the header line in place (a crash loses at most that interval):

```
# ts2slottrace 3 tuples      12345 foreign        678 dropped          0 table 524288 max 262144 host 6b023c04
F 350 ..\src\gz\cParserSlots.cpp
C 350 357 72 9 e7db4c          file id, line, column, slot, image vtable rva (hex)
H 350 32 59 1 7020c8           the same, a host vtable: offset from ts2host.exe's base (hex)
```

`host` is ts2host.exe's PE TimeDateStamp, which is the `Timestamp is` of the linker map of the same link. Format 2
files (before H lines) read as before.

A **truncated run** has `dropped` above 0: its later new receivers are missing (sites reached only late in the session
may show fewer classes, or none). `slotrecv.py` names it (`run <name>: ... dropped (TRUNCATED ...)`); the records it
did keep are still good. Each run writes its own file, `local/game/EP9/TSBin/ts2slottrace-<date>-<time>-<pid>.txt`,
so a second session never overwrites the first.

**A traced run**, from the main checkout in Git Bash: `TS2_SLOTTRACE=1 TS2HOST_SLOTTRACE=1 powershell -NoProfile
-ExecutionPolicy Bypass -File tools/scenario.ps1 <steps> -Quiet` (or `tools/game.ps1 start` the same way, to play by
hand). `TS2_SLOTTRACE=1` builds and deploys from `build-slottrace\`; `TS2HOST_SLOTTRACE=1` arms the recorder (the
traced build does nothing without it). `game.ps1 start` then keeps the build's map with the run: once
`ts2slottrace-<date>-<time>-<pid>.txt` appears, it writes `ts2slottrace-<date>-<time>-<pid>.map` beside it (the map's
stamp, base and `??_7` vtable lines, about 150 KB), and only when the map's stamp is the deployed exe's (else it says
so and keeps none). Copy the `ts2slottrace-*.txt` files **and their `.map` files** to `local/slottrace/`: a run's `H`
records are named only through its own map (a later build's map would name the wrong classes), and slotrecv refuses
them without it (`run ...: REFUSED: no map`) or with another build's (stamps differ). **Back to normal:**
the next start without `TS2_SLOTTRACE` rebuilds and deploys `build\`. The traced host is bigger and slower (each slot
call writes a few words); it is for gathering, never for smoke runs or `difftest`.

**Reading runs:** `tools/slotrecv.py report local/slottrace/*.txt [--file src/...]` (per call: the classes seen and
the interfaces that fit them); `tools/slotrecv.py receivers local/slottrace/*.txt --out local/slottrace/receivers.jsonl
[--summary]` (any number of runs, merged: one line a call, `{file, line, col, slot, iface, classes, runs}`, with
findings: a slot the source does not read there, a record on no call, a named view whose class does not fit;
`--summary` counts slot calls in src, seen and resolved per subsystem, then a scout queue: the classes seen at calls
with no fact for the slot, most calls first).
**Our own classes** (`H` records): the map names the vtable, `??_7Class@@6B@` (Class's own) or `??_7Class@@6BBase@@@`
(Class's vtable for its base Base, which is what the call used). slotrecv checks it as the database class of the same
name (the game class ours reimplements) at Base's offset there, else as Base's own interface (a vtable for Base starts
with Base's slots in Base's order); the method at the slot comes from the facts, as for image classes (`host_face` in
slotrecv; the compiler's own word for which base, so no C++ parsing). Output marks them: `ours` in `report`'s class
lines and in `receivers --out` rows (`{"ours": {checked class: ["Class{for Base}"]}}`), and the scout queue lists them
as `ours Class{for Base}`.
Run slotrecv on the commit the traced build was made from, since records are keyed by line and column (`--root` for
another tree). Then `tools/slotsweep.py <files> --receivers local/slottrace/receivers.jsonl` converts on that evidence
(`by: runtime`) and reports where the runs disagree with a comment, a declared type or an existing named call.
**For a structuring lane's brief** (later commits moved the lines): `tools/game.ps1` heads each kept map with the
build's source commit (`Source commit is <sha>[ dirty]`) and `receivers --out` rows carry it as `commit`; run
`receivers --out` at that commit as above, then from today's tree
`tools/py -I tools/slotrecv.py brief --receivers local/slottrace/receivers.jsonl [--since <commit>] [src/files or dirs]
[--json]` (`--since` only for runs from before 12-01, whose maps carry no commit): per file, each slot call still there
with its classes and `Iface::Method` at today's line (a row whose line changed since, or whose call was named since, is
counted as gone). The 11-22 receivers carried to 11-30: 1,122 calls in 207 files kept, 419 gone. `--json` prints the
document alone (the note goes to stderr), and `tools/slotsweep.py <files> --receivers brief.json` takes it as
line-keyed records at today's lines, so the sweep runs on today's tree.

**Facts for the scout queue** (`tools/recvfacts.py`, lane 261201b): where the runs saw a slot called on a class whose
interfaces have no fact for it, `tools/py -I tools/recvfacts.py local/slottrace/<runs>/*.txt --root <traced tree>
[--top 10] [--only Class] --out facts.json --report report.txt` proposes one fact a slot: on the base interface that
introduces the slot (the lowest class of the chain whose vtable reaches it; a slot already on an interface of the chain
stays there; an interface written by hand in `src/ifaces/` is skipped), the db name where one exists, else
the interface's name list, else `vf<slot>_<Iface>`; arguments from the implementations' `ret N` (all agreeing; x87 or float parameter use from the
bodies), the return from `tools/retwidth.py` (void where no body sets eax, the joined width otherwise; `void*` when
every source call already uses the u32 result as a pointer; undecided or mixed widths skipped and listed). It never
replaces a confirmed fact or another lane's; `--redo` (with `--resolve-db` naming a db copy without the lane's own
rows) re-proposes the lane's own tentative `recvfacts:` rows. Record the output with `tools/ghidra.py annotate
--apply facts.json --tentative --lane L`, then export and run the full difftest suite; `src/ifaces/` headers follow, since CMake runs ifacegen into
`build/generated/ifaces` (a lane rebuilds, never edits headers). The 11-30 runs, top ten classes: 99 facts on 5
interfaces (21 `void*`), resolved calls 1,437 -> 1,699, the slotsweep dry run 777 -> 968 conversions; every name is a
placeholder until a lane reads the bodies.

**Argument counts on the runs' receivers** (`tools/aritycheck.py`): the nested-call misreading (an outer call's pushes
read as the inner call's, `RawSlot<10>(t, RawSlot<6>(o, 1u))` for `RawSlot<10>(t, RawSlot<6>(o), 1u)`) balances in
total, so the /O2 build and the differential tests pass it; the callee's `ret N` decides. `aritycheck.py calls RUN...
[--rev REV | --root DIR]` takes each recorded (call, vtable), finds the image function at vtable[slot] (thunks,
adjustor thunks and `mov r,[ecx]; jmp [r+off]` self tail jumps followed), and compares its popped words with the words
our call passes (exact, or `approximate` when an argument's size is a guess); results by value through a hidden pointer
count one word. Files whose records do not fit the given source (a build of another version) are skipped and named:
pass the traced build's commit. `aritycheck.py facts` checks each method fact's parameter words against every
implementing class's `ret N`; `aritycheck.py nested [RUN...]` lists every slot call with arguments nested in (or
feeding) another slot call, with the inner callee's count where a run or fact gives one: the queue to read against
the original. `aritycheck.py all RUN...` runs the three. Receivers with our own vtables (`H` records) are checked in
`calls` against the parameter words of the facts that fit them (slotrecv's `host_face`), marked `ours` and counted on
their own summary line; with no fitting fact they are counted, not checked.
The same bug crashes a `TS2_ESPCHECK` build (/RTCs); `tools/espfind.py ts2host.log --map
build-espcheck/Release/ts2host.map` names and groups its findings by the first frame that is not a slot-call helper
(the map must be the same build's).

### Coverage per scenario phase (lane 261201c, 2026-12-01)

**Method:** a traced build (`TS2_SLOTTRACE=1` deploy) runs a tour with `TS2_SLOTTRACE=1 TS2HOST_SLOTTRACE=1` and
`phase-X` marks; `tools/slotcut.sh` copies the growing trace at each mark; `tools/slotnew.py --base
local/slottrace/261130/*.txt --base-root <that commit's src tree> --cuts <cuts>` prints, per cut, the slot calls seen
so far, those first seen since the previous cut, and of those the ones the 11-30 baseline never saw. A cut named after
phase X holds everything up to X's start, so its "first seen" row belongs to the phase before it. Cuts:
local/slottrace/261201c/ (tour1-* is tour-belladonna, wide3-* tour-wide).

**tour-belladonna** (this tree: 9,470 slot calls in src; the baseline saw 4,372, of which 3,907 carry to this tree):

| cut (phase start) | seen so far | first seen | not in baseline |
|---|---|---|---|
| menu | 1060 | 1060 | 1 |
| hoodview | 1594 | 534 | 7 |
| hood | 1600 | 6 | 0 |
| lot | 3056 | 1456 | 27 |
| live | 3118 | 62 | 0 |
| buy | 3465 | 347 | 20 |
| build | 3467 | 2 | 2 |
| save | 3484 | 17 | 17 |
| tohood | 3541 | 57 | 11 |
| hood2 | 3565 | 24 | 13 |
| lot2 | 3601 | 36 | 0 |
| tohood2 | 3601 | 0 | 0 |
| hood3 | 3603 | 2 | 2 |
| cas | 3669 | 66 | 2 |
| hood4 | 3687 | 18 | 10 |
| quit | 3687 | 0 | 0 |
| end | 3780 | 93 | 0 |

3,780 seen, 112 of them not in the baseline; baseline and tour together 4,019 of 9,470 (42.4%). The baseline's
scenarios had already reached most of what one tour reaches: a tour's value is the paths they don't take.

**tour-wide beyond tour-belladonna** (`--cuts tour1-99-end.txt wide3-*.txt`: the first cut is all of tour1, so each
later row is what tour-wide adds; the phase column names the phase the row belongs to):

| phase | first seen | not in baseline | subsystems (not in baseline) |
|---|---|---|---|
| start to menu | 1 | 1 | ts 1 |
| hood entry, notices | 0 | 0 | |
| hood until deco | 4 | 4 | ts 4 |
| deco (each category, the refused placement, undo) and lot 10's load | 12 | 12 | ts 11, gz 1 |
| live | 0 | 0 | |
| buy (each category, item placed, undo) | 15 | 13 | ts 8, simantics 3, sg 1, ui 1 |
| build (each category) | 4 | 3 | ts 3 |
| save | 31 | 30 | sg 24, rz 3, world 3 |
| back to the hood | 0 | 0 | |
| hood2 until the chooser | 1 | 1 | gz 1 |
| chooser, Desiderata chosen | 0 | 0 | |
| Desiderata's load and its three notices | 104 | 90 | ts 88, cas 2 |
| hood3 | 0 | 0 | |
| quit | 25 | 9 | rz 5, gz 2, ts 1, cas 1 |

The two tours together saw 3,977 slot calls, 275 not in the baseline; with the baseline, 4,182 of 9,470 (44.2%). The
second neighbourhood is worth most (104); buy and build categories add little beyond tour-belladonna's single
category; the deco categories almost nothing. Paths neither tour takes, so the likely next gains (not measured):
CAS beyond its first screen, directing a Sim (no interaction is ever chosen), building that draws walls or floors,
and other neighbourhoods' lots.

## Own functions entered (entrytrace)

Hook counts miss most of our running code: a COM factory wired to our class, a virtual call through a vtable of ours and
a direct call never pass a hook. `TS2_ENTRYTRACE` (CMake option, OFF by default; its own build directory,
`build-entrytrace\`) records every function of `ts2core` and the hook tables that is entered, however it is reached. Off,
no flag, source or link option changes. The build passes `/Gh`, so each function starts with `call __penter`
(`src/hook/entrytrace.asm`), which sets one bit for the function and gives back every register and the flags; it calls
nothing and allocates nothing (about 9 ns a call). The bitmap is an eighth of the program's code size. The trace build links with
`/OPT:NOICF`: an ordinary link folds equal bodies, and one address would then stand for hundreds of functions.

**Recording** needs no switch at run time and works in every program of the build (`ts2host`, `difftest`, `boot_check`
and the other image-free programs): a TLS callback starts it before the program's static initialisers and writes the file
at `ExitProcess`, which is how the game's CRT ends the process. The host also rewrites the file every 5 s while it grows,
for a game ended from outside. The file is `TS2_ENTRYTRACE_OUT` (a file, or an existing folder), else
`ts2entries-<date>-<time>-<pid>.txt` beside the program. Runs of several processes at once need the folder form or the
default: with one file name, the last process to end wins.

**A traced run**, from the main checkout in Git Bash: `TS2_ENTRYTRACE=1 powershell -NoProfile -ExecutionPolicy Bypass
-File tools/scenario.ps1 <steps> -Quiet`; the next start without the variable deploys `build\` again. Keep
`build-entrytrace/Release/ts2host.map` **and** `ts2host.exe` with the runs: only the map of the same link names the
addresses (the build stamps are compared, another build's map is refused), and the exe says which functions can record
themselves. Without the game:

```
TS2_ENTRYTRACE=1 powershell -NoProfile -Command '. tools/common.ps1; Invoke-Build boot_check'
TS2_ENTRYTRACE_OUT=boot.txt build-entrytrace/Release/boot_check.exe --check
tools/py -I tools/entrycov.py boot.txt --map build-entrytrace/Release/boot_check.map
```

**Reading runs:** `tools/entrycov.py RUN... --map MAP [--by-file] [--by-group] [--hook-log ts2host.log] [--json]` merges
the runs and prints the functions entered of those linked, in all and by source folder, file or status group; with
several runs, what each adds to those before it (which scenario is worth running). `unhooked` counts the entered
functions no hook table names; with `--hook-log`, also the hook targets that ran while their hook counted no call.
`--functions entered|missed|unhooked --file 'src/ts/*'` lists them.

What the numbers mean:
- The total is the functions **the link kept**, not the source's: an inlined call counts as its caller, an unreferenced
  function is dropped by `/OPT:REF`, and each program links another set. Compare runs of one program.
- Naked functions and compiler thunks (this-adjusting, vtordisp) record nothing and are not in the total. Library
  templates, the initialisers of statics and header code in the hook tables' objects are listed apart.
- A header's function belongs to the object whose copy the linker kept. When that is a host, harness or program object,
  which are not instrumented, the function is not seen.
- Status rows and hooks are matched to functions by class and method name, so namesakes (overloads) share a result, and
  a row with no function of that name is `unlinked`, not missed.
- Entered is not verified: it says a scenario reaches the code, nothing about the result.

## Indirect calls of the original's own code (DynamoRIO)

**DynamoRIO indirect-call trace** (run in game since 2026-11-22). The tools above see what *our* code calls; db/ has the
original's direct calls. This records the original image's own **indirect** calls (`call [reg+N]` through a vtable,
`call reg`, function pointers, `jmp [reg+N]` tail calls): for each call site in the image, the targets seen in a run
with their counts. A `call [reg+N]` site's slot is N/4, and the classes whose vftable has that target at that slot are
its receivers: names for methods and receivers in code nobody has reimplemented yet (a scout lane types them in Ghidra).

**How:** the game runs under DynamoRIO (`drrun`, 11.3.0, in `local/tools/dynamorio/`, never committed) with our client
`tools/drtrace/drtrace.c` (built into `build-drtrace/`). The image is mapped by the host, not the Windows loader, so
the client takes its range as an option: base 0xa0000000 (kGameBase) and the unpacked exe's SizeOfImage, 0x120f000
for 1.18.0.187; the host logs the same as `image mapped at A0000000 (18935808 bytes)`. Only indirect calls and jumps
whose instruction lies in the range are instrumented (jump tables, `jmp [index*4+table]`, and returns are not); each
execution is a clean call that counts (site, target) in a lock-free table (1M pairs). The file,
`ts2drtrace-<pid>.txt` beside ts2host.exe, is rewritten every 10 s (`-Interval`) and at exit, so a crash or
`game.ps1 stop` (no exit event) keeps the last write. Lines: `I|J <site rva> <reg|mem|memx|abs> <disp|-> <target>
<count>`, target an image rva, `H<offset>` in ts2host.exe, `M<module>+<offset>` or `?<address>`.

**Commands** (main checkout, Git Bash; `tools/drtrace.ps1` wraps `scenario.ps1` with `TS2_DRTRACE=1`, which
`game.ps1 start` honours by starting the host under drrun and returning the game's process, so the exit watcher,
`stop` and the scenario's waits act on the game, not drrun):
- once: `powershell -NoProfile -ExecutionPolicy Bypass -File tools/drtrace.ps1 -Setup` (download 390 MB, unpack
  1.8 GB, sha256 checked; builds the client, 10 s);
- a run: `TS2_SCENARIO_TIMEOUT_SCALE=4 powershell -NoProfile -ExecutionPolicy Bypass -File tools/drtrace.ps1
  @own-start-menu -Quiet` and the same with `-Reference`. End the steps with `quit:` (a clean exit writes the whole
  run). The trace lands in `local/drtrace/<stamp>-ours.txt` (or `-ref`), with the run's ts2host.log, ts2exit.txt
  and drrun's output (`ts2drrun.log`, `ts2drrun.err.log`) beside it;
- reading: `.venv/Scripts/python -I tools/drcalls.py local/drtrace/<run>.txt [more runs] [--unowned] [--json]`: per
  site its function (name, status), slot, the targets named, receiver classes; totals (sites, one or several targets,
  targets not at a function start). Imports (`call [IAT]` into other modules) are counted, not listed (`--imports`);
- facts for later lanes: `.venv/Scripts/python -I tools/drfacts.py local/drtrace/<run>.txt [more runs] [--kind
  summary|missed|receivers|callees|unreached] [--subsystem NAME] [--min-count N] [--all] [--json] [--out FILE]` (lane
  261122j; its docstring has the rules). Over the sites in functions nobody owns: `missed`, targets that are not a
  function start (db/functions.jsonl with db/missed-functions.jsonl and the static initialisers merged; a target only
  `J` sites inside its own function reach is `own-jump`, that function's own code), `certain` on missedfuncs' rule
  (padding or a `ret` before it, or it starts where a record ends); `--certain-rvas FILE` writes them for
  `missedfuncs.py --add-file FILE "how"`. `receivers`, per `call [reg+N]` site: the classes holding each target at slot
  N/4 and the receiver (the most derived class every one is or derives from with the slot at that face; a body folded
  across unrelated classes is split into clusters), `declares` (the least derived), the method name (db/methods/ fact or
  db/interface-slots.jsonl); targets in ts2host.exe (our classes) are counted, not named (no map is kept with a
  DynamoRIO run). `--callsites FILE` writes annotate `callsite` entries for the certain sites whose method has a fact.
  `callees`: per function, its indirect callees with counts (db/functions.jsonl's `callees` are direct calls only).
  `unreached`: per class of the subsystem, how many of its vftable entries were targets. `summary`: the counts per
  subsystem. Results of the 2026-11-22 manual sessions: docs/subsystems/scenegraph.md and animation.md, "What the manual
  traces show";
- edges in db/: `tools/py -I tools/drfacts.py <every .txt trace, not the ts2exit.txt files> --write-edges` writes
  db/indirect-calls.jsonl (every site, owned callers too; fields in db/README.md; about 30 s for the nine 2026-11-22
  traces: 50,867 sites, 44,399 slot sites, 30,603 with a certain receiver, 35,716 function-to-target edges over 8,439
  functions). Rerun it after a new trace and commit the file. tsdb.functions() merges `indirect_callees`;
  `tools/vcallees.py <RVAs | --class C | --group G> [--todo] [--json]` answers "are this caller's virtual callees
  declared and done" per site (`done`, `impl-open`, `undeclared`, `unknown`) and counts the function's indirect call
  instructions no trace saw; lanepack prints `vcall` lines. **The edges are evidence from the traced sessions, not the
  full set**: a site never executed is unknown, not "none", and a function already ours ran as our code in the `-ours`
  traces, so its original sites come only from the `-ref` run;
- edges in Ghidra's pseudo-code: `tools/py -I tools/calltargets.py --group G [--group G2] | RVAs | --all --out f.json`
  then `tools/py -I tools/ghidra.py annotate --apply f.json --lane L --tentative` (lane 261130l; the docstring has the
  rules). A `calltarget` (call override reference) turns `(**(code **)(*p + 0x24))(p, x)` into `Class::Method(p, x)`
  where one settled body ran and that body is no folded one; a `callnote` pre-comment `traced: Recv::Method -> A::f
  x12, B::g x3 (2 runs)` covers the rest (several targets, folded bodies, tail calls, typed slots with an untyped
  body). After a new trace: `--write-edges`, then calltargets `--skip-recorded` for the new sites (a changed count
  replaces the entry). Recorded on 11-30: objects and world-lot (1,945 calltarget and 3,956 callnote entries in
  1,268 functions). Not yet recorded: the rest of the unowned sites (`--all`: 10,715 calltarget and 15,852 callnote).
  The kinds take effect once the server runs the ApplyDb from that lane;
- checks without the game: `tools/drtrace/selftest.ps1` (a small program with known virtual and function-pointer
  calls, two threads, and a killed run), `tools/tests/test_drcalls.py` and `tools/tests/test_drfacts.py`.

**The first game run must show:** ts2host.log as usual (`image mapped at A0000000 (18935808 bytes)`, hooks
installed, the menu mark); drtrace's line `drrun pid ..., game pid ..., range a0000000+120f000`; ts2exit.txt with the
game's own exit code; a trace whose header has `range a0000000 120f000`, `written at exit`, pairs well above zero and
`0 calls not counted`, and `end` as its last line; `ts2drrun.err.log` empty. In ours, calls into hooked functions
still name the image entry (the hook's jump is at it); calls from our own code are not recorded (outside the range).

**Known limits:** slow: DynamoRIO translates all code the process runs (driver and Steam DLLs too), so start-up and
loading are several times slower, and each recorded indirect call costs about 20 ns more (self-test: 50M virtual
calls, 0.19 s under DynamoRIO without the client, 1.3 s with it, 0.16 s native); use `TS2_SCENARIO_TIMEOUT_SCALE`.
Timing-dependent behaviour changes with the speed. Not with `-Coverage` (int3 breakpoints patched in and out) or
other diagnostics that patch code during the run (DynamoRIO handles code changes, at a cost; untested here). The
periodic write runs on a game thread (DynamoRIO 11.3's client threads crash on this Windows build), so a game that
stops making indirect calls, new code or threads also stops writing until exit. Counts under heavy contention are
exact (atomic adds), but a pair table over 1M pairs drops the excess (`calls not counted` in the header).

**First game runs (2026-11-22, DynamoRIO 11.3.0, quiet):** the reference build ran to the main menu and quit cleanly
(65 s; 18,195 sites instrumented, 53.7M calls). Our build crashed twice of two inside DynamoRIO's own fragment lists
about 30 s in (`prepend_fraglist`, a corrupt heap pointer; the last periodic write was kept); with `-disable_traces`
or `-thread_private` it runs (menu and quit in 97 s), so `-disable_traces` is drtrace.ps1's default
(`TS2_DRTRACE_DROPTS` overrides it). With that: `@hood-riverblossom-shots` on our build loads the neighbourhood at the
scenario's usual waits with timeout scale 4 (12,520 unowned sites, 160M calls; the frames differ from an untraced
run's, so pictures from a DynamoRIO run are not comparable), and the slot trace runs beside it
(`TS2_SLOTTRACE=1 TS2HOST_SLOTTRACE=1`). `ts2drrun.err.log` is not empty in a good run: Steam prints two lines there
(one holds the Steam id: the file stays in `local/`). Open: drcalls lists library code (expat, the CRT) first; a
filter by library match would help.

**Manual sessions (2026-11-22, lane 261122j's reading):** two sessions of our build played by hand (neighbourhood and
Create-a-Sim, 18 min; a lived-in lot, 64 min) plus the two scripted runs 120649 and 122441, read with drfacts: 40,519
sites in unowned code, 35,339 of them `call [reg+N]` slot sites; 22,685 of those have a certain receiver, 9,821 call only
our own classes (vtables in ts2host.exe: unnamed, no map kept), 2,234 involve a body folded across unrelated classes,
370 have no single common base, 98 a target no vftable holds at that slot (function pointers in structures, and `call
[reg]` where the register already holds vptr + 4k: the target is in a vftable at another slot, 50 site/target pairs).
Indirect call edges: 35,250 over 5,929 functions. Of the 62 targets drcalls listed as not a function start (79 site
pairs), 61 were already in db/missed-functions.jsonl (60 found by Binary Ninja on 2026-10-24); the last, 0xe735d (a
5-byte `jmp` stub after another at 0xe7358, reached by `jmp [0xa1083290]` from 0xe7377 and 0xea0d7), was added. A kept
host map (`<run>.map`, as tools/game.ps1 keeps for the slot trace) would name the 9,821 host-only sites.

## Where the time goes (sampling profiler)

**A diagnostic** (run in game since 2026-11-22): where start-up and loading spend their time (about
30 s to the main menu, 80 s for a neighbourhood, more for a lot), with a view to an optional faster loading mode for
tests. Unlike the coverage above it says how long, not whether.

**How:** with `TS2HOST_PROFILE=1` the host (`host/control_profile.cpp`, sampler in `host/shared/profiler.h`) starts a
sampler thread just before the game's entry point. Every `TS2HOST_PROFILE_MS` (default 2; a high-resolution waitable
timer, so the system timer resolution is left alone) it takes each sampled thread in turn: `SuspendThread`,
`GetThreadContext` (Eip, Esp, Ebp), a copy of at most 256 stack words from Esp (`ReadProcessMemory` on our own
process, clamped to the thread's stack base: never a fault), `ResumeThread`. Between suspend and resume it makes system
calls only and writes only memory allocated beforehand: no heap, no CRT, no lock a suspended thread could hold (the
heap's, the loader's, a FILE's), so it can't deadlock on the thread it stopped. After the resume the copy becomes a
call stack: the leaf (Eip); the Ebp frame chain while each frame lies in the copy above the last and its return slot
holds a return address; between chain frames (and below the first) the words that are return addresses (frames of
functions without a frame pointer: gap frames); past the place the chain breaks, the same scan to the end of the copy.
A return address is a word in an executable section of the image, the host or a loaded DLL whose preceding bytes
encode a call (`e8 rel32` whose target is code, or one of the `ff /2` forms). At most 24 frames. Identical stacks are
counted together per phase and thread (a fixed table of 131,072 stacks; the excess is counted as `dropped`).
Threads sampled (`TS2HOST_PROFILE_THREADS`): `game` (default) the main thread (the one that runs the image's entry
point) and every thread whose start routine is in the image; `main` the main thread only; `all` also the threads DLLs
and the system start (thread pool, driver, audio). Threads started in the host (control worker, writers, the sampler)
are never sampled: their start routine is in ts2host.exe. It works the same in `-Reference` runs.

**Phases:** a new one starts at each `mark <text>` control command (the `control: mark ...` log lines that `until:`
steps wait for) and when the control worker finds the game's window (`window`); the first is `start`.

**The file:** `ts2profile-<start>-<pid>.txt` in `TS2HOST_PROFILE_DIR` (game.ps1 sets `local/profile/`; beside the host
otherwise), written at once, rewritten every 10 s (a killed run keeps its data to the last write) and at exit (the
image's `ExitProcess` import is wrapped while armed, and the host's own exit runs it too). game.ps1 keeps the host's
linker map, function symbols only, beside it as the same name `.map` (taken only when its stamp is the deployed
host's). Lines:
```
# ts2profile 1
interval_us 2000                      pick game
image a0000000 0120f000               host 00400000 <size> stamp <PE TimeDateStamp of ts2host.exe>
started <local time> pid <pid> process_ms <age of the process when the sampler started>
elapsed_ms <since the sampler started>
stats ticks N samples N failed N dropped N suspend_us N stacks N writes N write_ms N write_failures N
T <index> <tid> <m|i|o> <start routine> samples N [gone]        (main, image, other)
D <base> <size> <module>                                          (loaded modules at the last write)
P <ms> <name>                                                     (phases in order: P 0 start first)
X M<module>+<off> <export>+<delta>                                (DLL addresses by the nearest export below)
G <phase> <thread index>                                          (the S lines below are that phase's and thread's)
S <count> <leaf> <caller> <caller> ...                            (innermost first)
end
```
A frame is an image RVA (hex), `H<offset>` in ts2host.exe, `M<module>+<offset>` or `?<address>`; suffix `~` for a
gap frame, `*` for a scan frame, none for the leaf and chain frames.

**Commands** (main checkout, Git Bash; the profiler needs no build switch):
- start-up to the menu: `TS2HOST_PROFILE=1 powershell -NoProfile -ExecutionPolicy Bypass -File tools/scenario.ps1
  @own-start-menu -Quiet` and the same with `-Reference`;
- a neighbourhood and a lot: the same with a scenario that marks each stage (lane 261122f's report proposes one:
  marks at fixed ticks with `until:` on them, as `load-check`);
- reading: `.venv/Scripts/python -I tools/profile.py local/profile/<file>.txt [--phase NAME] [--thread main]
  [--top N] [--callers FUNC] [--json] [--collapsed OUT] [--chain-only]`: per phase and overall the wall time,
  samples per thread, the top functions by self and inclusive samples (name, status, subsystem, module), self samples
  by subsystem and by module, and the waiting share (leaf in a wait/sleep, file I/O or message-wait call, by ntdll,
  win32u and kernelbase export names). `--collapsed` writes `thread;root;...;leaf count` lines for flame graph tools;
- checks without the game: `tools/difftest.ps1 -Filter host_profile` (synthetic stacks, and the sampler on the test
  runner's own threads: a spinning thread's samples sit in its loop with its caller next, a waiting thread's leaf is in
  ntdll) and `tools/tests/test_profile.py`.

**Limits:** a sample is where a thread was when the sampler woke, so code that runs in step with the 2 ms timer is over-
or under-counted, and a thread that is runnable but not running counts like a running one (CPU time is not
measured: a waiting share is what the stack says). Frames between the leaf and the first frame-pointer frame, and
between chain frames, are found by the scan, which can also pick up stale return addresses left in unused stack slots
(`--chain-only` drops scanned frames to compare); in code without frame pointers, which is much of the image and the
system DLLs, the inclusive counts rest on the scan. 256 words of stack: a deep or large-framed stack loses its outer
callers (the top-level loop shows less in inclusive time than it should). Each sample stops the thread for the
suspend, context and copy (`suspend_us` in the header: the total time threads stood still for the profiler); with the
default `game` threads that is about 30-35 us per thread every 2 ms (measured on the test runner: GetThreadContext
under WOW64 is most of it), so each sampled thread runs about 1.5-2% slower, and the sampler thread uses a few percent
of one core per sampled thread. The sampler thread runs at time-critical priority (on a fixed schedule from its start:
the high-resolution timer wakes about 0.4 ms late, made up at the next tick) and its periodic write (every 10 s,
`write_ms`) at normal priority. A DLL frame's export name is the nearest
export below it, which for internal functions is a neighbour's name plus a large delta.

### What the main thread waits on (profiled and confirmed 2026-11-22)

**The wait is IDirect3DDevice9::Present, nothing else.** The first profiles (local/profile/ts2profile-20261122-134034,
-134445; -134919 with `presentevery 10`) were read again with Microsoft's public symbols for the d3d9.dll and dwmapi.dll
of this PC (SysWOW64; d3d9 image size 0x179000, dwmapi 0x25000). Every waiting main-thread stack, with or without
`presentevery`, has the same chain frames (frame-pointer frames, not scanned):
`ntdll ZwWaitForSingleObject <- KERNELBASE WaitForSingleObject <- dwmapi DwmpDxGetWindowSharedSurface (+0x30c) <- d3d9
GetRedirectionSurfaceFromDwm <- d3d9 DdBltLH <- ... <- d3d9 CSwapChain::PresentMain`, and where the stack reaches further,
`<- CBaseDevice::PresentMain <- CBaseDevice::Present` (once through Steam's gameoverlayrenderer.dll, which wraps Present
in the game copy). That is the windowed (blt-model) Present of a non-Ex Direct3D 9 device copying the back buffer into the
window's DWM redirection surface and waiting for DWM to hand the surface over: about 30 ms per Present in quiet runs
(~25 Presents a second at ~80% waiting; with every 10th Present, ~70% waiting over ~9x as many frames: the same ~30 ms
per Present that still reaches Direct3D). In the run with `presentevery 10` a host frame (`H...`, our Present wrapper)
sits between the d3d9 frames and the scan frames: the wait is the Present our wrapper lets through. There is no second
wait.

**FUN_a0930e20 was the scan's mistake.** The game frames under the d3d9 ones are all gap frames (`~`): stale return
addresses left in stack slots that the d3d9 frames don't overwrite. 0x930e65 is the return from FUN_a0930e20's call to
std::vector::erase (0x1bf8a8); 0x931cf3 the return from cGZWin::vf138's (0x931ca0) call to 0x930e20; 0x932022 one in
cGZWin::vf136 (0x931d2c). FUN_a0930e20 (`this`, start index) calls slot 138 (+0x228) of each element of a vector at +4
from that index to the count at +0x10, erases the rest and stores the count: no Direct3D at all. Where the call chain
beyond a DLL's frames matters, read the profile with `--chain-only`.

**What the game itself offers (checked; none is a frame limiter):**
- the presentation interval: cDeviceDX::BuildPresentParameters (src/gz/cDeviceDX.cpp) asks D3DPRESENT_INTERVAL_IMMEDIATE
  unless settings flag 0x1 is set, and then still IMMEDIATE when device feature 3 (`disableVSyncSupport`, a boolProp of
  Graphics Rules.sgr, set true for many cards "to work around flickering UI") is on, else D3DPRESENT_INTERVAL_ONE. The
  `vsync` cheat (cVSyncCheat, vtable 0xeb7954; slot 4 0xcb91b0) sets or clears that flag through 0x18af30 (the current
  device's slot 21 SetFlags; on failure the old flags back, or the device reported lost). With IMMEDIATE, Direct3D doesn't
  wait for a vertical blank; the DWM wait above is there either way in a windowed run;
- settings flag 0x20 (cDeviceDX::kFlagWaitForGpu) waits for the GPU after every Present (cDeviceDX::WaitForGpu); none of
  the profiled stacks is in it;
- no frame-rate or sleep option: the image has no string with "frame rate", "fps", "frame limit" or "max frame" other
  than the effects' `kFrameRate` and `frameTimeInfo` names, and the main thread's stacks have no Sleep. The waits that
  pace start-up and loading are the Presents.

**Not done, worth a try:** D3DPRESENT_DONOTWAIT through IDirect3DSwapChain9::Present (returns D3DERR_WASSTILLDRAWING
instead of waiting; whether the DWM redirection wait honours it is unknown), or an Ex device / flip model (that changes
the game's device creation: not host-side). A VISIBLE run decides whether the ~30 ms is DWM's pacing of an off-screen
window or its normal composition pace (16.7 ms at 60 Hz).

### Load-finished states and the fast-present option (lane 261122h)

**`whenstate <menu|hood|lot> <command>`** (control command; host/control_loadstate.cpp, the decision in
host/shared/loadstate.h) runs `<command>` once the game is in that state and has finished loading it, instead of at a
fixed frame (frame-count marks fire early once frames get faster). `state` logs what is observed now. Each tick while a
watch waits, the host reads (nothing hooked; the same reads in `-Reference` runs):
- the game state id: the cTSGameStateController cached at 0x10cc2a8 (GetCachedSlot23 0x20dde0's cell; ours keeps the
  same cell), field +0x14 (its slot 5, 0x149d00, returns it). 0xcbea28f9 from the constructor (0xc2e7c6) until a
  neighbourhood is entered; 0xabea28c7 neighbourhood; 0x0bea28c2 lot (the ambience primitives "in neighbourhood"
  0x235e2a and "in lot" 0x235df1 compare these). DoMessage (0xc31a9e) sets it through 0x20daf0: the lot id on messages
  0xca62e86 and 0xca62789, the neighbourhood id on 0x4eb8713a (all three registered in the constructor), each when the
  message's slot 14 (+0x38) returns 1. 0 while the cell is empty;
- three chains of visible windows below the game's top window (the root above the focused window, as `wintree`), ids
  from the window tree dumps (docs/ui-testing.md): menu 0xcda360ce > 0xcda360ce (the "Main menu" panel), neighbourhood
  0xc9615a3f > 0x4be6ed7d ("nbh puck"), lot 0x480e8304 > 0xf15c6b85 (the control panel with Live, Buy and Build);
- simulator frames (host/control_simtrace.cpp, the counter `aftersimframes` uses; started by the first `whenstate lot`).

A state is ready when its condition has held for 10 ticks in a row: **menu** the menu chain visible and the game state
the start-up one (or 0); **hood** the neighbourhood state and its chain; **lot** the lot state and its chain, and 10
simulator frames run since then (the lot's simulation is running, so its load is over; without the counter, the state
and chain alone). While a watch waits, the log has `control: state: watching|changed: game state 0x..., menu-ui .
hood-ui . lot-ui . (frame N, sim frame M)` at every change, then `control: state <name> ready at frame N (...)` before
the command runs.

**How each could be wrong** (the first runs check it, with the frameshots the scenario takes at each ready):
- menu: the chooser's panel could be visible a little before it takes clicks (the thumbnail click comes 50 frames later);
- hood: the state id could switch at the start of the neighbourhood's load rather than the end, and the panel could exist
  under the loading screen; then hood-ready comes early. The `changed` lines say when each came; if both come at the start
  of the load, another signal is needed (the transition screen's window, cTSWinProcGameLoad, vtable 0xdd90a8);
- lot: a lot whose simulation doesn't run (paused at load, a modal dialog that pauses it) never becomes ready and the
  scenario's `until:` times out (the Game Tips dialog didn't stop simulator frames in `load-check`);
- all: the window ids are the UI scripts' (the same across runs); our code, once it builds those windows, must keep them. A
  pending watch never fires or fails on its own: the scenario's `until:` steps are the timeouts.

**The fast-present option** (off unless asked): `TS2HOST_PRESENT_EVERY=SPEC` in the environment (read by the host at
start, applied at the first tick where the Direct3D device exists, logged `control: TS2HOST_PRESENT_EVERY=... applied at
frame N`), `-FastPresent SPEC` on game.ps1 or scenario.ps1 (sets it), or the `presentevery SPEC` control command. SPEC
`N`: only every Nth IDirect3DDevice9::Present reaches Direct3D; `Nms`: at most one per N milliseconds; 0 or 1: off. The
others return D3D_OK at once (src/hook/frameshot.cpp: slot 17 of the device's COM vtable points at the frameshot
wrapper; no game function touched). What it does to the pictures: the window shows only the Presents let through (a
tenth of the frames, or a few a second); the game still renders every frame, and a `frameshot` capture's Present always
reaches Direct3D, so captures are unchanged. With `Nms` the waiting is bounded by time (250ms: at most ~30 ms of each
250 ms), whatever the frame rate; with `N` by frames, so fast idle frames still pay a wait every N frames. Frame-count
delays (`afterframes`, `atframe`) get shorter in wall time with either: the scenario's clicks after a ready state are
frame-counted, so a dialog that appears late in wall time could miss its click under the option.

**Measuring real load times** (coordinator; main checkout, Git Bash; one run at a time, each from a fresh user-data
folder):

    powershell -NoProfile -ExecutionPolicy Bypass -File tools/scenario.ps1 @profile-load-states -ResetUserData -Quiet -Reference
    powershell -NoProfile -ExecutionPolicy Bypass -File tools/scenario.ps1 @profile-load-states -ResetUserData -Quiet
    powershell -NoProfile -ExecutionPolicy Bypass -File tools/scenario.ps1 @profile-load-states -ResetUserData -Quiet -Reference -FastPresent 10
    powershell -NoProfile -ExecutionPolicy Bypass -File tools/scenario.ps1 @profile-load-states -ResetUserData -Quiet -FastPresent 10

(`-FastPresent 250ms` for the time-bounded form; `TS2HOST_PROFILE=1` in front for a profile of the same phases). The load
times are the host log's timestamps: start to `control: mark menu-ready`, `hood-load` to `hood-ready`, `lot-load` to
`lot-ready`; the frameshots `menu-ready`, `hood-ready` and `lot-ready` (local/screenshots/) show what the game showed
then. A VISIBLE run (only when the user is away) of the reference with and without the option tells whether
the ~30 ms per Present belongs to the off-screen window (quiet runs pay it, visible ones don't) or to DWM's composition
pace.

**Measured (2026-11-22, quiet, Belladonna Cove, lot 6, fresh user data; seconds, reference / ours):**

| phase | normal | `-FastPresent 10` |
|---|---|---|
| start to `menu-ready` | 15.2 / 16.7 | 14.1-14.5 / 15.8-15.9 |
| `hood-load` (Play clicked) to `hood-view` | 10.1 / 10.5 | 8.3-8.6 / 8.7-8.8 |
| `lot-load` to `lot-ready` | 11.5 / 12.2 | 9.0-9.3 / 9.1-9.2 |
| `lot-ready` to `lot-running` (300 simulator frames) | 10.5 / 10.7 | 2.0-2.1 / 2.3 |

So loading is not frame-bound (the option saves a second or two a phase); the simulation is (about five times faster
with it). The 85 s and 20 s+ figures of earlier notes were the old scenarios' fixed waits, not the game. Corrections the
first runs made: the chooser's game state id is 0xebf16ba7 (`kGameStateChooser`; menu-ready at about frame 240); the
neighbourhood's puck, which `hood` waits for, stays hidden while the start-up notices are up, so the scenario clicks
them away on the `hoodview` state (game state neighbourhood and window 0xc9615a3f visible) and `hood-ready` here is
when the notices are gone, not a load time; pauses between a state and its click are wall-clock (`aftertime <ms>
<command>`), because with the option 200 frames pass in under a second and the Play click then came before the
chooser took the thumbnail's click. `-FastPresent` sets the variable for that start only (it used to stay set in the
calling shell).

### Per phase, ours vs the original (lane 261201c, 2026-12-01)

`tools/scenarios/profile-load-ids.txt` has the marks of profile-load-states with every input a window id or a game
state (no pixel clicks, no fixed frame counts), so it runs unchanged under `-FastPresent`. One quiet run each,
`TS2HOST_PROFILE=1`, fresh user data, Belladonna Cove, lot 6, with a python job running beside them (so the absolute
times are a little longer than the 11-22 table's); profiles local/profile/ts2profile-20261201-042331-41040 (reference)
and -042535-61136 (ours), read with `profile.py --thread main --chain-only --json` and `--collapsed`.

| phase (mark to next mark) | reference s | ours s | main thread waiting, ref / ours |
|---|---|---|---|
| start to `menu-ready` | 19.7 | 22.4 | 64% / 60% |
| `hood-load` to `hood-view` | 7.0 | 7.2 | 38% / 36% |
| `hood-view` to `hood-ready` (the notices' own delay, not a load) | 25.2 | 25.2 | ~80% |
| `lot-load` to `lot-ready` | 14.9 | 12.0 | 55% / 61% |
| `lot-ready` to `lot-running` (300 simulator frames) | 11.3 | 10.7 | ~80% |

**Where the waits are** (share of the phase's main-thread samples, reference / ours; callers named from the folded
stacks, nearest image or host frame):
- **Present** (ZwWaitForSingleObject under d3d9's DWM redirection wait, as above): start 44% / 43%, hood-load 16% / 15%,
  lot-load 40% / 48%, all of the idle phases' waiting.
- **Sleep in cGZCOM::CreateGuid** (ZwDelayExecution; ours through cRZThread::SleepMicroseconds, the reference's
  0x1b9f95, both from FUN_a0b74910): 6% / 7% of lot-load, about 0.9 s. CreateGuid hands out one GUID per local second
  and sleeps in quarter seconds until the clock passes the last one (src/gz/GZCOM.size.cpp), so a lot load that asks
  for several GUIDs waits for the clock. This corrects "the main thread's stacks have no Sleep" above: there is one,
  and it is the game's own.
- **Sleep at start**: cRZStopwatch::MeasureFrequency from cRZStopwatchCalibration's static construction, about 0.3 s
  before the window (53-61% of the first 0.8 s is Sleep).
- **Lock waits** (ZwWaitForAlertByThreadId) in the window phase: cRZCriticalSection::Lock from cTSPersistSystem slot
  34, 9% / 8% (~1.6 s): the main thread waiting for a loader thread that holds the persist system's lock.
- **File I/O**: open, attributes and read together ~9% / ~7% of start, ~10% / ~11% of hood-load, 7% / 2% of lot-load.

**Where the work is** (self time):
- reference: persist-dbpf (package index and record reads) 6% of start, 11% of hood-load, 10% of lot-load (top
  function FUN_a09ab2e0, 3.8% of lot-load; FUN_a09a45c0 2.9% of hood-load); the command parser 7% of hood-load and 3%
  of lot-load (nGZCommandParser::cArguments slot 0, cCreateCommand slot 4); the scene graph 6% of hood-load; the
  graphics driver (nvd3dum: shader and texture work) 6-7%; D3DX texture code under 1%.
- ours: our code is 21% of start, 41% of hood-load, 22% of lot-load. Top functions: cGZPropertySetString::FindKey
  (1-3% in every phase, from InternKey and GetPropertyValue), RefPack::Emit and RefPack::DecodeBody (1.5-1.9%),
  std::sort from a sort in the hood load (3.7% of hood-load), cGZDBPFIndexCompressed::FindEntry (1.5% hood-load, 2.5%
  lot-load), nGZCommandParser::cArguments::Parse (1.4%), the font library's Type1Program::Parse (1.9% of start),
  cTSPersistSystem::SegmentHasGroup (1.9%).

**Verdicts on the suspects:**
- the quiet window's frame pacing (the Present wait): the largest single cost of every load phase, but loads are not
  frame-bound, so `-FastPresent 10` saves about 1-3 s a phase (11-22 table), and the simulation phases about 8 s;
- package indexing and file I/O: second, ~10-20% of each load in both builds; ours is not slower overall (lot-load
  12.0 s against 14.9 s);
- the command parser: a few %, not a cause;
- shader compilation (driver work): ~6%, the same in both;
- texture decode: under 1% in D3DX; RefPack decompression ~2% in ours;
- sleeps: ~0.9 s a lot load (CreateGuid) and ~0.3 s at start (stopwatch calibration), the original's in both.
- ours' 2.7 s more to the menu: host start-up work and the lock waits; the hot spots are FindKey's linear scan and the
  font parser. Worth a structuring look, not a test switch.

**Test-only switches proposed (off by default; none implemented, each needs src/ outside src/hook):**
- a GUID clock that does not wait (`TS2HOST_GUID_NOWAIT`): ~0.9 s a lot load, but GUIDs are saved, so a run with it
  must not be compared with one without in its saved data;
- skipping stopwatch calibration (a fixed frequency from QueryPerformanceFrequency): ~0.3 s a start, also changes
  timing values;
- `-FastPresent 250ms` (exists) for every run whose checks are not pictures: the biggest saving (seconds a phase, ~8 s
  in 300 simulator frames);
- the notices' ~25 s after `hood-view` are the larger part of entering a neighbourhood in a scenario: a scenario that
  needs no notices could dismiss them at once (they come late; whether the delay is frame-paced, and so shorter under `-FastPresent`, is not measured).
