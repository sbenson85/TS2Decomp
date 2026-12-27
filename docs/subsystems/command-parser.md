# Command parser: the script and cheat command language (campaign plan)

A leaf campaign of docs/roadmap.md ("Campaign order", step 5): others call it little (7 KB of its not-done code is
called from outside, by `coverage.py deps run-1023 --by group`), so it runs in parallel with the main campaigns. Working
notes for its lanes: scope, the plan, conventions and test patterns, what is done and left. The lane that changes the
subsystem updates this file on its branch (facts, not decompiler output). Verification: `verified` by difftest or byte
match (parsing and configuration code, not simulation). Opened by lane NO (2026-10-26).

## What it does in the game

nGZCommandParser is a small scripting language: a line is a command name and arguments, with `if/elseif/else/endif`,
`define/enddef` macros, `alias`, variables (`set`, `seti`, `setf`, ...), namespaces, `include` and an expression
evaluator (arithmetic, comparisons and logic over up to four floats, the functions `sin`, `rnd`, `strcmp`, ...; the
grammar is in src/gz/ExpressionEvaluator.h). Each user of the
language is a parser object (derived from nGZCommandParser::cBaseParser, 0x1c0 bytes, virtual bases) that registers its
own command objects and runs files or text through it:

- the **material / shader scripts** (nGZSceneGraph::cMaterialParser: the `materialDefinition`, `shader`, `pass`, render
  state and texture stage commands) and the **effects scripts** (particle, decal, model, light, sequence, sound, brush
  effects), both parsed at start (round 0) and again when packages add content;
- the **build-mode catalogue scripts** (cTSProductParser and one parser per product kind: walls, fences, roofs, stairs,
  fireplaces, awnings, decks/pools/foundations, terrain paints and brushes, user tools), run at start;
- the **graphics option rules** (an anonymous-namespace parser 0x5a21ffbf: `optionBlock`, `option setting`, vendor /
  card / driver-build tests that pick the video options for the detected card), run at start;
- **camera definitions** (cDefCameraCommand and its children), **light rigs** and light attributes, **weather and
  season** predicates used by those scripts (`hasRain`, `seasonEnum`, ...), **property** commands (`boolProp`, ...);
- the **cheat console**: cheats are commands too (cGZLogParser's 11 log cheats, the anonymous 0x882e630d set: `help`,
  `gameVersion`, `perf*`, `metrics*`, `run`, ...), registered at start; the console window (cTSWinCheatConsole, ui-game)
  feeds lines to a parser.

## Scope (run-1023)

