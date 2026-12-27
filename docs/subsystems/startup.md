# Startup: the framework, the COM registry, the directors and the application (subsystem notes)

Structure pass by lane EC (2026-10-18). The step-by-step chart of the run (CRT entry, WinMain, the
startup state machine, the bands, the main loop) is `docs/startup-map.md`; these notes are the class
view: what the objects are, how they are built, what is done, and what the standalone build has to
own. Split into pages by lane 261224p (2026-12-24). The implementation split is the "## Handoff" in `notes/feedback/EC.md`. RVAs are 1.18.0.187.

> **Correction (2026-10-18, lane FG, checked by the coordinator):** the host installs the hooks before it calls the
> image's entry point (host/main.cpp: InstallHooks, then `entry()`), so WinMain's statics run *after* the hooks. Since
> lane EX the live framework is built by our cCTGFramework constructor and carries our vtables (host log
> `cCTGFramework_Construct=1`), and since FG the application too (`cTSAppFW_Construct=1`). Notes on the pages that say the
> framework or cGZCOM is "built before the hooks" (EN, ER, EX) are wrong: in game our vtables are the route, the
> adapters serve only objects the game builds through other paths.

## The pages (`docs/subsystems/startup/`)

This page holds the front matter, **Why this subsystem**, **Open questions** and **Left**; the rest is on topic pages. Put a
new section on the page of its topic, not here.

| Page | Holds | Read when |
|---|---|---|
| `startup/classes-and-services.md` | the class table (sizes, faces, vtables, constructors, headers), shape notes, the creation order, the services and their bands, milestone I's service table | working on one of these classes; who builds or registers what |
| `startup/shape-lanes.md` | what is verified, and the notes of the handoff items S1, F1-F3, D1-D2, A1, A2a-A2c | working on the framework, cGZCOM, the directors or cTSAppFW |
| `startup/process-start.md` | E1: the original's start, the options, `[Startup] OwnStart`, the runbook, milestone E's acceptance and exact run | working on the CRT entry, WinMain or the start modes |
| `startup/static-initialisers.md` | stage 3: the XC table's facts, owning each kind, the skip list, order constraints, results of the pilot and lanes GQ-HF | working on an XC entry, an image static or an atexit thunk |
| `startup/boot-gate.md` | what the standalone build must own; `boot_check`: what runs, where the start stops, the image references left and their blockers | working on the standalone start or its reference count |
| `startup/milestone-h.md` | the reachable line: numbers, packages P0 and H1-H8, results of lanes HK-II | a package or one of those lanes is named; using `--reachable-todo` |

Source comments, status entries and notes cite "startup.md" with a section name. The sections are where the names say:

| Section cited | Page |
|---|---|
| "The classes", "Creation order", "The services", "Milestone I" | `startup/classes-and-services.md` |
| "What is verified", "S1" (shape), "F1" / "F2" / "F3", "D1" / "D2", "A1", "A2a" / "A2b" / "A2c" | `startup/shape-lanes.md` |
| "E1", "Milestone E", "the exact run", the runbook | `startup/process-start.md` |
| "Stage 3", "The skip list", "Order constraints", "Done in lane GQ / GY / GZ / HC / HD / HE / HF" | `startup/static-initialisers.md` |
| "What the standalone build must own", "The boot gate", "The <n> references" | `startup/boot-gate.md` |
| "Milestone H", "The packages", "Done in lane HK / HL / HP / HQ / HT / HU / IH / II / IM" | `startup/milestone-h.md` |

## Why this subsystem

Roadmap stage 4 / milestone E: "the CRT entry, WinMain, RunApp and GZFrameWork_Startup state 0 run
from our source, with the framework object constructed by our constructor". Everything the game does
hangs off five objects built here, and the hook-shaped code for them is already mostly verified
(`startup/shape-lanes.md`), so the remaining work is mostly *shape* (our classes, our vtables) plus a handful of large
app functions.

## Open questions

1. The meaning of the framework's +0x18c id set (services whose running flag the 0xcd/0xce messages
   drive; set in the constructor 0xc2ccdb with ids such as the CAS body-part system and the sim).
2. cITSAppFW slot 4 (`GetWord70`, folded 0x1457d0 = +0x70 of the app) and slot 3's message
   semantics beyond "true = consumed" are tentative.
3. cGZCOMDirector slot 17 (0x1448f7): who calls it; it stores its argument at +0x34 (the
   cIGZFrameWork field InitializeCOM also fills).
4. The cITSAppCommon slot arguments (a, b, c of GetOptionText / GetOptionList) and the two option
   maps' std type (keys of 8 bytes, values lists of cRZString-sized nodes).
5. (Settled: StdOut / StdErr / StdIn are cRZNullOStream / cRZNullIStream, src/rz/cRZNullStreams.h.) The debug-stream
   interface (`void *` in the headers).
6. Whether the base cGZFramework band loops (0x14307f..0x142ffb) and MainLoop 0x1435c2 need a
   difftest at all: they never run in the game (the live object is a cCTGFramework). The handoff
   gives them one, since a C++ base class has to provide them.
7. Alias merges proposed to the coordinator (shared facts, not done here): `ComFramework` and
   `NbrFramework` in `db/methods` are cIGZCOM; `SimServiceHub` slot 5 is cIGZFrameWork slot 5.

## Left (from the backlog, 2026-11-03)

- cRZExceptionNotification (0x1c8c84 ctor + 5 slots) in the standalone shape; then GZFramework.size.cpp creates it (HK).
- status.py problem: COMDirectors.jsonl 0x9b33b0 cGZResManCOMDirector::OnStart has an open reference: StaticInitContainers.obj (kOwned array) holds the original vtable 0xe60044 (RVA 0xe60060 in data); find who added it and give the object our vtable or lower the entry.
