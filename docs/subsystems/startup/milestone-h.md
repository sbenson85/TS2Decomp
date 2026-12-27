# Startup: milestone H, the work packages

Part of the startup notes (`docs/subsystems/startup.md`: what the subsystem is, the list of pages, open questions).
Read when a source comment, status entry or note names a package (P0, H1-H8) or a lane HK-II, or before using
`tools/status.py --reachable-todo`.

## Milestone H: work packages

Planning pass by lane H0 (2026-10-18), on main at 6a6cbba. Milestone H (docs/roadmap.md): the `tools/status.py`
"reachable" line at 100%. **The raw list comes from the tool, the grouping and order live here**:

```
tools/py -I tools/status.py --reachable-todo            # what the line counts as not done, largest first
tools/py -I tools/status.py --reachable-todo --json     # one object per line: callers (done / not done / library), callees
tools/py -I tools/status.py --reachable-todo --live     # only what still runs under our replacements (below)
tools/py -I tools/status.py --rva 0x4f8eb0,0x1b0e2c     # per function: status, group, class, original_calls, line facts
tools/py -I tools/status.py --metrics                   # just the totals and the metric lines, the reachable line last
```

Each row has a `kind` (a first cut: `static-init` for a root, `import-thunk`, `third-party` from db/subsystems.jsonl,
`near-library` for unmatched code linked among library functions, else `game`) and `live`: still reached by direct
calls when our functions are in effect, i.e. the walk follows only the declared `original_calls` out of a function of
ours (with OwnStart=2, OwnStatics=1, the defaults now).

### The numbers (2026-10-18)