`tools/py -I tools/coverage.py queue local/coverage/run-1023.txt --subsystem command-parser --whole --top 0`: **66,651 B
executed and not done in 527 functions, 283 groups**; the subsystem is 261 KB in 1,421 functions (docs/subsystems.md),
9.7 KB verified before this campaign. By family (executed not-done bytes; class bytes = the classes' size in db/):

| family | KB exec | fns | class KB | where | notes |
|---|---:|---:|---:|---|---|
| material / shader commands | 22.7 | 121 | 24.4 | 0xac6300-0xadc630, 0x1f9ac0, 0x209e20, 0x36da50, 0x4daa20 | src/gz/MaterialCommands.* already has the parser's blocks and 66 functions |
| product catalogue commands | 16.6 | 212 | 16.1 | 0xc130c5-0xc24b73 (+ a few at 0x9d6630-0xa103ad, 0x2b6caf) | ~100 tiny commands (30 of them 123-byte `*ModelName` setters); call cTSProduct* setters (other-ts, 7.1 KB) |
| option / config commands | 6.9 | 35 | 3.6 | 0xcccf80-0xcd55b0, 0xb0a600 | ?A0x5a21ffbf; 1.4 KB of owner-inferred helpers |
| parser core leftovers | 5.0 | 18 | 9.2 | 0xafc950-0xb06920, 0x14a4c0, 0x29a2e0 | cDefineCommand 0xb005e0, CommandParser's callees 0xafd520 / 0xb06920, cEndDefCommand's 0xafc950 / 0xafd3c0, the parser's functions (cVarExists, cMin/MaxVersion, cMatch, cCommandExists, cDefinitionExists) |
| camera commands | 4.0 | 25 | 3.5 | 0xb42ef0-0xb45040 | cDefCameraCommand + 11 children |
| effects commands | 3.7 | 20 | 12.2 | 0xbd0570-0xbf94c0 | src/gz/EffectCommands.*, ParticleCommands.* exist |
| light rig / attributes / user light | 2.4 | 21 | 2.5 | 0x2c1310-0x2df3b0, 0x3a5460 | src/gz/LightingCommands.* exists |
| cheats | 1.8 | 41 | 10.3 | 0xcac210-0xcaf550 | lane 261222zf, `src/ts/TSCheatCommon.*`: run, help, gameVersion, cCommandStub and both registration functions (0xcaf930, 0xcafe80) done. The metrics / perf / assertResponse / argSpecTest / PITextCvt cheats are registered as stubs only: their own Execute bodies cannot run in this build |
| weather / season functions | 1.6 | 16 | 1.7 | 0x247420-0x253ec0 | ?A0x612d56eb |
| expression evaluator | 1.5 (+4.7) | 9 | 1.3 (+4.9) | 0xb07bb0-0xb0a8b5 | see below: most of it is filed under third-party/unassigned |
| property commands | 0.4 | 6 | 1.4 | 0xb3b560-0xb3bbb0 | |

Filing errors to know about:
- **The expression evaluator is mostly not counted here.** db/subsystems.jsonl files its recursive-descent body
  (0xb09c50, 0xb0a200 and others) as `third-party` ("called-only-from" propagation through the CRT math functions), so
  `queue` shows only 1.5 KB of it; the whole evaluator is ~9 KB (lane NO, below).
- Other campaigns' groups hold command-parser code (docs/subsystems.md, "Triage"): cOverlayCheat's option-spec parser
  0xaf90e0 (4.4 KB, filed shared-utility), cTextureFilterHintCommand (2.4 KB, unassigned), cTSEffectCheat,
  cCatalogTextIndicesCommand, cOutputVertexFormatCommand, cLODCommand (2.6 KB). cTSWinCheatConsole (0xcaaed0, 5.2 KB) is
  ui-game's (a window proc) and stays there.

## What is already ours (before this campaign)

The parser framework is done (docs/subsystems/startup.md, lanes HL, HP, HU, IH, IM): cBaseParser (every slot, the
vtordisp thunks; hook-shaped), cArguments (standalone), cFileSource, cFileParser, cGZLogParser (constructor, destructor,
the log cheats and their registration: `src/gz/LogCheats.h`), EvalFunctionTable (the evaluator's sorted name table, 0xb094b0), the built-in commands
of gz/CommandParser.h (`set*`, `if`, `alias`, `define` partly, `include`, ...) and the command bases' non-virtual
members. Material, effects, particle and lighting commands are partly done (db/status/MaterialCommands.jsonl,
EffectCommands, ParticleCommands).

## Layers (callers above callees)

- **Users**: the parser subclasses (cMaterialParser, the effects parser, cTSProductParser and kin, the option parser,
  the camera and light-rig parsers, cGZLogParser, the cheat system) create commands and run scripts.
- **Commands**: each a cCommandT / cMetaCommandT / cBlockCommandT instance (gz/CommandParser.h: 16 / 12 / 0x44 bytes)
  with Execute (slot 4), GetName (slot 5, `mov eax, string; ret`, 6 bytes), GetHelp (slot 6); a block command adds the
  child commands of its block in its slot 3. Execute reads its arguments from cIArguments (ours) and writes into its
  parser's state or calls out (catalogue products, the option store, the log service, the scene graph's material
  objects).
- **Framework**: cBaseParser (ours), cArguments (ours), the evaluator (lane NO), the command bases.

Calls out of the campaign (cut in tests by recording fakes): cTSProduct* setters (other-ts, 7.1 KB, 127 callees), the
scene graph's material / shader / texture objects (4.3 KB), rendering's device caps (1.1 KB), framework 1.0 KB.

## Test boundary

- **Commands**: the tests/command_parser.h world (cptest): FakeVTable recording fakes for the argument list, the parser
  face and the parser state; `Differential()` runs the original and ours on the same memory and compares the call log,
  memory and result. Families with a big state have their own world on top (tests/gz_material_commands.h,
  gz_particle_commands.h). New families follow that: one `<family>_commands.h` world per parser state, fakes for every
  out-of-campaign object the commands call (a FakeVTable per kind), and the state as random bytes with real containers
  where the commands use them.
- **Arguments**: build a real cArguments (ours, standalone) from text rather than faking slot 11 / 15, where the
  family's tests allow; otherwise the cptest argument fake.
- **Errors**: commands and the evaluator throw nGZCommandParser::cError (vtable 0xda5060, a std::string message);
  tests catch `cIGZExceptionBase` on both sides and compare the message text.
- **CRT math**: the evaluator's functions call the image's statically linked math (exp, sin, pow, ... at 0xc4xxxx /
  0x83xxxx), which test the image's SSE2 flag 0x110a38c (uninitialised in the harness, which picks the x87 path; the
  game sets it to 1). Tests set it to 1 for their run (tests/gz_expression_evaluator.cpp, `Sse2Math`); ours calls our
  CRT and the results then match bit for bit on the tested inputs.
