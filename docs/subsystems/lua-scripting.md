# Lua scripting (subsystem notes)

The game runs Lua 5.0 (third-party code: our build of the library, `ts2lua50`, stands in for the image's copy at
0xc7da00..0xc94be0; "The library" below) behind two EA classes,
`cGZLua5` and `cGZLua5Thread`. Everything else in the subsystem (the game's script functions, `nTSSimulatorLua`, the console
command generator) talks to those two through `cIGZLua5` and `cIGZLua5Thread`.

## The runtime (lane 261223h): done

| What | Files |
|---|---|
| interpreter, class id 0x4b2811aa, 0x64 bytes | `src/gz/cGZLua5.{h,cpp}`, interface `cIGZLua5.h` |
| thread object, class id 0x2b2810f7, 0x1c bytes | `src/gz/cGZLua5Thread.{h,cpp}`, interface `cIGZLua5Thread.h` (100 slots) |
| the interpreter's threads by id | `src/gz/cGZLua5ThreadTable.{h,cpp}` (a member of `cGZLua5` at +0xc) |
| the script library `coroutine` | `src/gz/cGZLua5Coroutines.{h,cpp}` |
| Lua 4's tags on Lua 5's metatables | `src/gz/cGZLua5TagMethods.{h,cpp}` |
| the debug server's interface | `src/gz/cIGZLua5DebugServer.h` (the server, GZLua5DebugServerD.dll, is not shipped) |
| Lua's C API | `src/gz/cGZLua5Api.h` (the library's own headers); the few library structures the classes read: `cGZLua5Internals.h` |
| how Lua reads a number (EA's own function) | `src/gz/cGZLua5Numbers.{h,cpp}` |
| the x87 precision of a call | `src/gz/FpuPrecision.{h,cpp}` |

Tests `tests/gz_lua5_*.cpp`, status `db/status/cGZLua5.jsonl`, hooks `src/hook/tables/cGZLua5.cpp`. Only the two factories and the
two precision functions are hooked: every other function is reached from objects the factories make, whose vtables are ours.

- **One object, two roles.** `cGZLua5` derives virtually from `cGZLua5Thread`: the interpreter is its own main thread's object
  (thread id 0). Three faces: `cIGZLua5` +0, `cRZUnknown` +0x48, `cIGZLua5Thread` +0x50.
- **Lifetime.** A closed interpreter is counted by its clients. An open one also counts itself (the main thread's and the table's
  `mLua5`, and the state's count of the thread object), so it lives until `Close`, whatever they release.
- **Threads.** `CreateThread` (slot 6, or the script's `coroutine.create`) takes the Lua function on the creator's stack, makes a
  Lua state for it and asks GZCOM for an object of the given class id. The table maps id to state, creator, owned threads,
  flags and class id. The registry holds each state under its own address, which keeps it from being collected; the user
  word before a `lua_State` (LUA_USERSTATE) holds its thread object, counted. Flags: "L" stays after its function returned, "P" is destroyed with its
  creator and by no other thread, "R" is resumed by its creator only (it needs "P": without it no creator is recorded, so
  nobody can resume it).
- **Errors.** `PCall`, the `Do` and the `Load` forms and `ResumeThread` report to the interpreter's error handler
  (`SetErrorHandler`), with the text on the top of the stack; `_ALERT` in scripts goes there too. The handler a new interpreter
  has (0xc79e10) formats a report and drops it.
- **Precision.** Direct3D leaves the x87 unit at single precision and Lua's numbers are doubles, so nearly every function raises
  it to double and puts it back (`ScopedLuaPrecision`). The one difference: a Lua error out of a script function skips the original's
  switch back, not ours. It would show only at single precision, and scripts run at double.
- **Lua 4 compatibility** (`Open` flag 0x40) runs `etc/compat.lua`, which needs the io, string, math and table libraries: with one of
  them missing the script fails, the error is reported and no tag function is registered.

Quirks kept (each marked `ORIGINAL-BUG` in the source): `NewTag` (slot 94) answers the value at the bottom of the stack when there is one; `Error`
passes its message as a format; the tag method event "lt" is unknown; `coroutine.class` answers a class id above 0x7fffffff as a
negative number; `coroutine.resume()` without arguments answers `false` and the function itself; `StopDebugging` gives its count of
the server up before it shuts the server down.

## Console commands as Lua functions (lane 261223z): done

`src/gz/cGZLua5CommandGenerator.{h,cpp}` (class id 0x2bd13fb4, 0x74 bytes; three faces; interfaces `cIGZCommandGenerator.h` and
`cIGZLua5CommandGenerator.h`). Only the factory 0xc76d90 is hooked. Tests `tests/gz_lua5_command_generator.cpp`.

- `Init(server, lua, tableName)` makes the global table. A command registered with
  `RegisterCommand` becomes a function of the table. Its upvalue is an index into `mCommands`, so an entry never moves
  while its command is registered; the indices of unregistered ones are reused, the last one first.
- A call turns the arguments into a `cGZCommandParameterSet`, runs the command, and returns the command's number and then the
  values of the result set in key order.

## The simulator's scripts (lane 261223z): done

| What | Files |
|---|---|
| the interpreter of the simulator, class id 0x2f7f3357, 0xc8 bytes | `src/ts/cTSSimulatorLuaScriptParser.{h,cpp}`, interface `cITSSimulatorScriptParser.h` (18 slots) |
| `nTSLua`: libraries, classes and instances for Lua, compiling script resources | `src/ts/cTSLuaBinding.{h,cpp}` |
| `nTSSimulatorLua`: which functions a script finds | `src/ts/cTSSimulatorLuaCommands.{h,cpp}` |
| the script classes of people: families, persons, neighbours | `src/ts/SimulatorLuaPeople.{h,cpp}` |
| those of the neighbourhood: object definitions, room light, neighbourhoods, lots, apartments | `src/ts/SimulatorLuaNeighborhood.{h,cpp}` |
| the weather and the data tables of objects and neighbours, values of a table resource | `src/ts/SimulatorLuaData.{h,cpp}` |
| functions of no class: texts, numbers and bits, messages, the state of the game, businesses | `src/ts/SimulatorLuaUtilities.{h,cpp}` |
| the business of a lot: its customers, employees, profit and loss | `src/ts/SimulatorLuaBusiness.{h,cpp}` |
| inventories and their tokens | `src/ts/SimulatorLuaInventory.{h,cpp}` |
| the library `nUI`: notifications, the progress dialog, action strings (lane 261224zd) | `src/ts/SimulatorLuaUI.{h,cpp}` |
| the library `nWorld`: the lot, its tiles, rooms and walls, and where objects stand (lane 261224zd) | `src/ts/SimulatorLuaWorld.{h,cpp}` |
| the object manager of the scripts: finding, making and removing objects, people and neighbours | `src/ts/SimulatorLuaObjectManager.{h,cpp}` |
| their data access functions: person, object, definition and relationship data, constants, globals, sounds | `src/ts/SimulatorLuaDataAccess.{h,cpp}` |
| their commands: the answer, the trees a script runs, locals, temps and parameters, errors | `src/ts/SimulatorLuaCommands.{h,cpp}` |
| what the script classes share: script errors, tables, finding things | `src/ts/SimulatorLuaHelpers.{h,cpp}`, `src/ts/SimulatorLuaObjects.{h,cpp}` |
| the filter for the script records of a package | `src/gz/cGZPersistResourceKeyFilterByTypes.{h,cpp}` (vtable 0xdcd07c) |

Tests `tests/ts_simulator_lua_script_parser.cpp` and `tests/ts_simulator_lua_registration.cpp`, status
`db/status/cTSSimulatorLuaScriptParser.jsonl`. Hooked: the factory 0x4eddf0, `RegisterLuaClass` 0xb659c0 (which the UI's command
manager also uses — "The UI's scripts" below), and the script functions of `src/hook/tables/cTSSimulatorLuaCommands.cpp` (why: there).

- **A script** is a chunk of Lua text that stays in the interpreter as the global function of its name. A behaviour tree's script
  node (`RunTreeScript`) names a string table entry: its name is in the STR# table and its text in the script table of the same instance; the
  function is called `<name>_0x<group>`, since different groups may use one name. A node with the global flag calls a function that
  a script file or package has already defined.
- **Contexts.** While a script runs, the interpreter's main thread has a `ScriptContext` as its user data: the object, the stack
  frame, the node's parameter, the values of its operands, and what the script functions write (answer, cacheable, error code).
  A tree run by a script may run another script, so contexts nest (`mContexts`); the first belongs to nobody and is there for
  scripts that no tree runs. The script functions that are still the original's read the structure at its offsets.
- **Errors.** The interpreter's error handler collects the messages in the context. `ThrowOnError` joins them, gives the report to
  the simulator system and throws an `int16_t`, the error code of the tree.
- **Cache.** With the cache on, a script that called `SetCacheable` is not run again for the same group, entry and operand values:
  its answer comes back, and so do the temps it named with `SetCacheableTemps`.
- **Script files** come from the directories of the app's option list: from the first one that has the script package, or else
  every `*.globalObjLua` (run at once) and `*.objLua` (compiled and named) below them.
- **Messages:** 0xcd (services started) loads the scripts, 0xb5 (lot unloading) drops the contexts of the lot's trees, 0x6f551baf runs the script in its string,
  0x2f70f7b2 registers the library with another interpreter.

### The classes a script makes instances of

`CachedPerson.new(id)` calls the class's constructor function (`CreateObject<cTSLuaPerson>`): `nTSLua::PushNewObject` (0xb658b0) runs `Init`
(slot 6) on the arguments, wraps the object in a userdata with the metatable of the class and leaves it on the stack. The object is a
`cTSLuaObject` that holds a counted reference to one object of the game; a method is a member `int F(lua_State *)`, registered by a
`ClassMember` as `{"getId", &cTSLuaFamily::GetId}`. When Lua collects the instance, `Shutdown` (slot 7) lets go of the game's object.
`Init` that finds nothing raises a script error, so an instance always has its object.

- **Errors:** `RaiseScriptError` sets the tree's error code and raises Lua's error with a fixed text; `LuaAssert` (0x56c1d0) formats its own
  text and sets 0x9b. Both leave by `longjmp`. Keep objects with a destructor out of the function that raises where you can. The data
  tables can't: they hold values while Lua may raise an error of its own. There the original and ours both rely on MSVC's x86
  `longjmp`, which unwinds the stack and runs the destructors; another compiler needs another way (see `ReadEntries`).
- **Answers:** a function that answers 1 without pushing gives the script its last argument back (`setVacationLotId`, `setAptMaxRent`,
  `setAptMinRent`, `setMaxApartments`, `updateLotClass`).
- **Numbers:** ids go to scripts as signed numbers, person data, indices and rooms are 16 bits wide.
- **Apartments:** a door is an object of type 0x1a whose definition has function 0xcc; its owner words 0xd and 0xf are the family and the
  neighbour behind it. Several live apart in the shared families (from `cTSFamily::kMaxFamilyId`), so there the neighbour counts too.
- **Lot class:** `updateLotClass` draws a lot's class towards the average of the lots near it (constants of the object 0xcca243b, table
  0x101b) and marks the lot low, middle or high (0x1000, 0x2000, 0x4000). `ORIGINAL-BUG`: the weight is a percentage divided as a whole
  number, so below 100 nothing is drawn; the average counts one lot too many.

**Data tables** (`cTSLuaObjectDataTables`, `cTSLuaNeighborDataTables`; both are a `cTSLuaDataTables`): the numbered tables a script keeps on
an object or a neighbour, saved with it. A table has a name and maps keys (numbers, booleans, texts or tables) to values; a value is a number (float, signed or
unsigned), a truth value, a text or a table of such values. The two classes differ in where the tables come from and in the words an error uses for
the owner. The library functions `GetObjectTableValue` and `GetNeighborTableValue` read one value without making an instance.

**Functions of no class.** `ORIGINAL-BUG`: `UnsubscribeMessage` is registered with the function of `SubscribeMessage` (0x573030), so a script
that wants to stop listening subscribes again.

- **Classes within classes:** a script cannot make a `CustomerData`, `EmployeeData`, `ProfitAndLossData` or `InventoryToken`: their constructor
  function (`RefuseNew`) is an error. A `BusinessInfo` or `Inventory` hands them out. The first two name a person by neighbour id and are
  good while the business knows that person; a `ProfitAndLossData` points into the business's history and is not told when its period goes.
- **Business:** every setter marks the business as changed, so that it is saved. What a customer used last is a ring of ten object GUIDs
  and one of ten service ids. The original keeps the address of the customer's or employee's record, which dangles when the person is
  removed and added again; ours looks the record up each time (`DEVIATION(ub-fix)`).
- **Inventories** are named by kind (0 the neighbourhood's, 1 a lot's, 2 a family's, 3 a neighbour's, 4 the game's) and owner. Tokens and
  properties count from 1, but `copyToken`, `copyCountedToken` and `createObjectFromToken` take a place from 0. Lists are keyed by the token's index,
  so they have gaps. `getTokens` and its like give the tokens of category 0 only; `countTokens` counts all of them. `ORIGINAL-BUG`: the
  category given to `removeTokensOfGUID` is not used, and the description of a token leaves out its last property.

Tests `tests/ts_simulator_lua_{people,neighborhood,data,utilities,business,inventory}.cpp` run the same Lua scripts against both sides, on the small town of
`tests/ts_simulator_lua_town.h`: a new class needs its fakes there, its RVA in `DescribeInstance`, a pair of tables (`vtpair`) and its scripts.
The object manager, the data access and the plain commands do the same on a lot of objects and people, `tests/ts_simulator_lua_objects.h`:
`tests/ts_simulator_lua_objmgr.cpp`, `tests/ts_simulator_lua_dataaccess.cpp`, `tests/ts_simulator_lua_cmds.cpp`.

### The libraries `nUI` and `nWorld`

Plain functions a script calls by name (`nWorld.HasRoof(x, y)`), registered by `RegisterLibraries`; the headers list the arguments.

- **Places:** a script counts levels from 0, an object (`cITSObject` slot 36, misnamed `GetCategory`) from 1. A facing is an eighth of a
  turn, 0 to 7, and is turned into the game's notch by `FacingToNotchOffset`.
- **Optional arguments** count by their number and type: `GetObjectsOnTile` takes its fourth only as a truth value and only when there are
  exactly four, the moving functions their facing only as a number and only when there are exactly five.
- **Moving:** `ObjectPlacement::Validate` first, then slots 215, 171, 170 and 216 of the object. `FindLocationForObject` has the object
  plan a route from the target (slot 186) and refuses odd facings for objects of several tiles.
- **Walls** are the sections of the graph of all walls, by their place in it; side 1 swaps the ends. `ORIGINAL-BUG`:
  `MoveObjectToWallLocation` has three arguments but looks for the facing at the fifth.
- **The progress dialog** is asked for by message (0xb1e593e6 opens, 0xb1e593ed closes, 0xd1e593f4 shows a control); a control of the dialog
  that is on screen is set directly.

The 61 are hooked (`src/hook/tables/SimulatorLuaWorldUI.cpp`), though only 0x56e280 hands them out: the original's tables of them are in the
writable `.data` section, which `callers.py` can't prove dead.

Tests `tests/ts_simulator_lua_ui.cpp` and `tests/ts_simulator_lua_world.cpp`, on the fakes of `tests/ts_simulator_lua_library.h`; status
`db/status/cTSSimulatorLuaCommands.jsonl`.

Quirks kept (`ORIGINAL-BUG`): `ReloadScripts` answers false after loading a package; `ThrowOnError` tests for a missing context
and then uses it.

**STL code, not hooked** (ours comes with the containers): 0x4eb810 (`vector<ScriptContext>` growth), 0x4ebe30, 0x4ec050 and 0x4ec270
(insertion into the three hash maps), 0x4eb780, 0x4ebc40, 0x4efac0, 0x4efb70, 0x4efbe0 (their clean-up); 0xc7a6f0, 0xc7a7c0, 0xc7a970,
0xc7aa50 (`vector<Command>`); 0x77c58c (a list function with seven other users). 0x4ee070 looks like a set insertion but
is a method, `cGZPersistResourceKeyFilterByTypes::AddType`.

## The UI's scripts (lane 261224m): done

`cTSUICommandManager` runs the scripts of UI commands in an interpreter of its own and gives them one class, `Window`
(`nTSUICommand::cTSLuaWindow`, `src/ui/cTSLuaWindow.*`; registered by `RegisterWindowClass` 0x73db4a). `Window.new()` is the window
the script's message names, `Window.new("mainWindow" | "currentWindow" | "parentWindow")` one of the named ones; the methods are
`getFlag`, `setFlag`, `hide`, `show`, `remove` and `setCaption`. The current window reaches the class as the Lua thread's user data
(the static 0x10de464).

`ORIGINAL-BUG`: `Window.new(id)` never looks the id up: Lua counts a number as a string, so the name branch takes it and finds no
such name, and the instance gets the current window.

Tests `tests/ui_ts_lua_window.cpp`, status `db/status/cTSUICommandManager.jsonl`.

## The library

Lua itself is third-party code (`db/library-matches.jsonl`, `lua50p`; `db/third-party.jsonl`) and is not reimplemented. Every build of
ours links **`ts2lua50`** (CMakeLists.txt, "Lua 5.0"): the 5.0 release, fetched by hash at configure time, with

- the four official bug patches the game has (5.0-3, -4, -5, -10) and the one line it changed in `etc/compat.lua` (Lua 4's
  `dofile`, which the release leaves commented out), applied by `cmake/lua50-patch.cmake`;
- the game's two settings (`src/gz/lua50/ts2_luauser.h`): `LUA_USERSTATE` is `int`, which makes eight bytes before each `lua_State`, the
  second word being the thread object; and numbers are read by EA's own function `GZLua5_StringToNumber` (0xc93250), not by `strtod`.
  It adds decimals up digit by digit, so the last bits of a number such as 0.35 differ from `strtod`'s; it knows no hexadecimal numbers,
  infinities or NaNs, and always takes a point for the decimal sign.

`src/gz/lua50/ts2_lualayout.c` checks at compile time that the structures `cGZLua5Internals.h` spells out are the library's.

**In the hooked game** `src/hook/tables/Lua50Redirect.cpp` sends the image's API functions (75: every one that code outside the library
calls) to ours, so a state never meets two libraries. In the image only the classes above (all ours) call the API; the 385 script
functions (all 385 of them ours) go through `cIGZLua5Thread`, and none of them hands Lua a `FILE *` or a block to free. So the table is a safeguard, for a
caller we do not know and for mods that call the image's addresses. Library code has no status rows; EA's three
functions inside the library's range do: `GZLua5_StringToNumber`, `Reallocate` (0xc87e80) and `Free` (0xc87ea0), the allocation functions the
debug server is given.

**Tests.** `tests/gz_lua50_library.cpp` runs the same scripts, files and API calls on the image's library and on ours, and finds each
image function through the hook table, so it checks the table's pairs too. The other Lua tests run the original's classes and ours on
`ts2lua50`. `standalone/lua_run.cpp` runs scripts with no game image (`lua_run_scenario.h`: tables, C functions, coroutines, errors,
commands, Lua 4 names, collection), and `tests/lua_run_acceptance.cpp` gives the same ones to the original's classes on the image's own library.

## What is left

- All 385 of the simulator's script functions (`nTSSimulatorLua`, 0x55e000..0x575000) are now ours (status `db/status/cTSSimulatorLuaCommands.jsonl`, `SimulatorLuaBusinessInventory.jsonl`), with zero original addresses left in `cTSSimulatorLuaCommands.cpp`.
- `src/ts/cTSSimSystem.h` still declares its own small `cITSSimulatorScriptParser`; it should include `ts/cITSSimulatorScriptParser.h`.
  `PackageKeyFilter` in `src/ts/cTSObjectFolderParts.h` stands for `cGZPersistResourceKeyFilterByTypes`.
- `src/ui/cTSUICommandManager.h` and `src/ts/cTSSaveLotController.cpp` still declare partial views of the two interfaces; they should
  include `gz/cIGZLua5.h` instead.