The line: 1,440 functions, 165,280 bytes, 56,618 done (34.26%; the roadmap's 33.5% was a few merges earlier). Not
done: **693 functions, 108,662 bytes**, of which only **362 functions, 27,486 bytes are live**. The rest is code the
original's call graph still reaches but nothing runs any more: callees our verified or replaced functions reproduce
themselves or no longer need. Two policy points follow, for the coordinator to settle with the user before lanes
spend time on dead code:

1. **`replaced` and the line.** The roadmap says "verified (or library / `replaced` per its rules)", but the line
   counts only verified and library, and it walks on through a replaced function into callees its contract
   replacement never calls. 36.0 KB of the 108.7 KB is that (P0 below): crashpad under StartCrashReporter 0xc2b206
   (31.6 KB, third-party kind "drop"), the HTTPS client under SendAnalyticsEvent 0xc2df67 (2.1 KB), the handler
   installer 0xcac1f0. Proposal: the line counts `replaced` as done and does not descend from it except through its
   `original_calls`. Without that, H means verifying crashpad, which the third-party policy says to drop.
2. **Dead callees of verified code.** 9.0 KB (H6 and the dead part of H7) is only reached through verified functions that do the
   work themselves (NameValueTable's std::sort under 0xaf6560, small helpers under the framework constructor). The
   line needs them verified anyway. Options: verify them (cheap, they are STL or small), or let the line follow the
   live walk (descend only through `original_calls` of our functions). The live walk is what the standalone build
   needs; the plain walk is stricter (every original on the path has a checked twin).

With both changes the line would be 165,280 bytes minus what nothing runs, and the remaining work the 27.5 KB live
set (H1-H5, the live parts of H7 and H8). The table below covers the full 108.7 KB either way.

**Decided (coordinator, per the roadmap text): policy 1 yes, policy 2 no (the plain walk stays for verified code).
Done in lane HO** (tools/status.py, same tree as the numbers above): the line counts `replaced` as done and descends
from it only through its `original_calls` (also in `--reachable-todo`), and import thunks (`jmp [IAT]`, 6 bytes, found
from the image's import directory: 62 in the image) count as done by rule, reported as their own number:

| | old line | new line |
|---|---|---|
| reachable game functions | 1,440 | 1,185 |
| reachable bytes | 165,280 | 99,596 |
| done bytes | 56,618 (34.26%) | 58,903 (59.14%): verified 56,579, replaced 2,287, import thunks 18 (3), stubs/tiny leaves 19 |
| not done | 693 functions, 108,662 bytes | 436 functions, 40,693 bytes |
| of which live | 362 functions, 27,486 bytes | 362 functions, 27,486 bytes (unchanged: nothing live was dropped) |

The 68.0 KB that left the line is everything only the four replaced functions reached: P0 (crashpad, the HTTPS
client, mini_chromium and its iostreams) and, below it, CRT code nothing else calls: H8a falls from ~10.5 KB to 729
bytes (717 live; the printf/scanf processors were crashpad's), H8b to 5,553 (4,011 live), H8c to 8,781 (5,609 live);
the 6 import thunks in the old list are done or unreached. What remains dead on the line (13.2 KB, policy 2 keeps it):
NameValueTable's STL 4,861 (H7), dead CRT 4,726 (H8), dead game code 2,789 (H6 and others), near-library 791. The
P0 row below is done by this rule; the other rows' byte counts are from before it (their live bytes still hold).

### The packages

Ordered: first what removes original calls from verified code (H1), then what the image still runs at start (the
XC initialisers still the image's, 227 after lane HC, and their callees: H2-H5, which also finishes milestone G), then the dead
remainder and the identification work. Bytes are the functions' sizes; "live" is the part still executed.

| package | functions | bytes (live) | prerequisites | notes |
|---|---|---|---|---|
| H1 registration and TextToNumber | 0x4f8eb0, TextToNumber 0x1b0e2c, the 5 registration statics calling 0x4f8eb0 (slots 317-319, 323, 324) | 389 (389) | - | Removes 10 `original_calls` declarations: TextToNumber from cGZPropertySetSerializerXml (7), 0x4f8eb0 from cTSCASBodyPartSystem, cTSSimDNA, SimCall. Then the five slots join the skip list. |
| H2 ready statics | 139 XC entries whose direct callees are all done: 55 NameValueTable lists (ctor 0xaf6560), 27 by StaticObjectStub 0x57c3c0, 23 containers, 13 atexit-only, cRZDate 2, GeneralAllocator, cRZStopwatch, cRZCallbackThread, cRZStd, CrcTables, 4 registrations, 2 computed, value, other 2, a few class-inline (SimDoNodeActionLog, cGZDefaultAllocator, cCompletionObj, cBranchNodesNoFilter) | 4,457 (4,457) | - | Stage-3 mechanics only (owned initialiser in its slot, difftest per "The skip list"); no new bodies. The 13 atexit-only need their destructors (list under lane HC), which the line doesn't see (atexit pointers aren't calls) but G does. Two lanes if one can't finish (objects; the rest). |
| H3 fast allocators | the 14 cRZFastFixedAllocator2 / cRZFastAllocator constructors (0x160840, 0x1608a0, 0x165870, 0x177350, 0x17acf0, 0x15b7e0, 0x16de90, 0x54e250 (83-85 B each, one template), 0xa368d0, 0xaa4930, 0x20ff00, 0x22ee16, 0xb286b0, 0x14ba20) and their 49 statics | 3,085 (3,085) | - | A class lane: the template in the shape (db/status RZFastFixedAllocators: 8 slots still mapped), the constructors as its members, then the statics own them. Allocator statics before their users (Order constraints). |
| H4 command parser static | slot 773 (0x1409f0): its constructor 0xcac2b0, nGZCommandParser::cBaseParser 0xafd800 (0x1c0 bytes, virtual bases), 0xafdc40, cLogFileCheat registration 0xcaf620, 0x14a800, 0x14a3a0; slot 675 (0x13ff80); cBlockCommand 0x90a915 and slots 507, 508 | 2,825 (2,825) | H7's sort for slot 675 (0xb094b0) | cBaseParser is the one real class body on the start-up path left; the parser's vtables are virtual calls (not in the line) but its constructor is. |
| H5 other statics | the rest of the image-run XC entries and what they call outside the CRT: file-system set-up (InitWideFileFunctions 0x1c0d9b, InitWideDirectoryFunctions 0x1c4830, 0x1c8d8e with cRZStopwatch::ReadTsc 0x1c9244, cRZFileName 0x1c7f30), scenegraph computed slot 193 (0x1395b0 with 0x1a7020), audio slot 769 (0xc94c78, 0xc94db1, 0xc98e00), 0xc696ce / 0xc696d9, slot 765 (0xd8e6d1 with 0xee0d1, 0xee07f, 0xee0a9), 0x945bd6 (5 slots), 0x97df6d, 0x1af60a, 0x1afb32, 0x1ce3f3, 0x2051d0, 0x26bbb0, 0xc0a664, the XI entry 0xd17f1a (0x144845, 0x242e9a) | 3,532 (3,532) | - | Mixed: about 15 small owners. ReadTsc is `reimplemented` (cpuid/rdtsc); it needs a difftest route (intrinsics, a fake TSC) to be verified. Slot 524 (0x13e3a0) calls CRT code (0x83a4d0, in H8b). **Done in lane HQ** (below; 0x2051d0 left to H3). |
| H6 callees of verified code | 24 small functions only verified code calls (0x1416fa family under 0x142c2a, 0x141c65 / 0x141d39 / 0x1c8c84 under 0x141d76, 0x144e3b, 0x15aa90, 0x1adf65 / 0x1adf14 / 0x1aafcb, 0x1af5d6 / 0x1ae3a4, 0x1c01b9 / 0x1c0158 and 0x5cb103 / 0x5cb09f under the framework constructor 0xc2ccdb, 0x1be496, 0x1bdd37, 0x1adba0, 0x1adb28, 0x418be0, 0x1be435, shared_vf_4dc940) | 1,661 (0) | policy 2 | Dead under our code. If the line keeps the plain walk: write and difftest them (most under 150 bytes). shared_vf_4dc940 is 5 bytes and folded: it can't be hooked (CLAUDE.md), so it needs the callers route or a rule. |
| H7 STL instantiations | NameValueTable's vector growth and std::sort (0xaf4fd0-0xaf6800, 9 functions, 5.0 KB, dead), the 27-entry name table of slot 675 with its sort (0xb094b0, 0xb08f50, 0xb09010, 0xb08a30, 0xb08e30, 0xb08930; 2.7 KB, live), game-looking helpers only library code calls (0x141xxx-0x145xxx vector / cRZStringVector internals, 0x152c50, 0x1ac5ec, 0x1af86f, 0x1b6dee, 0x1bdc30, 0xc25b3b, ...), std::string ctor 0x173790 | 10,131 (2,760) | - | Library matching (tools/libmatch.py, tools/stlprobe): compile the instantiation with the element type at /O1 and record it in db/library-matches.jsonl; reimplement only what doesn't match. |
| H8a CRT: start-up and stdio | 0x821000-0x830000 plus the CRT's own static initialisers (the 7 `crt` kind XC entries, slot 1 0x824715 among them, and the XI entries in the CRT range, 0x824662 the largest): printf / scanf processors (0x82b560-0x82f58a) | 10,640 (885) | - | EA's CRT version differs from MSVC 14.40, so these don't byte-match: identify each by structure and record it in db/crt-equivalents.jsonl (no code; counts as library). Or find the exact UCRT version and match. |
| H8b CRT | 0x830000-0x845000: strftime-like 0x8416fe (2.5 KB), locale (0x835c0c, 0x836521), 0x830006, fp conversion | 13,469 (3,972) | - | As H8a. |
| H8c CRT | 0x845000-0x85a000: fp conversion and math (0x846401..., 0x8540ac 5.6 KB), locale names, stdio streams, the VERSION.DLL import thunks | 22,498 (4,794) | - | As H8a; split at 0x84e000 if one lane can't finish. Import thunks (`jmp [IAT]`, 6 bytes) should count as done by rule (our exe imports the same DLLs): a status.py change. **Done in lane HO** (the VERSION.DLL thunks are done; the bytes above are from before policy 1, under which H8c is 8,781 bytes, 5,609 live). |
| P0 replaced subtrees | StartCrashReporter 0xc2b206 (crashpad 0xc4d400-0xc5a000, mini_chromium, its iostream instantiations 0x1b4xxx-0x1b8xxx), SendAnalyticsEvent 0xc2df67 with 0xc2de96 / 0xc2e1c8 ..., handlers 0xcac1f0 | 35,975 (787) | policy 1 | No lane: a rule change. The 787 live bytes (0x852b10 in the CRT range, filed third-party, and a few shared helpers) are also reached from live code and move to H8 / H7 once the rule applies. **Done in lane HO**: the rule is in tools/status.py; of P0 only the live part is still on the line (0x852b10, 645 bytes, now counted under H8c, and the shared helpers). |

Bytes add up to the line's 108,662. Each package's statics also need what Stage 3 says for owning them (slot check,
destructor in the same slot), and its run is part of the next G/H smoke batch.

### Done in lane HK: H1 and H6 (all but three)

- **H1**: the two bodies are lane HF's (hexparse::ParseHex32 0x1b0e2c, hexparse::ParseGuidText 0x4f8eb0, src/misc/HexParse).
  Lane HK switched every verified caller to them and dropped the 10 `original_calls` entries (cGZPropertySetSerializerXml
  x4 entries, cTSCASBodyPartSystem 0xcf5ca0, cTSSimDNA 0x4fc8a0, SimCall 0x58bc50, PrimT24 0x5879a0, cTSFamily 0x49c1a0,
  cTSPersistSystem 0x1e7230). Note: the original 0x4f8eb0 stores words without a bound, so a text of more than 32
  significant characters writes over its own return address.
- **H6**: 21 of the 24 are verified in group StdGameTypes (src/std/StdGameTypes*.cpp, tests/std_game_types.cpp): they are
  all standard-library members instantiated with game element types (list<FwRef> emplace and its guard, the framework's
  and cGZCOM's container constructors, set<uint32_t>::_Emplace in both copies with their temp nodes, the COM director's
  class-map insert, the block pools' region-map erase and process-heap deallocate, string +char / find / find_last_of,
  allocator<cRZString>::deallocate). Each replacement is that member of our STL through a thin accessor; four byte-match
  (0x141d39, 0x144e3b, 0x1aafcb, 0x1adb28), the rest are difftested (18 mutants).
- **Left in H6**:
  - 0x1c8c84, cRZExceptionNotification's constructor (13 B), stores the class's vtable: it needs the class in the shape (5
    slots: QI 0x1c8d3f, Release 0x1c8d77, Notify 0x1c8cb7 with _snprintf, MessageBoxA and a catch(...), deleting destructor
    0x1c8c98 / 0x1c8c91), and then the Framework group's constructor (src/gz/GZFramework.size.cpp) should create it
    instead of writing the game's vtable by hand. A class lane's job.
  - shared_vf_418be0 (7 B, `lea eax, [ecx+0x98]`, called by RunApp 0xc2d23b) and shared_vf_4dc940 (5 B, `mov byte [ecx+0x10],
    0`, called by WinMain 0xc2b87c) are folded with unrelated classes' slots (nTSUI::cAlbumEntry, cRZMemoryReport, ...), so
    they can't be hooked, and the callers route fails while those vtables are live. They need a rule: e.g. a folded
    trivial function counts as done when every direct call to it is from verified code that does the same thing inline
    (our RunApp / WinMain do), checked by status.py. Coordinator's call.

**H8c: done in lane HN** (2026-10-18). All 104 non-thunk functions of 0x845000-0x85a000 (23,759 bytes, 45 live /
5,609 B) are in db/crt-equivalents.jsonl (rows 0x8451c9..0x859ac3); `--reachable-todo` lists only the three VERSION.DLL
import thunks there (left for the import-thunk rule). Nothing in the range is EA code: 0x852b10 (filed third-party)
is UCRT `expand_argument_wildcards<char>`, and the other third-party filings (0x849a5d, 0x84d628, 0x852640/0x8527e8,
0x855cf1) are wcscat_s, the x87 log10 body, signal and _87except; db/subsystems.jsonl could drop them. 32 rows are
`"evidence": "bytes"`: a whole 10.0.26100 libucrt body matches at the address but Ghidra sized the function
differently (cut before a `__finally` funclet or tail, stack-argument libm entries inside `_CIxxx_default`, XI
initialisers missing from db/functions.jsonl), so libmatch's exact-size rule missed them. The other 72 are
identified by structure (source file, callees, callers, size within a few percent of 26100's). No exact CRT found:
only MSVC 14.40 and 14.44 are installed (14.44 adds no match of 16+ bytes anywhere in 0x821000-0x85a000) and the UCRT
is the Windows SDK's (only 10.0.26100 here). EA's UCRT is older than 26100 (getptd without the slow-path split,
try_get_function in one piece, different winapi thunk ids) but has `__crt_cached_ptd_host`, so roughly
10.0.19041-10.0.22621; an older SDK's libucrt.lib (e.g. the Microsoft.Windows.SDK.CPP.x86 NuGet packages) is the
thing to try for exact matches. Pitfalls found on the way: libmatch names in winapi_thunks.obj (0x847c83-0x8484a8)
can be off by thunk id (0x847c9d `try_get_FlsFree` is EA's id 1, CompareStringEx; 0x84835b `__acrt_CompareStringEx`
is used as LCMapStringEx), the `acos` names on 0xc4afa0/0xc4b090/0xc4b0e0/0xc4b130 are the identical 67-byte
`_cos`/`_log`/`_sin`/`_tan` stubs, and 0x840d37 (`__acrt_lock` in tool output) is `__acrt_unlock` (both names are in its
library-matches row).

**H8a / H8b: done in lane HM** (2026-10-18). All 93 functions `--reachable-todo` listed in 0x821000-0x845000
(24,087 bytes, 34 of them live) are rows in db/crt-equivalents.jsonl (`"lane": "HM"`, contiguous), so the range is
off the list; no code. All are CRT (libucrt, libcmt start-up, libcpmt); none is EA code (0x836096, filed
third-party, is `_wsetlocale_get_all`). Evidence per row: `bytes` (27 rows: the image equals the 10.0.26100 /
14.40 library body with relocations masked, but libmatch missed it because Ghidra's size differs from the body's,
the function is under 16 bytes and ambiguous, or it is a `__finally` funclet Ghidra split off), `relocation` (28: the
callee's symbol named by the relocation inside a byte-matched library caller, e.g. `_wcsnlen` from
`__acrt_LCMapStringW`), `structure` (38: side-by-side with the 10.0.26100 body plus callers/callees). Why the rest don't
byte-match: EA's UCRT is a different SDK build compiled by a different compiler (same source, different register
allocation, cmov vs branches; a few older shapes: `_handle_exc` calls `_set_statfp` per flag,
`exit_or_terminate_process` checks `should_call_terminate_process` itself, `_wcsdup` without the 0x55 cap). Only
MSVC 14.40 / 14.44 and SDK 10.0.26100 are installed; the UCRT comes from the SDK, not the toolset, so an exact match
needs the matching older SDK's `libucrt.lib` (not installed; the SDK or the `Microsoft.Windows.SDK.CPP.x86` NuGet
package would have it). Scripts used (scratch, not committed): prefix/containment search of library bodies at each
RVA, relocation-name lookup in byte-matched callers, difflib similarity ranking.

### Done in lane HL: H7 (STL instantiations)

* **Library matches (probe widened, db not regenerated on the branch).** `tools/stlprobe/probe.cpp` now also
  instantiates member templates through small user functions (vector::resize for trivial element sizes,
  string::append(n, ch), map operator[], unordered multi containers) and two of the game's own sorts:
  NameValueTable's (pair<string, uint32_t>, out-of-line comparator) and the expression evaluator's (pair<const
  char*, T*>, inlined strcmp; `#pragma intrinsic(strcmp)` stands in for the game's /Oi). A scratch build at /O1,
  /O2, /O2 /Ob1 matched 80 functions not yet in db/library-matches.jsonl: in H7 0x152c50 (vector<uint8_t> resize),
  0xaf4fd0 / 0xaf6280 (NameValueTable's push_back growth), 0xb08930 / 0xb08e30 (the evaluator sort's _Med3 and
  _Pop_heap_hole_by_index); in H4 0x14a3a0 (_Allocate_at_least_helper). Three of the 80 are `verified` entries now
  (0x141c15 StdInstances, 0x5757a0 SimAnticsTreeSim, 0x9b3eb0 cGZPersistResourceManager): as in 2887911, their
  hooks and status lines go when the db is regenerated. **Coordinator:** run `tools/stlprobe/stlprobe.ps1` and
  `tools/libmatch.py` from the main checkout after merging (the lane could not compile the probe).
* **Reimplemented, hooked, difftested** (the rest of the speed-profile instantiations differ from the probe only in
  registers and inlining: whole-program optimisation; each forwards to the same MSVC 14.40 template):
  * `src/gz/EvalFunctionTable.{h,cpp}`: the evaluator's built-in name table (27 names: "true"/"on", "false"/"off",
    "pi", the math functions, "strcmp", "strstr", angle conversions; each with its cEval* object), constructor
    0xb094b0 (what lane H4's cBaseParser and slot 675 construct; callable as `nGZCommandParser::EvalFunctionTable`),
    and 0xb09010 / 0xb08a30 / 0xb08f50. No original calls left.
  * `src/std/NameValueTableSort.{h,cpp}`: 0xaf5fe0, 0xaf51e0, 0xaf55c0, 0xaf54f0, 0xaf5ce0, 0xaf5e80, and the
    comparator 0xaf6800 hooked to lane GK's `ByLengthThenReverseText::operator()`.
  * `src/std/StdStringHelpers.{h,cpp}` (removed by lane WM, library matches): string copy constructor 0x173790, compare 0x145d1f, pair<const string,
    string> deleting destructor 0x1cbf38.
* **Left** (all dead: only library code calls them): 0x14155c (vector<cRZString> _Assign_counted_range), 0x1419c3 /
  0x1419de / 0x1419f9 (list-node frees calling element destructors 0x1421bb, 0x142196, 0x1421e1), 0x143dc2 /
  0x14424b (unordered multi-container rehash / range erase with a uint32 key; not matched by the probe's
  multimap<uint32_t, uint32_t>), 0x1440b8 (_Min_load_factor_buckets, x87 code), 0x1443bb (string _Xran, 10 bytes:
  libmatch drops it as not unique), 0x1bdc30 (map insert), 0x1ac5ec (string append(n, ch) growth), 0x1af86f /
  0x1b6dee / 0xc25b3b (`_EH_prolog` functions: db/functions.jsonl sizes them 10 bytes, so libmatch can't see them),
  and the iostream pieces 0x1b4xxx (P0, crashpad's).

### Done in lane HP: H4 (the command parser statics)

* **Slots 675 and 773 owned** (`src/app/StaticInitParser.{h,cpp}`, merged into `OwnedInitialisers` as `OwnedParsers`;
  StaticInit_OwnedList now counts 708). 675 builds the evaluator's name table at 0x10fb30c with lane HL's
  EvalFunctionTable and registers our vector destructor (the image's 0xd97450); 773 builds cGZLogParser at 0x1107510
  with our constructor and registers our destructor (the image's 0xd98bc0 -> 0xcac4c0). Difftests
  StaticInitParser_EvalTable / _LogParser run each against the image's entry in its slot from junk (registration,
  object, thunk, frees). In effect through callers, behind `Startup.OwnStart=1,2&Startup.OwnStatics=1` as the other
  lanes' rows.
* **cBaseParser** (`src/gz/cBaseParser.{h,cpp}`, hook-shaped): the 0x1c0-byte layout (field names where other verified
  code uses them: +0x30 commands, +0x104 open blocks, +0x110 condition stack, +0xec trace, +0xf0 version, +0x5c..+0x64
  version range), the constructor 0xafd800 for the whole object and as the base of a derived parser (the derived
  vbtable at +8 decides where the virtual bases and vtordisps go), ParserNamespace::Construct 0xafdc40 (two hash
  tables, nodes 0x28 and 0x14, a NamePool), and the 8-byte element `vector::_Emplace_reallocate` 0x14a800 (8 callers;
  ours is our STL's emplace under the callers' "vector full" precondition). The constructor still installs the game's
  vtables: the class's 59 virtual functions (51 on the cIBaseParser face) are the game's. That, not the constructor,
  is what the standalone build needs next for this class.
* **cGZLogParser** (`src/gz/cGZLogParser.{h,cpp}`): constructor 0xcac2b0, destructor 0xcac4c0, RegisterCommands
  0xcaf620 (the 11 log cheat commands: `src/gz/LogCheats.{h,cpp}`, real classes since lane 261224g).
* **0x90a915** (StaticFlag::Construct, the flag byte of slots 507 / 508): hooked, difftest StaticInitParser_FlagConstruct.
* **Left:** 0x14a3a0 (_Allocate_at_least_helper) is library code (lane HL's probe); it goes when the coordinator reruns
  stlprobe / libmatch. 0x14a800 might match too once the probe instantiates `vector<8-byte POD>::_Emplace_reallocate`
  (its private member: the probe would need an emplace-into-full-vector wrapper); until then it is ours, difftested.

### Done in lane HU: cBaseParser's virtual functions (most of them)

* **Verified** (`db/status/cBaseParser.jsonl`, 62 entries of lane HU, 11,128 bytes; with HP's three the group has 65,
  12,727 bytes): the cIGZUnknown face (3), the primary vtable's slot 0 (the deleting destructor 0xaff070) and slot 4,
  44 of the cIBaseParser face's 51 slots (1-10, 16-44, 46-50; slot 33 shares EvalInt's body), the destructor 0xafe1b0
  (for whole objects and as the base of a derived parser: the vtordisps come from the vbtable), and the helpers they
  reach: the namespace tree (ParserNamespace Clear / Destruct / FindPath, the child table's insert, rehash and erase,
  the variable table, the name pool reset), the pending calls (0xafc470, 0xafe000), MoveCountedPointers 0xafcc10 and
  the evaluator table's sorted insert 0xb09550. Code: `src/gz/cParserSlots.cpp`, `cParserNamespaces.cpp`,
  `cParserVariables.cpp`; adapters in `cBaseParserAdapters` turn the face in ecx into the object. Difftests:
  `tests/gz_base_parser_face.cpp`, `_eval.cpp`, `_namespaces.cpp` (fixture `gz_base_parser_slots.h`: the whole parser
  dumped as text, child namespaces recursive, fakes logging every call). 123 mutants, all killed but one equivalent
  (in the status notes).
* **Original bugs kept** (`// ORIGINAL-BUG:`): Clear(false) keeps an open child but resets the pool its key lives in
  (a use after free; the tests avoid it); destroying a parser with namespaces still open leaks them; UnregisterCommand
  folds into a 128-byte buffer; ResetBlocks with no namespace open runs below the vector; the pool reset frees with
  size 1.
* **Original calls left**: 0xb0a870 (the evaluator, from the Eval slots) and 0xb0bf40 (cArguments' destructor, from
  the pending calls). `src/gz/CommandParser.cpp:1367` can switch to our MoveCountedPointers (status.py says so).
* **Left for the class** (7,670 bytes): cIBaseParser slot 0 0xb02880 (the run loop, 3,347), 12 0xb04490 (464),
  13 0xb04940 (1,604), 14 0xb046b0 (497), 15 0xb03fa0 (993), and primary slot 1 0xb06450 (765). Primary slots 2 / 3
  (0x960960), face slots 11 (0x140fe0) and 45 (0x9d6630) are bodies folded with other classes (not hookable; the
  standalone vtable needs our own trivial bodies there). The vtordisp thunks of derived parsers are not done.
* **Standalone shape: not reached.** The constructor still installs the game's vtables (all slots must be ours
  first), and the class reads the game's character class table (0xe7d528) and some strings from the image.

### Done in lane IH: the run path (cBaseParser's last six slots) and cArguments

* **Verified**:
  * `db/status/cParserRun.jsonl`: slots 0 (Initialise), 12 (RunFile), 13 (RunFiles, the wildcard include), 14
    (RunText), 15 (RunLine) and primary slot 1 (SetVariable), with AppendUncommented 0xb02450,
    VariableTable::Insert 0xafd050 and cExpressionFunction::Construct 0xaf7840.
  * `db/status/cArguments.jsonl`: cArguments, 20 functions, in the standalone shape.
  * ThrowIfNull 0xafc340.
  * Code is in `src/gz/cParserRun.cpp` and `src/gz/cArguments.cpp`. Tests are in `tests/gz_parser_run.cpp`,
    `tests/gz_parser_run_text.cpp` and `tests/gz_arguments.cpp`.
* **Every cBaseParser slot is now ours** except the three folded bodies (primary 2 / 3 0x960960, face 11 0x140fe0 and
  45 0x9d6630).
* **Standalone shape: still not reached.** 10 of the constructor's 11 callers are game-owned derived parsers, whose
  vtables reach the base bodies through vtordisp thunks at the base RVAs.
* **Original calls left**:
  * RunFiles calls the directory scan (0x1c48da, 0x1c63d4, 0x1c5bbd, 0x1c5bcb, 0x1c49eb).
  * CommandParser 0xaffe10 calls 0xafd520 and 0xb06920.

### Done in lane IM: cFileSource, cFileParser, cBaseParser's vtordisp thunks

* **cFileSource** (`src/gz/cFileSource.*`, `db/status/cFileSource.jsonl`, 10 verified): standalone shape on the new real
  base `rz::cRZRefCount` (`src/rz/RZRefCountBase.*`); cBaseParser's NewFileSource is `new cFileSource`, so every source
  carries our vtables. Tests `tests/gz_file_source.cpp`; the parser suite compares the source's words as codes
  (`tests/gz_file_source.h`).
* **cFileParser** (`src/gz/cFileParser.*`, `db/status/cFileParser.jsonl`, 17 verified): standalone shape. The factory
  0xb0dc30 (registered for class 0x5cf9459a in the COM director data) is its only creation path and is hooked to
  `cFileParser::Create`. It runs a list of command files through a parser and watches their directories with
  cGZPersistDirectoryWatcher (class 0xe953da68); a watcher's 0x6ae76406 message marks the list dirty, and RunFiles
  posts 0x4b3bc675. The catch in RunFiles is `catch (const cIGZExceptionBase &)` (FuncInfo 0xfcae88). Original call
  left: 0x9c5a89 (the message server). Also cRZFileName's lazy SplitDirectory 0x1c8554 / SplitDrive 0x1c85c2 and
  cRZStopwatch::Reset 0x1c95dd. Tests `tests/gz_file_parser.cpp`.
* **cBaseParser's vtordisp thunks** (`src/gz/cParserThunks.h`, `db/status/cBaseParserThunks.jsonl`, 51 verified): the
  8-byte `sub ecx, [ecx-4]; jmp body` thunks of the +0x1b0 and +0x1b8 faces, each hooked to `VtordispThunk<adapter>`.
  Slots 11 and 45 hold thunks folded with other classes; they are not hooked. Test `tests/gz_parser_thunks.cpp`.

### Done in lane HQ: H5 (the other image-run statics and their callees)

* **Classes** (each constructor a member of its class, hooked, difftested against the image's, mutants in the status
  notes; size or speed file by `tools/archive/flagprofile.py`):
  * `src/rz/WinApiTables`: `rz::WideFileFunctions` (InitWideFileFunctions 0x1c0d9b), `rz::WideDirectoryFunctions`
    (InitWideDirectoryFunctions 0x1c4830), `rz::TryEnterCriticalSectionLoader` (0x1af60a, the Windows 95 test) and
    `rz::ShellExecuteLoader` (0x1afb32), with `Unload` for their exit thunks. They call Windows through the image's
    import entries (`*GameAddress<Fn>(iat)`), so the tests bind those entries to logging fakes for both sides.
  * `src/rz/cRZStopwatchCalibration`: the timebases 0x1c8d8e (frequencies at realtime priority, five unit scales and
    their inverses, the least of 8 read gaps per counter). **cRZStopwatch::ReadTsc 0x1c9244 is `verified`**: a
    single-step seam (`tests/cpu_trace.h`: trap flag and a vectored handler; each cpuid / rdtsc the code executes is
    answered from a script, emms recorded) runs the original and ours on the same scripted TSC, exact; the same seam
    verifies DetectMmx.
  * `src/rz/cRZMemoryReport`: `cRZMemoryHook` (0xc696ce, destructor 0xc69881 as `Destruct`), `cRZMemoryReport`
    (0xc696d9), `CountFromOne` (0x1baa70), `LoadGlobalDbgHelp` (0x1bcc62).
  * `src/audio/MmxResampleTables` (slot 769): Construct 0xc94c78, DetectMmx 0xc94db1, BuildTables 0xc98e00.
  * `src/misc/StartupObjects` (`startupobj::`): ZeroedVector20 0xc0a664, FixedPool 0x945bd6 (the pool-size
    constructor lane HD had inlined: hooked now, HD's entries call it), ListAndLock 0x1ce3f3, NamedWordHashSet 0x97df6d,
    RecordPoolReset 0x26bbb0. HD's `StaticInitConstructed.cpp` now uses these types and `cRZFileName::ConstructEmpty`
    (0x1c7f30, hooked) instead of its local copies.
  * `src/misc/Quaternion`: `math::Quaternion::PreMultiplyNormalised` 0x1a7020 (the original's operation order; NaN
    inputs excluded from the test: payload order of commutative SSE ops, as in tests/simantics_geometry.cpp).
* **Owned XC entries** (`src/app/StaticInitH5.{h,cpp}`, `staticinit::InitH5`, 10 rows): slots 93, 94, 102, 103, 105,
  134, 193 (the rotation: two axis / half-angle quaternions multiplied and normalised, computed for real), 754, 755,
  769; thunks by table index through `BoundAtExit()`. Slot 754's thunk calls the image's ~cRZMemoryReport 0xc69888
  through `OriginalFunction` (its `original_calls`). Tests: `tests/static_init_h5.cpp` (Entries: constructors stood in
  and logged on both sides, registrations, each side's thunk with FreeLibrary and 0xc69888 logged; slot 193 bit for
  bit from the file's inputs and 399 random ones; OnImageTable: the runner, 10 ours, LIFO exit).
  `StaticInit_OwnedList`: 716 on this branch (HQ adds 10).
* **XI entry 0xd17f1a** and its callees 0x144845 / 0x242e9a: library code, byte-identical (relocations masked) to
  `initialize_legacy_wide_specifiers`, `__local_stdio_printf_options` and `__local_stdio_scanf_options` of MSVC 14.40's
  `legacy_stdio_wide_specifiers.lib`; recorded in `db/crt-equivalents.jsonl`. The standalone exe must link that lib
  (not on our link line yet), or `%s` in the wide printf / scanf functions changes meaning.
* **For the coordinator**: a mode-1/2 run should log 10 more owned initialisers than before this merge (716 on this
  branch's base: `800 XC initialisers (716 owned by us)`, `done (84 image, 716 ours, 0 mismatched, 0 unused)` if no
  other lane's entries land first); mode 0 gains 19 hooks (WinApiTables 4, cRZStopwatchCalibration 1, cRZMemoryReport
  4, MmxResampleTables 3, StartupObjects 5, Quaternion 1, cRZFileName 1; ReadTsc was hooked already).
* **Left**: 0x2051d0 (`cRZFastFixedAllocator2<0x74>`'s constructor, slot 112's entry 0x1384e0): one of the
  cRZFastFixedAllocator2 family (0xa368d0, 0xaa4930, ... the same 39 bytes) that lane HE's H3 owns; 0xc69888
  (~cRZMemoryReport: calls 0xc6981b and tidies the lock; reached only from slot 754's thunk).

### Done in lane HT: the last image-run XC entries (milestone G's remainder)

After lanes HC-HF, HP and HQ the image still ran 34 XC slots: the 7 `crt` ones (1, 5, 6, 7, 10, 13, 98) and 27 others.
Lane HT owns 25 of them (`src/app/StaticInitHT.{h,cpp}`, `staticinit::InitHT`, the table `kHT`); slots 675 and 773 were
lane HP's already (a regex over `src/app/StaticInit*.cpp` that misses `Fixed<..>(slot, ...)` rows counts them wrongly).
The "21 pooled containers lane HD left" of the brief were lane HE's allocators (done); the 18 unassigned leftovers were
taken instead. With this lane every XC slot but the `crt` ones is ours: `StaticInit_OwnedList` 793 (768 + 25).

* **Entries** (slot: what the image's entry does; ours does the same on the image's storage and registers one thunk of
  its own per row through `BoundAtExit()`, as the other lanes):
  * built objects: 3 `GeneralAllocator::Construct(no core, 0, can free)` (thunk: `Shutdown`); 8 `cRZStd::Construct(7,
    0, 0)` (no thunk); 135 401 two-string records at 0x10cca58 (`Record7c`: 0x26bc20 / 0x257860, destroyed last
    first); 218 14 `cTSMotiveCurveArray<16>` at 0x10da808 (`MotiveCurveSet`: a vector of 16 `MotiveCurve` built by
    resize; the curves destroyed through their own slot 14); 223 an `unordered_map<uint32_t, MapRecord>` (0x7c-byte
    values: two cRZStrings, a vector of 20-byte rows, an object with a byte vector; teardown order from 0x4ad0f0);
    233 SimDoNodeActionLog's hash, string vector and name (thunk: its destructor, with `ActionLog::Flush`); 527 a
    `std::list<ListRecord>` (0x38-byte elements, a cRZString at +8); 536 `cRZCallbackThread::Construct` (thunk:
    `Destruct`); 766 `comdir::InitMadCow` with `gRegisterExitHandler` bound to `BoundAtExit()` for the call.
  * atexit-only (the entry writes nothing): 11 the STL's classic `std::locale` (0x10df6cc; our STL's `~locale`, both
    calls virtual); 12 a `vector<void *, ProcessHeapAllocator>`; 99 `DbgHelpTable::Unload`; 100, 502, 525 a cached
    module freed (FreeLibrary through the image's import entry) and zeroed; 101, 564, 640 a base vtable stored (an
    inlined destructor); 136, 137 `cRZStringVector::Tidy`; 166 a vector of vectors of 8-byte elements; 220, 224 vectors
    of 40- and 0x828-byte rows with a cRZString at +0; 523 each 16-byte entry's reference (+0xc) released and cleared,
    the span emptied (nothing freed); 529 the shutdown flag set and `WorkerThreads::Shutdown(-1)`.
  * A container the image's entry builds keeps the file's size word (it writes the rest): `BuildWords` builds ours in a
    local and copies only the words the image's entry writes.
* **Members** (hooked, `db/status/StaticInitHT.jsonl`): `cRZCallbackThread::Destruct` 0x9cfac2 and `DeletingDestruct`
  0x9cfb3e (slot 8), `appbase::DbgHelpTable::Unload` 0x1bd611, `staticinit::ActionLog::Flush` 0x526c30,
  `staticinit::WorkerThreads::Shutdown` 0x99936e (calls 0x1b9f95, the quarter-second sleep, through `OriginalFunction`;
  the clock is `nGZLog::Time64`). Windows calls go through the image's import entries, so the tests bind them to fakes.
* **Tests** `tests/static_init_ht.cpp`: `StaticInitHT_Entries` (each entry against the image's from junk, six rounds of
  live objects: windows with heap blocks described, registrations, frees in order, calls into fakes; the verified
  constructors stood in), `StaticInitHT_MadCow`, `StaticInitHT_OnImageTable` (the runner over the 25 slots, LIFO exit),
  and one per member. Slot 766's entry is 0x1408d0 itself, already `verified` and hooked in
  db/status/COMDirectors.jsonl: it has no second row in StaticInit.jsonl (24 rows there).
* **For the coordinator**: a mode-1/2 run should log `800 XC initialisers (793 owned by us)` and `done (7 image, 793
  ours, 0 mismatched, 0 unused)`, which is milestone G's acceptance line (with the trap batch and own-start-menu exit 0).
  Mode 0 gains 5 hooks (the members above). Slot 112's entry (0x1384e0, constructor 0x2051d0) was already lane HE's.

### Done in lane II: the last 25 reachable functions (milestone H's remainder)

`status.py --reachable-todo` listed 25 functions (2,137 bytes). What each turned out to be:

* **Library code libmatch missed** (rows in `db/crt-equivalents.jsonl`, lane II): `std::_String_val::_Xran` 0x1443bb
  (bytes: libcpmt's 10-byte body, dropped by libmatch's uniqueness rule, 41 identical bodies); the CRT's own XC entries
  slot 7 (0x13e074, `init_atexit`, iosptrs.obj) and slot 10 (0x13e052, `_Fac_tidy_reg`, locale0.obj) with their
  `??__F` thunks 0xd950ae / 0xd9509a (relocation); ATL's `_AtlBaseModule` slot 13 (0x140f1b) with its thunk 0xd99774
  and `ATL::_AtlInitializeCriticalSectionEx` 0xc603a0 (structure: atlmfc is not installed). Two STL instantiations
  that match only in a small translation unit: `vector<char>::_Resize_reallocate<_Value_init_tag>` 0x152c50 (`/O2`)
  and `_Hash::_Min_load_factor_buckets` for 4-byte keys 0x1440b8 (`/O1 /Oi`): `tools/stlprobe/probe_tu.cpp`, built by
  `stlprobe.ps1` (`$TuFlagSets` adds `/O1 /Oi`); `db/library-matches.jsonl` regenerated with them: 6 rows added
  (these two and four `unordered_map<int, int8_t>::clear` copies), 3 family labels resolved, no row removed.
* **Slot 98** 0x138306 (`jmp _tzset`, in cRZDate's translation unit, so game code although its kind is `crt`):
  `H5Kind::TimeZone` in `src/app/StaticInitH5.cpp` calls our CRT's `_tzset()`, which our cRZTime reads. The image's
  CRT sets its own state lazily (`__tzset` in `_localtime64_s` / `_mktime64`), and every image-code read of its
  `_timezone` (0x267ee0, 0x3a6bf0, 0x9914ee, 0xcd2190) comes after one of those calls. With it the owned list is 794;
  a mode-1/2 run should log `done (6 image, 794 ours, 0 mismatched, 0 unused)`.
* **The CPU feature detection** slot 765's entry calls (hooked, `src/app/StaticInitCpu.size.cpp`,
  `db/status/StaticInitCpu.jsonl`):
  `staticinit::DetectCpuFeatures` 0xee0d1, `CpuidAvailable` 0xee07f, `CpuidQuery` 0xee0a9.
* **Game code in StdGameTypes** (hooked): RZRegionMap's insert 0x1bdc30 (not `_Mutex_count_pair`: a coincidence of a
  35-byte forwarder), its temporary node 0x1bdbc9, `ProcessHeapAllocate` 0x1be421; cGZFramework's
  `unordered_map<uint32_t, FwRef>` `_Forced_rehash` 0x143dc2 and range erase 0x14424b (one instruction scheduled
  differently from every 14.40 build tried), the node frees 0x1419c3 / 0x1419de / 0x1419f9 and the element deleting
  destructors 0x1421bb / 0x1421e1; `vector<char>::_Resize_reallocate` 0x1af86f (an older EH-framed copy).
* **cRZStringVector** (hooked): `CopyN` 0x141633, `UninitializedCopyN` 0x141a91, `AssignCounted` 0x14155c.

### Keeping this current

Rerun `--reachable-todo` (and `--live`) after merges; a package is done when none of its RVAs is listed. New RVAs
appear when Ghidra or tools/missedfuncs.py adds functions or call edges; give them a package here. The grouping was
made with scratch scripts over the `--json` output (static-init roots by `db/initializers.jsonl` kind, subtrees
claimed in table order, the CRT by address); `kind` in the tool is the reproducible first cut of it.