- **Cheats**: the log cheats call nGZLog's service (ours) and its back ends: tests/gz_log_parser_fakes.h.

## Conventions

- The command bases are real classes (gz/CommandBase.h, namespace gzcmd: cCommand, cMetaCommand, cBlockCommand and
  their `T` forms, the parser state typed `cBaseParser *`). The parser's 36 built-ins and cAliasStubCommand derive
  from them and are built with `new` by cBaseParser::Initialise (0xb02880) and cAliasCommand::Execute; their slot
  bodies are in effect through those callers (trapped, `in_effect: "callers"`). Each class names its slot RVAs on its
  override lines in gz/CommandParser.h (tools/slotaudit.py counts them there).
- A family that still builds its commands in place with the game's vtables (effect, lighting, light
  attribute, config, LOD, light-rig and camera, lighting state, camera state, lot imposter) uses the interim layouts
  of gz/CommandLayout.h, with every slot an RVA hook; convert one by deriving from the gzcmd bases and building it with
  `new` from its (ours) registration function, as lane 261202c did for the built-ins.
- The 6-byte GetName / GetHelp bodies (`mov eax, imm; ret`) are hookable (5 bytes is the minimum) but each is its own
  function: check `shared_vf_*` before hooking (most are unique; folded ones belong to the base).
- Name tables (render states, log levels) use EnumTable (gz/CommandParser.h): reuse it.

## Next lanes (lane NO's plan, 2026-10-26)

Leaves first. KB = executed not-done (class KB in brackets).

