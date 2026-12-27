# Verification: what counts

Canonical reference for status levels, required evidence, and how replacements take effect. Reasons and dated history
live in `notes/decisions.md` and `docs/archive/proposals/byte-match-verification.md`.

Status entries live in `db/status/<group>.jsonl` (one line per function, validated by `tools/status.py --check`).
Lane work counts only after the coordinator merges it and validates it in game (`docs/orchestrator.md`).

**`verified` vs. `finished`:** `verified` is a per-function behavioural bar (difftest). A class,
subsystem, or campaign is **finished** only when it also meets the readability and standalone-ready bar
(`docs/lane/write.md`): named interfaces, typed members, no avoidable raw slot calls, offset writes, hook-shaped
stragglers, or runtime `GameAddress`/`GameText` reads (`tools/shape.py`, `tools/imagefree.py`).

## Status rule table

"Smoke" = coordinator in-game validation passes with the replacement in effect. "Mutants" = mutation check below.

| Case | Status | Required evidence | How it is in effect |
|---|---|---|---|
| Named, typed, understood | `mapped` | RTTI, strings, references, community facts | not ours |
| Ours, not yet isolable (rendering, UI, harness import trap) | `reimplemented` | hand-written C++ in `src/`; smoke | hook at RVA (or callers) |
| Ours, difftested | `verified` | difftest comparing results and side effects, naming every verified RVA; coverage + mutants; smoke | hook (or callers) |
| Standalone-shape slot functions | as above (`verified` / `reimplemented`) | difftest builds our side with our constructor and calls every slot through our vtable; adapters test with trap vtables (`docs/standalone-shape.md`) | our vtable on every live object + adapter hook (or dropped below) |
| Slot adapters nothing references (only the game's unused vtable) | unchanged, `"in_effect": "callers"` | `tools/callers.py --vtable-only` marks droppable; member test calls through our vtable and names the RVA (not for byte-match or `keep` lines) | adapter/hook removed; original trapped under `"trap": "Hooks.A=1&..."` (`docs/standalone-shape/dropping-adapters.md`) |
| Routines absorbed into our template/code, reached only via a declared read-only data table whose readers are all replaced | `reimplemented`, `"in_effect": "callers"`, `"absorbed_by"` | each reader in `absorbed_by` is `verified` by the entry's `test` exercising the behaviour; `callers.py` sees only table slots of those readers | trapped under the readers' cut; counted in subsystem done figures, never `verified` |
| Unreachable in our build | separate `recorded dead` column (not `verified`) | nominated by `tools/liveleft.py` `DEAD`; proved by `tools/callers.py`: at least one visible reference, every reference cut by hooks that are `verified`/`replaced`/`trace-verified`, no unreferenced body and no data, EH or unknown-code reference anywhere in the proof; written by the tool with its trap expression, never by hand; rechecked per merge, and a row whose proof fails or whose trap fires returns to open ("Recorded dead" below) | trapped at RVA, armed under the cut's switches |
| Compiler-made adjustor thunks only in our vtables | `verified`, no hook | test calls them through our vtable; entry names original thunk RVA and notes unhooked | our vtable |
| Folded adjustor thunks (`shared_vf_*`, e.g. `sub ecx,4; jmp AddRef`) | no entry | compiler emits with class; covered by class slots test | our vtable |
| `shared_vf_*` body referenced only within one class family | as above, hooked | `xrefs`/`callers.py` shows all image references come from that family's vtables/stubs/members (all ours); hook CRC via `tools/hookcrc.py` | hook |
| Folded `shared_vf_*` body shared across unrelated classes | `verified`, no hook (entered once in defining class's group) | implemented as overrides in our vtables and tested through them; never hooked | our vtables only |
| Host-started code (CRT entry, WinMain, start path, XC static initialisers) | `verified` / `reimplemented`, `"in_effect": "callers"` | usual evidence + `callers.py`; switch run passes with traps armed and none fired | `"trap": "Startup.OwnStart=..."` (statics: `Startup.OwnStart=1,2&Startup.OwnStatics=1`) |
| Simulation code (SimAntics primitives, object/person behaviour) | `trace-verified` (lanes leave `reimplemented` with trace notes; coordinator promotes) | trace suite (`simtrace.py verify --op <opcode>`); `"trace"` field; difftest optional to promote to `verified` | hook |
| Infrastructure (crash/error handlers, analytics, Steam/launcher glue, graphics device/window/input) or user-approved dead non-gameplay legacy glue | `replaced` | written contract in `docs/contracts/` preserving interface, outputs, external and gameplay-relevant effects; contract tests; smoke. **Never simulation, gameplay, data loading or saving**, or UI look-and-feel | hook |
| Third-party library replaced behind its entry points (e.g. Font Fusion → FreeType) | no `db/status` entry; `db/third-party.jsonl` `"kind": "replaced"` | differential comparison on real game data (exact & mutated for shim logic, stated tolerance for new library output) + coordinator visual check | hooked in `src/hook/tables/<library>.cpp`; counts toward standalone bytes, never EA `verified` |
| Library code (CRT, vcruntime, STL: `db/library-matches.jsonl`, `library`/`ghidra-fid` names, `db/crt-equivalents.jsonl`; excluding ConcRT lookalikes) | no entry | provided by our MSVC 14.40 toolchain; confirm element type before calling (`docs/lane/write.md`) | ours by construction |
| Jump stubs to a done function; leaf functions under 5 bytes | no entry | counted done by `tools/tsdb.py` `resolve_done`; reproduce tiny leaves inline | never hooked or trapped (<5 bytes) |

## Status entry fields

| Field | Meaning | Required |
|---|---|---|
| `rva`, `name`, `status`, `src`, `notes` | `src` holds the replacement (or adapter file). `notes` state function-specific mutants, gaps, narrowings, and hook status—describe shared test coverage once in the test file header rather than repeating it on every entry | always |
| `test` | `tests/` file covering the RVA | every `verified` entry |
| `trace` | scenarios, traces, and inside/after attributable-interval call counts | `trace-verified` |
| `original_calls` | RVAs called via `OriginalFunction` / `OriginalAddress` | when any exist |
| `in_effect`, `callers_check`, `trap` | `"callers"`, `"callers.py vN YYYY-MM-DD"`, and host switch expression (`Hooks.A=1&...`; `status.py --check` enforces exact hook deps) | all `"in_effect": "callers"` entries |
| `callers_handled` | `{"<site>": "<why>"}` for host-handled references | when needed |
| `absorbed_by` | RVAs of replaced readers of the declared data table holding this routine | absorbed entries |
| `symbol` | our definition for `tools/imagefree.py`, where `name` doesn't give it: a qualified C++ name (`cFoo::Bar`) or the decorated one; several entries may share it. `status.py --check` looks it up in the build's objects | never |

## Recorded dead

Functions whose original can't run in our build and that we don't write. They have no status entry: `db/dead.jsonl` holds
one generated line each (`rva`, `trap`, `check`, `hooks`), written by `tools/callers.py --write-dead` on the merged tree
and read by `--write-traps` and the headline. A function is recorded only when all of these hold; the first is
nomination, the rest are the proof:

1. `tools/liveleft.py` classes it `DEAD`.
2. `tools/callers.py` finds at least one reference to it, and its cut (the hooks that keep the original from running) is
   neither live nor empty.
3. Every hook in the cut is `verified`, `replaced` or `trace-verified`, never bare `reimplemented`.
4. Every reference, at every depth, is code in a known function, or a slot of a vtable that no running code stores and
   our code does not hold: none from data, a guessed table window, an EH funclet or code outside a known function.
5. No body anywhere in the proof has zero visible references.
6. It has no status entry of its own (`reimplemented` and `mapped` rows keep their own path).
7. It is 5 bytes or more, does not start inside another function's bytes, and is not a fused record in front of another
   body.
8. A vtable slot's body over 16 bytes carries a written disposition (`--dispositions`): why nothing dispatches it even in
   the original. If our class implements the slot, it is real work instead: a status entry and a test.
9. Its trap is armed under the cut's hook switches and any startup switches on the path (`Startup.OwnStart=1,2&...`), and
   a quiet game run with the traps armed ends with none fired.

Per merge: `status.py --check` proves each row again; on a stale one, rerun `--write-dead` and `--write-traps` (the rows
it drops are open again). A trap that fires disproves its row and puts the rows resting on the same assumption in doubt.

## Metrics & counting rules
- **Headline ("no longer needs decompiling"):** `verified` + `absorbed` + `replaced` + `recorded dead` + `trace-verified`
  over EA's own code (library and `third-party` excluded). Measures decompilation work remaining, not image independence.
- **Verified bytes:** `verified` EA game code only (differential tests). `trace-verified`, `replaced`,
  `absorbed`, and `recorded dead` never add to `verified`.
- **File-clean verified:** `verified` EA bytes whose source file (with its companion header) has no shape findings.
- **Clean & image-free:** `verified` EA bytes whose compiled objects, followed through every linked reference, reach no
  original-image reference and no object compiled from a dirty file (its `.cpp` or companion header has shape findings;
  `--dirty-includes` is a diagnostic only) (`tools/imagefree.py`; it superseded the strict clean core).
- **Original callees:** call unreplaced originals only through `OriginalFunction<Fn, 0xRVA>()` (direct `call rel32`) or
  `OriginalAddress<Fn, 0xRVA>()`, listed in `original_calls` (`tools/origcalls.py` enforces). Once a callee has a
  replacement, switch callers to ours.
- **Widening `replaced`:** before launching lanes on dead/unimportant non-gameplay legacy glue (e.g. AVI recording,
  dead HTTP/Exchange/SSL, embedded HTML, telemetry), flag the cluster in `notes/questions.md` with its size and
  trade-offs for a user decision (defer in order; tentatively `replaced` only if approved or left unanswered when its
  turn arrives).

## Procedures

### Difftest & plausible-code narrowing
`DIFF_TEST(name, rva)` runs the original (mapped image, uninitialised, every import trapped) and ours on the same
inputs, comparing return values **and** side effects (`docs/lane/test.md`). Every `verified` RVA appears in its test
file.

- **Valid game states & steady-state floats:** match behaviour on inputs and float modes the game actually reaches
  (53-bit, round-to-nearest, default MXCSR). Do not write contorted C++ to reproduce compiler/undefined-behaviour
  artifacts no real caller relies on (reused uninitialised stack slots, struct padding bytes, impossible
  throwing-destructor unwinds, unobservable NaN payloads).
- **Documented narrowing vs. test weakening:** narrowing a test where it demands more than the game relies on (e.g.
  skipping a throwing-`Release` destructor case or unobservable padding) is allowed when stated in the test comment and
  status `notes` (with mutants rerun). Weakening a test to make a genuinely differing function pass is forbidden.
- Any skipped comparison cites a code address inside a listed original function showing why (`tools/narrowing.py`
  verifies cited addresses fall inside real code rather than data or constants). If the original hits a trapped import,
  mark `reimplemented` at most or replace the callee first.

### Coverage & mutants (Option A′, user-approved 2026-12-25)
Run line/branch coverage (`OpenCppCoverage` / `tools/coverage_lines.py --selective`) and seeded fuzzing (`fuzz::Seeds` +
`fuzz::RequireOccurred`) before mutation to find untested branches in one pass. Then generate a tool-chosen
deterministic sample with `tools/mutgen.py` (default: 1, 2, or 4 mutants per nontrivial function by fixed hash, plus
dropped calls and early exits above 30 candidates; pass `--full` for high-risk saves/loading, simulation, parsers, or
unfamiliar ABI; skip redundant compiler-enforced boilerplate). Pin the plan once (`review_packet.py --ready-to-freeze`
→ `mutate.py --freeze-plan`) and run a single pass; expand a function/file with `--full` if a real gap surfaces. Every
newly verified nontrivial body must have `>= 1` kill from an ordinary differential comparison failure (crash/timeout
alone never suffices).

At merge time, the coordinator runs an independent, risk-tiered set of adversarial mutants (plus optional
`mutgen.py --coordinator-draw 6` from the unsampled pool and `TS2_SEED_OFFSET=100,200` reruns) focused on failure modes
lane-local mutants miss (shared-fake assumptions, ABI/arity, buffer sizes, ownership/lifetimes, cross-class calls, and
call order; user-approved 2026-12-17, updated 2026-12-25):
- **`0`:** docs-only or pure byte-proven library identification (`stlprobe` / `libmatch`, verified via provenance,
  exclusions, and collisions instead).
- **`4`:** mechanical strict-core structuring sweeps or small well-dossied leaves (changed assumptions, layout,
  observable side effects).
- **`6–8`:** greenfield whole classes (ABI, lifetime, ownership, cross-class calls, shared fakes).
- **`10–12`:** stateful simulation, unfamiliar ABI, or new standalone parity proofs (state transitions, ordering, RNG,
  buffer extents, fixture independence).

Escalate when a coordinator mutant survives unexpectedly, an unknown receiver affects behaviour, a fake supplies a
critical answer, or the lane introduces a new verification technique. Every surviving mutant is either killed by
strengthening the test or given an audited disposition (`equivalent`, `unbuildable`, or `ub_only`) proven against the
original's instructions in `notes`; unattributed runner exits (`NO TEST` / `INFRA`) never count as kills (timeouts are
counted separately). Coordinator merge sweeps append their mutant audit records to `local/mutant-audit.jsonl` via
`tools/mutant_audit.py`.

### Byte match (`tools/archive/matchcheck.py` — diagnostic only, retired as a verification gate)
`"verify": "match"` was retired on 2026-12-05 (`notes/decisions.md`): every `verified` entry must have a differential
test. `tools/py -I tools/archive/matchcheck.py --rva 0x... --show` remains available as a manual diagnostic (e.g. checking
`STACK OBJECT` layout warnings or compiler codegen).

### In effect through callers & traps
When nothing in live code reaches an original (≥5 bytes, unhooked), `tools/callers.py` proves coverage across direct
calls, jumps, vtables, constant-initialised static objects, and reviewed read-only tables in `db/data-tables.jsonl`,
and `tools/callers.py --write-traps` traps the original so any missed caller fails loudly (`exit 0x54524150`). Run
`tools/status.py --check` and `tools/callers.py --check-traps`; the entry counts once the game run with its switch
armed passes with zero traps fired.

### Trace suite (`trace-verified`, simulation code)
Run by the coordinator (`tools/simtrace.py verify --ref ... --repl ... --op <opcode>` across ≥2 seeded simulator-frame
scenarios). Passes when hooks execute with non-zero counts, every replacement run executes the promoted BHAV opcode
inside the attributable interval (before the first reference-noise fork), and per-object streams and lengths match the
closest reference within reference variation. Non-primitives cannot be trace-promoted until traces record per-tick hook
counts.

### Smoke (in-game validation)
Precondition for `reimplemented` and above—never sufficient for `verified` alone. Every registered hook must install
(zero skipped hooks), new hooks must execute when reached by the scenario, zero traps may fire, and visual/save checks
must pass (`docs/orchestrator.md`).