| lane | groups | KB | needs | test | risk |
|---|---|---:|---|---|---|
| N1 (lane NO) | the expression evaluator: Evaluate 0xb0a870, the recursive descent (0xb09940 ... 0xb0a660), its helpers, the 25 cEval* function classes (27 table entries) | 6.2 (9) | - | plain: expression text in, value or error out | low-medium: CRT math last-bit differences; float vector code |
| N2 (lane NV, done) | parser core leftovers: cDefineCommand (Execute 0xb005e0, 0xb038f0, 0xafd790, 0x14a4c0), CommandParser's callees 0xafd520 / 0xb06920 (the registration helpers), cEndDefCommand's 0xafc950 / 0xafd3c0 / 0x29a2e0, the parser's functions (cVarExists 0xafef10, cMin/MaxVersion, cMatch, cCommandExists, cDefinitionExists, cPropExists) | 5.0 (9.2) | N1 for the functions' tests | cptest | medium: the definition collector runs the meta-command protocol |
| N3 | the command bases in the standalone shape: cCommand, cCommandT, cMetaCommand(T), cBlockCommand(T), cExpressionFunction(T) as real classes with our vtables; the creation sites the registration functions already ours | 0 (structure) | N2 | cptest, slots test | medium: folded base slots shared with 680 classes (AddRef 0x145260): our own trivial bodies, never hooked |
| N4 | cheats: the 0x882e630d set (help, gameVersion, perf*, metrics*, run, assertResponse, argSpecTest, cPITextCvt), cCommandStub, cOverlayCheat's option-spec parser 0xaf90e0 | 1.8 (14.7) | - | cptest + nGZLog fakes | medium: perf / metrics cheats reach the profiler (check what they call first) |
| N5 | option / config commands (?A0x5a21ffbf) and the device-cap functions (cQueryBoolean / IntegerDeviceCap, cQueryAvailableVideoMemory) | 7.5 (4.5) | - | cptest + option store fake + device caps fake | medium: 1.4 KB of owner-inferred helpers to place first |
| N6 | camera commands, weather / season functions, property commands, light rig / attributes / user light | 8.4 (9.1) | - | cptest | low |
| N7a, N7b | material / shader commands: (a) render-state and texture-state commands 0xad1420-0xad8a00; (b) the big bodies: cColorScalarCommand, cRenderTargetCommand, cFFTextureMatrixCommand, cBindShaderProgramConstantsCommand, cTextureMatrixAnimationCommand, cTextureBlendCommand, cStageCommand, cMaterialAttributeCommand, cValidateRenderShaderContext, cPreCreate, cFFMaterialCoef | 11 + 12 | - | tests/gz_material_commands.h | low-medium: the shader program constants bind into rendering objects |
| N8a, N8b | product catalogue commands (by product: walls / fences / roofs / stairs; fireplaces / awnings / decks / terrain / user tools) | 8 + 8.6 | - | cptest + cTSProduct* fakes, or take the cTSProduct* setters along (mostly tiny) | low: repetitive; many byte-match candidates (a cheaper-model lane) |
| N9 | effects commands rest (cGroupEffectCommand, the cGroup*Command and *EffectCommand pairs per effect kind) | 3.7 (8) | - | tests/gz_particle_commands.h | low |

Handed on by rendering (lane XO, 2026-11-06; rendering.md, "Where the 45.1 KB still live goes"), not yet in a row above: cTSEffectCheat and
cTSEffectsManagerCheat, 6.4 KB (slots 0xbc7590 / 0xbc7e30, constructors 0xbc46d0 / 0xbc4fb0 with their maker 0xbc5aa0, the SciTE launcher
0xbc9c00 with 0x1b14c5 / 0x1b184b / 0x1b18c4), best taken with cOverlayCheat and N4's 0xaf90e0.

## Risks and open questions

1. N3 is done for the bases and the parser's own commands; the other families (Conventions) still keep the game's
   vtables until each is converted. cExpressionFunction(T) and the parser's functions (cVarExists, cMin/MaxVersion,
   cMatch, cPropExists) are real classes since lane 261204f (gz/ExpressionFunctionBase.*, gz/ParserFunctions.*).
   Left: CommandTable / NamePool still use Construct/Destruct (their owners' teardown order in cBaseParser), and
   cBaseParser's definition / pending-call vectors are still RawVector casts (cParserSlots, MacroDefinition).
2. The cheats' bodies mostly did not run in the coverage runs: in-game checks need the cheat console (`-Quiet` runs can
   type cheats? ask the coordinator).
3. Product catalogue commands call cTSProduct* (other-ts / objects): decide in N8 whether those setters come along.

## Done

**N1, the expression evaluator (lane NO, 2026-10-26): 41 functions, 8,099 bytes, `verified` and hooked** (db/status/ExpressionEvaluator.jsonl;
not yet run in game). src/gz/ExpressionEvaluator.h has the grammar, the levels and the built-ins.

- **What is ours**:
  - ExpressionEvaluator: a view of EvalFunctionTable. Evaluate 0xb0a870, the eight levels 0xb09940 ... 0xb0a660 and
    ReadQuotedName 0xb0a580 (filed as cBaseParser's before; `this` is unused).
  - The helpers ExpectChar 0xb096d0, Compare3 0xb09380, IsNearZero 0xb09660, IsTrue 0xb09680 and ScaleRange 0xb09400.
  - The 25 cEval* slot-0 bodies (0xb07bb0 ... 0xb08860).
  - rztext::FindNoCase 0x1b1a52, strstr's case-blind search (src/rz/RZStringSearch.*, /O1).
- **Hook shape**: the game's static cEval objects keep the game's vtables (EvalFunctionTable's constructor, ours,
  inserts them); each slot body is hooked to a non-virtual member with the hidden result pointer made explicit.
  - ParsePrimary calls the entry through `cIEvalFunction` (one slot, `Evaluate(out, cursor, evaluator)`), so a built-in
    that throws part-way leaves what it wrote in the caller's buffer, as the original does. Returning by value would
    leave the buffer untouched, and the tests catch that.
- **rnd**: its generator is ours (`EvalRandomGenerator()`, a function-local static seeded from the clock like the
  original's at 0x10faa48). Nothing else reads the original's object.
- **Tests** (tests/gz_expression_evaluator.cpp, 17 tests):
  - Each level is compared on 6,000 generated expressions plus a fixed corpus; Evaluate on 30,000. Every built-in is
    compared directly on about 920 argument texts, 300 of them full-precision four-element vectors for the CRT math.
  - Each side runs on its own table. The original's is the game's objects. Ours is made of stand-ins whose one-slot
    vtable points at our member, so no original code runs inside ours.
  - The image's SSE2 math flag is set for the run, as the game sets it.
- **Mutants**: 61 runs, at least one mutant per function. Four distinct mutants survived (one of them in two runs), and
  all four are equivalent:
  - ExpectChar's `%c` argument as unsigned char: printf converts it to unsigned char anyway.
  - Compare3's `>` as `>=`: the elements are unequal at that point.
  - exp and sin computed in float: on x86 the UCRT's expf / sinf are inline `(float)exp(double)`.
  - A replacement mutant for each was killed, including one-ulp changes to exp and sin.
- **ORIGINAL-BUG**: `strstr` searches the text from its second character (so `strstr("abc", "a")` is 0), and an empty
  text throws std::length_error.
  - The tests leave that one case out (`ReachesEmptyStrstr`): both sides throw it, but the capture reads cError's
    layout, and length_error is a different object.
- **Callers still on the original** (other groups' files; switch them to ours when next touched, then drop the
  `original_calls` entries):
  - src/gz/cParserSlots.cpp: the eval slot calls 0xb0a870 through OriginalFunction.
  - src/ts/cTSCommonSystemObjects.cpp: calls 0xb096d0 and 0xb0a580 through OriginalFunction.
- **Not covered**:
  - FindNoCase is tested on ASCII only (the CRT's tolower of a negative char is outside its domain on both sides).

**N2, parser core leftovers (lane NV, 2026-10-26): 35 functions, 7,287 bytes, `verified` and hooked**
(db/status/ParserFunctions.jsonl, db/status/MacroDefinition.jsonl; not yet run in game).

- **What is ours**:
  - src/gz/ParserFunctions.*: the slot-0 Evaluate bodies of minVersion, maxVersion, varExists, commandExists,
    definitionExists, match and propExists, their 14 GetName / GetHelp getters (byte matches), and ReadName 0xb0a600.
  - src/gz/MacroDefinition.*: cMacroDefinition (layout, constructor, Destruct 0xafe6c0, slot 0 0xaff0d0), the held
    definition (DefinitionRef) and the parser's sorted definition vector (Insert 0xafd3c0, EmplaceReallocate 0xafc950,
    CopyDefinitions 0x29a2e0), the searches (LowerBound 0xafd790, EqualRange 0xafd520, the comparisons 0xafea90 /
    0xafeb10), the 8-byte line vector's growth 0x14a4c0, define's Execute 0xb005e0 and HandleLine 0xb038f0, and the
    parameter substitution ExpandParameters 0xb06920.
  - CommandParser.cpp's undefine, enddef and create now call ours (their `original_calls` dropped).
- **Hook shape**: the function objects and definitions keep the game's vtables; only their own slots are hooked. The
  functions' shared base slots (QueryInterface, AddRef, Release, SetContext, GetFunction, the deleting destructors)
  are folded across the expression functions and stay for N3.
- **Tests**: tests/gz_parser_functions.cpp (8 tests), tests/gz_macro_definition.cpp (7) and
  tests/command_parser_define.cpp (2). tests/command_parser_create.cpp now stands in for 0xb06920 on both sides.
- **Mutants**: 47 (tools/mutate.py), at least one per tested function, all killed. One survived first (define parsing
  the parameters case-blind): the test now compares the parameter list's parse flags, and it is killed.
- **Not covered**: the line vector's length error past max_size (unreachable for 8-byte elements); the destroyed
  definition's dead bytes (the member destructors' leftovers).

**N3, the command bases and the parser's commands as real classes (lanes 261128e, 261202c, 2026-12-02).**

- **What is ours**: gz/CommandBase.* (gzcmd) is the one implementation of the 16 base RVAs; the built-ins and
  cAliasStubCommand (gz/CommandParser.*) are real classes on it. Their hand-built tables and owned statics are gone
  (cError's table and the base tables 0xe7d72c / 0xe7d758 / 0xe7d790 stay; the cExpressionFunction and ParserFunctions
  tables went with lane 261204f).
- **Hooks and traps**: the built-ins' slot bodies (GetName, GetHelp, Execute, HandleLine, EndBlock, the T bases'
  SetContext and deleting destructors) are reached only through the image's vtables, which nothing of ours builds any
  more: 115 CommandParser rows and 2 MacroDefinition rows are `in_effect: "callers"`, trapped (static evidence:
  xrefs and `tools/callers.py --vtable-only`). 79 of their 86 byte-match rows lost `verify: match` (unhooked rows are
  not matchchecked) and rest on their difftests plus targeted mutants; the seven base rows keep theirs.
- **Not hooked**: 0x369510, 0x1b86e0, 0xb02350 and 0xb03b80 (shared_vf or under 5 bytes), as before.
- **Tests**: our virtual members are called qualified (`obj->C::Execute(args)`); tables recorded from our objects are
  mapped to the game's with `vtpair::ToGame` (tests/vt_pairs.h).

**What is left** is the Next lanes table above, N4 to N9.

## Pitfalls

- cDefineCommand (and cIfCommand) are cMetaCommandT: the state is at +8, not +0xc as for cCommandT. The command
  fixture of tests/command_parser_env.h puts it at +0xc only; a meta command's test sets +8 itself.
- The word "enddef"'s length is a dword the game's static initialisers set (0x10749a0); the harness runs none, so a
  test of HandleLine sets it (6) for its duration.
- ExpandParameters calls the parameter list's Count once more after a match (the "index == Count" check); keep the
  call sequence when touching it, the test logs every call.
- Calls through a member cArguments (a definition's parameters, a pending call's arguments) go through a pointer
  cast from the address, so the compiler cannot bind them to our class: objects the image built carry its vtable.

## Left (from the backlog, 2026-11-03)

- cCreateCommand / cDumpParserStateCommand / cEndDefCommand Execute (1435/1656/717 B; HG).
- tests/command_parser_env.h puts cDefineCommand/cIfCommand state at +0xc but the classes keep it at +8 (define tests set +8 themselves): let the fixture take the offset (NV).
- Ghidra names of members with status entries look doubled (e.g. DefinitionVector::nGZCommandParser__DefinitionVector__Insert): check the tool that pushes status names to Ghidra (NV).

## Effects parser components and the EffectCommands closure (lane 261219ak, 2026-12-19)

- Ours and verified (differential test tests/ts_effects_parser_components.cpp, tests/ts_effects_transform.cpp): ParseComponent
  0xbd0820, AddGroupEffect 0xbcd940, AddGroupObject 0xbcd810, the EffectComponent default constructor 0xbccd70,
  ParseEffectCurve 0xbd1a50, RotateX 0xbd1760, RotateY 0xbd1870. Every caller in EffectCommands.cpp and
  the particle commands calls ours; neither group has `original_calls`.
- The original's AddGroupObject stores the value AddDescription returns (the new description's index) into the
  component's index field (+0x84); ours does the same.
- **EffectCommands are real classes** (lanes 261224m, 261224zk): the camera, shake, water, screen, model, sequence, light
  and decal blocks derive from `cTSEffectsBlockCommandT<Component>` (on `gzcmd::cBlockCommandT`, with the real descriptions
  of src/ts/cTSCompDescription.h), their commands from `cTSEffectsCommandT<Description>`, the group commands
  (`modelEffect`, `decalEffect`, ...) from `cTSEffectsGroupCommand`. Only the registration functions and ParseCameraControl
  are hooked: they make every object, so the virtuals are in effect through our tables and trapped. The four name tables
  (0x10fd1e8, 0x10fd268, 0x10fd284, 0x10fd2a0) are owned in standalone/owned_statics/EffectCommands.cpp.
- What a block starts from differs: `camera` to `screen` and `decal` reset the description in Execute, `sequence` in
  EndBlock, `model` and `light` never do (ORIGINAL-BUG in the source: a block without a base inherits the values of the one
  before it).
- A sequence entry's `mPosition` is a time: `play effect [shortest [longest]]`, -1 for none, and `wait shortest [longest]`
  with no effect; cTSSequenceEffect.cpp draws from that range.
- The model's and the sequence's copy assignments (0xbf2800, 0xbf38f0) are the compiler's; 0xbf32b0, 0xbf34c0 and 0xbf37c0
  are `std::vector<cTSSequenceEntry>`'s own code.
- **So are the particle commands** (lane 261224zt): `cParticleEffectCommand` and `cMetaParticleEffectCommand` derive from
  `cTSParticlesBlockCommandT<State>`, whose block state (`cParticlesState`, `cMetaParticlesState`) is what the commands work
  on; the two `path` blocks from `cPathBlockCommandT`, sharing one set of point commands (the game has a second set of tables
  for the meta block's, 0xe8fd68..0xe8fe44, with the same slots). Where the reading is:
  - `src/gz/ParticleCommands.cpp`, `MetaParticleCommands.cpp`: the commands; `ParticleSwitches.cpp`: switches both blocks have,
    which the original has inlined in each but for the rate's (0xbe7020, 0xbf0ef0).
  - `src/ts/cTSParticlesArguments.cpp`: the descriptions', the attractor's and the collider's own parsing (0xbfbb60..0xbfc1b0,
    0xbde020, 0xbdf9c0) and what a block's end settles (0xbe58d0, 0xbefb90).
  - `src/ts/cTSParticlePathBuilder.cpp` (0xbfa4a0..0xbfb1f0): the points of a path from positions, speeds or velocities, times.
  - `src/gz/CommandValues.cpp` (0xaf6a80, 0xaf6f20, 0xaf7050) and `src/ts/EffectArguments.h`: values from words.
  - Nothing is hooked since lane 261225s made the parser's own commands ours, but the meta block's own four slots (0xbefd10,
    0xbed9e0, 0xbefbc0, 0xbed360): no object reaches them, and callers.py reads `è é` in the tradeable rewards' alphabet
    (e8 00 e9 00) as an address in the block's vtable 0xe900c8. The four name tables (0x10fd180, 0x10fd18c, 0x10fd198,
    0x10fd204) are owned in standalone/owned_statics/ParticleCommands.cpp.
- Quirks of the particle commands, marked ORIGINAL-BUG in the source: a third `rotate` or `randomWalk` in a block writes past
  its arrays (`rotate` checks its limit only with `-axis`); the meta `randomWalk -preferDir` reads its direction from `-mix`'s
  word; a group left open makes CountValues read past the word's end. `warp -screenBloom` evaluates its two words twice.
- Tests of commands on lines of script: `tests/particle_script.h` draws lines from a command's grammar and reads them with the
  real `cArguments`, both sides with their live helpers; `tests/particle_descriptions.h` lists every member of the descriptions.
- **So are the effects parser's own commands** (lane 261225s, `src/ts/cTSEffectsParserCommands.cpp`): the 14 that
  cTSEffectsParser::Initialise registers and the ones `effect` adds itself. They work on the parser's members (their state is
  the parser):
  - `textureID`, `modelID`, `soundID`, `brushID` name an id; `effectID`, `instance` (in an `effectGroup`) and `messageTrigger`
    pass theirs to the open collection. All look the word up as written, then in lower case.
  - `resource` opens an effects resource (found or new, in the target segment) and its collection until its end, which merges
    it into the outer one, or saves it; `loadResource` merges one that exists.
  - `effect` fills one `EffectEntry`: `visualEffect`, `soundEffect`, `brushEffect` and the component commands add components,
    `select` shares out the weights of those in it (to 0xffff), `particleSequence` and `states` set the flag the next ones take.
    The end hands the entry to the collection, under the name `setPriority` may have given it (`EffectRemap`).
  - `testEffect` makes effects for a test at once, through the effects manager.
- Every body of them is in effect through Initialise and trapped; the commands' name table (0x10fc874, `realTime`, `gameTime`)
  is owned in standalone/owned_statics/cTSEffectsParserCommands.cpp. Marked ORIGINAL-BUG in the source: `testEffect` drops a
  position of two values, `select` counts a given weight as 1, an empty `select` changes the component before it (a
  DEVIATION(ub-fix) where there is none), `brushEffect -name` is not used.
- Test notes: a ParseComponent test needs `Reset()` before `PushNamespace` (an empty namespace stack crashes in the
  original too).

## The simulation's cheats (lane 261225za, 2026-12-25)

`src/ts/SimCheats.*` has the seventeen commands `cTSSimSystem::Init` (0x419100) registers, besides `cOverlayCheat`, when there
is a cheat console: real classes on `cCheatCommand`, no hooks (the game's vtables of them have no other maker than Init).

- **Funds**: `kaChing` and `motherLode` are one class with a sum and a name. `money` takes `value`, `+value` or `-value`; more
  than seven digits are too much (0x419b40): as a plain value that means the most there can be, 9999999, with a sign nothing.
  Both mark the lot as modified and post message 0xcded7b51 with the cheat's name. `familyFunds` finds the household by name,
  ignoring case. Its value 0 counts as too long (ORIGINAL-BUG 0x41806c); without a value it reads what an earlier, longer
  line left behind the name in the argument buffer, and gives 1000 when that is a number.
- **Hidden**: a description that starts with `*` keeps a command out of the console's `help`; `forcetwins` has its description
  in a slot of its own (12), so the console finds none.
- **Testing cheats only** (`cITSGlobals::TestingCheatsEnabled`): `dumpHappy`, `DumpLotState`, `simCheckTreeFullLogging`.
- `dumpObjectInstances` only asks for the object list: what wrote it out is not in the released game.
- `simcheats::StartTraceLog` and `StopTraceLog` (0x526b30, 0x526b90) are members of `SimTraceLog` in the game.
